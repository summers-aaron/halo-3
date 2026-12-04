#!/usr/bin/env bash
# port/build/macos/build.sh: builds the Halo 3 PC port for macOS (x86_64; runs natively on Intel, under Rosetta 2 on
# Apple silicon) -> build-pc/macos/halo3.
#
# The game code needs the MS C++ ABI and a 4-byte long (the decompiled Xbox code), which clang only offers for
# windows-msvc triples, whose object format cannot be Mach-O: units compile to LLVM IR for x86_64-pc-windows-msvc-elf,
# ir2macho.py retargets the IR, and clang lowers it to Mach-O (compile_unit.sh). The repository must be on a
# case-sensitive volume: the SDK include forwarders (PPCIntrinsics.h / ppcintrinsics.h) collide on a case-insensitive
# one (hdiutil create -type SPARSEBUNDLE -fs "Case-sensitive APFS" -size 60g -volname halo3-src ...).
#
# usage: port/build/macos/build.sh [JOBS]      CLEAN=1 rebuilds everything
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../../.." && pwd)
jobs=${1:-$(sysctl -n hw.ncpu)}
out=${OUT_DIR:-$repo/build-pc/macos}
obj=$out/obj
min=14.4
tgt=x86_64-apple-macos$min
cd "$repo"
probe=$(mktemp -d "$repo/.casecheck.XXXXXX"); touch "$probe/a" "$probe/A"; n=$(ls "$probe" | wc -l); rm -rf "$probe"
if [ "$n" -ne 2 ]; then
  echo "build.sh: $repo is on a case-insensitive volume; use a case-sensitive APFS image (see the header)" >&2
  exit 1
fi
[ "${CLEAN:-}" = 1 ] && rm -rf "$out"
mkdir -p "$obj"/{game,rt,data,gpu,extra}

# 1. Game, SDK and probe-extra units (MS ABI -> IR -> Mach-O). A unit is rebuilt when its object is older than it.
stale() { local src=$1 o=$2; [ ! -f "$o" ] || [ "$src" -nt "$o" ] || [ -n "${FORCE:-}" ]; }
todo=()
for src in $(find tu -name '*.cpp' | sort) $(ls port/sdk/*/*.cpp | grep -vE '/sdk/d3d/(vulkan|gpu|xenos|d3d12)_[^/]*\.cpp$'); do
  stale "$src" "$obj/game/$(echo "$src" | tr / _).o" && todo+=("$src")
done
printf '%s\n' ${todo[@]+"${todo[@]}"} | grep . | xargs -P "$jobs" -n 1 "$here/compile_unit.sh" "$repo" "$obj/game" || true
for src in port/probe/extra/*.cpp; do
  stale "$src" "$obj/extra/$(echo "$src" | tr / _).o" && "$here/compile_unit.sh" "$repo" "$obj/extra" "$src"
done

# 2. Host code: the runtime (C and Objective-C), data conversion and the renderer, for the native ABI.
host_c=(-fms-extensions -fno-builtin -include "$repo/port/sdk/runtime/port_abi.h" -DHALO3_64BIT=1 -mstackrealign -Wall -Wextra -Werror -O2)
host_cpp=(-std=gnu++17 -fno-exceptions -fno-rtti -fno-threadsafe-statics -include "$repo/port/sdk/runtime/port_abi.h" -DHALO3_64BIT=1 -mstackrealign -Iinclude -O2)
host_jobs=()
add() { host_jobs+=("$1|$2|$3"); }
for f in $(ls port/sdk/*/*.c | grep -vE '_(windows|linux)\.c$'); do add c "$f" "$obj/rt/$(echo "$f" | tr / _).o"; done
for f in $(ls port/sdk/*/*_macos.m); do add m "$f" "$obj/rt/$(echo "$f" | tr / _).o"; done
for f in port/data/*.cpp; do add cpp "$f" "$obj/data/$(echo "$f" | tr / _).o"; done
for f in port/shaders/*.cpp port/sdk/d3d/vulkan_*.cpp port/sdk/d3d/gpu_*.cpp port/sdk/d3d/xenos_*.cpp port/sdk/d3d/d3d12_*.cpp; do
  [ -f "$f" ] && add cpp "$f" "$obj/gpu/$(echo "$f" | tr / _).o"
done
build_host() {
  IFS='|' read -r kind src o <<<"$1"
  [ -f "$o" ] && [ ! "$src" -nt "$o" ] && [ -z "${FORCE:-}" ] && return 0
  case $kind in
    c)   clang --target=$tgt "${host_c[@]}" -c "$src" -o "$o" ;;
    m)   clang --target=$tgt -x objective-c -fobjc-arc "${host_c[@]}" -c "$src" -o "$o" ;;
    cpp) clang++ --target=$tgt "${host_cpp[@]}" -c "$src" -o "$o" ;;
  esac || { echo "FAIL $src" >&2; return 1; }
}
export -f build_host; export tgt; export -n host_c host_cpp 2>/dev/null || true
for j in "${host_jobs[@]}"; do build_host "$j" & while [ "$(jobs -r | wc -l)" -ge "$jobs" ]; do sleep 0.05; done; done
wait

# 3. Link. The runtime entry first (its constructor runs before the game's static constructors). Poisoned data is not
# used (0 stubs: port/probe/probe64.sh): an empty poison table.
cat > "$obj/no_stubs.c" <<'EOC'
#include "runtime/port_runtime.h"
const port_poisoned_datum port_poison_table[1] = { { 0, 0, 0 } };
const __SIZE_TYPE__ port_poison_count = 0;
EOC
clang --target=$tgt -c "$obj/no_stubs.c" -I"$repo/port/sdk" -o "$obj/no_stubs.o"
entry=$obj/rt/port_sdk_runtime_entry_macos.c.o
{ echo "$entry"; ls "$obj"/game/*.o "$obj"/rt/*.o "$obj"/data/*.o "$obj"/gpu/*.o "$obj"/extra/*.o "$obj/no_stubs.o" | grep -vxF "$entry"; } > "$obj/objects.txt"
frameworks=(-framework AppKit -framework Foundation -framework QuartzCore -framework Metal -framework CoreAudio -framework AudioToolbox
  -framework AVFoundation -framework CoreFoundation -framework GameController -framework CoreHaptics -framework IOKit
  -framework Carbon)
flags=(--target=$tgt -Wl,-pagezero_size,0x1000 -Wl,-no_pie -Wl,-no_deduplicate -Wl,-w -g)
link() { clang "${flags[@]}" -o "$1" @"$obj/objects.txt" ${2:+"$2"} "${frameworks[@]}" -lc++ $(python3 "$here/stubs.py" --aliases | tr '\n' ' ') ${LINK_EXTRA:-} ; }
mkdir -p "$out"
lowering() {  # re-lower an object's retained IR with its weak list
  local o=$1 base weak
  base=${o%.o}; weak=$obj/weak/$(basename "$o").txt
  python3 -I "$here/ir2macho.py" "$base.raw" "$base.ll" --weak "$weak" "$repo/port/sdk/runtime/ms_libc_linux64.map" "$here/game-renames.map" \
    && clang --target=$tgt -c -x ir "$base.ll" -o "$o" && rm -f "$base.ll"
}
extra_objects=()
for attempt in 1 2 3 4 5; do
  if link "$out/halo3" ${extra_objects[@]+"${extra_objects[@]}"} > "$obj/link.log" 2>&1; then
    echo "build.sh: $out/halo3"; exit 0
  fi
  progress=0
  if grep -q "^duplicate symbol" "$obj/link.log"; then
    # Duplicate definitions: the Linux link allows them (--allow-multiple-definition) and binds the first; make every
    # later one weak.
    for o in $(python3 "$here/dups.py" "$obj/link.log" "$obj/weak"); do lowering "$o" && progress=1; done
  fi
  if grep -q '^  "' "$obj/link.log"; then
    python3 "$here/stubs.py" "$obj/link.log" > "$obj/stubs.s"
    clang --target=$tgt -c "$obj/stubs.s" -o "$obj/stubs.o"
    echo "build.sh: $(grep -c '^  "' "$obj/link.log") undefined symbols stubbed"
    extra_objects=("$obj/stubs.o"); progress=1
  fi
  [ $progress = 1 ] || break
done
grep -E "error|Undefined|duplicate|^  \"" "$obj/link.log" | head -40
exit 1

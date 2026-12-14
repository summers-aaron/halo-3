#!/usr/bin/env bash
# Package the native-Metal Mach-O game, its Cocoa launcher and the disc tools into "Halo 3.app".
# Usage: package.sh <build-dir> [app]
# Env: HALO3_TOOLS_DIR (prebuilt xiso/xex2pe/shaderpack), HALO3_NAVMESH_DIR (bot navmeshes, *.nav),
#      HALO3_SPIRV_CROSS (spirv-cross binary; default $HALO3_TOOLS_DIR/spirv-cross, else PATH).
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../../.." && pwd)
[[ $# -ge 1 ]] || { echo "usage: $0 <build-dir> [app]" >&2; exit 2; }
build=$(cd "$1" && pwd)
app=${2:-"$build/Halo 3.app"}
die() { echo "package.sh: $*" >&2; exit 1; }

for input in halo3 halo3.metallib; do
  [[ -s "$build/$input" ]] || die "missing $build/$input"
done
# (Re)build the launcher when it is missing or older than its source, so a stale build-dir binary is never packaged.
if [[ ! -s "$build/Halo3Launcher" || "$here/launcher_macos.m" -nt "$build/Halo3Launcher" ]]; then
  [[ -f "$here/build-launcher.sh" ]] || die "missing $build/Halo3Launcher and $here/build-launcher.sh"
  bash "$here/build-launcher.sh" "$build"
  [[ -s "$build/Halo3Launcher" ]] || die "build-launcher.sh did not produce $build/Halo3Launcher"
fi

# Disc tools: prebuilt from HALO3_TOOLS_DIR, else reuse or build them with Odin in the build dir.
tools=(xiso xex2pe shaderpack)
tool_dir=${HALO3_TOOLS_DIR:-$build}
for t in "${tools[@]}"; do
  if [[ -n ${HALO3_TOOLS_DIR:-} ]]; then
    [[ -x "$tool_dir/$t" ]] || die "missing $tool_dir/$t"
  elif [[ ! -x "$tool_dir/$t" ]]; then
    command -v odin >/dev/null || die "odin is required to build $t (or set HALO3_TOOLS_DIR)"
    odin build "$root/port/tools/$t" -o:speed -out:"$tool_dir/$t"
  fi
done

# spirv-cross: the launcher translates the user's Xenos SPIR-V pack to MSL at first run (no Xcode needed).
spirv_cross=${HALO3_SPIRV_CROSS:-}
if [[ -z $spirv_cross && -x "$tool_dir/spirv-cross" ]]; then spirv_cross="$tool_dir/spirv-cross"; fi
if [[ -z $spirv_cross ]]; then spirv_cross=$(command -v spirv-cross || true); fi
[[ -n $spirv_cross && -x $spirv_cross ]] || die "spirv-cross is required (brew install spirv-cross, or set HALO3_SPIRV_CROSS)"
shaders_py="$root/port/tools/metal/shaders.py"
[[ -f $shaders_py ]] || die "missing $shaders_py"

if [[ -e $app ]]; then
  [[ $app == *.app ]] || die "refusing to replace non-.app path $app"
  rm -rf "$app"
fi
contents="$app/Contents"
macos="$contents/MacOS" frameworks="$contents/Frameworks" resources="$contents/Resources"
mkdir -p "$macos" "$resources"

install -m755 "$build/Halo3Launcher" "$macos/Halo3Launcher"
install -m755 "$build/halo3" "$macos/halo3"
for t in "${tools[@]}"; do install -m755 "$tool_dir/$t" "$macos/$t"; done
install -m755 "$spirv_cross" "$macos/spirv-cross"  # install copies the symlink target
mkdir -p "$resources/tools"
install -m644 "$shaders_py" "$resources/tools/shaders.py"  # developer/CI path (offline metallib); not used at runtime
install -m644 "$build/halo3.metallib" "$resources/halo3.metallib"

# --- Self-containment: any non-system dylib dependency is bundled with an @rpath install name. ---
is_macho() { [[ $(otool -h "$1" 2>/dev/null | wc -l) -gt 1 ]]; }
is_system() { [[ $1 == /usr/lib/* || $1 == /System/* || $1 == @rpath/* || $1 == @executable_path/* || $1 == @loader_path/* ]]; }
add_rpath() {
  otool -l "$1" | grep -A2 LC_RPATH | grep -q " path $2 " || install_name_tool -add_rpath "$2" "$1"
}
bundle_dylib() { # <source> <name in Frameworks>
  local dst="$frameworks/$2"
  [[ -e $dst ]] && return 0
  mkdir -p "$frameworks"
  cp -L "$1" "$dst"
  chmod 755 "$dst"
  install_name_tool -id "@rpath/$2" "$dst"
  fix_deps "$dst" "@loader_path"
}
fix_deps() { # <macho> <rpath to Frameworks>
  local bin=$1 rp=$2 self dep base changed=0
  self=$(otool -D "$bin" | tail -n +2)
  while read -r dep; do
    [[ -n $dep && $dep != "$self" ]] || continue
    is_system "$dep" && continue
    [[ -e $dep ]] || die "$bin depends on missing $dep"
    base=$(basename "$dep")
    bundle_dylib "$dep" "$base"
    install_name_tool -change "$dep" "@rpath/$base" "$bin"
    changed=1
  done < <(otool -L "$bin" | tail -n +2 | awk '{print $1}')
  if (( changed )); then add_rpath "$bin" "$rp"; fi
  return 0
}
if [[ $(uname -s) == Darwin ]]; then
  for exe in "$macos"/*; do
    if is_macho "$exe"; then fix_deps "$exe" "@executable_path/../Frameworks"; fi
  done
  for f in "$macos"/* "$frameworks"/*.dylib; do
    if [[ ! -f $f ]] || ! is_macho "$f"; then continue; fi
    if otool -L "$f" | tail -n +2 | grep -q /opt/homebrew; then die "$f still references /opt/homebrew"; fi
  done
fi

# --- Bot navmeshes. ---
nav_dir=${HALO3_NAVMESH_DIR-"$root/tmp/mp_bots/navmeshes"}
nav_count=0
if [[ -n $nav_dir && -d $nav_dir ]]; then
  mkdir -p "$resources/navmeshes"
  for nav in "$nav_dir"/*.nav; do
    [[ -f $nav ]] || continue
    install -m644 "$nav" "$resources/navmeshes/"
    nav_count=$((nav_count + 1))
  done
fi
if (( nav_count == 0 )) && [[ -n ${HALO3_NAVMESH_DIR:-} ]]; then
  die "requested bot navmeshes (*.nav) are missing in: $nav_dir"
fi

# --- Icon from the repository SVG (skipped when no rasteriser is available). ---
icon_svg="$root/port/packaging/halo3.svg"
icon_file=""
if [[ $(uname -s) == Darwin && -f $icon_svg ]] && command -v iconutil >/dev/null; then
  tmp=$(mktemp -d)
  png="$tmp/icon_1024.png"
  if command -v rsvg-convert >/dev/null; then
    rsvg-convert -w 1024 -h 1024 "$icon_svg" -o "$png"
  elif command -v inkscape >/dev/null; then
    inkscape "$icon_svg" --export-type=png --export-width=1024 --export-height=1024 --export-filename="$png" >/dev/null 2>&1
  fi
  if [[ -s $png ]]; then
    set_dir="$tmp/Halo3.iconset"
    mkdir -p "$set_dir"
    for size in 16 32 128 256 512; do
      sips -z "$size" "$size" "$png" --out "$set_dir/icon_${size}x${size}.png" >/dev/null
      sips -z $((size * 2)) $((size * 2)) "$png" --out "$set_dir/icon_${size}x${size}@2x.png" >/dev/null
    done
    iconutil -c icns "$set_dir" -o "$resources/Halo3.icns" && icon_file=Halo3.icns
  else
    echo "package.sh: no SVG rasteriser (rsvg-convert/inkscape); skipping icon" >&2
  fi
  rm -rf "$tmp"
fi

# --- Info.plist with the release version. ---
version=""
[[ -f "$root/VERSION" ]] && version=$(tr -d '[:space:]' < "$root/VERSION")
if [[ -z $version && -f "$root/port/sdk/include/port_release_notes.h" ]]; then
  version=$(sed -n 's/^#define PORT_RELEASE_VERSION "\(.*\)"/\1/p' "$root/port/sdk/include/port_release_notes.h" | head -1)
fi
[[ -n $version ]] || version=$(git -C "$root" describe --tags --abbrev=0 2>/dev/null || true)
version=${version#v}
[[ $version =~ ^[0-9]+(\.[0-9]+)*$ ]] || version=0.0.0
sed -e "s/@VERSION@/$version/g" -e "s/@ICON@/$icon_file/g" "$here/Info.plist" > "$contents/Info.plist"
if [[ -z $icon_file ]]; then plutil -remove CFBundleIconFile "$contents/Info.plist" 2>/dev/null || true; fi
printf 'APPL????' > "$contents/PkgInfo"

# --- Sign inside-out, then the bundle (the main executable is signed with the bundle). ---
if [[ $(uname -s) == Darwin ]]; then
  plutil -lint "$contents/Info.plist" >/dev/null
  for f in "$frameworks"/*.dylib "$macos"/*; do
    [[ -f $f && $f != "$macos/Halo3Launcher" ]] || continue
    if is_macho "$f"; then codesign --force --sign - "$f"; fi
  done
  codesign --force --sign - "$app"
  codesign --verify --strict --deep "$app"
fi
echo "$app"

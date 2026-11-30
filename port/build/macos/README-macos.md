# macOS port (x86_64, runs under Rosetta 2 on Apple silicon)

Status: builds, boots, plays audio (CoreAudio), opens a Cocoa window and renders the main menu through the Vulkan renderer over MoltenVK (verified from HALO3_DUMP_FRAMES output).
Not yet verified: gameplay rendering; the menu background scene is black. Known gaps: rectangle-list geometry shaders are skipped (MoltenVK has no
geometry shaders), gamepad rumble/mic/Guide window are untested.

## Build
1. A **case-sensitive** volume for the repo (the SDK include forwarders collide otherwise):
   `hdiutil create -size 60g -type SPARSEBUNDLE -fs "Case-sensitive APFS" -volname halo3-src halo3-src.sparsebundle`
   then attach it and clone there.
2. `brew install odin` (asset tools only), extract your disc (`port/tools/xiso`), then
   `port/build/macos/setup.sh /path/to/halo3-disc` (default.pe + the ABI 6 shader pack).
3. `port/build/macos/build.sh` -> `build-pc/macos/halo3`.
4. MoltenVK: the game is x86_64, so it needs an **x86_64** `libMoltenVK.dylib` in `build-pc/macos/lib/`
   (Homebrew's is arm64-only; the Intel bottle's copy works).
5. `HALO3_DISC=/path/to/halo3-disc port/build/macos/run.sh`

## How it works
- Game units need the MS C++ ABI and a 4-byte `long`; clang offers that only for windows-msvc triples, which cannot be
  Mach-O. `compile_unit.sh` emits IR for `x86_64-pc-windows-msvc-elf`; `ir2macho.py` strips COMDATs, fixes sections,
  makes the Win64 calling convention explicit, renames libc references to the `__ms_*` forwarders, and weakens
  duplicate definitions; clang lowers the result to Mach-O.
- The process `main` runs the Cocoa loop; the game's `main` (`__real_main`) runs on its own thread (`entry_macos.c`).
- Platform layers: `port/sdk/*/*_macos.{c,m}`.

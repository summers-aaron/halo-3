#!/usr/bin/env bash
# Build a compressed, verified DMG holding "Halo 3.app", an /Applications link and first-run notes.
# Usage: make-dmg.sh <app> <out.dmg>
set -euo pipefail
[[ $# -eq 2 ]] || { echo "usage: $0 <app> <out.dmg>" >&2; exit 2; }
app=$(cd "$1" && pwd)
out=$2
[[ -f "$app/Contents/Info.plist" ]] || { echo "make-dmg.sh: not an app bundle: $app" >&2; exit 1; }
mkdir -p "$(dirname "$out")"
out="$(cd "$(dirname "$out")" && pwd)/$(basename "$out")"

stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
ditto "$app" "$stage/Halo 3.app"
ln -s /Applications "$stage/Applications"
cat > "$stage/README.txt" <<'TXT'
Halo 3 for macOS (Apple Silicon, native Metal)

Install
  Drag "Halo 3.app" onto the Applications folder.

First run
  This build is ad-hoc signed, so Gatekeeper blocks a double-click the first time.
  Right-click (Control-click) "Halo 3.app" and choose Open, then Open again, or run:
    xattr -dr com.apple.quarantine "/Applications/Halo 3.app"

Game data
  No game data is included. On first launch, select your own retail Halo 3 Xbox 360
  disc image (.iso) or extracted disc folder. The launcher extracts it and prepares
  the game in ~/Library/Application Support/Halo3/; later launches start directly.
TXT

hdiutil create -volname "Halo 3" -srcfolder "$stage" -fs HFS+ -format UDZO -ov "$out"
hdiutil verify "$out"
(cd "$(dirname "$out")" && shasum -a 256 "$(basename "$out")" > "$(basename "$out").sha256")
echo "$out"

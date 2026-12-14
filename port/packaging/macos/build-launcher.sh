#!/bin/sh
# Build the native macOS launcher (Contents/MacOS/Halo3Launcher).
# usage: build-launcher.sh <build-dir>   ->   <build-dir>/Halo3Launcher
set -eu
if [ $# -ne 1 ]; then
    echo "usage: $0 <build-dir>" >&2
    exit 2
fi
out_dir=$1
src_dir=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$out_dir"
xcrun clang -fobjc-arc -framework Cocoa -mmacosx-version-min=13.0 -arch arm64 \
    -O2 -Wall -Wextra -Wno-unused-parameter \
    -o "$out_dir/Halo3Launcher" "$src_dir/launcher_macos.m"
echo "built $out_dir/Halo3Launcher"

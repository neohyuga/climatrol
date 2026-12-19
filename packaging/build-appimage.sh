#!/bin/bash
# Build a local AppImage that does not contain a ROM.
# From the host: distrobox enter grok-box -- bash packaging/build-appimage.sh
set -euo pipefail
cd "$(dirname "$0")/.."
root=$(pwd)

if [[ ! -f build/gen/psii_00.c ]]; then
    echo "build/gen is missing. Run tools/emit.py before this script." >&2
    exit 1
fi

cmake -S . -B build/cmake -G Ninja
cmake --build build/cmake --target psii

tool="$root/third_party/linuxdeploy/linuxdeploy-x86_64.AppImage"
mkdir -p "$root/third_party/linuxdeploy" "$root/dist"
if [[ ! -x "$tool" ]]; then
    curl -fL --retry 3 -o "$tool" \
        https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-x86_64.AppImage
    chmod +x "$tool"
fi

rm -rf "$root/dist/AppDir"
rm -f "$root/dist/"*.AppImage
export ARCH=x86_64
export APPIMAGE_EXTRACT_AND_RUN=1
(
    cd "$root/dist"
    "$tool" --appdir AppDir \
        --executable "$root/build/cmake/psii" \
        --desktop-file "$root/packaging/psii-recomp.desktop" \
        --icon-file "$root/packaging/psii-recomp.png" \
        --output appimage
)
built=$(find "$root/dist" -maxdepth 1 -name '*.AppImage' -printf '%f\n')
if [[ "$built" != "psii-recomp-x86_64.AppImage" ]]; then
    mv "$root/dist/$built" "$root/dist/psii-recomp-x86_64.AppImage"
fi
echo "built $root/dist/psii-recomp-x86_64.AppImage"

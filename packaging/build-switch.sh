#!/bin/sh
# Builds dist/climatrol.nro inside the devkitA64 container (podman). Needs build/gen-rt and build/delta-rt (tools/build_edition.py, emit.py).
# The ROM is not bundled: the player puts it at sdmc:/switch/climatrol/climatrol.bin.
cd "$(dirname "$0")/.." || exit 1
mkdir -p dist
podman run --rm -v "$PWD":/src:Z -w /src docker.io/devkitpro/devkita64 bash -c '
set -e
export DEVKITPRO=/opt/devkitpro DEVKITA64=/opt/devkitpro/devkitA64
cmake -S . -B build-switch -G Ninja -DCMAKE_TOOLCHAIN_FILE=/opt/devkitpro/cmake/Switch.cmake -DCMAKE_BUILD_TYPE=Release
cmake --build build-switch --target climatrol_switch 2>&1 | tail -60
cp build-switch/climatrol.nro dist/climatrol.nro' || exit 1
ls -l dist/climatrol.nro

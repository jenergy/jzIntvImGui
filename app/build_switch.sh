#!/bin/bash
# Builds jzIntvImGui for the Nintendo Switch in devkitPro's container (image docker.io/devkitpro/devkita64), with the
# same CMakeLists.txt as the other platforms (devkitPro toolchain: $DEVKITPRO/cmake/Switch.cmake).
# Output: build/switch/jzIntvImGui.nro (log: build/switch/build.log). Usage: app/build_switch.sh [clean]
# Before: Makefile.switch + dockerSwitch.bat (docker on Windows).
#
# Container tool: podman from the PATH, or the command in $PODMAN (e.g. PODMAN=docker app/build_switch.sh).
set -e -o pipefail

REPO="$(cd "$(dirname "$0")/.." && pwd)"
IMAGE=docker.io/devkitpro/devkita64:latest
PODMAN="${PODMAN:-podman}"

OUT=build/switch
mkdir -p "$REPO/$OUT"
if [ "$1" = "clean" ]; then
    # Only the CMake cache: the objects are rebuilt when the flags change
    rm -f "$REPO/$OUT/CMakeCache.txt"
fi

$PODMAN run --rm --network none -v "$REPO:/project" -w /project "$IMAGE" bash -c "
    cmake -S app/src/main/cpp -B $OUT -DCMAKE_TOOLCHAIN_FILE=\$DEVKITPRO/cmake/Switch.cmake \
          -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_VERSION_MINIMUM=3.5 &&
    cmake --build $OUT -j\$(nproc)
" 2>&1 | tee "$REPO/$OUT/build.log"
ls -l "$REPO/$OUT/jzIntvImGui.nro"

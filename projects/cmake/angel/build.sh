#!/usr/bin/env bash
# Builds the self-contained `angel` executable. Runs inside the build container (see docker-build.sh)
# or directly on a Linux host that has the packages from the Dockerfile installed.
# numetron and dataforge: checkouts in NUMETRON_HOME and DATAFORGE_HOME, or an otok output (CMAKE_ARGS=-DOTOK_DIR=...).
set -euo pipefail

SOURCE_DIR=${SOURCE_DIR:-$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)}
BUILD_DIR=${BUILD_DIR:-$SOURCE_DIR/build/linux}
BUILD_TYPE=${BUILD_TYPE:-Release}
OUT_DIR=${OUT_DIR:-}

cmake -S "$SOURCE_DIR" -B "$BUILD_DIR" -G Ninja \
    -DCMAKE_BUILD_TYPE="$BUILD_TYPE" \
    -DANGEL_FULLY_STATIC="${ANGEL_FULLY_STATIC:-OFF}" ${CMAKE_ARGS:-}
cmake --build "$BUILD_DIR" --target angel --parallel "$(nproc)"

if [[ -n "$OUT_DIR" ]]; then
    mkdir -p "$OUT_DIR"
    cp "$BUILD_DIR/bin/angel" "$OUT_DIR/angel"
fi
echo "Built: $BUILD_DIR/bin/angel"
ldd "$BUILD_DIR/bin/angel" || true

#!/usr/bin/env bash
# Host wrapper: builds angel for Linux in a docker container. Result: build/linux-out/angel
# Usage: docker-build.sh [clean]   (ANGEL_FULLY_STATIC=ON, BUILD_TYPE=Debug are honoured)
set -euo pipefail

HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
ROOT=$(cd "$HERE/../../.." && pwd)
# checkouts of numetron and dataforge (CMakeLists.txt: NUMETRON_HOME, DATAFORGE_HOME), by default beside sonia-prime
NUMETRON_HOME=$(cd "${NUMETRON_HOME:-$ROOT/../numetron}" && pwd)
DATAFORGE_HOME=$(cd "${DATAFORGE_HOME:-$ROOT/../dataforge}" && pwd)
IMAGE=sonia-angel-build
VOLUME=sonia-angel-build-cache

docker build -t "$IMAGE" "$HERE"
[[ "${1:-}" == clean ]] && docker volume rm -f "$VOLUME" >/dev/null
mkdir -p "$ROOT/build/linux-out"

docker run --rm \
    -v "$ROOT":/src:ro \
    -v "$NUMETRON_HOME":/numetron:ro \
    -v "$DATAFORGE_HOME":/dataforge:ro \
    -v "$VOLUME":/build \
    -v "$ROOT/build/linux-out":/out \
    -e BUILD_DIR=/build -e OUT_DIR=/out -e SOURCE_DIR=/src \
    -e NUMETRON_HOME=/numetron -e DATAFORGE_HOME=/dataforge \
    -e BUILD_TYPE="${BUILD_TYPE:-Release}" -e ANGEL_FULLY_STATIC="${ANGEL_FULLY_STATIC:-OFF}" \
    "$IMAGE" bash /src/projects/cmake/angel/build.sh

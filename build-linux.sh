#!/bin/sh
set -eu
cd "$(dirname "$0")"
cmake --preset linux
cmake --build --preset linux --parallel "${JOBS:-4}"
ctest --preset linux --no-tests=error

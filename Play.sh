#!/bin/sh
set -eu
cd "$(dirname "$0")"
chmod +x ./GazeEngine
exec ./GazeEngine --plugin plugins/module1.so "$@"

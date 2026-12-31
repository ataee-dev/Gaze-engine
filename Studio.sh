#!/bin/sh
set -eu
cd "$(dirname "$0")"
chmod +x ./gaze-studio ./gaze-cli ./GazeEngine
exec ./gaze-studio --project samples/game06/CoastalSkies/CoastalSkies.gaze --from 0 --page project "$@"

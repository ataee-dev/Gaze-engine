#!/bin/sh
set -eu
cd "$(dirname "$0")"
chmod +x ./gaze-studio ./GazeEngine
exec ./gaze-studio --project studio/projects/Aerofoil.gaze --page assets

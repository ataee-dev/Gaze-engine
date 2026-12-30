set -eu
d="${TMPDIR:-/tmp}/gaze-example"
cmake -S tests/consumer -B "$d/sdk" -G Ninja -DGaze_DIR=$PWD/cmake -DGAZE_PHYSICS=OFF -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_FLAGS_RELEASE="-O1 -DNDEBUG"
cmake --build "$d/sdk" --target consumer -j2
"$d/sdk/consumer" studio/projects/Aerofoil.gaze

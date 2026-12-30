set -eu
d=$PWD/scratch/g06
cmake --build "$d/linux" -j2 >"$d/base/build-all.log" 2>&1
ctest --test-dir "$d/linux" --output-on-failure -j2 >"$d/base/regression.log" 2>&1

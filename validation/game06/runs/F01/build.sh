set -eu
here=$PWD
out=$PWD/scratch/g06
for spec in 'Gaze06 linux' 'BW06 bwbase';do
 set -- $spec
 cmake -S "$1" -B "$out/$2" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_FLAGS_RELEASE="-O1 -DNDEBUG" -DBUILD_TESTING=ON > "$out/base/$2-config.log" 2>&1
done
cmake --build "$out/linux" -j4 --target gaze-studio vesper gaze-tests physics-tests studio-scene-tests > "$out/base/linux-build.log" 2>&1
cmake --build "$out/bwbase" -j4 --target gaze-player Aurelia > "$out/base/bw-build.log" 2>&1

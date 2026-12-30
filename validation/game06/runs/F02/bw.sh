set -eu
cmake -S BW06 -B scratch/g06/bw -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_FLAGS_RELEASE="-O1 -DNDEBUG" -DGAZE_ENGINE_ROOT=$PWD/Studio06 -DBUILD_TESTING=ON -DGAZE_TEST_AURELIA=ON
cmake --build scratch/g06/bw --target gaze-player Aurelia -j3
ctest --test-dir scratch/g06/bw --output-on-failure

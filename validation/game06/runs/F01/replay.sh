set -eu
out=$(realpath scratch/g06)
log=$out/base
export LIBGL_ALWAYS_SOFTWARE=1
for d in Gaze06 BW06;do git -C "$d" rev-parse HEAD;git -C "$d" status --short;done > "$log/heads.txt"
{ uname -sm;cat /etc/os-release|head -2; lscpu |grep 'Model name'; cmake --version; c++ --version|head -1;ninja --version;sha256sum BW06/Aurelia/assets/F458.glb; } > "$log/tools.txt"
ctest --test-dir "$out/linux" -R '^(studio-scene|studio-runtime|physics-world|studio-ui|cinematic-export|player)$' -j2 --output-on-failure > "$log/smoke.log"
(cd Gaze06 && "$out/linux/vesper" --demo --weather rain --seconds 3 --size 480 270 --quality high --capture "$log/vesper.png" > "$log/vesper.log" 2>&1)
(cd Gaze06 && "$out/linux/gaze-studio" --project studio/projects/Aerofoil.gaze --from .4 --quality medium --page assets --size 1280 800 --ui-shot "$log/studio.png" > "$log/studio.log" 2>&1)
(cd BW06 && "$out/bwbase/GazeEngine" --view 1 --seconds 0 --quality high --size 480 270 --capture "$log/caldera.png" > "$log/caldera.log" 2>&1)
(cd BW06 && "$out/bwbase/bin/Aurelia" --demo --camera 1 --seconds 3 --quality high --size 480 270 --capture "$log/aurelia.png" > "$log/aurelia.log" 2>&1)
ctest --test-dir "$out/bwbase" -N > "$log/bw-tests.log"

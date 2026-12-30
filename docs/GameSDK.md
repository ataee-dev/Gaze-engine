# Gaze 0.6 source SDK

Build a standalone consumer from the engine root with CMake 3.20+ and a C++20 compiler.

```sh
cmake -S tests/consumer -B build-consumer -DGaze_DIR="$PWD/cmake" -DGAZE_PHYSICS=OFF
cmake --build build-consumer --target consumer
build-consumer/consumer studio/projects/Aerofoil.gaze
```

The example opts out of Jolt to demonstrate the small host. Leave physics enabled for games. Pin the source revision together with the exact config version. Public C++ data structures require recompilation on upgrade. Gaze::Renderer exposes the render backend. Gaze::Runtime adds Project, Scene, Runtime, Lua and optional physics. Supply trusted Lua bindings via the second compile argument. Each Runtime owns its Lua state. Releasing it releases script state. Project is the authoring input and Frame is transient.

Only gaze-studio links editor tools. The standalone player GazeEngine and gaze-cli link the scene runtime. Run gaze-cli check FILE to validate and assemble a scene, migrate FILE NEW to save a new copy, or bundle FILE linux|windows DEST to export to an empty directory with the corresponding player beside the CLI. Keep original projects until migrations have been verified.

## Project format 3

Read format 2 as a legacy project with empty game metadata. Save as format 3. Use `gaze-cli migrate old.gaze copy.gaze` to update paths relative to the copy and validate it without executing scripts. Keep assets in place. The command refuses to overwrite a file. Put custom JSON data inside the game object. Unknown top-level keys in v3 produce an error. Older binaries need the format 2 original.

## Replaying a project

Run `gaze-cli replay studio/projects/Aerofoil.gaze tests/replay06.json capture.png` from the engine root. Every input entry replaces the held GLFW key codes at its tick. Tick zero starts at time zero. Simulation steps advance at 60 Hz with the declared Lua RNG seed. Final actor assertions run before rendering. Linux CI runs the same example with `ctest -R replay-seeded`. PNG byte comparisons are local to the same build and driver.

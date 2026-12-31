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

## Entity and scene data

Use `Runtime::compileProject(project, persistence)` for format 3 game documents. An empty extension keeps the legacy director path. The project id is a filesystem-safe ASCII identifier. Set fixedStep to true to select 60 Hz standalone simulation. Studio F5 starts a PlaySession with a separate project snapshot and Lua/physics runtime. F6 pauses, F7 advances one tick. Saves remain in memory in Studio. Save to an explicit new path before regenerating samples with author.py.

World06.hpp exposes typed component registration, generation checks and a UUID index. World uses creation order. Validation completes before replacing the previous snapshot. A Lifecycle tick drains pending mutations, visits enabled objects, then drains deferred operations. New spawns in a callback first update on the following tick. Disable precedes destruction. Build variants by setting prefab on an instance or definition. Merge patches use named child objects. Null removes a field. References are resolved recursively with cycle and depth limits. This preview instantiates Script on top-level project entities. Nested objects need explicit bindings to become live actors.

A Script descriptor has version 1, a module key into game.modules, optional enabled and primitive properties. One VM per instance receives self_id and self_uuid. on_start and on_enable precede on_fixed_update(dt), on_update(dt,time) and on_signal(topic,payload). on_disable and on_destroy run on teardown. Compile errors keep the prior VM. Successful reload reconstructs state from authored values. There is no arbitrary native API in the Lua environment. Native plugins are trusted executable code and must be selected explicitly. Keep binary plugins matched to the host. Recompile C++ extensions that use project headers.

| Lua call | Semantics |
|---|---|
| property(key), destroy_self() | Read an instance field or retire this script at a safe boundary. |
| signal(topic, value) | Queue a named signal with a declared boolean, number or string payload. |
| action(name), axis(name) | Read the union of keyboard, mouse and gamepad bindings. GLFW key codes use their original values. Mouse buttons start at 400 and gamepad buttons at 500. Codes 600 through 607 are positive and negative halves of sticks X/Y. |
| bind_key(name, code) | Change the primary binding. Call save_game to persist it. |
| read_value(key), write_value(key, value), save_game() | Read or change scalar values in a per-game save. The last call returns whether a write to user storage succeeded. The previous valid save is backed up. |
| panel(x,y,w,h,r,g,b,a), label(x,y,w,h,r,g,b,a,text) | Draw in a centered 1280 by 720 logical canvas, with a top-left origin and colors from zero to one. |
| sound(hz,seconds,gain[,x,y,z]) | Trigger a short original effect in a 32-voice stereo mixer. Positional sources are panned and attenuated relative to the camera. |
| quality(index) | Apply a profile from 0 through 4 to this camera. An explicit player or replay quality wins. |

For an input-driven capture use `GazeEngine --replay win.json --capture result.png` from an exported project, passing a replay copied from its editable sample. Use a fresh GAZE_USER_DATA directory for automated runs. A replay stride of 5 captures 12 frames per second. Effects enabled in the replay JSON writes stereo float PCM beside the capture at 48 kHz. The release script encodes the actual frame sequence and audio with FFmpeg. It does not require an audio device.

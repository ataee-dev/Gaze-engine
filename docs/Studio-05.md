# Gaze Studio 0.5 developer build

Extract the entire kit before opening it. Windows x64 uses GazeStudio.exe, Linux x64 uses ./gaze-studio. Both require desktop OpenGL 4.5. Linux was built with GCC 14 on Debian 13. On older distributions build from source. Windows was cross-compiled with GCC 14 MinGW-w64 POSIX. Native Windows behavior still needs verification.

## First project

Choose Project → New empty project. Set a new .gaze filename, then Save. In Assets, drop one .glb or .gltf at a time or paste its path. Keep external buffers, images and .render.json resources inside the model folder. Imports reference files relative to the project when possible. Use Export to make a portable copy. Changing source mesh or material order externally can invalidate existing actor assignments. The first imported model in a blank project sets the opening shot.

Select an imported file in Assets, select its embedded clip and set its speed, start and loop. Each imported file has an independent track shared by its meshes. For independent animation import another copy. Use Scene for object keyframes, colliders and material edits. Use VFX to add Sparks, Burst or Fireflies. Origins are world coordinates until attached to an actor. Emitters use analytical motion, HDR colour, velocity, gravity, lifetime and a repeatable seed. The frame limit is 16,384 mesh particles across up to 64 emitters. Moving an attached emitter moves the entire local effect. There is no node-based VFX graph or particle collision solver.

The sample studio/projects/Aerofoil.gaze uses a skinned and morph-animated rig. Press Play, use WASD or arrows and hold Space for boost in the player. Studio also binds Space to playback. The flight script controls the emitter position and colour every frame. Read studio/scripts/flight.lua for a starting point. Use Lua → Compile & apply. Watch file monitors an external script. The project embeds the last applied draft.

## Export and player

In Export choose a new directory and Build Linux or Build Windows. The kit contains both player binaries. Source builds require the matching player beside Studio or in players/. Linux also needs lib/libglfw.so.3. On Linux run sh Play.sh. On Windows run Play.cmd. Copy the whole output folder. Keep the included third-party notices and verify redistribution rights for assets. Enabled native plugins are optional, require the same target OS, and are loaded by those launchers. Their own extra shared libraries and transient panel settings require separate management. The PNG sequence exporter is independent.

From the kit directory on Linux run

```sh
./gaze-studio --new --import tests/assets/wing/wing.gltf --sparks --save-project Work/Take.gaze
./gaze-studio --project studio/projects/Aerofoil.gaze --bundle windows Build/Win
./gaze-studio --project studio/projects/Aerofoil.gaze --bundle linux Build/Linux
sh Build/Linux/Play.sh
```

On Windows use .\GazeStudio.exe with the same arguments. The CLI accepts --plugin FILE for a trusted library. A project does not automatically load native code.

## Scripting and extensions

Actor IDs are stable project IDs. Model, clip and emitter numbers start at 1 in Lua. Call find_actor(name), key_down(GLFW_code), play_clip(model, clip, speed), emitter(index, enabled [, x, y, z]), fx_color(index, r, g, b) and plugin(name, method, value) from callbacks. A missing plugin command returns nil. Input is inactive during offline export. Use on_frame for continuous overrides because each frame starts from timeline state. Physics provides force, impulse, velocity, raycast and on_contact with Jolt enabled. Only dynamic root bodies accept forces. Script libraries are restricted and execution is budgeted.

The native ABI 1 entry point and Halation example still work. For deeper integration see studio/sdk/StudioPlugin.hpp and studio/plugins/Beacon.cpp. Export both gaze_plugin and gaze_studio. Match the host compiler, C++20 STL, build type, GLM and engine headers. Plugins are trusted native libraries with process permissions. Use the SDK only with compatible hosts. All references and spans expire when a callback returns. Never transfer ownership, mutate host containers or let exceptions cross module boundaries.

* update receives the project timeline, mutable frame transforms, clip playback, camera, sky, graphics, existing material overrides, particles, key queries, ray tests and impulses. The callback runs after Lua and physics. Impulses take effect on the next step.
* panel adds text, buttons and sliders to Plugins. command exposes numeric methods to Lua. Try plugin("Beacon","frequency",3).
* render receives Renderer and Map with a null stats pointer before drawing and completed Stats after drawing. Preserve host graphics state. The API does not expose private driver internals, arbitrary editor windows or every engine subsystem.

Build from the source directory with cmake --build BUILD --target beacon halation. On Linux a minimal standalone example in the kit can be built with

```sh
g++ -std=c++20 -O2 -shared -fPIC -Istudio/sdk -Istudio/src -Isrc -Ithird_party studio/plugins/Beacon.cpp -o beacon-local.so
```

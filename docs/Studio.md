# Gaze Studio 0.2

[راهنمای فارسی](Studio-fa.md) · [SDK](../studio/sdk/Gaze.h) · [Sample project](../studio/projects/Fjord.gaze)

## Run

Start in the repository root. The prebuilt Linux x86-64 programs use GLFW on X11 or XWayland. Use a display of at least 1100 × 700 and a driver exposing OpenGL 4.5 Core. On Linux, offscreen captures use surfaceless EGL. Build instructions are in the [README](../README.md).

```sh
./gaze-studio
./gaze-studio --project studio/projects/Fjord.gaze --from 4 --plugin plugins/halation.so
./gaze-studio --ui-shot editor.png --size 1600 960 --page scene
```

The project's timeline is twelve seconds long. The editor opens at the last shot of the sample so the opening fade does not hide the scene. Click **|<** then **Play** to watch from the start. In screenshot mode, use `--page scene`, `object`, `lua`, `plugins`, `export` or `project`. The interface uses English labels.

## Edit a scene

1. Select an object in the hierarchy or click its geometry. A row imported from the GLB represents a mesh group. For example, a forest row controls all instances of a fir variant. Select a mesh in **Mesh Library** to place one new instance in front of the camera.
2. Use **Move**, **Rotate**, **Scale**, **Local** and **Snap**. The inspector exposes position, Euler angles in degrees, scale, material tint and a roughness offset. Reparent by dragging a hierarchy row onto another or use the Parent menu. Parenting keeps local coordinates. Visibility is inherited. Picking uses the triangles, including transparent parts of foliage cards.
3. **Ctrl+D** duplicates the selected actor. Delete removes its transform keys and returns its children to the scene root. **Ctrl+Z** and **Ctrl+Y** navigate up to 80 snapshots. Use the Lua text widget's own editing shortcuts while typing.
4. Save to a new `.gaze` path in **Project**. **Ctrl+S** saves the current path. Projects are versioned JSON describing the scene, timeline and applied script. Keep the GLB alongside the app. A project stores mesh indices, so reopen with the same map. **New from map** starts from the loaded asset. The `--map` option accepts trusted embedded GLBs with indexed triangles, UV0, normals and materials. The custom water and lighting shaders are tailored to Solis.

## Direct a shot

- Hold the right mouse button over the viewport, move the mouse and fly with WASD. Q/E moves vertically. Shift accelerates. Scroll to dolly. The guide overlay marks thirds.
- Click the ruler to seek. Click a camera diamond to edit its lens, target, color and time. Drag a diamond to retime it on the frame grid. **Capture key** records the current view at the playhead. A key at the same time is replaced.
- Curves apply to the segment leaving a key. Linear gives a constant rate, Smooth eases both ends, Hold cuts at the next key, and Catmull-Rom uses neighboring values. Keep spline controls inside safe bounds. For a deliberate roll-free pan, animate both the eye and the target. Set focus in scene units and defocus in pixels. Matte is the black fraction at each edge. Fade 1 is black.
- Select an actor, set its transform and choose **Key pose**. Seek, select the actor again and set another pose. Use the purple keys to revise or remove motion. Selecting an actor temporarily shows base poses. Seeking or playing returns to evaluated poses.
- **+ Cue** creates a caption and a named callback. Edit start, length, event and subtitle separately. Space toggles playback, Left/Right steps one frame. Loop and playback speed affect the preview. Use **Project** to adjust FPS and duration. Move or delete keys beyond a proposed shorter end first.

## Lua

The editor keeps an editable draft apart from the applied source. **Read** imports the path into the draft. **Write** saves a Lua file. **Compile & apply** initializes a fresh VM and swaps it in on success. A rejected edit leaves the previous VM active. **Watch file** reads changes from disk and tries to apply them. Save the project after applying. Open **Lua** to inspect the console.

```lua
function on_start()
    log("Started")
end

function on_event(tag, seconds)
    if tag == "dusk" then log("Dusk cue") end
end

function on_frame(t, dt, duration)
    local x, y, z = position(17)
    if x then move(17, x, y + 0.4 * math.sin(t), z) end
    grade("exposure", 0.15 * math.cos(t))
end
```

Use the actor ID shown in the inspector. API functions include position, move, rotate, scale, visible, tint, offset_camera, camera, grade and log. Grade fields are exposure, saturation, warmth, bloom, focus, blur, bars and fade. A frame starts from the sampled project. Changes made to that frame are transient. Prefer absolute time for reproducible scrubbing. Events crossed since the previous evaluation fire in time order. Rewinding replays start and preceding events. Use on_start to reset your own variables. The VM exposes math and selected base functions, with a 150,000-instruction callback budget and 8 MiB allocator limit. These limits are guardrails for trusted code. They do not provide process isolation.

## Native modules

Use **Plugins** to load a trusted shared library, adjust strength, disable it, unload it or reload a rebuilt file. Unload before rebuilding on systems that lock loaded binaries. The project never loads native code by filename on its own. Supply the plugin again for each export.

The C ABI in [Gaze.h](../studio/sdk/Gaze.h) is version 1. Export `gaze_plugin`, validate the requested version, and return a static descriptor. Callbacks run on the main thread. The host checks descriptor size, ABI, name and frame callback. Frame pointers and host functions belong to the call. Do not retain them or throw across the ABI. A module has full native process privileges. [Halation](../studio/plugins/Halation.cpp) responds to the dusk event and grades highlights.

```sh
cmake --build build --target halation
./build/gaze-studio --plugin build/plugins/halation.so
```

## Export a movie

**Export** renders PNGs, a frame rate file and SRT captions into a new or empty directory. Cancel preserves completed frames. Use a different directory for another take. The CLI provides trimming and speed changes. These commands recreate the eight-second, 24 fps example with music and a selectable subtitle track.

```sh
./gaze-studio --project studio/projects/Fjord.gaze --plugin plugins/halation.so --export renders/fjord --size 1280 720 --fps 24 --speed 1.5
python3 tools/score.py renders/score.wav
python3 tools/movie.py renders/fjord renders/fjord.mp4 --audio renders/score.wav
```

Use Python 3 and FFmpeg with libx264 for MP4. Only the optional score generator requires NumPy. Substitute a WAV file or omit the audio flag. For a range, add `--from 4 --to 8`. The start is inclusive and the end exclusive. Add `--full` for full reflection resolution and the larger shadow map. Audio is mixed during encoding. There is no live audio mixer. The PNGs contain no burned-in text. The Latin font preview does not implement Persian shaping or right-to-left layout. Use a subtitle player with Unicode support for Persian captions.

## Verification and scope

CTest covers rendering, culling parity, invalid camera input, project round-trip, hierarchy cycles, interpolation, history, Lua reload and budget, native callbacks, headless editor drawing, and a trimmed export with overwrite protection. The studio targets static glTF geometry and transform animation. It does not provide a skeletal rig editor, full gameplay physics, a general import pipeline, or an isolated plugin process. Tests ran on Linux with software OpenGL. GPU frame rates and Windows operation remain unverified.

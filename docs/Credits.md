# Solis Fjord

The terrain, layout, lodge geometry, camera presets and shaders were created for this scene. The following Poly Haven assets are available under [CC0](https://polyhaven.com/license). Meshes and materials have been adapted for this map.

| Input | Use |
| --- | --- |
| [Fir Sapling Medium](https://polyhaven.com/a/fir_sapling_medium) | Three transparent orthographic renders baked in Blender Cycles for crossed foliage cards |
| [Rock Moss Set 01](https://polyhaven.com/a/rock_moss_set_01) | Shoreline rocks, clustered low-detail copies and source meshes |
| [Modular Wooden Pier](https://polyhaven.com/a/modular_wooden_pier) | Timber jetty sections and source meshes |
| [Aerial Rocks 02](https://polyhaven.com/a/aerial_rocks_02) | Mountain texture |
| [Rock Ground 02](https://polyhaven.com/a/rock_ground_02) | Shore texture |
| [Weathered Planks](https://polyhaven.com/a/weathered_planks) | Lodge cladding |
| [Grey Roof Tiles](https://polyhaven.com/a/grey_roof_tiles) | Roof texture |
| [Belfast Sunset Pure Sky](https://polyhaven.com/a/belfast_sunset_puresky) | HDR sky |

## Dependencies

- GLFW 3.4, zlib/libpng license in third_party/GLFW/LICENSE.md. Linux X11 shared library from the glfw 2.11.1 Python wheel. Its distribution license is in lib/LICENSE.txt.
- GLM 1.0.1, license in third_party/copying.txt.
- cgltf 1.15, MIT license in third_party/cgltf.h.
- stb_image and stb_image_write, public domain or MIT, notices in their respective headers.
- GLAD 2.0.8 generated OpenGL 4.5 Core and EGL 1.5 loaders. See SPDX and Khronos notices in third_party/glad. [Apache 2.0](https://www.apache.org/licenses/LICENSE-2.0).

## Gaze Studio 0.2

- [Dear ImGui 1.91.9b](https://github.com/ocornut/imgui), MIT, third_party/imgui/LICENSE.txt.
- [ImGuizmo](https://github.com/CedricGuillemet/ImGuizmo), MIT, third_party/ImGuizmo/LICENSE.
- [Lua 5.4.8](https://www.lua.org/), MIT, third_party/lua/readme.html and lua.h.
- [JSON for Modern C++ 3.12.0](https://github.com/nlohmann/json), MIT, third_party/nlohmann/LICENSE.MIT.
- DejaVu Sans regular and bold, studio/fonts/LICENSE.
- The demo uses an original synthesized stereo cue. The generator is in tools/score.py. FFmpeg and NumPy are optional external tools and are not bundled.

## Vesper Pass 0.3

The GT body, wheels, lighting fixtures, terrain and track were built for this project. The forest uses the fir cards from Solis with separate fluted trunk geometry. The map reuses Rock Moss Set 01, Aerial Rocks 02, Rock Ground 02 and Belfast Sunset Pure Sky listed above. Additional diffuse and normal maps are from Poly Haven under CC0.

- [Asphalt 02](https://polyhaven.com/a/asphalt_02)
- [Pine Bark](https://polyhaven.com/a/pine_bark)
- [Grass Ground](https://polyhaven.com/a/grass_ground)

The engine, exhaust, road, collision and rain sounds are synthesized in drive/Audio.cpp. Playback and WAV output use [miniaudio 0.11.21](https://github.com/mackron/miniaudio/tree/0.11.21), public domain or MIT-0. See the notice at the end of third_party/miniaudio.h. The Studio film uses the original Solis cue at a slower tempo.

## Graphics preview
Atelier and Salvage use original generated geometry and the existing Vesper GT.
The generators reuse the CC0 Weathered Planks and Asphalt 02 textures credited above.

## 0.4 preview

Jolt Physics v5.3.0 by Jorrit Rouwe and contributors, MIT. Source and copyright notice in third_party/jolt. See https://github.com/jrouwe/JoltPhysics/tree/v5.3.0.

Impact hall, crate components and individual yard props are procedural geometry from tools/lab.py. Wood and asphalt scans reuse the weathered_planks and asphalt_02 images embedded in the existing Solis and Vesper scenes. Source and asset terms remain unchanged.

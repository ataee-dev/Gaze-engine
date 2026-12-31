# Renderer audit and milestones · 7dee273

* Build first. The three targets compile the same GLAD, codecs and renderer three times. Share a static library. Display already has GLFW/WGL and Linux EGL paths. Runtime already loads DLLs with LoadLibraryW. Keep miniaudio and the plugin ABI. Pin GLFW, stage licenses and exercise the player independently from Studio.
* Instrument before changing passes. Renderer.cpp uploads visible instances per pass, sorts every lamp, invalidates the outdoor shadow and mirror every frame and reads screenshots synchronously. Separate CPU submission from asynchronous GPU times. The headless software rasterizer cannot justify a clustered GPU architecture decision.
* Map.cpp requires an embedded GLB and loses metallic, occlusion, emission and alpha. Both surface shaders use scalar Fresnel. Separate sRGB and data samplers, share BRDF code and preserve simulation material semantics. The lodge lights and vehicle reflections are scene-specific. Reduce dependence on names.
* The shadow projection covers a fixed box and moves continuously with the car. Stabilize it, then measure cascade costs. The reflection cache assumes static skies. The existing weather model drives surface state and waves. Keep these inputs and the Lua timeline intact.
* Post currently softens all edges. Add selective edge AA and scalable depth shading. Test on identical camera paths before adding history buffers. Expose budgets in Studio and serialize with defaults.
* Stage portable artifacts separately from validation. A Windows driver test and hardware profiling remain release gates.

## 0.3.1 preview implementation

The OpenGL 4.5 forward renderer is shared between the gallery, Vesper, Studio and the timeline player. The application interface remains Renderer. The high quality path records additional surface data in a second floating-point render target. Framebuffers persist across frames of the same size and format. The shader loader expands a small set of shared GLSL modules and reports compilation failures. Failed renderer construction releases allocated GL objects.

### Opening a project

Run from the installation directory. On Windows use the included Edit-Atelier.cmd, Edit-Salvage.cmd or Edit-Vesper.cmd launchers. Camera keyframes in Studio have a Graphics section. The preset changes at the key, while occlusion strength, radius, contrast, vignette and water turbidity interpolate. A camera preset overrides the launch preset. Default inherits the launch configuration. Old format 2 projects load with defaults. The plugin ABI remains version 1.

```sh
./GazeEngine --map assets/Atelier.glb --project studio/projects/Atelier.gaze
./gaze-studio --map assets/Salvage.glb --project studio/projects/Salvage.gaze
./vesper --quality high --demo --weather rain --hour 17.8
./solis --quality ultra --size 1280 720 --capture Solis.png
```

The player loops the selected project, evaluates its Lua script and applies its scene transforms. Escape quits. Use the existing Vesper executable for interactive driving. The two new projects are authored demonstration environments. Their meshes, cameras and materials can be inspected with the supplied projects and generation sources. To regenerate from the repository root, use Python with NumPy and SciPy and run `python tools/showcase.py assets/Atelier.glb` and `python tools/showcase.py assets/Salvage.glb`. This replaces the matching GLB and .gaze files.

### Rendering budgets

| --quality | Directional shadow resolution | Lake reflection scale per axis | AO taps | FXAA | Depth refraction | Screen reflection steps |
|---|---:|---:|---:|---|---|---:|
| low | 512 | 1/4 | 0 | off | off | 0 |
| medium | 1024 | 1/3 | 6 | on | off | 0 |
| high | 1536 | 1/2 | 10 | on | on | 0 |
| ultra | 2048 | 1 | 16 | on | on | 20 |
| cinematic | 4096 | 1 | 24 | on | on | 36 |

Low through High use a single comparison shadow map with 3×3 PCF. Ultra and Cinematic add four texel-snapped cascades with blended splits out to 180 m. Each uses an eight-tap blocker search and twelve-tap variable-radius filter. The original map still feeds Vesper fog. At 4096 the five depth maps alone can consume 320 MiB assuming four bytes per texel. Solis defaults to Cinematic, Studio, Vesper and the player to High. Use Low for initial compatibility checks.

The material pass evaluates a GGX distribution, correlated Smith visibility, Schlick RGB Fresnel, reduced diffuse energy and normal-variance roughness filtering. Color and emission textures use sRGB storage. The metallic/roughness and AO channels remain linear. Solis uses nine spherical harmonic coefficients projected from the bundled sky, and a roughness-dependent HDR mip chain approximates specular illumination. Vesper retains its analytic sky, weather and vehicle clear-coat styling. The general scene path adds up to 16 point contributions approximated from emissive mesh bounds or the legacy lodge lamps. No local light shadows are calculated.

The high quality water path snapshots opaque depth and radiance before rendering water. A refracted sample behind the water is attenuated by optical distance and wavelength. Perturbed planar reflection, shoreline foam and rain ripples are layered on top. Screen reflections march in view space and fade to the existing shading at rough surfaces, invalid intersections and screen edges. Depth-reconstructed SSAO is a screen composite. It may affect direct illumination. Spatial FXAA replaces the unconditional blur.

### Import and compatibility

Use --map with a matching project or omit --project to synthesize a default scene. The importer accepts triangles with positions and normals, optional indices, vertex colors, tangents, embedded GLB images, base64 images and relative glTF resources beneath the map directory. Textured primitives need untransformed UV0. The shader uses supplied tangent handedness and a derivative fallback. Metallic/roughness, occlusion, emission, alpha mask, normal scale, and numerical IOR, specular, clearcoat and emissive-strength factors are supported. Only trusted scripts, project files and DLLs should be loaded. The original Solis and Vesper maps retain scene-specific material names for effects.

### Builds and tests

Use CMake 3.21 or newer for presets. On Linux run ./build-linux.sh. For the preinstalled GLFW route run `cmake --preset linux -DBUNDLED_GLFW=OFF` first. The Linux tests use EGL. Build outputs live in out/linux. On Windows use PowerShell and Visual Studio 2022 with the C++ workload and Windows SDK. Run ./build-windows.ps1 to build and test or ./package-windows.ps1 to also create out/Gaze-Windows-x64.zip. GLFW 3.4 is fetched with a pinned SHA-256. Windows CI runs non-graphics tests and uploads the ZIP. NSIS packaging is available with `cpack -C Release -G NSIS` from out/windows with NSIS installed. CI, MSVC and the installer have not been executed in this Linux workspace.

The supplied Windows preview was cross-compiled using Debian 13 MinGW-w64 GCC 14 POSIX x86-64, static compiler runtimes and GLFW. The four PE applications and plugin import Windows system DLLs. No Wine dependency is included. For a comparable cross-build with the GNU tools on PATH run the following.

```sh
cmake -S . -B out/mingw -G Ninja -DCMAKE_SYSTEM_NAME=Windows \
  -DCMAKE_C_COMPILER=x86_64-w64-mingw32-gcc-posix \
  -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-g++-posix \
  -DCMAKE_RC_COMPILER=x86_64-w64-mingw32-windres -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_CXX_FLAGS_RELEASE="-O1 -DNDEBUG" -DCMAKE_C_FLAGS_RELEASE="-O1 -DNDEBUG"
cmake --build out/mingw
cmake --install out/mingw --prefix out/Gaze-Windows-x64
```

For validation use `ctest --test-dir out/linux --output-on-failure`, `out/linux/graphics-tests --map PATH/BoxTextured.gltf` with the Khronos sample and `out/linux/gaze-benchmark high 20`. Benchmark runs require the repository as working directory. They use 640×360, fixed camera, moving water, a warm-up frame and glFinish after each draw. CPU time includes driver submission. Delayed timer results are unavailable until a query completes and the first driver sample is discarded. Exclude row 0 from steady-state measurements.

### Release gates and remaining work

On native Windows 10 and 11 run config/validate.ps1 with a vendor OpenGL 4.5 driver, inspect the four PNGs, open each application interactively, check audio output, save and reopen camera keys, load Halation and run an export. Check non-ASCII paths and collect vendor-specific frame times before distribution. The UTF-8 manifest targets current Windows 10 and 11. Some path conversions still depend on the C runtime. No signing or public release was performed.

The current scope leaves a full render graph/RHI, clustered light assignment, motion vectors, temporal AA, temporal reflection filtering, hierarchical traversal, GTAO, diffuse probe volumes, baked GI, split-sum environment prefiltering, physical atmosphere LUTs, underwater optics and GPU terrain streaming for future work. There is no hardware ray tracing. The importer lacks animation, skinning, morphs, secondary UVs, KHR_texture_transform, blended transparency, per-material culling, generated MikkTSpace, texture compression and the complete material extension suite. Studio lacks a full texture/material graph, light and probe creation, and an in-app asset browser. The preview does not certify performance on consumer GPUs or readiness for shipping a commercial game.

## Validation results

All 12 Linux tests passed in the last run. Details are under [validation](validation/Linux-tests.log). Solis submitted 928,667 triangles with culling and 1,350,763 without it, producing identical PNGs. The Khronos BoxTextured sample imported with its external buffer and texture and also after conversion to base64 data URIs. The tests cover the supported subset of glTF only.

The four PE32+ x86-64 programs each produced a PNG using Wine, Mesa llvmpipe and OpenGL 4.5 in a virtual X display. Studio opened Atelier with Halation loaded. The player loaded Salvage. Vesper rendered in rain and wrote a one-second mono 48 kHz WAV with 48,000 frames. Decoding the file verified the duration. Physical audio playback and native Windows graphics remain unverified.

### Solis wall time on software rendering

These measurements use a fixed 640×360 view, 22 draws in the main pass, and five timed frames after one warm-up per setting. The benchmark synchronizes with glFinish. Raw results are in validation/benchmark-*.log. The first asynchronous GPU sample was invalid on this Mesa driver and is now discarded. A negative query value indicates no result yet.

| Quality | First draw, ms | Median of five subsequent draws, ms |
|---|---:|---:|
| Low | 2043.78 | 714.12 |
| High | 3069.72 | 836.30 |
| Ultra | 16435.60 | 1263.95 |

These CPU-rendered results are too slow for real-time play here. They cannot establish hardware GPU performance or a speedup over the original. The supplied before and after shots use the original and updated executables at 1280×720. Solis uses view 1. Vesper uses --demo --seconds 3 --weather rain. The original and updated cold Solis screenshots took 23.05 and 99.45 seconds respectively during concurrent builds or tests with different load. Use the dedicated benchmark for reproducible measurements.

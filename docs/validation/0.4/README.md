# Gaze 0.4 preview validation

The Linux Release build used GCC 14 and Mesa 25.0.7 llvmpipe with a four-CPU quota. The Windows build was cross-compiled with MinGW-w64 GCC 14 POSIX and statically linked runtimes. Native MSVC, Windows 10 and 11, physical GPUs, live input and speaker playback were unavailable. No versioned GitHub release was created.

All 14 Linux CTest cases passed, including collision and rewind, two-frame export, shader execution, physics impact, plugin load, driving, audio generation and visibility equivalence. BoxTextured.gltf and a data-URI variant loaded with one primitive and one image each. The GL tests exercise rendering and check for errors. They do not measure TAA ghosting or establish photometric accuracy.

The Windows PE64 graphics, studio-runtime and physics tests passed under Wine 10. Solis, Vesper with traffic, GazeStudio with the Halation DLL, GazeEngine and PhysicsDemo captured nonblank frames. Vesper also produced one second of 48 kHz PCM. The NSIS 3.11 x64 installer ran silently in the test prefix. All 58 staged files matched the installed files byte for byte. The installer and apps are unsigned. The NSIS build and Wine smoke run were separate from GitHub Actions.

| Linux measurement | Conditions | Result |
|---|---|---|
| Physics without simultaneous builds | 10,000 static tiles, 1,000 active boxes, two worker threads | 3.04 ms median, 6.70 ms p95 |
| Same test with concurrent compilation and rendering | Same scene and number of ticks | 12.55 ms median, 51.90 ms p95 |
| Solis High, software OpenGL | 640 × 360, 22 draws in the main pass, six synchronized frames after a cold frame | 1,857.44 ms median wall time |

The physics timing excludes world setup, queries for the active count and rendering. The samples are short and sensitive to shared host load. See physics.txt and physics-loaded.txt. The Solis benchmark results are in renderer-idle.txt and the run with competing jobs in renderer.txt. These CPU renders are far too slow for real-time play here. The clip was recorded offline at Medium before the depth-of-field mix adjustment and addition of the separate Salvage mode. Render throughput on desktop GPUs remains unmeasured.

See ../../Preview04.md for usage, implementation scope and open items.

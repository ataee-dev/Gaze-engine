# Game development 0.6 acceptance log

STATUS.csv uses all 137 original IDs, including the individual product tests. Evidence paths are relative to this directory. The commit column is the implementation under test. Evidence is recorded after that revision. Only PASS means the stated checks ran successfully. IN_PROGRESS marks partial implementations or partial evidence.

## Order and scope

1. F01 captures the unchanged main revisions. F02 unifies CMake and dependencies. F03 checks the external consumer and CLI. F04 handles legacy files before F05 adds replay.
2. C01–C12 establish object identities, hierarchy, lifetimes, prefab and scene data, assets, timing and persistence. G01–G10 connect scripts, input and events.
3. S, X and E cover runtime systems, renderer checks and tools. Exercise features in ordinary projects, with no branches for game names in shared code.
4. P01–P04 are small games. P05 uses original art and fictional arcade controls. P06 requires the same unmodified host. B and V cover distribution and independent verification.

The supplied illustrated briefs are private visual guidance. Do not copy their images into builds. The engine is the sole renderer. Record native Windows and hardware graphics independently from Linux EGL and cross builds. Tests driven by synthetic actions are not manual controller tests.

## F01 baseline

Use sibling directories Gaze06 and BW06 at the two HEADs in runs/F01/heads.txt. The engine is the published 0.5 tree, distinct from the unpublished renderer evidence branch. The unmodified app tree builds its own src/Renderer.cpp, studio/src/Runtime.cpp, physics/World.cpp and GLSL. The engine builds cmake/GazeRenderer.cmake, studio/src, physics and drive. Both use vendored Lua and Jolt. The initial Breakwater checkout has zero CTest cases.

From their parent, make scratch/g06/base, copy runs/F01/*.sh there and run both build.sh then replay.sh. Provide the locally authorized Aurelia model at BW06/Aurelia/assets/F458.glb, excluded from both source and packages. See its register and hash in tools.txt. Fresh Ninja builds use -O1 -DNDEBUG for turnaround. No physical GPU is exposed. Windows CI failed upstream and is not counted as local evidence. build-all.log is refreshed after the remaining tests finish.

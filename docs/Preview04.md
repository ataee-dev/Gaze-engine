# Gaze Engine 0.4 preview

This build extends the 0.3.1 tree at d7cadcb. Linux and Windows share the C++20 engine, OpenGL 4.5 shaders, scene loader, Lua runtime and Studio. All runtime content lives locally. No account or network is required to play.

## Try it

Run from the extracted directory with a current desktop OpenGL driver.

| Windows | Linux | What to try |
|---|---|---|
| PhysicsDemo.exe | ./PhysicsDemo | Aim at the middle of the stack and click to fire. Watch the cable swing. |
| Play-Salvage.cmd | ./PhysicsDemo --salvage | Pick up, drag, throw and stack loose objects in the yard. |
| Edit-Lab.cmd | ./gaze-studio --map assets/Lab.glb --project studio/projects/Lab.gaze | Inspect the striker and crate colliders. Play the scripted impact. |
| Vesper.exe --weather rain --traffic | ./vesper --weather rain --traffic | Drive on wet pavement with four scripted pace cars. |
| Solis.exe | ./solis | View the fjord at sunset. |

PhysicsDemo uses mouse look, WASD, E/Q for height and the centre of the window for aiming. Hold the right button to grab a dynamic object within 12 m. C pulls it closer and F pushes it away. Left click throws a held object or fires a projectile. Space pauses, N advances one tick when paused and R recreates the world. Escape exits. The camera flies freely.

The interactive demo fires on demand. Capture mode fires automatically at 0.2 s from the rear of the stack, or from the camera in Salvage. The standalone Lab.gaze project demonstrates Lua, colliders and ordinary rigid bodies. Fracture and the pendulum live in PhysicsDemo.

## Rendering

* A 12 by 12 split-sum lookup table uses 256 GGX samples per cell. Existing HDR mip levels and diffuse spherical harmonics still supply environment radiance. This is a partial IBL implementation. The specular source still needs GGX-prefiltered cubemaps.
* View and object transforms from the preceding draw feed a velocity and predicted-depth attachment. High and above use Halton jitter, reprojection, depth rejection, neighbourhood bounds and adjustable sharpening in display space. Cuts, rewinds, resizes and instance count changes invalidate history. FXAA covers Medium and the first temporal frame. Independent history for animated vertices, stable identifiers for reordered instances and dedicated temporal reflection denoising remain open.
* Medium uses spiral SSAO. Higher presets integrate the visible angular extent of paired horizons in view slices. The occlusion term attenuates the estimated diffuse indirect component. Bent normals and a dedicated bilateral and temporal AO filter remain open. Ultra and Cinematic refine SSR crossings with five bisection steps. The existing planar and environment fallbacks remain.
* An analytic approximation of air mass, Rayleigh and Mie phase functions and a wind-advected 3D density field provide scattering and clouds. Medium, High and Ultra use 4, 8 and 14 cloud samples. Low bypasses the volume. The driving sky follows time and weather. Solis retains its authored HDR sunset. This implementation has no atmospheric multiple-scattering LUT or froxel fog.
* Set cloud density, wind multiplier, temporal AA and sharpness in Studio's Graphics panel. Exposure, colour, AO and other existing controls remain. The renderer avoids the lake mirror draw in dry scenes without water geometry.

## Simulation

Jolt Physics v5.3.0 is vendored under third_party/jolt and built statically by default. See licenses/Jolt.txt in the distribution. The wrapper is in physics/World.hpp. Units are metres, kilograms and seconds. Use one simulation owner thread. Contact callbacks on Jolt workers copy data under a lock. Inspect events after step returns, before advancing again. Contact events are per subshape pair. Identifiers expire on removal.

* The C++ layer supports static, kinematic and dynamic motion, CCD, sensors, 8-bit collision groups and masks, materials, forces, torque, impulses, gravity, buoyancy, spring dragging and sleeping. It supports point, fixed, hinge, slider, distance, spring and limited six-axis constraints. Axes and six-axis bounds use defaults. Ray and sphere sweeps and exact sphere overlaps are available.
* A box uses half extents. A sphere uses X as radius. Cylinder and capsule use X as radius and Y as half cylinder height. Compound shapes use points as offsets for uniform box children. Convex hulls take local points. Static mesh input uses triangle triples. Static heightfields take a square array of at least 8 by 8 samples and XYZ spacing in half.
* The lab runs at 120 Hz, with interpolated display poses. A closing speed above 6 m/s on contact replaces an 18 kg crate with six panels and 36 individual cargo pieces of equal total mass. Pieces inherit linear velocity and receive a radial spread. This is authored fracture with an approximate breakup impulse. It does not simulate material stresses, exact energy conservation or arbitrary mesh cutting.
* The Salvage variant swaps the grouped props for individual rigid drums, tyres, refrigerators and washing machines. Vehicle wrecks, bins and the warehouse have simple static collision proxies. Decorative scraps and lights are visual only.
* Projects remain format 2. A missing collider defaults to disabled. The root actor inspector exposes four primitive shapes, motion type, mass, damping, friction, restitution, filters, sensor and CCD. Position is the collider centre. Detach child actors first. Use a single instance for an individual mesh. Scale is applied at body creation. Dynamic motion owns the transform, kinematic bodies follow the sampled timeline. Stop and restart after changing transforms. Backward seeking resets simulation. The Studio runtime caps catch-up at 0.5 s per evaluation. Scrubbing does not reconstruct the earlier physics history.

Lua functions are available in scene callbacks when physics is enabled. impulse(id,x,y,z) changes momentum, force(id,x,y,z) applies a force over the current frame's steps and velocity(id) returns three components. raycast(x,y,z,dx,dy,dz) takes a displacement and returns actor ID and fraction or nil. on_collision(a,b,phase,speed) receives enter and exit. Example scripts live in studio/projects/Lab.gaze.

## Reproduction and tests

Use ./build-linux.sh or ./build-windows.ps1 with the matching CMake preset. Packaging on Windows uses ./package-windows.ps1 and NSIS 3.11 or newer. The installer targets the current user, creates Start Menu links and retains bundled projects and scripts on uninstall. Back up edits before installing again. -DGAZE_PHYSICS=OFF omits the simulation and demo for legacy builds. The standard packaging script expects the full build.

From the repository root with a Linux build under out/linux, run the following.

```sh
ctest --test-dir out/linux --output-on-failure
out/linux/physics/physics-tests bench
out/linux/gaze-benchmark high 6
mkdir -p renders/impact
out/linux/PhysicsDemo --seconds 0 --frames 72 --fps 30 --quality medium --size 768 432 --capture renders/impact
ffmpeg -framerate 30 -i renders/impact/%d.png -c:v libx264 -pix_fmt yuv420p -crf 15 renders/impact.mp4
```

The physics benchmark times World::step alone after ten warm-up ticks per fresh stack, over three runs of forty ticks. It checks all 1,000 boxes remain active while they settle on 10,000 static tiles. The graphics benchmark synchronizes with glFinish. Record driver, hardware, scene, resolution, quality and cold frame separately. No mid-range GPU frame-rate target is certified.

## Remaining work

This preview preserves the original Vesper vehicle model. Pace cars are visual and have no collision or AI. Jolt wheel suspension, drivetrains, rollover, cargo, playable characters, ragdolls, cranes, forklifts, motors and soft bodies remain future gameplay work. The runtime still uses the actor hierarchy. A general ECS, component/prefab authoring, constraint editor, collider debug draw and full game exporter remain open.

Rendering work still includes a dependency-aware render graph, a multi-backend device interface, clustered lighting, local shadow maps, more complete GI, probe tools, advanced material extensions, animation import, streaming, GPU-driven LOD and culling, adaptive resolution, auto-exposure, SMAA and remaining cinematic effects. Legacy material names still select some scene effects. See docs/Upgrade.md for earlier limitations. No hardware ray tracing or vendor-specific upscaler is claimed.

Native Windows testing with current AMD, Intel and NVIDIA drivers, MSVC CI execution, controller input, audio device checks and extended stability runs are release gates. Run config/validate.ps1 on Windows and visually inspect every saved frame. A successful cross-build or software render alone does not establish hardware support.

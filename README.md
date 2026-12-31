# Gaze Studio 0.6 development preview

**[Download Studio for Windows and Linux](https://github.com/ataee-dev/Gaze-engine/releases/download/v0.6.0-preview/Gaze-Studio-0.6.zip)** · [Engine source and checksums](https://github.com/ataee-dev/Gaze-engine/releases/tag/v0.6.0-preview) · [Games, videos and editable projects](https://github.com/ataee-dev/Gaze-Breakwater/tree/main/projects)

![Gaze Studio 0.6 with Coastal Skies](validation/game06/runs/Coastal/studio.jpg)

Extract the full archive and launch `Studio.cmd` on Windows or `sh Studio.sh` on Linux x86-64. OpenGL 4.5 is required. The bundled samples also serve as engine regression fixtures.

[Getting started in Persian](docs/Studio-06-fa.md) · [C++ and Lua SDK](docs/GameSDK.md) · [Editable games](samples/game06) · [Acceptance ledger](validation/game06/STATUS.csv)

Build the Studio and CLI from this source tree. The versioned preview uses game projects in format 3, reads format 2 and supplies one runtime for all five samples. In Studio, open Project, choose a sample and press F5. The Windows binaries are cross-built. Native Windows verification, manual controls, GPU measurements and remaining feature work are tracked separately. Earlier links below refer to the previous published builds.

# Gaze Studio 0.5 Preview

ویرایشگر، موتور اجرایی، انیمیشن، Lua، فیزیک Jolt، افکت‌های ذره‌ای و SDK افزونه.

[Release and downloads](https://github.com/ataee-dev/Gaze-engine/releases/tag/v0.5.0-preview) · [راهنمای فارسی](docs/Studio-fa.md) · [Developer guide and limitations](docs/Studio-05.md) · [Complete renderer gallery](docs/gallery/README.md)

| Download | Start after extracting the entire ZIP |
| --- | --- |
| [Studio + players for Windows and Linux x64](https://github.com/ataee-dev/Gaze-engine/archive/refs/tags/portable-Studio-0.5-rc1.zip) | Windows `Studio.cmd`, Linux `sh Studio.sh` |
| [Aerofoil game for Windows x64](https://github.com/ataee-dev/Gaze-engine/archive/refs/tags/portable-Aerofoil-Windows-rc1.zip) | `Play.cmd` |
| [Aerofoil game for Linux x64](https://github.com/ataee-dev/Gaze-engine/archive/refs/tags/portable-Aerofoil-Linux-rc1.zip) | `sh Play.sh` |
| [Engine and editor source](https://github.com/ataee-dev/Gaze-engine/archive/refs/tags/v0.5.0-preview.zip) | CMake, C++20 |

OpenGL 4.5 and x86-64 are required. Linux builds were tested on Debian 13. Windows binaries were cross-compiled with MinGW GCC 14 and have not been run on native Windows. The GitHub Linux workflow passed. The native Windows packaging workflow failed and still requires investigation. This is a developer preview. Nine selected integration tests passed. Hardware GPU budgets and the remaining renderer upgrade acceptance checks are open. Linux users opening the Studio executable directly may need `chmod +x gaze-studio GazeEngine`.

The downloads above are versioned GitHub repository archives. Release attachment uploads returned HTTP 401, so the binaries are distributed through dedicated immutable tags.

## Studio and game

![VFX editor](screenshots/0.5/Gaze-Studio-VFX.png)

![Model import and clip controls](screenshots/0.5/assets.png)

![Native plugin panel](screenshots/0.5/plugins.png)

![Portable project builds](screenshots/0.5/export.png)

![Aerofoil gameplay capture](screenshots/0.5/airgame.png)

Use Project to create a scene, Assets to import GLB or glTF and preview embedded clips, Scene to edit actors and colliders, Lua to apply scripts, VFX to tune emitters and Export to build a standalone player. Use WASD or arrows in Aerofoil and hold Space for boost. The native SDK provides frame, panel, script command, physics and render callbacks. Read the guide for compiler compatibility and extension limits.

## Renderer environments

![Atelier](screenshots/0.5/atelier.png)
![Caldera](screenshots/0.5/caldera.png)
![Vesper](screenshots/0.5/vesper.png)
![Aurelia](screenshots/0.5/aurelia.png)

[Browse every published renderer capture](docs/gallery/README.md). These include debug buffers, feature comparisons and earlier renderer output. The Aerofoil model was generated for the project. Verify individual asset licenses before redistributing imported models. Upstream asset and dependency notices remain included.

---

# Gaze Engine 0.4 Preview

**[Windows installer · نصب ویندوز](https://github.com/ataee-dev/Gaze-engine/releases/download/v0.4.0-preview/Gaze-Setup-x64.exe)** · [Windows portable](https://github.com/ataee-dev/Gaze-engine/releases/download/v0.4.0-preview/Gaze-Windows-x64.zip) · [Linux x64](https://github.com/ataee-dev/Gaze-engine/releases/download/v0.4.0-preview/Gaze-Linux-x64.zip) · [Release notes and checksums](https://github.com/ataee-dev/Gaze-engine/releases/tag/v0.4.0-preview)

OpenGL 4.5 is required. Extract the entire portable archive before running a demo. The preview binaries are unsigned.

**[Watch the impact clip · ویدئوی تخریب](https://raw.githubusercontent.com/ataee-dev/Gaze-engine/main/screenshots/Impact.mp4)** · [Controls and features](docs/Preview04.md) · [راهنمای فارسی](packaging/Guide-fa.txt) · [Test results](docs/validation/0.4)

[![Impact Hall · Two steel crates break apart under a projectile strike](screenshots/0.4/Impact.gif)](https://raw.githubusercontent.com/ataee-dev/Gaze-engine/main/screenshots/Impact.mp4)

Fire a projectile into the stack in **Impact Hall**. Each broken crate releases six metal panels and 36 cargo pieces. Jolt Physics simulates the bodies at 120 Hz. The clip was recorded offline in Gaze.

در **سالن برخورد** به جعبه‌ها شلیک کنید یا در **محوطهٔ ضایعات** بشکه‌ها و لاستیک‌ها را بردارید و پرتاب کنید. با کلیک راست جسم را بگیرید و با کلیک چپ پرتاب کنید. برای بازنشانی صحنه کلید R را بزنید.

| Scene | Windows | Linux |
| --- | --- | --- |
| Impact Hall · تخریب | `PhysicsDemo.exe` | `./PhysicsDemo` |
| Salvage · ضایعات | `Play-Salvage.cmd` | `./PhysicsDemo --salvage` |
| Vesper · جادهٔ بارانی | `Vesper.exe --weather rain --traffic` | `./vesper --weather rain --traffic` |
| Studio · ویرایشگر | `Edit-Lab.cmd` | `./gaze-studio --map assets/Lab.glb --project studio/projects/Lab.gaze` |

## Rendered in Gaze · تصاویر واقعی موتور

[Download the offline comparison gallery · مقایسهٔ تصویری نسخه‌های ۰٫۳٫۱ و ۰٫۴](https://github.com/ataee-dev/Gaze-engine/releases/download/v0.4.0-preview/Gaze-0.4.html)

| Vesper Pass · باران | Solis Fjord · غروب |
| --- | --- |
| [![Wet road and pace cars](screenshots/0.4/Vesper.png)](screenshots/0.4/Vesper.png) | [![Sunset over the fjord](screenshots/0.4/Solis.png)](screenshots/0.4/Solis.png) |
| **Salvage · محوطهٔ ضایعات** | **Atelier · نورپردازی داخلی** |
| [![Interactive salvage yard](screenshots/0.4/Salvage.png)](screenshots/0.4/Salvage.png) | [![Interior lighting](screenshots/0.4/Atelier.png)](screenshots/0.4/Atelier.png) |
| **Impact Hall · برخورد** | **After the strike · فروپاشی** |
| [![Projectile impact](screenshots/0.4/Impact.png)](screenshots/0.4/Impact.png) | [![Falling crates](screenshots/0.4/Collapse.png)](screenshots/0.4/Collapse.png) |
| **Vesper GT · خودرو** | **Gaze Studio · پروژهٔ فیزیک** |
| [![Vesper in the storm](screenshots/0.4/Storm.png)](screenshots/0.4/Storm.png) | [![Lab project in Studio](screenshots/0.4/Studio.png)](screenshots/0.4/Studio.png) |

**Preview limitations** — The four pace cars follow scripted paths without collisions. The 14 Linux tests passed. Windows x64 binaries were exercised under Wine with software OpenGL. Native Windows GPU testing remains open.

## Vesper Pass · رانندگی

[Graphics preview 0.3.1 · Build, scenes, tests and limitations](docs/Upgrade.md) · [راهنمای بستهٔ ویندوز](packaging/Guide-fa.txt)

[![Vesper GT on the mountain road · مسیر کوهستانی](screenshots/Vesper-GT.jpg)](screenshots/Vesper-4K.jpg)
<a href="screenshots/Vesper-Rain.jpg"><img src="screenshots/Vesper-Rain.jpg" alt="Rain · باران" width="49%"></a>
<a href="screenshots/Vesper-Snow.jpg"><img src="screenshots/Vesper-Snow.jpg" alt="Snow · برف" width="49%"></a>
<a href="screenshots/Vesper-Drive.jpg"><img src="screenshots/Vesper-Drive.jpg" alt="Time trial · زمان‌گیری" width="49%"></a>
<a href="screenshots/Vesper-Lake.jpg"><img src="screenshots/Vesper-Lake.jpg" alt="Lake · دریاچه" width="49%"></a>

[Gameplay with engine audio · فیلم رانندگی](https://raw.githubusercontent.com/ataee-dev/Gaze-engine/main/screenshots/Vesper-Pass.mp4) · [Studio film · فیلم سینمایی](https://raw.githubusercontent.com/ataee-dev/Gaze-engine/main/screenshots/Vesper-Cinematic.mp4) · [4K](screenshots/Vesper-4K.jpg) · [Map · نقشه](https://raw.githubusercontent.com/ataee-dev/Gaze-engine/main/assets/Vesper.glb) · [Night · شب](screenshots/Vesper-Night.jpg) · [Fog · مه](screenshots/Vesper-Fog.jpg) · [Guide · راهنما](docs/Drive.md)

Drive the Vesper GT through eight sectors around a mountain lake. Finish the 1.583 km circuit in 90 seconds including penalties. Wet roads and packed snow change the braking distance. The captures above come from Gaze running the track and car included here.

در **وسپر** با یک خودروی اسپرت دور دریاچه مسابقه می‌دهید. برای گذر از هشت بخش پیست ۱٬۵۸۳ متری، با احتساب جریمه‌ها ۹۰ ثانیه فرصت دارید. آسفالت خیس و برفی ترمزگیری و فرمان‌پذیری را تغییر می‌دهد. تصاویر و ویدئو با همین موتور و همین نقشه گرفته شده‌اند.

Run from the root on x86-64 Linux with OpenGL 4.5. Use W/S and A/D to drive, 1–4 for weather, T for the day cycle, C for cameras and H for help.

برای اجرای بازی در لینوکس ۶۴ بیتی دستور اول را بزنید. دستور دوم رانندگی خودکار در باران را اجرا می‌کند و دستور سوم پروژهٔ سینمایی را در ادیتور باز می‌کند.

```sh
./vesper
./vesper --demo --weather rain --hour 17.8
./gaze-studio --map assets/Vesper.glb --project studio/projects/Vesper.gaze
```

[![Keyframe the weather in Studio · تنظیم آب‌وهوا در ادیتور](screenshots/Vesper-Studio.jpg)](studio/projects/Vesper.gaze)

## Solis gallery · گالری سولیس

[![Solis Fjord at sunset — غروب دریاچه](docs/preview.jpg)](screenshots/Solis-4K.png)
<a href="screenshots/Gaze-Studio.png"><img src="screenshots/Gaze-Studio.png" alt="Gaze Studio · ویرایشگر" width="49%"></a>
<a href="screenshots/Solis-Ridge.png"><img src="screenshots/Solis-Ridge.png" alt="The ridge · کوهستان" width="49%"></a>

[Watch the cinematic · فیلم نمونه](https://raw.githubusercontent.com/ataee-dev/Gaze-engine/main/screenshots/Gaze-Cinematic.mp4) · [4K screenshot](screenshots/Solis-4K.png) · [Download the GLB map](https://raw.githubusercontent.com/ataee-dev/Gaze-engine/main/assets/Solis.glb) · [Studio guide](docs/Studio.md) · [راهنمای فارسی ادیتور](docs/Studio-fa.md) · [معماری و نقشهٔ راه](docs/Architecture-fa.md)

## Gaze Studio

Edit the scene with a transform gizmo, keyframe camera and object motion, run Lua 5.4 callbacks and load native plugins through a versioned C interface. The bundled project includes three camera shots, timed events and captions. Export a PNG sequence and SRT, then encode an MP4 with optional audio using FFmpeg.

در ادیتور **Gaze Studio** می‌توانید صحنه را تغییر دهید، دوربین و اشیا را با کی‌فریم حرکت دهید، اسکریپت Lua بنویسید و پلاگین بومی بارگذاری کنید. نمونهٔ سینمایی ۸ ثانیه‌ای با موسیقی و زیرنویس از همین پروژه رندر شده است.

```sh
./gaze-studio
./gaze-studio --project studio/projects/Fjord.gaze --plugin plugins/halation.so
```

[Object tools](screenshots/Object.png) · [Lua editor](screenshots/Lua.png) · [Plugin SDK](studio/sdk/Gaze.h) · [Studio tests](docs/Studio-tests.log) · [Original viewer](https://github.com/ataee-dev/Gaze-engine/tree/8cb6a657e767593986131942ff120c3f7eaba900)

## Solis Fjord

Gaze Engine is a C++20 and OpenGL 4.5 Core project. Its first scene, **Solis Fjord**, takes you past a lakeside cabin, timber pier and fir forest at sunset. The gallery shows actual captures from the renderer and editor. The GLB contains the geometry and textures. The sky, ripples, reflections, snow and atmospheric lighting use the included shaders and HDR environment.

The renderer groups repeated meshes with GPU instancing, culls bounding spheres against the camera frustum, caches static shadows and reuses the reflection buffer while the camera is stationary. In the first view, culling reduced submitted triangles from 1,350,763 to 928,667 with identical 640 × 360 PNGs on Mesa llvmpipe. See the [test log](docs/ctest.log) and [glTF validation report](docs/validation.json).

### Quick start

Run from the repository root. The bundled x86-64 Linux executables were built on Debian 13. Interactive mode requires X11 or XWayland. Linux screenshot mode uses surfaceless EGL.

```bash
./solis --balanced
./solis --capture lake.png --size 3840 2160 --view 1
```

Use the mouse to look around, WASD to move, Q/E to descend or rise and Shift to travel faster. Press 1–3 for camera presets, F12 to capture and Esc to exit. Omit `--balanced` for full-resolution reflections and a 4096² shadow map.

### Build and test

Use CMake 3.20+, a C compiler and a C++20 compiler. Linux x86-64 includes GLFW. Other builds use an installed GLFW package or fetch GLFW 3.4 at configure time. Windows builds require a driver supporting OpenGL 4.5 and have not been tested here.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel 4
ctest --test-dir build --output-on-failure
./build/gaze-studio
```

## نمایشگر نقشه

موتور **Gaze** با C++20 و OpenGL 4.5 ساخته شده است. در نقشهٔ «سولیس» می‌توانید دوربین را از اسکله تا بالای جنگل حرکت دهید. تصاویر بالای صفحه از خود برنامه گرفته شده‌اند. فایل GLB هندسه و بافت‌ها را دارد. برای دیدن بازتاب متحرک آب، مه، برف و نور غروب، نمایشگر همراه پروژه را اجرا کنید.

در نمای اول، حذف اجسام بیرون قاب تعداد مثلث‌های ارسالی را حدود ۳۱ درصد کاهش داد. دو تصویر آزمایشی با این قابلیت و بدون آن بایت‌به‌بایت یکسان بودند. این آزمایش با رندر نرم‌افزاری لینوکس انجام شده است.

برای حرکت از ماوس و کلیدهای WASD، برای تغییر ارتفاع از Q و E و برای افزایش سرعت از Shift استفاده کنید. کلیدهای ۱ تا ۳ نماهای ثابت را انتخاب می‌کنند و F12 تصویر ذخیره می‌کند. دستورهای ساخت و رفع مشکلات در [Studio guide](docs/Studio.md) · [راهنمای فارسی ادیتور](docs/Studio-fa.md) آمده‌اند.

[Asset credits and dependency licenses · منابع و مجوزها](docs/Credits.md)

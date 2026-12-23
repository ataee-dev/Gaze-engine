# Gaze Engine · Studio 0.2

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

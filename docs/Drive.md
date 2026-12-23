# Vesper Pass · راهنمای رانندگی

## شروع بازی

بستهٔ اجرایی برای لینوکس x86-64 با OpenGL 4.5 ساخته شده و برای نمایش پنجره به X11 یا XWayland نیاز دارد. در پوشهٔ بازی دستور `./vesper` را اجرا کنید. اگر مجوز اجرا هنگام استخراج از بین رفت، ابتدا `chmod +x vesper` را بزنید. برای تماشای رانندگی خودکار از `./vesper --demo --cycle` استفاده کنید.

هدف، طی کردن یک دور پیست کوهستانی در ۹۰ ثانیه است. با اولین گاز، زمان‌گیری شروع می‌شود. در هشت بخش پیست از کنار پرچم‌ها عبور کنید. تماس با گاردریل ۰٫۶۵ ثانیه و برگرداندن خودرو به مسیر پس از شروع دو ثانیه جریمه دارد. بهترین زمان رانندگی دستی در فایل `vesper-best.txt` در پوشهٔ بازی ذخیره می‌شود.

| کلید | عملکرد | Control |
|---|---|---|
| W / S | گاز و ترمز | Accelerate and brake |
| A / D | فرمان | Steer |
| Space | ترمز دستی | Handbrake |
| R / Enter | بازیابی خودرو و شروع دوباره | Recover and restart |
| 1 / 2 / 3 / 4 | صاف، بارانی، برفی، مه‌آلود | Clear, rain, snow, fog |
| T / J / K | چرخهٔ شبانه‌روز، عقب و جلو بردن ساعت | Toggle cycle, earlier, later |
| C / F / F12 | تغییر دوربین، نمایش اطلاعات، ذخیرهٔ تصویر | Next camera, toggle HUD, save PNG |
| M / H / P / Esc | صدا، راهنما، مکث و خروج | Mute, help, pause, quit |

برای دیدن اثر باران و برف، هنگام حرکت وضعیت هوا را تغییر دهید. به بازتاب نور روی آسفالت، رد چرخ‌ها و تفاوت مسافت توقف دقت کنید. هر چرخهٔ کامل شبانه‌روز حدود ۲۰۰ ثانیه طول می‌کشد. دوربین‌های ۱ تا ۸ به ترتیب تعقیبی، عقب چپ، جلو، جانبی، هوایی، روی کاپوت، عقب راست و روی دریاچه‌اند. در نماهای بیرونی ممکن است درخت یا صخره بین دوربین و خودرو قرار بگیرد.

## Play and capture

Run on x86-64 Linux from a writable game folder. The supplied binaries were built on Debian 13. Interactive play uses X11 or XWayland and OpenGL 4.5. Headless PNG export uses EGL. There is one GT and one 1,583.25 m circuit. Beat 90 seconds across eight sectors. Rail contact adds 0.65 s. Recovery adds 2 s once the race has started. Enter exits demo mode and restarts the lap. Demo times are excluded from the personal best.

```sh
./vesper
./vesper --demo --weather snow --hour 11 --camera 3
./vesper --demo --weather rain --hour 21 --camera 1 --mute
./vesper --full --meters 615 --seconds 2 --hour 16.3 --no-hud --size 3840 2160 --capture sunset.png
./vesper --demo --weather rain --seconds 4 --frames 120 --fps 24 --capture take
./vesper --demo --weather rain --seconds 4 --frames 120 --fps 24 --wav take.wav
python tools/movie.py take drive.mp4 --audio take.wav
```

A positive `--meters` offset starts the demo at a point on the circuit. `--seconds` advances the simulation before capture. The default shadow map is 1536² with half-size lake reflections. `--full` uses 4096² shadows and full-size lake reflections. The wet-road reflection uses half resolution. For the eight-second driving film, run `python tools/pass_movie.py ./vesper renders/showcase drive-demo.mp4` from the full source package with Python 3.10+, NumPy and FFmpeg. Use a fresh output directory.

## Studio · ادیتور

```sh
./gaze-studio --map assets/Vesper.glb --project studio/projects/Vesper.gaze
./gaze-studio --map assets/Vesper.glb --project studio/projects/Vesper.gaze --export film --fps 20 --size 960 540
python tools/score.py theme.wav
ffmpeg -i theme.wav -af "atempo=0.666667,apad" -t 12 pass.wav
python tools/movie.py film pass.mp4 --audio pass.wav
```

در بخش **Camera → Weather** زمان روز و شدت بارش، مه، خیسی و پوشش برف را برای هر کی‌فریم تنظیم کنید. در پروژهٔ ۱۲ ثانیه‌ای، خودرو ثابت و حرکت دوربین و تغییرات هوا قابل ویرایش‌اند. در بازی، خیس شدن و نشستن برف به گذر زمان وابسته است. در ادیتور این مقادیر مستقل‌اند تا بتوانید مثلاً جاده را بعد از قطع باران هم خیس نگه دارید.

Use the Camera inspector to keyframe outdoor conditions. Lua can override them per frame. The hour is in the range 0–24 and each remaining field is in the range 0–1. Studio uses authored wetness and cover so scrubbing is repeatable. Driving dynamics, impact ripples and the live tyre marks run in the game.

```lua
function on_frame(t, dt, duration)
    local f = math.min(t / duration, 1)
    weather(16 + 3*f, f, 0, 0.15*f, math.min(1, f*2), 0)
end
```

## Model and limits · مدل و محدودیت‌ها

- The road and driving model share 1,024 samples. The 120 Hz bicycle model constrains travel to the circuit. Grip, lateral load, grade, braking, drag, guardrail contact and wheel motion affect the ride. It has forward driving only. Body roll and pitch are approximations. The dashboard gear and engine note follow speed.
- The 128² damped height field updates at 60 Hz. Rain and wheel impulses disturb a tiled surface. Three wind waves displace the lake mesh. Separate planar mirrors approximate the lake and wet asphalt near the car. Reflections can diverge from more distant bends.
- A moving cloud field, altitude-dependent haze and shadow samples approximate atmospheric scattering. Rain, snow, exhaust and spray use particles. The fir canopies use intersecting cards with modeled trunks near the road. Distant trees and rocks use distance culling.
- The engine processes the Vesper material names. A generic glTF viewer displays the base model and textures. The game and Studio add weather, lights, water and paint shading.
- To regenerate the map, use `python tools/vesper.py rebuilt.glb` with NumPy and SciPy in the full repository. This reads the bundled GLB textures and mesh inputs, and writes a matching `rebuilt.track`.

این نسخه یک بازی رانندگی آرکید با حرکت رو به جلو در مسیر مشخص است. زاویهٔ بدنه و لغزش چرخ‌ها تقریبی‌اند. آب با ارتفاع سطح و موج مدل شده است و شبیه‌سازی حجمی جریان، فشار یا سیلاب ندارد. برای مه و دود از نمونه‌برداری نور و ذرات استفاده می‌شود. تاج درختان با صفحات بافت‌دار و تنه‌های نزدیک با هندسهٔ سه‌بعدی ساخته شده‌اند. نورپردازی و افکت‌های متحرک را در خود موتور ببینید.

### Checks

The automated driver starts at rest. The braking check starts separately at 17 m/s and measures progress along the track. These are simulation results on this circuit.

| Surface | Braking distance | Demo lap | Penalty |
|---|---:|---:|---:|
| Dry | 11.32 m | 71.05 s | 0 s |
| Rain | 14.33 m | 79.87 s | 0 s |
| Snow | 19.67 m | 96.72 s | 0 s |

[CTest output](Vesper-tests.log) · [glTF validation](Vesper-validation.json) · [Credits](Credits.md)

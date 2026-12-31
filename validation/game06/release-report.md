# گزارش پیش‌نمایش Gaze Studio 0.6

این خروجی برای توسعه و آزمون است. ۱۳۷ معیار بستهٔ توسعه با شناسه‌های اصلی در `STATUS.csv` آمده‌اند. ۲۱ معیار تأیید شده، ۸۵ معیار بخشی از پیاده‌سازی یا آزمون را گذرانده‌اند، ۲۱ معیار هنوز شواهد سرتاسری ندارند و ۱۰ معیار به‌دلیل محدودیت محیط مسدودند. تعداد تست‌های نرم‌افزار با تعداد معیارهای محصول متفاوت است.

## دریافت و اجرا

- محتوای کامل بستهٔ Studio را استخراج کنید. در لینوکس از `sh Studio.sh` و در ویندوز از `Studio.cmd` استفاده کنید. پنج پروژه در پنل Project و در پوشهٔ `samples/game06` قرار دارند. کلیدهای F5، F6 و F7 اجرا یا توقف، مکث و پیشروی تک‌گام را کنترل می‌کنند.
- در پوشهٔ هر بازی مستقل از `sh Play.sh` یا `Play.cmd` استفاده کنید. Enter برای شروع، P برای مکث، K برای ذخیره و L برای بارگذاری از منو است. کنترل هر بازی در `README-fa.md` بسته و `docs/Studio-06-fa.md` سورس آمده است.
- بستهٔ پروژه‌های قابل ویرایش را با همان ساختار پوشه کنار Studio باز کنید. پنج فایل پروژه، اسکریپت‌های Lua، سازندهٔ مدل‌ها و بازپخش‌های آزمایشی همراه آن است. پیش از تولید مجدد با `author.py` از تغییرات شخصی نسخهٔ جدا بگیرید.
- گالری `Showcase-fa.html` شامل تصویر و فیلم است و پس از دانلود کامل به اینترنت نیاز ندارد. صدا از میکسر خود موتور گرفته شده است. هر فیلم یک مسیر ورودی از پیش ثبت‌شده با ۶۰ گام شبیه‌سازی در ثانیه و ۱۲ فریم ضبط‌شده در ثانیه است. این نرخ به عملکرد لحظه‌ای سیستم اشاره ندارد.

## شواهد

مسیرهای جدول نسبت به `validation/game06` در بایگانی شواهد و سورس هستند.

| بررسی | نتیجه | مسیر |
|---|---|---|
| رگرسیون لینوکس | ۸۱ از ۸۱ موتور، ۲ از ۲ Breakwater و ۸ پروژهٔ قدیمی در رفت‌وبرگشت قالب | `runs/Results/new-full.log`، `runs/Preview/bwrev.log` و `runs/Preview/ship-migrate.log` |
| بسته‌های تحویل | بررسی محتوای ۱۰ مانیفست، برابری پخش‌کنندهٔ هر سیستم بین پنج بازی و Studio و اجرای هر پنج بازی از ZIP استخراج‌شدهٔ لینوکس | `runs/Results/new-archives.log` |
| ذخیره و خطا | پنج بارگذاری مستقل مرحله، تنظیمات، بازیابی نسخهٔ پشتیبان و خطای کنترل‌شدهٔ مدل گمشده | `runs/Results/new-portable.log` و پوشهٔ هر بازی |
| خطای ثبت دوبارهٔ برد | در نسخهٔ قبلی بازکردن نتیجهٔ فرود برد دوم می‌ساخت. پس از اصلاح هر پنج نتیجه ثابت ماندند و شروع دوباره رکورد را حفظ کرد | `runs/Preview/old-results.log` و `runs/Results/new-results.log` |
| سناریوهای تکمیلی | بازشدن دوبارهٔ در، شرط سه بلور و گفت‌وگو، ۱۲ دروازه و مکث ۱۰ ثانیه‌ای، ۱۰ دور با ۱۰۰ ذره، فرود در سه سطح کیفیت | `runs/Results/new-scenarios.log` و `scenarios/` |
| تصاویر و صدا | پنج فیلم، فریم‌ها، ورودی‌ها، مشخصات جریان صوتی و تصویری | `runs/Preview/media.json` و پوشهٔ هر بازی |
| مقایسه | روز و شب، موج، سطح کیفیت، طوفان و خیس‌شدن باند در گام‌های متناظر | `runs/Preview/optics/compare.log` و `before-jet/` |

فیلم‌ها، مقایسه‌های بصری و اندازه‌گیری‌های اولیه برای نسخهٔ `9094864` هستند. تنها تغییر اجرایی بعدی، اصلاح بارگذاری نتیجه در Lua در `1a56644` است. برای این نسخه خروجی‌ها دوباره ساخته و آزمون‌های بازی‌ها تکرار شدند. هر ۵۰ تصویر متناظر شامل منو، ویرایشگر و وضعیت‌های بازی، بایت به بایت یکسان ماندند. فهرست در `runs/Results/images.log` قرار دارد. مانیفست‌های نهایی در `runs/Results/<game>/` هستند.

## محدودیت‌های فنی

- لینوکس x86-64، Debian 13، پردازندهٔ AMD EPYC 9V45، Mesa 25.0.7، OpenGL 4.5 و llvmpipe در دسترس بود. اجرای مستقل و تصویر Studio بدون نمایشگر با EGL بررسی شد. ویندوز x64 با MinGW ساخته شد. اجرای بومی ویندوز، دسکتاپ تعاملی، گیم‌پد واقعی، دستگاه صدای واقعی و نصب روی رایانهٔ پاک و آفلاین هنوز تأیید نشده‌اند.
- در `runs/Preview/profiles/frames.csv` برای هر بازی ۱۵ نمونه در هر یک از دو تنظیم 720p Low و 1080p Medium ثبت شده است. بیشترین RSS اندازه‌گیری‌شده در این ده اجرا ۲۶۲٫۷۱ مگابایت دودویی بود. زمان GL متعلق به پیاده‌سازی نرم‌افزاری است. زمان سپری‌شده شامل شبیه‌سازی بین نمونه‌ها و ذخیرهٔ PNG است. راه‌اندازی تا اولین تصویر نیز هزینهٔ ضبط را دارد. از این داده‌ها نمی‌توان FPS تعاملی، زمان GPU فیزیکی یا VRAM را نتیجه گرفت. برای ۱۵ نمونه صدک‌های ۹۵ و ۹۹ به بیشینه می‌رسند.
- پنج پروژه نمونه‌های کوتاه هستند. برخورد و جابه‌جایی بین اتاق‌ها ساده، مسابقه با هدایت کمکی و پرواز آرکید است. آشیانه، مدل، کابین و محیط ساحلی اصلی و کم‌جزئیات هستند. جزئیات فنی و کیفیت سینمایی موردنظر، NavMesh، انیمیشن اسکلتی و IK، صدای محیطی پیشرفته، ابزار ساخت رابط، ویرایش پلاگین و آزمایش دستی ساخت بازی در Studio هنوز کامل نیستند. تصاویر مرجع در خروجی بازی‌ها استفاده نشده‌اند.
- مدل اختیاری F458 برای آزمون محلی Aurelia موجود بود و در دانلودها قرار نگرفته است. بررسی نهایی مجوز تمام وابستگی‌های قدیمی و امضای انتشار باقی مانده است. بستهٔ سورس شامل فایل‌های ردیابی‌شدهٔ دو مخزن است. گالری قدیمی `screenshots/`، بستهٔ قدیمی `GazeGameAssets/` و فایل‌های اجرایی قدیمی ریشهٔ موتور و `plugins/halation.so` کنار گذاشته شده‌اند. این پیش‌نمایش به‌صورت عمومی منتشر نشده است.

## بازتولید

از ریشهٔ سورس موتور و در مسیرهای خروجی جدید اجرا کنید. ابزارهای لازم شامل CMake، Ninja، کامپایلر C++20، Python، کتابخانه‌های OpenGL و EGL، ابزارهای FFmpeg، ImageMagick، objdump و برای ویندوز MinGW-w64 و سورس GLFW 3.4 است. برای نمایش فارسی در لینوکس FriBidi لازم است. تست‌های خودکار را با پروفایل تازه اجرا کنید.

```bash
export LIBGL_ALWAYS_SOFTWARE=1
v=validation/game06
base="$(mktemp -d)"
linux="$base/linux"
win="$base/win"
run="$base/replay"
out="$base/preview"
cmake -S . -B "$linux" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_FLAGS_RELEASE="-O1 -DNDEBUG" -DBUILD_TESTING=ON
cmake --build "$linux" -j3
ctest --test-dir "$linux" -j3 --output-on-failure
bash "$v/runs/F03/consumer.sh"
cmake -S ../Gaze-Breakwater -B "$base/bw" -G Ninja -DGAZE_ENGINE_ROOT="$PWD" -DBUILD_TESTING=ON
cmake --build "$base/bw" --target gaze-player -j3
ctest --test-dir "$base/bw" --output-on-failure
cmake -S . -B "$win" -G Ninja -DCMAKE_SYSTEM_NAME=Windows -DCMAKE_SYSTEM_PROCESSOR=x86_64 \
  -DCMAKE_C_COMPILER=x86_64-w64-mingw32-gcc-posix -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-g++-posix \
  -DCMAKE_RC_COMPILER=x86_64-w64-mingw32-windres -DFETCHCONTENT_SOURCE_DIR_GLFW="$GLFW_SOURCE" \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_FLAGS_RELEASE="-O1 -DNDEBUG" -DBUILD_TESTING=OFF
cmake --build "$win" --target gaze-player gaze-studio gaze-cli beacon halation -j2
cp "$win/GazeEngine.exe" "$linux/"
python3 "$v/exports.py" "$linux" "$run" export test shots video
python3 "$v/results.py" "$run"
python3 "$v/scenarios.py" "$run"
python3 "$v/portability.py" "$run" "$linux"
python3 "$v/profile.py" "$run"
python3 "$v/optics.py" "$run"
python3 "$v/release.py" "$linux" "$win" "$run" "$out"
python3 "$v/verify_archives.py" "$out"
cp -r "$v/runs/Preview/before-jet" "$base/"
python3 "$v/showcase.py" "$run" "$out"
```

متغیر `GLFW_SOURCE` را به پوشهٔ سورس GLFW 3.4 تنظیم کنید. برای تست اختیاری Aurelia به دارایی مجاز محلی و فعال‌سازی `GAZE_TEST_AURELIA` نیاز است. در صورت نبود آن، آزمون عادی Breakwater به Caldera محدود می‌شود. بستهٔ تغییرات Git افزایشی است. برای وارد کردن آن به تاریخچهٔ مخزن مربوط و نسخهٔ پایهٔ مشخص‌شده در `REVISIONS.txt` نیاز دارید. فایل‌های سورس برای مطالعه و ساخت مستقل از این بسته‌اند.

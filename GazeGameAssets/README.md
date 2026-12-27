# Gaze Stylized Realism 0.3.0

**نسخهٔ بازبینی فنی** · ۳۱۹ مدل مستقل، ۱۰ ارجاع مشترک، ۱۵ ریگ و ۹ صحنهٔ نمونه

[قطعه‌های دانلود](Parts) · [فهرست مدل‌ها](Status.csv) · [وصلهٔ موتور](GSR.patch)

پس از دریافت مخزن، از ریشهٔ آن دستور `python GazeGameAssets/assemble.py` را اجرا کنید. این برنامه دو آرشیو را از قطعه‌های شماره‌دار می‌سازد و هش هر دو را بررسی می‌کند. برای دریافت فقط کارگاه، پنج قطعهٔ ZIP را در پوشهٔ Parts دانلود کنید و کنار آن فایل‌های assemble.py و SHA256SUMS.txt را بگذارید. سپس `python assemble.py GSR_Workshop.zip` را اجرا کنید.

![ریختن مایع در کارگاه، رندرشده در Gaze Studio](Interactions.png)

برای شروع سریع، فایل ZIP کارگاه را در یک مسیر جدا استخراج کنید. فایل نقشه و پروژه در پوشهٔ `GazeGameAssets/Scenes/Workshop` قرار دارند. برای دسترسی به همهٔ مدل‌ها، آرشیو کامل را با 7-Zip یا tar استخراج و `Catalog.html` را در پوشهٔ استخراج‌شده باز کنید. محتوای دو بسته را در یک مسیر ادغام نکنید.

نمونهٔ زیر از ریشهٔ مخزن اجرا می‌شود. در ویندوز از `GazeStudio.exe` استفاده کنید. پروژهٔ تعاملی اسکریپت Lua دارد. برای نمایش بدون اسکریپت، فایل `SC_Workshop.gaze` را انتخاب کنید.

## Quick start

Clone the repository and run `python GazeGameAssets/assemble.py` from its root. The [numbered parts](Parts) produce two verified archives. Then extract the full archive into a fresh directory. For the smaller trial, extract only `GSR_Workshop.zip` into the same layout instead. Both contain a top-level `GazeGameAssets` folder.

```sh
(cd GazeGameAssets && sha256sum -c SHA256SUMS.txt)
mkdir -p out/gsr
tar --zstd -xf GazeGameAssets/GSR_0.3.0.tar.zst -C out/gsr
P=out/gsr/GazeGameAssets/Scenes/Workshop
./gaze-studio --map "$P/SC_Workshop.glb" --project "$P/SC_Workshop_Interactions.gaze" --from 0
```

The full archive `GSR_0.3.0.tar.zst` includes editable Blender sources, four GLB detail levels, collider proxies, materials, scripts, Studio projects, the offline catalog, two silent videos and validation reports. See the [inventory](Status.csv), [machine-readable manifest](asset_manifest.json), [checksums](SHA256SUMS.txt) and [provenance](LICENSES.md).

The optional [GSR.patch](GSR.patch) targets [Gaze 0.4 Preview at da76dd8](https://github.com/ataee-dev/Gaze-engine/commit/da76dd851d683578c55fe6e104fdbb60fc80ead0). It adds alpha blending, embedded level-of-detail selection and asset framing. This folder does not modify the active engine. Stock Gaze renders tinted glass as opaque. Apply the patch only once in a compatible checkout and rebuild with the matching shaders. The extracted README includes build instructions.

This is a technical preview. The rigs and weighted animations are editable in Blender. Studio uses sampled part transforms. Native Windows, hardware GPU performance and final gameplay and art reviews remain open.

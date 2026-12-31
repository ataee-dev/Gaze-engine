"""Self-contained Persian gallery of actual Gaze output. No remote dependencies."""
from pathlib import Path
import sys,base64,json,subprocess,math,struct
root,out=map(Path,sys.argv[1:3])
proof=root/'proof'
def embed(path):
    mime='image/png' if path.suffix=='.png' else 'video/mp4'
    return 'data:'+mime+';base64,'+base64.b64encode(path.read_bytes()).decode('ascii')
catalog=[
('CoastalSkies','Coastal Skies','پرواز ساحلی','از آشیانه تا باند فرود با دو نمای بیرونی و داخل کابین. پرواز و چالش پهپادها آرکید هستند. مدل هنوز در سطح نمونهٔ اولیه است.',1),
('PuzzleRoom','Puzzle Room','اتاق معما','جعبه را روی صفحهٔ طلایی قرار دهید و پیش از بسته‌شدن در از آزمایشگاه خارج شوید.',0),
('MiniAdventure','Mini Adventure','جزیرهٔ ربات‌ها','سه بلور انرژی را پیدا کنید، با نگهبان صحبت کنید و مسیر برج را باز کنید.',1),
('MiniCircuit','Mini Circuit','پیست کوچک','سه دور روی پیست با کنترل سرعت و تغییر خط، دوربین تعقیبی و ثبت بهترین زمان.',1),
('OrbitalArena','Orbital Arena','میدان مداری','در سه موج از پهپادها دور شوید، انرژی جمع کنید و به خروجی سبز برسید.',1)]
header='''<!DOCTYPE html><html lang="fa" dir="rtl"><meta charset="UTF-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>Gaze Studio 0.6 | پنج بازی</title>
<style>
*{box-sizing:border-box}html{scroll-behavior:smooth}body{color:#e6ecf6;background:#0d151c;font:16px/1.9 Tahoma,Arial,sans-serif;margin:0}a{color:inherit;text-decoration:none}main,header,footer{max-width:1220px;padding:0 5vw;margin:auto}header{display:flex;justify-content:space-between;align-items:center;height:80px;border-bottom:1px solid #30404c}header b{letter-spacing:4px}header span,small,nav a{color:#7ee6cf}h1,h2{line-height:1.35;margin:9px 0}h1{font-size:clamp(1.9rem,4vw,3.3rem)}h2{font-size:1.8rem}p{color:#afc0ce;max-width:740px}section{padding:46px 0 54px;border-top:1px solid #30404c}nav{display:flex;gap:.6rem;flex-wrap:wrap;margin:30px 0 50px}nav a{padding:6px 15px;color:#dbe9ee;border:1px solid #394d57;border-radius:30px}nav a:hover{background:#28473e}article{display:grid;grid-template-columns:1.95fr 1fr;gap:3vw;align-items:center;direction:ltr}article aside{direction:rtl}video,img{display:block;width:100%;border-radius:8px;background:#0b1016}video{aspect-ratio:16/9;border:1px solid #263744}.strip{display:grid;grid-template-columns:repeat(auto-fit,minmax(135px,1fr));gap:14px;margin-top:25px}button{background:none;border:0;padding:0;text-align:right;cursor:zoom-in;color:#abbdc8;font:inherit;font-size:13px}button:hover{color:white}button img{aspect-ratio:16/9;object-fit:cover;margin-bottom:5px}dialog{background:#111d25;color:white;border:1px solid #3b4c56;border-radius:15px;max-width:94vw;padding:12px}dialog img{max-height:82vh;object-fit:contain}dialog::backdrop{background:#010508ef}footer{padding-block:45px;color:#9eacb8}small{letter-spacing:.05em}#lead{padding-top:45px}strong{color:#e4f4fa}dialog button{padding:8px 14px;cursor:pointer;color:#91e6d4}bdi{font-family:Arial,sans-serif} @media(max-width:780px){article{display:flex;flex-direction:column-reverse;align-items:stretch}section{padding:22px 0}header{height:66px}.strip{grid-template-columns:repeat(2,1fr)}nav{margin:19px 0}h2{font-size:1.45rem}}
</style>
<header dir="ltr"><b>◉ GAZE</b><span>STUDIO &nbsp; / &nbsp; 0.6 PREVIEW</span></header>
<main><div id="lead"><h1>پنج بازی با یک موتور</h1><p>این ویدیوها از بازپخش ورودی‌های آزمایشی در خروجی لینوکس تهیه شده‌اند. تصویرها را خود Gaze رندر کرده و صدای جلوه‌ها از میکسر بازی است. سرعت ویدیو معیار نرخ رندر سخت‌افزار نیست.</p></div><nav>'''
cards=[]
report=[]
for i,(key,en,title,caption,pick) in enumerate(catalog,1):
    header+=f'<a href="#{key}">{title}</a>'
    folder=proof/key
    video=folder/(key+'.mp4')
    meta=json.loads(subprocess.check_output(['ffprobe','-loglevel','error','-show_entries','stream=codec_name,nb_frames,duration','-of','json',video]))['streams']
    assert [s['codec_name'] for s in meta]==['h264','aac']
    samples=(folder/'play.f32le').read_bytes()
    peak=max(abs(x[0]) for x in struct.iter_unpack('<f',samples))
    assert 0.001<peak<=1
    count=json.loads((folder/'play.json').read_bytes())['ticks']
    assert len(samples)==count*800*8 and int(meta[0]['nb_frames'])==math.ceil(count/5)
    report.append(dict(game=key,streams=meta,peak=peak,simulation_ticks=count))
    shots=[('studio','ویرایشگر'),('menu','منوی شروع'),('scene0','شروع بازی'),('scene1','گیم‌پلی'),('scene2','ادامهٔ مرحله')]
    if i==1:shots=[('studio','ویرایشگر'),('menu','آشیانه'),('scene0','ورود به کابین'),('scene2','پرواز'),('scene3','داخل کابین'),('scene4','مسیر بازگشت')]
    frames=''.join(f'<button><img loading="lazy" src="{embed(folder/(fn+".png"))}" alt="{title}، {label}">{label}</button>' for fn,label in shots)
    cards.append(f'''<section id="{key}"><article><video controls playsinline preload="none" poster="{embed(folder/f"scene{pick}.png")}" src="{embed(video)}"></video><aside><small dir="ltr">{i:02} / 05 &nbsp; · &nbsp; {en}</small><h2>{title}</h2><p>{caption}</p><bdi dir="ltr">{float(meta[0]["duration"]):.1f} s &nbsp; / &nbsp; 640 × 360 &nbsp; / &nbsp; 12 fps</bdi></aside></article><div class="strip">{frames}</div></section>''')
(root/'media.json').write_text(json.dumps(report,indent=2))
body=header+'</nav>'+''.join(cards)+'''
<section><h2>پیش از تغییر زمین و پس از آن</h2><p>دو بازپخش با ورودی یکسان در آسمان ساحلی. مدل کوه‌ها، سایه‌زنی آب و قاب کابین به‌روزرسانی شدند.</p><div class="strip">'''
for src,label in [(root.parent/'before-jet/scene1.png','نمای بیرونی قبل'),(proof/'CoastalSkies/scene1.png','نمای بیرونی جدید'),(root.parent/'before-jet/scene3.png','کابین قبل'),(proof/'CoastalSkies/scene3.png','کابین جدید')]:
    body+=f'<button><img loading="lazy" src="{embed(src)}" alt="{label}">{label}</button>'
body+='''</div></section></main><footer>آزمایش روی لینوکس با رندر نرم‌افزاری Mesa انجام شد. اجرای بومی ویندوز و کارایی کارت گرافیک مستقل هنوز تأیید نشده‌اند.</footer>
<dialog><button autofocus>بستن ×</button><img alt=""></dialog><script>
const dialog=document.querySelector('dialog'),big=dialog.querySelector('img');
document.querySelectorAll('.strip button').forEach(b=>b.onclick=()=>{big.src=b.firstElementChild.src;big.alt=b.firstElementChild.alt;dialog.showModal()});
dialog.onclick=()=>dialog.close();document.addEventListener('play',e=>{document.querySelectorAll('video').forEach(v=>{if(v!==e.target)v.pause()})},true)
</script></html>'''
(out/'Showcase-fa.html').write_text(body,encoding='utf-8')

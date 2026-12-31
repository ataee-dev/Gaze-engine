"""Sample exported games under the Linux graphics driver. Profile a dedicated test user."""
import csv,os,sys,subprocess,json,math,hashlib
from pathlib import Path
root=Path(sys.argv[1]).resolve()
dest=root/'profiles'
dest.mkdir(exist_ok=True)
def pct(values,p):
    return round(sorted(values)[math.ceil(p*len(values)/100)-1],3) if values else None
columns=['game','resolution','quality','samples','cpu50_ms','cpu95_ms','cpu99_ms','gl50_ms','gl95_ms','gl99_ms','gpu_samples','wall50_ms','wall95_ms','wall99_ms','peak_RSS_MiB','max_draws','max_triangles','bundle_MiB','asset_MiB','startup_to_first_png_ms']
with (dest/'frames.csv').open('w',newline='') as out:
    writer=csv.writer(out)
    writer.writerow(columns)
    for game in sorted((root/'games').glob('*/linux-x64')):
        name=game.parent.name
        total=sum(f.stat().st_size for f in game.rglob('*') if f.is_file())
        assets=sum(f.stat().st_size for f in (game/'assets').rglob('*') if f.is_file())
        for index,quality,width in [(0,'low',1280),(1,'medium',1920)]:
            case=dest/(name+'-'+quality)
            case.mkdir(exist_ok=True)
            profile=case/'temp-profile'/name
            profile.mkdir(parents=True,exist_ok=True)
            (profile/'save.json').write_text(json.dumps(dict(version=2,state=dict(quality=index))))
            spec=json.loads((root/'proof'/name/'win.json').read_text())
            spec.pop('expectText')
            spec.update(quality=quality,width=width,height=width*9//16,stride=max(2,spec['ticks']//16))
            (case/'run.json').write_text(json.dumps(spec))
            import time
            with (case/'output.log').open('w') as log:
                started=time.monotonic()
                proc=subprocess.Popen([game/'GazeEngine','--replay',case/'run.json','--capture',case/'last.png'],env=dict(os.environ,GAZE_USER_DATA=str(profile.parent)),cwd=case,stdout=log,stderr=log)
                first=None
                while True:
                    pid,status,usage=os.wait4(proc.pid,os.WNOHANG)
                    if first is None and (case/'last-frames/000000.png').exists():
                        first=round(1000*(time.monotonic()-started),2)
                    if pid:break
                    time.sleep(.01)
                proc.returncode=os.waitstatus_to_exitcode(status)
                assert proc.returncode==0
            rows=[line.split() for line in (case/'output.log').read_text().splitlines() if line.startswith("capture ")][2:-1]
            cpu=[float(r[3]) for r in rows]
            gpu=[float(r[5]) for r in rows if float(r[5])>=0]
            wall=[float(r[7]) for r in rows]
            writer.writerow([name,f'{width}x{width*9//16}',quality,len(rows),*[pct(cpu,p) for p in [50,95,99]],*[pct(gpu,p) for p in [50,95,99]],len(gpu),*[pct(wall,p) for p in [50,95,99]],round(usage.ru_maxrss/1024,2),max(int(r[9]) for r in rows),max(int(r[11]) for r in rows),round(total/1048576,3),round(assets/1048576,3),first])
            out.flush()
            print(name,quality,len(rows),flush=True)

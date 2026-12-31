"""Export and run the actual game executables on a Linux host. Run from repository root."""
import os,sys,subprocess,json,hashlib,shutil,statistics,math,time
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
source=Path.cwd()
binary=Path(sys.argv[1]).resolve()
root=Path(sys.argv[2]).resolve()
root.mkdir(exist_ok=True,parents=True)
projects=['PuzzleRoom','MiniAdventure','MiniCircuit','OrbitalArena','CoastalSkies']
lengths=[185,190,210,155,720]
def sha(file):return hashlib.sha256(file.read_bytes()).hexdigest()
def invoke(args,log,home=source,profile=None):
    env=os.environ.copy()
    if profile:env.update(GAZE_USER_DATA=str(profile))
    cmd=[str(s) for s in args]
    with open(log,'a') as out:
        print(' '.join(cmd),file=out,flush=True)
        started=time.monotonic()
        result=subprocess.run(cmd,cwd=home,env=env,stdout=out,stderr=subprocess.STDOUT)
        print('seconds',round(time.monotonic()-started,3),'exit',result.returncode,file=out)
    if result.returncode:raise RuntimeError(str(log))
def process(name):
    project=source/'samples/game06'/name
    scene=project/(name+'.gaze')
    evidence=root/'proof'/name
    evidence.mkdir(parents=True,exist_ok=True)
    envdir=root/'user'/name
    run=root/'جلسه آزمایش'/name
    run.mkdir(parents=True,exist_ok=True)
    log=evidence/'test.log'
    if 'export' in sys.argv:
        invoke([binary/'gaze-cli','check',scene],log)
        invoke([binary/'gaze-studio','--project',scene,'--from','0','--ui-shot',evidence/'studio.png','--size','1280','800','--page','scene','--quality','low'],log)
        for osname in ['linux','windows']:
            game=root/'games'/name/(osname+'-x64')
            args=[binary/'gaze-cli','bundle',scene,osname,game] if osname=='linux' else [binary/'gaze-studio','--project',scene,'--bundle',osname,game]
            invoke(args,log)
            manifest=dict(version='0.6.0-preview',name=name,platform=osname,scene='game.gaze',files={str(f.relative_to(game)):dict(bytes=f.stat().st_size,sha256=sha(f)) for f in sorted(game.rglob('*')) if f.is_file()})
            (game/'manifest.json').write_text(json.dumps(manifest,indent=2))
            assert str(source) not in (game/'game.gaze').read_text()
            if osname=='windows':
                exe=game/'GazeEngine.exe'
                assert exe.read_bytes()[:2]==b'MZ'
                info=subprocess.check_output(['objdump','-p',str(exe)],text=True)
                with open(log,'a') as fp:
                    print(*[x for x in info.splitlines() if 'DLL Name' in x or 'file format' in x],sep='\n',file=fp)
    game=root/'games'/name/'linux-x64'
    play=game/'Play.sh'
    expected=sha(game/'game.gaze')
    def replay(tag,spec,profile=envdir):
        path=evidence/(tag+'.json')
        path.write_text(json.dumps(spec))
        invoke([play,'--replay',path,'--capture',evidence/(tag+'.png')],log,run,profile)
    win=json.loads((project/'win.json').read_text())
    def spec(ticks,events,text):
        return dict(seed=47,ticks=ticks,width=640,height=360,input=[dict(tick=t,keys=k) for t,k in events],assertions=[],expectText=text)
    if 'test' in sys.argv:
        invoke([play,'--capture',evidence/'menu.png','--quality','low'],log,run,envdir)
        replay('pause',spec(12,[(1,[257]),(2,[87]),(8,[80])],'Paused'))
        coastal=name=='CoastalSkies'
        load=74 if coastal else 76
        if coastal:
            replay('options',spec(13,[(1,[79]),(2,[81]),(3,[]),(4,[86]),(5,[]),(6,[86]),(7,[]),(9,[79])],'Settings'))
        else:replay('options',spec(12,[(1,[79]),(2,[86,81]),(3,[]),(4,[257]),(5,[]),(6,[79])],'Settings'))
        replay('save',spec(18,[(1,[257]),(2,[87]),(15,[75])],'Pause'))
        profile=envdir/name/'save.json'
        obj=json.loads(profile.read_text())['state']
        assert obj['elapsed']>.1 and obj['quality']==2 and abs(obj['volume']-.8)<.001
        replay('load',spec(4,[(1,[load])],'Pause'))
        replay('win',win)
        assert json.loads(profile.read_text())['state']['wins']>=1
        limit=lengths[projects.index(name)]*60+15
        replay('lose',spec(limit,[(1,[257]),(2,[])],'Try again'))
        replay('retry',spec(limit+8,[(1,[257]),(2,[]),(limit,[82])],'Pause'))
        if coastal:
            replay('newsave',spec(20,[(1,[257]),(2,[]),(5,[75]),(7,[]),(10,[75])],'Pause'))
        profile.write_text('broken')
        replay('recovery',spec(5,[(1,[load])],'Pause'))
        assert sha(game/'game.gaze')==expected
        with open(log,'a') as fp:print('Linux fresh-process replay, backup recovery, source unchanged',expected,file=fp)
        print(name,'passed',flush=True)
    if 'video' in sys.argv:
        win.update(width=640,height=360,stride=5,effects=True)
        replay('play',win,root/'film'/name)
        invoke(['ffmpeg','-hide_banner','-loglevel','error','-y','-framerate','12','-i',evidence/'play-frames/%06d.png','-f','f32le','-ar','48000','-ac','2','-i',evidence/'play.f32le','-c:a','aac','-b:a','128k','-threads','2','-pix_fmt','yuv420p','-c:v','libx264','-preset','veryfast','-crf','18','-movflags','+faststart',evidence/(name+'.mp4')],log)
    if 'shots' in sys.argv:
        for i,tick in enumerate([[66,126,247],[43,157,301],[60,191,771],[62,131,375],[4,710,1110,1853,3523]][projects.index(name)]):
            part=dict(win,ticks=tick,width=1280,height=720,input=[k for k in win['input'] if k['tick']<tick])
            part.pop('expectText');part.pop('stride',None)
            replay('scene'+str(i),part,root/'photo'/name)
with ThreadPoolExecutor(max_workers=2) as pool:
    list(pool.map(process,[p for p in projects if p in sys.argv] or projects))

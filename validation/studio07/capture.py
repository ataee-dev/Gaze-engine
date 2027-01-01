"""Fixed-seed comparison runner. Run from engine root. No image processing."""
import subprocess,json,sys,os,pathlib
from pathlib import Path
src=Path('samples/studio07')
cli,out=Path(sys.argv[1]).resolve(),Path(sys.argv[2]).resolve()
out.mkdir(parents=True,exist_ok=True)
old='--legacy' in sys.argv
requested=[i for i in sys.argv[3:] if not i.startswith('--')]
for name in requested or 'FX01 AN01 FX04 CI02 AN02 FX02 FX03 FX05 FX06 FX07 IN02 IN01 CI01 CI03 AN04 AN03'.split():
    f=src/(name+'.gaze')
    target=out/(name+'.png')
    doc=json.loads(f.read_bytes())
    if old:
        # Project 3.0 rejects new top-level extensions. Preserve the same camera at capture time.
        for c in doc.pop('curves',[]):
            if c['channel']==0:
                for shot in doc['shots']:shot['camera']['grade']['exposure']=.1
        for model in doc['models']:model['file']=os.path.relpath(f.parent/model['file'],out)
        f=out/f.name
        f.write_text(json.dumps(doc))
    ticks=dict(FX02=39,FX03=7,AN01=154,CI01=121,FX07=152).get(name,97)
    config=dict(seed=23,width=1920,height=1080,quality='high',input=[],ticks=ticks,assertions=[])
    if '--small' in sys.argv:config.update(width=640,height=360,quality='medium')
    spec=target.with_suffix('.json')
    spec.write_text(json.dumps(config))
    print(name,flush=True)
    with target.with_suffix('.log').open('w') as log:
        proc=subprocess.run([cli,'replay',f,spec,target],stdout=log,stderr=subprocess.STDOUT)
        if proc.returncode:print(name,'failed',proc.returncode,flush=True)

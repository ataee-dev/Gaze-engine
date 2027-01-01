"""Render paired Studio pages. 0.6 uses the original scene page for new tools."""
import pathlib,subprocess,sys
from pathlib import Path
import os,json
for name,page in [('VG01','vfx'),('AN02','assets'),('CI01','curves'),('ED02','profiler'),('VG02','vfx'),('AS01','assets'),('ED01','scene')]:
    source=Path('samples/studio07')/(name+'.gaze')
    for legacy in (False,True):
        out=Path(sys.argv[1]).resolve()/('before' if legacy else 'after')
        file=out/(name+'-ui.png')
        if file.exists():continue
        f=source
        view=page
        if legacy:
            doc=json.loads(f.read_bytes())
            doc.pop('curves',None)
            for m in doc['models']:m['file']=os.path.relpath(f.parent/m['file'],out)
            f=out/(name+'-ui.gaze')
            f.write_text(json.dumps(doc))
            if page in ('curves','profiler'):view='scene'
        app=Path('../base-build' if legacy else '../build')/'gaze-studio'
        print(file,flush=True)
        with file.with_suffix('.log').open('w') as stream:
            subprocess.run([app,'--project',f,'--from','1.6','--page',view,'--ui-shot',file,'--size','1920','1080'],stdout=stream,stderr=subprocess.STDOUT)

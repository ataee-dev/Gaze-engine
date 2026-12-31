"""Round-trip both generations, preserve sources and check diagnostics."""
import json,sys,tempfile,subprocess
from pathlib import Path
cli=Path(sys.argv[1]).absolute()
files=sorted(Path('studio/projects').glob('*.gaze'))
if len(sys.argv)>2:
    bw=Path(sys.argv[2])
    files += [bw/'studio/projects/Caldera.gaze',bw/'Aurelia/Aurelia.gaze']
with tempfile.TemporaryDirectory() as temp:
    root=Path(temp)
    for f in files:
        before=f.read_bytes()
        new=root/('نسخه '+f.name)
        second=root/f.name
        subprocess.run([cli,'migrate',f,new],check=True)
        a=json.loads(new.read_bytes())
        assert a['format']==3 and a['game']=={}
        a['game']={'extension':{'سلام':['a',3]}}
        new.write_text(json.dumps(a),encoding='utf8')
        subprocess.run([cli,'migrate',new,second],check=True)
        assert a==json.loads(second.read_bytes()) and before==f.read_bytes()
        for model,orig in zip(a['models'],json.loads(before).get('models',[])):
            assert (root/model['file']).resolve()==(f.parent/orig['file']).resolve()
        print('roundtrip',f,'OK')
    for change,msg in [({'format':99},'Unsupported project version'),({'extra':1},'Unknown project field'),({'game':0},'Expected game object')]:
        new.write_text(json.dumps(dict(a,**change)))
        result=subprocess.run([cli,'migrate',new,root/'invalid'],capture_output=True,text=True)
        assert result.returncode and msg in result.stderr and not (root/'invalid').exists()
        print('rejected',msg)

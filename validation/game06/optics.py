"""Paired Gaze screenshots at identical simulation ticks, with one documented intervention per case."""
import sys,subprocess,os,json
from pathlib import Path
root=Path(sys.argv[1]).resolve()
out=root/'optics'
out.mkdir(exist_ok=True)
folder=root/'games/CoastalSkies/linux-x64'
source=folder/'game.gaze'
results=out/'compare.log'
for case,tick,code in [
    ('day',1568,''),('night',1568,'weather(23.0,0,0,.019,0,.16)'),
    ('low',1568,''),('no-waves',1568,''),('high',1568,''),
    ('dry',987,''),('storm',987,'weather(16,.91,0,.4,1,.65)'),
    ('hangar',1,''),('wet-deck',1,'weather(16.75,0,0,.019,1,.16)')]:
    p=json.loads(source.read_bytes())
    for model in p['models']:model['file']=str((folder/model['file']).resolve())
    if code:p['script']+='\nlocal base=on_frame\nfunction on_frame(...) base(...); '+code+' end\n'
    if case=='no-waves':p['script']=p['script'].replace('view_options(cfg.water,','view_options(false,')
    spec=json.loads((root/'proof/CoastalSkies/win.json').read_bytes())
    spec.update(ticks=tick,width=1280,height=720,quality=case if case in ('low','high') else 'medium')
    spec['input']=[x for x in spec['input'] if x['tick']<tick]
    spec.pop('expectText')
    project=out/(case+'.gaze')
    project.write_text(json.dumps(p))
    actions=out/(case+'.json')
    actions.write_text(json.dumps(spec))
    with open(results,'a') as log:
        print(case,'tick',tick,'quality',spec['quality'],flush=True,file=log)
        subprocess.run([folder/'GazeEngine','--project',project,'--replay',actions,'--capture',out/(case+'.png')],cwd=folder,env=dict(os.environ,GAZE_USER_DATA=str(out/'profile')),check=True,stdout=log,stderr=log)
    print(case,flush=True)
for a,b in [('day','night'),('day','no-waves'),('low','high'),('dry','storm'),('hangar','wet-deck')]:
    proc=subprocess.run(['compare','-metric','RMSE',out/(a+'.png'),out/(b+'.png'),'null:'],capture_output=True,text=True)
    assert proc.returncode in (0,1)
    with results.open('a') as log:print(a,b,'RMSE',proc.stderr.strip(),file=log)

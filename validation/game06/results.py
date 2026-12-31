"""A user must be able to reopen a completed save without scoring a second win."""
import json, os, subprocess, sys, tempfile
from pathlib import Path
root=Path(sys.argv[1]).resolve()
for game in sorted((root/'games').glob('*/linux-x64')):
    name=game.parent.name
    with tempfile.TemporaryDirectory() as tmp:
        folder=Path(tmp)
        profile=folder/name/'save.json'
        def play(spec):
            (folder/'input.json').write_text(json.dumps(spec))
            p=subprocess.run([game/'GazeEngine','--replay','input.json','--capture','frame.png'],cwd=folder,env=dict(os.environ,GAZE_USER_DATA=tmp),capture_output=True,text=True)
            if p.returncode:raise RuntimeError(name+' '+p.stdout[-500:]+p.stderr[-300:])
            return json.loads(profile.read_text())['state']
        spec=json.loads((root/'proof'/name/'win.json').read_text())
        original=play(spec)
        assert original['wins']==1
        if name=='CoastalSkies':assert original['training'] and original['points']>0
        load=dict(seed=71,ticks=60,input=[dict(tick=1,keys=[74 if name=='CoastalSkies' else 76])],assertions=[],expectText='Objective clear')
        resumed=play(load)
        print(name,'previous wins',original['wins'],'after load',resumed['wins'],flush=True)
        assert original==resumed, name+' repeated or changed a completed result'
        load['input']+=[dict(tick=5,keys=[82]),dict(tick=6,keys=[]),dict(tick=8,keys=[75])]
        load.update(ticks=10,expectText='Pause')
        restart=play(load)
        assert restart['wins']==1 and restart['best']==original['best'] and restart['elapsed']<.1
        if name=='CoastalSkies':assert restart['training'] and restart['points']==original['points'] and restart['game.stage']==0
        print(name,'fresh result and restart passed, best retained',restart['best'],flush=True)

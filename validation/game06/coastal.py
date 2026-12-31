"""Exercise the shipped Coastal Skies player in isolated profiles, with no source rewriting."""
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import time

bundle, proof = (Path(a).resolve() for a in sys.argv[1:3])
project = Path(__file__).resolve().parents[2]/'samples/game06/CoastalSkies'
mission = json.loads((project/'win.json').read_bytes())
proof.mkdir(parents=True, exist_ok=True)
rig = lambda: hashlib.sha256((bundle/'game.gaze').read_bytes()).hexdigest()
original = rig()
route = [(e['tick'],e['keys']) for e in mission['input']]

def run(tag, ticks, events, label, profile=None, quality='low', sound=False):
    spec = dict(ticks=ticks, seed=71, assertions=[], width=512, height=288, quality=quality,
                effects=sound, expectText=label, input=[dict(tick=t,keys=k) for t,k in events if t<ticks])
    take = proof/(tag+'.json')
    take.write_text(json.dumps(spec))
    user = proof/'profiles'/(profile or tag)
    begin = time.monotonic()
    with (proof/(tag+'.log')).open('w') as log:
        r = subprocess.run([bundle/'Play.sh', '--replay',take, '--capture',proof/(tag+'.png')],
                           cwd=proof, env=dict(os.environ,GAZE_USER_DATA=str(user)),stdout=log,stderr=log)
    if r.returncode:
        raise RuntimeError(tag+'\n'+(proof/(tag+'.log')).read_text()[-1200:])
    print(tag, label, ticks, 'ticks', round(time.monotonic()-begin,2),'s',flush=True)
    path = user/'CoastalSkies/save.json'
    return json.loads(path.read_bytes())['state'] if path.exists() else {}

run('menu',6,[],'Start mission')
run('inspect',25,[(1,[257]),(3,[]),(5,[86])],'Inspection')
run('pause',10,[(1,[257]),(2,[]),(6,[80])],'Paused')
run('fa',8,[(1,[70])],'شروع مأموریت','local')
run('fa-reopen',8,[(1,[79])],'تنظیمات پرواز','local')
run('engine-stop',470,[(t,k) for t,k in route if t<446]+[(450,[73])],'Start engine')
noflaps = [(t,[87,66] if t==446 else k) for t,k in route if t<710]
run('runway',1180,noflaps,'Try again')
run('retry',1194,noflaps+[(1182,[82]),(1184,[])],'Board cockpit')
mid = [(t,k) for t,k in route if t<820]+[(821,[75]),(822,[])]
snapshot=run('save',825,mid,'Pause','restore')
assert snapshot['game.stage']==5 and snapshot['game.h']>0 and not snapshot['game.wheels']
loaded=run('resume',9,[(1,[74]),(3,[]),(4,[75])],'Pause','restore')
assert abs(loaded['elapsed']-snapshot['elapsed'])<.11 and loaded['game.stage']==5
(proof/'profiles/restore/CoastalSkies/save.json').write_text('bad data')
run('backup',9,[(1,[74]),(3,[]),(4,[75])],'Pause','restore')
# Flight school bypasses the three drones and turns earlier.
school = [(1,[83]),(2,[]),(3,[257]),(4,[])]+[(t,k) for t,k in route if 4<t<1790]
school.extend([(2710,[71]),(2714,[]),(2780,[83]),(3250,[]),(4450,[66])])
training=run('school',5250,school,'Objective clear')
assert training['game.training'] and training['points']==0 and training['game.stage']==10
for q in ['low','medium','high']:
    state=run('mission-'+q,mission['ticks'],route,'Objective clear',q,q,sound=q=='medium')
    assert state['game.stage']==10 and state['points']==3 and state['wins']==1 and state['game.speed']==0
    assert state['game.wheels'] and state['game.health']>0 and state['game.h']==0
    print('landed',q,'time',round(state['elapsed'],2),'score',state['record'],'health',state['game.health'],flush=True)
restored=run('reopen',24,[(1,[74])],'Objective clear','high')
assert restored==state
reset=run('restart',14,[(1,[74]),(4,[82]),(6,[]),(9,[75])],'Board cockpit','high')
assert reset['game.stage']==0 and reset['wins']==1 and reset['record']==state['record']
run('no-gear',5400,[(t,k) for t,k in route if t!=3910],'Try again')
assert rig()==original
print('All cases passed, bundle scene unchanged',original)

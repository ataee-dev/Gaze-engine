"""Product integration probes against unmodified Linux bundles, including a same-process ten-round replay."""
import json
import os
import subprocess
import sys
import time
from pathlib import Path

root=Path(sys.argv[1]).resolve()
out=root/'scenarios'
out.mkdir(exist_ok=False)
def play(game,case,spec):
    dest=out/case
    dest.mkdir()
    user=dest/'users'
    (dest/'input.json').write_text(json.dumps(spec,indent=2))
    cmd=[root/'games'/game/'linux-x64/GazeEngine','--replay','input.json','--capture','final.png']
    with (dest/'player.log').open('w') as log:
        start=time.monotonic()
        proc=subprocess.Popen(cmd,cwd=dest,env=dict(os.environ,GAZE_USER_DATA=str(user)),stdout=log,stderr=log)
        samples=[]
        while proc.poll() is None:
            try:
                for line in Path(f'/proc/{proc.pid}/status').read_text().splitlines():
                    if line.startswith('VmRSS:'):
                        samples.append((round(time.monotonic()-start,3),int(line.split()[1])))
            except FileNotFoundError:
                pass
            time.sleep(.02)
        if proc.returncode:
            raise RuntimeError((dest/'player.log').read_text()[-800:])
    (dest/'rss.csv').write_text('seconds,rss_KiB\n'+''.join(f'{t},{r}\n' for t,r in samples))
    save=user/game/'save.json'
    print(case,'ticks',spec['ticks'],'sampled peak KiB',max((n for _,n in samples),default=None),flush=True)
    return json.loads(save.read_bytes())['state'] if save.is_file() else {}

def replay(name):
    return json.loads((root/'proof'/name/'win.json').read_bytes())

p1='PuzzleRoom'
for tick,expected in [(350,'Cross the door'),(711,'Use the red switch')]:
    spec=replay(p1)
    spec['input'].append(dict(tick=330,keys=[]))
    play(p1,'door-'+str(tick),dict(spec,ticks=tick,expectText=expected))
spec=replay(p1)
spec['input']+= [dict(tick=330,keys=[]),dict(tick=711,keys=[69]),dict(tick=712,keys=[87])]
assert play(p1,'door-reset',dict(spec,ticks=765))['wins']==1
print('P1 timed lock expired and reopened, one win after a second activation')

p2='MiniAdventure'
spec=replay(p2)
spec.update(ticks=290,input=spec['input'][:2],expectText='Talk to the blue keeper')
before=play(p2,'adventure-no-key',spec)
assert before['game.count']==3 and not before['game.unlocked']
after=play(p2,'adventure-key',replay(p2))
assert after['game.unlocked'] and after['wins']==1
print('P2 three shards and no conversation keep exit closed, correct interaction unlocks it')

p3='MiniCircuit'
spec=replay(p3)
normal=play(p3,'race',spec)
spec['input'] += [dict(tick=412,keys=[80]),dict(tick=413,keys=[87,65,340]),dict(tick=1012,keys=[80]),dict(tick=1013,keys=[87])]
paused=play(p3,'race-paused',dict(spec,ticks=spec['ticks']+601))
assert paused['game.gate']==normal['game.gate']==13
assert abs(paused['best']-normal['best'])<.01 and abs(paused['game.offset'])<.0001
print('P3 12 gates, steering held during 10-second pause, matching times',normal['best'],paused['best'])

p4='OrbitalArena'
spec=replay(p4)
data=json.loads((root/'games'/p4/'linux-x64/game.gaze').read_bytes())
pool=[a['id'] for a in data['actors'] if a['name'].startswith('Spark')]
assert len(set(pool))==len(pool)==100
play(p4,'spark-on',dict(spec,ticks=8,input=spec['input'][:3],expectText='Wave 1',assertions=[dict(id=i,enabled=True) for i in pool]))
for rounds in [1,10]:
    ticks=spec['ticks']
    inputs=[dict(tick=n*ticks+e['tick'],keys=e['keys']) for n in range(rounds) for e in spec['input']]
    state=play(p4,'arena-'+str(rounds),dict(spec,ticks=rounds*ticks,input=inputs,assertions=[dict(id=i,enabled=False) for i in pool]))
    assert state['wins']==rounds and state['record']==state['game.score']==900 and state['game.wave']==3
    print('P4 rounds',rounds,'unique spark IDs',len(pool),'retired 100, wins',state['wins'],'score',state['record'])

p5='CoastalSkies'
for q in ['low','medium','high']:
    spec=replay(p5)
    spec.update(quality=q,width=1280,height=720,stride=132)
    state=play(p5,'flight-'+q,spec)
    assert state['wins']==1 and state['training'] and state['points']==3 and state['game.stage']==10
    print('P5',q,'training',state['training'],'score',state['points'],'landed',state['game.speed'])

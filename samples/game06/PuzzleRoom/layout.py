p=Build("PuzzleRoom","Puzzle Room",1,185)
add=p.add
add("Deck",0,-.17,-4,12,.32,30,'6C8288',body=1)
for i in range(-5,6):
    for k in range(-9,6):
        if i%2==0:add("Panel",i,.0,k*2,1.98,.02,1.98,'A4B5B8')
for sign in (-1,1):
    add("Wall",sign*5.7,1.9,-4,.42,4,30,'D9E5E3',body=1)
    for i in range(10):
        z=9-3*i
        add("Frame",sign*5.38,1.95,z,.24,4,.32,'344753')
        add("Skylight",sign*5.29,3.54,z-1.5,.34,.18,2.38,[1.5,2.5,2.4])
        add("Bumper",sign*5.29,.75,z-1.5,.26,.45,2.7,'138D99')
add('Back',0,2,10.5,11,4,.3,'D1DEDD')
p.g['signals']={'lock':'number'}
p.g['modules']={'slider':'''local lift,goal,velocity=0,0,0
function on_signal(name,n)
 if name=="lock" then goal=n>=property("stage") and 3.8 or 0 end
end
function on_update(dt)
    -- Exact critically damped step, independent of render rate.
    local error=lift-goal
    local slope=velocity+16*error
    local decay=math.exp(-16*dt)
    lift=goal+(error+slope*dt)*decay
    velocity=(velocity-16*slope*dt)*decay
    move(self_id,0,1.5+lift,property("z"))
end'''}
p.g['prefabs']['Door']={'components':{'Script':{'module':'slider','version':1,'properties':{'stage':1}}}}
for room,z in enumerate((-4,-18),1):
    for side in (-1,1):
        add('Bulkhead',side*3.58,2,z,4.35,4,.5,'D3DEDC',body=1)
        add('Stripe',side*3.58,1.23,z+.28,4.2,.7,.08,'1B727F')
        add('Portal',side*1.52,1.57,z+.29,.3,3.14,.45,'293D48')
        add('Edge',side*1.45,1.57,z+.53,.09,2.8,.025,[.3,1.6,1.2])
    add('Lintel',0,3.5,z,3.6,.9,.6,'1F3D43')
    door=add(f'Door{room}',0,1.5,z,2.84,3,.4,'0D808C',body=3)
    p.prop('lift'+str(room),door,'slider',z=z,stage=room)
    p.g['entities'][-1].update(prefab="Door")
    add('Plate'+str(room),0,.05,z+4,2,.1,2,'E6A530',body=1,sensor=True)
    add('Switch'+str(room),1.85,1.16,z+1,.45,.48,.4,'FF6535')
    add('Stand',1.85,.54,z+1,.26,1.1,.24,'343A4A')
    box=add('Cube'+str(room),0,.51,z+9,1,1,1,'F06C27' if room==1 else 'DBA447',body=3)
    for y in (-.35,.35):add('Seal',0,y,0,1.04,.095,1.04,'283C4B',parent=box)
    add('Handle',0,.55,0,.4,.12,.19,'DAFBF4',parent=box)
    for k in range(3):add("Locker",-4.1,.7,z+3+k*1.6,1.4,1.4,1.5,'447A86')
p.finish()

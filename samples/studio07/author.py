"""Rebuild the Studio 0.7 workbooks from original Gaze assets. No reference pixels."""
from pathlib import Path
from copy import deepcopy
import json, math, shutil
import rig
root=Path(__file__).resolve().parent
games=root.parent/'game06'
base=json.loads((root.parents[1]/'studio/projects/Aerofoil.gaze').read_bytes())
rig.make(games/'MiniAdventure/Kestrel.glb')
shutil.copyfile(games/'PuzzleRoom/geometry.gltf',root/'Stage.gltf')
def write(file,data):
    file.write_text(json.dumps(data,ensure_ascii=False,separators=(',',':'))+'\n',encoding='utf8')
write(root/'Stage.gltf.render.json',dict(lighting=dict(sun=.09,ambient=.12,atmosphere=False,lights=[])))
def shot(eye,target,fov=39,t=0,hour=15.8,exp=0):
    c=deepcopy(base['shots'][0]['camera'])
    c.update(eye=eye,target=target,fov=fov)
    c['sky'].update(hour=hour,cover=.41)
    c['grade'].update(exposure=exp,bloom=1.13,saturation=1.04)
    c['graphics'].update(quality=2,contactShadows=True,lensBloom=True,bloomThreshold=1.4,horizonAO=True,
        screenReflections=True,localShadows=True,filteredIBL=True,sunFilter=2,sharpen=.11)
    return dict(time=t,camera=c,label='Camera '+str(t),ease=3)
def actor(name,pos,scale,color,source=0,rotation=(0,0,0)):
    a=dict(name=name,id=len(j['actors'])+1,tint=color,source=source,
        transform=dict(position=pos,scale=scale,rotation=rotation))
    j['actors'].append(a)
    return a
def effect(name,style,**kwargs):
    e=dict(name=name,style=style,origin=[0,.035,0],velocity=[0,1,0],gravity=[0,-1,0],
        radius=1,color=[1,.94,.86],seed=23,rate=120,life=1.8,size=.009,spread=.55,stretch=2)
    e.update(kwargs)
    j['effects'].append(e)
def curve(channel,points,target=0):
    j.setdefault('curves',[]).append(dict(channel=channel,target=target,keys=[
        dict(time=t,value=v,ease=1) for t,v in points]))
def stage():
    actor('Basalt',[0,-.106,0],[44,.2,48],[.092,.078,.073])
    actor('Cyclorama',[0,10,-10],[52,26,.1],[.012,.016,.027])
    for n in range(-10,11):
        actor('Deck joint',[n*1.35,-.005,0],[.008,.003,30],[.018,.021,.029])
        actor('Deck joint',[0,-.005,n*1.35],[30,.003,.008],[.018,.021,.029])
def save(id,title):
    j['title']=id+'  /  '+title
    write(root/(id+'.gaze'),j)
def new():
    return dict(format=3,game={},duration=16,fps=24,blank=True,baseMap='',models=[dict(file='Stage.gltf')],
        actors=[],effects=[],script='',motion=[],cues=[],materials=[],shots=[shot([.4,1.56,6.1],[0,1.37,0],38)])
for i in range(1,7):
    j=new();stage()
    if i==1:
        effect('Combustion',1,light=17,wind=[-1.08,0,0],radius=.91,turbulence=1.22)
        effect('Coal',4,velocity=[-.23,1.92,.1],rate=195,gravity=[-.4,-.92,0],color=[14,2.4,.15],size=.006,area=.35)
        curve(5,[(0,18),(5,13),(10,22),(15,12)])
    if i==2:
        effect('Expansion',3,burst=True,life=4.5,radius=1.61,origin=[0,.52,0],light=155,turbulence=1.35)
        effect('Ejecta',4,burst=True,rate=1300,life=3.1,origin=[0,1,0],spread=4.4,gravity=[0,-6,0],stretch=9,
            size=.006,color=[15,4,.48],collide=True,restitution=.44)
        curve(3,[(0,.06),(.85,.007),(2,0)])
    if i==3:
        actor('Projector',[-1.85,.88,0],[2.94,.18,.21],[.2,.23,.27])
        effect('Optical flash',3,origin=[-.35,.88,0],burst=True,radius=.42,life=.35,light=106,velocity=[1,0,0])
        effect('Flare dust',4,origin=[-.35,.88,0],burst=True,velocity=[7,.4,0],spread=1.59,rate=215,life=.62,
            size=.005,stretch=9,color=[15,5,1.2])
        effect('Residual vapor',2,origin=[-.35,.88,0],velocity=[1,.39,0],radius=.38,gain=.21,color=[.71,.56,.47])
        curve(4,[(0,0),(.3,.34),(2,0)],2)
        j['shots']=[shot([0,1.1,3.8],[.22,.95,0],34)]
    if i==4:
        actor('Ingot',[0,.18,0],[3,.36,.91],[.27,.33,.41])
        actor('Tool',[-1.32,.82,0],[2.52,.22,.21],[.24,.3,.36],rotation=(0,0,-18))
        effect('Metal spray',4,origin=[0,.48,0],rate=890,life=1.53,velocity=[1,2.3,0],spread=3.95,
               gravity=[0,-10,0],size=.003,stretch=18,color=[16,3.8,.29],collide=True,floor=.363,restitution=.38)
        effect('Arc light',8,origin=[0,.49,0],size=.065,stretch=1,rate=180,life=.18,light=2.3,
               color=[.14,1.97,5.6],endColor=[.18,.74,2.4])
        effect('Wisp',2,origin=[0,.54,0],radius=.49,gain=.39,color=[.12,.34,.68],wind=[1.43,0,0])
        j['shots']=[shot([1.62,1.12,3.6],[.26,1.03,0],33,exp=-.8)]
    if i==5:
        effect('Extinction',2,wind=[.44,0,0],color=[1.03,1.16,1.34],turbulence=1.48)
        effect('Incandescence',1,radius=.7,light=9,gain=.57)
        j['shots']=[shot([4*math.sin(t*.13),1.96,6.8*math.cos(t*.13)],[0,1.75,0],40,t) for t in (0,4,8)]
    if i==6:
        effect('Rain field',5,origin=[0,6,0],velocity=[0,-7,0],rate=2048,area=6,wind=[.86,0,0],spread=.24,
            size=.009,stretch=17,life=1.28,color=[1.3,1.7,2.45],endColor=[.52,.84,1.23],collide=True,restitution=0)
        j['shots']=[shot([0,1,4],[0,.46,0],52,hour=18)]
        for x in (-4,-2,2,4): actor('Rain light',[x,1.1,-3],[.045,2.2,.045],[.69,2.45,5])
        j['shots'][0]['camera']['sky'].update(rain=1,wet=1)
    save('FX0'+str(i),['','Embers','Bloom','Pulse','Foundry','Ash column','Rain court'][i])
    if i in (1,4):save('VG02' if i==1 else 'VG01','Emission graph' if i==4 else 'Live preview')
for name in ['AN01','AN02','AN03','AN04','CI01','CI03','AS01','ED01','ED02']:
    j=new()
    j['models'][0]['file']='../game06/PuzzleRoom/geometry.gltf'
    j['models'].append(dict(file='../game06/MiniAdventure/Kestrel.glb',clip=0,pose=dict(gpu=True)))
    actor('Kestrel',[0,0,0],[1,1,1],[1,1,1],4)
    actor('Stage',[0,-.13,0],[26,.2,26],[.152,.18,.24])
    actor('Backdrop',[0,3,-4],[22,9,.24],[.055,.084,.162])
    for i in range(-8,9):
        actor('Seam',[i,-.027,0],[.007,.004,20],[.47,.56,.62])
        actor('Seam',[0,-.027,i],[20,.004,.007],[.47,.56,.62])
        actor('Rib',[i*.7,2.2,-3.84],[.042,5,.07],[.082,.159,.219])
    for s in (-1,1):
        actor('Strip light',[s*1.64,1.1,-3.78],[.036,3.6,.02],[.18,1.67,3.24])
    j['shots']=[shot([1.53,1.28,3.14],[0,.91,0],36)]
    m=j['models'][1];pose=m['pose']
    if name=='AN01':
        j['duration']=20
        for i in range(42):
            actor('Stair '+str(i),[0,i*.108-.061,i*.34],[3.4,.122,.34],[.11,.175,.24])
            actor('Edge '+str(i),[0,i*.108-.012,i*.34-.17],[3.4,.019,.01],[.54,.64,.73])
        j['shots']=[shot([3.95,1.46+t*.216,-1+t*.68],[0,.97+t*.216,t*.68],37,t) for t in (0,20)]
        m['clip']=1
        pose.update(ik=[dict(tip=k,pole=[0,0,2],level=True) for k in (5,11)])
        j['script']="""function on_frame(t)
  local phase=2*t
  move(1,0,phase*.108-.178,phase*.34)
  for i=1,2 do
    local stride=(phase+i-1)%2
    local f=math.min(1,math.max(0,(stride-.91)/1.09))
    local z=2*f*f*(3-2*f)-stride
    local lift=.155*math.sin(math.pi*f)
    if ik_goal then ik_goal(2,i,i==1 and -.112 or .112,.256+z*.108+lift,z*.34-.04,1) end
  end
end"""
    elif name=='AN03':
        pose.update(layer=2)
        curve(6,[(0,0),(2,1),(4,0),(5,1),(7,0)],1)
        j['script']='function on_frame(t) if pose_layer then pose_layer(2,t<3 and 2 or (t<6 and 3 or 4),math.sin(t*math.pi/3)^2) end end'
    elif name=='AN04':
        m['clip']=1;pose.update(layer=4,mask=1,blend=1)
        actor('Cargo',[0,1.29,.43],[.58,.33,.38],[.47,.29,.145])
    elif name=='CI03':
        j['shots']=[shot([.34,1.74,.72],[0,1.61,.05],36,exp=-.34)]
        j['shots'][0]['camera']['graphics'].update(depthOfField=True)
        curve(1,[(0,1.7),(1,.65),(5,.65),(10,1.24)])
        curve(2,[(0,1.6),(10,2.4)])
    elif name=='CI01':
        j['shots']+=[shot([-.7,1.63,1.73],[0,1.32,0],39,4),shot([-2,1.03,2],[0,1,0],41,9)]
        j['shots'][1]['ease']=2
        effect('Beacon',8,origin=[.65,.71,.2],light=8,color=[.25,1.47,3],rate=76,life=.78)
        curve(4,[(0,0),(1.3,1),(4,0),(6,2),(8,0)])
        curve(5,[(0,0),(2,7),(4,1),(6,12),(8,0)])
        curve(0,[(0,-1.7),(2,.1),(5,-.4),(9,.3)])
        curve(6,[(0,0),(3,1),(8,0)],1)
        pose.update(layer=4,mask=1)
        j['cues']=[dict(time=1.33,duration=2.2,event='ready',text='Ready  /  آماده'),dict(time=6,duration=2,event='go',text='Launch  /  پرواز')]
        j['script']='function on_event(tag,t) log(tag) end'
        j['motion']=[dict(actor=1,time=t,ease=1,pose=dict(position=[0,0,0],rotation=[0,v,0],scale=[1,1,1])) for t,v in ((0,0),(5,-38),(9,14))]
    save(name,'Kestrel')
for name in ['CI02','IN02','FX07','IN01']:
    model='MiniCircuit' if name=='IN01' else 'CoastalSkies'
    old=json.loads((games/model/(model+'.gaze')).read_bytes())
    j=new();j.update(actors=old['actors'],models=[dict(file='../game06/'+model+'/geometry.gltf')])
    for a in j['actors']:
        if a['name'] in ('Plume','Corona','Pilot') or a['name'].startswith(('Spark','Debris')):a['enabled']=False
    if name=='CI02':
        j['shots']=[shot([9,3.9,-12],[.1,2.27,-1],52,0),shot([6,3.2,-9],[0,2.29,-2],60,9)]
        a=next(a for a in j['actors'] if a['name']=='Canopy')
        for t,v in ((0,24),(5,0),(8,0)):
            j['motion'].append(dict(actor=a['id'],time=t,ease=1,pose=dict(a['transform'],rotation=[v,0,0])))
    if name=='IN02':
        j['shots']=[shot([184,160,346],[0,15,-174],52,0,17.4),shot([64,76,45],[0,8,-230],48,12,17.4)]
        for k in j['shots']:k['camera']['graphics'].update(physicalSky=True,volumetricClouds=True,volumetricFog=True,fogDensity=.0014)
    if name=='FX07':
        j['actors'][0]['transform']['position']=[0,140,0]
        j['shots']=[shot([20,147,10],[0,140,1],35,hour=17.2)]
        effect('Exhaust',6,parent=1,origin=[0,0,6.2],velocity=[0,0,12],color=[2.6,.61,.094],radius=1.5,light=21)
        curve(4,[(0,.23),(3,1.85),(7,.34),(11,1.6)])
    if name=='IN01':
        j['shots']=[shot([27.42,.84,3.6],[25,.65,0],39)]
        effect('Dust',7,origin=[24.14,.28,1.1],velocity=[0,.82,1.3],size=.22,color=[.42,.29,.18],endColor=[.68,.54,.42],gain=.36,stretch=1)
    save(name,model)

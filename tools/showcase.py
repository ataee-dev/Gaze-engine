"""Run from root with assets/Atelier.glb or assets/Salvage.glb as first argument."""
from geometry import *
import sceneio

name=out.stem
if name not in ('Atelier','Salvage'): raise ValueError('Choose Atelier.glb or Salvage.glb')
doc['scenes'][0]['name']=name
def surface(label,rgb,r=.55,metal=0,base='',emit=None):
    idx=mat(label,rgb,base,r)
    obj=doc['materials'][idx]
    obj['pbrMetallicRoughness']['metallicFactor']=metal
    if emit:
        obj.update(emissiveFactor=emit,extensions={'KHR_materials_emissive_strength':{'emissiveStrength':7}})
        doc['extensionsUsed']=['KHR_materials_emissive_strength']
    return idx

iron=surface('Powder coated steel',(.053,.07,.08),.39,.7)
brass=surface('Aged brass',(.63,.34,.12),.28,.88)
china=surface('Porcelain',(.83,.79,.65),.23)
bulb=surface('Filament',(1,.64,.27),emit=[1,.53,.19])
soot=surface('Black rubber',(.016,.017,.021),.81)
wood=surface('Walnut',(.8,.49,.32),.58,0,'weathered_planks')
def ring(m,c,r,w,axis=1):
    a,b=np.meshgrid(np.linspace(0,2*pi,41),np.linspace(0,2*pi,15))
    xyz=np.stack([(r+w*np.cos(b))*np.cos(a),w*np.sin(b),(r+w*np.cos(b))*np.sin(a)],axis=2)
    patch(m,xyz[:,:,[0,2,1]]+c if axis==2 else xyz+c,reverse=axis==2)

def cylinder(m,c,r,h):
    a=np.linspace(0,2*pi,33)
    patch(m,np.array([np.stack([rad*np.cos(a),a*0+y,rad*np.sin(a)],axis=1)
                      for rad,y in [(.001,-h/2),(r,-h/2),(r,h/2),(.001,h/2)]])+c)

def lamp(x,y,z):
    tube(iron,[(x,y,z),(x,4.4,z)],.013)
    cylinder(iron,(x,y+.075,z),.31,.14)
    cylinder(bulb,(x,y,z),.293,.035)
    finish('Pendant')

if name=='Atelier':
    wall=surface('Limestone',(.61,.55,.44),.92)
    velvet=surface('Peacock linen',(.024,.135,.145),.92)
    rug=surface('Ochre wool',(.32,.095,.029),.94)
    for i in range(24):
        box(wood,(i*.42-4.83,.47,0),(.417,.06,12))
    box(wall,(0,2.5,-5),(10,4,.2))
    box(wall,(5,2.5,0),(.2,4,10))
    box(wall,(0,4.52,0),(10,.17,12))
    for z in range(-5,7):
        box(iron,(-4.9,2.45,z),(.11,4,.055))
    for y in [.65,3.8]:box(iron,(-4.9,y,0),(.12,.06,12))
    for i in range(48):box(wood,(1.4+i*.074,2.46,-4.84),(.047,4,.11))
    for i in range(15):box(wood,(i*.71-4.97,4.31,0),(.105,.18,12))
    finish('Gallery')
    box(rug,(0,.516,-1),(5.5,.025,4.1))
    for i in range(5):box(brass,(0,.532,-2.95+i*.038),(5.3,.005,.009))
    for x in [-1.55,1.55]:
        for z in [-2.64,-1.85]:cylinder(brass,(x,.647,z),.039,.24)
    box(velvet,(0,.81,-2.25),(3.8,.29,1.24))
    for x in [-1.2,0,1.2]:
        box(velvet,(x,1.05,-2.2),(1.185,.22,.97))
        box(velvet,(x,1.37,-2.77),(1.18,.78,.2),tilt=-.12)
    for x in [-1.88,1.88]:box(velvet,(x,1.17,-2.23),(.22,.6,1.23))
    finish('Linen sofa')
    cylinder(wood,(0,.96,-.36),.88,.085)
    cylinder(brass,(0,.73,-.36),.31,.41)
    cylinder(china,(.26,1.12,-.33),.112,.26)
    for i in range(11):
        x,z=U(-.23,.23),U(-.23,.23)
        tube(brass,[(.26,1.2,-.33),(.26+x,1.54+U(0,.29),z-.33)],.005)
    for i in range(3):box([rug,china,iron][i],(-.28,1.035+i*.047,-.24),(.37,.042,.25),yaw=.18*i)
    finish('Coffee table')
    box(iron,(-1,2.85,-4.81),(3.1,1.74,.07))
    for i in range(21):
        h=.8+.57*sin(.31*i)
        box([brass,wood,rug][i%3],(-2.39+i*.138,2.13+h/2,-4.75),(.102,h,.048))
    finish('Relief')
    for x in [-2.45,0,2.45]:lamp(x,3.49,-1.22)
    eye,target=[2.95,2.15,4.65],[-.17,1.8,-1.46]
else:
    rust=surface('Oxidized steel',(.91,.27,.078),.75,.27,'weathered_planks')
    wet=surface('Damp pavement',(.59,.62,.65),.16,.02,'asphalt_02')
    zinc=surface('Zinc',(.39,.46,.49),.42,.72)
    rubber=surface('Tread',(.022,.023,.024))
    painted=surface('Safety yellow',(.81,.344,.024),.52,.23)
    for i in range(-5,6):
        for j in range(-5,6):box(wet,(4*i,.4,4*j),(4,.2,4))
    finish('Concrete yard')
    for z in [-9,-14]:
        box(iron,(0,3.55,z),(26,6,.25))
        for i in range(132):
            box(zinc,(i*.2-13,3.55,z+.14),(.154,6,.092))
        for x in [-8,0,8]:
            box(iron,(x,2.87,z+.25),(5.3,4.8,.19))
            for j in range(28):box(soot,(x,.64+j*.156,z+.36),(5.1,.125,.07))
            box(painted,(x,5.38,z+.34),(5.42,.19,.15))
            box(bulb,(x,5.87,z+.5),(1.3,.09,.19))
        box(iron,(0,6.65,z),(27,.28,2.1))
    finish('Rolling doors')
    for side in (-1,1):
        for i in range(5):
            x=side*6.4
            z=i*2.7-5
            box(rust,(x,1.67,z),(3,2.33,2.63))
            for j in range(14):box(iron,(x-side*1.52,1.67,z-1.26+j*.19),(.084,2.29,.032))
    finish('Scrap bins')
    for i in range(90):
        x=U(4.1,7)*random.choice([-1,1])
        box(random.choice([rust,zinc,iron]),(x,U(2.86,3.7),U(-6,5)),(U(.3,1.7),.12,.26),U(-1,1),U(-1,1),U(-1,1))
    finish('Offcuts')
    for i in range(11):
        x,z=U(-4.37,-2.8),i*.72-4.35
        cylinder([rust,painted,iron][i%3],(x,.985,z),.323,.97)
        for y in [.53,.84,1.16,1.45]:ring(iron,(x,y,z),.322,.017)
        cylinder(soot,(x+.18,1.474,z),.042,.016)
    finish('Oil drums')
    for i in range(5):
        for j in range(2+i%4):ring(rubber,(3.2+i*.34,.63+j*.264,2.4-i*.96),.31,.13)
    finish('Tire stacks')
    for i in range(4):
        x=1.44+i*.78
        box(china,(x,1.01,-3.56),(.74,1.02,.71))
        ring(zinc,(x,.966,-3.17),.239,.046,2)
        box(iron,(x,.966,-3.192),(.42,.42,.074))
        box(soot,(x,1.39,-3.184),(.55,.078,.04))
        box(china,(x,1.42,-5),(.74,1.84,.77))
        box(iron,(x,1.83,-4.607),(.73,.043,.05))
        box(zinc,(x+.26,1.48,-4.55),(.052,.51,.076))
    finish('Appliances')
    # Reuse the bundled GT geometry with salvage materials.
    raw=(root/'assets/Vesper.glb').read_bytes()
    size=struct.unpack_from('<I',raw,12)[0]
    v=json.loads(raw[20:20+size])
    def read(index):
        a=v['accessors'][index]
        view=v['bufferViews'][a['bufferView']]
        n={'SCALAR':1,'VEC2':2,'VEC3':3}[a['type']]
        return np.frombuffer(raw,'<u4' if n==1 else '<f4',a['count']*n,28+size+view['byteOffset']).reshape(-1,n).copy()
    for part in v['meshes'][-3:]:
        for primitive in part['primitives']:
            a=primitive['attributes']
            old=v['materials'][primitive['material']]['name']
            m={'Vermilion':rust,'Chrome':zinc,'Glass':iron,'Steel':iron,'Enamel':painted}.get(old,soot)
            collect(m,read(a['POSITION']),read(a['NORMAL']),read(a['TEXCOORD_0']),read(primitive['indices']))
        g=finish(part['name'],False)
        for x,y,z,yaw in [(-.56,.53,.38,.77),(-1.22,.53,-4.3,1.24),(-1.22,1.9,-4.3,1.41)]:
            if part['name']=='GT body':place(g,x,y,z,yaw)
            else:
                side=float(part['name'].split()[-1])
                for s in [-1,1]:place(g,x+side*.86*cos(yaw)+s*1.39*sin(yaw),y+.36,z-side*.86*sin(yaw)+s*1.39*cos(yaw),yaw)
    eye,target=[2.1,2.05,7.36],[0,1.74,-.8]

save()
project=json.loads((root/'studio/projects/Fjord.gaze').read_text())
project.update(title=name,script='',cues=[],motion=[],duration=8)
project['actors']=[dict(project['actors'][0],source=i,id=i+1,name=m['name']) for i,m in enumerate(doc['meshes'])]
shot=project['shots'][0]
shot['camera'].update(eye=eye,target=target,fov=46)
shot['camera']['grade'].update(exposure=-.25,bars=0,warmth=.04)
project['shots']=[shot,dict(shot,time=8,camera=dict(shot['camera'],eye=[eye[0]-1,eye[1]+.28,eye[2]-.55]))]
(root/'studio/projects'/(name+'.gaze')).write_text(json.dumps(project,indent=2)+'\n')

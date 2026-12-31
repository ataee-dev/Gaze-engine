"""Generate two instances of an original flexible aerofoil with a two-joint rig."""
import json, math, struct
from pathlib import Path
out=Path(__file__).parent
blob=bytearray()
views=[]
accessors=[]
def add(values,kind='SCALAR',component=5126):
    rows=[(v,) for v in values] if kind=='SCALAR' else values
    start=len(blob)
    fmt='<'+{5126:'f',5123:'H',5121:'B'}[component]*len(rows[0])
    for row in rows:
        blob.extend(struct.pack(fmt,*row))
    views.append(dict(buffer=0,byteOffset=start,byteLength=len(blob)-start))
    while len(blob)%4:blob.append(0)
    a=dict(bufferView=len(views)-1,componentType=component,count=len(rows),type=kind)
    if kind in ('VEC3','SCALAR'):
        a.update(min=list(map(min,zip(*rows))),max=list(map(max,zip(*rows))))
    accessors.append(a)
    return len(accessors)-1

p,n,d,dn,uv,colors,joints,weights,indices=([] for _ in range(9))
width,height=64,32
for i in range(width+1):
    x=3*(i/width-.5)
    w=max(0,min(1,x+.5))
    for j in range(height+1):
        a=math.tau*j/height
        y,z=math.cos(a),math.sin(a)
        p.append((x,.096*y,.35*z))
        q=math.hypot(y/.096,z/.35)
        ny,nz=y/.096/q,z/.35/q
        n.append((0,ny,nz))
        d.append((0,-.26*x*x,0))
        dx=.52*x*ny
        mag=math.hypot(dx,1)
        dn.append((dx/mag,ny/mag-ny,nz/mag-nz))
        uv.append((i/width,j/height))
        colors.append((.83,.32,.045,1) if abs(x)>1.30 or .97<abs(x)<1.07 else (.034,.21,.33,1))
        joints.append((0,1,0,0))
        weights.append((1-w,w,0,0))
        if i and j:
            k=len(p)-1
            r=k-height-1
            indices.extend((r-1,r,k,k,k-1,r-1))
attrs=dict(POSITION=add(p,'VEC3'),NORMAL=add(n,'VEC3'),TEXCOORD_0=add(uv,'VEC2'),
           COLOR_0=add(colors,'VEC4'),JOINTS_0=add(joints,'VEC4',5121),WEIGHTS_0=add(weights,'VEC4'))
primitive=dict(attributes=attrs,indices=add(indices,component=5123),material=0,
               targets=[dict(POSITION=add(d,'VEC3'),NORMAL=add(dn,'VEC3'))])
ibm=add([(1,0,0,0,0,1,0,0,0,0,1,0,x,0,0,1) for x in (0,-.30)],'MAT4')
times=add([0,2])
samplers=[]
channels=[]
def channel(node,path,values,kind,mode):
    channels.append(dict(sampler=len(samplers),target=dict(node=node,path=path)))
    samplers.append(dict(input=times,output=add(values,kind),interpolation=mode))
channel(0,'translation',[(0,0,0),(0,.38,0)],'VEC3','LINEAR')
angle=math.radians(25)
channel(1,'rotation',[(0,0,0,1),(0,0,math.sin(angle),math.cos(angle))],'VEC4','LINEAR')
channel(2,'weights',[0,0,.5,0,1,0],'SCALAR','CUBICSPLINE')
channel(3,'scale',[(1,1,1),(.85,.85,.85)],'VEC3','STEP')
doc=dict(asset=dict(version='2.0'),scene=0,scenes=[dict(nodes=[0,2,3])],
         nodes=[dict(children=[1]),dict(translation=[.3,0,0]),dict(mesh=0,skin=0,weights=[0]),
                dict(mesh=0,translation=[0,-.66,0],weights=[.16])],
         skins=[dict(joints=[0,1],inverseBindMatrices=ibm,skeleton=0)],
         meshes=[dict(primitives=[primitive],weights=[.4])],
         materials=[dict(doubleSided=True,pbrMetallicRoughness=dict(metallicFactor=.48,roughnessFactor=.29))],
         animations=[dict(name='Flex',samplers=samplers,channels=channels)],
         accessors=accessors,bufferViews=views,buffers=[dict(uri='wing.bin',byteLength=len(blob))])
(out/'wing.bin').write_bytes(blob)
(out/'wing.gltf').write_text(json.dumps(doc,indent=2)+'\n')

"""Generate the Solis fjord glTF 2.0 binary from the cached CC0 inputs."""
import fnmatch, json, math, os, random, struct, sys
from pathlib import Path
import numpy as np
from scipy.ndimage import map_coordinates
from math import sin,cos,pi
root=Path(__file__).resolve().parents[1]
out=Path(sys.argv[1] if len(sys.argv)>1 else 'Solis-rebuilt.glb').resolve()
source=root/'assets'/'Solis.glb'
if out==source:raise ValueError("Choose a different output path")
os.chdir(root/'tools'/'inputs')
# Reuse the bundled texture bytes without creating duplicate files.
raw=source.read_bytes()
size=struct.unpack_from('<I',raw,12)[0]
original=json.loads(raw[20:20+size])
embedded={}
for image in original['images']:
    v=original['bufferViews'][image['bufferView']]
    start=28+size+v.get('byteOffset',0)
    key=image['name']+('.png' if image['mimeType']=='image/png' else '.jpg')
    embedded[key]=raw[start:start+v['byteLength']]
del raw
random.seed(114)
rng=np.random.default_rng(42)
U=random.uniform
data=bytearray()
doc=dict(asset=dict(version='2.0',generator='Solis'),scene=0,scenes=[dict(name='Solis Fjord',nodes=[])],
         meshes=[],nodes=[],materials=[],textures=[],images=[],accessors=[],bufferViews=[])
def add(key,**values):
    doc[key].append(values)
    return len(doc[key])-1
def view(b):
    pos=len(data)
    data.extend(b)
    data.extend(bytes(-len(data)%4))
    return add('bufferViews',byteOffset=pos,byteLength=len(b),buffer=0)
def acc(a,dim):
    a=np.asarray(a,dtype='<u4' if dim==1 else '<f4').reshape(-1,dim)
    vi=view(a.tobytes())
    doc['bufferViews'][vi]['target']=34963 if dim==1 else 34962
    return add('accessors',bufferView=vi,componentType=5125 if dim==1 else 5126,
               count=len(a),type='SCALAR' if dim==1 else f'VEC{dim}',min=a.min(0).tolist(),max=a.max(0).tolist())
textures={}
def tex(p):
    if '/textures/' in p:
        folder,pattern=p.split('/textures/')
        p=folder+pattern
    p=fnmatch.filter(embedded.keys(),p)[0]
    if p not in textures:
        img=add('images',name=Path(p).stem,bufferView=view(embedded[p]),mimeType='image/png' if p.endswith('.png') else 'image/jpeg')
        textures[p]=add('textures',source=img)
    return dict(index=textures[p])
def mat(name,col=(1,1,1),base='',rough=.8):
    p=dict(baseColorFactor=[*col,1],metallicFactor=0,roughnessFactor=rough)
    m=dict(name=name,pbrMetallicRoughness=p,doubleSided=True)
    if base.endswith('.png'):
        p['baseColorTexture']=tex(base)
        m.update(alphaMode='MASK',alphaCutoff=.35)
    elif base:
        pattern=base.split(':')[0]+'/textures/*'+(base.split(':')[1]+'_' if ':' in base else '')
        p['baseColorTexture']=tex(pattern+'diff*.jpg')
        m['normalTexture']=tex(pattern+'nor_gl*.jpg')
    if name=='Light':m['emissiveFactor']=[1,.42,.09]
    return add('materials',**m)
def prim(m,p,n,t,i):
    n=np.asarray(n,float).reshape(-1,3)
    n/=np.maximum(np.linalg.norm(n,axis=1,keepdims=True),1e-10)
    attr=dict(POSITION=acc(p,3),NORMAL=acc(n,3),TEXCOORD_0=acc(t,2))
    if "normalTexture" in doc["materials"][m]:
        idx=np.asarray(i,int).reshape(-1,3)
        pos=np.asarray(p,float).reshape(-1,3);uv=np.asarray(t,float).reshape(-1,2)
        a,b,c=idx.T
        e1=pos[b]-pos[a]; e2=pos[c]-pos[a]
        u=uv[b]-uv[a];v=uv[c]-uv[a]
        det=u[:,0]*v[:,1]-u[:,1]*v[:,0]
        sign=np.sign(det)[:,None]
        tang=(e1*v[:,1:2]-e2*u[:,1:2])*sign
        bit=(e2*u[:,:1]-e1*v[:,:1])*sign
        T=np.zeros_like(n);B=np.zeros_like(n)
        for corners in idx.T:
            np.add.at(T,corners,tang);np.add.at(B,corners,bit)
        T-=(T*n).sum(1,keepdims=True)*n
        fallback=np.linalg.norm(T,axis=1)<1e-9
        T[fallback]=np.cross(n[fallback],np.eye(3)[np.argmin(abs(n[fallback]),axis=1)])
        T/=np.linalg.norm(T,axis=1,keepdims=True)
        W=np.where((np.cross(n,T)*B).sum(1)<0,-1.,1.)
        attr["TANGENT"]=acc(np.column_stack([T,W]),4)
    return dict(material=m,attributes=attr,indices=acc(i,1))
def mesh(name,pr):return add('meshes',name=name,primitives=pr)
def place(idx,x=0,y=0,z=0,a=0,s=1):
    j=add('nodes',mesh=idx,name=doc['meshes'][idx]['name'],translation=[float(x),float(y),float(z)],
          rotation=[0,sin(a/2),0,cos(a/2)],scale=[float(s)]*3)
    doc['scenes'][0]['nodes'].append(j)
def import_mesh(key,idx,mats,cells=0):
    d=json.load(open(key+'/model.gltf'))
    raw=Path(key,d['buffers'][0]['uri']).read_bytes()
    def read(i):
        a=d['accessors'][i];v=d['bufferViews'][a['bufferView']]
        k=dict(SCALAR=1,VEC2=2,VEC3=3)[a['type']]
        return np.frombuffer(raw,{5126:'<f4',5123:'<u2',5125:'<u4'}[a['componentType']],a['count']*k,
                             v.get('byteOffset',0)+a.get('byteOffset',0)).reshape(-1,k)
    parts=[]
    for p in d['meshes'][idx]['primitives']:
        at=p['attributes']
        pos,n,t=[read(at[a]) for a in ('POSITION','NORMAL','TEXCOORD_0')]
        ids=read(p['indices']).reshape(-1,3)
        if cells:
            bins=np.floor((pos-pos.min(0))/np.ptp(pos,axis=0)*cells).astype(int)
            _,first,mapping=np.unique(bins,axis=0,return_index=True,return_inverse=True)
            pos,n,t=pos[first],n[first],t[first]
            ids=mapping.ravel()[ids]
            ids=ids[(ids[:,0]!=ids[:,1])&(ids[:,1]!=ids[:,2])&(ids[:,0]!=ids[:,2])]
            use,indices=np.unique(ids,return_inverse=True)
            pos,n,t,ids=pos[use],n[use],t[use],indices.reshape(-1,3)
        parts.append(prim(mats[p['material']],pos,n,t,ids))
    return mesh(key+str(idx)+('_low' if cells else ''),parts)
# A single continuous, nonuniform height grid with finer spacing near the jetty.
noise=rng.normal(size=(512,512))
def fbm(x,z,scale,octaves):
    v=0
    for i in range(octaves):
        v+=map_coordinates(noise,[x/scale+11*i,z/scale+17*i],order=1,mode='wrap')*(.54**i)
        scale*=.49
    return v
def grid(x,z,h,step,m,name):
    dx,dz=np.gradient(h,x,z)
    n=np.stack((-dx,np.ones_like(h),-dz),-1)
    n/=np.linalg.norm(n,axis=-1,keepdims=True)
    X,Z=np.meshgrid(x,z,indexing='ij')
    a=np.arange(h.size).reshape(h.shape)[:-1,:-1].ravel()
    b=a+len(z)
    ids=np.stack([a,a+1,b,b,a+1,b+1],axis=1)
    ids=ids.reshape(-1,3)
    ids=ids[h.ravel()[ids].max(axis=1)>-2.0]
    use,idx=np.unique(ids,return_inverse=True)
    pos=np.stack([X,h,Z],-1).reshape(-1,3)[use]
    texcoords=np.stack([X+h*.36,Z-h*.56],-1).reshape(-1,2)[use]/step
    place(mesh(name,[prim(m,pos,n.reshape(-1,3)[use],texcoords,idx)]))
def axis(r,k):
    t=np.linspace(-1,1,k)
    return 32*t+(r-32)*t**3
x=axis(180,349); z=axis(185,347)
X,Z=np.meshgrid(x,z,indexing='ij')
bank=np.minimum(11+np.maximum(0,-Z-10)*.39-X+3*np.sin(Z*.22),X+20+np.maximum(-Z*.26,0)+5*np.sin(Z*.14))
bank=np.minimum(bank,18-Z+2*np.sin(X*.38))
bank=np.minimum(bank,Z+123+10*np.sin(X*.07))
bank=np.minimum(bank,np.hypot((X-8)*.83,Z+14)-8.8)
h=-bank*.30+fbm(X,Z,4,6)*.57+np.maximum(-bank,0)*(.2*fbm(X,Z,18,4)+.09)
h=np.maximum(-4,h)
h=np.minimum(h, .14+np.maximum(0,np.hypot(X-6,Z+10)-4)*1.5)
grid(x,z,h,4,mat('Shore',(.77,.78,.7),'rock_ground_02'),'Shore')
# Several mountain ranges, sculpted ridges and eroded slopes.
r=np.linspace(-820,820,645); X,Z=np.meshgrid(r,r,indexing='ij')
H=np.full_like(X,-16.)
for cx,cz,height,slope in [(-230,-295,135,.88),(-130,-320,92,.84),(80,-360,110,.78),(220,-340,165,.88),
                           (-325,-150,153,.91),(290,-90,117,.8),(-480,50,180,.7),(-90,390,110,.8),
                           (150,365,140,.9),(-140,-640,116,.58),(-50,-520,81,.63),(32,-610,100,.67)]:
    H=np.maximum(H,height-slope*np.hypot(X-cx,(Z-cz)*1.12))
rough=fbm(X,Z,29,6)
H+=np.clip((H+16)/56,0,1)*(rough*10-abs(fbm(X,Z,58,5))*19+7)
grid(r,r,H,46,mat('Alpine',(.8,.82,.86),'aerial_rocks_02'),'Ridgeline')
water=mat('Water',(.016,.095,.105),rough=.1)
place(mesh('Lake',[prim(water,[[-260,0,-260],[-260,0,260],[260,0,260],[260,0,-260]],[[0,1,0]]*4,[[0,0],[0,1],[1,1],[1,0]],[0,1,2,2,3,0])]))
rock=mat('Granite',(.69,.7,.74),'rock_moss_set_01')
rocks=[import_mesh('rock_moss_set_01',i,[rock]) for i in [0,2,3,5]]
def sample(xp,zp):
    return h[np.searchsorted(x,xp),np.searchsorted(z,zp)]
pebbles=[import_mesh('rock_moss_set_01',i,[rock],8) for i in [0,2,3,5]]
for _ in range(3300):
    a,b=U(-36,36),U(-52,22); y=sample(a,b)
    if -.74<y<1.6 and (a<-.7 or a>5.5 or b>11) and (b>11 or math.hypot(a-6,b+10)>5.7):
        s=.055+1.12*random.random()**3
        place(random.choice(pebbles if s<.7 or b< -14 or abs(a)>16 else rocks),a,y-.11*s,b,U(-pi,pi),s)
for a,b,s in [(-4.4,12,1.35),(-3.1,11,.66),(-5.3,9,.71),(4.5,12.9,1.45),(3.3,13,.83),(-7,6,1.7),(9,-3,1.68),(11,-1,1.44)]:
    place(random.choice(rocks),a,-.25*s,b,U(0,6),s)
trees=[]
for i in range(3):
    p=[];t=[];n=[];ids=[]
    for j in range(3):
        a=j*pi/3
        for u,v in [(0,1),(1,1),(1,0),(0,0)]:
            p.append([cos(a)*(u-.5)*.49,1-v,sin(a)*(u-.5)*.49])
            t.append([u,v]);n.append([0,1,0])
        ids.extend([j*4+k for k in [0,1,2,2,3,0]])
    trees.append(mesh('Silver fir '+str(i),[prim(mat('Fir'+str(i),(.72,.8,.69),'fir%d.png'%i),p,n,t,ids)]))
for _ in range(15800):
    a,b=U(-138,138),U(-156,125); y=sample(a,b)
    if y<.47 or y>54 or math.hypot(a-6,b+10)<6.6 or (-7<a<7 and 9<b<27):continue
    ht=U(4.5,17)*(.68 if y<1.6 else 1)
    place(random.choice(trees),a,y-.065*ht,b,U(0,3),ht)
for a,b,ht in [(11,-13,17),(14,-16,19),(10,-20,14),(1,-18,11),(-2,-24,18),(14,-4,15),(-14,4,21)]:
    tree=random.choice(trees)
    if sample(a,b)>.25:place(tree,a,sample(a,b)-.5,b,0,ht)
# Timber cabin. Merge all hard-surface parts by material.
from collections import defaultdict
groups=defaultdict(lambda:[[],[],[],[]])
red=mat('Oxide red',(.96,.105,.054),'weathered_planks')
oak=mat('Oak',(.48,.33,.23),'weathered_planks')
black=mat('Iron',(.037,.045,.048),rough=.35)
ivory=mat('Ivory',(.81,.75,.59))
slate=mat('Slate',(.4,.42,.46),'grey_roof_tiles')
glow=mat('Light',(1,.41,.075))
def quad(m,q):
    p,n,t,ids=groups[m]
    d=q[1]-q[0];e=q[3]-q[0];N=np.cross(d,e)
    N=N/np.linalg.norm(N)
    w,l=np.linalg.norm(d)/2,np.linalg.norm(e)/2
    ids.extend([len(p)+k for k in [0,1,2,2,3,0]])
    p.extend(q);n.extend([N]*4);t.extend([[0,0],[w,0],[w,l],[0,l]])
def box(m,x,y,z,w,h,d,angle=0):
    c,s=cos(angle),sin(angle)
    corners=np.array([[a*w/2,b*h/2,f*d/2] for f in [-1,1] for b in [-1,1] for a in [-1,1]])
    pts=corners@np.array([[c,s,0],[-s,c,0],[0,0,1]])+[x,y,z]
    for face in [[4,5,7,6],[1,0,2,3],[0,4,6,2],[5,1,3,7],[6,7,3,2],[0,1,5,4]]:
        quad(m,pts[face])
box(oak,0,.78,.62,7.8,.34,9.45)
for a in [-3.6,-1.7,0,1.7,3.6]:
    for b in [-3,0,3.1,5.1]:box(oak,a,-.68,b,.29,2.9,.29)
for j in range(-16,17):
    a=j*.19; h=3.55+.87*(3.13-abs(a))
    for b in [-3.5,3.5]:
        box(red,a,.89+h/2,b,.189,h,.14)
        box(red,a-.09,.89+h/2,b+.084*np.sign(b),.036,h,.05)
for side in [-1,1]:
    for j in range(-18,19):box(red,3.12*side,2.685,j*.19,.16,3.55,.184)
    for b in [-3.57,3.57]:box(ivory,3.13*side,2.69,b,.19,3.6,.19)
    theta=-side*math.atan(.87)
    box(slate,side*1.82,5.72,0,4.87,.2,8.35,theta)
    for b in [-4.18,4.18]:
        box(ivory,side*1.82,5.68,b,4.96,.21,.115,theta)
        box(oak,side*1.82,5.48,b-.1,4.81,.18,.16,theta)
    box(black,side*3.65,4.04,0,.13,.18,8.36)
    box(ivory,side*3.23,1.08,0,.15,.13,7.2)
box(black,0,7.36,0,.24,.14,8.44)
box(black,1.99,6.42,-.97,.45,2.72,.43)
box(black,1.99,7.8,-.97,.57,.13,.56)
def win(x,y,z,w,h,side=False):
    def part(m,a,b,c,i,j,k):
        if side:box(m,x+np.sign(x)*c,y+b,z+a,k,j,i)
        else:box(m,x+a,y+b,z+c,i,j,k)
    part(oak,0,0,.035,w+.22,h+.22,.15)
    part(glow,0,0,.126,w,h,.03)
    for a in [-1,1]:
        part(ivory,a*(w+.08)/2,0,.153,.083,h+.18,.115)
        part(ivory,0,a*(h+.08)/2,.155,w+.18,.085,.12)
    part(black,0,0,.16,.053,h,.035)
    for k in [-1,1]:
        part(oak,k*(w*.5+.17),0,.06,.105,h+.31,.11)
    for a in [-1,1]:part(black,0,a*h/6,.16,w,.043,.04)
    part(ivory,0,-h/2-.1,.21,w+.32,.07,.28)
for a in [-1.88,1.88]:
    win(a,2.64,3.59,1.18,1.56)
    for b in [-1.98,.02,2.02]:win(np.sign(a)*3.2,2.61,b,1.12,1.47,True)
win(0,5.18,3.59,1.05,1.17)
box(ivory,0,2.21,3.63,1.48,2.61,.12)
box(oak,0,2.15,3.72,1.25,2.42,.09)
win(0,2.65,3.76,.78,.87)
box(black,.45,2.01,3.82,.18,.06,.12)
for side in [-1,1]:
    for j in range(6):
        box(oak,side*3.73,1.38,-3.6+j*1.75,.119,1.1,.119)
    box(oak,side*3.73,1.92,.8,.146,.11,8.91)
    for y in [1.32,1.61]:box(oak,side*3.73,y,.8,.056,.055,8.91)
    for a in [1.4,2.54,3.73]:box(oak,side*a,1.38,5.15,.12,1.14,.12)
    for y in [1.32,1.61,1.92]:box(oak,side*2.56,y,5.15,2.42,.09,.11)
    box(black,side*3.73,2.13,5.15,.235,.42,.235)
    box(glow,side*3.73,2.15,5.15,.25,.25,.25)
# Eaves and rail details
for a in [-1,1]:
    box(oak,a*3.1,2.52,4.05,.14,3.35,.14)
    box(oak,a*2.83,3.89,4.05,.95,.12,.135,-a*.72)
    box(black,a*3.73,2.36,5.15,.36,.065,.36)
    for j in range(4):
        box(black,a*3.73+(.124 if j%2 else -.124),2.15,5.15+(.124 if j>1 else -.124),.023,.28,.023)
    for j in range(5):
        box(oak,a*(.48+j*.55),6.55-j*.48,3.84,.12,.25,.56)
    for j in range(3):
        box(black,a*.19,6.37-j*.112,3.63,.37,.056,.09)
box(oak,0,4.38,3.75,6.55,.18,.39)
box(black,0,3.88,3.9,.26,.085,.29)
box(glow,0,3.75,3.9,.165,.19,.175)
house=mesh('Fjord lodge',[prim(m,*g) for m,g in groups.items()])
angle=-.55
place(house,6,0,-10,angle)
pier=[mat('Pier '+k,(.9,.87,.8),'modular_wooden_pier:'+k) for k in ['poles','planks']]
dock=import_mesh('modular_wooden_pier',2,pier)
for j in range(4):
    a,b=-1,5.48+j*2.91
    place(dock,6+cos(angle)*a+sin(angle)*b,-1.76,-10-sin(angle)*a+cos(angle)*b,angle)
doc['buffers']=[dict(byteLength=len(data))]
js=json.dumps(doc,separators=(',',':'),allow_nan=False).encode()
js+=b' '*(-len(js)%4)
out.write_bytes(struct.pack('<4sIII4s',b'glTF',2,28+len(js)+len(data),len(js),b'JSON')+js+struct.pack('<I4s',len(data),b'BIN\0')+data)
print(len(doc['nodes']),len(data),out)

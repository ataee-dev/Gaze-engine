"""Binary glTF writer and reusable terrain primitives for Vesper Pass."""
import fnmatch, json, math, os, random, struct, sys
from pathlib import Path
import numpy as np
from scipy.ndimage import map_coordinates
from math import sin,cos,pi
root=Path(__file__).resolve().parents[1]
out=Path(sys.argv[1] if len(sys.argv)>1 else 'Vesper-rebuilt.glb').resolve()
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
# Recover additional CC0 scans from a previous build, or from the source cache.
if len(sys.argv)>2:
    for folder in ('asphalt_02','pine_bark','grass_ground'):
        for f in (Path(sys.argv[2])/folder/'textures').glob('*.jpg'):
            embedded[f.name]=f.read_bytes()
else:
    raw=(root/'assets'/'Vesper.glb').read_bytes()
    size=struct.unpack_from('<I',raw,12)[0]
    prior=json.loads(raw[20:20+size])
    for image in prior['images']:
        v=prior['bufferViews'][image['bufferView']]
        start=28+size+v.get('byteOffset',0)
        embedded[image['name']+('.png' if image['mimeType']=='image/png' else '.jpg')]=raw[start:start+v['byteLength']]
    del raw
random.seed(114)
rng=np.random.default_rng(42)
U=random.uniform
data=bytearray()
doc=dict(asset=dict(version='2.0',generator='Gaze'),scene=0,scenes=[dict(name='Vesper Pass',nodes=[])],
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

def save():
    doc['buffers']=[dict(byteLength=len(data))]
    js=json.dumps(doc,separators=(',',':'),allow_nan=False).encode()
    js+=b' '*(-len(js)%4)
    out.write_bytes(struct.pack('<4sIII4s',b'glTF',2,28+len(js)+len(data),len(js),b'JSON')+js+struct.pack('<I4s',len(data),b'BIN\0')+data)
    print(len(doc['nodes']),len(data),out)

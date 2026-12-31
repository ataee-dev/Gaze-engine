"""Shared primitives for Gaze showcase scenes."""
from sceneio import *
from collections import defaultdict

def normalized(v):
    return v / np.maximum(np.linalg.norm(v,axis=-1,keepdims=True),1e-10)

def patch(m,q,uv=None,reverse=False,flat=False):
    a,b=q.shape[:2]
    dx,dy=np.gradient(q,axis=(0,1))
    n=normalized(np.cross(dx,dy))*(-1 if reverse else 1)
    if uv is None:
        uv=np.stack(np.meshgrid(np.linspace(0,1,a),np.linspace(0,1,b),indexing='ij'),axis=-1)
    k=np.arange(a*b).reshape(a,b)[:-1,:-1].ravel()
    f=np.stack([k,k+b,k+1,k+b,k+b+1,k+1],axis=1).reshape(-1,3)
    if reverse:f=f[:,::-1]
    if flat:
        q=q.reshape(-1,3)[f]
        n=normalized(np.cross(q[:,1]-q[:,0],q[:,2]-q[:,0]))[:,None,:].repeat(3,axis=1)
        uv=uv.reshape(-1,2)[f];f=np.arange(f.size)
    collect(m,q,n,uv,f)

parts=defaultdict(list)
def collect(m,p,n,uv,ids):
    parts[m].append((np.array(p).reshape(-1,3),np.array(n).reshape(-1,3),np.array(uv).reshape(-1,2),np.array(ids).reshape(-1)))

def finish(name,spawn=True):
    batches=[]
    for m,shapes in parts.items():
        count=0;inds=[]
        for p,n,t,i in shapes:inds.append(i+count);count+=len(p)
        batches.append(prim(m,*[np.concatenate(v) for v in list(zip(*shapes))[:3]],np.concatenate(inds)))
    parts.clear()
    idx=mesh(name,batches)
    if spawn:place(idx)
    return idx

def box(m,c,dim,yaw=0,tilt=0,roll=0):
    x,y,z=dim
    p=np.array([[a*x/2,b*y/2,f*z/2] for f in [-1,1] for b in [-1,1] for a in [-1,1]])
    for (i,j),angle in [((0,1),roll),((1,2),tilt),((2,0),yaw)]:
        p[:,[i,j]]=p[:,[i,j]]@np.array([[cos(angle),sin(angle)],[-sin(angle),cos(angle)]])
    faces=[[4,5,7,6],[1,0,2,3],[0,4,6,2],[5,1,3,7],[6,7,3,2],[0,1,5,4]]
    q=p[faces]+c
    ns=normalized(np.cross(q[:,1]-q[:,0],q[:,2]-q[:,0]))
    collect(m,q,ns[:,None,:].repeat(4,axis=1),[[0,1],[1,1],[1,0],[0,0]]*6,
            np.arange(6)[:,None]*4+np.array([0,1,2,2,3,0]))

def tube(m,path,radius,k=10):
    p=np.array(path,dtype=float);t=normalized(np.gradient(p,axis=0))
    u=normalized(np.cross(t,[0,1,0] if abs(t[0,1])<.9 else [0,0,1]))
    v=np.cross(t,u)
    a=np.linspace(0,2*pi,k+1)
    offset=np.cos(a)[None,:,None]*u[:,None,:]+np.sin(a)[None,:,None]*v[:,None,:]
    patch(m,p[:,None,:]+radius*offset,reverse=True)


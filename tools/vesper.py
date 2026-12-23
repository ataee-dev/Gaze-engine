"""Generate Vesper Pass, the Gaze GT coupe and the matching physics centerline."""
from sceneio import *
from collections import defaultdict
from scipy.interpolate import PchipInterpolator
from scipy.ndimage import gaussian_filter
from scipy.spatial import cKDTree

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

# Uniform samples in polar angle. Physics uses the exact vertices of the asphalt ribbon.
count=1024
t=np.linspace(0,2*pi,count+1)
r=232+24*np.sin(3*t)+17*np.sin(5*t+.4)+10*np.cos(7*t)+5*np.cos(11*t+.7)
y=6.7+3.1*np.sin(t*3-.6)+2.4*np.cos(4*t+.45)+1.2*np.sin(t*7)
path=np.stack([r*np.cos(t),y,-r*np.sin(t)],axis=1)
forward=np.roll(path[:-1],-1,axis=0)-np.roll(path[:-1],1,axis=0)
forward=normalized(np.vstack([forward,forward[0]]))
right=normalized(np.cross(forward,[0,1,0]))
distance=np.r_[0,np.cumsum(np.linalg.norm(np.diff(path,axis=0),axis=1))]
print('Circuit length',distance[-1])
np.savetxt(out.with_suffix('.track'),path[:-1],fmt='%.6f')
road=mat('Asphalt',(.58,.59,.63),'asphalt_02',.7)
stone=mat('Granite',(.69,.75,.73),'rock_moss_set_01')
steel=mat('Steel',(.32,.355,.38),rough=.35)
black=mat('Carbon',(.018,.021,.027),rough=.47)
ivory=mat('Enamel',(.82,.83,.76))
led=mat('Amber',(1,.34,.035))
glass=mat('Glass',(.012,.029,.045),rough=.085)
paint=mat('Vermilion',(.97,.133,.012),rough=.21)
jewel=mat('Ruby',(.96,.012,.008))
lamp=mat('Lamp',(1,.94,.85))
rubber=mat('Rubber',(.016,.017,.02))
chrome=mat('Chrome',(.48,.49,.5),rough=.18)
for m in [jewel,lamp,led]:doc['materials'][m]['emissiveFactor']=doc['materials'][m]['pbrMetallicRoughness']['baseColorFactor'][:3]
for m in [chrome,steel,paint]:doc['materials'][m]['pbrMetallicRoughness']['metallicFactor']=.65
def ribbon(m,widths,heights):
    q=path[:,None,:]+right[:,None,:]*np.array(widths)[None,:,None]
    q[:,:,1]+=heights
    uv=np.stack(np.meshgrid(widths,distance),axis=-1)
    patch(m,q,uv,True)

ribbon(road,[-5.25,-4.75,-2.35,0,2.35,4.75,5.25],[-.086,-.053,-.026,0,-.026,-.053,-.086])
finish('Pass road')
for side in [-1,1]:
    ribbon(steel,np.array([5.8,5.7,5.78,5.69,5.77,5.74])*side,[.37,.415,.51,.575,.661,.68])
    ribbon(steel,np.array([5.74,5.9])*side,[.68,.67])
finish('Corrugated guardrail')
box(steel,(0,.24,0),(.13,.96,.095))
box(black,(0,.756,0),(.15,.16,.1))
box(led,(0,.767,0),(.12,.081,.11))
post=finish('Amber roadside reflector',False)
for j in range(0,count,3):
    for sign in [-1,1]:
        v=path[j]+sign*right[j]*5.85
        place(post,*v,math.atan2(-forward[j,0],-forward[j,2]))
# Bent steel luminaires.
tube(steel,[(0,-.25,0),(0,5.25,0),(-.15,5.85,0),(-.55,6.1,0),(-2.2,6.32,0)],.084)
box(black,(-2.21,6.3,0),(1.05,.15,.41))
box(lamp,(-2.21,6.21,0),(.92,.032,.32))
box(steel,(0,.32,0),(.28,1.1,.28))
lantern=finish('Pass luminaire',False)
for j in range(0,count,24):
    place(lantern,*(path[j]+right[j]*6.25),math.atan2(-forward[j,0],-forward[j,2]))
# Side banks. A strip following the curvature joins a radial terrain outside the road.
bank=mat('Bank',(.72,.72,.69),'rock_ground_02')
grass=mat('Sward',(.94,.82,.59),'grass_ground')
radial=np.stack([np.cos(t),np.zeros_like(t),-np.sin(t)],axis=-1)
forests=[]
for side in [-1,1]:
    d=np.r_[5.15,5.8,6.6,7.8,9.3,11,13,16,19,23,28,34,41,49,58,68,80,95,115,145,185,235]
    if side<0:d=d[:13]
    f=np.clip((d-8)/42,0,1)[None,:,None]
    q=path[:,None,:]+side*d[None,:,None]*((1-f)*right[:,None,:]+f*radial[:,None,:])
    X,Y,Z=q.transpose(2,0,1)
    val=fbm(X,Z,6,6)
    if side>0:
        H=Y-.13+np.maximum(0,d-6.8)*(.35+.20*np.cos(t*6)[:,None]+.085*fbm(X,Z,22,4))
    else:
        H=Y-.13-np.maximum(0,d-6.8)*(.65+.25*np.sin(t*8)[:,None])
        H[:,-1]=-9
    q[:,:,1]=H+val*np.clip((d-6.3)/5,0,1)*1.45
    q[-1]=q[0]
    uv=np.stack([q[:,:,0]+q[:,:,1]*.23,q[:,:,2]-q[:,:,1]*.41],axis=-1)/4.
    patch(bank,q[:,:5],uv[:,:5],side>0)
    patch(grass if side==1 else bank,q[:,4:],uv[:,4:],side>0)
    forests.append(q)
finish('Embankment')
water=mat('Water',(.012,.082,.107),rough=.08)
axis=np.linspace(-340,340,257)
X,Z=np.meshgrid(axis,axis,indexing="ij")
patch(water,np.stack([X,X*0,Z],axis=2),reverse=True)
finish('Lake')
# Snowline, glacial cirques and granite spurs.
axis=np.linspace(-910,910,423)
X,Z=np.meshgrid(axis,axis,indexing='ij')
H=np.full_like(X,-25.)
for i in range(44):
    a=i*2*pi/44
    rad=U(445,788);height=U(98,227)
    H=np.maximum(H,height-U(.68,1.35)*np.hypot(X-rad*cos(a),(Z-rad*sin(a))*U(.8,1.24)))
H+=np.clip((H+25)/55,0,1)*(fbm(X,Z,62,6)*13-abs(fbm(X,Z,87,5))*19+7)
H=gaussian_filter(H,1.14)
H=np.minimum(H,(np.hypot(X,Z)-326)*1.33-8)
grid(axis,axis,H,46,mat('Alpine',(.8,.82,.87),'aerial_rocks_02'),'Summits')
# Shared LOD meshes, needle cards and tapered fluted trunks.
bark=mat('Bark',(.77,.72,.67),'pine_bark')
tree=[]
for i in range(3):
    leaves=mat('Fir'+str(i),(.69,.78,.62),'fir%d.png'%i)
    for j in range(3):
        a=j*pi/3
        Uv,Vv=np.meshgrid([0.,1.],[0.,1.],indexing='ij')
        P=np.stack([cos(a)*(Uv-.5)*.49,.07+.94*(1-Vv),sin(a)*(Uv-.5)*.49],axis=2)
        patch(leaves,P,np.stack([Uv,Vv],axis=2))
    tree.append(finish('Fir canopy '+str(i),False))
a,b=np.meshgrid(np.linspace(0,2*pi,14),[-.07,0,.03,.10,.26,.45,.65,.82],indexing='ij')
radius=(.014-.014*b+.007*np.exp(-np.maximum(b,0)*45))*(1+.11*np.sin(a*5+b*8))
patch(bark,np.stack((radius*np.cos(a)+.002*np.sin(8*b),b,radius*np.sin(a)),axis=2),
      np.stack([a/(2*pi),b*-8],axis=2),True)
trunk=finish('Bark and buttress',False)
rocks=[import_mesh('rock_moss_set_01',i,[stone],10) for i in [0,2,3]]
treeIndex=cKDTree(path[:,[0,2]])
for side,q in enumerate(forests):
    for j in range(6200 if side else 1250):
        k=random.randrange(count);l=random.randrange(3,len(q[0])-1)
        pos=q[k,l].copy()
        x,y,z=pos
        if y<-.48 or treeIndex.query((x,z))[0]<7.4:continue
        if random.random()<.32:
            place(random.choice(rocks),x,y-.15,z,U(0,6),U(.41,2.15));continue
        if not side and (sin(k*.021)<.7 or y<1):continue
        if side and cos(k*.032)<-.57 and l<10:continue
        if l>16 and y>70:continue
        ht=U(7.5,19.5);rot=U(0,pi)
        place(random.choice(tree),x,y-.28,z,rot,ht)
        if l<14:place(trunk,x,y-.28,z,rot,ht)
# Simple split marker flags. The game places guidance on the HUD at the same gates.
tube(steel,[(0,-.24,0),(0,3.55,0)],.041,7)
box(black,(0,2.26,0),(.39,2.35,.04))
for k in range(5):box(led,(0,1.4+k*.405,.022),(.396,.18,.017),roll=.19)
flag=finish('Sector flag',False)
for j in range(0,count,128):
    for sign in [-1,1]:
        place(flag,*(path[j]+right[j]*5.45*sign),math.atan2(-forward[j,0],-forward[j,2]))
# Vesper GT. Use shape-preserving cubic sections for the nose, hips and fastback.
z0=np.array([-2.28,-2.16,-1.92,-1.42,-.80,-.28,.6,1.35,1.91,2.14,2.24])
w=PchipInterpolator(z0,[.72,.87,.96,.976,.93,.91,.93,1.,.972,.941,.88])
h=PchipInterpolator(z0,[.48,.57,.665,.72,.792,.817,.849,.897,.87,.854,.83])
z=np.linspace(-2.28,2.24,163)
rail=h(z)+.089*np.exp(-((abs(z)-1.4)/.47)**2)
gap=abs(abs(z)-1.39)
bottom=np.where(gap<.435,.36+np.sqrt(np.maximum(0,.435**2-gap**2)),.145)
bottom=np.minimum(bottom,rail-.017)
for side in [-1,1]:
    def skin(m,rows):
        pos=np.array([np.stack([np.broadcast_to(x,z.shape)*side,np.broadcast_to(y,z.shape),z],axis=-1) for x,y in rows])
        patch(m,pos,reverse=side>0)
    skin(paint,[(0,h(z)),(.43*w(z),h(z)+.016),(.69*w(z),rail+.019),(.845*w(z),rail+.036),
                (.949*w(z),rail+.007),(.987*w(z),rail-.01),(w(z),rail-.027)])
    skin(paint,[(w(z),rail-.027),(1.002*w(z),bottom*.14+(rail-.027)*.86),
                (.984*w(z),bottom*.36+(rail-.027)*.64),(.951*w(z),bottom*.78+(rail-.027)*.22),(.968*w(z),bottom)])
    skin(black,[(.957*w(z),bottom),(.80*w(z),bottom-.009)])
    for wheelz in [-1.39,1.39]:
        a=np.linspace(0,pi,45)
        curve=wheelz+.432*np.cos(a)
        tube(black,np.stack([side*w(curve)*.984,.36+.431*np.sin(a),curve],axis=1),.012,8)
    box(black,(side*.91,.15,0),(.116,.10,1.99))
    box(paint,(side*.915,.203,0),(.108,.047,1.94))
    box(black,(side*.93,.74,.62),(.026,.029,.21))
    tube(black,[(side*.80,.875,-.57),(side*.943,.958,-.54),(side*1.03,.957,-.56)],.035)
    box(black,(side*1.023,.984,-.58),(.219,.093,.153),yaw=-.22*side)
    box(paint,(side*1.028,1.005,-.59),(.225,.053,.141),yaw=-.22*side)
    box(glass,(side*1.026,.981,-.503),(.19,.064,.012),yaw=-.22*side)
    tube(black,[(side*.905,.79,-.67),(side*.942,.58,-.59),(side*.917,.3,-.48),
                (side*.886,.25,.67),(side*.935,.47,.77),(side*.952,.79,.78)],.006,6)
    # Tapered fender intake and sill blades.
    vent=np.linspace(.52,.92,12)
    edge=w(vent)*side
    patch(black,np.stack([np.stack([edge*.969,.29+.67*(vent-.52),vent],axis=1),
                          np.stack([edge*.994,.30+.96*(vent-.52),vent],axis=1)]))
    tube(steel,[(side*.964,.208,.91),(side*.963,.16,.33),(side*.962,.16,-.95)],.009,6)
    for k in range(6):
        box(black,(side*.57,.748+k*.005,-1.31+.041*k),(.206,.017,.024),yaw=.10*side)
box(black,(0,.26,0),(1.54,.21,4.24))
box(black,(0,.483,0),(1.58,.15,4.16))
# Wraparound tinted greenhouse with roof frame, pillars and weatherstrips.
def top(v):
    u=np.array([-1.06,-.93,-.61,-.19,.01,.35,.64,1.06,1.49,1.67])
    a=PchipInterpolator(u,[.728,.819,.991,1.227,1.276,1.288,1.255,1.122,.956,.851])(v)
    b=PchipInterpolator(u,[.67,.76,.799,.787,.783,.781,.784,.813,.795,.67])(v)
    lower=h(v)-.015
    return a,b,lower
def roof(v,k):
    a,b,low=top(v)
    return np.stack([k*b*(1-.13*(a-low)),a-.076*k**4,v],axis=-1)
for side in [-1,1]:
    for start,end,m in [(-1.06,-.162,glass),(-.162,.738,paint),(.738,1.67,glass)]:
        v,k=np.meshgrid(np.linspace(start,end,24),np.linspace(0,side,15),indexing='ij')
        patch(m,roof(v,k),reverse=side<0)
    for start,end,m in [(-1.04,-.87,black),(-.87,.41,glass),(.41,.47,black),(.47,1.22,glass),(1.22,1.66,paint)]:
        v=np.linspace(start,end,30)
        a,b,low=top(v)
        patch(m,np.stack([np.stack([b*side,low,v],axis=-1),roof(v,side)]),reverse=side<0)
    v=np.linspace(-.97,1.62,55)
    tube(paint,roof(v,side),.034)
    a,b,low=top(v);tube(black,np.stack([b*side,low+.049,v],axis=-1),.021)
    for v0 in [-.158,.735]:
        k=np.linspace(0,side,24)
        tube(black,roof(k*0+v0,k),.012)
# Fascias, headlamps, continuous rear cluster, rear diffuser, wing and twin exhaust.
for back in [-1,1]:
    end=2.24 if back>0 else -2.28
    hei=h(end);width=w(end)
    box(paint,(0,(hei+.17)/2,end-back*.088),(width*1.998,hei-.17,.177))
    box(black,(0,.168,end),(2*width+.075,.084,.144))
    for side in [-1,1]:
        box(black,(.581*side,.311,end+.028*back),(.253,.19,.075))
        for j in range(4):box(steel,(.58*side,.249+j*.035,end+.073*back),(.239,.008,.01))
box(black,(0,.327,-2.305),(.884,.237,.067))
for j in range(24):
    box(steel,((j-11.5)*.035,.316,-2.339),(.005,.177,.006),roll=.19)
for j in range(5):box(black,(0,.232+j*.04,-2.344),(.845,.014,.016))
box(chrome,(0,.475,-2.291),(.121,.029,.017))
for sign in [-1,1]:
    tube(black,[(sign*.385,.507,-2.298),(sign*.677,.525,-2.294),(sign*.818,.614,-2.116),(sign*.855,.662,-2.)],.043)
    tube(lamp,[(sign*.392,.519,-2.345),(sign*.69,.54,-2.337),(sign*.855,.636,-2.125),(sign*.892,.68,-2.)],.013)
    tube(black,[(sign*.13,.166,-2.388),(sign*.731,.166,-2.357),(sign*.915,.156,-2.078)],.031)
    tube(black,[(sign*.871,.221,2.25),(sign*.971,.216,1.975),(sign*.976,.224,1.871)],.021)
    for j in range(5):box(black,(sign*.712,.824+.009*j,1.755+j*.055),(.183,.016,.026))

for side in [-1,1]:
    tube(lamp,[(side*.425,.513,-2.297),(side*.683,.523,-2.29),(side*.816,.618,-2.108),(side*.863,.679,-1.97)],.027)
    box(lamp,(side*.575,.437,-2.29),(.278,.022,.03))
    box(black,(side*.648,.963,1.996),(.052,.254,.139),tilt=-.25)
    for j in range(2):
        x=side*(.603+j*.154)
        for rad,m,z1,z2 in [(.077,chrome,2.22,2.348),(.064,black,2.345,2.35)]:
            v,a=np.meshgrid([z1,z2],np.linspace(0,2*pi,25),indexing='ij')
            patch(m,np.stack([x+rad*np.cos(a),.291+rad*np.sin(a),v],axis=2))
        box(black,(x,.291,2.321),(.115,.115,.014))
    for i in range(4):box(black,(side*(i+.5)*.11,.156,2.23),(.017,.113,.265))
    box(black,(side*.958,1.052,2.025),(.032,.122,.267),tilt=-.1)
box(black,(0,1.059,2.026),(1.916,.062,.243),tilt=-.09)
box(paint,(0,1.091,2.023),(1.909,.016,.236),tilt=-.09)
box(black,(0,.672,2.257),(1.741,.223,.058))
box(jewel,(0,.717,2.29),(1.689,.027,.02))
for side in [-1,1]:
    tube(jewel,[(side*.415,.695,2.303),(side*.475,.622,2.306),(side*.818,.622,2.306),(side*.847,.711,2.304)],.017)
    for j in range(9):box(jewel,(side*(.524+.034*j),.667,2.302),(.012,.055,.014),roll=-side*.34)
    for k in range(5):box(black,(side*.629,.505-.029*k,2.25),(.419,.016,.028))
box(black,(0,.435,2.282),(.53,.165,.018))
box(ivory,(0,.435,2.296),(.48,.131,.011))
for j,glyph in enumerate(['111100101101111','010101111101101','111001010100111','111100110100111']):
    for i,bit in enumerate(glyph):
        if bit=='1':box(black,((j-1.5)*.089+(i%3-1)*.019,.435+(2-i//3)*.016,2.304),(.0195,.0165,.002))
box(jewel,(0,.836,2.18),(.46,.018,.074))
body=finish('GT body',False)
start=path[0]+right[0]*2.05
yaw=math.atan2(-forward[0,0],-forward[0,2])
place(body,*start,yaw)
for side in [-1,1]:
    def turn(m,sections,steps=49):
        a=np.linspace(0,2*pi,steps);rings=[]
        for x,r in sections:rings.append(np.stack([np.full_like(a,side*x),r*np.cos(a),r*np.sin(a)],axis=1))
        patch(m,np.array(rings),reverse=side>0)
    turn(rubber,[(-.13,.263),(-.14,.32),(-.125,.353),(-.099,.366),(.096,.366),(.119,.359),(.135,.335),(.14,.293),(.137,.261)])
    for j in [-.07,-.025,.025,.07]:turn(black,[(j-.005,.367),(j+.005,.367)])
    turn(chrome,[(.128,.261),(.149,.262),(.149,.272),(.126,.276)])
    turn(black,[(.13,.264),(.132,.229),(.064,.229),(.061,.005)])
    turn(steel,[(.07,.214),(.08,.207),(.08,.031)])
    turn(chrome,[(.137,.052),(.159,.047),(.16,.01)])
    for i in range(10):
        a=i*pi/5
        for sign in [-1,1]:
            box(steel,(side*.127,.145*cos(a),.145*sin(a)),(.038,.212,.023),tilt=a+sign*.137)
        box(chrome,(side*.164,.065*cos(a),.065*sin(a)),(.024,.017,.017))
    box(paint,(side*.097,0,.169),(.039,.185,.064))
    wheel=finish('GT wheel '+str(side),False)
    for j in [-1,1]:
        place(wheel,*(start+right[0]*side*.86-forward[0]*j*1.39+[0,.36,0]),yaw)
save()

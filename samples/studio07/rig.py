"""Generate the original Kestrel maintenance automaton. Units are metres, Y up."""
from math import sin,cos,pi,hypot
from pathlib import Path
import json,struct

def make(path):
    blob=bytearray()
    nodes=[]; views=[]; accessors=[]; primitives=[]; clips=[]
    materials=[]
    parts=[]
    def accessor(rows,kind='VEC3',fmt='f'):
        while len(blob)%4:blob.append(0)
        start=len(blob)
        for row in rows:blob.extend(struct.pack('<'+fmt*len(row),*row))
        views.append(dict(buffer=0,byteOffset=start,byteLength=len(blob)-start))
        ac=dict(bufferView=len(views)-1,componentType={'H':5123,'f':5126,'B':5121}[fmt],count=len(rows),type=kind)
        if kind in ('VEC3','SCALAR'):ac.update(min=list(map(min,zip(*rows))),max=list(map(max,zip(*rows))))
        accessors.append(ac)
        return len(accessors)-1
    rest=[]
    def joint(name,parent,x,y,z):
        j=len(nodes)
        nodes.append(dict(name=name,translation=[x,y,z]))
        if parent>=0:
            nodes[parent].setdefault('children',[]).append(j)
            x+=rest[parent][0];y+=rest[parent][1];z+=rest[parent][2]
        rest.append((x,y,z))
        return j
    joint('Pelvis',-1,0,.98,0)
    joint('Spine',0,0,.15,0)
    joint('Neck',1,0,.405,0)
    for sign,tag in ((-1,'Left'),(1,'Right')):
        hip=joint(tag+' hip',0,.112*sign,-.04,0)
        knee=joint(tag+' knee',hip,0,-.445,0)
        joint(tag+' ankle',knee,0,-.445,0)
        shoulder=joint(tag+' shoulder',1,.26*sign,.293,0)
        elbow=joint(tag+' elbow',shoulder,.05*sign,-.301,0)
        joint(tag+' wrist',elbow,0,-.26,0)
    for name,color,metal,rough in [
        ('Solar enamel',[.96,.233,.021],.35,.27),('Graphite',[.022,.032,.048],.55,.32),
        ('Titanium',[.48,.57,.67],.78,.26),('Glass',[.008,.028,.052],.64,.13),
        ('Arc',[.01,.71,1],.1,.19),('Porcelain',[.72,.8,.87],.2,.23)]:
        mat=dict(name=name,pbrMetallicRoughness=dict(baseColorFactor=color+[1],metallicFactor=metal,roughnessFactor=rough))
        if name=='Arc':mat['emissiveFactor']=color
        materials.append(mat)
        parts.append(([],[],[],[],[]))
    def shell(bone,mat,center,radii,blend=None,power=.78):
        pos,norm,idx,joints,weights=parts[mat]
        x,y,z=[a+b for a,b in zip(rest[bone],center)]
        w,h,d=radii
        def sp(t,p):return (1 if t>=0 else -1)*abs(t)**p
        n=20;m=12
        for i in range(m+1):
            t=pi*(i/m-.5)
            for k in range(n):
                b=2*pi*k/n
                local=(cos(t)*sin(b),sin(t),cos(t)*cos(b))
                v=len(pos)
                pos.append([q+size*sp(a,power) for q,size,a in zip((x,y,z),radii,local)])
                g=[sp(a,2-power)/size for a,size in zip(local,radii)]
                norm.append([u/hypot(*g) for u in g])
                f=.42*(1-i/m) if blend is not None else 0
                joints.append([bone,blend or 0,0,0]);weights.append([1-f,f,0,0])
                if i:
                    u=v+1 if k+1<n else v+1-n
                    idx.extend([(v-n,),(u-n,),(v,),(u-n,),(u,),(v,)])
    shell(0,1,(0,0,0),(.205,.125,.134))
    shell(0,0,(0,.025,.071),(.174,.089,.092))
    shell(1,1,(0,.063,0),(.14,.19,.102),0)
    for i in range(3):shell(1,2,(0,i*.05-.021,0),(.148,.019,.113))
    shell(1,0,(0,.235,0),(.244,.17,.148))
    shell(1,1,(0,.253,.122),(.165,.084,.043))
    shell(1,4,(0,.26,.165),(.082,.009,.006))
    shell(1,1,(0,.219,-.143),(.135,.15,.046))
    for k in range(5):shell(1,2,(0,.15+k*.032,-.19),(.089,.006,.005))
    shell(2,1,(0,0,0),(.08,.121,.08))
    shell(2,0,(0,.129,0),(.151,.169,.145))
    shell(2,3,(0,.119,.074),(.146,.09,.11))
    shell(2,4,(0,.124,.181),(.073,.008,.006))
    for i,s in enumerate((-1,1)):
        j=3+6*i
        shell(2,2,(s*.145,.111,0),(.017,.067,.067))
        for b in (j,j+1,j+2,j+3,j+4,j+5):
            shell(b,1,(0,0,0),(.077,.078,.078))
            shell(b,2,(s*.072,0,0),(.013,.05,.05))
        shell(j,0,(0,-.21,0),(.098,.191,.105))
        shell(j+1,2,(0,-.216,0),(.059,.19,.065))
        shell(j+1,0,(0,-.157,.041),(.084,.173,.069))
        shell(j+1,1,(0,-.355,0),(.073,.055,.067))
        shell(j+2,1,(0,-.023,.052),(.087,.054,.155),power=.52)
        shell(j+2,0,(0,.013,.081),(.085,.044,.126))
        shell(j+3,0,(s*.02,0,0),(.088,.098,.111))
        shell(j+3,2,(s*.028,-.149,0),(.057,.118,.06))
        shell(j+4,0,(0,-.129,0),(.073,.125,.079))
        shell(j+5,1,(0,-.042,0),(.052,.085,.064))
        for k in range(4):shell(j+5,2,(s*.009,-.114,k*.027-.038),(.018,.049,.011))
    for i,(p,n,ix,j,w) in enumerate(parts):
        if not p:continue
        attr=dict(POSITION=accessor(p),NORMAL=accessor(n),JOINTS_0=accessor(j,'VEC4','B'),WEIGHTS_0=accessor(w,'VEC4'))
        primitives.append(dict(attributes=attr,indices=accessor(ix,'SCALAR','H'),material=i))
    ibm=accessor([(1,0,0,0,0,1,0,0,0,0,1,0,-x,-y,-z,1) for x,y,z in rest],'MAT4')
    nodes.append(dict(name='Kestrel',mesh=0,skin=0))
    times=accessor([(i/32,) for i in range(33)],'SCALAR')
    for name,swing in [('Idle',0),('Walk',.49),('Run',.82),('Jump',.25),('Carry',.38)]:
        channels=[];samplers=[]
        def track(bone,axis,fn):
            values=[]
            for i in range(33):
                t=i*pi/16
                if axis is None:values.append([.025*sin(t)*swing,.98+fn(t),0])
                else:
                    a=fn(t)*.5
                    q=[0,0,0,cos(a)];q[axis]=sin(a);values.append(q)
            channels.append(dict(sampler=len(samplers),target=dict(node=bone,path='rotation' if axis!=None else 'translation')))
            samplers.append(dict(input=times,output=accessor(values,'VEC3' if axis==None else 'VEC4'),interpolation='LINEAR'))
        track(0,None,lambda t:.008*sin(t)-.05*swing*(1+cos(2*t))+(.31*(1-cos(t)) if name=='Jump' else 0))
        track(1,1,lambda t:.18*swing*sin(t))
        track(2,1,lambda t:.086*sin(t+.35))
        for j,s in [(3,1),(9,-1)]:
            track(j,0,lambda t:-.13+s*swing*sin(t))
            track(j+1,0,lambda t:.24+1.22*swing*max(0,s*cos(t)))
            track(j+2,0,lambda t:-.11-s*swing*sin(t)-1.22*swing*max(0,s*cos(t)))
            track(j+3,0,lambda t:-.82 if name=='Carry' else -s*swing*sin(t-.19)*.82)
            track(j+4,0,lambda t:-.88 if name=='Carry' else -.19-swing*.45)
        clips.append(dict(name=name,channels=channels,samplers=samplers))
    doc=dict(asset=dict(version='2.0',generator='Gaze • Kestrel'),scene=0,scenes=[dict(nodes=[0,15])],
        nodes=nodes,meshes=[dict(name='Kestrel',primitives=primitives)],materials=materials,
        skins=[dict(skeleton=0,joints=list(range(15)),inverseBindMatrices=ibm)],animations=clips,
        accessors=accessors,bufferViews=views,buffers=[dict(byteLength=len(blob))])
    data=json.dumps(doc,separators=(',',':')).encode()
    data+=b' '*(-len(data)%4);blob+=b'\0'*(-len(blob)%4)
    path.write_bytes(struct.pack('<4sIIII',b'glTF',2,28+len(data)+len(blob),len(data),0x4e4f534a)+data+
                     struct.pack('<II',len(blob),0x004e4942)+blob)
if __name__=='__main__':make(Path(__file__).parent.parent/'game06/MiniAdventure/Kestrel.glb')

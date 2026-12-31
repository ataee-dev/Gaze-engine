"""Generate original, self-contained indexed meshes and editable Gaze projects from sample source."""
from pathlib import Path
import math as m, json,base64,struct,copy,uuid
root=Path(__file__).parent
sample=json.loads((root/'../../studio/projects/Aerofoil.gaze').read_bytes())
def sub(a,b):return [x-y for x,y in zip(a,b)]
def normal(a,b,c):
    x,y,z=sub(b,a)
    u,v,w=sub(c,a)
    n=(y*w-z*v,z*u-x*w,x*v-y*u)
    d=m.hypot(*n)
    return [t/d for t in n] if d else (0,1,0)
def ring(y,r,n):
    return [(r*m.cos(i*2*m.pi/n),y,r*m.sin(i*2*m.pi/n)) for i in range(n)]
def revolved(levels,n):
    answer=[]
    rings=[ring(y,r,n) for y,r in levels]
    for a,b in zip(rings,rings[1:]):
        for i in range(n):answer.append([a[i-1],b[i-1],b[i],a[i]])
    return answer+[rings[0],rings[-1][::-1]]
def cube():
    for axis in range(3):
        for sign in (-1,1):
            face=[]
            for a,b in [(-1,-1),(1,-1),(1,1),(-1,1)]:
                coords=[sign*.5,a*.5,b*.5]
                face.append(coords[-axis:]+coords[:-axis])
            yield face[::sign]
def buildmesh(folder,extra):
    shapes=[('Unit',list(cube())),('Prism',revolved([(-.5,.5),(.5,.5)],12)),('Crown',revolved([(-.5,.5),(.5,.04)],7)),('Crystal',revolved([(-.5,.03),(-.12,.5),(.5,.06)],6))]+extra
    blob=bytearray()
    doc=dict(asset=dict(version="2.0",generator="Gaze sample workshop"),scenes=[{'nodes':[]}],scene=0,nodes=[],meshes=[],accessors=[],bufferViews=[],materials=[])
    def accessor(values,indices=False):
        while len(blob)%4:blob.append(0)
        start=len(blob)
        fmt='<H' if indices else '<fff'
        for v in values:blob.extend(struct.pack(fmt,*v))
        key=len(doc['accessors'])
        doc['bufferViews'].append(dict(buffer=0,byteOffset=start,byteLength=len(blob)-start))
        doc['accessors'].append(dict(bufferView=key,componentType=5123 if indices else 5126,count=len(values),type='SCALAR' if indices else 'VEC3',min=list(map(min,zip(*values))),max=list(map(max,zip(*values)))))
        return key
    for i,(name,faces) in enumerate(shapes):
        pos=[];norm=[];idx=[]
        for f in faces:
            ofs=len(pos)
            pos+=f;norm+=[normal(*f[:3])]*len(f)
            for k in range(2,len(f)):idx.extend([(ofs,),(ofs+k-1,),(ofs+k,)])
        prim=dict(attributes=dict(POSITION=accessor(pos),NORMAL=accessor(norm)),indices=accessor(idx,True),material=i)
        doc['materials'].append(dict(name=name,pbrMetallicRoughness=dict(baseColorFactor=[.86,.86,.86,1],metallicFactor=.36 if i>=4 else .06,roughnessFactor=.42 if i>=4 else .66),doubleSided=True))
        doc['meshes'].append(dict(name=name,primitives=[prim]))
        doc['nodes'].append(dict(name=name,mesh=i))
        doc['scenes'][0]['nodes'].append(i)
    doc['buffers']=[dict(byteLength=len(blob),uri="data:application/octet-stream;base64,"+base64.b64encode(blob).decode())]
    (folder/'geometry.gltf').write_text(json.dumps(doc,separators=(',',':')))
def color(hex):
    if type(hex)!=str:return hex
    return [round((int(hex[i:i+2],16)/255)**2.2,4) for i in (0,2,4)]
actions=dict(accept=[257,500],interact=[69,400,502],pause=[80,507],load=[76,503],reset=[82,501],jump=[32,500],up=[87,265,603],down=[83,264,602],left=[65,601],right=[68,600],camera=[67,504],settings=[79,506],menu=[77,505],save=[75],quality=[81],volume=[86],bind=[66],language=[70],weather=[84],turnLeft=[263,605],turnRight=[262,604],brake=[340,509])
class Build:
    def __init__(self,id,title,number,limit):
        self.dir=root/id
        self.j=j=copy.deepcopy(sample)
        j.update(format=3,title=title,actors=[],effects=[],duration=3600,fps=60)
        j['models'][0]['file']='geometry.gltf'
        j['shots'][0]['camera']['sky'].update(hour=14.5,cover=.24)
        self.g=j['game']=dict(id=id,version=1,fixedStep=True,actions=actions,entities=[],modules={},prefabs={},signals={})
        self.header=f'local title="{title}"\nlocal edition="{number:02} / 05"\nlocal limit={limit}\n'
        self.extra=[]
    def add(self,name,x,y,z,w,h,d,c,mesh=0,parent=0,rotation=(0,0,0),body=0,sensor=False):
        a=copy.deepcopy(sample['actors'][0]);i=len(self.j['actors'])+1
        a.update(name=name,id=i,source=mesh,tint=color(c),parent=parent)
        a['transform'].update(position=[x,y,z],rotation=rotation,scale=[w,h,d])
        a['collider'].update(mode=body,half=[.5,.5,.5],sensor=sensor)
        self.j['actors'].append(a)
        return i
    def prop(self,name,actor,module,**properties):
        uid=str(uuid.uuid5(uuid.NAMESPACE_URL,'gaze06/'+self.g['id']+'/'+name))
        self.g['entities'].append(dict(uuid=uid,actor=actor,components=dict(Script=dict(module=module,version=1,properties=properties))))
    def finish(self):
        buildmesh(self.dir,self.extra)
        def read(name):return (root/name).read_text(encoding='utf-8')
        modules=(self.dir/'scripts.txt')
        sources=[self.dir/part for part in modules.read_text().splitlines()] if modules.exists() else ['session.lua',self.dir/'rules.lua','loop.lua']
        self.j['script']=self.header+'\n'.join(read(part) for part in sources)
        (self.dir/(self.g['id']+'.gaze')).write_text(json.dumps(self.j,indent=2,ensure_ascii=False),encoding='utf8')
if __name__=='__main__':
    import sys
    for n in sys.argv[1:] or ['PuzzleRoom','MiniAdventure','MiniCircuit','OrbitalArena','CoastalSkies']:
        exec((root/n/'layout.py').read_text())

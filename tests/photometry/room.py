"""Generate the original metric Cornell variant used for transport validation."""
import base64, json, math, struct
from pathlib import Path
out=Path(__file__).parent
doc={"asset":{"version":"2.0"},"extensionsUsed":["KHR_materials_emissive_strength"],
     "buffers":[],"bufferViews":[],"accessors":[],"meshes":[],"nodes":[],"materials":[],
     "scene":0,"scenes":[{"nodes":[]}]}
raw=bytearray()
def data(rows):
    flat=[c for row in rows for c in row]
    idx=len(doc["accessors"])
    doc["bufferViews"].append(dict(buffer=0,byteOffset=len(raw),byteLength=4*len(flat)))
    raw.extend(struct.pack(f"<{len(flat)}f",*flat))
    doc["accessors"].append(dict(bufferView=idx,componentType=5126,count=len(rows),type="VEC3",
                                 min=list(map(min,zip(*rows))),max=list(map(max,zip(*rows)))))
    return idx

def add(name,albedo,faces,lamp=False):
    pos=[];norm=[]
    for p,u,v in faces:
        n=[u[i-2]*v[i-1]-v[i-2]*u[i-1] for i in range(3)]
        n=[a/math.hypot(*n) for a in n]
        for x,y in [(-1,-1),(1,-1),(1,1),(-1,-1),(1,1),(-1,1)]:
            pos.append([round(p[i]+.5*(x*u[i]+y*v[i]),6) for i in range(3)])
            norm.append(n)
    idx=len(doc["meshes"])
    doc["meshes"].append(dict(name=name,primitives=[dict(attributes=dict(POSITION=data(pos),NORMAL=data(norm)),material=idx)]))
    doc["nodes"].append(dict(mesh=idx))
    doc["scenes"][0]["nodes"].append(idx)
    mat=dict(name=name,pbrMetallicRoughness=dict(baseColorFactor=[*albedo,1],metallicFactor=0,roughnessFactor=1))
    if lamp:
        mat["emissiveFactor"]=[1,.94,.84]
        mat["extensions"]={"KHR_materials_emissive_strength":{"emissiveStrength":42}}
    doc["materials"].append(mat)

white=[.72,.71,.67]
add("Shell",white,[((0,0,0),(0,0,5),(6.8,0,0)),((0,4,0),(6.8,0,0),(0,0,5)),
                   ((0,2,-2.5),(6.8,0,0),(0,4,0))])
add("Left",[.69,.035,.017],[((-3.4,2,0),(0,4,0),(0,0,5))])
add("Right",[.025,.48,.055],[((3.4,2,0),(0,0,5),(0,4,0))])
for name,x,z,w,h,d,yaw in [("Tall",-1.27,-.55,1.53,2.52,1.55,-.33),("Short",1.24,.82,1.62,1.24,1.58,.36)]:
    axes=[(w*math.cos(yaw),0,-w*math.sin(yaw)),(0,h,0),(d*math.sin(yaw),0,d*math.cos(yaw))]
    faces=[]
    for i,axis in enumerate(axes):
        for side in (-1,1):
            if i==1 and side<0:continue
            center=[c+side*.5*q for c,q in zip((x,h/2,z),axis)]
            faces.append((center,[side*q for q in axes[i-2]],axes[i-1]))
    add(name,white,faces)
add("Ceiling panel",[0,0,0],[((0,3.985,0),(1.6,0,0),(0,0,1.25))],True)
add("Surround",[0,0,0],[((0,2,-2.6),(24,0,0),(0,15,0))])
doc["buffers"].append(dict(uri="data:application/octet-stream;base64,"+base64.b64encode(raw).decode(),byteLength=len(raw)))
(out/"room.gltf").write_text(json.dumps(doc,indent=2)+"\n")
(out/"room.gltf.render.json").write_text(json.dumps({"lighting":{"sun":0,"ambient":0,"atmosphere":False,
    "lights":[dict(type="rect",intensity=42,color=[1,.94,.84],size=[1.6,1.25],position=[0,3.984,0],direction=[0,-1,0])]}},indent=2)+"\n")

"""Run Blender in background after author.py. Weld the generated vertices for curvature
normals, project actual UVs, author embedded PBR surface data and an editable assembly."""
from pathlib import Path
import bpy, json,base64,struct,sys,math,zlib,random
from mathutils import Matrix,Vector,Euler
home=Path(__file__).resolve().parent
j=json.loads((home/'CoastalSkies.gaze').read_text())
path=home/'geometry.gltf'
g=json.loads(path.read_text())
assert not g.get('textures'),'Start from a fresh author.py build'
blob=bytearray(base64.b64decode(g['buffers'][0]['uri'].split(',')[1]))
def access(i):
    acc=g['accessors'][i]
    v=g['bufferViews'][acc['bufferView']]
    return v['byteOffset'],acc['count']
def read(i,fmt):
    start,n=access(i)
    return list(struct.iter_unpack(fmt,blob[start:start+n*struct.calcsize(fmt)]))
def view(data):
    while len(blob)%4:blob.append(0)
    g['bufferViews'].append(dict(buffer=0,byteOffset=len(blob),byteLength=len(data)))
    blob.extend(data)
    return len(g['bufferViews'])-1
def png(data,n):
    def chunk(t,p):return struct.pack('>I',len(p))+t+p+struct.pack('>I',zlib.crc32(t+p))
    raw=b''.join(b'\0'+data[k:k+3*n] for k in range(0,len(data),3*n))
    return b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',n,n,8,2,0,0,0))+chunk(b'IDAT',zlib.compress(raw,8))+chunk(b'IEND',b'')
def texture(name,data,n):
    i=len(g.setdefault('images',[]))
    g['images'].append(dict(name=name,bufferView=view(png(data,n)),mimeType='image/png'))
    g.setdefault('textures',[]).append(dict(source=i))
    return dict(index=i)
rng=random.Random(7145)
N=512
paint,normal,packing,earth,grit=[bytearray() for _ in range(5)]
for y in range(N):
    for x in range(N):
        dx,dy=(x+(64 if y>=256 else 0))%256,y%256
        bolt=dx in (8,9,246,247) and dy%48 in (10,11)
        crease=dx in (0,255) or dy in (0,255) or (dy==171 and dx<84) or (dx==84 and dy>=171)
        scratch=rng.randrange(7)
        shade=121 if crease else 151 if bolt else 219+scratch+(5 if dy>171 and dx<84 else 0)
        paint.extend([shade,shade,shade+1])
        normal.extend([127+(51 if dx==1 else -51 if dx==254 else 0),127+(55 if dy==1 else -55 if dy==254 else 0),248])
        packing.extend([147 if crease else 253,196+scratch if not crease else 246,211 if not bolt else 255])
        u=2*math.pi/N
        noise=sum(math.sin((x*int(2**q)+y*(q*2+1))*u)*math.cos((y*(2**q)+x*3)*u)/(1+q*.55) for q in range(8))
        k=int(164+noise*24+rng.randrange(30))
        k=max(35,min(k,243))
        earth.extend([k+7,k+1,k-8])
        v=136+rng.randrange(55)+int(noise*11)
        grit.extend([v,v,v+1])
albedo=texture('Satin panels',paint,N)
nm=texture('Recessed joins',normal,N)
orm=texture('AO roughness metal',packing,N)
land=texture('Fjord stone',earth,N)
pavement=texture('Tarmac',grit,N)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene=bpy.context.scene
meshes=[]
for i,shape in enumerate(g['meshes']):
    prim=shape['primitives'][0]
    a=prim['attributes']
    pos=read(a['POSITION'],'<fff')
    norm=read(a['NORMAL'],'<fff')
    ids=[p[0] for p in read(prim['indices'],'<H')]
    weld={};idx=[]
    for p in pos:idx.append(weld.setdefault(tuple(round(v,5) for v in p),len(weld)))
    faces=[tuple(idx[q] for q in ids[k:k+3]) for k in range(0,len(ids),3)]
    obj=bpy.data.meshes.new(shape['name'])
    obj.from_pydata(list(weld),[],[tri for tri in faces if len(set(tri))==3])
    obj.update()
    meshes.append(obj)
    uv=[];ofs,_=access(a['NORMAL'])
    for t,(point,n) in enumerate(zip(pos,norm)):
        x,y,z=point
        ax=max(range(3),key=lambda k:abs(n[k]))
        scale=43 if i==12 else 12 if i in (11,13) else 4.7
        if i in (4,5,9):
            u,v=z/scale,(x*.83+y*.56)/scale
        elif i in (12,13):u,v=x/scale,z/scale
        else:u,v=[(z,y),(x,z),(x,y)][ax];u/=scale;v/=scale
        uv.append((u,v))
        if (i in (4,5,9,12,14,15) or shape["name"] in ("Basalt","Granite","Sand","Heather")) and Vector(n).length>.01:
            smooth=obj.vertices[idx[t]].normal
            if smooth.dot(Vector(n))>.31:
                unit=(smooth*.85+Vector(n)*.15).normalized()
                struct.pack_into('<fff',blob,ofs+12*t,*unit)
    for poly in obj.polygons:poly.use_smooth=i in (4,5,9,12,14,15)
    coords=obj.uv_layers.new(name='Surface')
    for k,loop in enumerate(obj.loops):
        if k<len(ids):coords.data[k].uv=uv[ids[k]]
    a['TEXCOORD_0']=len(g['accessors'])
    g['accessors'].append(dict(bufferView=view(b''.join(struct.pack('<ff',*q) for q in uv)),componentType=5126,type='VEC2',count=len(uv)))
    mat=g['materials'][i];pbr=mat['pbrMetallicRoughness']
    name=shape['name']
    glow={'Core':[1,.32,.046], 'Exhaust glow':[.20,.34,.95], 'Beacon hoop':[.043,.53,.44],
          'Port':[1,.026,.012], 'Starboard':[.03,.89,.38], 'White':[.84,.88,1], 'Blue':[.04,.28,.99], 'Cyan':[.064,.74,.92]}
    if name in glow:
        mat['emissiveFactor']=glow[name]
        if name=='Exhaust glow':
            mat.update(alphaMode="BLEND",doubleSided=False)
            pbr.update(metallicFactor=.03,roughnessFactor=.67,baseColorFactor=[.78,.84,1,.18])
    elif name in ("Basalt","Granite","Sand","Heather"):
        pbr.update(metallicFactor=.01,roughnessFactor=.92,baseColorTexture=land)
    if i in (4,6,7,8,9):
        mat["emissiveFactor"]=[.005,.009,.016]  # dim cool fill on the aircraft after sunset
        pbr.update(baseColorTexture=albedo,metallicRoughnessTexture=orm,metallicFactor=.63,roughnessFactor=.56)
        mat.update(normalTexture=dict(**nm,scale=.52),occlusionTexture=orm)
    elif i==5:
        mat.update(alphaMode='BLEND',doubleSided=False)
        pbr.update(metallicFactor=.53,roughnessFactor=.09,baseColorFactor=[.71,.84,.92,.66])
    elif i in (12,13):
        pbr.update(metallicFactor=.02,roughnessFactor=.86,baseColorTexture=land if i==12 else pavement)
g['buffers']=[dict(byteLength=len(blob),uri='data:application/octet-stream;base64,'+base64.b64encode(blob).decode())]
path.write_text(json.dumps(g,separators=(',',':')))
# Editable scene axes are converted by a single root rotation. Controls keep independent pivots.
root=bpy.data.objects.new('Coastal Skies / Gaze Y-up',None)
scene.collection.objects.link(root)
root.rotation_euler.x=math.pi/2
actors={}
for a in j['actors']:
    ob=bpy.data.objects.new(a['name'],None)
    scene.collection.objects.link(ob)
    ob.empty_display_size=.15
    ob.parent=actors[a['parent']] if a['parent'] else root
    tr=a['transform']
    ob.location=tr['position'];ob.rotation_euler=Euler(tuple(map(math.radians,tr['rotation'])))
    ob.scale=tr['scale'];actors[a['id']]=ob
    if a['source']<0:continue
    skin=bpy.data.objects.new(a['name']+' surface',meshes[a['source']])
    scene.collection.objects.link(skin)
    skin.parent=ob;skin.location=-Vector(a['pivot'])
    skin.color=(*a['tint'],1)
    if not skin.data.materials:skin.data.materials.append(bpy.data.materials.new('Base'))
    slot=skin.material_slots[0];slot.link='OBJECT'
    key='Finish '+str(a['tint'])
    mat=bpy.data.materials.get(key) or bpy.data.materials.new(key)
    mat.diffuse_color=skin.color
    attr=g['materials'][a['source']]['pbrMetallicRoughness']
    mat.metallic=attr['metallicFactor'];mat.roughness=attr['roughnessFactor']
    slot.material=mat
    if a['name'].startswith(('Ring','Shard','Dust','Trail','Burst','Plume','Corona','Bolt','Chaser')):ob.hide_viewport=True;skin.hide_viewport=True
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type=='VIEW_3D':
            sp=area.spaces.active
            sp.overlay.show_extras=False;sp.overlay.show_relationship_lines=False;sp.shading.color_type='MATERIAL'
            sp.region_3d.view_distance=17
            sp.region_3d.view_location=(0,0,2)
            sp.region_3d.view_rotation=Vector((-11,15,-4)).to_track_quat('-Z','Y')
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=sys.argv[-1],compress=True)

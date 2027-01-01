p=Build("MiniAdventure","Mini Adventure",2,190)
add=p.add
add("Lagoon",0,-2.1,0,180,.2,180,"399DAF")
add("Island",0,-1.2,-4,18,2,34,"81725A")
add("Turf",0,-.16,-4,18,.32,34,"76B788",body=1)
for k in range(19):add("Path",0,.015,11-1.7*k,3,.03,1.58,"E5C991")
for side in (-1,1):
    for i in range(9):
        x=side*(5+i%3);z=10-3.5*i
        add("Tree",x,.94,z,.5,2,.5,"986946",1)
        for h in range(2):add("Leaves",x,2.4+h,z,3-h,2.6,3-h,["3B9976","387363","509059"][i%3],2)
        add("Stone",side*3.8,.14,z,1.3,1.3,1.15,"B3CABB",3)
    add("Garden fence",side*5.25,.84,-11,7.5,1.68,.22,"59947C")
for i in range(3):add("Shard"+str(i+1),0,1.18,5-5*i,.8,1.5,.8,"F09422",3)
add("Gate",0,1,-11,3.2,2,.35,"267275",body=3)
for i in range(3):add("Stair",0,.1*(i+1),-13-i,4,.2*(i+1),1,"CED8CA")
add("Terrace",0,.3,-17,5,.6,4,"E7D7B3")
add("Beacon",0,2.25,-17,1.2,3.5,1.2,[1.6,2.6,1.45],3)
for name,c,x,z in [('Scout','F27C45',0,9),('Keeper','7794F1',1.25,-8)]:
    base=add(name,x,.83,z,.78,1,.62,c,body=3)
    add("Helmet",0,.7,0,1.25,.62,1.28,"E4F0EC",parent=base)
    add("Visor",0,.72,.68,1,.29,.12,"193953",parent=base)
    for side in (-1,1):
        add("Optics",side*.24,.71,.76,.12,.12,.05,[.2,2.,2.],parent=base)
        add("Arm",side*.66,.02,0,.25,.6,.51,"274150",parent=base)
        add(name+"Foot"+str(side),side*.27,-.55,0,.34,.48,.65,"274150",parent=base)
scout=next(a for a in p.j['actors'] if a['name']=='Scout')
scout['source']=-1
for a in p.j['actors']:
    if a['parent']==scout['id']:a['enabled']=False
p.j['models'].append(dict(file='Kestrel.glb',pose=dict(gpu=True,layer=2,ik=[
    dict(tip=b,pole=[0,.4,1],level=True) for b in (5,11)])))
add('Ranger',0,.02,9,1,1,1,'FFFFFF',4)
p.finish()

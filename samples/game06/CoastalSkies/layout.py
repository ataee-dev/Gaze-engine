p=Build("CoastalSkies","Coastal Skies",5,510)
add=p.add
def loft(frames,n=24):
    answer=[];layers=[]
    for z,x,y,w,h in frames:
        layers.append([(x+w*m.cos(i*2*m.pi/n),y+h*m.sin(i*2*m.pi/n),z) for i in range(n)])
    for a,b in zip(layers,layers[1:]):
        for i in range(n):answer.append([a[i-1],a[i],b[i],b[i-1]])
    return answer+[layers[0][::-1],layers[-1]]
def foil(points,h):
    a=[(x,y-h,z) for x,y,z in points]
    b=[(x,y+h,z) for x,y,z in points]
    return [a,b[::-1]]+[[a[i-1],a[i],b[i],b[i-1]] for i in range(len(a))]
fus=loft([(-8,0,.03,.044,.035),(-7,0,.04,.48,.42),(-5.3,0,.1,.76,.66),(-3.8,0,.08,1.05,.87),(-2.2,0,.05,1.48,1.02),(.6,0,0,1.64,.96),(3.2,0,0,1.49,.89),(5.4,0,.03,1.09,.77),(6.3,0,.04,.85,.77)],36)
glass=loft([(-5.9,0,.56,.05,.04),(-5.1,0,.79,.53,.42),(-4.3,0,.94,.675,.58),(-3.35,0,1,.69,.65),(-2.55,0,.99,.63,.54),(-1.9,0,.9,.42,.29),(-1.35,0,.83,.03,.04)],28)
wings=[];tail=[];fins=[];vents=[];inlets=[]
for side in [-1,1]:
    def mirrored(pts):return [(x*side,y,z) for x,y,z in pts][::side]
    wings+=foil(mirrored([(1,.28,-3.15),(5.94,.1,1.39),(5.94,.1,2.38),(3.2,.17,3.54),(1,.19,3.24)]),.115)
    tail+=foil(mirrored([(.54,.18,4.35),(1.72,.26,3.5),(4.32,.37,5.57),(4.31,.37,6.23),(2.6,.24,7.26),(.9,.26,6.28)]),.09)
    fins+=foil(mirrored([(1.31,.31,2.64),(2.45,3.35,5.12),(2.45,3.35,6.46),(1.35,.27,5.82)]),.065)
    inlets+=loft([(-3.62,side*1,.01,.46,.54),(-2.77,side*1.14,0,.61,.68),(1,side*1.13,0,.68,.71),(5.75,side*1,0,.21,.42)],8)
    vents+=loft([(-3.66,side*1,.02,.416,.48),(-3.64,side*1,.02,.415,.47)],8)
p.extra=[('Keel',fus),('Fairing',glass),('Planform',wings),('Tail',tail),('Rudders',fins),('Channels',inlets),('Inlets',vents)]
base=add("Airframe",0,2.06,0,1,1,1,"899299",-1)
def plane(name,x,y,z,w,h,d,c,mesh=0,rotation=(0,0,0),parent=base):
    return add(name,x,y,z,w,h,d,c,mesh,parent,rotation)
for i,(name,col) in enumerate([('Hull','747E85'),('Canopy','243B4B'),('Wing','91999B'),('Tail','838D94'),('Fins','69777F'),('Inlet','899399'),('Vent','172735')]):
    plane(name,0,0,0,1,1,1,col,4+i)
for sign in [-1,1]:
    plane('Tip',sign*5.96,.14,2,.08,.08,.42,[2.8,.14,.08] if sign<0 else [.1,2.8,.36])
    plane('Flap'+str(sign),sign*3.92,.17,3,.44,.12,3.2,'626E72',0,(0,sign*111,0))
    plane("Strake",sign*1.18,.73,1.98,.058,.075,4.7,"B7BEC1",0,(0,-sign*3,0))
    plane("Rail",sign*.66,1.03,-3.92,.08,.14,2.84,"0C1722")
    for i in range(7):
        plane('Detail',sign*1.63,.37,-2+i*.45,.072,.097,.34,"47525A")
    for i in range(5):plane("Button",sign*.38+.083*i,1.28,-4.95,.049,.04,.05,[.2,.9,1.2])
for rad,z,c in [(1.74,6.19,'4C555C'),(1.63,6.59,'373C42'),(1.38,6.86,'1E2734'),(.85,6.9,'C57736')]:
    plane("Exhaust",0,.025,z,rad,.51,rad,c,1,(90,0,0))
for i in range(22):
    a=i*m.pi/11
    plane("Nozzle vane",.78*m.sin(a),.78*m.cos(a),6.79,.188,.09,.63,"666963",0,(0,0,-m.degrees(a)))
for k,(x,z) in enumerate([(-1.55,1.65),(1.55,1.65),(0,-4.65)]):
    gear=plane("Gear"+str(k),x,-.4,z,1,1,1,'808080',-1)
    plane("Strut",0,-.52,0,.142,1.24,.142,"D6E4DF",1,parent=gear)
    plane("Tire",0,-1.15,0,.92,.35,.92,"181E23",1,(0,0,90),gear)
    plane("Hub",0,-1.15,0,.51,.39,.51,"B7C7CB",1,(0,0,90),gear)
plane("Seat",0,1.04,-3.04,.93,1.16,.29,"313735")
plane("Instrument panel",0,1.09,-4.96,1.22,.6,.16,"1A2835")
plane("Display",0,1.12,-4.86,.89,.34,.08,"195663")
for i in range(7):plane("Readout",-.37+i*.119,1.11,-4.81,.071,.15+.09*m.sin(i),.03,[.15,1.3,1.11])
plane("Stick",.32,1.06,-4.1,.08,.51,.08,"263B45",1,(-15,0,0))
add("Sea",0,-3.5,-170,1900,1,1900,"237587")
add("Coast",0,-1.65,-62,140,3,226,"6B9377")
add("Flight deck",0,-.105,-65,38,.22,214,"48545B",body=1)
for side in (-1,1):
    for i in range(18):
        x=side*(150+i%6*41)
        add("Peak",x,11,-510+i*42,88+i%4*32,71+i%5*21,126,"66857D" if i%2 else "637677",2)
        add("Light",side*13,.16,30-11*i,.27,.25,.27,[1.9,1.3,.28],1)
    add("Runway strip",side*11,.017,-65,.19,.015,206,"F3D0A1")
    add("Wall",side*15,6,2,.64,12,30,"9CA8AE")
    for i in range(7):
        z=15-4.5*i
        add("Girder",side*14.45,6,z,.43,12,.46,"334551")
        add("Beam",side*7.3,11.24,z,14.4,.61,.38,"475865")
        add("Service light",side*7.3,10.85,z,4.1,.12,.43,[2.2,2.48,2.6])
        add("Floor mark",side*8,.023,z,.17,.025,4.41,"FB9B38")
    for i in range(3):
        add("Cart",side*11,.78,i*2.35,1.27,1.42,1.74,"C6532F")
        add("Rack",side*11,1.47,i*2.35,1.34,.09,1.8,"253946")
    tech=add("Crew"+str(side),side*7,1,1,.58,.84,.42,"E67529")
    add("Helmet",0,.82,0,.69,.45,.94,"F2DFB2",1,tech)
    for k in (-1,1):add("Suit",k*.26,-.82,0,.32,.78,.62,"273F4B",parent=tech)
add("Back wall",0,6,17,30,12,.61,"A6B4BF")
add("Roof",0,12,2,31,.56,31,"AABBBF")
add("Bridge",0,9.37,5,29,.92,.81,"F8AC46")
add("Hook",8,7.45,5,.31,3.1,.37,"DBC244",1)
for i in range(14):add("Stripe",0,.023,-20-10*i,.38,.024,5,"ECF0EE")
for i in range(4):add('Hangar',33,4,-42-i*21,19,8,18,"B7B6A8")
add("Tower",-28,10,-70,8,20,8,"CED0C8",1)
add("Crown",-28,19,-70,13,5,13,"365463",1)
for i in range(1,4):
    drone=add("Drone"+str(i),0,19,-147-i*38,1,1,1,"F69823",-1)
    add("Body",0,0,0,3,2,2,"EA6136",3,drone)
    add("Span",0,0,0,6,.35,.81,"FDB435",parent=drone)
p.j['effects']=[dict(copy.deepcopy(sample['effects'][0]),parent=base,origin=[0,0,7],velocity=[0,0,8],rate=154,life=.29,color=[2,.56,.14],size=.12,stretch=2)]
p.j['shots'][0]['camera']['sky'].update(hour=15.8,cover=.42,fog=.16)
canopy=next(a for a in p.j["actors"] if a["name"]=="Canopy")
canopy["pivot"]=canopy["transform"]["position"]=[0,.9,-1.35]
p.finish()

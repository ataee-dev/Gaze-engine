p=Build("CoastalSkies","VX-7   /   Coastal Skies",5,720)
add=p.add
def loft(frames,n=24):
    answer=[];layers=[]
    for z,x,y,w,h in frames:
        def curve(u):
            t=m.sin(u)
            breadth=1+.18*(1-abs(t)) if n==36 else 1
            return (x+w*m.cos(u)*breadth,y+h*t*(1 if t>0 or n!=36 else .82),z)
        layers.append([curve(i*2*m.pi/n) for i in range(n)])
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
    inlets+=loft([(-3.62,side*1.41,.01,.51,.54),(-2.77,side*1.45,0,.61,.68),(1,side*1.46,0,.68,.71),(5.75,side*1,0,.21,.42)],8)
    vents+=loft([(-3.66,side*1.41,.02,.468,.498),(-3.64,side*1.41,.02,.46,.48)],8)
p.extra=[('Keel',fus),('Fairing',glass),('Planform',wings),('Tail',tail),('Rudders',fins),('Channels',inlets),('Inlets',vents)]
base=add("Airframe",0,2.02,0,1,1,1,"899299",-1)
def plane(name,x,y,z,w,h,d,c,mesh=0,rotation=(0,0,0),parent=base):
    return add(name,x,y,z,w,h,d,c,mesh,parent,rotation)
for i,(name,col) in enumerate([('Hull','747E85'),('Canopy','243B4B'),('Wing','91999B'),('Tail','838D94'),('Fins','69777F'),('Inlet','899399'),('Vent','172735')]):
    plane(name,0,0,0,1,1,1,col,4+i)
for sign in [-1,1]:
    plane('Tip'+str(sign),sign*6.01,.17,2,.11,.12,.54,[2.8,.14,.08] if sign<0 else [.1,2.8,.36])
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
    plane("Tire"+str(k),0,-1.15,0,.92,.35,.92,"181E23",1,(0,0,90),gear)
    plane("Hub"+str(k),0,-1.15,0,.51,.39,.51,"B7C7CB",1,(0,0,90),gear)
plane("Seat",0,1.17,-3.04,.93,1.02,.29,"313735")
plane("Instrument panel",0,1.09,-4.96,1.22,.6,.16,"1A2835")
plane("Display",0,1.12,-4.86,.89,.34,.08,"195663")
for i in range(7):plane("Readout",-.37+i*.119,1.11,-4.81,.071,.15+.09*m.sin(i),.03,[.15,1.3,1.11])
plane("Stick",.32,1.06,-4.1,.08,.51,.08,"263B45",1,(-15,0,0))
# The coast is built in an arbitrary local coordinate system. No map or survey data.
def patch(nx,nz,point):
    vertices=[[point(i/nx,j/nz) for j in range(nz+1)] for i in range(nx+1)]
    result=[]
    for i in range(nx):
        for j in range(nz):
            a,b,c,d=vertices[i][j],vertices[i][j+1],vertices[i+1][j+1],vertices[i+1][j]
            result.extend([(a,b,c),(a,c,d)])
    return result
def terrain(u,v):
    z=v*1160-760
    x=(u-.5)*1210
    coast=62+13*m.cos(z*.047)+12*m.sin(z*.031)
    edge=abs(x)-coast
    if x>0:edge=min(edge,abs(z+99+18*m.sin(x*.03))-5)
    k=max(0,edge)
    ridge=abs(m.sin(.026*z+1.1*m.cos(.035*x))+.61*m.cos(.049*x-.013*z))
    rough=1.4*m.sin(x*.21+z*.197)+1.2*m.cos(.265*x)
    h=-13+min(1,k/30)*20+min(1,k/116)*(17+40*ridge+9*m.cos(.151*x+.094*z)+rough)
    h+=max(0,min(1,(-z-510)/90))*(67+24*m.sin(.028*x)+13*m.cos(.064*z))
    return [x,round(h,3),z]
water=patch(38,38,lambda u,v:(2000*(u-.5),0,2000*(v-.5)-160))
p.extra.extend([('Bay',water),('Ridgeline',patch(93,97,terrain))])
add("Tidal bay",0,-3,-0.1,1,1,1,"57969B",11)
add("Highlands",0,0,0,1.91,1.72,2.35,"7A8176",12)
for i in range(56):
    z=-221+5.05*i
    side=[-1,1][i%2]
    add("Shore rock",side*(67+5*m.sin(9*i)), -3.22,z,16+6*m.sin(7*i),6.5+3*m.sin(3*i),18,"687377",3,rotation=(0,41*i%360,0))
    if z>-163:
        for j in range(2):
            add("Pine",side*(45+4*m.sin(i)+6*j),1.75,z+j*3,3,4.7+1.5*m.cos(i*j),3.1,"31594E",2)

add("Coast",0,-1.65,-62,140,3.28,226,"6B9377")
p.extra.append(("Wet apron",list(cube())))
add("Flight deck",0,-.105,-65,38,.22,214,"48545B",13,body=1)
for side in (-1,1):
    for i in range(18):
        add("Light",side*13,.16,30-11*i,.27,.25,.27,[.38,1.52,4] if i%2 else [3.2,3.4,3.55],1)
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
    tech=add("Crew"+str(side),side*7,1,1,1,1,1,"E67529",-1)
    add("Jacket",0,.11,0,.51,.64,.36,"C75622",parent=tech)
    add("Helmet",0,.65,0,.39,.29,.41,"F2DFB2",1,tech)
    for k in (-1,1):add("Suit",k*.13,-.39,0,.196,.78,.25,"273F4B",parent=tech)
add("Back wall",0,6,17,30,12,.61,"A6B4BF")
add("Roof",0,12,2,31,.56,31,"AABBBF")
add("Bridge",0,9.37,5,29,.92,.81,"F8AC46")
add("Hook",8,7.45,5,.31,3.1,.37,"DBC244",1)
for i in range(14):add("Stripe",0,.034,-20-10*i,.38,.024,5,"ECF0EE")
for i in range(4):add('Hangar',33,4,-42-i*21,19,8,18,"B7B6A8")
add("Tower",-28,10,-70,8,20,8,"CED0C8",1)
add("Crown",-28,19,-70,13,5,13,"365463",1)
for i in range(1,4):
    drone=add("Drone"+str(i),0,19,-147-i*38,1,1,1,"F69823",-1)
    add("Body",0,0,0,3,2,2,"EA6136",3,drone)
    add("Span",0,0,0,6,.35,.81,"FDB435",parent=drone)
p.j['effects']=[dict(copy.deepcopy(sample['effects'][0]),parent=base,origin=[0,0,7],velocity=[0,0,8],rate=154,life=.29,color=[2,.56,.14],size=.12,stretch=2)]
p.j['shots'][0]['camera']['sky'].update(hour=16.75,cover=.16,fog=.019)
canopy=next(a for a in p.j["actors"] if a["name"]=="Canopy")
canopy["pivot"]=canopy["transform"]["position"]=[0,.9,-1.35]
# Small mechanical detail is attached to the aircraft hierarchy, never baked into the camera.
for sign in [-1,1]:
    plane("Windscreen arch",sign*.49,1.57,-4.53,.047,.83,.066,"1C2A33",rotation=(0,0,sign*19))
    plane("Console",sign*.58,1.08,-4.0,.31,.17,1.5,"18212D")
    plane("Side display",sign*.46,1.13,-4.76,.25,.3,.064,"133A44",rotation=(0,-sign*21,0))
    for i in range(6):
        plane("Selector",sign*.57,1.22,-4.68+.16*i,.069,.092,.067,"CB733D" if i==0 else "849097",1)
        plane("Indicator",sign*.45,1.22,-4.68+.16*i,.047,.091,.08,[.3,.88,1.4])
    for j in range(7):
        plane("Hinge",sign*(1.25+j*.45),.34-j*.018,1.3+j*.14,.39,.012,.023,"59636A",rotation=(0,-sign*17,0))
    for z in [14,9,4,-1,-6,-11]:
        add("Window",sign*14.6,7.4,z, .07,2.82,3.9,[.82,1.54,1.92])
        add("Sill",sign*14.4,5.96,z,.62,.19,4.1,"445258")
        add("Service bridge",sign*13.4,4.6,z,2,.15,5,"434952")
        add("Guard",sign*12.45,5.42,z,.075,.075,5,"FFAC37")
        add("Post",sign*12.45,5.02,z,.074,.95,.075,"FCC349")
        add("Diagonal truss",sign*14.42,7.36,z,.11,.13,4.7,"374953",rotation=(-35,0,0))
        add("Foot",sign*14.21,.83,z,.99,1.66,.9,"233543")
    for i in range(7):
        add("Shutter",sign*7.3,1.4+i*1.21,16.43,14.38,1.16,.18,"465661")
        add("Seam",sign*7.3,.81+i*1.21,16.29,14.4,.068,.13,"202E36")
    for i in range(3):
        add("Hose reel",sign*10.4,.78,i*2.35,.68,.35,.68,"232D35",1,rotation=(0,0,90))
    for i in range(11):add("Caution stripe",sign*8.75,.034,15-2.6*i,.69,.02,.27,"FFE172",rotation=(0,-sign*30,0))
plane("Windscreen frame",0,1.965,-4.53,.79,.045,.07,"20313B")
plane("Coaming",0,1.43,-4.93,1.25,.065,.36,"0F1B22")
for i in range(4):
    plane("Readout bar",0,1.03+.052*i,-4.78,.33,.009,.02,[.19,.85,1.1])
for i in range(6):
    plane("Fastener",-.5+i*.2,1.45,-4.81,.026,.055,.025,"AEB4B9",1)
# Warm service trailer with wheel hubs, drum, coupling and a beacon.
cart=add("Trailer",-9.9,.9,-7,1,1,1,"DDC462",-1)
add("Chassis",0,0,0,2.2,.56,5,"B3532E",parent=cart)
add("Drum",0,1.02,0,1.82,4.18,1.82,"C5C2A2",1,cart,(90,0,0))
for sign in [-1,1]:
    for end in [-1,1]:
        add("Trailer wheel",sign*1.04,-.45,end*1.48,.89,.4,.89,"19232A",1,cart,(0,0,90))
    add("Harness",0,1.04,sign*1.29,1.91,.19,1.91,"4E5861",1,cart,(90,0,0))
add("Beacon",0,2,1.52,.22,.4,.22,[3.2,.12,.04],1,cart)
for i in range(4):
    add("Safety line",0,.052,4.5+i*.37,5.5,.019,.18,"DFC486")

graphics=p.j["shots"][0]["camera"]["graphics"]
graphics['interfaceWater'].update(enabled=True,waveMode=1,level=-3,waves=.34,windSpeed=7.8)
graphics.update(clouds=.43,physicalSky=True,fogDensity=.00028)
# Mechanical assemblies use pivots in the local frame of their parent.
def node(name):return next(a for a in p.j['actors'] if a['name']==name)
def mesh(name,faces):
    p.extra.append((name,faces))
    return 3+len(p.extra)
def torus(r,t,n=36,steps=8):
    def point(i,j):
        a,b=2*m.pi*i/n,2*m.pi*j/steps
        return ((r+t*m.cos(b))*m.cos(a),(r+t*m.cos(b))*m.sin(a),t*m.sin(b))
    return [[point(i,j),point(i+1,j),point(i+1,j+1),point(i,j+1)] for i in range(n) for j in range(steps)]
ringbody=mesh("Forged rim",torus(.38,.08))
hoop=mesh("Beacon hoop",torus(1,.022,44,6))
for i in range(3):
    g=node("Gear"+str(i))['id']
    for side in [-1,1]:
        plane("Scissor",.081*side,-.74,.055,.055,.69,.083,'74868D',rotation=(25,0,0),parent=g)
        plane("Sidewall",.126*side,-1.15,0,.95,.95,1,'202229',ringbody,(0,90,0),g)
        for j in range(4):
            a=m.pi*.5*j
            plane("Axle",side*.203,-1.15+.146*m.sin(a),.146*m.cos(a),.05,.051,.05,'303B40',1,(0,0,90),g)
    plane("Fairing"+str(i),.31,-.48,.05,.072,.91,.58,"9FA8AD",parent=g)
for side in (-1,1):
    k=str(side)
    plane("Bay"+k,.72*side,-.78,-.48,.81,.083,3.42,'50595F')
    plane("Rudder"+k,1.96*side,1.86,5.85,.12,2.63,.54,"505A64",rotation=(10,0,-20*side))
    plane("Brake"+k,.68*side,.81,3.34,.68,.065,1.52,"606D77")
    plane("Shoulder"+k,1.51*side,.38,-.51,.72,.31,4.9,'76828C',rotation=(0,side*3,0))
    plane("Canopy rail",side*.61,.984,-3.31,.075,.08,2.78,"1C2730")
    plane("Seat side",side*.418,1.12,-3.53,.105,.47,.91,"31383A")
    plane("Harness webbing",side*.207,1.31,-3.21,.123,.7,.056,"676547",rotation=(0,0,side*9))
    plane("Pedal"+k,.24*side,.93,-4.64,.26,.065,.41,"192227",rotation=(36,0,0))
    plane("Control arm"+k,side*.38,1.26,-3.77,.134,.13,.62,"384B36",rotation=(21,0,0))
    plane("Visor latch",side*.308,1.69,-3.56,.065,.21,.35,"10181C")
    # Chevrons, exposed seams and aircraft service markings.
    for j in range(4):
        plane("Fin stencil",side*(2.05+.072*j),2.28+j*.186,5.12,.045,.075,.61-.08*j,'B2C0C2',rotation=(0,0,-20*side))
    for j in range(3):
        plane("Wing stripe",side*(5.62-.128*j),.249,1.87,.054,.022,1.06,'CED5D3' if j!=1 else '32455D')
    for j in range(8):
        plane("Rivet",side*.57,1.034,-4.52+j*.339,.049,.034,.049,'ABBECA',1)
    crew=node("Crew"+k)['id']
    add("Visor",0,.64,-.18,.32,.131,.12,'263240',parent=crew)
    add("Safety band",0,.07,0,.526,.061,.38,'EDCA7C',parent=crew)
    for arm in (-1,1):
        add("Arm"+k+str(arm),.32*arm,.164,-.132,.152,.54,.152,"9C4827",parent=crew,rotation=(34,0,0))
        add("Boot",arm*.14,-.878,-.049,.21,.237,.36,"242825",parent=crew)
    for z in (-11,3,13):
        add("Alarm"+k+str(z),side*14,4.93,z,.2,.38,.2,[4,.085,.026],1)
    for j in range(12):
        add('Edge light',side*9,.08,-142-j*1.68,.24,.058,.84,[1.8,1.95,2.34])
    for j in range(6):
        add('Threshold',side*(1.4+j*1.19),.03,-151,.68,.01,6.5,"D0D2BE")
    add("Track",side*3.62,.022,-85,.39,.012,94,"2A3036")
plane('Headrest',0,1.61,-3.18,.69,.38,.24,'151D23')
plane("Pilot",0,1.36,-3.6,1,1,1,'38473D',-1)
pilot=node("Pilot")['id']
plane("Flight suit",0,-.032,0,.69,.66,.4,'415345',parent=pilot)
plane("Helmet shell",0,.4,-.072,.46,.47,.48,'B8BCB1',3,parent=pilot)
plane("Eye shield",0,.433,-.28,.422,.205,.15,'121D22',1,(90,0,0),pilot)
plane("Throttle",-.36,1.196,-3.95,.124,.37,.16,"505757")
plane("Turbine",0,.02,6.96,1,1,1,"414542",-1)
for j in range(16):
    a=j*2*m.pi/16
    plane("Blade",.434*m.cos(a),.434*m.sin(a),0,.41,.047,.075,'242735',0,(0,12,m.degrees(a)+32),node('Turbine')['id'])
plane("Core glow",0,.02,7,.49,.057,.49,[3,.98,.26],1,(90,0,0))
plane("Plume",0,.026,7.85,1.19,1.89,1.19,[4,.87,.19],2,(90,0,0))
for j in range(3):
    plane("Panel"+str(j),(-1 if j==0 else 1)*1.56,.12,-1.52+j*1.12,.16,.45,.88,'576166')
# Ground support fleet and surveillance props. No real installation geometry.
for idx,(x,z,paint) in enumerate([(10,-7,'56645A'),(-23,-33,'72786A'),(-39,-63,'5A6956')]):
    add('Utility chassis',x,.84,z,2.43,.74,4.99,paint)
    add('Cab',x,1.55,z-1.43,2.35,1.04,1.94,paint)
    add('Windscreen',x,1.74,z-2.43,2.09,.46,.07,'182B32')
    for side in (-1,1):
        add('Cab glass',x+side*1.18,1.71,z-1.46,.09,.54,1.38,'253945')
        for wheel in (-1,1):
            add("Offroad tire",x+1.16*side,.51,z+wheel*1.57,1,.38,1,'171F21',1,rotation=(0,0,90))
    add('Lightbar',x,2.14,z-1.37,.96,.15,.23,[2.7,.54,.069])
add("Fuel truck cab",-9.9,1.46,-10.1,2.39,2.45,1.96,"BB692F")
add("Fuel truck glass",-9.9,1.94,-11.11,2.15,.73,.08,"1A303C")
add("Antenna base",-37,4.1,-74,2.5,8,2.5,"5E676D",1)
add("Scanner",-37,9.44,-74,8.4,2.43,.63,"91ABB7")
add("Scanner van",9.5,1.6,9,2.21,3.2,3.2,"505B49")
add("Dish",9.5,3.88,9,2.81,.57,2.81,'A4B7CB',1,rotation=(37,0,0))
for j in range(8):
    add('Shipping crate',22+j%2*3.6,1.52,-38-7.4*(j//2),3.2,3,6.2,['6D8277','B45535','5A746F'][j%3])
    add('Cargo',-10+1.78*(j%2),.63+(j//4)*1.25,9+1.5*((j//2)%2),1.71,1.23,1.41,'85745A')
add("Flagpole",-17,6,-40,.15,12,.15,"9BA5B3",1)
for j in range(7):add('Sock'+str(j),-17+j*.42,11,-40,.65,.48,.65,"F08037" if j%2 else "EEE6DB",1,rotation=(0,0,90))
for j in range(6):add('Cable'+str(j),7.68,8.9-j*.39,5,.081,.46,.081,'1B2729',1)
# Rings and VFX reuse fixed handles, irrespective of elapsed play time.
for j in range(1,5):
    add("Ring"+str(j),0,0,-221,14,14,14,[.11,2.45,1.85],hoop)
for j in range(1,4):
    parent=node("Drone"+str(j))['id']
    add("Arc shield"+str(j),0,0,-1,5,5,5,[3,.4,.11],hoop,parent)
    for side in (-1,1):
        add("Thruster",side*2.42,.14,0,.64,2,.64,'342F2F',1,parent,(90,0,0))
        add("Thruster rim",side*2.42,.12,1,.49,.07,.49,[4,.31,.056],1,parent,(90,0,0))
add("Bolt",0,0,0,.32,.34,4,[4,1.85,.32])
add("Chaser",0,0,0,.74,.74,2,[4,.139,.036],3)
add("Burst",0,0,0,1,1,1,[4,1.6,.08],hoop)
for j in range(11):add('Trail'+str(j),0,0,0,.27,.27,.27,'CBC6BC',3)
for j in range(21):add('Shard'+str(j),0,0,0,.18,.18,.55,[3,.47,.051],3)
for j in range(12):add("Dust"+str(j),0,0,0,.04,.04,.04,[1.6,1.32,.8],3)
# Ground and airborne emitters. Local X/Y/Z are transformed with the jet.
def effect(name,origin,v,spread,size,rate,life,color,tail,parent=base,stretch=1):
    p.j['effects'].append(dict(copy.deepcopy(sample['effects'][0]),name=name,parent=parent,origin=origin,velocity=v,spread=spread,gravity=[0,.2,0],rate=rate,life=life,color=color,endColor=tail,size=size,stretch=stretch,seed=rate*7))
effect("Heat", [0,0,7.2],[0,0,17],1.9,.21,110,.21,[1.5,2.4,5],[3,.64,.073],stretch=3)
effect("Wake",[0,-1.8,2],[0,3,13],4,.23,85,.68,[.84,1.5,1.6],[.88,1.1,1.23],stretch=1.9)
effect("Dust",[0,-1.8,1],[0,1,7],2,.15,44,.67,[.61,.48,.34],[.32,.28,.27])
effect("Damage",[-.8,.43,5],[0,1.6,9],1.2,.45,36,1.34,[.25,.18,.15],[.083,.09,.1])
effect("Impact",[0,0,0],[0,2,0],8.3,.28,105,.46,[4,1.3,.08],[1.7,.14,.02],0,3)
effect("Vapour",[-9,2,-6],[1,.62,0],.34,.093,14,1.09,[.32,.42,.46],[.58,.61,.63],0)
graphics.update(physicalSky=True,volumetricFog=True,volumetricClouds=True,lensBloom=True,
                transmission=True,contactShadows=True,cloudCover=.39,shutterAngle=72,contrast=1.08)
p.g['actions'].update(dict(lift=[265,605],dive=[264,604],left=[65,601],right=[68,600],
    up=[87,603],down=[83,602],attack=[32,400,505],missile=[81,504],lock=[76,503],
    boost=[340,509],gear=[71,514],flaps=[70,512],airbrake=[66,510],brake=[66,510],
    cover=[88,511],assist=[72,508],engine=[73,502],clock=[78],scan=[86],weather=[84],
    camera=[67,501],pause=[80,507],aim=[401],mouseR=[608],mouseL=[609],mouseD=[610],mouseU=[611],
    navLeft=[263,514],navRight=[262,512],cancel=[259,501],interact=[69,502],save=[75],load=[74,506],settings=[79],reset=[82]))
p.g['quality']=1
# Eroded sea stacks, concrete apron edges and varied conifers. Each colour set
# is one local mesh, so the number of per-tick Lua bindings stays constant.
import random
rng=random.Random(146)
stones=[];rockfaces=[];pines=[];fir=[];sand=[];moss=[];beams=[];markings=[];shingles=[]
def lump(target,x,y,z,rx,h,rz,n=7):
    layers=[]
    shift=rng.uniform(-.42,.42)
    for radius,v in [(1,-.25),(.94,.26),(.57,.8),(.25,1)]:
        row=[]
        for i in range(n):
            phi=i*2*m.pi/n
            r=radius*rng.uniform(.83,1.15)
            row.append([x+rx*(m.cos(phi)*r+shift*v),y+h*(v+rng.uniform(-.055,.055)),z+rz*m.sin(phi)*r])
        layers.append(row)
    for a,b in zip(layers,layers[1:]):
        for i in range(n):target.append([a[i-1],b[i-1],b[i],a[i]])
    target.append(layers[-1][::-1])
def conifer(x,y,z,h):
    for j in range(3):
        n=7
        row=[]
        a=rng.uniform(-1,1)
        for i in range(n):
            phi=i*2*m.pi/n+a
            r=h*(.28-.058*j)*rng.uniform(.72,1.19)
            row.append((x+m.cos(phi)*r,y+h*(.087+j*.22+rng.uniform(-.09,.056)),z+m.sin(phi)*r))
        for i in range(n):(pines if j<2 else fir).append([row[i-1],(x+.09,y+h*(.66+j*.19),z),row[i]])
def block(target,x,y,z,w,h,d):
    for face in cube():target.append([(x+w*u,y+h*v,z+d*k) for u,v,k in face])
for side in [-1,1]:
    for i in range(34):
        z=-185-i*22.6
        x=side*(87+14*m.cos(z*.039)+7*m.sin(.117*z))
        if x>0 and -310<z< -215:continue
        v=rng.uniform(4,22)
        lump(stones,x,-4.8,z,14,v,19)
        lump(rockfaces,x+side*11,-4,z+7,14,v*1.26,17)
        if i%4!=0:
            lump(moss,x,-5,z,11,v*1.08,12)
            for j in range(5):conifer(x+rng.uniform(-3,3),v*.94-6,z+rng.uniform(-4,4),rng.uniform(4.7,9))
        for j in range(4):
            lump(rockfaces if j%2 else stones,x-13*side,-4,z+j*3,rng.uniform(1,6),rng.uniform(1.7,5.8),6,5)
    for i in range(47):
        z=-174+i*4.8
        lump(sand,side*(68+3*m.sin(.07*z)),-3.79,z,9+rng.random()*8,3.71,7,6)
        if i<38:
            for j in range(3):
                conifer(side*(44+20*rng.random()),-.27,z+rng.random()*7,rng.uniform(3,7.5))
    for j in range(15):
        lump(stones,side*(29+3*j),-3.63,-175-8*rng.random(),6.8,1+rng.random()*3.6,6.3,6)
    for i in range(8):
        block(beams,side*9.8,10.15,14-i*3.5,.13,.16,3.35)
    for j in range(4):
        z=-42-j*21
        block(beams,23.46,3.6,z,.13,7.1,15)
        for i in range(6):block(shingles,23.32,1.24*i+.22,z,.26,.08,15)
        for k in (-1,1):block(markings,23.32,4.53,z+7.65*k,.13,7.44,.14)
        block(shingles,33,8.02,z,19.8,.33,18.7)
    for i in range(12):
        block(beams,side*14.77,2.54,-10+2.2*i,.2,4.7,.114)
        block(markings,side*14.59,1.31,-10+2.2*i,.12,.26,2.14)
for i in range(9):
    block(beams,-28,17.3+i*.4,-70,10.4,.11,10.4)
for label,faces,col in [('Basalt',stones,'554F49'),('Granite',rockfaces,'77746A'),('Pine bottom',pines,'183E35'),('Pine tips',fir,'316648'),('Sand',sand,'AF9073'),('Heather',moss,'647A43'),('Steel stringers',beams,'21313C'),('Safety yellow',markings,'FFA93B'),('Ribbed roof',shingles,'637581')]:
    add(label,0,0,0,1,1,1,col,mesh(label,faces))
for actor in p.j['actors']:
    if actor['name'] in ('Pine','Shore rock'):actor['enabled']=False
# Extra surface detailing, tapered landing lights and payload door accents.
for side in [-1,1]:
    for i in range(3):
        plane("Tail stripe",side*(2.41-.049*i),3.12-i*.126,5.84,.108,.075,1.13,"D09240" if i==1 else "283B47",rotation=(0,0,-21*side))
    for i in range(7):
        plane("Vent slit",side*1.181,.783,1.41+i*.135,.51,.027,.067,'313C44',rotation=(0,side*17,-side*19))
    for i in range(3):
        plane("Inset lip",side*(1.74+.036*i),-.19,-3.61+i*.123,.067,.66,.14,'697882',rotation=(0,-side*18,-side*7))
    plane("Landing lamp",side*.461,-.65,-4.55,.091,.091,.43,[3.9,3.6,2.2],1,(90,0,0))
    plane("Wingtip rail",side*5.92,.12,2.12,.118,.189,1.44,"47515D")
    for i in range(6):
        plane("Dorsal join",side*(2.042+.42*i),.393-.016*i,-.43+.382*i,.58,.024,.042,"485661",rotation=(0,-side*42,0))
for i in range(5):plane("Nose seam",0,.642+i*.028,-5.71+i*.128,.17,.025,.054,"3B434A")
for i in range(12):
    a=m.pi*i/6
    plane("Iris",.661*m.cos(a),.661*m.sin(a),6.965,.24,.07,.31,"364450",0,(0,0,90+m.degrees(a)))
for k in range(3):
    add("Approach beacon"+str(k),-15,3.36,-121-12*k,.38,.46,.38,[3.8,.2,.076],1)
# Independent emissive fixtures stay visible at night, even in low quality mode.
core=mesh("Core",revolved([(-.5,.43),(-.24,.36),(-.06,.34),(.13,.19),(.5,.02)],20))
flame=mesh("Exhaust glow",revolved([(-.5,.5),(-.2,.46),(.12,.35),(.35,.17),(.5,.018)],24))
node("Plume")["source"]=core
plane("Corona",0,.026,7.85,1,1,1,[.52,.84,3.2],flame,(90,0,0))
fixtures={label:mesh(label,list(cube())) for label in ["Cyan","Port","Starboard","White","Blue"]}
for actor in p.j['actors']:
    name=actor['name']
    if name.startswith("Ring"):continue
    if name in ("Tip-1","Tip1"):actor["source"]=fixtures["Port" if name.endswith("-1") else "Starboard"]
    if name=="Light":
        actor["source"]=fixtures["Blue" if actor["tint"][0]<1 else "White"]
        actor["transform"]["scale"]=[.32,.22,.55]
    if name.startswith(("Alarm","Approach beacon")):actor["source"]=fixtures["Port"]
    if name=="Button":actor["source"]=fixtures["Cyan"]
for fx,style in zip(p.j['effects'],(6,8,7,7,2,4,7)):fx['style']=style
p.j['effects'][0].update(color=[2.6,.65,.14],radius=1.38,light=7,origin=[0,0,6.27])
p.j['effects'][1].update(size=.032,stretch=9)
p.j['effects'][4].update(gain=.68,radius=.85)
p.j['effects'][5].update(light=19,size=.055,stretch=6)
p.finish()
lights=[]
for z in (-7,5,12):
    for x in (-5,5):
        lights.append(dict(type="point",position=[x,8.6,z],color=[.75,.85,1] if x>0 else [1,.79,.55],intensity=83,range=16,castsShadow=False))
for x in (-13,13):
    lights.append(dict(type='point',position=[x,4.9,3],color=[1,.08,.034],intensity=23,range=6,castsShadow=False))
(p.dir/'geometry.gltf.render.json').write_text(json.dumps(dict(outdoor=True,geometry=dict(optimize=True,lodLevels=3,tangents=True),
    responses=[0]*11+[1,3,6]+[0]*(len(p.extra)-10),lighting=dict(lights=lights),
    fogVolumes=[dict(low=[-15,.1,-11],high=[15,10,16],density=.008,fade=2.1,albedo=[.84,.78,.62])]),indent=2))
print(len(p.j['actors']),'actors')

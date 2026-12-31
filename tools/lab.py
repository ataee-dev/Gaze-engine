"""Generate reusable, matching intact and fractured components. Run python tools/lab.py assets/Lab.glb."""
from geometry import *

doc['scenes'][0]['name']='Impact hall'
def material(label,color,rough,metal,base=''):
    index=mat(label,color,base,rough)
    doc['materials'][index]['pbrMetallicRoughness']['metallicFactor']=metal
    return index

steel=material('Galvanised frame',(.29,.335,.37),.29,.87)
black=material('Graphite',(.035,.045,.062),.46,.65)
copper=material('Copper',(.87,.31,.095),.29,.8)
yellow=material('Safety orange',(.98,.33,.041),.34,.12)
oak=material('Packing timber',(.91,.67,.42),.63,0,'weathered_planks')
floor=material('Scuffed tarmac',(.46,.51,.56),.48,.06,'asphalt_02')
warm=mat('Sodium',(1,.41,.13))
cool=mat('Arc',(.54,.78,1))
for m,c in [(warm,[1,.32,.08]),(cool,[.42,.67,1])]:
    doc['materials'][m].update(emissiveFactor=c,extensions={'KHR_materials_emissive_strength':{'emissiveStrength':14}})
doc['extensionsUsed']=['KHR_materials_emissive_strength']

def panel(c,width,yaw=0):
    def beam(x,y,w,h,m):
        box(m,np.array(c)+[x*cos(yaw),y,-x*sin(yaw)],(w,h,.036),yaw)
    for s in [-1,1]:
        beam(0,s*.269,width,.05,steel)
        beam((width/2-.022)*s,0,.044,.51,black)
        beam((width/2-.05)*s,.191,.078,.055,yellow)
    for x in np.arange(-width*.42,width*.43,.066):
        beam(x,0,.009,.489,steel)
    for y in np.arange(-.21,.23,.071):
        beam(0,y,width,.009,steel)
    beam(0,.202,.24,.079,black)
    for i in range(8):
        beam(i*.025-.09,.202,.01+.004*(i%3),.046,copper)

def plate(y):
    box(black,(0,y,0),(1,.042,.76))
    for z in [-.363,.363]:
        box(steel,(0,y,z),(.99,.043,.033))
        for x in [-.4,.4]:
            box(yellow,(x,y,z),(.145,.044,.036))
    for x in [-.48,.48]:
        box(steel,(x,y,0),(.04,.044,.728))
def cargo(c):
    box(oak,c,(.204,.166,.197))
    for x in [-.07,.07]:
        box(copper,np.array(c)+[x,0,0],(.012,.17,.201))
for s in [-1,1]:
    panel((0,0,s*.36),1)
    panel((s*.48,0,0),.67,pi/2)
    plate(s*.317)
for x in range(4):
    for y in range(3):
        for z in range(3):
            cargo(((x-1.5)*.22,(y-1)*.178,(z-1)*.211))
finish('Crate')
panel((0,0,0),1)
finish('Grille')
panel((0,0,0),.67)
finish('Side')
plate(0)
finish('Lid')
cargo((0,0,0))
finish('Load')
u,v=np.meshgrid(np.linspace(0,2*pi,41),np.linspace(-pi/2,pi/2,27))
patch(copper,np.stack([np.cos(v)*np.cos(u),np.sin(v),np.cos(v)*np.sin(u)],axis=2))
finish('Shot')
for x in range(-4,5):
    for z in range(-4,5):
        box(floor,(4*x,-.1,4*z),(4,.2,4))
for x in [-4,4]:
    box(yellow,(x,.002,0),(.061,.002,18))
    for z in range(-9,9):
        box(yellow,(x+.155,.003,z),(.21,.002,.024))
box(black,(0,4,-9),(30,12,.2))
for x in range(-15,16):
    box(steel,(x,3,-8.85),(.072,9,.16))
    box(black,(x,2,-8.7),(.18,4,.21))
for s in [-1,1]:
    box(black,(s*8,3,0),(.3,6,18))
    for z in range(-8,9,3):
        box(steel,(s*7.7,3,z),(.35,6,.45))
        box(yellow,(s*7.7,.6,z),(.36,1.2,.46))
finish('Bay')
box(warm,(0,0,0),(.083,1.7,.066))
finish('Work light')
box(cool,(0,0,0),(1.6,.083,.061))
finish('Strip')
box(steel,(0,0,0),(1,1,1))
finish('Link')
# Individual props used by the interactive Salvage variant.
def torus(m,c,r,w,front=False):
    a,b=np.meshgrid(np.linspace(0,2*pi,41),np.linspace(0,2*pi,15))
    pts=np.stack([(r+w*np.cos(b))*np.cos(a),w*np.sin(b),(r+w*np.cos(b))*np.sin(a)],axis=2)
    patch(m,(pts[:,:,[0,2,1]] if front else pts)+c,reverse=front)
enamel=material('Chipped enamel',(.75,.72,.69),.26,.14)
rubber=material('Rubber',(.013,.014,.017),.76,.04)
box(enamel,(0,0,0),(.74,1.02,.71))
torus(steel,(0,-.045,.39),.239,.046,True)
box(black,(0,-.045,.368),(.42,.42,.074))
box(black,(0,.38,.376),(.55,.078,.04))
finish('Washer')
box(enamel,(0,0,0),(.74,1.84,.77))
box(steel,(0,.41,.393),(.73,.043,.05))
box(black,(.26,.06,.45),(.052,.51,.076))
finish('Fridge')
torus(rubber,(0,0,0),.31,.13)
for i in range(44):
    a=2*pi*i/44
    box(rubber,(.42*sin(a),0,.42*cos(a)),(.04,.146,.039),a)
finish('Tire')
a=np.linspace(0,2*pi,33)
patch(yellow,np.array([np.stack([r*np.cos(a),a*0+y,r*np.sin(a)],axis=1)
    for r,y in [(.001,-.485),(.323,-.485),(.323,.485),(.001,.485)]]))
for y in [-.46,-.145,.145,.46]:
    torus(steel,(0,y,0),.322,.017)
finish('Drum')
save()

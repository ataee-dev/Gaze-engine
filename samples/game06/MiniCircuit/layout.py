p=Build("MiniCircuit","Mini Circuit",3,210)
add=p.add
add("Grass",0,-.17,0,180,.28,180,"719B69",body=1)
for i in range(64):
    a=2*m.pi*i/64
    def tile(name,r,y,w,h,d,c,mesh=0):add(name,m.cos(a)*r,y,-m.sin(a)*r,w,h,d,c,mesh,rotation=(0,m.degrees(a),0))
    tile('Road',25,.01,9,.12,2.95,'47505A')
    tile('Lane',25,.083,.15,.02,1.3,'EBDAB7')
    for radius in (20.6,29.4):tile('Curb',radius,.2,.6,.35,3.0,'EE623F' if i%2 else 'F5F4EB')
    if i%2:
        tile("Trunk",34,1,.62,2,.62,'6B4E35',1)
        tile("Cypress",34,3.4,2.6,5.7,2.6,'26705A',2)
    if i%16==0:
        for radius in (21,29):tile('Gate',radius,2,.29,4,.29,'FBCE46')
        tile('Gate sign',25,4,8.35,.76,.37,'003544' if i==0 else 'FC8E3B')
        for k in range(12):tile("Finish",21.7+.6*k,.086,.6,.02,.78,'FFFFFF' if k%2 else '161D2C')
for i in range(5):add("Garage",0,2.5,-8+i*4,11,5,3.9,'307580')
car=add("Car",25,.7,0,1,1,1,'4A555A',-1)
add('Shell',0,0,0,1.8,.56,3.42,'F45D2E',parent=car)
add('Cockpit',0,.46,.05,1.5,.51,1.82,'20405B',parent=car)
add('Roof',0,.74,.05,1.51,.1,1.83,'FF7C35',parent=car)
add('Tail',0,.51,1.45,1.87,.14,.42,'1A2735',parent=car)
add('Panel',0,.01,1.72,.6,.25,.06,'FCEDDD',parent=car)
for x in (-1,1):
    for z in (-1,1):
        add('Wheel'+str(x)+str(z),x*.89,-.24,z*1.12,.73,.32,.73,'18202A',1,car,(0,0,90))
        add('Light',x*.64,.075,z*1.72,.44,.17,.07,[2.8,.05,.01] if z>0 else [2.4,2.3,1.8],parent=car)
p.j['effects']=[dict(copy.deepcopy(sample['effects'][0]),parent=car,origin=[0,-.35,1.55],velocity=[0,.1,1.3],rate=55,life=.4,color=[1,.72,.28],size=.055,stretch=1)]
p.g['modules']={'drive':'''function on_update(dt) write_value("top_speed",property("topSpeed")) end'''}
p.prop('vehicle',car,'drive',topSpeed=13.0)
p.j['effects'][0].update(name='Tire dust',style=7,origin=[0,-.55,1.36],velocity=[0,.65,2.1],area=.67,
    gravity=[0,-.17,0],spread=.34,life=.76,size=.16,color=[.54,.35,.17],endColor=[.68,.54,.39],gain=.34)
p.finish()

p=Build("OrbitalArena","Orbital Arena",4,155)
add=p.add
add("Plinth",0,-1.2,0,26,2,26,"111933")
for x in range(-4,5):
    for z in range(-4,5):add("Armor",x*2.8,-.13,z*2.8,2.7,.24,2.7,"203054" if (x+z)%2 else "263959")
for k in range(4):
    a=k*m.pi/2
    add("Perimeter",12.5*m.sin(a),.18,12.5*m.cos(a),25,.4,.36,[.21,1.64,1.95],rotation=(0,m.degrees(a),0))
for i in range(18):
    a=2*m.pi*i/18
    add("Asteroid",16*m.sin(a),i%4,16*m.cos(a),3,3+i%3,4,"5C6082",3,rotation=(23,67*i,16))
hero=add("Pilot",0,1.1,9,1,1,1,"83FFED",-1)
for k in (-1,1):
    add("Wing",k*.73,0,.2,.4,.26,1.42,"71DDFF",parent=hero,rotation=(0,k*-30,0))
    add("Glow",k*.56,.12,.42,.3,.2,.35,[.4,2.,2.8],1,hero)
add("Core",0,.01,0,1.1,.56,1.56,"32EEE6",3,hero)
for i in range(1,7):
    foe=add("Drone"+str(i),0,1,0,1.25,1.19,1.25,"BD2A63",3)
    add("Lens",0,.12,0,1,.28,1,[2.8,.12,.035],1,foe)
for i in range(1,4):add("Energy"+str(i),0,1,0,1,1.36,1,"FCC446",3)
for i in range(1,101):add("Spark"+str(i),0,0,0,.12,.12,.12,[1.76,.49,2.17],3)
add("Exit",0,.12,-10.65,4,.2,2,[.24,2.4,.74],1)
p.j['effects']=[dict(name='Shield discharge',style=8,burst=True,rate=470,size=.035,stretch=5,
    origin=[0,1,0],velocity=[0,.24,0],gravity=[0,-.8,0],spread=5.1,life=.6,
    color=[.22,5,9],endColor=[.43,.04,1.4],seed=173,light=17)]
p.finish()

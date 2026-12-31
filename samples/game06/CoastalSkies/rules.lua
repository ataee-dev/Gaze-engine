local subtitle="F-35    /    Fictional coast flight trial"
local function initial()
    return {stage=0,rain=false,walk=1,x=0,z=0,h=0,roll=0,pitch=0,heading=0,speed=0,seq=0,view=0,points=0,health=3,gear=1,burst=0,pulse=0}
end
local function update(dt,hit)
    if hit.weather then s.rain=not s.rain end
    if hit.camera then s.view=(s.view+1)%3 end
    local input=axis("right")-axis("left")
    if s.stage==0 then
        s.walk=clamp(s.walk+dt*1.1*(input+axis("up")-axis("down")),-.9,1.3)
        if hit.interact then s.stage=1;ping(780);log("mission/boarding") end
        return
    elseif s.stage==1 then
        s.seq=s.seq+dt
        if s.seq>2 then s.stage=2;ping(168);save() end
        return
    end
    s.seq=s.seq+dt
    local goalSpeed=axis("up")*29
    if action("brake") or action("down") then goalSpeed=0 end
    s.speed=s.speed+(goalSpeed-s.speed)*min(1,dt*1.3)
    s.roll=s.roll+(input*32-s.roll)*min(1,dt*3)
    s.x=s.x+dt*s.roll*.32
    s.burst=max(0,s.burst-dt)
    s.pulse=s.pulse-dt
    if s.pulse<0 then sound(62+s.speed*1.65,.24,.28*volume);s.pulse=.17 end
    if s.stage==2 then
        s.z=s.z-s.speed*dt
        if s.z< -42 and s.speed>15 then s.stage=3;log("mission/flight") end
        if abs(s.x)>10 then finish(false) end
    elseif s.stage==3 then
        s.z=s.z-s.speed*dt
        local desired=clamp((-s.z-42)*.31,0,19)+axis("jump")*5-axis("down")*4
        s.pitch=clamp((desired-s.h)*1.8,-11,11)
        s.h=s.h+(desired-s.h)*dt*1.6
        if hit.interact and s.burst<=0 and s.points<3 and s.z< -123 and s.z> -300 then
            s.points=s.points+1;s.burst=.4;ping(620)
            log("mission/pulse")
        end
        if abs(s.x)>17 then s.health=s.health-1;s.x=0;ping(99) end
        if s.health<=0 then finish(false) end
        if s.z< -308 then
            if s.points==0 then finish(false);return end
            s.stage=4;s.seq=0;save()
        end
    elseif s.stage==4 then
        s.heading=min(math.pi,s.heading+dt*1.15)
        s.roll=29;s.z=-308-33*sin(s.heading)
        s.x=22*sin(s.heading)^2
        if s.heading==math.pi then s.stage=5;log("mission/approach") end
    else
        s.z=s.z+dt*s.speed
        local desired=clamp((-s.z-114)*.185,0,19)
        s.pitch=clamp(desired-s.h,-9,4)
        s.h=s.h+(desired-s.h)*dt*2
        if s.z> -111 and abs(s.x)>8 then finish(false);return end
        if s.h<.2 and s.z> -110 and s.speed<4 then
            write_value("training",true);write_value("points",s.points);finish(true)
        elseif s.z> -17 then finish(false) end
    end
    s.gear=clamp(s.gear+dt*(s.h>8 and -1 or 1),0,1)
end
local function render(t)
    local x,y,z=s.x,s.h+2.06,s.z
    local a=s.heading
    move(id("Airframe"),x,y,z)
    rotate(id("Airframe"),s.pitch,math.deg(a),-s.roll)
    local lift=state=="play" and (s.stage==0 and .7 or max(0,.7-s.seq)) or 0
    rotate(id("Canopy"),lift*26,0,0)
    grade("exposure",s.stage<2 and -.2 or -.38)
    if s.rain then weather(16,.55,0,.1,.72,.68) end
    if s.view==1 and s.stage>0 then visible(id("Canopy"),false) end
    for i=0,2 do visible(id("Gear"..i),s.gear>.12);rotate(id("Gear"..i),90*(1-s.gear),0,0) end
    for _,side in ipairs({-1,1}) do
        rotate(id("Flap"..side),0,111*side,s.pitch+side*s.roll*.42)
        move(id("Crew"..side),side*7,1+.06*sin(elapsed*3),1+sin(elapsed)*.4)
    end
    for i=1,3 do
        move(id("Drone"..i),sin(elapsed*1.1+i)*7,19+cos(i+elapsed)*2,-147-i*38)
        rotate(id("Drone"..i),0,0,22*sin(elapsed+i))
    end
    emitter(1,s.speed>16)
    if state=="menu" or state=="options" or state=="victory" then
        camera(12.2,5.6,-16,4.65,2.38,1.1,47)
    elseif s.stage==0 then
        camera(11*sin(s.walk),2.71,-11*cos(s.walk),0,2.16,-2,64)
    elseif s.stage==1 then camera(6-s.seq*1.95,4.6,-6.8,0,2.64,-3.3,59)
    elseif s.view==1 then
        local c=cos(a)
        local forward=sin(a)
        camera(x-3.68*forward,y+1.8,z-3.68*c,x-14*forward,y+1.25+s.pitch*.08,z-14*c,78)
    elseif s.view==2 then camera(x+14,y+3,z+5,x,y,z,52)
    else camera(x+sin(a)*17,y+5.4,z+cos(a)*17,x-8*sin(a),y+.3,z-8*cos(a),59) end
    if state=="play" then
        local tasks={"Walk around   /   E to board","Starting engines","Hold W   /   launch","Follow the markers","Returning to the coast","Hold W   /   approach"}
        local task=tasks[s.stage+1]
        if s.stage==3 and z< -123 then task="Pulse the drones   /   E     "..s.points end
        if s.stage==5 and z> -108 then task="Release W   /   hold S to stop" end
        hud(task,"A/D  Bank    C  View    T  Rain    Space  Lift    Speed   "..floor(s.speed*4).."       HP    "..s.health)
        if s.stage>=2 then
            center()
            if s.burst>0 then rect(474,410,332,4,.28,1,.95) end
            mint(568,462,21,"ALT   "..floor(s.h).."      "..(s.gear>.5 and "GEAR" or "AIR"))
        end
    end
end

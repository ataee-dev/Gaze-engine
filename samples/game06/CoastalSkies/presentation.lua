local function rig(t)
    local airborne=s.stage>=5 and s.stage<=9
    local cab=s.view==1 and s.stage>=2 and state~="victory"
    local boarding=s.stage==1 and ease(s.seq/2.18) or (s.stage>=2 and 1 or 0)
    local shake=cfg.shake*(.013*s.rpm+s.shake*.139+.041*s.heat+abs(s.roll)*.00041+(airborne and s.rain*.037 or 0))
    local j=shake*(sin(t*34.1)+.37*cos(t*73))
    pos("Airframe",s.x,2.02+s.h+j*.16,s.z)
    rot("Airframe",s.pitch,s.heading*180/pi,s.roll)
    local open=s.stage==0 and .83 or (s.stage==1 and .83*(1-ease((s.seq-1.98)/1.35)) or 0)
    rot("Canopy",open*32,0,0);show("Canopy",not cab)
    show("Pilot",boarding>0 and not cab)
    pos("Pilot",2.82*(1-boarding),1.36*boarding-.42*(1-boarding)+1.48*sin(boarding*pi),-3.60-1.38*(1-boarding))
    rot("Pilot",12*sin(pi*boarding),-90*(1-boarding),0)
    rot("Stick",-14-1.34*s.pitch,0,-s.roll*.54)
    rot("Throttle",33*s.gas-14,0,0)
    rot("Turbine",0,0,(s.rotor*180/pi)%360)
    color("Core glow",.21+s.rpm*4,.091+s.rpm*.59,.056+s.heat)
    show("Plume",not cfg.vfx and s.rpm>.15)
    size("Plume",.75+s.heat*.65,.69+s.rpm+4.37*s.heat+.08*sin(57*t),.75+s.heat*.65)
    pos("Plume",0,0,7.14+.42*s.rpm+1.86*s.heat)
    color("Plume",3.98,1.65+.41*sin(43*t),.18+.39*s.heat)
    show("Corona",false)
    local envelope=1.14+s.heat*.55+.073*sin(29*t)
    size("Corona",envelope,1.58*s.rpm+5.45*s.heat+.13*cos(31*t),envelope)
    pos("Corona",0,0,7.16+.74*s.rpm+2.56*s.heat)
    local pulse=1+max(0,cos(5*t))^36
    size("Tip-1",.12*pulse,.11*pulse,.49*pulse)
    size("Tip1",.12*pulse,.11*pulse,.49*pulse)
    for k=0,2 do
        rot("Gear"..k,(k==2 and -1 or 1)*96*(1-s.gear),0,0)
        show("Gear"..k,s.gear>.104)
        rot("Tire"..k,-s.tread,0,90);rot("Hub"..k,-s.tread,0,90)
        rot("Fairing"..k,0,0,38*(1-s.gear))
        rot("Panel"..k,0,0,(tool==2 and k==0) and -64 or 0)
    end
    for _,side in ipairs({-1,1}) do
        local k=tostring(side)
        rot("Control arm"..k,18+s.pitch*.4,0,s.roll*.33);show("Control arm"..k,boarding>.8)
        rot("Flap"..k,0,111*side,side*(s.flaps*26+s.roll*side*.43))
        rot("Rudder"..k,10,s.yaw*79,-20*side)
        rot("Brake"..k,-54*s.airbrake,0,0)
        local door=tool==4 and 1 or ease(min(s.bay*3,(1-s.bay)*5))
        rot("Bay"..k,0,0,side*door*78);pos("Bay"..k,side*(.72+.3*door),-.78-.39*door,-.48)
        pos("Crew"..k,side*(7.17+.66*ease(s.speed/6)),1+.04*sin(t*3+side),1+.24*sin(t*.71+side))
        rot("Crew"..k,0,side*78,5*sin(t*2))
        for _,b in ipairs({-1,1}) do
            rot("Arm"..k..b,57+27*sin(2.63*t+side+b),0,11*b)
        end
        for _,z in ipairs({-11,3,13}) do color("Alarm"..k..z,.58+3.9*max(0,sin(4*t))^3,.056,.014) end
    end
    local wind=.42+s.rain*.71+s.rpm*.38
    rot("Scanner",0,(t*36)%360,0)
    for i=0,6 do
        pos("Sock"..i,-17+i*.4,11-.08*i+.13*wind*sin(t*4-i*.6),-40+wind*.19*sin(t*5-i*.45))
    end
    for i=0,2 do color("Approach beacon"..i,.32+3.2*max(0,sin(6*t+i)),.11,.052) end
    for i=0,5 do pos("Cable"..i,7.68+.032*i*sin(t*1.37)*wind,8.9-i*.39,5) end
    for i=0,11 do
        local n="Dust"..i
        show(n,cfg.vfx and s.stage<=4)
        pos(n,7.65*sin(i*42+t*.076*wind),4+3*sin(i*37+t*.26),9*cos(i*143+t*.13))
    end
    for i,p in ipairs(checks) do
        local enabled=(i==s.ring and (s.stage==5 or s.stage==8))
        show("Ring"..i,enabled)
        if enabled then pos("Ring"..i,p[1],p[2]+2,p[3]);size("Ring"..i,15,15,15) end
    end
    for i=1,3 do
        local x,y,z=drone(i)
        show("Drone"..i,s.stage==6 and s["hp"..i]>0)
        pos("Drone"..i,x,y+2,z);rot("Drone"..i,4*sin(t+i),0,28*cos(.79*t+i))
        show("Arc shield"..i,i==s.enemy)
        color("Arc shield"..i,s.lock and .12 or 4,s.lock and 3 or .49,.25)
    end
    local r=s.travel>0 and 1-s.shot/s.travel or 0
    local function trail(name,u)
        pos(name,s.fireX+(s.hitX-s.fireX)*u,s.fireY+(s.hitY+2-s.fireY)*u+sin(pi*u)*(s.attack==3 and 3 or 0),s.fireZ+(s.hitZ-s.fireZ)*u)
    end
    show("Bolt",s.shot>0);trail("Bolt",r)
    for k=0,10 do
        local u=r-.019*k
        show("Trail"..k,cfg.vfx and s.shot>0 and u>0)
        if u>0 then trail("Trail"..k,u) end
    end
    show("Chaser",s.incoming>0)
    if s.incoming>0 then
        pos("Chaser",s.scan+4*sin(t*2),s.h+5+2*sin(t*4),s.z-6-52*s.incoming)
    end
    local a=1-s.boom
    show("Burst",s.boom>0);pos("Burst",s.bx,s.by+2,s.bz)
    size("Burst",1+a*17,1+a*17,1+a*17)
    for k=0,20 do
        local n="Shard"..k
        show(n,s.boom>0 and cfg.vfx)
        if s.boom>0 then
            local rad=(2+k%8)*a*2
            pos(n,s.bx+cos(k*13)*rad+s.rain*a,s.by+2+sin(k*3)*rad-4*a*a,s.bz+sin(k*19)*rad*.7)
            rot(n,k*75*a,k*27,0);color(n,4*s.boom,1.92*s.boom*s.boom,.09)
        end
    end
    emitter(1,cfg.vfx and s.rpm>.15)
    fx_power(1,.12+.46*s.rpm+1.23*s.heat)
    emitter(2,cfg.vfx and s.heat>.24)
    emitter(3,cfg.vfx and s.skim);emitter(4,cfg.vfx and s.h==0 and s.speed>7)
    emitter(5,cfg.vfx and s.health<59)
    emitter(6,cfg.vfx and s.boom>.19,s.bx,s.by+2,s.bz)
    emitter(7,cfg.vfx and s.stage<=3)
    return j
end
local function view(t,j)
    local low=cfg.performance or cfg.quality==0
    local hi=not low and cfg.quality>=2
    local menu=state=="menu" or state=="options" and prior=="menu"
    local q=cfg.performance and 0 or cfg.quality
    quality(q)
    weather(s.hour,s.rain*.69,0,s.rain*.005,s.rain,.49+.43*s.rain)
    view_options(cfg.water,10+s.rain*13,.66+.32*s.rain,cfg.cloud and not low,cfg.fog and not low,
        cfg.reflect and not low,cfg.shadow and hi,cfg.vfx and s.rain>.03,cfg.blur and hi and s.stage>=5,cfg.detail and (hi and .67 or 1.65) or 5.5)
    grade("bloom",.92+s.heat*.63)
    grade("warmth",.053-.11*s.rain)
    local dusk=1-ease((min(abs(s.hour-12),12)-5.1)/2.1)
    grade("exposure",(s.stage<5 and -.045 or -.19)+(1-dusk)*(s.stage>=5 and 2.38 or .91)+s.flash*5.3+s.boom*.33)
    grade("blur",0)
    local x,y,z=s.x,2.02+s.h,s.z
    local a=s.heading
    local u,v=sin(a),cos(a)
    if menu then
        local dolly=.5-.5*cos(t*.29)
        camera(11.94-4.9*dolly,4.87-2.4*dolly,-12.84+2.6*dolly,2.16-dolly,2.08,1.43-3*dolly,48+6*dolly)
    elseif state=="gallery" then
        camera(12.62*sin(s.orbit),4.61+1.4*cos(s.orbit*.74),-12.62*cos(s.orbit),0,2.07,0,57)
    elseif state=="victory" or state=="retry" then
        camera(x+12.25,y+4.7,z+14,x-3.5,y,z+3.4,47)
    elseif s.stage==0 and tool>0 then
        local shots={{2.2,3.97,-6.3,0,3.12,-3.41},{4.4,2.08,-5.22,1.46,2.2,-2.4},{2.62,2.34,10.24,0,2,6.48},{-3.1,.74,-2.48,-.36,1.19,-.51}}
        local p=shots[tool]
        camera(p[1],p[2],p[3],p[4],p[5],p[6],55)
    elseif s.stage==0 then
        camera(s.wx,1.82+.034*sin(s.walk),s.wz,s.wx+sin(s.look)*6,1.86+s.tilt*6,s.wz-cos(s.look)*6,68)
    elseif s.stage==1 then
        local d=ease(s.seq/3.35)
        camera(6.51-4.16*d,3.3+1.59*d,-6.9+2*d,0,3.07,-3.31,52)
    elseif s.stage<=3 or s.view==1 then
        camera(x-3.76*u+j,y+1.68+j,z-3.76*v,x-16*u,y+1.11+.16*s.pitch,z-16*v,80)
    elseif s.view==2 then
        local angle=a+1.19+.57*sin(t*.36)
        camera(x+sin(angle)*14.8,y+4+j,z+cos(angle)*14.8,x,y,z,53)
    else
        local back=s.z> -10 and 13.5 or 21.8
        camera(x+u*back+j,y+6.7+j,z+v*back,x-u*13,y-.78+s.pitch*.035,z-v*13,47+s.heat*8)
    end
end

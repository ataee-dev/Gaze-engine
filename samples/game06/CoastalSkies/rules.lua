-- Walkable workshop, fictional assisted flight and a moving-target arcade course.
local checks={{0,24,-254},{-20,37,-411},{13,27,-574},{0,6,-346}}
local stops={{3.25,-4.71,"Cockpit","کابین"},{3.15,-1.4,"Intake","ورودی هوا"},{0,9.35,"Turbine","توربین"},{-3.28,-.7,"Bay doors","دریچه‌ها"}}
local function hangar(dt,hit)
    if tool>0 then
        if hit.cancel or hit.interact or hit.scan then tool=0 end
        return
    end
    local x,y=steer()
    s.look=s.look+dt*(axisPair("navRight","navLeft")*1.7+axisPair("mouseR","mouseL")*(action("aim") and 2 or 0))
    s.tilt=clamp(s.tilt+y*dt*.7,-.65,.75)
    local u,v=axisPair("right","left"),axisPair("up","down")
    local stride=(action("boost") and 6 or 3.6)*dt/max(1,dist(u,v))
    local a,b=sin(s.look),cos(s.look)
    local function clear(i,k)
        return not ((abs(i)<2.4 and k> -8.35 and k<7.55) or
            (abs(i)<6.39 and k> -3.5+abs(i)*.73 and k<3.73) or
            (abs(i)<4.8 and k>4 and k<7.53) or
            (abs(i)>8.13 and k> -12.6 and k<6) or (k>7 and abs(i)>7.9) or
            (abs(abs(i)-7)<.6 and abs(k-1)<1.1))
    end
    local i,k=clamp(s.wx+(u*b+v*a)*stride,-13.45,13.45),clamp(s.wz+(u*a-v*b)*stride,-12.69,14.6)
    if clear(i,s.wz) then s.wx=i end
    if clear(s.wx,k) then s.wz=k end
    s.walk=s.walk+dist(u,v)*dt*9
    station=0
    for j,p in ipairs(stops) do
        if dist(p[1]-s.wx,p[2]-s.wz)<2.45 then station=j end
    end
    if hit.scan and station>0 then tool=station;s.inspection=s.inspection | (1<<(station-1));fx(670,.17,.44)
    elseif hit.interact then
        if station==1 then stage(1);fx(276,.7,.51)
        elseif station>0 then tool=station;s.inspection=s.inspection | (1<<(station-1))
        else msg(tr("Find the cyan cockpit marker","به نشان فیروزه‌ای کابین بروید")) end
    end
end
local function damage(n)
    if s.training then n=n*.35 end
    s.health=max(0,s.health-n);s.shake=1;s.warning=1
    fx(66,.4,.95)
    if s.health<=0 then finish(false,tr("Airframe damaged","آسیب شدید")) end
end
local function drone(i)
    local a=s.flight*(.49+i*.071)+i*2
    local evade=(3-s["hp"..i])*.9
    return (i-2)*12+sin(a)*(8+evade),25+sin(a*1.26)*5+cos(a*2)*evade,-772-i*41+cos(a)*19
end
local function challenge(dt,hit)
    local e=s.enemy
    if e>3 then return end
    local x,y,z=drone(e)
    local can=s.z-z<325 and abs(s.x-x)<62 and abs(s.h-y)<42 and s.z>z
    if hit.lock and can then s.lock=not s.lock;fx(945,.15,.44) end
    if not can then s.lock=false end
    s.focus=clamp(s.focus+(s.lock and 1.7 or -4)*dt,0,1)
    local locked=s.focus>=.999
    if s.shot<=0 and s.gun<=0 and can then
        local rocket=hit.missile and locked and s.rockets>0
        if rocket or (action("attack") and s.charge>0) then
            s.attack=rocket and 3 or 1
            if rocket then s.rockets=s.rockets-1;s.bay=1;fx(111,.37,.78)
            else s.charge=s.charge-1;fx(126,.125,.56) end
            s.shake=.25;s.gun=rocket and .74 or .18;s.travel=rocket and .58 or .123;s.shot=s.travel
            s.fireX,s.fireY,s.fireZ=s.x,s.h+1,s.z-5
            s.hit=locked or (abs(x-s.x)<7 and abs(y-s.h)<8)
            s.hitX,s.hitY,s.hitZ=x,y,z
            if not s.hit then s.hitX=s.x;s.hitY=s.h+1 end
        elseif hit.missile then msg(tr("Lock first with L","ابتدا قفل کنید")) end
    end
    if s.shot>0 then
        s.shot=max(0,s.shot-dt)
        if s.hit then s.hitX,s.hitY,s.hitZ=x,y,z end
        if s.shot==0 and s.hit then
            local key="hp"..e
            s[key]=max(0,s[key]-s.attack);s.score=s.score+30
            s.bx,s.by,s.bz=x,y,z;s.boom=.32
            if s[key]==0 then
                s.boom=1;s.points=s.points+1;s.score=s.score+220;s.enemy=e+1;s.lock=false;s.focus=0
                fx(84,.74,.93);log("drone/cleared "..s.points)
            else fx(370,.13,.54) end
        end
    end
    if s.charge==0 and s.rockets==0 and s.shot<=0 and s.enemy<4 then finish(false,tr("Magazine empty","مهمات تمام شد"));return end
    s.cool=s.cool-dt
    if s.cool<=0 and s.incoming<=0 then
        s.incoming=3.1;s.cool=8.1;s.scan=s.x;fx(790,.39,.45);log("arcade/warning")
    end
    if s.incoming>0 then
        s.incoming=max(0,s.incoming-dt)
        if s.incoming==0 then
            if s.shield<=0 and abs(s.x-s.scan)<8 then damage(29) else s.score=s.score+75;msg(tr("Threat cleared","خطر رفع شد")) end
        end
    end
end
local function update(dt,hit)
    hotkeys(hit)
    s.seq=s.seq+dt;s.flight=s.flight+dt
    for _,k in ipairs({"shield","wrap","warning","gun","bay","touch","shake","flash"}) do s[k]=max(0,s[k]-dt) end
    s.boom=max(0,s.boom-dt*1.28)
    s.hour=(s.hour+dt*.008)%24
    s.rain=damp(s.rain,s.weather==0 and 0 or (s.weather==1 and .47 or .89),1.35,dt)
    if s.weather==2 and s.flight%8.73<dt then s.flash=.19;fx(39,1.1,.94) end
    if s.stage==0 then hangar(dt,hit);return end
    if s.stage==1 then
        if s.seq>3.35 then stage(2);save(false) end
        return
    end
    if s.stage==2 then
        if hit.engine or hit.interact then stage(3);fx(213,.85,.52) end
        return
    end
    if s.stage==3 then
        s.rpm=ease(s.seq/3.2)*.52
        if s.seq>3.2 then stage(4);save(false) end
        return
    end
    if s.stage==4 and hit.engine and s.speed<.1 then s.brake=true;s.rpm=0;stage(2);return end
    if hit.brake and s.stage==4 then s.brake=not s.brake;fx(114,.25,.54) end
    if hit.flaps then s.wing=not s.wing;fx(135,.62,.42) end
    if hit.gear and s.h>1 then s.wheels=not s.wheels;fx(96,.78,.53) end
    if hit.cover and s.wrap==0 then s.shield=3.4;s.wrap=6;fx(1220,.22,.33) end
    local x,y=steer()
    local throttle=axis("up")-axis("down")
    local boost=action("boost") and s.stage>4 and s.stage<8 and s.fuel>8
    s.boost=boost
    s.heat=damp(s.heat,boost and 1 or 0,4,dt)
    s.airbrake=damp(s.airbrake,(s.stage>4 and action("airbrake")) and 1 or 0,4,dt)
    s.flaps=damp(s.flaps,s.wing and 1 or 0,3,dt)
    s.gear=damp(s.gear,s.wheels and 1 or 0,2.64,dt)
    s.gas=clamp(s.gas+throttle*dt*.55,0,1)
    if s.brake then s.gas=0 end
    local desired=s.gas*28+16*s.heat
    if s.stage==4 then desired=min(26,desired) end
    if s.stage>=5 and s.stage<=8 then desired=max(10,desired) end
    if s.stage==6 then desired=min(desired,max(0,(s.z+747)*.21)) end
    if s.stage==7 then desired=24 end
    if s.stage==9 and s.h>0 then desired=max(11,min(desired,23)) end
    if s.stage==10 then desired=0 end
    local decel=(s.brake or action("airbrake") or throttle<0) and 13 or 4.5
    s.speed=clamp(desired*(1-.68*s.airbrake),s.speed-dt*decel,s.speed+dt*6.8)
    s.speed=max(0,s.speed)
    s.rpm=damp(s.rpm,.49+.45*clamp(s.speed/30,0,1)+.06*s.heat,1.4,dt)
    s.tread=(s.tread+s.speed*dt*125)%360
    s.fuel=max(0,s.fuel-dt*(.13+.29*s.gas+.62*s.heat))
    if s.fuel==0 then finish(false,tr("Fuel depleted","سوخت تمام شد"));return end
    if s.stage==4 then
        s.z=s.z-dt*s.speed;s.x=s.x+x*dt*s.speed*.18
        if abs(s.x)>8.2 or s.z< -160 then finish(false,tr("Runway exceeded","خروج از باند"));return end
        if s.speed>19 and s.flaps>.65 and (s.assist or y>.1) then stage(5);s.vy=5;fx(350,.31,.25) end
        return
    end
    if s.stage==10 then
        s.z=s.z+s.speed*dt
        if s.z> -16 then finish(false,tr("Runway exceeded","خروج از باند"))
        elseif s.speed<.26 then s.speed=0;s.rpm=.14;s.brake=true;finish(true) end
        return
    end
    if s.stage==7 then
        local a=ease(s.seq/5.6)
        s.heading=pi*a;s.roll=41*sin(pi*a);s.z=s.bz-49*sin(a*pi);s.x=s.bx*(1-a)+39*sin(a*pi)^2
        s.h=damp(s.h,24,.74,dt)
        if a>=1 then s.heading=pi;s.yaw=0;s.ring=4;s.gas=.79;stage(8);save(false) end
        return
    end
    local outbound=s.stage<7
    local sign=outbound and 1 or -1
    local goal=checks[s.ring]
    local tx,ty=0,26
    if s.stage==5 and goal then tx,ty=goal[1],goal[2]
    elseif s.stage==6 then tx,ty=0,24
    elseif s.stage==8 then ty=clamp((-s.z-343)*.09+3,2.1,24)
    elseif s.stage==9 then ty=max(-2.5,(-s.z-126)*.068) end
    if s.assist then
        s.trim=clamp(s.trim+dt*y*12,-16,28)
        if abs(y)<.03 then s.trim=damp(s.trim,0,.54,dt) end
        s.vy=damp(s.vy,clamp((ty+s.trim-s.h)*1.1,-8,9),2.8,dt)
    else s.vy=damp(s.vy,y*14,2.4,dt) end
    s.vz=damp(s.vz,(s.assist and clamp((tx-s.x)*.71,-12,12) or 0)+x*sign*17,2.28,dt)
    s.x=s.x+dt*s.vz
    s.roll=damp(s.roll,-x*43-sign*s.vz*.72,3.2,dt)
    s.yaw=damp(s.yaw,-sign*s.vz*.018,2.6,dt)
    s.heading=(outbound and 0 or pi)+s.yaw
    s.pitch=damp(s.pitch,s.vy*1.3,2.45,dt)
    s.h=s.h+s.vy*dt;s.z=s.z-sign*dt*s.speed*cos(s.yaw)
    s.skim=s.h<5 and s.z< -180
    if abs(s.x)>108 or s.h>126 then finish(false,tr("Left the valley","خروج از دره"));return end
    if s.h<=0 then
        if s.stage~=9 or s.z< -162 or s.z> -38 or abs(s.x)>8 or s.gear<.91 or s.flaps<.75 or s.speed>21 or abs(s.roll)>12 or s.vy< -4 then
            finish(false,tr("Unsafe contact","برخورد نامناسب"));return
        end
        s.h=0;s.vy=0;s.roll=0;s.pitch=0;s.heading=pi;s.touch=1;s.shake=.62
        fx(77,.53,.81);stage(10);return
    end
    if s.stage==5 and goal and s.z<=goal[3] then
        if dist(s.x-tx,s.h-ty)<16 then s.score=s.score+100;fx(621,.27,.54)
        else s.missed=s.missed+1;damage(12) end
        s.ring=s.ring+1
        if s.ring==4 then
            if s.training then s.bx,s.bz=s.x,s.z;stage(7)
            else stage(6) end
            save(false)
        end
    elseif s.stage==6 then
        challenge(dt,hit)
        if s.enemy==4 and s.boom<=0 then
            s.incoming=0;s.bx,s.bz=s.x,s.z;stage(7);save(false)
        end
    elseif s.stage==8 and s.z> -326 then
        if s.h<9 then s.score=s.score+150 end
        s.ring=5;stage(9);save(false)
    elseif s.stage==9 and s.z> -31 then finish(false,tr("Missed approach","فرود از دست رفت")) end
end

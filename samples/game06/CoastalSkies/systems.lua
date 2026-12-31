-- Gaze: Coastal Skies. All distances, speeds and actions are fictional game units.
local min,max,floor,abs,sin,cos,sqrt,pi=math.min,math.max,math.floor,math.abs,math.sin,math.cos,math.sqrt,math.pi
local fmt=string.format
local function clamp(x,a,b) return max(a,min(b,x)) end
local function ease(x) x=clamp(x,0,1);return x*x*(3-2*x) end
local function damp(x,y,rate,dt) return x+(y-x)*(1-math.exp(-dt*rate)) end
local function dist(x,z) return sqrt(x*x+z*z) end
local ids={}
local function obj(n)
    if not ids[n] then ids[n]=assert(find_actor(n),n) end
    return ids[n]
end
local function show(n,v) visible(obj(n),v) end
local function pos(n,...) move(obj(n),...) end
local function rot(n,...) rotate(obj(n),...) end
local function size(n,...) scale(obj(n),...) end
local function color(n,...) tint(obj(n),...) end
local state,prior,cursor,elapsed,s,cfg,last,toast,notice,reason,tool,station
local saved=read_value
local prefs={quality=1,volume=.6,sense=1,shake=.5,fa=false,water=true,cloud=true,fog=true,shadow=true,reflect=true,vfx=true,detail=true,blur=false,view=0,performance=false}
local function tr(en,fa) return cfg.fa and fa or en end
local function msg(t,life) toast=t;notice=life or 2 end
local function fx(f,d,g,x,y,z)
    if x then sound(f,d,g*cfg.volume,x,y,z) else sound(f,d,g*cfg.volume) end
end
local function change(st)
    state=st;cursor=1;log("state/"..st)
end
local function initial(training)
    return {training=training,stage=0,clock=0,seq=0,wx=4.2,wz=-6.2,look=-2.04,tilt=.09,walk=0,inspection=0,
        x=0,z=0,h=0,speed=0,gas=0,rpm=0,roll=0,pitch=0,heading=0,yaw=0,vz=0,vy=0,trim=0,rudder=0,
        view=cfg.view,orbit=0,gear=1,wheels=true,flaps=0,wing=false,brake=true,assist=true,heat=0,boost=false,rotor=0,
        hour=16.55,weather=0,rain=0,flash=0,shake=0,scan=0,shield=0,wrap=0,bay=0,door=0,tread=0,
        health=100,fuel=100,charge=96,rockets=5,points=0,score=0,ring=1,stable=false,airbrake=0,gun=0,
        lock=false,focus=0,enemy=1,hp1=3,hp2=3,hp3=3,incoming=0,cool=4.3,hit=false,boom=0,
        bx=0,by=0,bz=0,shot=0,travel=0,fireX=0,fireY=0,fireZ=0,hitX=0,hitY=0,hitZ=0,attack=0,
        flight=0,warning=0,turb=0,alarm=0,skim=false,touch=0,missed=0,elapsed=0}
end
local function savePrefs()
    for k,v in pairs(cfg) do write_value("cs."..k,v) end
    return save_game()
end
local function save(done)
    s.elapsed=elapsed
    for k,v in pairs(s) do write_value("game."..k,v) end
    write_value("ready",true);write_value("cs_version",2);write_value("elapsed",elapsed)
    write_value("quality",cfg.quality);write_value("volume",cfg.volume);write_value("completed",done==true)
    if not savePrefs() then msg(tr("Session only","ذخیره در حافظه")) end
end
local function reset(training)
    elapsed=0;s=initial(training);tool=0;station=0;notice=0;reason="";change("play");fx(480,.18,.26)
end
local function loadGame()
    if saved("cs_version")~=2 then msg(tr("No flight recorded","ذخیره‌ای وجود ندارد"));return end
    s=initial(false)
    for k,v in pairs(s) do
        local q=saved("game."..k)
        if type(q)==type(v) then s[k]=q end
    end
    elapsed=s.elapsed;tool=0;station=0;notice=0;reason=""
    change(saved("completed") and "victory" or "play")
end
local function finish(win,why)
    if state~="play" then return end
    reason=why or ""
    if win then
        s.score=s.score+floor(s.health*2+s.fuel)+250
        write_value("training",true);write_value("points",s.points)
        write_value("record",max(s.score,saved("record") or 0))
        write_value("wins",(saved("wins") or 0)+1)
        write_value("best",min(elapsed,saved("best") or 99999))
        save(true);fx(680,.48,.43)
    else fx(68,.65,.66) end
    change(win and "victory" or "retry")
end
local function stage(n)
    s.stage=n;s.seq=0;log(fmt("phase/%d  time %.2f  x %.1f  h %.1f  z %.1f",n,elapsed,s.x,s.h,s.z))
end
local function axisPair(a,b)
    return (axis(a)-axis(b))*cfg.sense
end
local function steer()
    local x,y=axisPair("right","left"),axisPair("lift","dive")
    if action("aim") then x=x+axisPair("mouseR","mouseL");y=y+axisPair("mouseU","mouseD") end
    return clamp(x,-1,1),clamp(y,-1,1)
end
local actions={"accept","interact","pause","engine","lock","missile","camera","flaps","cover","brake","gear","load","reset","save","weather","settings","language","clock","assist","up","down","navLeft","navRight","cancel","menu","quality","volume","bind","scan"}
local function input()
    local hit={}
    for _,name in ipairs(actions) do
        local held=action(name)
        hit[name]=held and not last[name]
        last[name]=held
    end
    return hit
end
local function hotkeys(hit)
    if hit.weather then s.weather=(s.weather+1)%3;msg(({tr("Clear","صاف"),tr("Rain","باران"),tr("Storm","طوفان")})[s.weather+1]) end
    if hit.clock then s.clock=(s.clock+1)%4;s.hour=({16.55,18.18,23.2,6.72})[s.clock+1] end
    if hit.camera and s.stage>0 then s.view=(s.view+1)%3 end
    if hit.assist then s.assist=not s.assist;msg(s.assist and tr("Flight assist on","کمک پرواز روشن") or tr("Manual flight","پرواز دستی")) end
end
local function audio(t)
    local inside=s.stage==2 or s.stage==3 or (s.view==1 and s.stage>=4 and state~="menu")
    local hangar=s.stage<=1 or s.z> -12
    local room=hangar and .88 or (s.z< -250 and .49 or .12)
    local volume=cfg.volume*(state=="play" and 1 or .35)
    local rpm,flow=s.rpm,min(1,s.speed/32)
    local occlude=inside and .41 or 1
    local function layer(n,f,g,noise,cut,pan,echo)
        audio_layer(n,f,g*volume,noise,cut*occlude,pan,echo or room)
    end
    layer(1,36+64*rpm,.32*rpm,.53,350,0)
    layer(2,209+866*rpm,.084*rpm+.018,.27,2450,-.08)
    layer(3,107+264*rpm,.34*rpm+.53*s.heat,.98,660+1750*s.heat,.12)
    layer(4,212,.046+flow*(.44+.09*clamp(s.h/55,0,1))+.055*s.rain,.994,830+2030*flow,-.17+clamp(s.roll/93,-.5,.5))
    layer(5,90,.39*s.rain,1,12500,.28)
    local motor=hangar and .12/(1+.024*((s.wx+9)^2+(s.wz+7)^2)) or 0
    local blocked=hangar and s.wx>2
    layer(6,83,motor*(blocked and .41 or 1),.54,blocked and 170 or 1700,clamp((-9-s.wx)/17,-1,1))
    layer(7,68,.82*s.boom+s.gun*.23+s.touch*.44,.86,2600,clamp((s.bx-s.x)*.024,-.83,.83)*s.boom)
    layer(8,57,(s.h<=.05 and flow*.44 or 0)+s.shake*.19,.94,570,0)
end

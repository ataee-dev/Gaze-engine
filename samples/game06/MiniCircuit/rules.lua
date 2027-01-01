local subtitle="Three laps. Stay between the curbs."
local function initial() return {speed=0,angle=0,offset=0,slip=0,gate=1,hood=false,engine=0,lap=0,travel=0,roll=0,lag=0} end
local function update(dt,hit)
    if hit.camera then s.hood=not s.hood end
    local gas=axis("up");local brake=axis("down")
    local speedLimit=clamp(read_value("top_speed") or 13,4,35)
    s.speed=clamp(s.speed+dt*(6.9*gas-1.6-10*brake-(action("brake") and 15 or 0)),0,speedLimit)
    local steer=axis("right")-axis("left")
    s.slip=s.slip+(steer*5-s.slip)*min(1,dt*4)
    s.offset=s.offset+s.slip*dt*s.speed/speedLimit
    if abs(s.offset)>3.4 then s.speed=s.speed*.65;s.offset=clamp(s.offset,-3.39,3.39);s.slip=-s.slip*.5;ping(135) end
    s.travel=s.travel+dt*s.speed
    s.roll=s.roll+(s.slip*.82-s.roll)*(1-math.exp(-7*dt))
    s.lag=s.lag+(s.slip*.026-s.lag)*(1-math.exp(-4.3*dt))
    s.angle=s.angle+s.speed*dt/(25+s.offset)
    if s.angle>=s.gate*math.pi/2 then
        s.gate=s.gate+1;ping(640)
        if s.gate%4==1 then
            s.lap=elapsed-s.lap
            log("lap/"..s.lap)
            s.lap=elapsed
            if s.gate==13 then finish(true) else save() end
        end
    end
    s.engine=s.engine+dt
    if s.speed>.1 and s.engine>.1 then s.engine=0;sound(64+s.speed*4,.135,.32*volume) end
end
local function render(t)
    local a=s.angle;local rad=25+s.offset
    local x,z=cos(a)*rad,-sin(a)*rad
    local verge=clamp((abs(s.offset)-2.15)*1.5,0,1)
    local bounce=sin(s.travel*2.15)*(.012+.048*verge)*min(s.speed*.16,1)
    move(id("Car"),x,.7+bounce,z)
    rotate(id("Car"),0,math.deg(a)-s.slip*2,s.roll)
    for _,k in ipairs({"-1","1"}) do
        for _,n in ipairs({"-1","1"}) do
            local wheel=id("Wheel"..k..n)
            local side=k=="-1" and -1 or 1
            local axle=n=="-1" and -1 or 1
            local travel=side*.89*sin(math.rad(s.roll))+bounce
            move(wheel,side*.89,-.24-travel,axle*1.12)
            -- The tire mesh revolves about local Y. Transform the spin before canting it.
            rotate(wheel,-math.deg(s.travel/.365),axle<0 and -s.slip*3 or 0,90-s.roll)
        end
    end
    emitter(1,s.speed>2 and verge>.02)
    fx_power(1,.49*verge*min(1,s.speed/8))
    if state=="menu" or state=="options" then camera(20,2.3,-4.5,26.6,.68,0,49)
    elseif s.hood then camera(x-sin(a),1.57,z-cos(a),x-8*sin(a),1.32,z-8*cos(a),68)
    else camera(x+6*sin(a-s.lag),3.7+bounce*.2,z+6*cos(a-s.lag),x-4*sin(a),.62,z-4*cos(a),58) end
    hud(string.format("Lap %d / 3       Gates %d / 12      %02d km/h",min(3,1+floor((s.gate-1)/4)),s.gate-1,s.speed*3.6//1),"W / S    Speed      A / D    Lane assist      Shift    Brake      C    Camera")
end

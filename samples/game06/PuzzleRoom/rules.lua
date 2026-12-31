local subtitle="Restore power to the maintenance lab."
local function initial() return {x=0,z=8,yaw=0,room=1,hold=false,placed=false,open=false,timer=0} end
local function update(dt,hit)
    local gate=s.room==1 and -4 or -18
    local x,z=s.x,s.z
    s.yaw=s.yaw+dt*1.9*(axis("turnRight")-axis("turnLeft"))
    local u,v=axis("right")-axis("left"),axis("up")-axis("down")
    local speed=dt*4.5/max(1,math.sqrt(u*u+v*v))
    s.x=clamp(x+(u*cos(s.yaw)+v*sin(s.yaw))*speed,-5,5)
    s.z=clamp(z+(u*sin(s.yaw)-v*cos(s.yaw))*speed,gate-1,gate+13)
    if s.x< -3 and s.z<gate+7 and s.z>gate+2 then s.x=x;s.z=z end
    if not s.open or abs(s.x)>1.1 then s.z=max(gate+.8,s.z) end
    if hit.interact then
        if not s.placed and not s.hold and distance(x,z,0,gate+9)<2.2 then
            s.hold=true;ping(480)
        elseif s.hold and distance(x,z,0,gate+4)<2 then
            s.hold=false;s.placed=true;ping(560,0,1,gate+4)
        elseif s.placed and distance(x,z,1.85,gate+1)<2.45 then
            s.open=true;s.timer=6;ping(785,1.85,1,gate+1)
        end
    end
    if s.open then
        s.timer=s.timer-dt
        if s.room==2 and s.timer<=0 then s.open=false end
        if s.z<gate-.15 then
            if s.room==2 then finish(true)
            else s=initial();s.room=2;s.z=-5.4;save();log("scene/RoomB") end
        end
    end
end
local function render(t)
    local r=floor(s.room)
    signal("lock",r-1+(s.open and 1 or 0))
    local gate=r==1 and -4 or -18
    if r==2 then move(id("Cube1"),0,.6,0) end
    local target=id("Cube"..r)
    if s.hold then move(target,s.x+1.24*sin(s.yaw)+.45,1,s.z-1.24*cos(s.yaw))
    elseif s.placed then move(target,0,.61,gate+4) end
    if s.open then tint(id("Switch"..r),.2,2,.4) end
    if state=="menu" or state=="options" or state=="victory" then camera(-4,3.5,9,1,.6,2,54)
    else
        camera(s.x,1.65,s.z,s.x+sin(s.yaw),1.43,s.z-cos(s.yaw),69)
        center()
        local task=s.open and ("Cross the door"..(r==2 and string.format("   %.1fs",s.timer) or "")) or s.placed and "Use the red switch" or s.hold and "Place on the gold plate" or "Pick up the orange crate"
        hud("Room "..r.."    /    "..task,"WASD    Move       Arrows    Turn       E / Click    Interact")
    end
end

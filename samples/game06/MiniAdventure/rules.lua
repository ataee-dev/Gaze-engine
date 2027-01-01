local subtitle="Three shards. One sleeping beacon."
local function initial() return {x=0,z=9,y=0,vy=0,count=0,unlocked=false,walk=0,heading=0,pace=0} end
local function update(dt,hit)
    local u,v=axis("right")-axis("left"),axis("up")-axis("down")
    local speed=dt*4/max(1,math.sqrt(u*u+v*v))
    local x,z=s.x+speed*u,min(11,s.z-speed*v)
    if abs(x)>9 or z< -20 then finish(false);return end
    if z< -10 and s.z>=-10 and (not s.unlocked or abs(x)>1.2) then z=-10 end
    if abs(x)<3 or s.y>1 or abs(z%3.5-2)<.9 or abs(x)<abs(s.x) then s.x=x end
    s.z=z
    local moving=u~=0 or v~=0
    s.pace=s.pace+((moving and 1 or 0)-s.pace)*(1-math.exp(-dt*12))
    if moving then s.walk=s.walk+dt*2.6;s.heading=math.deg(math.atan(u,-v)) end
    if hit.jump and s.y<=0 then s.vy=6 end
    s.vy=s.vy-16*dt;s.y=max(0,s.y+dt*s.vy)
    if s.count<3 and distance(s.x,z,0,5-s.count*5)<1.15 then
        s.count=s.count+1;ping(720);save()
    end
    if hit.interact and s.count==3 and distance(s.x,z,1,-8)<2.1 then
        s.unlocked=true;ping(510);save()
    end
    if s.unlocked and distance(s.x,z,0,-17)<1.4 then finish(true) end
end
local function render(t)
    local y=s.y+clamp(floor(-s.z-11.5),0,3)*.2
    move(id("Scout"),s.x,.84+y,s.z)
    rotate(id("Scout"),0,s.heading,0)
    local airborne=s.y>.01
    move(id("Ranger"),s.x,y-.064,s.z)
    rotate(id("Ranger"),0,s.heading,0)
    clip_time(2,s.walk)
    pose_layer(2,airborne and 4 or 3,airborne and .65 or s.pace)
    for i=1,2 do
        local phase=(s.walk+(i-1)*.5)%1
        local t=clamp((phase-.4)/.6,0,1)
        local stride=(.2-phase+t*t*(3-2*t))*1.54*s.pace
        local foot=.17+.19*sin(math.pi*t)*s.pace
        ik_goal(2,i,i==1 and -.112 or .112,foot,stride,airborne and 0 or 1)
    end
    for _,side in ipairs({-1,1}) do rotate(id("ScoutFoot"..side),side*29*sin(s.walk),0,0) end
    move(id("Keeper"),1.15+sin(elapsed*1.6)*.65,.85+.05*cos(elapsed*6),-8)
    for i=1,3 do
        local shard=id("Shard"..i)
        visible(shard,i>s.count)
        rotate(shard,0,elapsed*80,14)
    end
    move(id("Gate"),0,s.unlocked and -2 or 1,-11)
    if state=="menu" or state=="options" or state=="victory" then camera(4.6*cos(t*.23),3.36,9+4.6*sin(t*.23),0,1.03,8.7,48)
    else
        camera(s.x,4.2+y,s.z+5.9,s.x,.82+y,s.z-2.6,56)
        local goal=s.count<3 and ("Collect shards     "..s.count.." / 3") or s.unlocked and "Reach the beacon" or "Talk to the blue keeper"
        hud(goal,"WASD    Walk       Space    Jump        E    Talk")
    end
end

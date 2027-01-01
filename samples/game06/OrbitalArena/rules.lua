local subtitle="Collect nine cores and escape the swarm."
local function initial() return {x=0,z=9,wave=1,count=0,shield=0,health=4,inv=0,age=0,burst=0,score=0} end
local function foe(i)
    local a=s.age*(.56+.1*i)+i*2.5
    return (3.4+.55*i)*cos(a),1+(5+i*.38)*sin(a)
end
local function orb(i)
    return 0,s.wave==2 and (-6+5*(i-1)) or 6-5*(i-1)
end
local function update(dt,hit)
    s.age=s.age+dt;s.shield=max(0,s.shield-dt);s.inv=max(0,s.inv-dt);s.burst=max(0,s.burst-dt)
    if hit.interact and s.shield==0 then s.shield=4;s.burst=.6;ping(820) end
    s.x=clamp(s.x+6*dt*(axis("right")-axis("left")),-11.6,11.6)
    s.z=clamp(s.z+6*dt*(axis("down")-axis("up")),-11.6,11.6)
    for i=1,2*s.wave do
        local x,z=foe(i)
        if distance(s.x,s.z,x,z)<1.17 and s.shield<2 and s.inv<=0 then
            s.health=s.health-1;s.inv=1.6;ping(92)
            if s.health<=0 then finish(false);return end
        end
    end
    if s.count<3 then
        local x,z=orb(s.count+1)
        if distance(s.x,s.z,x,z)<1.3 then
            s.score=s.score+100;s.count=s.count+1;s.burst=.6;ping(665)
            if s.count==3 and s.wave<3 then
                s.wave=s.wave+1;s.count=0;s.health=min(4,s.health+1)
                log("wave/"..s.wave);save()
            end
        end
    elseif distance(s.x,s.z,0,-10.65)<1.8 then
        write_value("record",max(read_value("record") or 0,s.score));finish(true)
    end
end
local function render(t)
    move(id("Pilot"),s.x,1.1,s.z)
    emitter(1,s.burst>0,s.x,1,s.z)
    fx_power(1,1,math.max(0,t-(.6-s.burst)))
    rotate(id("Pilot"),0,0,8*sin(s.age*3))
    if s.shield>2 then tint(id("Core"),.1,.92,3) elseif s.inv>0 then tint(id("Core"),3,.1,.2) end
    for i=1,6 do
        local d=id("Drone"..i)
        local x,z=foe(i);visible(d,i<=s.wave*2);move(d,x,1,z)
    end
    for i=1,3 do
        local d=id("Energy"..i)
        local x,z=orb(i);visible(d,i>s.count)
        move(d,x,1+.2*cos(s.age*5),z);rotate(d,23,60*s.age,34)
        if i==s.count+1 then tint(d,3,1.5,.1) end
    end
    for i=1,100 do
        local spark=id("Spark"..i)
        visible(spark,s.burst>0)
        if s.burst>0 then
            local r=(.62-s.burst)*(3+i%5)
            move(spark,s.x+cos(i*13)*r,1+sin(i)*r*.35,s.z+sin(i*13)*r)
        end
    end
    visible(id("Exit"),s.count==3)
    if state=="menu" or state=="options" then camera(6,7,14,-3,0,5,50)
    else camera(0,22,s.z*.65+12,0,0,s.z*.65,58) end
    local goal=s.count==3 and "Reach the green exit" or ("Wave "..s.wave.." / 3      Energy "..s.count.." / 3      HP "..s.health)
    hud(goal,"WASD    Thrust        E    Shield        Score    "..s.score)
end

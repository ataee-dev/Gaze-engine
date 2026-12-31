-- Arrow keys or WASD move the rig. Space changes the exhaust and clip speed.
local x,y,rig
function on_start()
    x,y=0,0
    rig=find_actor("Aerofoil")
end
local function axis(plus,altPlus,minus,altMinus)
    return ((key_down(plus) or key_down(altPlus)) and 1 or 0)
          -((key_down(minus) or key_down(altMinus)) and 1 or 0)
end
function on_frame(t,dt,duration)
    local horizontal=axis(68,262,65,263)
    local vertical=axis(87,265,83,264)
    local boost=key_down(32)
    local step=math.min(dt,.1)*(boost and 4 or 2)
    x=math.max(-1.6,math.min(1.6,x+step*horizontal))
    y=math.max(-.8,math.min(.8,y+step*vertical))
    local altitude=y+.14*math.sin(2*t)
    if rig then
        move(rig,x,altitude,0)
        rotate(rig,0,10*math.sin(t),-horizontal*13)
    end
    emitter(1,true,x,altitude-.45,0)
    if boost then fx_color(1,8,2,.25) else fx_color(1,.15,3,7) end
    play_clip(1,1,boost and 2 or 1)
end

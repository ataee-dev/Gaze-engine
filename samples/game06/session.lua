local state, prior, elapsed, last, s, volume, preset, fa, focus
local floor,sin,cos,abs,min,max=math.floor,math.sin,math.cos,math.abs,math.min,math.max
local function clamp(v,a,b) return max(a,min(b,v)) end
local function distance(x,z,a,b) return math.sqrt((x-a)^2+(z-b)^2) end
local function id(name) return assert(find_actor(name),name) end
local function rect(x,y,w,h,r,g,b,a) panel(x,y,w,h,r,g,b,a or 1) end
local function text(x,y,size,str,r,g,b,width)
    label(x,y,width or (1255-x),size,r or .94,g or .98,b or 1,1,tostring(str))
end
local function mint(x,y,size,str) text(x,y,size,str,.32,.94,.79) end
local function ping(pitch,x,y,z)
    if x then sound(pitch,.17,volume,x,y,z) else sound(pitch,.12,volume) end
end
local function change(next)
    if state~=next then state=next;focus=1;log("state/"..state) end
end
local function save(completed)
    write_value("completed",completed==true)
    for k,v in pairs(s) do write_value("game."..k,v) end
    write_value("ready",true);write_value("elapsed",elapsed)
    write_value("quality",preset);write_value("volume",volume);write_value("fa",fa)
    save_game()
end
local function finish(win)
    if state~="play" then return end
    if win then
        local best=read_value("best")
        if not best or elapsed<best then write_value("best",elapsed) end
        write_value("wins",(read_value("wins") or 0)+1)
        save(true)
    end
    ping(win and 860 or 125)
    change(win and "victory" or "retry")
end
local function hud(goal,info)
    if state~="play" then return end
    rect(36,34,550,78,.028,.068,.107,.91)
    rect(36,34,5,78,.33,.94,.76)
    mint(61,44,19,edition.."     /     "..string.upper(title))
    text(60,70,26,goal)
    rect(1057,34,187,78,.028,.068,.107,.91)
    text(1080,45,19,"TIME     /    SEC")
    mint(1080,68,31,string.format("%05.1f",max(0,limit-elapsed)))
    rect(36,636,1208,49,.028,.068,.107,.91)
    text(57,648,22,info)
    mint(966,648,21,"K   Save      P   Pause")
end
local function center()
    rect(631,359,18,2,1,1,1);rect(639,351,2,18,1,1,1)
end

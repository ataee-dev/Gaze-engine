local function reset(load)
    s=initial()
    elapsed=0
    if load and read_value("ready") then
        for k,v in pairs(s) do
            local old=read_value("game."..k)
            if type(old)==type(v) then s[k]=old end
        end
        elapsed=read_value("elapsed") or 0
        -- A completed checkpoint is a result, so do not advance the winning tick again.
        if read_value("completed")==true then change("victory");return end
    end
    change("play");ping(540)
end
function on_start()
    state=startup_scene=="play" and "play" or "menu";last={};elapsed=0;s=initial();focus=1
    preset=read_value("quality") or 1
    volume=read_value("volume") or .6
    fa=read_value("fa") or false
end
local function card()
    rect(56,85,492,550,.025,.063,.1,.94)
    rect(56,85,492,5,.31,.92,.78)
    mint(97,124,21,"G A Z E     /     PLAY SERIES                   "..edition)
    local names={menu=title,pause="Paused",victory="Objective clear",retry="Try again",options="Settings"}
    local persian={menu="شروع بازی",pause="توقف بازی",victory="پیروزی",retry="تلاش دوباره",options="تنظیمات"}
    text(94,176,45,fa and persian[state] or names[state])
    if state=="options" then
        text(97,261,23,"Q     Quality       "..({"Low","Medium","High","Ultra","Cinematic"})[preset+1])
        text(97,306,23,"V     Volume       "..floor(volume*100+.5).."%")
        text(97,351,23,"B     Interact      E  /  Space")
        text(97,396,23,"F     Language    English / فارسی")
        mint(97,523,24,"ENTER     Apply & return")
    else
        local hint=state=="menu" and subtitle or string.format("Session   %05.1fs       Best   %05.1fs",elapsed,read_value("best") or 0)
        text(97,242,22,hint,.66,.79,.85,403)
        local opts={state=="pause" and "Resume" or state=="menu" and "Start" or "Restart","Load checkpoint","Settings"}
        if fa then opts={state=="pause" and "ادامه" or "شروع","بارگذاری","تنظیمات"} end
        for i=1,3 do
            local y=320+i*57-57
            if focus==i then rect(93,y,415,49,.31,.92,.78);text(113,y+11,25,opts[i],.024,.09,.13)
            else rect(93,y,415,49,.12,.19,.25);text(113,y+11,25,opts[i]) end
        end
        text(97,534,20,"W / S    Select         ENTER    Confirm",.72,.84,.91)
        mint(97,574,18,state=="menu" and "O   Settings      L   Load      ESC   Exit" or "M    Main menu       R    Restart")
    end
end
function on_frame(t,dt)
    local hit={}
    for _,a in ipairs({"accept","pause","load","reset","interact","camera","settings","quality","volume","menu","save","bind","language","weather","up","down","jump"}) do
        local now=action(a);hit[a]=now and not last[a];last[a]=now
    end

    if state=="options" then
        if hit.quality then preset=(preset+1)%5 end
        if hit.volume then volume=(floor(volume*5+.5)+1)%6/5;ping(420) end
        if hit.language then fa=not fa end
        if hit.bind then bind_key("interact",read_value("binding_interact")==32 and 69 or 32) end
        if hit.accept or hit.settings then
            write_value("quality",preset);write_value("volume",volume);write_value("fa",fa);save_game()
            change(prior)
        end
    elseif state=="play" then
        if hit.pause then change("pause")
        elseif hit.reset then reset(false)
        elseif hit.save then save();ping(650)
        else
            local delta=min(dt,.1)
            elapsed=elapsed+delta
            if elapsed>=limit then finish(false) else update(delta,hit) end
        end
    else
        if hit.up or hit.down then focus=1+(focus-1+(hit.down and 1 or -1))%3;ping(370) end
        if hit.menu then change("menu");s=initial()
        elseif hit.settings or (hit.accept and focus==3) then prior=state;change("options")
        elseif hit.load or (hit.accept and focus==2) then reset(true)
        elseif hit.reset then reset(false)
        elseif (hit.pause or hit.accept) and state=="pause" then change("play")
        elseif hit.accept then reset(false) end
    end
    quality(preset)
    render(t)
    if state~="play" then card() end
end

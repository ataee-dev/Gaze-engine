-- Shared logical 1280x720 canvas. Flight cues stay clear of the central sight line.
local ink={.023,.053,.086}
local navy={.048,.096,.151}
local paper={.933,.968,.986}
local fog={.628,.741,.813}
local amber={1,.661,.224}
local mint={.301,.946,.823}
local danger={1,.345,.233}
local function box(x,y,w,h,c,a) panel(x,y,w,h,c[1],c[2],c[3],a or 1) end
local function txt(x,y,h,v,c,w,a)
    c=c or paper
    label(x,y,w or (1275-x),h,c[1],c[2],c[3],a or 1,tostring(v))
end
local function frame(x,y,w,h,c,n)
    n=n or 11
    for _,i in ipairs({0,1}) do
        for _,j in ipairs({0,1}) do
            box(x+i*(w-n),y+j*(h-2),n,2,c)
            box(x+i*(w-2),y+j*(h-n),2,n,c)
        end
    end
end
local function bar(x,y,w,h,k,c)
    box(x,y,w,h,fog,.26);box(x,y,w*clamp(k,0,1),h,c)
end
local function flag(x,y,c)
    for i=0,4 do
        box(x+i*4,y+i*3,26-i*4,3,c)
        box(x+30,y+i*3,26-i*4,3,c)
    end
    box(x+26,y-5,4,26,c)
end
local function menuItems()
    if state=="menu" then return {
        tr("Start mission","شروع مأموریت"),tr("Flight school","آموزش پرواز"),tr("Aircraft","انتخاب هواپیما"),
        tr("Load checkpoint","بارگذاری"),tr("Settings","تنظیمات")} end
    if state=="pause" then return {tr("Resume","ادامه"),tr("Load checkpoint","بارگذاری"),tr("Settings","تنظیمات"),tr("Restart","شروع دوباره"),tr("Main menu","منوی اصلی")} end
    return {tr("Restart","شروع دوباره"),tr("Load checkpoint","بارگذاری"),tr("Main menu","منوی اصلی")}
end
local settings={
    {"quality","Quality","کیفیت"},{"performance","Performance mode","حالت کارایی"},{"volume","Audio","صدا"},
    {"sense","Control sensitivity","حساسیت"},{"view","Camera","دوربین"},{"shake","Camera shake","لرزش"},
    {"fa","Language","زبان"},{"bind","Interact key","کلید تعامل"},
    {"water","Ocean waves","امواج"},{"cloud","Volume clouds","ابر حجمی"},{"fog","Volume fog","مه حجمی"},
    {"shadow","Contact shadows","سایه تماس"},{"reflect","Reflections","بازتاب"},{"vfx","Effects","افکت‌ها"},
    {"detail","Model detail","جزئیات مدل"},{"blur","Motion blur","تاری حرکت"}}
local levels={"Low","Medium","High","Ultra","Cinematic"}
local cameras={"Chase","Cockpit","Orbit"}
local function settingName(key)
    if key=="quality" then return levels[cfg.quality+1] end
    if key=="volume" or key=="shake" then return fmt("%d%%",floor(cfg[key]*100+.5)) end
    if key=="view" then return cameras[cfg.view+1] end
    if key=="sense" then return fmt("%.2f x",cfg.sense) end
    if key=="fa" then return tr("English","فارسی") end
    if key=="bind" then return saved("binding_interact")==85 and "U" or "E" end
    return cfg[key] and tr("On","فعال") or tr("Off","خاموش")
end
local function adjust(key,n)
    if key=="quality" then cfg.quality=(cfg.quality+n)%5
    elseif key=="view" then cfg.view=(cfg.view+n)%3;s.view=cfg.view
    elseif key=="volume" then cfg.volume=(floor(cfg.volume*10+.5)+n)%11/10
    elseif key=="sense" then cfg.sense=(2+(floor(cfg.sense*4+.5)-2+n)%7)/4
    elseif key=="shake" then cfg.shake=(floor(cfg.shake*4+.5)+n)%5/4
    elseif key=="bind" then bind_key("interact",saved("binding_interact")==85 and 69 or 85)
    else cfg[key]=not cfg[key] end
    fx(640,.091,.24)
end
local prevX,prevY,held,clean,tab
local function pointer()
    local x,y=640*(1+axis("mouseR")-axis("mouseL")),360*(1+axis("mouseD")-axis("mouseU"))
    local moved=prevX and abs(x-prevX)+abs(y-prevY)>.5
    local click=action("attack") and not held
    held=action("attack");prevX=x;prevY=y
    return x,y,moved,click
end
local function home()
    s=initial(false);notice=0;tool=0;station=0;elapsed=0;change("menu")
end
local function navigate(hit,dt)
    local mx,my,moved,click=pointer()
    local ok=hit.accept
    if state=="gallery" then
        s.orbit=s.orbit+dt*(.16+axisPair("right","left")*1.2)
        if hit.cancel or hit.menu or click then home()
        elseif ok then reset(false) end
        return
    end
    local opts=state=="options"
    local total=opts and #settings or #menuItems()
    if hit.up or hit.down then
        cursor=(cursor-1+(hit.up and -1 or 1))%total+1
        fx(470,.1,.21)
    end
    local y0=state=="menu" and 310 or 324
    if moved or click then
        local hover=0
        if opts and mx>66 and mx<1166 and my>=166 and my<566 then
            hover=1+floor((my-166)/50)+(mx>=630 and 8 or 0)
        elseif not opts and mx>=54 and mx<=410 and my>=y0 and my<y0+total*53 then hover=1+floor((my-y0)/53) end
        if hover>0 and hover<=total then cursor=hover;ok=ok or click end
        if opts and click and my>599 then hit.cancel=true end
    end
    if opts then
        if hit.cancel or hit.settings or hit.pause then savePrefs();change(prior)
        elseif hit.quality then adjust("quality",1)
        elseif hit.volume then adjust("volume",1)
        elseif hit.bind then adjust("bind",1)
        elseif hit.language then adjust("fa",1)
        elseif hit.navRight or hit.navLeft or ok then adjust(settings[cursor][1],hit.navLeft and -1 or 1) end
        return
    end
    if hit.load then loadGame();return end
    if hit.reset then reset(s.training);return end
    if hit.menu then home();return end
    if hit.settings or (ok and ((state=="menu" and cursor==5) or (state=="pause" and cursor==3))) then
        prior=state;change("options");return
    end
    if state=="pause" and (hit.pause or hit.cancel or (ok and cursor==1)) then change("play");return end
    if state=="menu" and hit.language then adjust("fa",1);savePrefs() end
    if not ok then return end
    fx(580,.18,.26)
    if state=="menu" then
        if cursor==1 then reset(false)
        elseif cursor==2 then reset(true)
        elseif cursor==3 then s.orbit=.86;change("gallery")
        elseif cursor==4 then loadGame() end
    elseif cursor==2 then loadGame()
    elseif (state=="pause" and cursor==4) or cursor==1 then reset(s.training)
    else home() end
end
local function menu(t)
    if state=="gallery" then
        box(0,0,1280,84,ink,.91);box(0,630,1280,90,ink,.94)
        flag(55,34,amber);txt(139,24,32,"F-35    /    LIGHTNING II")
        txt(1017,30,21,"01     /     01    AIRFRAME",mint)
        txt(61,660,23,tr("A   D    Orbit           ENTER    Select & start           BACKSPACE    Return","چرخش با کلیدهای حرکت          تأیید برای شروع          بازگشت با بک‌اسپیس"))
        return
    end
    if state=="options" then
        box(0,0,1280,720,ink,.93)
        txt(76,48,49,tr("Flight settings","تنظیمات پرواز"));txt(80,111,18,"01     /     INPUT  +  AUDIO",amber)
        txt(646,111,18,"02     /     RENDERING",amber)
        for i,v in ipairs(settings) do
            local x,y=66+floor((i-1)/8)*564,166+((i-1)%8)*50
            local lit=cursor==i
            box(x,y,532,46,lit and amber or navy,lit and 1 or .85)
            txt(x+17,y+10,23,tr(v[2],v[3]),lit and ink or paper)
            txt(x+370,y+10,22,settingName(v[1]),lit and ink or mint)
        end
        txt(76,577,18,tr("Performance uses Low. Contact shadows require High. Clouds and fog require Medium or above.","حالت کارایی از کیفیت پایین استفاده می‌کند. ابر و مه از سطح متوسط و سایهٔ تماس از سطح بالا فعال می‌شوند."),fog)
        box(66,620,1096,52,navy);txt(85,634,22,"W / S    Select          LEFT / RIGHT    Change          O / BACKSPACE    Apply & return",paper)
        return
    end
    for i=0,126 do box(i*4,0,4,720,ink,.94*(1-ease((i-52)/75))) end
    flag(57,52,amber);txt(133,52,18,"G A Z E     /     A I R    W I N G",paper)
    if state=="menu" then
        txt(52,114,72,"COASTAL",paper);txt(52,181,72,"SKIES",paper)
        box(60,271,32,2,amber);txt(105,260,20,"F-35    /    LIGHTNING II",amber)
        box(961,44,268,39,ink,.8);box(979,59,8,8,mint)
        txt(1002,54,17,"HANGAR   07      /      READY",paper)
        txt(983,643,17,"MOUNTAIN COAST     /     01",paper)
        box(984,672,236,2,paper,.51)
    else
        local title=state=="pause" and tr("Paused","مکث") or (state=="victory" and tr("Objective clear","پیروزی") or tr("Try again","تلاش دوباره"))
        txt(52,126,48,title,state=="retry" and danger or paper)
        txt(57,200,22,reason~="" and reason or fmt("%03d   SEC       /       %05d   PTS",floor(elapsed),floor(s.score)),amber)
        txt(57,243,20,fmt("DRONES    %d / 3          BEST    %05d",s.points,saved("record") or 0),mint)
    end
    local y0=state=="menu" and 310 or 324
    for i,v in ipairs(menuItems()) do
        local y=y0+53*(i-1)
        local lit=cursor==i
        box(54,y,351,48,lit and amber or ink,lit and 1 or .68)
        txt(74,y+14,17,"0"..i,lit and ink or fog)
        txt(121,y+9,26,v,lit and ink or paper)
        if lit then txt(370,y+11,22,">",ink) end
    end
    txt(57,613,18,"W / S    Select       ENTER    Confirm",paper)
    txt(57,651,17,state=="menu" and "F    English / فارسی           ESC    Exit" or "M    Main menu          R    Restart",fog)
end
local function prompt()
    local k=settingName("bind")
    if s.stage==0 then
        if tool>0 then return tr("Inspection    /    E to leave","بررسی قطعات     /     خروج با کلید تعامل") end
        if station==1 then return tr(k.."    Board cockpit          V    Inspect",k.."    ورود به کابین               V    بررسی") end
        if station>0 then return k.."    "..tr("Inspect","بررسی").."    /    "..tr(stops[station][3],stops[station][4]) end
        return tr("Walk to the right side of the canopy","به سمت راست کابین بروید")
    elseif s.stage==1 then return tr("Boarding   /   Closing canopy","ورود خلبان و بستن کابین")
    elseif s.stage==2 then return tr("I    Start engine","روشن کردن موتور   I")
    elseif s.stage==3 then return tr("Engine start   /   Building power","آغاز چرخش توربین")
    elseif s.stage==4 then
        if s.brake then return tr("B    Release brake","آزاد کردن ترمز    B") end
        if not s.wing then return tr("F    Extend flaps","باز کردن فلپ‌ها    F") end
        return tr("W    Accelerate for takeoff","افزایش سرعت    W")
    elseif s.stage==5 then
        if s.wheels and s.h>3 then return tr("G    Retract landing gear","جمع کردن چرخ‌ها    G") end
        return tr("Fly through the gates","عبور از دروازه‌ها").."     "..s.ring.." / 3"
    elseif s.stage==6 then
        if s.incoming>0 then return tr("X    Shield   /   A D    Dodge","سپر   X        تغییر مسیر   A D") end
        return s.lock and tr("SPACE    Burst       Q    Rocket","رگبار   SPACE           موشک   Q") or tr("L    Lock on drone","قفل روی پهپاد    L")
    elseif s.stage==7 then return tr("Return turn   /   Coast ahead","گردش به سمت پایگاه")
    elseif s.stage==8 then return tr("Cross the low gate above the water","عبور از حلقه نزدیک سطح آب")
    elseif s.stage==9 then
        if not s.wheels then return tr("G    Deploy landing gear","باز کردن چرخ‌ها    G") end
        if not s.wing then return tr("F    Extend flaps","باز کردن فلپ‌ها    F") end
        if s.speed>20 then return tr("Hold S to slow down","برای کاهش سرعت کلید S را بگیرید") end
        return tr("Stay lined up with the runway","با باند هم‌راستا بمانید")
    end
    return tr("B    Wheel brake","ترمز چرخ    B")
end
local function hud(t)
    local cab=s.stage==2 or s.stage==3 or (s.view==1 and s.stage>=4)
    if cab and cfg.vfx and s.rain>.04 then
        for i=1,35 do
            local v=(i*.761+t*(.095+i%6*.017+s.speed*.008))%1
            local u=(i*113.47+34*v+sin(i)*v*10)%1280
            local y=585-v*585
            box(u,y,2.5,3+i%6,paper,.56*s.rain)
            box(u-1,y+2,2,9+i%11,ink,.36*s.rain)
        end
    end
    if s.warning>.1 then
        box(0,0,1280,11,danger,s.warning)
        box(0,709,1280,11,danger,s.warning)
    end
    if cab and s.health<60 then
        for i=1,12 do box(1020+i*6,222+i*9+sin(i)*4,1.6,13,paper,.63) end
    end
    box(39,35,424,83,ink,.84);box(39,35,4,83,amber)
    txt(61,47,17,fmt("%02d     /     %s",s.stage+1,s.training and "FLIGHT SCHOOL" or "COASTAL SKIES"),amber)
    txt(60,74,23,prompt(),paper,393)
    box(1051,35,186,83,ink,.85)
    txt(1068,47,17,fmt("SCORE     %05d",s.score),mint)
    txt(1068,72,27,fmt("%02d  /  %02d",floor(elapsed/60),floor(elapsed)%60))
    if s.stage<2 then
        if tool>0 then
            box(39,166,311,97,ink,.89)
            txt(57,180,22,tr(stops[tool][3],stops[tool][4]),paper)
            txt(57,219,18,({"SEAT   /   CANOPY","INTAKE   /   ACCESS","TURBINE   /   NOZZLE","BAY   /   HINGES"})[tool],mint)
        elseif s.stage==0 then
            frame(626,346,28,28,mint,6)
            box(40,543,228,65,ink,.81)
            txt(58,554,17,tr("COCKPIT   /   DISTANCE","فاصله تا کابین"),fog)
            txt(57,575,24,fmt("%04.1f    m",dist(s.wx-3.25,s.wz+4.71)),mint)
            -- Heading tape points to the cockpit even with the camera facing away.
            local bearing=math.atan(3.25-s.wx,s.wz+4.71)-s.look
            box(510,60,260,2,paper,.61);box(635+120*clamp(math.atan(sin(bearing),cos(bearing)),-1,1),55,10,12,mint)
        else bar(58,132,385,4,s.seq/3.35,mint) end
    else
        local col=s.health<35 and danger or mint
        local rate=floor(s.speed*4)
        for _,offset in ipairs({0,1030}) do
            local x=42+offset
            box(x,278,163,76,ink,.71)
            txt(x+14,288,16,offset==0 and "SPEED" or "ALTITUDE",fog)
            txt(x+13,307,34,fmt("%03d",offset==0 and rate or floor(s.h)),mint)
            txt(x+103,320,15,offset==0 and "km/h" or "m",fog)
            bar(x,350,163,4,offset==0 and s.speed/41 or s.h/65,mint)
        end
        box(514,35,252,57,ink,.66)
        local hdg=floor((360-math.deg(s.heading))%360)
        for i=-6,6 do box(640+i*17,43,1.5,i%3==0 and 10 or 5,paper,.82) end
        txt(588,59,21,fmt("HDG    %03d",hdg),mint)
        if cab then
            box(398,488,484,84,ink,.94)
            txt(412,498,17,"ENGINE",fog);txt(412,522,23,fmt("%03d%%",floor(s.rpm*100)),mint)
            for i=0,11 do
                box(497+i*12,548-i*2.1,8,12+i*2.1,i<floor(s.rpm*12) and mint or navy)
            end
            txt(661,498,17,"FUEL",fog);txt(661,522,23,fmt("%03d%%",floor(s.fuel)),amber)
            txt(749,498,17,"AIRFRAME",fog);txt(749,522,23,fmt("%03d%%",floor(s.health)),col)
            for _,dir in ipairs({-1,1}) do
                for i=-2,2 do
                    local yy=305+37*i+dir*s.roll*.61
                    box(dir<0 and 513 or 704,yy,i==0 and 63 or 35,1.6,mint,.9)
                end
            end
            box(625,306,31,2,mint);box(639,298,2,9,mint)
        end
        box(42,535,255,68,ink,.84)
        txt(56,545,16,fmt("HULL   %03d      FUEL   %03d",floor(s.health),floor(s.fuel)),paper)
        bar(56,572,101,4,s.health/100,col);bar(174,572,103,4,s.fuel/100,amber)
        txt(56,581,15,fmt("RPM   %d%%     %s",floor(100*s.rpm),s.boost and "BOOST" or (s.assist and "ASSIST" or "MANUAL")),fog)
        box(969,535,268,68,ink,.84)
        txt(982,546,17,"GEAR   "..(s.wheels and "DOWN" or "UP").."     FLAPS   "..(s.wing and "EXT" or "UP"),paper)
        txt(982,574,17,fmt("CANNON   %02d    ROCKETS   %02d",s.charge,s.rockets),amber)
        if s.stage==6 then
            local x,y,z=drone(min(3,s.enemy))
            local px=640+825*((x-s.x)/max(20,s.z-z+22)+s.yaw)
            local py=172-(y-s.h-6.7)*825/max(20,s.z-z+22)
            if s.view==1 then px=640+429*((x-s.x)/max(20,s.z-z)+s.yaw);py=340-(y-s.h)*429/max(20,s.z-z) end
            if s.view~=2 and s.enemy<=3 then
                local n=37-16*s.focus
                frame(px-n,py-n,2*n,2*n,s.lock and mint or amber,10)
                bar(px-29,py+n+7,58,3,s["hp"..s.enemy]/3,danger)
            end
            box(536,112,208,37,ink,.81)
            txt(551,121,18,fmt("D-%02d    /    %s",min(3,s.enemy),s.focus>=.999 and "LOCKED" or s.lock and "LINKING" or "SEARCH"),s.lock and mint or amber)
            if s.incoming>0 or s.shield>0 then
                box(475,176,330,40,s.shield>0 and mint or danger,.94)
                txt(508,185,20,s.shield>0 and "SHIELD    /    ACTIVE" or fmt("MISSILE WARNING    %.1f",s.incoming),ink)
            end
        end
    end
    box(40,638,1198,52,ink,.86)
    txt(61,653,18,s.stage==0 and "WASD    Walk      Arrows / RMB    Look      V    Inspect      E    Use" or "W / S    Power      A / D    Bank      Arrows    Pitch      C    View      H    Assist",paper)
    txt(858,653,17,"T   Weather     N   Time     K   Save     P   Pause",mint)
end
function on_start()
    cfg={}
    for k,v in pairs(prefs) do local q=saved("cs."..k);cfg[k]=v;if type(q)==type(v) then cfg[k]=q end end
    elapsed=0;last={};notice=0;s=initial(false);station=0;tool=0;reason=""
    change("menu")
end
function on_frame(t,dt)
    local hit=input()
    local toggle=key_down(258)
    if toggle and not tab then clean=not clean end
    tab=toggle
    notice=max(0,notice-dt)
    if state~="play" then navigate(hit,dt)
    elseif hit.pause then change("pause")
    elseif hit.reset then reset(s.training)
    elseif hit.save then save(false);msg(tr("Flight saved","پرواز ذخیره شد"))
    elseif hit.load then loadGame()
    else
        elapsed=elapsed+dt
        if elapsed>=limit then finish(false,tr("Time expired","پایان زمان"))
        else update(min(dt,.1),hit) end
        s.rotor=s.rotor+s.rpm*dt*35
    end
    local ct=(state=="menu" or state=="gallery") and t or s.flight
    view(ct,rig(ct));audio(ct)
    if state=="play" then if not clean then hud(ct) end else menu(ct) end
    if notice>0 and not clean then box(433,609,414,34,ink,.97);txt(450,615,20,toast,amber) end
end

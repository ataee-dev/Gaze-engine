#include "Editor.hpp"
#include "PlaySession.hpp"
#include "World06.hpp"
#include <glad/gl.h>
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include "Controls.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <imgui.h>
#include <ImGuizmo.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <imgui_internal.h>
#include <map>
#include <sstream>
#include <fstream>
#include <misc/cpp/imgui_stdlib.h>
#include <stb_image_write.h>
namespace gaze {
namespace ui = ImGui;
using namespace ImGui;
namespace {
const ImVec4 mint{.32f, .89f, .76f, 1}, dim{.56f, .62f, .70f, 1}, white{.93f, .95f, .99f, 1},
    dark{.056f, .067f, .09f, 1};
ImFont *regular, *bold, *brand;
void theme() {
    auto &io = GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    regular = io.Fonts->AddFontFromFileTTF("studio/fonts/DejaVuSans.ttf", 15);
    bold = io.Fonts->AddFontFromFileTTF("studio/fonts/DejaVuSans-Bold.ttf", 14);
    brand = io.Fonts->AddFontFromFileTTF("studio/fonts/DejaVuSans-Bold.ttf", 19);
    auto &s = GetStyle();
    s.WindowPadding = {14, 12};
    s.FramePadding = {8, 6};
    s.ItemSpacing = {7, 7};
    s.FrameRounding = 4;
    s.PopupRounding = 5;
    s.GrabRounding = 3;
    s.ScrollbarSize = 10;
    s.WindowBorderSize = 0;
    s.ChildBorderSize = 0;
    s.WindowRounding = 0;
    auto c = s.Colors;
    c[ImGuiCol_Text] = white;
    c[ImGuiCol_TextDisabled] = dim;
    c[ImGuiCol_WindowBg] = {.088, .102, .135, 1};
    c[ImGuiCol_ChildBg] = {.073, .086, .111, 1};
    c[ImGuiCol_PopupBg] = {.11, .129, .166, 1};
    c[ImGuiCol_FrameBg] = {.14, .161, .204, 1};
    c[ImGuiCol_FrameBgHovered] = {.18, .22, .28, 1};
    c[ImGuiCol_FrameBgActive] = {.2, .26, .33, 1};
    c[ImGuiCol_Button] = {.154, .18, .227, 1};
    c[ImGuiCol_ButtonHovered] = {.22, .28, .34, 1};
    c[ImGuiCol_ButtonActive] = {.16, .38, .38, 1};
    c[ImGuiCol_Header] = {.094, .268, .268, 1};
    c[ImGuiCol_HeaderHovered] = {.14, .28, .32, 1};
    c[ImGuiCol_HeaderActive] = {.12, .34, .36, 1};
    c[ImGuiCol_SliderGrab] = {.12, .47, .42, 1};
    c[ImGuiCol_CheckMark] = mint;
    c[ImGuiCol_Separator] = {.21, .23, .28, 1};
    c[ImGuiCol_Border] = {.22, .25, .3, 1};
}
void panel(const char *label, float x, float y, float w, float h, bool scroll = false) {
    SetNextWindowPos({x, y});
    SetNextWindowSize({w, h});
    Begin(label, nullptr,
          ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse |
              ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
              ImGuiWindowFlags_NoBringToFrontOnFocus |
              (scroll ? 0 : ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoScrollbar));
}
void title(const char *s) {
    PushFont(bold);
    TextUnformatted(s);
    PopFont();
}
void faint(const char *text) {
    TextColored(dim, "%s", text);
}
bool button(const char *s, bool primary = false, float width = 0) {
    if (primary) {
        PushStyleColor(ImGuiCol_Button, mint);
        PushStyleColor(ImGuiCol_Text, dark);
        PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(.5, .94, .83, 1));
        PushStyleColor(ImGuiCol_ButtonActive, ImVec4(.23, .72, .64, 1));
    }
    bool click = Button(s, {width, 0});
    if (primary)
        PopStyleColor(4);
    return click;
}
const char *curves = "Linear\0Smooth\0Hold / cut\0Catmull-Rom\0";
struct Editor {
    std::unique_ptr<Renderer> &renderer;
    Map &map;
    Settings settings;
    fs::path binaryDir;
    std::string modelPath,buildPath="build/MyGame",dropped;
    int asset=0,emitter=0;
    bool bundlePlugins=false;
    Project &p;
    Runtime &rt;
    History history;
    Export job;
    std::string file, plugin, filter, scriptfile = "studio/scripts/director.lua", folder = "renders/take-01",
                                      code;
    fs::file_time_type stamp{};
    int selected = -1, shot = 0, cue = -1, motion = -1, tab = 0, mode = 0, inspect = 1;
    int width = 1280, height = 720, renderFps = 24;
    AudioOutput output;
    bool keepWorld = true, deleteTree = false;
    bool playing = false, loop = true, follow = true, grid = false, snap = false, local = false, drag = false,
         dirty = false, watch = false, freePose = false;
    bool scriptDirty = false, outdoor = false;
    Camera lastCamera{};
    int lastW = 0, lastH = 0;
    float lastTime = -1;
    std::vector<Placement> previous;
    float t = 0, speed = 1, scaleFactor = 1, increment = .5f;
    Stats stats;
    Frame frame;
    Camera camera;
    std::map<int, std::string> meshes;
    float W = 0, H = 0, L = 0, R = 0, T = 0, B = 0;
    Editor(std::unique_ptr<Renderer> &r, Map &m, Settings options, Project &data, Runtime &runtime, fs::path project, fs::path exe,
           float at)
        : renderer(r), map(m),settings(options),binaryDir(exe),p(data), rt(runtime) {
        file = project.empty() ? "studio/projects/Untitled.gaze" : project.string();
#ifdef _WIN32
        plugin = (exe / "plugins/halation.dll").string();
#else
        plugin = (exe / "plugins/halation.so").string();
#endif
        outdoor = m.outdoor;
        for (auto &b : m.batches)
            if(b.source!=particleSource)meshes[b.source] = b.meshName;
        selected = p.actors.empty() ? -1 : p.actors.back().id;
        for (auto &a : p.actors)
            if (a.name == "Fjord lodge")
                selected = a.id;
        t = std::clamp(at, 0.f, p.duration);
        for (int i = 0; i < int(p.shots.size()); ++i)
            if (p.shots[i].time <= t && p.shots[i].time >= p.shots[shot].time)
                shot = i;
        code = p.script;
        renderFps = p.fps;
        camera = p.camera(t);
        rt.log("Scene ready");
    }
    void rebuild(const Project &next) {
        auto data=assemble(next);
        auto fresh=createOpenGL(data,settings);
        renderer=std::move(fresh);
        map=std::move(data);
        outdoor=map.outdoor;
        meshes.clear();
        for(auto &b:map.batches)if(b.source!=particleSource)meshes[b.source]=b.meshName;
        lastTime=-1;
        previous.clear();
    }
    void addModel(const fs::path &path) {
        if(scriptDirty)throw std::runtime_error("Apply the Lua draft before importing");
        Project next=p;
        importModel(next,path);
        rebuild(next);
        mark();
        p=std::move(next);
        recover();
        selected=p.actors.back().id;asset=int(p.models.size())-1;
        tab=7;
        rt.log("Imported "+path.filename().string());
    }
    #include "StudioTools.inl"
    void assetsUI() {
        panel("##assets",0,T+2,L,H-T-B-4,true);
        title("MODEL LIBRARY");
        faint("GLB  /  glTF 2.0");
        SetNextItemWidth(-1);
        InputTextWithHint("##source","Path to model",&modelPath);
        if(button("Import model",true,-1))addModel(modelPath);
        TextWrapped("Or drop a model onto the editor.");
        if(button("Reimport from disk",false,-1)) {
            auto next=assemble(p);
            if(next.batches.size()!=map.batches.size())throw std::runtime_error("Mesh count changed. Import as a new model.");
            for(size_t i=0;i<map.batches.size();++i)
                if(next.batches[i].source!=map.batches[i].source || next.batches[i].meshName!=map.batches[i].meshName)
                    throw std::runtime_error("Mesh identities changed. Import as a new model.");
            rebuild(p);
            rt.log("Reimported models");
        }
        Separator();
        for(size_t i=0;i<p.models.size();++i) {
            PushID(int(i));
            if(Selectable(fs::path(p.models[i].file).filename().string().c_str(),asset==int(i)))asset=int(i);
            PopID();
        }
        End();
        panel("##clips",W-R,T+2,R,H-T-B-4,true);
        title("ANIMATION");
        if(!p.models.empty()) {
            asset=std::clamp(asset,0,int(p.models.size())-1);
            auto &m=p.models[asset];
            TextWrapped("Model %d   /   %s",asset+1,fs::path(m.file).filename().string().c_str());
            auto &animation=map.tracks[asset].animation;
            if(animation) {
                Project before=p;
                bool changed=false;
                const auto &clips=animation->list();
                for(size_t i=0;i<clips.size();i++) {
                    auto label=std::to_string(i+1)+"   "+clips[i].name;
                    if(Selectable(label.c_str(),int(i)==m.clip)){m.clip=int(i);changed=true;}
                }
                Separator();
                Text("Length   %.2f seconds",clips[m.clip].duration);
                changed|=SliderFloat("Speed",&m.speed,0,4,"%.2fx",ImGuiSliderFlags_AlwaysClamp);
                changed|=SliderFloat("Start",&m.start,0,p.duration,"%.2f s",ImGuiSliderFlags_AlwaysClamp);
                changed|=Checkbox("Loop clip",&m.loop);
                changed|=poseTools(m,*animation);
                changedEdit(before,changed);
                if(button("Play from start",true)){seek(m.start);rt.reset();play();}
            } else TextWrapped("Static mesh. Use the Scene inspector to record motion keys.");
        } else TextWrapped("Import a model with embedded animation clips to select and preview a take.");
        End();
    }
    void changedEdit(const Project &before,bool changed) {
        if(changed) {
            if(!editing)history.push(before);
            dirty=true;
            lastTime=-1;
        }
        editing=IsAnyItemActive() && (changed || editing);
    }
    void effectsUI() {
        panel("##emitters",0,T+2,L,H-T-B-4,true);
        title("EFFECTS");
        SetNextItemWidth(-1);
        InputText("##preset",&presetPath);
        if(button("Load FX")) {
            auto next=p;
            next.importEffect(presetPath);
            mark();
            p=std::move(next);emitter=int(p.effects.size())-1;lastTime=-1;
        }
        SameLine();
        if(button("Save FX") && !p.effects.empty()) {
            if(fs::path(presetPath).extension()!=".gfx")throw std::invalid_argument("Choose a .gfx effect path");
            p.saveEffect(std::clamp(emitter,0,int(p.effects.size())-1),presetPath);
            rt.log("Saved "+presetPath);
        }
        Separator();
        faint("Add a preset");
        for(int i=0;i<10;i++) {
            const char *names[]={"Sparks","Fireflies","Burst","Fire","Smoke","Dust","Rain","Snow","Exhaust","Mesh"};
            if(button(names[i],i==0,-1) && p.effects.size()<64) {
                mark();
                auto &e=p.effects.emplace_back();
                e.name=names[i];e.seed=int(p.effects.size());
                e.origin=camera.target;
                if(i==1){e.spread=.6f;e.velocity={0,.25f,0};e.gravity={0,0,0};e.color={1,5,2};e.endColor={0,1,1};e.stretch=1;e.life=3;e.rate=30;}
                if(i==2){e.velocity={0,1,0};e.burst=true;e.spread=4;e.rate=200;e.start=t;}
                int styles[]={Sparks,Energy,Flare,Flame,Plume,Dust,Rain,Snow,Exhaust,MeshParticle};
                e.style=styles[i];
                if(i==0){e.size=.007f;e.stretch=9;e.collide=true;e.gravity.y=-9.81f;}
                if(i==2 || i==3 || i==4){e.color=V(1);e.light=i==2?80:i==3?15:0;}
                if(i==5){e.color=V(.51,.32,.15);e.endColor=V(.6,.5,.4);e.size=.32f;e.stretch=1;e.gain=.36f;e.gravity=V(0);e.velocity.y=.6f;}
                if(i==6 || i==7){e.velocity.y=i==6?-9.f:-1.f;e.gravity=V(0);e.spread=.1f;e.size=.014f;e.stretch=i==6?13:1;
                    e.color=e.endColor=V(.62,.85,1);e.area=5;e.origin.y+=5;e.collide=true;e.restitution=0;e.rate=850;e.life=i==6?1:6;}
                if(i==8){e.velocity=V(0,0,1);e.color=V(2,.6,.18);}
                emitter=int(p.effects.size())-1;
                lastTime=-1;
            }
        }
        Separator();
        for(size_t i=0;i<p.effects.size();i++) {
            PushID(int(i));
            if(Selectable((std::to_string(i+1)+"   "+p.effects[i].name).c_str(),int(i)==emitter))emitter=int(i);
            PopID();
        }
        End();
        panel("##vfx",W-R,T+2,R,H-T-B-4,true);
        title("EMITTER");
        if(p.effects.empty())TextWrapped("Add a preset on the left. Scrub or play the timeline to preview.");
        else {
            emitter=std::clamp(emitter,0,int(p.effects.size())-1);
            auto &e=p.effects[emitter];
            Project before=p;
            bool changed=InputText("Name",&e.name);
            changed|=Checkbox("Enabled",&e.enabled);SameLine();changed|=Checkbox("Burst",&e.burst);
            if(BeginCombo("Attach",e.parent && p.find(e.parent)?p.find(e.parent)->name.c_str():"World")) {
                if(Selectable("World",!e.parent)){e.parent=0;changed=true;}
                for(auto &a:p.actors) {
                    PushID(a.id);
                    if(Selectable(a.name.c_str(),e.parent==a.id)){e.parent=a.id;changed=true;}
                    PopID();
                }
                EndCombo();
            }
            changed|=DragFloat3("Origin",&e.origin.x,.02f);
            changed|=DragFloat3("Velocity",&e.velocity.x,.02f);
            changed|=DragFloat3("Gravity",&e.gravity.x,.02f);
            auto slide=[&](const char *name,float &v,float a,float b){changed|=SliderFloat(name,&v,a,b,"%.3f",ImGuiSliderFlags_AlwaysClamp);};
            changed|=Combo("Renderer",&e.style,"Mesh\0Flame\0Smoke\0Flare\0Sparks\0Rain\0Exhaust\0Dust\0Energy\0Snow\0");
            slide("Start",e.start,0,p.duration);
            if(e.style) {
                slide("Gain",e.gain,0,8);
                slide("Light",e.light,0,200);
                slide("Radius",e.radius,.01f,10);
                changed|=DragFloat3("Wind",&e.wind.x,.01f);
                if(e.style<=Flare || e.style==Exhaust)slide("Turbulence",e.turbulence,0,5);
                else {
                    slide("Area",e.area,0,50);
                    changed|=Checkbox("Collision",&e.collide);
                    if(e.collide){
                        changed|=DragFloat("Floor",&e.floor,.01f);
                        slide("Bounce",e.restitution,0,1);
                    }
                }
            }
            slide("Life",e.life,.01f,30);
            changed|=SliderInt(e.burst?"Count":"Rate",&e.rate,1,2048,"%d",ImGuiSliderFlags_AlwaysClamp);
            slide("Size",e.size,.001f,1);
            slide("Stretch",e.stretch,1,20);
            slide("Spread",e.spread,0,12);
            changed|=ColorEdit3("Birth",&e.color.x,ImGuiColorEditFlags_HDR|ImGuiColorEditFlags_Float);
            changed|=ColorEdit3("End",&e.endColor.x,ImGuiColorEditFlags_HDR|ImGuiColorEditFlags_Float);
            changed|=InputInt("Seed",&e.seed);
            changedEdit(before,changed);
            if(button("Replay",true)){seek(e.start);rt.reset();play();}
            SameLine();
            if(button("Remove")){mark();p.eraseEffect(emitter);lastTime=-1;}
        }
        End();
    }
    void mark() {
        history.push(p);
        dirty = true;
    }
    void recover() {
        lastTime=-1;
        inspect = 1;
        renderFps = p.fps;
        shot = p.shots.empty() ? -1 : 0;
        cue = motion = -1;
        playing = false;
        follow = true;
        freePose = false;
        t = std::min(t, p.duration);
        camera = p.camera(t);
        code = p.script;
        scriptDirty = false;
        watch = false;
        rt.compileProject(p);
        selected = p.actors.empty() ? -1 : p.actors.front().id;
    }
    void undo(bool redo) {
        auto &stack=redo?history.future:history.past;
        if(!stack.empty()) {
            auto &q=stack.back();
            if(q.blank!=p.blank || q.baseMap!=p.baseMap || q.models.size()!=p.models.size() ||
               !std::equal(q.models.begin(),q.models.end(),p.models.begin(),[](auto &a,auto &b){return a.file==b.file;}))
                rebuild(q);
        }
        if (redo ? history.redo(p) : history.undo(p)) {
            recover();
            dirty = true;
        }
    }
    void save() {
        if(scriptDirty && !apply())return;
        if (fs::path(file).extension() != ".gaze")
            throw std::runtime_error("Choose a .gaze filename");
        fs::create_directories(fs::absolute(file).parent_path());
        p.save(file);
        dirty = false;
        rt.log("Saved " + file);
    }
    void load() {
        auto next = Project::read(file);
        Runtime probe;
        if(!probe.compileProject(next))throw std::runtime_error(probe.messages.back());
        rebuild(next);
        mark();
        p = std::move(next);
        recover();
        dirty = false;
        rt.log("Project opened");
    }
    bool apply() {
        auto staged=p; staged.script=code;
        if (!rt.compileProject(staged))
            return false;
        if (p.script != code) {
            mark();
            p.script = code;
        }
        scriptDirty = false;
        return true;
    }
    void seek(float pos) {
        t = std::clamp(pos, 0.f, p.duration);
        follow = true;
        freePose = false;
        playing = false;
    }
    std::unique_ptr<PlaySession> preview;
    GLFWwindow *gameWindow=nullptr;
    bool gameProject()const {return p.gameData!="{}" && game::Json::parse(p.gameData).value("fixedStep",false);}
    void startPreview() {
        if(scriptDirty && !apply())return;
        auto game=std::make_unique<PlaySession>(p);
        for(auto &plugin:rt.plugins)if(plugin->enabled)game->runtime.load(plugin->file);
        game->runtime.input=[this](int code){return control(gameWindow,code);};
        game->runtime.key=[this](int code){return control(gameWindow,code)>.15f;};
        preview=std::move(game);
        playing=false;
        lastTime=-1;
    }
    void previewUI(float delta) {
        panel("##Play",0,0,W,H);
        auto &game=*preview;
        if(button("Stop  /  F5") || IsKeyPressed(ImGuiKey_F5,false)){
            for(auto &line:game.runtime.messages)rt.log(line);
            preview.reset();End();return;
        }
        SameLine();
        if(button(game.clock.paused?"Resume":"Pause",true,100) || IsKeyPressed(ImGuiKey_F6,false))
            game.clock.paused=!game.clock.paused;
        SameLine();
        BeginDisabled(!game.clock.paused);
        bool step=button("Step  /  F7") || IsKeyPressed(ImGuiKey_F7,false);
        EndDisabled();
        SameLine();
        Text("  %s   /   %.2fs    Tick %llu    %.2f ms CPU    %zu draws",p.title.c_str(),
            game.clock.seconds(),static_cast<unsigned long long>(game.clock.ticks),stats.cpuMs,stats.draws);
        if(gameWindow && !glfwGetWindowAttrib(gameWindow,GLFW_FOCUSED))game.clock.paused=true;
        game.update(delta,step,[&](auto &f){output.play(f);});
        auto size=GetContentRegionAvail();
        int w=std::max(64,int(std::min(size.x,size.y*16.f/9)));
        int h=w*9/16;
        auto &f=game.frame;
        float seconds=float(game.clock.seconds());
        renderer->materials(f.materials);
        playClips(*renderer,map,f,seconds);
        renderer->sync(instances(f,seconds));
        game.runtime.renderHooks(*renderer,map,nullptr);
        stats=renderer->draw(f.camera,w,h,seconds);
        game.runtime.renderHooks(*renderer,map,&stats);
        drawCanvas(*renderer,f,w,h);
        SetCursorPosX(GetCursorPosX()+std::max(0.f,(size.x-w)*.5f));
        ImGui::Image((ImTextureID)renderer->preview(),{float(w),float(h)},{0,1},{1,0});
        End();
    }
    void play() {
        if(gameProject()){startPreview();return;}
        if (!playing && t >= p.duration)
            seek(0);
        playing = !playing;
        follow = true;
        freePose = false;
    }
    void choose(int id) {
        selected = id;
        inspect = 0;
        freePose = true;
        playing = false;
        tab = 0;
    }
    void copyActor(int id) {
        if (p.actors.size() >= 1000) {
            rt.log("Object limit reached");
            return;
        }
        if (auto a = p.find(id)) {
            auto copy = *a;
            mark();
            copy.name += " copy";
            copy.id = p.nextId();
            copy.transform.position.x += 1;
            p.actors.push_back(copy);
            choose(copy.id);
        }
    }
    void addActor(int source) {
        if (p.actors.size() >= 1000) {
            rt.log("Object limit reached");
            return;
        }
        mark();
        Actor a;
        a.id = p.nextId();
        a.name = source < 0 ? "Group" : meshes.at(source);
        a.source = source;
        a.single = true;
        if (source >= 0)
            a.transform.position = camera.eye + glm::normalize(camera.target - camera.eye) * 7.f;
        p.actors.push_back(a);
        choose(a.id);
    }
    void addShot() {
        mark();
        shot = -1;
        for (size_t i = 0; i < p.shots.size(); i++)
            if (std::abs(p.shots[i].time - t) < .001f)
                shot = int(i);
        if (shot < 0) {
            shot = int(p.shots.size());
            p.shots.push_back({t, camera, Smooth, "New shot"});
        } else
            p.shots[shot].camera = camera;
        follow = true;
        inspect = 1;
        freePose = false;
    }
    void poseKey(Actor &a) {
        mark();
        motion = -1;
        for (size_t i = 0; i < p.motion.size(); i++)
            if (p.motion[i].actor == a.id && std::abs(p.motion[i].time - t) < .001f)
                motion = int(i);
        if (motion < 0) {
            motion = int(p.motion.size());
            p.motion.push_back({t, a.id, a.transform, Smooth});
        } else
            p.motion[motion].pose = a.transform;
        inspect = 3;
        freePose = false;
    }
    void addCue() {
        mark();
        cue = int(p.cues.size());
        p.cues.push_back({t, 2, "New subtitle", "marker"});
        inspect = 2;
    }
    void tick(float dt) {
        if (watch && fs::is_regular_file(scriptfile)) {
            auto next = fs::last_write_time(scriptfile);
            if (next != stamp) {
                stamp = next;
                code = readText(scriptfile);
                scriptDirty = true;
                apply();
            }
        }
        if (playing) {
            t += dt * speed;
            if (t >= p.duration) {
                if (loop) {
                    t = std::fmod(t, p.duration);
                    rt.reset();
                } else {
                    t = p.duration;
                    playing = false;
                }
            }
        }
        if (!GetIO().WantTextInput) {
            if (IsKeyPressed(ImGuiKey_Space, false))
                play();
            if (IsKeyPressed(ImGuiKey_LeftArrow))
                seek(t - 1.f / p.fps);
            if (IsKeyPressed(ImGuiKey_RightArrow))
                seek(t + 1.f / p.fps);
            if (GetIO().KeyCtrl) {
                if (IsKeyPressed(ImGuiKey_S, false))
                    save();
                if (IsKeyPressed(ImGuiKey_Z, false))
                    undo(GetIO().KeyShift);
                if (IsKeyPressed(ImGuiKey_Y, false))
                    undo(true);
                if (IsKeyPressed(ImGuiKey_D, false))
                    copyActor(selected);
            }
        }
    }
    void toolbar() {
        panel("##header", 0, 0, W, T);
        auto p0 = GetCursorScreenPos();
        auto dl = GetWindowDrawList();
        dl->AddCircle({p0.x + 14, p0.y + 14}, 11, GetColorU32(mint), 32, 3);
        dl->AddCircleFilled({p0.x + 14, p0.y + 14}, 4, GetColorU32(mint));
        SetCursorPos({51, 14});
        PushFont(brand);
        TextUnformatted("GAZE");
        PopFont();
        SameLine(127);
        SetCursorPosY(18);
        TextColored(dim, "STUDIO   /   0.7");
        SameLine(230);
        const char *tabs[] = {"Scene","Assets","VFX","Curves","Profiler","Lua","Plugins","Export"};
        const int pages[]={0,7,8,9,10,1,2,3};
        for (int i = 0; i < 8; i++) {
            if (i)
                SameLine();
            if (button(tabs[i], tab == pages[i], std::min(78.f,(W-639)/8)))
                tab = pages[i];
        }
        SameLine(W - 353);
        if (button("Project", tab == 4, 92))
            tab = 4;
        SameLine();
        if (button("Undo"))
            undo(false);
        SameLine();
        if (button("Redo"))
            undo(true);
        SameLine();
        if (button(dirty ? "Save *" : "Save", false, 82))
            save();
        End();
    }
    void hierarchy() {
        panel("Hierarchy", 0, T + 2, L, H - T - B - 4, true);
        title("SCENE");
        SameLine();
        TextColored(dim, " /  %zu", p.actors.size());
        SameLine(L - 85);
        if (button("+ Group"))
            addActor(-1);
        SetNextItemWidth(-1);
        InputTextWithHint("##find", "Filter objects...", &filter);
        Separator();
        float libH = std::min(190.f, (H - B - T) * .32f);
        BeginChild("Actors", {0, -libH});
        std::function<void(int, int)> row = [&](int parent, int depth) {
            for (auto &a : p.actors)
                if (a.parent == parent) {
                    if (filter.empty() || a.name.find(filter) != std::string::npos) {
                        PushID(a.id);
                        Indent(float(depth) * 11 + 3);
                        auto pos = GetCursorScreenPos();
                        GetWindowDrawList()->AddCircleFilled({pos.x + 5, pos.y + 10}, 3.5f,
                                                             GetColorU32(a.enabled ? mint : dim));
                        SetCursorPosX(GetCursorPosX() + 16);
                        if (Selectable((a.name + "##node").c_str(), selected == a.id, 0, {0, 20}))
                            choose(a.id);
                        if (BeginDragDropSource()) {
                            SetDragDropPayload("actor", &a.id, sizeof(int));
                            TextUnformatted(a.name.c_str());
                            EndDragDropSource();
                        }
                        if (BeginDragDropTarget()) {
                            if (auto payload = AcceptDragDropPayload("actor")) {
                                int child = *(int *)payload->Data;
                                mark();
                                if (!reparent(p.actors, child, a.id, keepWorld))
                                    rt.log("Hierarchy cycle blocked");
                            }
                            EndDragDropTarget();
                        }
                        Unindent(float(depth) * 11 + 3);
                        PopID();
                    }
                    if (depth < 64)
                        row(a.id, depth + 1);
                }
        };
        row(0, 0);
        EndChild();
        Separator();
        title("MESH LIBRARY");
        TextColored(dim, "Click to place one instance");
        BeginChild("Meshes");
        for (auto &[id, name] : meshes)
            if (Selectable(("+  " + name + "##" + std::to_string(id)).c_str()))
                addActor(id);
        EndChild();
        End();
    }
    void viewport() {
        panel("##viewport", L + 2, T + 2, W - L - R - 4, H - T - B - 4);
        const char *gizmos[] = {"Move", "Rotate", "Scale"};
        for (int i = 0; i < 3; i++) {
            if (i)
                SameLine();
            if (button(gizmos[i], mode == i && inspect == 0)) {
                mode = i;
                inspect = 0;
                freePose = true;
                playing = false;
            }
        }
        SameLine();
        Checkbox("Local", &local);
        SameLine();
        Checkbox("Snap", &snap);
        SameLine();
        Checkbox("Guides", &grid);
        if (GetWindowWidth() > 670) {
            SameLine(GetWindowWidth() - 143);
            if (button(follow ? "Shot camera" : "Fly camera", false, 124)) {
                follow = !follow;
                playing = false;
            }
        }
        auto size = GetContentRegionAvail();
        float w = std::max(100.f, size.x), h = std::max(90.f, size.y - 28);
        float imgW = std::min(w, h * 16 / 9), imgH = imgW * 9 / 16;
        auto at = GetCursorScreenPos();
        at.x += (w - imgW) / 2;
        at.y += (h - imgH) / 2;
        frame = rt.evaluate(p, t);
        if(playing)output.play(frame);
        if (follow)
            camera = frame.camera;
        if (freePose)
            frame.actors = p.actors;
        safeCamera(camera);
        auto visible = instances(frame,t);
        int rw = std::max(96, int(imgW * scaleFactor)), rh = std::max(54, int(imgH * scaleFactor));
        if (renderer->materials(frame.materials) || !rt.plugins.empty() || lastTime != t || lastW != rw || lastH != rh || lastCamera != camera || visible != previous) {
            playClips(*renderer,map,frame,t);
            renderer->sync(visible);
            rt.renderHooks(*renderer,map,nullptr);
            stats = renderer->draw(camera, rw, rh, t);
            captureStats();
            rt.renderHooks(*renderer,map,&stats);
            drawCanvas(*renderer,frame,rw,rh);
            lastTime = t;
            lastCamera = camera;
            lastW = rw;
            lastH = rh;
            previous = std::move(visible);
        }
        SetCursorScreenPos(at);
        ImGui::Image((ImTextureID)renderer->preview(), {imgW, imgH}, {0, 1}, {1, 0});
        overlayRig(at,imgW,imgH);
        bool hover = IsItemHovered();
        auto dl = GetWindowDrawList();
        if (grid)
            for (int j = 1; j <= 2; j++) {
                dl->AddLine({at.x + imgW * j / 3, at.y}, {at.x + imgW * j / 3, at.y + imgH},
                            IM_COL32(255, 255, 255, 80));
                dl->AddLine({at.x, at.y + imgH * j / 3}, {at.x + imgW, at.y + imgH * j / 3},
                            IM_COL32(255, 255, 255, 80));
            }
        auto caption = p.captions(t);
        if (!caption.empty()) {
            ImVec2 wh = CalcTextSize(caption.c_str());
            float x = at.x + (imgW - wh.x) / 2, y = at.y + imgH * .94f - wh.y * .5f;
            dl->AddText({x + 1, y + 1}, IM_COL32_BLACK, caption.c_str());
            dl->AddText({x, y}, IM_COL32_WHITE, caption.c_str());
        }
        if (hover) {
            auto &io = GetIO();
            V dir = glm::normalize(camera.target - camera.eye);
            if (IsMouseDown(1)) {
                follow = false;
                playing = false;
                float yaw = std::atan2(dir.x, -dir.z) + io.MouseDelta.x * .005f;
                float pitch = std::clamp(std::asin(dir.y) - io.MouseDelta.y * .005f, -1.5f, 1.5f);
                dir = V(std::sin(yaw) * std::cos(pitch), std::sin(pitch), -std::cos(yaw) * std::cos(pitch));
                V up{0, 1, 0};
                camera.eye += std::min(io.DeltaTime, .12f) * (io.KeyShift ? 15.f : 4.f) *
                              (dir * float(IsKeyDown(ImGuiKey_W) - IsKeyDown(ImGuiKey_S)) +
                               glm::normalize(glm::cross(dir, up)) *
                                   float(IsKeyDown(ImGuiKey_D) - IsKeyDown(ImGuiKey_A)) +
                               up * float(IsKeyDown(ImGuiKey_E) - IsKeyDown(ImGuiKey_Q)));
                camera.target = camera.eye + dir * 10.f;
            }
            if (io.MouseWheel != 0) {
                follow = false;
                playing = false;
                camera.eye += dir * io.MouseWheel;
                camera.target += dir * io.MouseWheel;
            }
        }
        if (hover && IsMouseClicked(0) && !(inspect == 0 && ImGuizmo::IsOver())) {
            auto pointer = GetIO().MousePos;
            auto vp = glm::perspective(glm::radians(camera.fov), imgW / imgH, .09f, 1400.f) *
                      glm::lookAt(camera.eye, camera.target, V(0, 1, 0));
            auto v = glm::inverse(vp) *
                     glm::vec4((pointer.x - at.x) * 2 / imgW - 1, 1 - (pointer.y - at.y) * 2 / imgH, .5f, 1);
            V ray = glm::normalize(V(v) / v.w - camera.eye);
            float best = 1.e7f;
            int pick = -1;
            for (const auto &item : frame.actors) {
                if (!item.enabled || item.source < 0)
                    continue;
                auto base = glm::translate(worldOf(frame.actors, item.id), -item.pivot);
                for (const auto &b : map.batches)
                    if (b.source == item.source) {
                        for (size_t j = 0; j < (item.single ? 1 : b.transforms.size()); j++) {
                            auto m = item.single ? base : base * b.transforms[j];
                            V d = V(m * glm::vec4(b.center, 1)) - camera.eye;
                            float radius = b.radius * std::max({glm::length(V(m[0])), glm::length(V(m[1])),
                                                                glm::length(V(m[2]))});
                            float front = glm::dot(d, ray);
                            if (front <= 0 || front - radius >= best || glm::length(d - ray * front) > radius)
                                continue;
                            auto inv = glm::inverse(m);
                            V origin = V(inv * glm::vec4(camera.eye, 1)), dir = V(inv * glm::vec4(ray, 0));
                            for (size_t k = 0; k < b.indices.size(); k += 3) {
                                auto vert = [&](int i) { return b.vertices[b.indices[k + i]].p; };
                                auto p0 = vert(0);
                                auto u = vert(1) - p0, bv = vert(2) - p0;
                                auto h = glm::cross(dir, bv);
                                float a = glm::dot(u, h);
                                if (std::abs(a) < .000001f)
                                    continue;
                                auto q = origin - p0;
                                float r = glm::dot(q, h) / a;
                                if (r < 0 || r > 1)
                                    continue;
                                auto g = glm::cross(q, u);
                                float z = glm::dot(dir, g) / a;
                                if (z < 0 || z + r > 1)
                                    continue;
                                float dist = glm::dot(bv, g) / a;
                                if (dist > .09f && dist < best) {
                                    best = dist;
                                    pick = item.id;
                                }
                            }
                        }
                    }
            }
            if (pick > 0)
                choose(pick);
        }
        auto a = p.find(selected);
        if (a && inspect == 0 && freePose && !playing) {
            auto view = glm::lookAt(camera.eye, camera.target, V(0, 1, 0)),
                 proj = glm::perspective(glm::radians(camera.fov), imgW / imgH, .09f, 1400.f);
            auto world = worldOf(p.actors, a->id);
            ImGuizmo::SetDrawlist();
            ImGuizmo::SetRect(at.x, at.y, imgW, imgH);
            ImGuizmo::OPERATION op[] = {ImGuizmo::TRANSLATE, ImGuizmo::ROTATE, ImGuizmo::SCALE};
            V amount = V(mode == 1 ? 15.f : increment);
            if (ImGuizmo::Manipulate(&view[0][0], &proj[0][0], op[mode],
                                     local ? ImGuizmo::LOCAL : ImGuizmo::WORLD, &world[0][0], nullptr,
                                     snap ? &amount.x : nullptr)) {
                if (!drag)
                    mark();
                drag = true;
                auto m = glm::inverse(worldOf(p.actors, a->parent)) * world;
                auto &tr = a->transform;
                ImGuizmo::DecomposeMatrixToComponents(&m[0][0], &tr.position.x, &tr.rotation.x, &tr.scale.x);
                tr.scale = glm::max(tr.scale, V(.001));
            }
        }
        if (!IsMouseDown(0))
            drag = false;
        SetCursorPos({14, GetWindowHeight() - 27});
        TextColored(dim, "%d x %d   /   %zu draws   /   %zu triangles", rw, rh, stats.draws, stats.triangles);
        if (GetWindowWidth() > 690) {
            SameLine(GetWindowWidth() - 231);
            TextColored(dim, "RMB + WASD to navigate");
        }
        End();
    }
    bool transformUI(Transform &tr) {
        bool edit = DragFloat3("Position", &tr.position.x, .05f);
        edit |= DragFloat3("Rotation", &tr.rotation.x, .5f);
        edit |= DragFloat3("Scale", &tr.scale.x, .01f, .001f, 100.f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
        return edit;
    }
    bool cameraUI(Camera &c) {
        bool changed = DragFloat3("Position", &c.eye.x, .05f);
        changed |= DragFloat3("Target", &c.target.x, .05f);
        changed |= SliderFloat("FOV", &c.fov, 8, 110, "%.1f deg");
        Separator();
        if (outdoor) {
            title("WEATHER");
            auto &a = c.sky;
            changed |= SliderFloat("Hour", &a.hour, 0, 24, "%.2f");
            changed |= SliderFloat("Rain", &a.rain, 0, 1, "%.2f");
            changed |= SliderFloat("Fog", &a.fog, 0, 1, "%.2f");
            changed |= SliderFloat("Snow", &a.snow, 0, 1, "%.2f");
            changed |= SliderFloat("Wetness", &a.wet, 0, 1, "%.2f");
            changed |= SliderFloat("Snow cover", &a.cover, 0, 1, "%.2f");
            Separator();
        }
        if (CollapsingHeader("Graphics")) {
            auto &o=c.graphics;
            int preset=o.quality+1;
            if(Combo("Quality",&preset,"Default\0Low\0Medium\0High\0Ultra\0Cinematic\0")){
                o.quality=preset-1;
                changed=true;
            }
            changed |= Checkbox("Volumetric fog",&o.volumetricFog);
            changed |= SliderFloat("Fog extinction",&o.fogDensity,0.f,.2f,"%.4f /m");
            changed |= SliderFloat("Fog anisotropy",&o.fogAnisotropy,-.9f,.9f);
            changed |= Checkbox("Local fog volumes",&o.fogVolumes);
            changed |= Checkbox("Shadowed fog",&o.fogShadows);
            changed |= Checkbox("Fog history",&o.fogTemporal);
            changed |= Combo("Fog output",&o.fogDebug,"Composite\0Transmission\0Scattering\0");
            changed |= Checkbox("Glass transmission",&o.transmission);
            changed |= SliderInt("Ordered transparency layers",&o.transparencyLayers,0,8);
            changed |= Checkbox("Surface precipitation",&o.precipitation.enabled);
            changed |= SliderFloat("Temperature",&o.precipitation.temperature,-30,55,"%.1f C");
            changed |= Checkbox("Rain and snow particles",&o.precipitation.particles);
            changed |= Checkbox("Splash and ripple impacts",&o.precipitation.impacts);
            changed |= Checkbox("Local lights on precipitation",&o.precipitation.lighting);
            changed |= Checkbox("Physical sky (outdoor)",&o.physicalSky);
            changed |= Checkbox("Volumetric clouds",&o.volumetricClouds);
            changed |= SliderFloat("Cloud cover",&o.cloudCover,0,1);
            changed |= Checkbox("Cloud shadows",&o.cloudShadows);
            changed |= Checkbox("Cloud history",&o.cloudHistory);
            changed |= SliderFloat("Cloud density",&o.clouds,0,2);
            changed |= SliderFloat("Wind",&o.wind,0,8);
            changed |= Checkbox("Vegetation wind and leaf shading",&o.vegetation);
            changed |= Checkbox("Motion blur",&o.motionBlur);
            if(o.motionBlur)changed |= SliderFloat("Shutter angle",&o.shutterAngle,0,360,"%.0f degrees");
            changed |= Checkbox("Thin lens depth of field",&o.depthOfField);
            if(o.depthOfField) {
                changed |= SliderFloat("Sensor height",&o.sensorHeight,4,70,"%.1f mm");
                changed |= SliderFloat("Lens aperture",&o.metering.aperture,.5f,64,"f/%.1f",ImGuiSliderFlags_Logarithmic);
            }
            if(o.depthOfField || o.motionBlur)
                changed |= Combo("Lens view",&o.lensDebug,"Image\0Shutter displacement\0Focus planes\0");
            changed |= Checkbox("Multiscale lens bloom",&o.lensBloom);
            if(o.lensBloom) {
                changed |= SliderFloat("Bloom threshold",&o.bloomThreshold,.01f,32,"%.2f",ImGuiSliderFlags_Logarithmic);
                changed |= SliderFloat("Horizontal stretch",&o.bloomStretch,1,2.5f);
                changed |= Checkbox("Isolate scattered light",&o.bloomDebug);
            }
            auto &meter=o.metering;
            changed |= Combo("Exposure model",&meter.mode,"Legacy\0Calibrated\0Physical EV100\0Automatic\0");
            if(meter.mode) {
                if(meter.mode==2) {
                    changed |= SliderFloat("Aperture",&meter.aperture,.5f,64,"f/%.1f",ImGuiSliderFlags_Logarithmic);
                    changed |= SliderFloat("Shutter",&meter.shutter,.00001f,60,"%.5f s",ImGuiSliderFlags_Logarithmic);
                    changed |= SliderFloat("ISO",&meter.iso,1,204800,"%.0f",ImGuiSliderFlags_Logarithmic);
                }
                if(meter.mode==3) {
                    changed |= SliderFloat("Adapt to dark",&meter.rise,.01f,20);
                    changed |= SliderFloat("Adapt to light",&meter.fall,.01f,20);
                }
                changed |= SliderFloat("Local exposure",&meter.local,0,1);
                changed |= Combo("Colour LUT",&meter.look,"None\0Amber\0Cool\0");
                changed |= Checkbox("Export HDR PNG",&meter.hdr);
                if(meter.hdr) {
                    changed |= SliderFloat("Display peak",&meter.peak,400,10000,"%.0f nit");
                    changed |= SliderFloat("Diffuse white",&meter.white,80,400,"%.0f nit");
                }
            }
            changed |= Combo("Anti-aliasing",&o.antialias,"Preset\0Off\0FXAA\0SMAA (analytic)\0Temporal HDR\0Temporal upscale\0");
            if(!o.antialias)changed |= Checkbox("TAA (High+)",&o.taa);
            if(o.antialias==5)changed |= SliderFloat("Shading scale",&o.renderScale,.5f,1.f);
            if(o.antialias>=4 || (!o.antialias && o.taa))
                changed |= Combo("Temporal view",&o.temporalDebug,"Composite\0Velocity\0Rejection and reactive mask\0");
            changed |= SliderFloat("TAA sharpness",&o.sharpen,0,.7f);
            changed |= Checkbox("Material decals",&o.decals);
            if(o.decals)changed |= Combo("Decal view",&o.decalDebug,"Shaded\0Coverage\0Normals\0Roughness, metal, coverage\0");
            changed |= SliderFloat("Terrain range",&o.terrainRange,0,128,"%.1f");
            changed |= Checkbox("Triplanar terrain",&o.terrainTriplanar);
            changed |= Checkbox("Terrain height blending",&o.terrainHeights);
            changed |= Checkbox("Stream texture tiles",&o.streamTextures);
            changed |= SliderInt("Tile anisotropy",&o.tileAnisotropy,1,8);
            changed |= Combo("Texture view",&o.tileDebug,"Shaded\0Mip level\0Residency\0");
            changed |= Checkbox("Stream cluster detail",&o.streamGeometry);
            if(o.streamGeometry)changed |= Combo("Geometry view",&o.geometryDebug,"Shaded\0Clusters\0Triangles\0Selected LOD\0Residency\0");
            changed |= SliderFloat("Mesh error budget",&o.meshError,0,8,"%.2f px");
            changed |= Checkbox("Horizon ambient occlusion",&o.horizonAO);
            if(o.horizonAO) {
                changed |= Checkbox("Temporal AO",&o.aoHistory);
                changed |= Checkbox("Occlude indirect specular",&o.aoSpecular);
                changed |= Combo("Occlusion view",&o.aoDebug,"Image\0Visibility\0Bent normals\0Specular visibility\0Raw visibility\0");
            }
            changed |= SliderFloat("Occlusion",&o.ao,0,2);
            changed |= SliderFloat("AO radius",&o.radius,.05f,4,"%.2f m");
            changed |= SliderFloat("Contrast",&o.contrast,.5f,1.5f);
            changed |= SliderFloat("Vignette",&o.vignette,0,1.5f);
            changed |= SliderFloat("Turbidity",&o.water,.1f,4);
            auto &waterOptions=o.interfaceWater;
            changed |= Checkbox("Physical water interface",&waterOptions.enabled);
            changed |= Checkbox("Contact foam",&waterOptions.foam);
            changed |= DragFloat("Surface height",&waterOptions.level,.02f);
            changed |= SliderFloat("Water IOR",&waterOptions.ior,1,1.6f);
            changed |= Combo("Wave model",&waterOptions.waveMode,"Ripples\0Coastal Gerstner\0Open ocean FFT\0");
            if(waterOptions.waveMode)changed |= Checkbox("Solar caustics",&waterOptions.caustics);
            if(waterOptions.waveMode==2) {
                changed |= SliderFloat("Ocean wind",&waterOptions.windSpeed,1,24,"%.1f m/s");
                changed |= SliderAngle("Wind direction",&waterOptions.windHeading);
            }
            changed |= SliderFloat("Wave amplitude",&waterOptions.waves,0,2);
            changed |= DragFloat3("Water extinction",waterOptions.extinction.data(),.002f,0,5,"%.3f /m",ImGuiSliderFlags_AlwaysClamp);
            changed |= ColorEdit3("Deep colour",waterOptions.scattering.data(),ImGuiColorEditFlags_Float);
            changed |= Combo("Water view",&waterOptions.debug,"Composite\0Fresnel\0Path length\0Foam\0");
            changed |= Combo("Sun shadows",&o.sunFilter,"Preset\0Hard\0PCSS\0");
            changed |= SliderFloat("Sun radius",&o.sunRadius,.0005f,.06f,"%.4f rad");
            changed |= SliderFloat("Normal bias",&o.sunNormalBias,0.f,2.f,"%.2f texels");
            changed |= SliderFloat("Depth bias",&o.sunDepthBias,0.f,1.f,"%.2f texels");
            changed |= Checkbox("Show cascades",&o.shadowDebug);
            changed |= Checkbox("Contact shadows",&o.contactShadows);
            changed |= SliderFloat("Contact reach",&o.contactDistance,.02f,1.f,"%.2f m");
            changed |= Checkbox("Contact visibility",&o.contactDebug);
            changed |= Checkbox("Local shadows",&o.localShadows);
            changed |= Checkbox("Filter local shadows",&o.softLocalShadows);
            int height=int(o.heightLimit);
            if(Combo("Relief",&height,"Flat\0Normal\0Parallax\0Displaced\0")){
                o.heightLimit=HeightMode(height);
                changed=true;
            }
            changed |= Checkbox("Relief shadows",&o.heightShadows);
            changed |= Checkbox("Wet road interface",&o.hybridRoad);
            changed |= Checkbox("Road mirror",&o.planarRoad);
            changed |= Checkbox("Puddle coverage",&o.roadDebug);
            changed |= Checkbox("Ray reflections (opaque solids)",&o.rayReflections);
            changed |= Checkbox("Denoise world rays",&o.rayDenoise);
            changed |= Checkbox("Screen reflections",&o.screenReflections);
            changed |= Checkbox("Reflection history",&o.reflectionHistory);
            changed |= Checkbox("Reflection confidence",&o.reflectionDebug);
            changed |= Checkbox("Local reflections",&o.localReflections);
            changed |= Checkbox("Box projection",&o.boxProjection);
            changed |= Checkbox("GGX sky filter",&o.filteredIBL);
            changed |= Checkbox("Multiple scattering",&o.multipleScattering);
            changed |= Checkbox("Layered coat",&o.layeredCoat);
            changed |= Checkbox("Metal flakes",&o.flakes);
            changed |= Checkbox("Anisotropy and sheen",&o.fabric);
            changed |= Checkbox("Subsurface diffusion",&o.diffusion);
            Text("CPU submission %.2f ms",stats.cpuMs);
            if(stats.gpuMs>=0) Text("GPU %.2f ms",stats.gpuMs);
        }
        title("LENS & COLOR");
        auto &g = c.grade;
        changed |= SliderFloat("Exposure", &g.exposure, -3, 3, "%.2f EV");
        changed |= SliderFloat("Warmth", &g.warmth, -1, 1, "%.2f");
        changed |= SliderFloat("Saturation", &g.saturation, 0, 2, "%.2f");
        changed |= SliderFloat("Bloom", &g.bloom, 0, 4, "%.2f");
        changed |= SliderFloat("Focus", &g.focus, .1, 150, "%.3f m", ImGuiSliderFlags_Logarithmic);
        changed |= SliderFloat("Defocus", &g.blur, 0, 20, "%.1f px");
        changed |= SliderFloat("Matte", &g.bars, 0, .25f, "%.3f");
        changed |= SliderFloat("Fade", &g.fade, 0, 1, "%.2f");
        return changed;
    }
    bool openMaterial=false;
    bool surfaceEditor(int source) {
        bool changed=false;
        std::map<int,const Batch*> unique;
        for(const auto &b:map.batches)if(b.source==source && b.materialId>=0)unique.emplace(b.materialId,&b);
        for(auto &[id,b]:unique) {
            PushID(id);
            if(openMaterial)SetNextItemOpen(true,ImGuiCond_Once);
            if(CollapsingHeader(("Surface / "+b->name).c_str())) {
                if(openMaterial){SetScrollHereY(0);openMaterial=false;}
                auto it=std::find_if(p.materials.begin(),p.materials.end(),[&](auto &e){return e.id==id;});
                auto e=it==p.materials.end()?MaterialEdit::from(*b):*it;
                TextDisabled("Shared material %d",id);
                bool edit=ColorEdit3("Base",&e.base.x,ImGuiColorEditFlags_Float);
                edit|=Checkbox("Unlit",&e.unlit);
                if(!e.unlit) {
                    edit|=SliderFloat("Metal",&e.metallic,0,1);
                    edit|=SliderFloat("Roughness",&e.roughness,0,1);
                    edit|=SliderFloat("IOR",&e.ior,1,3);
                    edit|=SliderFloat("Normal",&e.normalScale,0,3);
                    edit|=SliderFloat("Occlusion",&e.occlusion,0,1);
                    edit|=SliderFloat("Coat",&e.coat,0,1);
                    edit|=SliderFloat("Coat width",&e.coatRoughness,0,1);
                    edit|=SliderFloat("Anisotropy",&e.anisotropy,0,1);
                    edit|=SliderAngle("Rotation",&e.rotation,-180,180);
                    edit|=ColorEdit3("Sheen",&e.sheen.x,ImGuiColorEditFlags_Float);
                    edit|=SliderFloat("Fuzz width",&e.sheenRoughness,0,1);
                    edit|=SliderFloat("Scatter",&e.subsurface,0,1);
                    edit|=SliderFloat("Transmission",&e.transmission,0,1);
                    if(e.subsurface>0)edit|=SliderFloat("Radius",&e.radius,0,.2f,"%.4f m");
                    if(e.subsurface>0 || e.transmission>0) {
                        edit|=DragFloat("Thickness",&e.thickness,.001f,0,100,"%.4f m",ImGuiSliderFlags_AlwaysClamp);
                        edit|=DragFloat3("Extinction",&e.extinction.x,.1f,0,1000,"%.2f",ImGuiSliderFlags_AlwaysClamp);
                    }
                }
                int mode=int(e.mode);
                edit|=Combo("Coverage",&mode,"Opaque\0Mask\0Blend\0");
                e.mode=AlphaMode(mode);
                if(e.mode!=AlphaMode::Opaque)edit|=SliderFloat("Opacity",&e.alpha,0,1);
                if(e.mode==AlphaMode::Mask)edit|=SliderFloat("Cutoff",&e.cutoff,0,1);
                if(it!=p.materials.end() && button("Restore imported surface")) {
                    p.materials.erase(it);
                    changed=true;
                } else if(edit) {
                    if(it==p.materials.end())p.materials.push_back(e);
                    else *it=e;
                    changed=true;
                }
            }
            PopID();
        }
        return changed;
    }
    bool inspectScriptComponents(int id) {
        if(p.gameData=="{}")return false;
        auto data=game::Json::parse(p.gameData);
        if(!data.contains("entities"))return false;
        bool dirtyProps=false;
        auto lib=data.value("prefabs",game::Json::object());
        for(auto &entry:data.at("entities")){
            auto entity=game::instantiate(lib,entry);
            if(entity.value("actor",0)!=id || !entity.at("components").contains("Script"))continue;
            const auto &spec=entity.at("components").at("Script");
            auto uuid=entity.at("uuid").get<std::string>();
            PushID(uuid.c_str());
            Separator();
            Text("Lua / %s",spec.at("module").get_ref<const std::string&>().c_str());
            TextDisabled("%.12s",uuid.c_str());
            auto props=spec.value("properties",game::Json::object());
            for(auto &[key,value]:props.items()){
                bool altered=false;
                if(value.is_boolean()){
                    bool b=value.get<bool>();
                    if(Checkbox(key.c_str(),&b)){value=b;altered=true;}
                }else if(value.is_number_integer()){
                    int n=value.get<int>();
                    if(InputInt(key.c_str(),&n)){value=n;altered=true;}
                }else if(value.is_number()){
                    float f=value.get<float>();
                    if(DragFloat(key.c_str(),&f,.05f)){value=f;altered=true;}
                }else if(value.is_string()){
                    auto text=value.get<std::string>();
                    if(InputText(key.c_str(),&text)){value=text;altered=true;}
                }
                if(altered){
                    entry["components"]["Script"]["properties"][key]=value;
                    dirtyProps=true;
                }
            }
            PopID();
        }
        if(!dirtyProps)return false;
        auto copy=p;
        copy.gameData=data.dump();
        if(!rt.compileProject(copy))return false;
        p.gameData=copy.gameData;
        return true;
    }
    void inspector() {
        panel("##inspector", W - R, T + 2, R, H - T - B - 4, true);
        title("INSPECTOR");
        SameLine();
        TextColored(dim, " /  %s",
                    inspect == 0   ? "Object"
                    : inspect == 1 ? "Camera"
                    : inspect == 2 ? "Cue"
                                   : "Motion");
        Separator();
        PushItemWidth(-89);
        Project before = p;
        bool changed = false;
        if (inspect == 0) {
            if (auto *a = p.find(selected)) {
                changed |= InputText("Name", &a->name);
                changed |= Checkbox("Visible", &a->enabled);
                SameLine();
                TextColored(dim, "ID %d", a->id);
                Checkbox("Preserve world pose", &keepWorld);
                if (BeginCombo("Parent",
                               a->parent && p.find(a->parent) ? p.find(a->parent)->name.c_str() : "Scene")) {
                    if (Selectable("Scene")) {
                        if(reparent(p.actors,selected,0,keepWorld))changed=true;
                        else rt.log("Cannot preserve world pose with shear");
                    }
                    for (auto &par : p.actors)
                        if (par.id != selected) {
                            PushID(par.id);
                            if (Selectable(par.name.c_str(), par.id == a->parent)) {
                                if (!reparent(p.actors, selected, par.id, keepWorld))
                                    rt.log("Invalid parent or pose cannot preserve shear");
                                else
                                    changed = true;
                            }
                            PopID();
                        }
                    EndCombo();
                }
                Separator();
                changed |= inspectScriptComponents(selected);
                title("TRANSFORM");
                changed |= transformUI(a->transform);
                if (changed) {
                    freePose = true;
                    playing = false;
                }
                if (button("Key pose"))
                    poseKey(*a);
                SameLine();
                if (button("Reset")) {
                    a->transform = {a->pivot};
                    changed = true;
                }
                Separator();
#ifdef GAZE_PHYSICS
                if(CollapsingHeader("Rigid body")){
                    auto& b=a->collider;
                    if(a->parent)faint("Detach from parent to simulate");
                    changed |= Combo("Body",&b.mode,"Disabled\0Static\0Dynamic\0Kinematic\0");
                    if(b.mode){
                        changed |= Combo("Shape",&b.shape,"Box\0Sphere\0Cylinder\0Capsule\0");
                        changed |= DragFloat3("Half size",&b.half.x,.01f,.005f,1000,"%.3f",ImGuiSliderFlags_AlwaysClamp);
                        if(b.shape)faint("X radius, Y half cylinder length");
                        changed |= DragFloat("Mass (kg)",&b.mass,.1f,.01f,100000,"%.2f",ImGuiSliderFlags_AlwaysClamp);
                        changed |= SliderFloat("Friction",&b.friction,0,2);
                        changed |= SliderFloat("Restitution",&b.bounce,0,1);
                        changed |= SliderFloat("Damping",&b.damping,0,1);
                        changed |= SliderInt("Group bits",&b.group,0,255);
                        changed |= SliderInt("Mask bits",&b.mask,0,255);
                        changed |= Checkbox("Sensor",&b.sensor);
                        SameLine();changed |= Checkbox("CCD",&b.ccd);
                    }
                }
                if(changed)rt.reset();
#endif
                title("MATERIAL");
                changed |= ColorEdit3("Tint", &a->tint.x, ImGuiColorEditFlags_Float);
                changed |= SliderFloat("Roughness", &a->rough, -.75, .75, "%.2f");
                changed |= surfaceEditor(a->source);
                DragFloat("Snap step", &increment, .01f, .01f, 10.f);
                Separator();
                Checkbox("Delete children too", &deleteTree);
                if (button("Duplicate"))
                    copyActor(selected);
                SameLine();
                if (button("Delete")) {
                    mark();
                    if(deleteTree)p.eraseTree(selected); else p.erase(selected);
                    selected = -1;
                    motion = -1;
                }
            } else
                faint("Select a scene object");
        } else if (inspect == 1) {
            if (button("Capture key", true))
                addShot();
            SameLine();
            if (button("Free camera")) {
                playing = false;
                follow = false;
            }
            if (!follow) {
                cameraUI(camera);
            } else if (shot >= 0 && shot < int(p.shots.size())) {
                auto &s = p.shots[shot];
                changed |= InputText("Shot", &s.label);
                changed |=
                    DragFloat("Time", &s.time, .01f, 0, p.duration, "%.3f s", ImGuiSliderFlags_AlwaysClamp);
                changed |= Combo("Curve", &s.ease, curves);
                changed |= cameraUI(s.camera);
                if (changed)
                    seek(s.time);
                if (button("Go to key"))
                    seek(s.time);
                SameLine();
                BeginDisabled(p.shots.size() < 2);
                if (button("Remove key")) {
                    mark();
                    p.shots.erase(p.shots.begin() + shot);
                    shot = 0;
                }
                EndDisabled();
            }
        } else if (inspect == 2 && cue >= 0 && cue < int(p.cues.size())) {
            auto &c = p.cues[cue];
            changed |= DragFloat("Start", &c.time, .01, 0, p.duration, "%.3f", ImGuiSliderFlags_AlwaysClamp);
            changed |=
                DragFloat("Length", &c.duration, .01, 0, p.duration, "%.3f", ImGuiSliderFlags_AlwaysClamp);
            changed |= InputText("Event", &c.event);
            faint("Subtitle");
            changed |= InputTextMultiline("##subtitle", &c.text, {-1, 125});
            if (changed) {
                seek(c.time);
                rt.reset();
            }
            if (button("Remove cue")) {
                mark();
                p.cues.erase(p.cues.begin() + cue);
                cue = -1;
                inspect = 1;
            }
        } else if (inspect == 3 && motion >= 0 && motion < int(p.motion.size())) {
            auto &k = p.motion[motion];
            if (auto *a = p.find(k.actor))
                title(a->name.c_str());
            changed |= DragFloat("Time", &k.time, .01f, 0, p.duration, "%.3f", ImGuiSliderFlags_AlwaysClamp);
            changed |= Combo("Curve", &k.ease, curves);
            changed |= transformUI(k.pose);
            if (changed)
                seek(k.time);
            if (button("Remove pose")) {
                mark();
                p.motion.erase(p.motion.begin() + motion);
                motion = -1;
                inspect = 0;
            }
        }
        if (changed) {
            if (!editing)
                history.push(before);
            dirty = true;
        }
        editing = IsAnyItemActive() && (changed || editing);
        PopItemWidth();
        End();
    }
    bool editing = false;
    void timeline() {
        panel("##sequence", 0, H - B, W, B);
        title("SEQUENCE");
        SameLine();
        TextColored(dim, " /  %s", p.title.c_str());
        SameLine(285);
        if (button("|<")) {
            seek(0);
            rt.reset();
        }
        SameLine();
        if (button("<"))
            seek(t - 1.f / p.fps);
        SameLine();
        if (button(gameProject() ? "Run  F5" : playing ? "Pause" : "Play", true, 76))
            play();
        SameLine();
        if (button(">"))
            seek(t + 1.f / p.fps);
        SameLine();
        if (button("Stop")) {
            seek(0);
            rt.reset();
        }
        SameLine();
        Checkbox("Loop", &loop);
        SameLine();
        SetNextItemWidth(78);
        DragFloat("##speed", &speed, .01f, .1f, 4, "%.2fx", ImGuiSliderFlags_AlwaysClamp);
        SameLine();
        TextColored(mint, "%05.2f / %.2f s", t, p.duration);
        if(tab==8 && !p.effects.empty()) {
            SameLine(W-344);
            Checkbox("Graph",&graphOpen);
        }
        SameLine(W - 248);
        if (button("+ Camera")) {
            tab = 0;
            addShot();
        }
        SameLine();
        if (button("+ Cue")) {
            tab = 0;
            addCue();
        }
        Separator();
        if(tab==8 && graphOpen && !p.effects.empty()) {
            graph(p.effects.at(std::clamp(emitter,0,int(p.effects.size())-1)));
            End();return;
        }
        auto dl = GetWindowDrawList();
        auto origin = GetCursorScreenPos();
        float left = 154, top = origin.y + 23, span = W - left - 26, row = (B - 91) / 3;
        float unit = span / p.duration;
        int ticks = std::max(2, std::min(int(span / 63), int(std::ceil(p.duration))));
        for (int i = 0; i <= ticks; i++) {
            float x = left + span * i / ticks;
            dl->AddLine({x, origin.y + 17}, {x, top + row * 3}, IM_COL32(54, 63, 79, 255));
            char buf[32];
            std::snprintf(buf, sizeof buf, "%.1f", p.duration * i / ticks);
            dl->AddText({x - 10, origin.y}, GetColorU32(dim), buf);
        }
        const char *labels[] = {"Camera", "Motion", "Dialog / events"};
        ImU32 colors[] = {IM_COL32(91, 223, 191, 255), IM_COL32(158, 147, 250, 255),
                          IM_COL32(243, 175, 102, 255)};
        for (int k = 0; k < 3; k++) {
            float y = top + k * row;
            dl->AddRectFilled({left, y + 2}, {left + span, y + row - 2}, IM_COL32(32, 39, 52, 215), 4);
            dl->AddCircleFilled({21, y + row * .5f}, 4, colors[k]);
            dl->AddText({35, y + row * .5f - 8}, GetColorU32(white), labels[k]);
        }
        SetCursorScreenPos({left - 7, origin.y});
        InvisibleButton("##seek", {span + 14, top + 3 * row - origin.y});
        auto mouse = GetIO().MousePos;
        if (IsItemActive()) {
            float time = std::clamp((mouse.x - left) / unit, 0.f, p.duration);
            if (IsItemActivated()) {
                float near = 9 / unit;
                int track = int(std::floor((mouse.y - top) / row));
                grab = -1;
                if (track == 0)
                    for (int j = 0; j < int(p.shots.size()); j++)
                        if (std::abs(p.shots[j].time - time) < near) {
                            near = std::abs(p.shots[j].time - time);
                            shot = j;
                            inspect = 1;
                            grab = 0;
                            tab = 0;
                        }
                if (track == 1)
                    for (int j = 0; j < int(p.motion.size()); j++)
                        if (std::abs(p.motion[j].time - time) < near) {
                            near = std::abs(p.motion[j].time - time);
                            motion = j;
                            selected = p.motion[j].actor;
                            inspect = 3;
                            grab = 1;
                            tab = 0;
                        }
                if (track == 2)
                    for (int j = 0; j < int(p.cues.size()); j++)
                        if (time >= p.cues[j].time - near && time <= p.cues[j].time + p.cues[j].duration) {
                            cue = j;
                            inspect = 2;
                            tab = 0;
                            if (std::abs(time - p.cues[j].time) < near)
                                grab = 2;
                        }
                if (grab != -1)
                    mark();
            }
            if (grab >= 0) {
                float &loc = grab == 0   ? p.shots[shot].time
                             : grab == 1 ? p.motion[motion].time
                                         : p.cues[cue].time;
                if (IsMouseDragging(0))
                    loc = std::clamp(std::round(time * p.fps) / p.fps, 0.f, p.duration);
                time = loc;
            }
            seek(time);
        }
        auto diamond = [&](float time, int track, bool hot) {
            float x = left + time * unit, y = top + row * (track + .5f), r = hot ? 8 : 6;
            dl->AddQuadFilled({x, y - r}, {x + r, y}, {x, y + r}, {x - r, y},
                              hot ? IM_COL32_WHITE : colors[track]);
        };
        for (int i = 0; i < int(p.shots.size()); i++) {
            auto &k = p.shots[i];
            float x = left + k.time * unit;
            float next = p.duration;
            for (auto &n : p.shots)
                if (n.time > k.time)
                    next = std::min(next, n.time);
            if ((next - k.time) * unit > 40) {
                dl->PushClipRect({x, top}, {left + next * unit - 8, top + row}, true);
                dl->AddRectFilled({x + 3, top + 4}, {left + next * unit, top + row - 4},
                                  IM_COL32(36, 84, 86, 255), 4);
                dl->AddText({x + 14, top + row * .5f - 8}, GetColorU32(white), k.label.c_str());
                dl->PopClipRect();
            }
            diamond(k.time, 0, i == shot && inspect == 1);
        }
        if (p.motion.empty())
            dl->AddText({left + 12, top + row * 1.5f - 8}, GetColorU32(dim),
                        "Select an object and use Key pose to animate it.");
        for (int i = 0; i < int(p.motion.size()); i++)
            diamond(p.motion[i].time, 1, i == motion && inspect == 3);
        for (int i = 0; i < int(p.cues.size()); i++) {
            auto &c = p.cues[i];
            float x = left + c.time * unit, y = top + row * 2,
                  end = std::min(left + span, x + c.duration * unit);
            if (end > x + 10) {
                dl->AddRectFilled({x, y + 4}, {end, y + row - 4}, IM_COL32(98, 66, 46, 255), 3);
                dl->PushClipRect({x, y}, {end, y + row}, true);
                dl->AddText({x + 11, y + row * .5f - 8}, GetColorU32(white), c.text.c_str());
                dl->PopClipRect();
            }
            diamond(c.time, 2, i == cue && inspect == 2);
        }
        float x = left + t * unit;
        dl->AddLine({x, origin.y + 16}, {x, top + row * 3}, IM_COL32(255, 131, 109, 255), 2);
        dl->AddTriangleFilled({x - 6, origin.y + 15}, {x + 6, origin.y + 15}, {x, origin.y + 24},
                              IM_COL32(255, 131, 109, 255));
        End();
    }
    int grab = -1;
    void console() {
        Separator();
        title("CONSOLE");
        SameLine();
        if (button("Clear"))
            rt.messages.clear();
        BeginChild("console", {0, 130});
        for (auto &text : rt.messages)
            TextWrapped("%s", text.c_str());
        if (GetScrollY() >= GetScrollMaxY() - 12)
            SetScrollHereY(1);
        EndChild();
    }
    bool inputSettings(){
        if(!gameProject() || !CollapsingHeader("GAME SETTINGS  /  Actions and defaults"))return false;
        auto data=game::Json::parse(p.gameData);
        auto config=game::Config::read(p);
        bool changed=InputText("Startup scene",&config.startup);
        changed|=SliderFloat("Stick dead zone",&config.deadzone,0,.85f);
        changed|=SliderFloat("Stick sensitivity",&config.sensitivity,.1f,3);
        changed|=SliderInt("Quality preset",&config.quality,0,4);
        changed|=SliderFloat("Effects volume",&config.volume,0,1);
        TextDisabled("Keyboard = GLFW codes, 400+ mouse, 500+ pad, 600-607 signed axes.");
        for(auto &[name,codes]:config.actions){
            PushID(name.c_str());
            TextUnformatted(name.c_str());
            for(size_t i=0;i<codes.size();i++){
                SameLine(i?0:180);PushID(int(i));
                SetNextItemWidth(88);
                changed|=DragInt("##code",&codes[i],1,32,607,"%d",ImGuiSliderFlags_AlwaysClamp);
                PopID();
            }
            SameLine();
            if(button("+")){codes.push_back(32);changed=true;}
            if(codes.size()>1){SameLine();if(button("-")){codes.pop_back();changed=true;}}
            PopID();
        }
        if(!changed)return false;
        data.update(game::Json{{"startup",config.startup},{"deadzone",config.deadzone},{"sensitivity",config.sensitivity},
            {"volume",config.volume},{"quality",config.quality},{"actions",config.actions}});
        auto copy=p;copy.gameData=data.dump();
        if(!rt.compileProject(copy))return false;
        p.gameData=copy.gameData;
        return true;
    }
    void workspace() {
        panel("##work", 0, T + 2, W, H - B - T - 4, true);
        if (tab == 1) {
            title("LUA 5.4  /  DIRECTOR");
            SetNextItemWidth(W * .38f);
            InputText("##scriptfile", &scriptfile);
            SameLine();
            if (button("Read")) {
                code = readText(scriptfile);
                scriptDirty = true;
            }
            SameLine();
            if (button("Write")) {
                if (fs::path(scriptfile).extension() != ".lua")
                    throw std::runtime_error("Choose a .lua filename");
                writeText(scriptfile, code);
                stamp = fs::last_write_time(scriptfile);
            }
            SameLine();
            if (button("Compile & apply", true))
                apply();
            SameLine();
            Checkbox("Watch file", &watch);
            SameLine();
            if (scriptDirty)
                TextColored(mint, "Draft");
            else
                faint("Applied");
            BeginChild("code", {W * .69f, std::max(190.f, H - T - B - 305)});
            if (InputTextMultiline("##code", &code, {-1, -1}, ImGuiInputTextFlags_AllowTabInput))
                scriptDirty = true;
            EndChild();
            SameLine();
            BeginChild("api", {0, std::max(190.f, H - T - B - 305)});
            title("SCRIPT API");
            TextWrapped("on_start()\non_event(tag, time)\non_frame(t, dt, "
                        "duration)\n\nposition(id)\nmove(id, x, y, z)\nrotate(id, x, y, z)\nscale(id, x, y, "
                        "z)\nvisible(id, bool)\ntint(id, r, g, b)\n\ncamera(x, y, z, tx, ty, tz, "
                        "fov)\noffset_camera(dx, dy, dz)\nweather(hour, rain, snow, fog, wet, "
                        "cover)\ngrade(name [, value])\nlog(message)\nfind_actor(name)   key_down(code)\nemitter(i, enabled [, x, y, z])\nfx_color(i, r, g, b)\nplay_clip(model, clip, speed)\nplugin(name, command, value)\nforce / impulse / raycast / velocity");
            EndChild();
            if (playing)
                frame = rt.evaluate(p, t);
        } else if (tab == 2) {
            title("NATIVE PLUGINS  /  ABI 1");
            TextWrapped(
                "Native plugins run with the permissions of this application. Load trusted libraries only.");
            SetNextItemWidth(W * .62f);
            InputText("##library", &plugin);
            SameLine();
            if (button("Load library", true))
                rt.load(plugin);
            for (size_t i = 0; i < rt.plugins.size(); i++) {
                auto &item = *rt.plugins[i];
                PushID(int(i));
                Separator();
                title(item.api->name);
                TextWrapped("%s", item.api->description ? item.api->description : "");
                if(item.hooks && item.hooks->panel) {
                    sdk::Panel tools{
                        [](const char *s){TextUnformatted(s);},
                        [](const char *s,float *v,float l,float h){return SliderFloat(s,v,l,h);},
                        [](const char *s){return button(s);}
                    };
                    item.hooks->panel(tools);
                }
                bool enabled = item.enabled;
                if (Checkbox("Enabled", &enabled)) {
                    item.toggle(enabled);
                    rt.reset();
                }
                SameLine();
                SetNextItemWidth(240);
                SliderFloat("Strength", &item.strength, 0, 2);
                SameLine();
                bool reload = button("Reload");
                SameLine();
                bool remove = button("Unload");
                PopID();
                if (remove || reload) {
                    auto path = item.file;
                    rt.plugins.erase(rt.plugins.begin() + i);
                    rt.reset();
                    if (reload)
                        rt.load(path);
                    break;
                }
            }
        } else if (tab == 3) {
            title("BUILD GAME  /  X64");
            SetNextItemWidth(W*.42f);
            InputText("##target",&buildPath);
            SameLine();
            auto buildGame=[&](bool windows) {
                if(scriptDirty)throw std::runtime_error("Apply Lua changes first");
                bundle(p,binaryDir,buildPath,windows,bundlePlugins?&rt:nullptr);
                rt.log("Built "+buildPath);
            };
            if(button("Build Windows",true))buildGame(true);
            SameLine();
            if(button("Build Linux"))buildGame(false);
            Checkbox("Include enabled native plugins (trusted, same OS only)",&bundlePlugins);
            faint("Choose a new folder. Start the build with Play.cmd or sh Play.sh.");
            Separator();
            title("DELIVER  /  PNG SEQUENCE");
            TextWrapped("Use an empty output directory. Frame 0 is the first camera sample. Captions are "
                        "exported separately.");
            SetNextItemWidth(W * .62f);
            InputText("Output folder", &folder);
            PushItemWidth(220);
            InputInt("Width", &width, 16);
            InputInt("Height", &height, 16);
            SliderInt("Frames per second", &renderFps, 1, 60);
            PopItemWidth();
            if (button("720p")) {
                width = 1280;
                height = 720;
            }
            SameLine();
            if (button("1080p")) {
                width = 1920;
                height = 1080;
            }
            SameLine();
            if (button("4K")) {
                width = 3840;
                height = 2160;
            }
            Text("Duration %.2f s    |    %d frames", p.duration, int(std::ceil(p.duration * renderFps)));
            if (button("Render sequence", true))
                job.begin(p, rt, folder, width, height, renderFps, 0, p.duration);
            TextWrapped("Encode MP4 with optional soundtrack using python tools/movie.py TAKE OUTPUT.mp4 "
                        "--audio SCORE.wav");
        } else {
            title("PROJECT");
            auto folder=fs::path("samples/game06");
            if(fs::is_directory(folder)){
                std::vector<fs::path> samples;
                for(auto &file:fs::directory_iterator(folder)){
                    if(!file.is_directory())continue;
                    auto sample=file.path()/(file.path().filename().string()+".gaze");
                    if(fs::is_regular_file(sample))samples.push_back(sample);
                }
                std::sort(samples.begin(),samples.end());
                BeginDisabled(dirty || scriptDirty);
                for(auto &sample:samples){
                    if(button(sample.stem().string().c_str())){
                        auto old=file;
                        file=sample.string();
                        try{load();t=0;tab=0;}catch(...){file=old;throw;}
                    }
                    SameLine();
                }
                NewLine();EndDisabled();
                if(dirty || scriptDirty)TextDisabled("Save or undo your changes before switching samples.");
            }
            SetNextItemWidth(W * .62f);
            InputText("File", &file);
            if (button("Open"))
                load();
            SameLine();
            if (button("Save to path", true))
                save();
            SameLine();
            if(button("New empty project")) {
                t=0;
                auto next=Project::empty();
                rebuild(next);
                mark();p=std::move(next);recover();
                file="studio/projects/Untitled.gaze";
            }
            SameLine();
            if (button("New Solis demo")) {
                auto next=Project::demo(Map("assets/Solis.glb"));
                rebuild(next);
                mark();
                p = std::move(next);
                recover();
                file = "studio/projects/Untitled.gaze";
            }
            Separator();
            Project before = p;
            PushItemWidth(360);
            bool edited = InputText("Title", &p.title);
            float minLen = .1f;
            for (auto &s : p.shots)
                minLen = std::max(minLen, s.time);
            for (auto &m : p.motion)
                minLen = std::max(minLen, m.time);
            for (auto &q : p.cues)
                minLen = std::max(minLen, q.time);
            edited |= DragFloat("Duration (s)", &p.duration, .1f, minLen, 3600, "%.2f",
                                ImGuiSliderFlags_AlwaysClamp);
            edited |= SliderInt("Timeline FPS", &p.fps, 1, 120);
            edited |= inputSettings();
            if (edited) {
                if (!editing)
                    history.push(before);
                dirty = true;
                renderFps = p.fps;
                t = std::min(t, p.duration);
            }
            editing = IsAnyItemActive() && (edited || editing);
            SliderFloat("Viewport render scale", &scaleFactor, .3f, 1.f);
            PopItemWidth();
            Text("Scene: %zu objects   /   %zu shots   /   %zu motion keys   /   %zu cues", p.actors.size(),
                 p.shots.size(), p.motion.size(), p.cues.size());
            if(gameProject())TextWrapped("F5  Run or stop game     F6  Pause / resume     F7  Single step while paused");
            else TextWrapped("Space  Play / Pause     Left / Right  Step     Ctrl+S  Save     Ctrl+Z / Y  Undo / "
                        "Redo     Ctrl+D  Duplicate");
            TextWrapped("Only applied Lua code is saved in the project. Plugins must be loaded separately.");
        }
        console();
        End();
    }
    void draw(float dt) {
        auto size = GetIO().DisplaySize;
        W = size.x;
        H = size.y;
        T = 52;
        B = std::clamp(H * .245f, 188.f, 252.f);
        L = std::clamp(W * .16f, 200.f, 270.f);
        R = std::clamp(W * .21f, 290.f, 360.f);
        if(!preview && !job.running && !GetIO().WantTextInput && IsKeyPressed(ImGuiKey_F5,false) && gameProject()){
            startPreview();return;
        }
        if(preview){previewUI(dt);return;}
        if (job.running) {
            panel("Exporting", 0, 0, W, H);
            title("EXPORTING FRAMES");
            ProgressBar(float(job.number) / job.total, {-1, 22});
            Text("Frame %d of %d", job.number, job.total);
            if (button("Cancel"))
                job.running = false;
            End();
            lastTime = -1;
            if (job.running)
                job.step(p,rt,*renderer,map);
            return;
        }
        if(!dropped.empty()){auto path=dropped;dropped.clear();addModel(path);}
        tick(dt);
        toolbar();
        if (tab == 0) {
            hierarchy();
            viewport();
            inspector();
        } else if(tab==7 || tab==8) {
            if(tab==7)assetsUI();else effectsUI();
            viewport();
        } else if(tab==9 || tab==10) {
            viewport();
            if(tab==9)curveTools();else profiler();
        } else workspace();
        timeline();
    }
};
} // namespace
int edit(GLFWwindow *win, std::unique_ptr<Renderer> &renderer, Map &map, Settings settings, Project &p, Runtime &rt, const fs::path &uiFile,
         const fs::path &project, int w, int h, const fs::path &exe, int page, float at) {
    IMGUI_CHECKVERSION();
    CreateContext();
    theme();
    if (win && !ImGui_ImplGlfw_InitForOpenGL(win, true))
        throw std::runtime_error("GLFW input initialization failed");
    if (!ImGui_ImplOpenGL3_Init("#version 450 core"))
        throw std::runtime_error("ImGui GL initialization failed");
    Editor editor(renderer,map,settings,p,rt,project,exe,at);
    if(win) {
        editor.gameWindow=win;
        glfwSetWindowUserPointer(win,&editor);
        glfwSetDropCallback(win,[](GLFWwindow *window,int n,const char **paths){
            if(n>0)static_cast<Editor*>(glfwGetWindowUserPointer(window))->dropped=paths[0];
        });
        rt.input=[win,&editor](int code){return !editor.playing || GetIO().WantTextInput?0.f:control(win,code);};
        rt.key=[win,&editor](int code){return editor.playing && !GetIO().WantTextInput && code>=32 && code<=GLFW_KEY_LAST && glfwGetKey(win,code)==GLFW_PRESS;};
    }
    if (page == 5 || page == 6) {
        editor.choose(editor.selected);
        editor.openMaterial=page==6;
    }
    else
        editor.tab = page;
    if(page==7)for(int i=0;i<int(map.tracks.size());i++)if(map.tracks[i].animation){editor.asset=i;break;}
    bool shot = !uiFile.empty();
    GLuint fbo = 0, tex = 0;
    if (shot) {
        glCreateFramebuffers(1, &fbo);
        glCreateTextures(GL_TEXTURE_2D, 1, &tex);
        glTextureStorage2D(tex, 1, GL_RGBA8, w, h);
        glNamedFramebufferTexture(fbo, GL_COLOR_ATTACHMENT0, tex, 0);
        if (glCheckNamedFramebufferStatus(fbo, GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            throw std::runtime_error("UI framebuffer failed");
    }
    bool closePrompt = false;
    do {
        if (win) {
            glfwPollEvents();
            glfwGetFramebufferSize(win, &w, &h);
            if (!w || !h) {
                glfwWaitEvents();
                continue;
            }
        }
        ImGui_ImplOpenGL3_NewFrame();
        if (win)
            ImGui_ImplGlfw_NewFrame();
        else {
            GetIO().DisplaySize = {float(w), float(h)};
            GetIO().DeltaTime = 1.f / 60;
        }
        NewFrame();
        ImGuizmo::BeginFrame();
        ImGuiErrorRecoveryState snapshot;
        ErrorRecoveryStoreState(&snapshot);
        try {
            editor.draw(GetIO().DeltaTime);
        } catch (const std::exception &e) {
            if (shot)
                throw;
            editor.preview.reset();
            editor.job.running = false;
            editor.playing = false;
            editor.watch = false;
            rt.log(e.what());
            editor.tab = 4;
            auto &io = GetIO();
            const bool was = io.ConfigErrorRecoveryEnableAssert;
            io.ConfigErrorRecoveryEnableAssert = false;
            ErrorRecoveryTryToRecoverState(&snapshot);
            io.ConfigErrorRecoveryEnableAssert = was;
        }
        if (win && glfwWindowShouldClose(win) && (editor.dirty || editor.scriptDirty)) {
            glfwSetWindowShouldClose(win, GLFW_FALSE);
            closePrompt = true;
        }
        if (closePrompt) {
            OpenPopup("Unsaved work");
            closePrompt = false;
        }
        if (BeginPopupModal("Unsaved work", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            TextUnformatted("There are unsaved changes or an unapplied Lua draft.");
            if (button("Keep editing", true))
                CloseCurrentPopup();
            SameLine();
            if (button("Discard and quit"))
                glfwSetWindowShouldClose(win, GLFW_TRUE);
            EndPopup();
        }
        Render();
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glViewport(0, 0, w, h);
        glClearColor(.035, .045, .06, 1);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(GetDrawData());
        if (shot) {
            std::vector<unsigned char> data(size_t(w) * h * 4);
            glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, data.data());
            stbi_flip_vertically_on_write(1);
            if (glGetError() != GL_NO_ERROR ||
                !stbi_write_png(uiFile.string().c_str(), w, h, 4, data.data(), 4 * w))
                throw std::runtime_error("Cannot save UI screenshot");
            break;
        }
        glfwSwapBuffers(win);
    } while (win && !glfwWindowShouldClose(win));
    glDeleteTextures(1, &tex);
    glDeleteFramebuffers(1, &fbo);
    ImGui_ImplOpenGL3_Shutdown();
    if (win) {
        glfwSetDropCallback(win,nullptr);
        glfwSetWindowUserPointer(win,nullptr);
        rt.input={};
        rt.key={};
        ImGui_ImplGlfw_Shutdown();
    }
    DestroyContext();
    return 0;
}
} // namespace gaze

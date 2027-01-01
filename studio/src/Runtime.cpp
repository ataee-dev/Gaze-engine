#include "Runtime.hpp"
#include "World06.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <lua.hpp>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <dlfcn.h>
#endif
#ifdef GAZE_PHYSICS
#include "World.hpp"
#include <unordered_map>
#endif
namespace gaze {
#ifdef GAZE_PHYSICS
struct Simulation {
    physics::World world;
    std::unordered_map<int, physics::Id> bodies;
    std::unordered_map<physics::Id, int> actors;
    std::unordered_map<int, V> forces;
    double remainder = 0;
    std::unordered_map<int, Collider> definitions;
    bool matches(const Frame &f) const {
        size_t count = 0;
        for (auto &a : f.actors)
            if (a.enabled && !a.parent && a.collider.mode) {
                if (!definitions.contains(a.id) || definitions.at(a.id) != a.collider)
                    return false;
                ++count;
            }
        return count == definitions.size();
    }
    static physics::Pose pose(const Transform &t) {
        return {t.position, glm::quat(glm::radians(t.rotation))};
    }
    explicit Simulation(const Frame &f) {
        for (auto &a : f.actors) {
            auto &c = a.collider;
            if (!c.mode || a.parent || !a.enabled)
                continue;
            definitions.emplace(a.id, c);
            physics::Body b;
            b.motion = physics::Motion(c.mode - 1);
            b.shape = physics::Shape(c.shape);
            b.pose = pose(a.transform);
            b.half = glm::max(V(.005f), a.transform.scale * c.half);
            b.mass = c.mass;
            b.material = {c.friction, c.bounce};
            b.damping = c.damping;
            b.group = c.group;
            b.mask = c.mask;
            b.ccd = c.ccd;
            b.sensor = c.sensor;
            auto id = world.add(b);
            bodies.emplace(a.id, id);
            actors.emplace(id, a.id);
        }
        world.optimize();
    }
};
#endif
static void release(void *p) {
    if (!p)
        return;
#ifdef _WIN32
    FreeLibrary((HMODULE)p);
#else
    dlclose(p);
#endif
}
Plugin::Plugin(fs::path path) : file(fs::canonical(path)) {
#ifdef _WIN32
    handle = LoadLibraryW(file.c_str());
    auto entry = handle ? (GazeEntry)GetProcAddress((HMODULE)handle, "gaze_plugin") : nullptr;
#else
    handle = dlopen(file.c_str(), RTLD_LOCAL | RTLD_NOW);
    auto entry = handle ? (GazeEntry)dlsym(handle, "gaze_plugin") : nullptr;
#endif
    if (entry)
        api = entry(GAZE_ABI);
    if (!api || api->abi != GAZE_ABI || api->size < sizeof(GazePlugin) || !api->frame || !api->name) {
        release(handle);
        throw std::runtime_error("Cannot load plugin or unsupported ABI: " + file.string());
    }
#ifdef _WIN32
    auto extra=(sdk::Entry)GetProcAddress((HMODULE)handle,"gaze_studio");
#else
    auto extra=(sdk::Entry)dlsym(handle,"gaze_studio");
#endif
    if(extra) {
        hooks=extra(sdk::version);
        if(!hooks || hooks->size<sizeof(sdk::Hooks)) {
            release(handle);
            throw std::runtime_error("Incompatible Studio SDK");
        }
    }
    if (api->start)
        api->start();
}
void Plugin::toggle(bool b) {
    if (enabled == b)
        return;
    enabled = b;
    auto fn = b ? api->start : api->stop;
    if (fn)
        fn();
}
Plugin::~Plugin() {
    toggle(false);
    release(handle);
}
void Runtime::load(const fs::path &path) {
    for (auto &plugin : plugins)
        if (fs::equivalent(path, plugin->file))
            throw std::runtime_error("Already loaded");
    plugins.emplace_back(std::make_unique<Plugin>(path));
    log(std::string("Loaded ") + plugins.back()->api->name);
    reset();
}
void Runtime::log(std::string text) {
    if (messages.size() >= 256)
        messages.pop_front();
    messages.push_back(text.substr(0, 1024));
}
using game::Json;
struct GameHost {
    game::Config config;
    game::World world;
    game::SaveStore storage;
    Json saved=Json::object();
    struct Signal {std::string topic;Json payload;};
    std::deque<Signal> events;
    std::map<std::string,std::string> types;
    bool writable=false;
    struct Instance {
        game::Handle entity;
        std::unique_ptr<ScriptState> vm;
        bool started=false,enabled=true,remove=false;
    };
    std::vector<Instance> scripts;
    double fixedTime=0;
    GameHost();
    ~GameHost();
    void update(Frame&,float,float,Runtime&);
    void close();
};
static void pushPrimitive(lua_State *L,const Json &v){
    if(v.is_string())lua_pushstring(L,v.get_ref<const std::string&>().c_str());
    else if(v.is_boolean())lua_pushboolean(L,v.get<bool>());
    else if(v.is_number_integer())lua_pushinteger(L,v.get<lua_Integer>());
    else if(v.is_number())lua_pushnumber(L,v.get<double>());
    else lua_pushnil(L);
}
static Json primitive(lua_State *L,int at){
    if(lua_isboolean(L,at))return bool(lua_toboolean(L,at));
    if(lua_isinteger(L,at))return lua_tointeger(L,at);
    if(lua_type(L,at)==LUA_TNUMBER && std::isfinite(lua_tonumber(L,at)))return lua_tonumber(L,at);
    if(lua_type(L,at)==LUA_TSTRING && lua_rawlen(L,at)<4096)return std::string(lua_tostring(L,at));
    throw std::invalid_argument("Expected primitive string, boolean or finite number");
}

struct Context {
    Frame *frame = nullptr;
    Runtime *runtime = nullptr;
    GameHost *game=nullptr;
    game::Handle self;
};
static Actor *actor(Context *c, int id) {
    if (c->frame)
        for (auto &a : c->frame->actors)
            if (a.id == id)
                return &a;
    return nullptr;
}
static bool sane(float x) { return std::isfinite(x) && std::abs(x) < 100000.f; }
static int moveActor(void *u, int id, float x, float y, float z) {
    if (auto *a = actor((Context *)u, id); a && sane(x) && sane(y) && sane(z)) {
        a->transform.position = {x, y, z};
        return 1;
    }
    return 0;
}
static Context *context(lua_State *L) { return (Context *)lua_touserdata(L, lua_upvalueindex(1)); }
static float number(lua_State *L, int i) {
    float v = float(luaL_checknumber(L, i));
    if (!sane(v))
        luaL_error(L, "Invalid number");
    return v;
}
static V vec(lua_State *L, int start) {
    return {number(L, start), number(L, start + 1), number(L, start + 2)};
}
static int api(lua_State *L) {
    auto *c = context(L);
    int op = int(lua_tointeger(L, lua_upvalueindex(2)));
    if (op == 0) {
        auto str = luaL_checkstring(L, 1);
        c->runtime->log(std::string(str, std::min<size_t>(strlen(str), 1024)));
        return 0;
    }
    if (!c->frame)
        return luaL_error(L, "Scene access requires a callback");
    auto &cam = c->frame->camera;
    auto &f=*c->frame;
    if(op==36) {
        auto i=luaL_checkinteger(L,1);
        if(i<1 || size_t(i)>f.effects.size())return luaL_error(L,"Unknown emitter");
        auto &e=f.effects[i-1];
        e.gain=std::clamp(number(L,2),0.f,100.f);
        if(lua_gettop(L)>2)e.start=std::clamp(number(L,3),0.f,3600.f);
        return 0;
    }
    if(op>=37 && op<=39) {
        auto i=luaL_checkinteger(L,1);
        if(i<1 || size_t(i)>f.models.size())return luaL_error(L,"Unknown model");
        auto &m=f.models[i-1];
        if(op==37) {
            auto layer=luaL_checkinteger(L,2);
            if(layer<1 || layer>100000)return luaL_error(L,"Unknown layer");
            m.pose.layer=int(layer-1);
            m.pose.blend=std::clamp(number(L,3),0.f,1.f);
        } else if(op==38) {
            auto k=luaL_checkinteger(L,2);
            if(k<1 || size_t(k)>m.pose.ik.size())return luaL_error(L,"Unknown IK goal");
            auto &ik=m.pose.ik[k-1];
            ik.target=vec(L,3);
            ik.weight=std::clamp(number(L,6),0.f,1.f);
        } else m.sampleTime=std::clamp(number(L,2),0.f,86400.f);
        return 0;
    }
    if(op>=21) {
        auto *g=c->game;
        if(!g)return luaL_error(L,"Requires a game project");
        if(op==28 || op==29){
            if(f.canvas.size()>=256)return luaL_error(L,"Canvas budget exceeded");
            float x=number(L,1),y=number(L,2),w=number(L,3),h=number(L,4);
            auto color=glm::vec4(vec(L,5),number(L,8));
            const char *text=op==29?luaL_checkstring(L,9):"";
            if(op==29 && (!*text || lua_rawlen(L,9)>1024))return 0;
            f.canvas.push_back({x,y,w,h,color,text});
            return 0;
        }
        if(op==34){
            auto slot=luaL_checkinteger(L,1);
            if(slot<1 || slot>8)return luaL_error(L,"Audio layer must be 1 through 8");
            f.layers[slot-1]={std::clamp(number(L,2),20.f,12000.f),std::clamp(number(L,3),0.f,1.f),
                std::clamp(number(L,4),0.f,1.f),std::clamp(number(L,5),30.f,18000.f),
                std::clamp(number(L,6),-1.f,1.f),std::clamp(number(L,7),0.f,1.f)};
            f.usesLayers=true;
            return 0;
        }
        if(op==35){
            auto &g=cam.graphics;
            g.interfaceWater.enabled=lua_toboolean(L,1);
            g.interfaceWater.windSpeed=std::clamp(number(L,2),0.f,30.f);
            g.interfaceWater.waves=std::clamp(number(L,3),0.f,1.f);
            g.volumetricClouds=lua_toboolean(L,4);
            g.volumetricFog=lua_toboolean(L,5);
            g.localReflections=lua_toboolean(L,6);
            g.contactShadows=lua_toboolean(L,7);
            g.precipitation.enabled=lua_toboolean(L,8);
            g.motionBlur=lua_toboolean(L,9);
            g.meshError=std::clamp(number(L,10),.25f,8.f);
            g.cloudCover=cam.sky.cover;
            g.wind=g.interfaceWater.windSpeed*.12f;
            return 0;
        }
        if(op==30){
            auto pos=lua_gettop(L)>=6?vec(L,4):cam.eye;
            if(f.sounds.size()<32)f.sounds.push_back({std::clamp(number(L,1),20.f,10000.f),
                std::clamp(number(L,2),.005f,3.f),std::clamp(number(L,3),0.f,1.f),pos});
            return 0;
        }
        if(op==32){
            auto *key=luaL_checkstring(L,1);
            int code=int(luaL_checkinteger(L,2));
            if(code<32 || code>607 || !g->config.actions.contains(key))return luaL_error(L,"Invalid action binding");
            auto &codes=g->config.actions.at(key);
            if(codes.empty())codes.push_back(code);else codes[0]=code;
            g->saved[std::string("binding_")+key]=code;
            return 0;
        }
        if(op==33){cam.graphics.quality=std::clamp(int(luaL_checkinteger(L,1)),0,4);return 0;}
        if(op==21 || op==31){
            const auto code=luaL_checkstring(L,1);
            auto it=g->config.actions.find(code);
            float value=0;
            if(it!=g->config.actions.end())for(int key:it->second){
                float v=c->runtime->input?c->runtime->input(key):(c->runtime->key && c->runtime->key(key)?1.f:0.f);
                if(key>=600 && key<608)
                    v=std::clamp((v-g->config.deadzone)*g->config.sensitivity/(1-g->config.deadzone),0.f,1.f);
                value=std::max(value,v);
            }
            if(op==21)lua_pushboolean(L,value>.15f);else lua_pushnumber(L,value);
            return 1;
        }
        if(op==22 || op==23) {
            const char *key=luaL_checkstring(L,1);
            if(op==22) {
                if(g->saved.contains(key))pushPrimitive(L,g->saved.at(key));else lua_pushnil(L);
                return 1;
            }
            if(std::strlen(key)>128 || (!g->saved.contains(key) && g->saved.size()>=256))
                return luaL_error(L,"Save key budget exceeded");
            bool ok=true;
            try{g->saved[key]=primitive(L,2);}catch(const std::exception&){ok=false;}
            if(!ok)return luaL_error(L,"Invalid save value");
            return 0;
        }
        if(op==24) {
            bool ok=g->writable;
            if(ok)try{g->storage.save(g->saved);}catch(const std::exception &e){c->runtime->log(e.what());ok=false;}
            lua_pushboolean(L,ok);return 1;
        }
        if(op==25){
            const auto name=luaL_checkstring(L,1);
            if(g->events.size()>=256)return luaL_error(L,"Too many queued signals");
            bool ok=true;
            try{
                auto payload=primitive(L,2);
                auto it=g->types.find(name);
                ok=it!=g->types.end() && it->second==payload.type_name();
                if(ok)g->events.push_back({name,payload});
            }catch(...){ok=false;}
            if(!ok)return luaL_error(L,"Invalid signal or payload");
            return 0;
        }
        if(op==26){
            if(!g->world.valid(c->self))return luaL_error(L,"Stale entity handle");
            for(auto &s:g->scripts)if(s.entity==c->self)s.remove=true;
            return 0;
        }
        if(op==27){
            auto *key=luaL_checkstring(L,1);
            if(!g->world.valid(c->self))return luaL_error(L,"Stale entity handle");
            const auto &script=g->world.get(c->self).components.at("Script");
            if(script.contains("properties") && script.at("properties").contains(key))pushPrimitive(L,script.at("properties").at(key));
            else lua_pushnil(L);
            return 1;
        }
    }
    if(op==15) {
        auto name=luaL_checkstring(L,1);
        for(auto &a:f.actors)if(a.name==name){lua_pushinteger(L,a.id);return 1;}
        lua_pushnil(L);return 1;
    }
    if(op==16) {
        int key=int(luaL_checkinteger(L,1));
        lua_pushboolean(L,c->runtime->key && c->runtime->key(key));return 1;
    }
    if(op==17 || op==18) {
        auto index=luaL_checkinteger(L,1);
        if(index<1 || size_t(index)>f.effects.size())return luaL_error(L,"Unknown emitter");
        auto &e=f.effects[index-1];
        if(op==17) {
            e.enabled=lua_toboolean(L,2);
            if(lua_gettop(L)>2)e.origin=vec(L,3);
        } else e.color=vec(L,2);
        return 0;
    }
    if(op==19) {
        auto index=luaL_checkinteger(L,1);
        if(index<1 || size_t(index)>f.models.size())return luaL_error(L,"Unknown model");
        auto &m=f.models[index-1];
        auto clip=luaL_checkinteger(L,2);
        if(clip<1 || clip>100000)return luaL_error(L,"Unknown clip");
        m.clip=int(clip-1);
        m.speed=std::clamp(number(L,3),0.f,20.f);
        return 0;
    }
    if(op==20) {
        auto name=luaL_checkstring(L,1);
        auto method=luaL_checkstring(L,2);
        auto value=number(L,3);
        for(auto &p:c->runtime->plugins)if(p->enabled && p->hooks && p->hooks->command &&
                !std::strcmp(p->api->name,name)) {
            lua_pushnumber(L,p->hooks->command(method,value));return 1;
        }
        lua_pushnil(L);return 1;
    }
#ifdef GAZE_PHYSICS
    if (op >= 11 && op<=14) {
        auto *sim = c->runtime->sim.get();
        if (!sim) {
            lua_pushnil(L);
            return 1;
        }
        if (op == 13) {
            float f;
            auto id = sim->world.ray(vec(L, 1), vec(L, 4), f);
            auto it = sim->actors.find(id);
            if (it == sim->actors.end()) {
                lua_pushnil(L);
                return 1;
            }
            lua_pushinteger(L, it->second);
            lua_pushnumber(L, f);
            return 2;
        }
        int key = int(luaL_checkinteger(L, 1));
        auto *a = actor(c, key);
        if (!a || a->collider.mode != 2 || !sim->bodies.contains(key))
            return luaL_error(L, "Expected a dynamic root body");
        auto id = sim->bodies.at(key);
        if (op == 11)
            sim->world.impulse(id, vec(L, 2));
        if (op == 12)
            sim->forces.try_emplace(key, V(0)).first->second += vec(L, 2);
        if (op == 14) {
            auto v = sim->world.velocity(id);
            lua_pushnumber(L, v.x);
            lua_pushnumber(L, v.y);
            lua_pushnumber(L, v.z);
            return 3;
        }
        return 0;
    }
#endif
    if (op == 10) {
        cam.sky = {number(L, 1), number(L, 2), number(L, 3), number(L, 4), number(L, 5), number(L, 6)};
        return 0;
    }
    if (op == 1) {
        cam.eye += vec(L, 1);
        return 0;
    }
    if (op == 2) {
        cam.eye = vec(L, 1);
        cam.target = vec(L, 4);
        cam.fov = number(L, 7);
        return 0;
    }
    if (op == 3) {
        const char *name = luaL_checkstring(L, 1);
        auto &g = cam.grade;
        float *fields[] = {&g.exposure, &g.saturation, &g.warmth, &g.bloom,
                           &g.focus,    &g.blur,       &g.bars,   &g.fade};
        const char *names[] = {"exposure", "saturation", "warmth", "bloom", "focus", "blur", "bars", "fade"};
        for (int i = 0; i < 8; i++)
            if (!strcmp(name, names[i])) {
                if (lua_gettop(L) > 1)
                    *fields[i] = number(L, 2);
                lua_pushnumber(L, *fields[i]);
                return 1;
            }
        return luaL_error(L, "Unknown grade field");
    }
    auto *a = actor(c, int(luaL_checkinteger(L, 1)));
    if (!a) {
        lua_pushnil(L);
        return 1;
    }
    switch (op) {
    case 4: {
        auto v = a->transform.position;
        lua_pushnumber(L, v.x);
        lua_pushnumber(L, v.y);
        lua_pushnumber(L, v.z);
        return 3;
    }
    case 5:
        a->transform.position = vec(L, 2);
        break;
    case 6:
        a->transform.rotation = vec(L, 2);
        break;
    case 7:
        a->transform.scale = glm::clamp(vec(L, 2), V(.001), V(100));
        break;
    case 8:
        a->enabled = lua_toboolean(L, 2);
        break;
    case 9:
        a->tint = glm::clamp(vec(L, 2), V(0), V(5));
        break;
    }
    lua_pushboolean(L, true);
    return 1;
}
struct ScriptState {
    size_t used = 0;
    Context host;
    lua_State *L = nullptr;
    bool failed = false;
    static void *allocate(void *u, void *p, size_t old, size_t size) {
        auto &self = *(ScriptState *)u;
        if (!p)
            old = 0;
        if (size == 0) {
            std::free(p);
            self.used -= old;
            return nullptr;
        }
        if (size > 8 * 1024 * 1024 || self.used - old + size > 8 * 1024 * 1024)
            return nullptr;
        auto raw = std::realloc(p, size);
        if (raw)
            self.used = self.used - old + size;
        return raw;
    }
    explicit ScriptState(Runtime *r) : host{nullptr, r} {
        L = lua_newstate(allocate, this);
        if (!L)
            throw std::bad_alloc();
        luaL_requiref(L,"table",luaopen_table,1);
        lua_pop(L,1);
        luaL_requiref(L,"string",luaopen_string,1);
        lua_pop(L,1);
        luaL_requiref(L, "math", luaopen_math, 1);
        lua_getfield(L,-1,"randomseed");
        lua_pushinteger(L,r->seed);
        lua_call(L,1,0);
        lua_pop(L, 1);
        luaL_requiref(L, "_G", luaopen_base, 1);
        lua_pop(L, 1);
        for (auto name : {"dofile", "loadfile", "load", "collectgarbage", "pcall", "xpcall", "setmetatable",
                          "print", "warn"}) {
            lua_pushnil(L);
            lua_setglobal(L, name);
        }
        const char *names[] = {"log",
                               "offset_camera",
                               "camera",
                               "grade",
                               "position",
                               "move",
                               "rotate",
                               "scale",
                               "visible",
                               "tint",
                               "weather"
#ifdef GAZE_PHYSICS
                               ,
                               "impulse",
                               "force",
                               "raycast",
                               "velocity"
#else
                               ,nullptr,nullptr,nullptr,nullptr
#endif
                               ,"find_actor","key_down","emitter","fx_color","play_clip","plugin","action","read_value","write_value","save_game","signal","destroy_self","property","panel","label","sound","axis","bind_key","quality","audio_layer","view_options","fx_power","pose_layer","ik_goal","clip_time"
        };
        for (int i = 0; i < int(std::size(names)); i++) {
            if(!names[i])continue;
            lua_pushlightuserdata(L, &host);
            lua_pushinteger(L, i);
            lua_pushcclosure(L, api, 2);
            lua_setglobal(L, names[i]);
        }
    }
    ~ScriptState() { lua_close(L); }
    bool check(int status) {
        if (status == LUA_OK)
            return true;
        const char *msg = lua_type(L, -1) == LUA_TSTRING ? lua_tostring(L, -1) : nullptr;
        host.runtime->log(msg ? msg : "Lua error");
        lua_settop(L, 0);
        failed = true;
        return false;
    }
    bool trustedBuilder = false;
    bool execute(int args, bool building=false) {
        lua_sethook(
            L, [](lua_State *s, lua_Debug *) { luaL_error(s, "Lua instruction limit"); }, LUA_MASKCOUNT,
            building && trustedBuilder ? 8000000 : 150000);
        bool ok = check(lua_pcall(L, args, 0, 0));
        lua_sethook(L, nullptr, 0, 0);
        if (used > 7 * 1024 * 1024) {
            failed = true;
            host.runtime->log("Lua memory budget exceeded");
            return false;
        }
        return ok;
    }
    bool init(const std::string &code) {
        if (!check(luaL_loadbufferx(L, code.data(), code.size(), "director", "t")) || !execute(0))
            return false;
        for (auto name : {"on_start", "on_event", "on_frame"}) {
            lua_getglobal(L, name);
            bool ok = lua_isnil(L, -1) || lua_isfunction(L, -1);
            lua_pop(L, 1);
            if (!ok) {
                host.runtime->log(std::string(name) + " must be a function");
                return false;
            }
        }
        return true;
    }
    bool begin(const char *name) {
        if (failed)
            return false;
        lua_getglobal(L, name);
        if (lua_isfunction(L, -1))
            return true;
        lua_pop(L, 1);
        return false;
    }
};
void Runtime::renderHooks(Renderer &renderer,const Map &map,const Stats *finished) {
    for(auto &p:plugins)if(p->enabled && p->hooks && p->hooks->render)p->hooks->render(renderer,map,finished);
}
GameHost::GameHost()=default;
GameHost::~GameHost()=default;
static void invoke(ScriptState &s,const char *name){
    if(s.begin(name))s.execute(0);
}
void GameHost::close(){
    Frame last;
    for(auto &item:scripts)if(item.started){
        item.vm->host.frame=&last;
        if(item.enabled)invoke(*item.vm,"on_disable");
        invoke(*item.vm,"on_destroy");
        item.vm->host.frame=nullptr;
        item.started=false;
    }
    events.clear();
    fixedTime=0;
}
void GameHost::update(Frame &f,float time,float delta,Runtime &runtime){
    int steps=std::min(15,int((std::max(delta,0.f)+fixedTime)*60+1e-5));
    fixedTime=std::max(0.,fixedTime+std::min(.25f,std::max(delta,0.f))-steps/60.);
    for(auto &item:scripts){
        auto &s=*item.vm;
        s.host.frame=&f;
        if(!item.started){
            item.started=true;
            invoke(s,"on_start");
            if(item.enabled)invoke(s,"on_enable");
        }
        if(!item.enabled || item.remove)continue;
        for(int i=0;i<steps && !item.remove;i++)if(s.begin("on_fixed_update")){
            lua_pushnumber(s.L,1./60);
            s.execute(1);
        }
        if(!item.remove && s.begin("on_update")){
            lua_pushnumber(s.L,delta);
            lua_pushnumber(s.L,time);
            s.execute(2);
        }
    }
    size_t count=events.size();
    while(count--){
        auto signal=std::move(events.front());events.pop_front();
        if(runtime.messages.empty() || runtime.messages.back()!="Signal "+signal.topic)
            runtime.log("Signal "+signal.topic);
        for(auto &item:scripts)if(item.enabled && !item.remove && item.vm->begin("on_signal")){
            auto &s=*item.vm;
            lua_pushstring(s.L,signal.topic.c_str());
            pushPrimitive(s.L,signal.payload);
            s.execute(2);
        }
    }
    for(auto &item:scripts) {
        if(item.remove){
            if(item.enabled)invoke(*item.vm,"on_disable");
            invoke(*item.vm,"on_destroy");
            world.destroy(item.entity);
        }
        item.vm->host.frame=nullptr;
    }
    std::erase_if(scripts,[](auto &s){return s.remove;});
}
bool Runtime::compileProject(const Project &p,bool persistence){
    if(p.gameData=="{}")return compile(p.script);
    try{
        auto data=Json::parse(p.gameData);
        auto host=std::make_unique<GameHost>();
        host->config=game::Config::read(p);
        if(data.contains("signals"))host->types=data.at("signals").get<decltype(host->types)>();
        host->storage.file=host->config.saveFile();
        host->writable=persistence && !host->storage.file.empty();
        if(host->writable && (fs::exists(host->storage.file) || fs::exists(host->storage.file.string()+".bak"))){
            try{host->saved=host->storage.load();}catch(const std::exception&){log("Save corrupt, starting with defaults");}
        }
        if(!host->saved.contains("quality"))host->saved["quality"]=host->config.quality;
        if(!host->saved.contains("volume"))host->saved["volume"]=host->config.volume;
        for(auto &[key,codes]:host->config.actions){
            auto id="binding_"+key;
            if(host->saved.contains(id) && host->saved.at(id).is_number_integer() && !codes.empty())
                codes[0]=std::clamp(host->saved.at(id).get<int>(),32,607);
        }
        auto &world=host->world;
        world.define("Script",[](const Json& s){return s.is_object() && s.value("version",1)==1 && s.at("module").is_string();});
        auto library=data.value("prefabs",Json::object());
        auto list=data.value("entities",Json::array());
        if(!list.is_array())throw std::invalid_argument("Expected game entity list");
        for(auto &entry:list){
            auto obj=game::instantiate(library,entry);
            auto id=obj.at("uuid").get<std::string>();
            int owner=obj.value("actor",0);
            if(id.empty() || (owner && std::none_of(p.actors.begin(),p.actors.end(),[&](auto &a){return a.id==owner;})))
                throw std::invalid_argument("Unknown actor or empty UUID");
            auto h=world.create(id,owner);
            auto &components=obj.at("components");
            if(!components.contains("Script"))continue;
            if(host->scripts.size()>=256)throw std::invalid_argument("Script count limit");
            const auto &spec=components.at("Script");
            world.put(h,"Script",spec);
            auto source=data.at("modules").at(spec.at("module").get<std::string>()).get<std::string>();
            if(source.size()>131072)throw std::invalid_argument("Component script too large");
            auto vm=std::make_unique<ScriptState>(this);
            vm->host.game=host.get();vm->host.self=h;
            lua_pushinteger(vm->L,owner);lua_setglobal(vm->L,"self_id");
            lua_pushstring(vm->L,id.c_str());lua_setglobal(vm->L,"self_uuid");
            if(!vm->init(source))return false;
            for(auto name:{"on_update","on_signal","on_enable","on_disable","on_destroy","on_fixed_update"}){
                lua_getglobal(vm->L,name);
                bool ok=lua_isnil(vm->L,-1) || lua_isfunction(vm->L,-1);
                lua_pop(vm->L,1);
                if(!ok)throw std::invalid_argument(std::string(name)+" must be callable");
            }
            host->scripts.push_back({h,std::move(vm),false,spec.value("enabled",true)});
        }
        if(!compile(p.script))return false;
        session=std::move(host);
        script->host.game=session.get();
        lua_pushstring(script->L,session->config.startup.c_str());lua_setglobal(script->L,"startup_scene");
        return true;
    } catch(const std::exception &e){log(e.what());return false;}
}

Runtime::Runtime() = default;
Runtime::~Runtime() { if(session)session->close(); }
bool Runtime::healthy() const { return (!script || !script->failed) && (!session || std::none_of(session->scripts.begin(),session->scripts.end(),[](auto &s){return s.vm->failed;})); }
void Runtime::reset() {
    if(session)session->close();
#ifdef GAZE_PHYSICS
    sim.reset();
#endif
    previous = -1;
    active = false;
}
bool Runtime::compile(const std::string &code) {
    return compile(code, {});
}
bool Runtime::compile(const std::string &code, const std::function<void(lua_State*)> &bind) {
    if (code.size() > 131072) {
        log("Script too large");
        return false;
    }
    auto next = std::make_unique<ScriptState>(this);
    if (bind) {
        next->trustedBuilder = true;
        bind(next->L);
    }
    if (!next->init(code))
        return false;
    reset();
    session.reset();
    script = std::move(next);
    log("Lua compiled");
    return true;
}
Frame Runtime::evaluate(const Project &p, float time) {
    Frame f{p.camera(time), p.sample(time),p.effects,p.models,p.materials};
    float volume=1;
    for(const auto &c:p.curves) {
        float v=c.at(time);
        auto &camera=f.camera;
        switch(c.channel) {
        case Exposure: camera.grade.exposure=v; break;
        case Focus: camera.grade.focus=v; break;
        case Aperture: camera.graphics.metering.aperture=std::clamp(v,1.f,32.f); break;
        case CameraShake: camera.eye+=std::clamp(v,0.f,1.f)*V(std::sin(34*time),std::cos(49*time),std::sin(21*time)); break;
        case Gain: f.effects.at(c.target).gain=std::clamp(v,0.f,100.f); break;
        case Power: f.effects.at(c.target).light=std::clamp(v,0.f,10000.f); break;
        case LayerMix: f.models.at(c.target).pose.blend=std::clamp(v,0.f,1.f); break;
        case Morph: f.models.at(c.target).pose.weight=std::clamp(v,0.f,1.f); break;
        case RootX: case RootY: case RootZ: f.models.at(c.target).pose.offset[c.channel-RootX]=v; break;
        case AudioGain: volume=std::clamp(v,0.f,1.f); break;
        case Fov: camera.fov=v; break;
        }
    }
    if(!p.curves.empty())safeCamera(f.camera);
    if (time < previous)
        reset();
    float delta = active ? time - previous : 0;
#ifdef GAZE_PHYSICS
    if (sim && !sim->matches(f)) {
        sim.reset();
        delta = 0;
    }
    if (!sim && std::any_of(f.actors.begin(), f.actors.end(),
                            [](auto &a) { return a.enabled && !a.parent && a.collider.mode; }))
        sim = std::make_unique<Simulation>(f);
    if (sim) {
        sim->forces.clear();
        for (auto &a : f.actors)
            if (a.collider.mode == 2 && sim->bodies.contains(a.id))
                a.transform.position = sim->world.pose(sim->bodies.at(a.id)).position;
    }
#endif
    Context c{&f, this};
    if (script)
        script->host.frame = &f;
    if (!active) {
        if (script && script->begin("on_start"))
            script->execute(0, true);
        for (auto &module : plugins)
            if (module->enabled && module->api->start) {
                module->toggle(false);
                module->toggle(true);
            }
        active = true;
    }
    std::vector<const Cue *> crossed;
    for (auto &q : p.cues)
        if (q.time > previous && q.time <= time && !q.event.empty())
            crossed.push_back(&q);
    std::stable_sort(crossed.begin(), crossed.end(), [](auto a, auto b) { return a->time < b->time; });
    for (auto q : crossed) {
        if (script && script->begin("on_event")) {
            lua_pushstring(script->L, q->event.c_str());
            lua_pushnumber(script->L, q->time);
            script->execute(2);
        }
        for (auto &plugin : plugins)
            if (plugin->enabled && plugin->api->event)
                plugin->api->event(q->event.c_str(), q->time);
    }
    if (script && script->begin("on_frame")) {
        auto L = script->L;
        lua_pushnumber(L, time);
        lua_pushnumber(L, delta);
        lua_pushnumber(L, p.duration);
        script->execute(3);
    }
    if(session && (!script || !script->failed))session->update(f,time,delta,*this);
#ifdef GAZE_PHYSICS
    if (sim) {
        constexpr double dt = 1. / 120.;
        sim->remainder += std::min(delta, .5f);
        int steps = int((sim->remainder + 1e-8) / dt);
        if (steps > 0)
            for (auto &a : f.actors)
                if (a.collider.mode == 3 && sim->bodies.contains(a.id))
                    sim->world.move(sim->bodies.at(a.id), Simulation::pose(a.transform), float(steps * dt));
        for (int i = 0; i < steps; i++) {
            for (auto &[key, v] : sim->forces)
                sim->world.force(sim->bodies.at(key), v);
            sim->world.step(float(dt));
            sim->remainder -= dt;
            if (script)
                for (auto &e : sim->world.contacts()) {
                    if (e.phase == physics::Contact::Stay || !script->begin("on_collision"))
                        continue;
                    auto L = script->L;
                    lua_pushinteger(L, sim->actors.at(e.a));
                    lua_pushinteger(L, sim->actors.at(e.b));
                    lua_pushstring(L, e.phase == physics::Contact::Enter ? "enter" : "exit");
                    lua_pushnumber(L, e.speed);
                    script->execute(4);
                }
        }
        for (auto &a : f.actors)
            if (a.collider.mode == 2 && sim->bodies.contains(a.id)) {
                auto pose = sim->world.pose(sim->bodies.at(a.id));
                a.transform.position = pose.position;
                a.transform.rotation = glm::degrees(glm::eulerAngles(pose.rotation));
            }
    }
#endif
    if (script)
        script->host.frame = nullptr;
    for (auto &module : plugins)
        if (module->enabled) {
            auto &a = f.camera;
            auto &g = a.grade;
            GazeFrame x{sizeof(GazeFrame),
                        time,
                        delta,
                        p.duration,
                        {a.eye.x, a.eye.y, a.eye.z},
                        {a.target.x, a.target.y, a.target.z},
                        a.fov,
                        g.exposure,
                        g.saturation,
                        g.warmth,
                        g.bloom,
                        g.focus,
                        g.blur,
                        g.bars,
                        g.fade,
                        module->strength,
                        &c,
                        [](void *u, const char *msg) {
                            if (msg)
                                ((Context *)u)->runtime->log(msg);
                        },
                        moveActor};
            module->api->frame(&x);
            a = {{x.eye[0], x.eye[1], x.eye[2]},
                 {x.target[0], x.target[1], x.target[2]},
                 x.fov,
                 {x.exposure, x.saturation, x.warmth, x.bloom, x.focus, x.blur, x.bars, x.fade},
                 a.sky,
                 a.graphics};
        }
    for(auto &module:plugins)if(module->enabled && module->hooks && module->hooks->update) {
        sdk::Scene scene{p,f.camera,f.actors,f.models,f.effects,f.materials,time,delta,module->strength,this,
            [](void *host,int code){auto &key=static_cast<Runtime*>(host)->key;return key && key(code);},
            [](void *host,int actor,V v){
#ifdef GAZE_PHYSICS
                auto &sim=static_cast<Runtime*>(host)->sim;
                if(sim && sim->bodies.contains(actor) && sim->definitions.at(actor).mode==2 && sane(v.x) && sane(v.y) && sane(v.z)) {
                    sim->world.impulse(sim->bodies.at(actor),v);return true;
                }
#endif
                return false;
            },
            [](void *host,V origin,V direction,float *fraction){
#ifdef GAZE_PHYSICS
                auto &sim=static_cast<Runtime*>(host)->sim;
                if(sim && fraction) {
                    auto id=sim->world.ray(origin,direction,*fraction);
                    if(sim->actors.contains(id))return sim->actors.at(id);
                }
#endif
                return 0;
            },
            [](void *host,const char *s){if(s)static_cast<Runtime*>(host)->log(s);}
        };
        module->hooks->update(scene);
    }
    previous = time;
    safeCamera(f.camera);
    for(auto &sound:f.sounds)sound.volume*=volume;
    for(auto &layer:f.layers)layer.volume*=volume;
    return f;
}
} // namespace gaze

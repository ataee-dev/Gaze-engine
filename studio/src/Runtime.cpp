#include "Runtime.hpp"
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
struct Context {
    Frame *frame = nullptr;
    Runtime *runtime = nullptr;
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
                               ,"find_actor","key_down","emitter","fx_color","play_clip","plugin"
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
Runtime::Runtime() = default;
Runtime::~Runtime() = default;
bool Runtime::healthy() const { return !script || !script->failed; }
void Runtime::reset() {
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
    script = std::move(next);
    reset();
    log("Lua compiled");
    return true;
}
Frame Runtime::evaluate(const Project &p, float time) {
    Frame f{p.camera(time), p.sample(time),p.effects,p.models,p.materials};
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
    return f;
}
} // namespace gaze

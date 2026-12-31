#pragma once
#include "StudioPlugin.hpp"
#include "Project.hpp"
struct lua_State;
namespace gaze {
struct EffectSound {float hz=0,seconds=0,volume=0;V position{};};
// Continuous synthesis controls are sampled once per simulation tick. No device state in Lua.
struct AudioLayer {
    float hz=80, volume=0, noise=0, cutoff=8000, pan=0, wet=0;
};
struct Widget {float x,y,w,h;glm::vec4 color;std::string text;};
struct Frame {
    Camera camera;
    std::vector<Actor> actors;
    std::vector<Emitter> effects;
    std::vector<Model> models;
    std::vector<MaterialEdit> materials;
    std::vector<Widget> canvas;
    std::vector<EffectSound> sounds;
    std::array<AudioLayer,8> layers{};
    bool usesLayers=false;
};
struct ScriptState;
struct GameHost;
struct Simulation;
struct Plugin {
    void *handle = nullptr;
    const GazePlugin *api = nullptr;
    const sdk::Hooks *hooks=nullptr;
    fs::path file;
    bool enabled = true;
    float strength = 1;
    explicit Plugin(fs::path);
    ~Plugin();
    Plugin(const Plugin &) = delete;
    void toggle(bool);
};
class Runtime {
    std::unique_ptr<ScriptState> script;
    std::unique_ptr<GameHost> session;
    float previous = -1;
    bool active = false;

  public:
#ifdef GAZE_PHYSICS
    std::unique_ptr<Simulation> sim;
#endif
    std::vector<std::unique_ptr<Plugin>> plugins;
    std::deque<std::string> messages;
    std::function<bool(int)> key;
    std::function<float(int)> input;
    unsigned seed = 1;
    Runtime();
    ~Runtime();
    void log(std::string text);
    bool compileProject(const Project &,bool persistence=false);
    bool compile(const std::string &code);
    bool compile(const std::string &code, const std::function<void(lua_State*)> &bind);
    void load(const fs::path &);
    void renderHooks(Renderer &,const Map &,const Stats *);
    void reset();
    bool healthy() const;
    Frame evaluate(const Project &, float time);
};
} // namespace gaze

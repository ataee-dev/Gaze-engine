#pragma once
#include "Renderer.hpp"
#include <deque>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>
namespace gaze {
namespace fs = std::filesystem;
using V = glm::vec3;
struct Transform {
    V position{}, rotation{}, scale{1};
    glm::mat4 matrix() const;
};
struct Collider {
    int mode=0, shape=0, group=0, mask=255;
    V half{.5f};
    float mass=10, friction=.58f, bounce=.2f, damping=.05f;
    bool sensor=false,ccd=false;
    bool operator==(const Collider&)const=default;
};
struct Actor {
    int id = 0, source = -1, parent = 0;
    std::string name;
    bool enabled = true, single = false;
    V pivot{}, tint{1};
    float rough = 0;
    Transform transform;
    Collider collider;
};
enum Ease { Linear, Smooth, Hold, Spline };
struct Shot {
    float time = 0;
    Camera camera{};
    int ease = Smooth;
    std::string label = "Camera";
};
struct Motion {
    float time = 0;
    int actor = 0;
    Transform pose;
    int ease = Smooth;
};
struct Cue {
    float time = 0, duration = 2;
    std::string text = "Subtitle", event;
};
struct Model {
    std::string file;
    int clip=0;
    float speed=1, start=0;
    bool loop=true;
    PoseControls pose;
    float sampleTime=-1;
};
struct CurveKey {float time=0,value=0; int ease=Smooth;};
struct Curve {
    int channel=0, target=0;
    std::vector<CurveKey> keys;
    float at(float time) const;
};
enum Channel { Exposure, Focus, Aperture, CameraShake, Gain, Power, LayerMix, Morph, RootX, RootY, RootZ, AudioGain, Fov };
struct Project {
    bool blank=false;
    std::string baseMap;
    std::vector<Model> models;
    std::vector<Emitter> effects;
    static Project empty();
    void eraseEffect(size_t index);
    void saveEffect(size_t index,const fs::path &) const;
    void importEffect(const fs::path &);
    std::string title = "Solis Fjord", script;
    float duration = 12;
    int fps = 24;
    std::vector<Actor> actors;
    std::vector<MaterialEdit> materials;
    std::vector<Curve> curves;
    std::vector<Shot> shots;
    std::vector<Cue> cues;
    std::vector<Motion> motion;
    std::string gameData = "{}";  // JSON extension object, preserved by editing and export
    int nextId() const;
    Actor *find(int id);
    void erase(int id);
    void eraseTree(int id);
    void validate() const;
    void save(const fs::path &path) const;
    static Project read(const fs::path &path);
    static Project demo(const Map &map);
    Camera camera(float t) const;
    std::vector<Actor> sample(float t) const;
    std::string captions(float t) const;
    std::string srt() const;
};
void safeCamera(Camera &);
std::vector<Placement> placements(const std::vector<Actor> &);
bool reparent(std::vector<Actor> &, int child, int parent, bool preserveWorld=false);
glm::mat4 worldOf(const std::vector<Actor> &, int id);
struct History {
    std::deque<Project> past, future;
    void push(const Project &p);
    bool undo(Project &p);
    bool redo(Project &p);
};
std::string readText(const fs::path &);
void writeText(const fs::path &, const std::string &);
} // namespace gaze

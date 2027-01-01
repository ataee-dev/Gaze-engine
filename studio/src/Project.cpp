#include "GraphicsJson.hpp"
#include "Project.hpp"
#include <algorithm>
#include <fstream>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <iomanip>
#include <nlohmann/json.hpp>
#include <sstream>
#include <unordered_map>
#include <unordered_set>
using json = nlohmann::json;
namespace glm {
void to_json(json &j, const vec3 &v) {
    j = {v.x, v.y, v.z};
}
void from_json(const json &j, vec3 &v) {
    v = {j.at(0).get<float>(), j.at(1).get<float>(), j.at(2).get<float>()};
}
} // namespace glm
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Grade, exposure, saturation, warmth, bloom, focus, blur, bars, fade)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(SkyKey, hour, rain, snow, fog, wet, cover)
static void to_json(json &j, const Camera &c) {
    j = {{"eye", c.eye}, {"target", c.target}, {"fov", c.fov}, {"grade", c.grade}, {"sky", c.sky}, {"graphics", c.graphics}};
}
static void from_json(const json &j, Camera &c) {
    j.at("eye").get_to(c.eye);
    j.at("target").get_to(c.target);
    j.at("fov").get_to(c.fov);
    j.at("grade").get_to(c.grade);
    c.graphics=j.value("graphics",Graphics{});
    c.sky = j.value("sky", SkyKey{});
}
namespace gaze {
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Transform, position, rotation, scale)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(Collider, mode,shape,group,mask,half,mass,friction,bounce,damping,sensor,ccd)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(Actor, id, source, parent, name, enabled, single, pivot, tint, rough,
                                   transform,collider)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Shot, time, camera, ease, label)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Motion, time, actor, pose, ease)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Cue, time, duration, text, event)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(MaterialEdit, id, base, sheen, extinction, roughness, metallic, ior,
    normalScale, occlusion, coat, coatRoughness, anisotropy, rotation, sheenRoughness, subsurface,
    radius, thickness, alpha, cutoff, mode, unlit, transmission)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(Effector,tip,target,pole,weight,level)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(PoseControls,layer,mask,fk,morph,root,blend,weight,euler,offset,ik,gpu)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(CurveKey,time,value,ease)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Curve,channel,target,keys)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(Model,file,clip,speed,start,loop,pose)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(Emitter,name,origin,velocity,gravity,color,endColor,spread,size,stretch,life,start,rate,seed,parent,burst,enabled,style,links,collide,wind,radius,gain,floor,restitution,turbulence,light,area)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Project, blank, baseMap, models, effects, title, script, duration, fps, actors, shots, cues, motion, materials, curves)
std::string readText(const fs::path &p) {
    std::ifstream in(p, std::ios::binary);
    if (!in || fs::file_size(p) > 16000000)
        throw std::runtime_error("Cannot read " + p.string());
    return std::string(std::istreambuf_iterator<char>(in), {});
}
void writeText(const fs::path &p, const std::string &data) {
    auto temp = p;
    temp += ".tmp";
    {
        std::ofstream f(temp, std::ios::binary);
        f << data;
        f.close();
        if (!f)
            throw std::runtime_error("Write failed: " + p.string());
    }
    fs::rename(temp, p);
}
glm::mat4 Transform::matrix() const {
    return glm::translate(glm::mat4(1), position) * glm::mat4_cast(glm::quat(glm::radians(rotation))) *
           glm::scale(glm::mat4(1), glm::max(scale, V(.001f)));
}
int Project::nextId() const {
    int val = 1;
    for (auto &a : actors)
        val = std::max(val, a.id + 1);
    return val;
}
Actor *Project::find(int id) {
    for (auto &a : actors)
        if (a.id == id)
            return &a;
    return nullptr;
}
void Project::eraseEffect(size_t index) {
    if(index>=effects.size())throw std::out_of_range("Unknown effect");
    auto bound=[](const Curve &c){return c.channel==Gain || c.channel==Power;};
    std::erase_if(curves,[&](auto &c){return bound(c) && size_t(c.target)==index;});
    for(auto &c:curves)if(bound(c) && size_t(c.target)>index)--c.target;
    effects.erase(effects.begin()+index);
}
void Project::saveEffect(size_t index,const fs::path &path) const {
    validate();
    auto e=effects.at(index);
    e.parent=0;
    writeText(path,json{{"gazeFX",1},{"emitter",e}}.dump(2));
}
void Project::importEffect(const fs::path &path) {
    auto doc=json::parse(readText(path));
    if(doc.at("gazeFX")!=1)throw std::invalid_argument("Unsupported effect asset");
    Project next=*this;
    next.effects.push_back(doc.at("emitter").get<Emitter>());
    next.effects.back().parent=0;
    next.validate();
    effects=std::move(next.effects);
}
void Project::erase(int id) {
    auto game=json::parse(gameData);
    if(game.contains("entities")){
        auto &list=game.at("entities").get_ref<json::array_t &>();
        std::erase_if(list,[&](auto &e){return id==e.value("actor",0);});
        gameData=game.dump();
    }
    for(auto &e:effects)if(e.parent==id)e.parent=0;
    for (auto &a : actors)
        if (a.parent == id)
            a.parent = 0;
    std::erase_if(actors, [=](auto &a) { return a.id == id; });
    std::erase_if(motion, [=](auto &a) { return a.actor == id; });
}
void Project::eraseTree(int id) {
    if (!find(id)) return;
    std::unordered_set<int> removed{id};
    bool more=true;
    while (more) {
        more=false;
        for (auto &a:actors)
            if (removed.contains(a.parent) && removed.insert(a.id).second) more=true;
    }
    auto game=json::parse(gameData);
    if(game.contains("entities")){
        auto &list=game.at("entities").get_ref<json::array_t &>();
        std::erase_if(list,[&](auto &e){return removed.contains(e.value("actor",0));});
        gameData=game.dump();
    }
    std::erase_if(actors,[&](auto &a){return removed.contains(a.id);});
    for(size_t i=effects.size();i>0;--i)if(removed.contains(effects[i-1].parent))eraseEffect(i-1);
    std::erase_if(motion,[&](auto &m){return removed.contains(m.actor);});
}
static const Actor *lookup(const std::vector<Actor> &actors, int id) {
    for (auto &a : actors)
        if (a.id == id)
            return &a;
    return nullptr;
}
bool reparent(std::vector<Actor> &actors, int child, int parent, bool preserveWorld) {
    int id = parent;
    for (size_t n = 0; id; n++) {
        auto a = lookup(actors, id);
        if (!a || id == child || n >= actors.size())
            return false;
        id = a->parent;
    }
    for (auto &a : actors)
        if (a.id == child) {
            if (preserveWorld) {
                auto m = glm::inverse(worldOf(actors, parent))*worldOf(actors, child);
                Transform t;
                t.position = V(m[3]);
                glm::mat3 rotation(m);
                for (int i=0;i<3;i++) {
                    t.scale[i]=glm::length(rotation[i]);
                    if (!(t.scale[i]>=.001f)) return false;
                    rotation[i]/=t.scale[i];
                }
                t.rotation=glm::degrees(glm::eulerAngles(glm::quat_cast(rotation)));
                auto delta=glm::abs(t.matrix()[0]-m[0]);
                for(int i=1;i<4;i++)delta=glm::max(delta,glm::abs(t.matrix()[i]-m[i]));
                if(!glm::all(glm::lessThan(delta,glm::vec4(.0005f))))return false;
                a.transform=t;
            }
            a.parent = parent;
            return true;
        }
    return false;
}
glm::mat4 worldOf(const std::vector<Actor> &actors, int id) {
    glm::mat4 m(1);
    for (size_t n = 0; id; n++) {
        auto a = lookup(actors, id);
        if (!a || n >= actors.size())
            throw std::runtime_error("Invalid parent or cycle");
        m = a->transform.matrix() * m;
        id = a->parent;
    }
    return m;
}
std::vector<Placement> placements(const std::vector<Actor> &actors) {
    std::vector<Placement> out;
    for (auto &a : actors) {
        if (!a.enabled || a.source < 0)
            continue;
        auto m = worldOf(actors, a.id);
        bool show = true;
        for (auto parent = lookup(actors, a.parent); parent; parent = lookup(actors, parent->parent))
            if (!parent->enabled) {
                show = false;
                break;
            }
        if (show)
            out.push_back({a.source, a.single, glm::translate(m, -a.pivot), glm::vec4(a.tint, a.rough),uint64_t(a.id)});
    }
    return out;
}
static bool finite(float x) {
    return std::isfinite(x) && std::abs(x) < 1.e6f;
}
static bool valid(V v) {
    return finite(v.x) && finite(v.y) && finite(v.z);
}
void safeCamera(Camera &c) {
    if (!valid(c.eye) || !valid(c.target) || !finite(c.fov))
        throw std::runtime_error("Non-finite camera");
    c.fov = std::clamp(c.fov, 8.f, 120.f);
    if(!c.graphics.interfaceWater.enabled)c.eye.y = std::max(.12f, c.eye.y);
    if (glm::length(glm::cross(c.target - c.eye, V(0, 1, 0))) < .001f)
        c.target.z = c.eye.z - .01f;
    auto &g = c.grade;
    auto clamp = [](float &f, float lo, float hi) { f = finite(f) ? std::clamp(f, lo, hi) : lo; };
    auto &o=c.graphics;
    o.heightLimit=HeightMode(std::clamp(int(o.heightLimit),0,3));
    clamp(o.environmentYaw,-10000,10000);
    o.transparencyLayers=std::clamp(o.transparencyLayers,0,8);
    o.tileDebug=std::clamp(o.tileDebug,0,2);
    o.tileAnisotropy=std::clamp(o.tileAnisotropy,1,8);
    o.geometryDebug=std::clamp(o.geometryDebug,0,4);
    o.decalDebug=std::clamp(o.decalDebug,0,3);
    clamp(o.meshError,0,8);
    clamp(o.terrainRange,0,128);
    o.terrainDebug=std::clamp(o.terrainDebug,0,2);
    o.aoDebug=std::clamp(o.aoDebug,0,4);
    clamp(o.shutterAngle,0,360);clamp(o.sensorHeight,4,70);
    o.lensDebug=std::clamp(o.lensDebug,0,2);
    clamp(o.bloomThreshold,.01f,32);clamp(o.bloomStretch,1,2.5f);
    auto &meter=o.metering;
    meter.mode=std::clamp(meter.mode,0,3);meter.look=std::clamp(meter.look,0,2);
    clamp(meter.aperture,.5f,64);clamp(meter.shutter,.00001f,60);clamp(meter.iso,1,204800);
    clamp(meter.rise,.01f,20);clamp(meter.fall,.01f,20);clamp(meter.local,0,1);
    clamp(meter.peak,400,10000);clamp(meter.white,80,400);
    o.antialias=std::clamp(o.antialias,0,5);
    o.temporalDebug=std::clamp(o.temporalDebug,0,2);
    clamp(o.renderScale,.5f,1.f);
    auto &water=o.interfaceWater;
    clamp(water.level,-10000,10000);clamp(water.ior,1,1.6f);clamp(water.waves,0,2);
    for(auto &value:water.extinction)clamp(value,0,5);
    for(auto &value:water.scattering)clamp(value,0,10);
    water.waveMode=std::clamp(water.waveMode,0,2);
    clamp(water.windSpeed,1,24);clamp(water.windHeading,-3.141593f,3.141593f);
    water.debug=std::clamp(water.debug,0,3);
    clamp(o.precipitation.temperature,-30.f,55.f);
    clamp(o.cloudCover,0.f,1.f);
    clamp(o.fogDensity,0.f,1.f);
    clamp(o.fogAnisotropy,-.9f,.9f);
    o.fogDebug=std::clamp(o.fogDebug,0,2);
    o.areaSamples=std::clamp(o.areaSamples,1,16);
    clamp(o.ao,0,2);
    clamp(o.radius,.05f,4);
    clamp(o.contrast,.5f,1.5f);
    clamp(o.vignette,0,1.5f);
    clamp(o.clouds,0,2); clamp(o.wind,0,8); clamp(o.sharpen,0,.7f);
    clamp(o.water,.1f,4);
    o.quality=std::clamp(o.quality,-1,4);
    clamp(c.sky.hour, 0, 24);
    for (auto val : {&c.sky.rain, &c.sky.snow, &c.sky.fog, &c.sky.wet, &c.sky.cover})
        clamp(*val, 0, 1);
    clamp(g.exposure, -5, 5);
    clamp(g.warmth, -1, 1);
    clamp(g.saturation, 0, 2);
    clamp(g.bloom, 0, 6);
    clamp(g.blur, 0, 20);
    clamp(g.bars, 0, .32);
    clamp(g.fade, 0, 1);
    clamp(g.focus, .1, 1000);
}
void Project::validate() const {
    MaterialEdit::validate(materials);
    auto check = [](bool ok) {
        if (!ok)
            throw std::runtime_error("Invalid project data");
    };
    check(duration >= .1f && duration <= 3600 && fps >= 1 && fps <= 120 && !shots.empty() &&
          actors.size() <= 1000 && script.size() <= 131072);
    auto pose = [](const Transform &t) {
        return valid(t.position) && valid(t.rotation) && valid(t.scale) &&
               glm::all(glm::greaterThan(t.scale, V(0)));
    };
    std::unordered_set<int> ids;
    for (auto &a : actors) {
        check(a.id > 0 && a.id < 100000000 && ids.insert(a.id).second && a.source >= -1 && a.source < 10000 &&
              pose(a.transform) && valid(a.tint) && valid(a.pivot) && finite(a.rough));
        auto& b=a.collider;
        check(b.mode>=0 && b.mode<=3 && b.shape>=0 && b.shape<=3 && b.group>=0 && b.group<=255 && b.mask>=0 && b.mask<=255 &&
              valid(b.half) && glm::all(glm::greaterThanEqual(b.half,V(.005f))) &&
              b.mass>=.01f && b.mass<=100000 && b.friction>=0 && b.friction<=2 && b.bounce>=0 && b.bounce<=1 &&
              b.damping>=0 && b.damping<=1);
        worldOf(actors, a.id);
    }
    check(models.size()<=64 && effects.size()<=64);
    for(auto &m:models)check(!m.file.empty() && m.clip>=0 && m.speed>=0 && m.speed<=20 && m.start>=0 && m.start<=3600);
    for(auto &e:effects)check(valid(e.origin) && valid(e.velocity) && valid(e.gravity) &&
        valid(e.color) && valid(e.endColor) && e.rate>=1 && e.rate<=2048 && e.life>=.01f &&
        e.life<=30 && e.size>=.001f && e.size<=50 && e.stretch>=1 && e.stretch<=50 &&
        e.spread>=0 && e.spread<=100 && e.start>=0 && e.start<=3600 && (!e.parent || ids.contains(e.parent)));
    for(auto &m:models) {
        const auto &c=m.pose;
        check(c.blend>=0 && c.blend<=1 && c.weight>=0 && c.weight<=1 && c.ik.size()<=16 &&
              valid(c.euler) && valid(c.offset) && c.layer>=-1 && c.root>=-1 && c.fk>=-1 && c.morph>=-1 && c.mask>=-1);
        for(auto &x:c.ik)check(x.tip>=-1 && x.weight>=0 && x.weight<=1 && valid(x.target) && valid(x.pole));
    }
    for(auto &e:effects)check(e.style>=0 && e.style<=Snow && e.links>=0 && e.links<=7 &&
        valid(e.wind) && e.radius>=.01f && e.radius<=100 && e.gain>=0 && e.gain<=100 &&
        finite(e.floor) && e.restitution>=0 && e.restitution<=1 && e.turbulence>=0 &&
        e.turbulence<=5 && e.light>=0 && e.light<=10000 && e.area>=0 && e.area<=500);
    check(curves.size()<=256);
    for(auto &c:curves) {
        check(c.channel>=0 && c.channel<=Fov && c.target>=0 && !c.keys.empty() && c.keys.size()<=4096);
        if(c.channel==Gain || c.channel==Power)check(size_t(c.target)<effects.size());
        if(c.channel>=LayerMix && c.channel<=RootZ)check(size_t(c.target)<models.size());
        for(auto &k:c.keys)check(k.time>=0 && k.time<=duration && finite(k.value) && k.ease>=0 && k.ease<=Spline);
    }
    auto time = [&](float t) { return t >= 0 && t <= duration; };
    for (auto k : shots) {
        check(time(k.time) && k.ease >= 0 && k.ease < 4);
        safeCamera(k.camera);
    }
    for (auto &m : motion)
        check(time(m.time) && ids.contains(m.actor) && pose(m.pose) && m.ease >= 0 && m.ease < 4);
    for (auto &q : cues)
        check(time(q.time) && q.duration >= 0 && q.duration <= 3600);
}
void Project::save(const fs::path &path) const {
    validate();
    auto local=*this;
    auto relative=[&](std::string &name) {
        if(name.empty())return;
        auto abs=fs::absolute(name).lexically_normal();
        auto rel=abs.lexically_relative(fs::absolute(path).parent_path().lexically_normal());
        name=(rel.empty()?abs:rel).generic_string();
    };
    relative(local.baseMap);
    for(auto &m:local.models)relative(m.file);
    json j = local;
    j["format"] = 3;
    j["game"] = json::parse(local.gameData);
    if (!j["game"].is_object()) throw std::runtime_error("Expected game object");
    writeText(path, j.dump(2));
}
Project Project::read(const fs::path &path) {
    auto j = json::parse(readText(path));
    if (!j.at("format").is_number_integer() || (j.at("format") != 2 && j.at("format") != 3))
        throw std::runtime_error("Unsupported project version");
    if(!j.contains("materials"))j["materials"]=json::array();
    if(!j.contains("blank"))j["blank"]=false;
    if(!j.contains("baseMap"))j["baseMap"]="";
    for(auto name:{"models","effects","curves"})if(!j.contains(name))j[name]=json::array();
    auto p = j.get<Project>();
    if (j.at("format")==3) {
        if (!j.at("game").is_object()) throw std::runtime_error("Expected game object");
        auto known = json(p);
        for (auto &[key, value] : j.items())
            if (key!="format" && key!="game" && !known.contains(key))
                throw std::runtime_error("Unknown project field: "+key);
        p.gameData = j.at("game").dump();
    }
    auto resolve=[&](std::string &name){
        if(!name.empty())name=(fs::absolute(path).parent_path()/name).lexically_normal().string();
    };
    resolve(p.baseMap);
    for(auto &m:p.models)resolve(m.file);
    p.validate();
    return p;
}
Project Project::empty() {
    Project p;
    p.title="Untitled";
    p.blank=true;
    p.shots={{0,{{0,2,6},{0,1,0},50},Smooth,"Main"}};
    p.script="function on_frame(t, dt, duration)\n    -- Scene controls go here\nend\n";
    return p;
}
Project Project::demo(const Map &map) {
    Project p;
    std::unordered_set<int> sources;
    for (auto &b : map.batches)
        if (sources.insert(b.source).second) {
            Actor a;
            a.id = p.nextId();
            a.name = b.meshName;
            a.source = b.source;
            if (b.transforms.size() == 1)
                a.pivot = a.transform.position = V(b.transforms.front()[3]);
            if (a.name == "modular_wooden_pier2") {
                a.name = "Timber jetty";
                a.pivot = a.transform.position = {1, 0, -1};
            }
            if (a.name.starts_with("rock_moss"))
                a.name = "Granite " + std::to_string(b.source - 2) +
                         (b.meshName.ends_with("low") ? " / small" : "");
            p.actors.push_back(a);
        }
    p.shots = {{0, {{-6, 9, 25}, {-.5, 4.2, -13}, 42}, Smooth, "Establishing"},
               {3.8, {{-4, 5, 19}, {2, 3.8, -11}, 39}, Hold, "Reach shore"},
               {4, {{-8, 2.3, 6}, {5.4, 3.63, -10}, 39}, Smooth, "Pier"},
               {7.8, {{-5.3, 1.8, 3}, {6, 3, -10}, 42}, Hold, "Approach"},
               {8, {{0, 2.1, 18}, {-1, 3.55, -10}, 44}, Smooth, "Golden hour"},
               {12, {{1.8, 2.6, 16}, {1, 3.45, -10}, 43}, Smooth, "Fade out"}};
    for (auto &k : p.shots) {
        k.camera.grade.bars = .126f;
        k.camera.grade.warmth = .17f;
    }
    p.cues = {{.65f, 2.5f, "SOLIS  /  THE FJORD", "opening"},
              {4, 3, "Follow the lights along the pier.", "pier"},
              {8, 2.8f, "Last light on the water.", "dusk"}};
    p.script = readText("studio/scripts/director.lua");
    return p;
}
template <class T, class F> static auto interpolate(std::vector<T> track, float time, F value) {
    std::stable_sort(track.begin(), track.end(), [](auto &a, auto &b) { return a.time < b.time; });
    auto it = std::upper_bound(track.begin(), track.end(), time, [](float t, auto &k) { return t < k.time; });
    if (it == track.begin())
        return value(track.front());
    if (it == track.end())
        return value(track.back());
    auto &a = *(it - 1);
    auto &b = *it;
    float t = (time - a.time) / (b.time - a.time);
    if (a.ease == Hold)
        return value(a);
    if (a.ease == Smooth)
        t = t * t * (3 - 2 * t);
    if (a.ease == Spline) {
        auto x = value(it - track.begin() >= 2 ? *(it - 2) : a), y = value(a), z = value(b),
             w = value(it + 1 == track.end() ? b : *(it + 1));
        return .5f * (2.f * y + (-x + z) * t + (2.f * x - 5.f * y + 4.f * z - w) * t * t +
                      (-x + 3.f * y - 3.f * z + w) * t * t * t);
    }
    return value(a) * (1.f - t) + value(b) * t;
}
float Curve::at(float time) const {
    return keys.empty()?0:interpolate(keys,time,[](auto &k){return k.value;});
}
Camera Project::camera(float t) const {
    if (shots.empty())
        throw std::runtime_error("Missing camera key");
    const Shot *key=&shots.front();
    for(auto &s:shots) if(s.time<=t && (key->time>t || s.time>=key->time)) key=&s;
    Camera c{};
    c.graphics=key->camera.graphics;
#define SAMPLE(field) c.field = interpolate(shots, t, [](const Shot &s) { return s.camera.field; })
    SAMPLE(graphics.clouds); SAMPLE(graphics.wind); SAMPLE(graphics.sharpen);
    SAMPLE(graphics.environmentYaw);
    SAMPLE(graphics.ao);
    SAMPLE(graphics.radius);
    SAMPLE(graphics.water);
    SAMPLE(graphics.contrast);
    SAMPLE(graphics.vignette);
    SAMPLE(eye);
    SAMPLE(target);
    SAMPLE(fov);
    SAMPLE(sky.hour);
    SAMPLE(sky.rain);
    SAMPLE(sky.snow);
    SAMPLE(sky.fog);
    SAMPLE(sky.wet);
    SAMPLE(sky.cover);
    SAMPLE(grade.exposure);
    SAMPLE(grade.saturation);
    SAMPLE(grade.warmth);
    SAMPLE(grade.focus);
    SAMPLE(grade.blur);
    SAMPLE(grade.bloom);
    SAMPLE(grade.fade);
    SAMPLE(grade.bars);
#undef SAMPLE
    safeCamera(c);
    return c;
}
std::vector<Actor> Project::sample(float time) const {
    auto result = actors;
    std::unordered_map<int, std::vector<Motion>> tracks;
    for (auto &k : motion)
        tracks[k.actor].push_back(k);
    for (auto &a : result)
        if (tracks.contains(a.id)) {
            auto &m = tracks[a.id];
            a.transform.position = interpolate(m, time, [](auto &k) { return k.pose.position; });
            a.transform.rotation = interpolate(m, time, [](auto &k) { return k.pose.rotation; });
            a.transform.scale = interpolate(m, time, [](auto &k) { return k.pose.scale; });
        }
    return result;
}
std::string Project::captions(float t) const {
    std::string s;
    for (auto &q : cues)
        if (t >= q.time && t < q.time + q.duration && !q.text.empty()) {
            if (!s.empty())
                s += '\n';
            s += q.text;
        }
    return s;
}
std::string Project::srt() const {
    auto items = cues;
    std::stable_sort(items.begin(), items.end(), [](auto &a, auto &b) { return a.time < b.time; });
    std::ostringstream s;
    int n = 0;
    auto stamp = [&](float t) {
        int ms = int(std::round(t * 1000));
        s << std::setfill('0') << std::setw(2) << ms / 3600000 << ':' << std::setw(2) << ms / 60000 % 60
          << ':' << std::setw(2) << ms / 1000 % 60 << ',' << std::setw(3) << ms % 1000;
    };
    for (auto &q : items)
        if (!q.text.empty() && q.duration > 0 && q.time < duration) {
            s << ++n << '\n';
            stamp(q.time);
            s << " --> ";
            stamp(std::min(duration, q.time + q.duration));
            s << '\n' << q.text << "\n\n";
        }
    return s.str();
}
void History::push(const Project &p) {
    if (past.size() >= 80)
        past.pop_front();
    past.push_back(p);
    future.clear();
}
bool History::undo(Project &p) {
    if (past.empty())
        return false;
    future.push_back(p);
    p = std::move(past.back());
    past.pop_back();
    return true;
}
bool History::redo(Project &p) {
    if (future.empty())
        return false;
    past.push_back(p);
    p = std::move(future.back());
    future.pop_back();
    return true;
}
} // namespace gaze

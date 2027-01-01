#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/component_wise.hpp>
#include "Scene.hpp"
#include <algorithm>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtx/quaternion.hpp>
namespace gaze {
namespace {
Batch sprite() {
    Batch b;
    b.source=particleSource;
    b.unlit=true;
    b.inReflectionCapture=false;
    b.faces=Faces::Both;
    b.radius=1;
    b.transforms.emplace_back(1);
    // Closed octahedra remain visible at grazing angles.
    for(V p:{V(1,0,0),V(0,0,1),V(-1,0,0),V(0,0,-1),V(0,1,0),V(0,-1,0)})
        b.vertices.push_back({p,p,{}});
    for(unsigned i=0;i<4;i++) b.indices.insert(b.indices.end(),{4,(i+1)%4,i,5,i,(i+1)%4});
    return b;
}
void append(Map &out,Map in,Project *add) {
    int source=0,material=0;
    for(auto &b:out.batches) {
        source=std::max(source,b.source+1);
        material=std::max(material,b.materialId+1);
    }
    out.outdoor |= in.outdoor;
    if(out.fogVolumes.size()+in.fogVolumes.size()>12 || out.reflections.size()+in.reflections.size()>8)
        throw std::runtime_error("Combined environment exceeds fog or reflection volume limits");
    out.fogVolumes.insert(out.fogVolumes.end(),in.fogVolumes.begin(),in.fogVolumes.end());
    out.reflections.insert(out.reflections.end(),in.reflections.begin(),in.reflections.end());
    out.tracks.push_back({out.batches.size(),in.animation});
    int offset=int(out.images.size());
    for(auto &image:in.images)out.images.push_back(std::move(image));
    std::vector<int> seen;
    for(auto &b:in.batches) {
        for(auto index:{&b.color,&b.normal,&b.mr,&b.occlusion,&b.emission,&b.coatWeightMap,&b.coatRoughMap,
            &b.coatNormalMap,&b.directionMap,&b.sheenMap,&b.sheenRoughMap,&b.specularMap,&b.specularColorMap,
            &b.transmissionMap,&b.thicknessMap,&b.heightMap})if(*index>=0)*index+=offset;
        if(b.materialId>=0)b.materialId+=material;
        b.source+=source;
        if(b.source>=10000)throw std::runtime_error("Too many mesh sources");
        if(add && std::find(seen.begin(),seen.end(),b.source)==seen.end()) {
            seen.push_back(b.source);
            Actor a;
            a.id=add->nextId();
            a.source=b.source;
            a.name=b.meshName.empty()?"Mesh "+std::to_string(b.source):b.meshName;
            if(b.transforms.size()==1)a.transform.position=a.pivot=V(b.transforms.front()[3]);
            add->actors.push_back(a);
        }
        out.batches.push_back(std::move(b));
    }
    for(auto &light:in.lighting.lights) {
        if(light.profile>=0)light.profile+=int(out.lighting.profiles.size());
        out.lighting.lights.push_back(light);
    }
    for(auto &profile:in.lighting.profiles)out.lighting.profiles.push_back(std::move(profile));
}
}
Map assemble(const Project &p,Project *addLast) {
    Map out;
    if(!p.blank)out=Map(p.baseMap.empty()?"assets/Solis.glb":p.baseMap);
    for(auto &model:p.models) {
        Map in(model.file,true);
        if(in.animation && size_t(model.clip)>=in.animation->list().size())
            throw std::runtime_error("Clip missing in "+model.file);
        if(in.animation) {
            const auto &a=*in.animation;
            const auto &c=model.pose;
            auto valid=[&](int i){return i==-1 || size_t(i)<a.nodes().size();};
            if(!valid(c.fk) || !valid(c.mask) || !valid(c.root) ||
               (c.layer>=0 && size_t(c.layer)>=a.list().size()) ||
               (c.morph>=0 && size_t(c.morph)>=a.morphCount()))throw std::runtime_error("Invalid pose binding in "+model.file);
            for(auto &goal:c.ik)if(goal.tip>=0 && (!valid(goal.tip) || a.parent(goal.tip)<0 || a.parent(a.parent(goal.tip))<0))
                throw std::runtime_error("IK needs two parent bones");
        }
        append(out,std::move(in),&model==&p.models.back()?addLast:nullptr);
    }
    out.batches.push_back(sprite());
    return out;
}
void importModel(Project &p,const fs::path &path) {
    auto ext=path.extension().string();
    for(char &c:ext)c=char(std::tolower((unsigned char)c));
    if(ext!=".gltf" && ext!=".glb")throw std::invalid_argument("Choose a GLB or glTF model");
    Project next=p;
    next.models.push_back({fs::canonical(path).string()});
    auto data=assemble(next,&next);
    if(p.blank && p.models.empty()) {
        V lo(1e30f),hi(-1e30f);
        for(auto &b:data.batches)if(b.source!=particleSource)for(auto &m:b.transforms) {
            V center(m*glm::vec4(b.center,1));
            V r(b.radius*std::max({length(V(m[0])),length(V(m[1])),length(V(m[2]))}));
            lo=glm::min(lo,center-r);hi=glm::max(hi,center+r);
        }
        auto &c=next.shots.at(0).camera;
        c.target=(lo+hi)*.5f;
        c.eye=c.target+V(0,.15f,1)*std::max(.5f,1.35f*glm::compMax(hi-lo));
    }
    next.validate();
    p=std::move(next);
}
void playClips(Renderer &r,const Map &map,const Frame &frame,float t) {
    for(size_t i=0;i<frame.models.size();++i) {
        auto &m=frame.models[i];
        auto &anim=map.tracks.at(i).animation;
        if(!anim)continue;
        if(size_t(m.clip)>=anim->list().size())throw std::runtime_error("Invalid animation clip");
        auto at=[&](int clip) {
            float duration=anim->list().at(clip).duration;
            float time=m.sampleTime>=0?m.sampleTime:std::max(0.f,t-m.start)*m.speed;
            return m.loop && duration>0?std::fmod(time,duration):std::min(time,duration);
        };
        r.poseTrack(i,m.clip,at(m.clip),m.pose,m.pose.layer<0?0:at(m.pose.layer));
    }
    std::vector<ActiveEffect> active;
    for(const auto &e:frame.effects) {
        float age=t-e.start;
        if(!e.enabled || !e.style || e.links!=7 || age<0 || (e.burst && age>=e.life) || e.gain<=0)continue;
        glm::mat4 root(1);
        if(e.parent) {
            auto it=std::find_if(frame.actors.begin(),frame.actors.end(),[&](auto &a){return a.id==e.parent;});
            if(it==frame.actors.end() || !it->enabled)continue;
            root=worldOf(frame.actors,e.parent);
        }
        active.push_back({e,root,age});
    }
    r.effects(active);
}
std::vector<Placement> instances(const Frame &frame,float t) {
    auto out=placements(frame.actors);
    size_t budget=16384;
    for(size_t i=0;i<frame.effects.size() && budget;i++) {
        const auto &e=frame.effects[i];
        float elapsed=t-e.start;
        if(e.style || e.links!=7 || !e.enabled || elapsed<0 || (e.burst && elapsed>=e.life))continue;
        glm::mat4 root(1);
        if(e.parent) {
            auto a=std::find_if(frame.actors.begin(),frame.actors.end(),[&](auto &a){return a.id==e.parent;});
            if(a==frame.actors.end() || !a->enabled)continue;
            root=worldOf(frame.actors,e.parent);
        }
        int last=e.burst?e.rate-1:int(std::floor(elapsed*e.rate));
        int first=e.burst?0:std::max(0,int(std::floor((elapsed-e.life)*e.rate)));
        for(int k=last;k>=first && budget;--k) {
            float age=e.burst?elapsed:elapsed-float(k)/e.rate;
            if(age<0 || age>=e.life)continue;
            uint32_t hash=uint32_t(e.seed)*747796405u+uint32_t(k)*2891336453u;
            auto random=[&](){hash=1664525u*hash+1013904223u;return float(hash>>8)/8388608.f-1.f;};
            V v=e.velocity+V{random(),random(),random()}*e.spread;
            V pos=e.origin+age*v+.5f*age*age*e.gravity;
            V dir=v+age*e.gravity;
            glm::mat4 world=glm::translate(root,pos);
            if(length(dir)>.001f)world*=glm::mat4_cast(glm::rotation(V(0,1,0),normalize(dir)));
            float u=age/e.life;
            world=glm::scale(world,V(1,e.stretch,1)*e.size*(1-u)*(.8f+.2f*random()));
            out.push_back({particleSource,true,world,glm::vec4(glm::mix(e.color,e.endColor,u),0),
                           ((uint64_t(i)+1)<<32)|uint32_t(k)});
            --budget;
        }
    }
    return out;
}
void bundle(const Project &p,const fs::path &exe,const fs::path &dest,bool windows,const Runtime *plugins) {
    p.validate();
    if(fs::exists(dest))throw std::runtime_error("Choose a new build directory");
    const char *binary=windows?"GazeEngine.exe":"GazeEngine";
    auto player=exe/binary;
    if(!fs::exists(player))player=exe/"players"/binary;
    if(!fs::exists(player))throw std::runtime_error("Missing player: "+player.string());
    auto tmp=dest;
    tmp+=".building";
    fs::create_directories(fs::absolute(dest).parent_path());
    if(!fs::create_directory(tmp))throw std::runtime_error("Build already exists");
    try {
        auto copy=[](fs::path src,fs::path target) {
            fs::create_directories(target.parent_path());
            fs::copy_file(src,target,fs::copy_options::skip_existing);
        };
        copy(player,tmp/binary);
        if(!windows) {
            auto lib=exe/"lib/libglfw.so.3";
            copy(fs::exists(lib)?lib:fs::path("lib/libglfw.so.3"),tmp/"lib/libglfw.so.3");
            fs::permissions(tmp/binary,fs::perms::owner_exec,fs::perm_options::add);
        }
        if(fs::exists("packaging/LICENSES.txt"))copy("packaging/LICENSES.txt",tmp/"LICENSES.txt");
        else if(fs::exists(exe/"LICENSES.txt"))copy(exe/"LICENSES.txt",tmp/"LICENSES.txt");
        std::string launch=windows?"@echo off\r\ncd /d \"%~dp0\"\r\nGazeEngine.exe":
            "#!/bin/sh\nset -eu\ncd \"$(dirname \"$0\")\"\nchmod +x ./GazeEngine\nexec ./GazeEngine";
        if(plugins) {
            unsigned index=0;
            for(auto &plugin:plugins->plugins)if(plugin->enabled) {
                std::string ext=windows?".dll":".so";
                auto src=plugin->file;
                if(src.extension()!=ext)throw std::runtime_error("Load plugins for this target OS or turn off plugin bundling");
                std::string relative="plugins/module"+std::to_string(++index)+ext;
                copy(src,tmp/relative);
                launch+=" --plugin "+relative;
            }
        }
        writeText(tmp/(windows?"Play.cmd":"Play.sh"),launch+(windows?" %*\r\n":" \"$@\"\n"));
        if(!windows)fs::permissions(tmp/"Play.sh",fs::perms::owner_exec,fs::perm_options::add);
        copy("assets/sky.hdr",tmp/"assets/sky.hdr");
        if(p.gameData!="{}"){
            for(auto name:{"DejaVuSans.ttf","LICENSE.txt"})copy(fs::path("assets/fonts")/name,tmp/"assets/fonts"/name);
        }
        Project local=p;
        auto pack=[&](std::string &name,fs::path folder) {
            auto file=fs::canonical(name);
            Map source(file,folder.filename()!="base");
            copy(file,folder/file.filename());
            for(auto &res:source.resources){
                auto path=fs::path(res).lexically_normal();
                if(path.empty() || path.has_root_path() || *path.begin()=="..")
                    throw std::invalid_argument("Resource leaves model folder");
                auto absolute=fs::canonical(file.parent_path()/path);
                auto rel=absolute.lexically_relative(file.parent_path());
                if(rel.empty() || *rel.begin()=="..")throw std::invalid_argument("External asset symlink");
                copy(absolute,folder/path);
            }
            name=fs::absolute(folder/file.filename()).string();
        };
        if(!p.blank) {
            if(local.baseMap.empty())local.baseMap="assets/Solis.glb";
            pack(local.baseMap,tmp/"assets/base");
        }
        for(size_t i=0;i<local.models.size();i++)pack(local.models[i].file,tmp/"assets"/std::to_string(i));
        local.save(tmp/"game.gaze");
        auto checked=Project::read(tmp/"game.gaze");
        Runtime host;
        if(!host.compileProject(checked))throw std::runtime_error(host.messages.back());
        assemble(checked);
        writeText(tmp/"README.txt",p.title+" | Gaze Studio 0.6 preview\nRun "+
            (windows?"Play.cmd":"./Play.sh")+" from this folder. OpenGL 4.5 is required.\n"+
            (p.gameData=="{}"?"":"Enter starts. P pauses. O opens settings at the menu. Use the in-game bindings to save and load. M returns from pause. ESC quits.\n"));
        fs::rename(tmp,dest);
    } catch(...) {fs::remove_all(tmp);throw;}
}
}

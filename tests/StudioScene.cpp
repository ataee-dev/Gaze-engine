#include "Scene.hpp"
#include <iostream>
using namespace gaze;
void require(bool ok,const char *label){if(!ok)throw std::runtime_error(label);}
int main(int argc,char **argv)try {
    require(argc==3,"expected plugin and temp folder");
    Project p=Project::empty();
    importModel(p,"tests/assets/wing/wing.gltf");
    importModel(p,"assets/Atelier.glb");
    p.effects.emplace_back();
    auto file=fs::path(argv[2])/"studio-animation.gaze";
    p.save(file);
    auto q=Project::read(file);
    auto map=assemble(q);
    require(map.tracks.size()==2 && map.tracks[0].animation && !map.tracks[1].animation,"track binding");
    require(map.tracks[0].animation->list()[0].duration==2,"embedded animation");
    Runtime rt;
    rt.key=[](int code){return code==87;};
    rt.load(argv[1]);
    require(rt.compile(R"(
        function on_frame(t,dt,len)
          assert(key_down(87) and not key_down(83))
          assert(find_actor("Mesh") == 1)
          assert(plugin("Beacon", "frequency", 4) == 4)
          play_clip(1,1,2)
          emitter(1,true,1,2,3)
          fx_color(1,3,2,1)
        end
    )"),"script");
    auto frame=rt.evaluate(q,.5f);
    require(rt.healthy() && frame.models[0].speed==2 && frame.effects[0].origin==V(1,2,3),"Lua extensions");
    require(frame.effects[0].color.x>3 && q.effects[0].color.x==6,"native update");
    auto first=instances(frame,.5f);
    require(first.size()>q.actors.size() && first==instances(frame,.5f),"deterministic particles");
    frame.effects[0].burst=true;
    require(instances(frame,2).size()==q.actors.size(),"burst expired");
    q.effects[0].parent=1;
    q.erase(1);
    require(!q.effects[0].parent,"emitter detached");
    q.effects[0].rate=0;
    try{q.validate();return 1;}catch(const std::runtime_error &){}
    return 0;
} catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}

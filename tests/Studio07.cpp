#include "Display.hpp"
#include "Scene.hpp"
#include "SkinDispatch.hpp"
#include <iostream>
using namespace gaze;
namespace {
void require(bool ok,const char *label) {if(!ok)throw std::runtime_error(label);}
void parity(const Animation &rig) {
    Display display;
    display.start(128,128,true);
    SkinDispatch dispatch;
    GLuint vbo;
    glCreateBuffers(1,&vbo);
    float error=0;
    size_t count=0;
    for(int clip=0;clip<5;++clip)for(float t:{0.f,.283f,.71f,1.f}) {
        PoseControls c;
        c.layer=(clip+1)%5;
        c.blend=.37f;
        c.mask=1;
        c.fk=2;c.euler.y=14;
        c.ik={{5,{-.112f,.184f,.05f},{0,0,1},1,true}};
        auto cpu=rig.sample(clip,t,c,t);
        c.gpu=true;
        auto gpu=rig.sample(clip,t,c,t);
        for(size_t i=0;i<cpu.size();++i) {
            require(bool(gpu[i].skin),"Expected compute skinning");
            auto vertices=cpu[i].vertices;
            auto size=vertices.size()*sizeof(Vertex);
            glNamedBufferData(vbo,size,nullptr,GL_DYNAMIC_DRAW);
            dispatch.run(gpu[i],vbo,i);
            glGetNamedBufferSubData(vbo,0,size,vertices.data());
            for(size_t k=0;k<vertices.size();++k) {
                auto &v=vertices[k],&expected=cpu[i].vertices[k];
                float p=glm::distance(v.p,expected.p),n=glm::distance(v.n,expected.n);
                require(std::isfinite(p+n),"Nonfinite GPU vertex");
                error=std::max({error,p,n});
                require(glm::distance(v.p,gpu[i].center)<=gpu[i].radius+.0001f,"Invalid GPU bounds");
                ++count;
            }
        }
    }
    glDeleteBuffers(1,&vbo);
    require(glGetError()==GL_NO_ERROR && error<.00005f,"GPU mismatch");
    std::cout<<"position/normal samples "<<count<<" max error "<<error<<'\n';
}
}
int main(int argc,char **argv)try {
    require(argc==2,"Output directory");
    fs::path out=argv[1];
    fs::create_directories(out);
    int scenes=0;
    for(auto &entry:fs::directory_iterator("samples/studio07"))if(entry.path().extension()==".gaze") {
        auto p=Project::read(entry.path());
        auto file=out/entry.path().filename();
        p.save(file);
        auto q=Project::read(file);
        require(q.models.size()==p.models.size() && q.curves.size()==p.curves.size(),"Project round trip");
        assemble(q);
        Runtime host;
        require(host.compileProject(q),"Script compile");
        for(float t:{0.f,1.3f,3.8f,1.3f})host.evaluate(q,t);
        require(host.healthy(),"Unhealthy project");
        ++scenes;
    }
    require(scenes==21,"Missing workbooks");
    auto fx=Project::read("samples/studio07/FX01.gaze");
    fx.saveEffect(0,out/"flame.gfx");
    fx.importEffect(out/"flame.gfx");
    require(fx.effects.back().style==Flame && fx.effects.back().parent==0,"Effect asset");
    fx.effects.back().links=8;
    bool rejected=false;
    try{fx.validate();}catch(const std::exception &){rejected=true;}
    require(rejected,"Bad graph accepted");
    fx.eraseEffect(2);
    fx.eraseEffect(0);
    require(fx.curves.empty(),"Orphan curve");
    Curve c{Gain,0,{{0,0,Smooth},{1,1,Hold},{2,2,Linear}}};
    require(c.at(.5f)==.5f && c.at(1.7f)==1 && c.at(2)==2,"Curve timing");
    auto p=Project::read("samples/studio07/AN01.gaze");
    auto map=assemble(p);
    auto &rig=*map.tracks[1].animation;
    require(rig.nodes().size()==16 && rig.list().size()==5,"Missing glTF data");
    Runtime host;
    require(host.compileProject(p),"Stair script");
    float drift=0,height=0;
    int contacts=0;
    for(int frame=0;frame<1200;frame++) {
        float t=frame/60.f;
        auto f=host.evaluate(p,t);
        std::vector<glm::mat4> joints;
        auto &m=f.models[1];
        rig.sample(m.clip,std::fmod(t,1.f),m.pose,0,&joints);
        for(int i=0;i<2;++i) {
            float stride=std::fmod(2*t+i,2.f);
            if(stride>.9f)continue;
            int stair=int(std::round(2*t-stride));
            auto world=worldOf(f.actors,1)*joints[i?11:5];
            V sole=V(world*glm::vec4(0,-.077f,0,1));
            V planted(i?.112f:-.112f,stair*.108f,stair*.34f-.04f);
            drift=std::max(drift,glm::distance(sole,planted));
            height=std::max(height,std::abs(sole.y-planted.y));
            ++contacts;
        }
    }
    std::cout<<"20s at 60Hz, stable contacts "<<contacts<<" max sole error m "<<drift<<" vertical m "<<height<<'\n';
    require(drift<.03f && height<.005f && contacts>1000,"Foot drift");
    parity(rig);
    std::cout<<"21 project round trips, preset IO, blend, IK and curves checked\n";
    return 0;
} catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}

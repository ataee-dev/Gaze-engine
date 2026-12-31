#include "SceneKit.hpp"
#include <fstream>
using namespace lab;
namespace {
Map gallery() {
    auto m=scene();
    auto &wall=material(m,{.18f,.186f,.22f},.84f);
    quad(wall,{0,2,-3.3f},{8,0,0},{0,4,0});
    quad(wall,{0,2,5.3f},{-8,0,0},{0,4,0});
    quad(wall,{0,4,1},{8,0,0},{0,0,8.6f});
    auto &seams=material(m,{.012f,.014f,.02f});
    quad(seams,{0,-.01f,1},{8,0,0},{0,0,-8.6f});
    auto &tile=material(m,{.18f,.17f,.16f},.29f,.22f);
    for(int i=-4;i<4;i++)for(int j=-4;j<6;j++)
        quad(tile,{i+.5f,0,j+.5f},{.992f,0,0},{0,0,-.992f});
    auto &bronze=material(m,{.66f,.355f,.13f},.3f,.75f);
    for(int i=-12;i<=12;++i)
        box(bronze,{i*.32f,2,-3.256f},{.022f,4,.065f});
    for(float side:{-1.f,1.f})for(float z:{-1.6f,.2f,2.f,3.8f})
        box(bronze,{3.83f*side,2,z},{.25f,4,.17f});
    auto &inlay=material(m,{.034f,.046f,.059f},.39f,.39f);
    box(inlay,{0,1.93f,-3.1f},{4.24f,2.52f,.13f});
    for(float side:{-1.f,1.f}) {
        auto &paint=material(m,side<0?vec3(.64f,.074f,.032f):vec3(.019f,.205f,.47f),.62f);
        quad(paint,{side*4,2,1},{0,0,side*8.6f},{0,4,0});
        quad(paint,{side*2.35f,2,5.24f},{-3.3f,0,0},{0,4,0});
        auto &panel=material(m,vec3(.84f));
        panel.emissive=side<0?vec3(3.55f,.52f,.11f):vec3(.2f,1.4f,3.8f);
        for(float z:{-2.55f,-.7f,1.1f,2.9f})
            quad(panel,{3.92f*side,2.1f,z},{0,0,side*.54f},{0,3.36f,0});
        box(panel,{side*2.12f,1.93f,-3.02f},{.037f,2.53f,.044f});
    }
    auto &light=material(m,vec3(.52f));
    light.emissive={5.5f,5.15f,4.7f};
    quad(light,{0,1.78f,5.18f},{-1.15f,0,0},{0,3.16f,0});
    for(int k=-2;k<=2;++k)
        quad(light,{k*1.35f,3.95f,.6f},{.43f,0,0},{0,0,6.32f});
    for(float y:{.67f,3.19f})box(light,{0,y,-3.02f},{4.25f,.023f,.047f});
    for(int i=-1;i<=1;i++) {
        float x=i*1.57f;
        auto &plinth=material(m,{.068f,.077f,.089f},.35f,.48f);
#ifndef GAZE_BASELINE
        plinth.inReflectionCapture=false;
        plinth.source=100+i;
#endif
        float h=i?.65f:.54f;
        box(plinth,{x,h*.5f,0},{1.19f,h,1.16f});
        auto &band=material(m,{.86f,.55f,.26f},.29f,.83f);
#ifndef GAZE_BASELINE
        band.inReflectionCapture=false;
        band.source=100+i;
#endif
        box(band,{x,h-.076f,0},{1.202f,.023f,1.17f});
    }
    for(int i=-1;i<=1;i++) {
        auto &b=material(m,i>0?vec3(.97f,.61f,.22f):vec3(.95f),i<0?.42f:.067f,1);
        sphere(b,{i*1.57f,1.3f,0},i?.65f:.76f);
#ifndef GAZE_BASELINE
        b.inReflectionCapture=false;
        b.source=100+i;
#endif
    }
#ifndef GAZE_BASELINE
    m.lighting.ambient=.58f;
    m.lighting.emissiveProxies=false;
    for(float side:{-1.f,1.f}) {
        auto &key=m.lighting.lights.emplace_back();
        key.type=gaze::LightType::Directional;
        key.direction={side*.8f,-.72f,-.74f};
        key.color=side<0?vec3(.49f,.69f,1):vec3(1,.77f,.57f);
        key.intensity=2.1f;
        gaze::ReflectionBox volume;
        volume.origin={side*1.44f,1.36f,0};
        volume.low={-4,0,-3.3f};volume.high={4,4,5.3f};
        volume.influenceLow=volume.low;volume.influenceHigh=volume.high;
        if(side<0)volume.influenceHigh.x=1.2f;
        else volume.influenceLow.x=-1.2f;
        volume.fade=1.43f;
        m.reflections.push_back(volume);
    }
#endif
    return m;
}
}
int main(int argc,char **argv)try {
    if(argc!=4)return 2;
    fs::path out(argv[1]);
    int w=std::stoi(argv[2]),h=std::stoi(argv[3]);
    fs::create_directories(out);
    Display display;
    display.start(w,h,true);
#ifndef GAZE_BASELINE
    GLint units=0;
    glGetIntegerv(GL_MAX_TEXTURE_IMAGE_UNITS,&units);
    if(units<28)return 77;
#endif
    auto m=gallery();
    Camera c=camera({0,1.3f,4.32f},{0,1.3f,0},35);
    c.grade.exposure=-.61f;
    auto r=createOpenGL(m,{false,true,2});
    std::ofstream log(out/"gallery.csv");
    log<<"case,faces,wall_ms,center_R,center_G,center_B\n";
    auto capture=[&](const std::string &name,int faces=0) {
        auto start=std::chrono::steady_clock::now();
        auto stats=r->draw(c,w,h,0);
        glFinish();
        double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        vec3 p(0);
#ifndef GAZE_BASELINE
        if(stats.capturedFaces!=faces)throw std::runtime_error("probe cache error in "+name);
        p=r->readRadiance(w/2,h/2);
        if(!std::isfinite(length(p)))throw std::runtime_error("Non-finite reflection");
#endif
        if(glGetError()!=GL_NO_ERROR)throw std::runtime_error("GL error in "+name);
        log<<name<<','<<faces<<','<<ms<<','<<p.r<<','<<p.g<<','<<p.b<<std::endl;
        std::cout<<name<<" "<<ms<<" ms  "<<p.r<<" "<<p.g<<" "<<p.b<<std::endl;
        r->save(out/(name+".png"));
        return p;
    };
#ifdef GAZE_BASELINE
    capture("baseline");
#else
    c.graphics.filteredIBL=true;
    c.graphics.multipleScattering=true;
    c.graphics.localReflections=false;
    capture("sky");
    c.graphics.localReflections=true;
    c.graphics.boxProjection=false;
    auto uncorrected=capture("local",12);
    c.graphics.boxProjection=true;
    auto corrected=capture("projected");
    if(corrected.g<=uncorrected.g*3 || corrected.g<1)throw std::runtime_error("missed central softbox");
    r->saveReflections(out/"debug");
    if(w<1000) {
        std::vector<Placement> placements;
        for(auto &b:m.batches)if(b.inReflectionCapture)
            placements.push_back({b.source,true,mat4(1),{1,1,1,0}});
        for(int id:{99,100,101})placements.push_back({id,true,mat4(1),{1,1,1,0}});
        size_t mid=placements.size()-2;
        for(int i=0;i<33;++i) {
            float x=-1.85f*std::cos(i*6.2831853f/32);
            placements[mid].world=glm::translate(mat4(1),vec3(x,0,0));
            placements[mid-1].world=placements[mid+1].world=glm::translate(mat4(1),vec3(0,0,-2.14f));
            c.eye.x=c.target.x=x;
            r->sync(placements);
            capture("f"+std::to_string(100+i),i?0:12);
        }
        placements[0].world=glm::translate(mat4(1),vec3(0,0,-.01f));
        r->sync(placements);
        capture("refresh",12);
    }
#endif
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

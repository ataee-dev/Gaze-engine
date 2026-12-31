#include "Circuit.hpp"
#include <fstream>
#include <sstream>
#include <iomanip>
using namespace lab;
namespace {
void require(bool ok,const char *label) {if(!ok)throw std::runtime_error(label);}
std::string frameName(const std::string &key,int i) {
    std::ostringstream s;
    s<<key<<"/f"<<std::setw(3)<<std::setfill('0')<<i;
    return s.str();
}
Map watchmaker() {
    auto m=scene();
    auto &wall=material(m,{.036f,.039f,.048f},.76f);
    box(wall,{0,.2f,-1.45f},{2,2,.02f});
    auto &wood=material(m,{.164f,.047f,.023f},.54f);
    for(int i=-12;i<=12;i++)box(wood,{i*.085f,-.005f,-.69f},{.084f,.01f,1.4f});
    for(int k=0;k<3;k++) {
        float z[]={-.36f,-.54f,-.783f};
        auto centre=vec3((k-1)*.059f*(1.f+.42f*k),.052f,z[k]);
        auto &casework=material(m,k==0?vec3(.75f,.39f,.128f):k==1?vec3(.72f,.73f,.71f):vec3(.5f,.116f,.055f),.31f,.8f);
        box(casework,centre-vec3(0,.039f,0),{.049f,.026f,.035f});
        for(int i=0;i<96;i++) {
            float a=float(i)*6.2831853f/96.f;
            vec3 d(cos(a),sin(a),0),u(-d.y,d.x,0);
            quad(casework,centre+d*.039f,u*.00259f,{0,0,.022f});
            quad(casework,centre+d*.037f+vec3(0,0,.011f),d*.0045f,u*.00262f);
        }
        auto &dial=material(m,k==0?vec3(.024f,.077f,.065f):k==1?vec3(.089f,.131f,.19f):vec3(.078f,.044f,.054f),.39f);
        for(int i=0;i<96;i++) {
            float a=(i+.5f)*6.2831853f/96.f;
            vec3 d(cos(a),sin(a),0),u(-d.y,d.x,0);
            auto v=centre+vec3(0,0,.010f);
            auto n=uint32_t(dial.vertices.size());
            for(auto q:{v,v+d*.0355f-u*.00118f,v+d*.0355f+u*.00118f})
                dial.vertices.push_back({q,{0,0,1},{0,0}});
            dial.indices.insert(dial.indices.end(),{n,n+1,n+2});
        }
        auto &paint=material(m,vec3(.83f,.78f,.595f),.42f);
        for(int i=0;i<60;i++) {
            float a=i*6.2831853f/60;
            vec3 d(cos(a),sin(a),0),u(-d.y,d.x,0);
            quad(paint,centre+.031f*d+vec3(0,0,.01025f),d*(i%5?.0026f:.0057f),u*(i%5?.00041f:.00135f));
        }
        for(float t:{.49f+.54f*k,2.38f+.11f*k}) {
            vec3 d(cos(t),sin(t),0),u(-d.y,d.x,0);
            quad(paint,centre+d*.0105f+vec3(0,0,.0106f),d*(t>2?.022f:.029f),u*.0013f);
        }
        sphere(paint,centre+vec3(0,0,.0109f),.002f,12);
    }
    for(int k=0;k<2;k++) {
        auto &lights=material(m,vec3(1));
        lights.emissive=k?vec3(3.4f,11,15):vec3(14,6,2);
        for(int i=-12+k;i<=12;i+=2) {
            float x=i*.042f;
            sphere(lights,{x,.167f+.041f*std::cos(i*.49f),-1.09f},.006f+.002f*(i%3),12);
        }
    }
#ifndef GAZE_BASELINE
    m.lighting.sun=0;m.lighting.ambient=.1f;m.lighting.atmosphere=false;m.lighting.emissiveProxies=false;
    for(float side:{-1.f,1.f}) {
        gaze::Light l;l.position={side*.17f,.199f,-.308f};l.radius=.035f;
        l.color=side<0?vec3(1,.74f,.51f):vec3(.63f,.78f,1);l.intensity=.16f;
        m.lighting.lights.push_back(l);
    }
#endif
    return m;
}
#ifndef GAZE_BASELINE
void calibration(fs::path out) {
    auto m=scene();
    auto &far=material(m,{0,0,1});far.unlit=true;
    quad(far,{0,0,-.75f},{2,0,0},{0,1,0});
    auto &near=material(m,{1,0,0});near.unlit=true;
    quad(near,{-.25f,0,-.375f},{.5f,0,0},{0,.8f,0});
    auto r=createOpenGL(m,{false,true,2});
    auto c=camera({0,0,0},{0,0,-1},40);
    auto &o=c.graphics;
    o.antialias=1;o.metering.mode=1;o.depthOfField=true;o.metering.aperture=2;
    constexpr int w=640,h=360;
    std::ofstream log(out/"chart.csv");
    log<<"case,red_left,blue_left,red_right,blue_right,edge_red,edge_blue,red_tail,blue_tail\n";
    auto sample=[&](std::string name,float d,int debug,float time) {
        c.grade.focus=d;o.lensDebug=debug;
        auto stats=r->draw(c,w,h,time);
        std::vector<uint8_t> rgb(w*h*4);
        glGetTextureImage(GLuint(r->preview()),0,GL_RGBA,GL_UNSIGNED_BYTE,GLsizei(rgb.size()),rgb.data());
        auto val=[&](int x,int channel){return int(rgb[4*(w*(h/2)+w/2+x)+channel]);};
        log<<name;
        for(int x:{-100,100,-1,3})log<<','<<val(x,0)<<','<<val(x,2);
        log<<std::endl;
        r->save(out/(name+".png"));
        require(glGetError()==GL_NO_ERROR,"lens field readback");
        return stats;
    };
    sample("near-circle",.375f,2,0);sample("far-circle",.75f,2,0);
    sample("near-edge",.375f,0,0);sample("far-edge",.75f,0,0);
    o.motionBlur=true;
    auto first=sample("first",.75f,0,.1f);
    c.eye.x=.005f;c.target.x=.005f;
    auto second=sample("running",.75f,0,.13f);
    auto rewind=sample("rewind",.75f,0,0);
    auto gap=sample("gap",.75f,0,1);
    c.eye.x=4;c.target.x=4;
    auto cut=sample("cut",.75f,0,1.03f);
    require(!first.motionContinuous && second.focusActive && second.motionContinuous &&
            !rewind.motionContinuous && !gap.motionContinuous && !cut.motionContinuous,"shutter continuity");
    o.quality=0;
    auto low=r->draw(c,319,183,1.04f);
    require(!low.shutterActive && !low.focusActive,"tier fallback");
}
#endif
}
int main(int argc,char **argv)try {
    if(argc!=4)return 2;
    fs::path out(argv[1]);
    int w=std::stoi(argv[2]),h=std::stoi(argv[3]);
    fs::create_directories(out);
    Display display;display.start(w,h,true);
#ifndef GAZE_BASELINE
    if(w<1000)calibration(out);
#endif
    std::ofstream log(out/"lens.csv");
    log<<"case,seconds,focus,shutter,defocus,continuous,wall_ms\n";
    auto capture=[&](Renderer &renderer,const Camera &c,float seconds,const std::string &key,bool save) {
        auto start=std::chrono::steady_clock::now();
        auto stats=renderer.draw(c,w,h,seconds);glFinish();
        double elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        std::cout<<key<<' '<<elapsed<<" ms"<<std::endl;
#ifndef GAZE_BASELINE
        log<<key<<','<<seconds<<','<<c.grade.focus<<','<<stats.shutterActive<<','<<stats.focusActive
           <<','<<stats.motionContinuous<<','<<elapsed<<std::endl;
#endif
        if(save)renderer.save(out/(key+".png"));
        require(glGetError()==GL_NO_ERROR,"lens state");
    };
    {
        size_t parts=0;
        auto m=circuit(parts);
        auto r=createOpenGL(m,{false,true,2});
        auto turn=rotate(mat4(1),3.14159265f,vec3(0,1,0));
        auto road=[&](std::string mode,bool shutter,bool pan,int debug,int frames) {
            if(frames==25)fs::create_directories(out/mode);
            for(int i=0;i<frames;i++) {
                int index=frames==25?i:13-frames+i;
                float shift=pan?.29f*(index-12):0;
                auto c=camera({-shift,1.55f,-7.88f},{-shift,1.37f,0},42);
                c.grade.exposure=-.78f;
#ifndef GAZE_BASELINE
                c.graphics.antialias=1;c.graphics.motionBlur=shutter;
                c.graphics.shutterAngle=240;c.graphics.lensDebug=debug;
#endif
                auto pose=translate(mat4(1),vec3((index-12)*.35f,0,0))*rotate(mat4(1),-1.22f,vec3(0,1,0));
                std::vector<Placement> list;
                for(size_t j=0;j<m.batches.size();j++) {
                    Placement p{m.batches[j].source,true,turn*(j<parts?pose:mat4(1)),{1,1,1,0}};
#ifndef GAZE_BASELINE
                    p.id=100+j;
#endif
                    list.emplace_back(p);
                }
                r->sync(list);
                capture(*r,c,index/30.f,frameName(mode,i),frames==25);
                if(index==12)r->save(out/(mode+".png"));
            }
        };
#ifdef GAZE_BASELINE
        road("car-original",false,false,0,1);
#else
        int frames=w==640?25:2;
        road("car-off",false,false,0,w==640?25:1);
        road("car-on",true,false,0,frames);
        road("tracking",true,true,0,frames);
        road("velocity",true,false,1,2);
        road("tracking-velocity",true,true,1,2);
#endif
    }
    {
        auto m=watchmaker();
        auto r=createOpenGL(m,{false,true,2});
        auto macro=[&](std::string mode,float focus,bool on,int debug=0,float time=0) {
            auto c=camera({0,.077f,0},{0,.058f,-.5f},30);
            c.grade.focus=focus;
#ifndef GAZE_BASELINE
            c.graphics.antialias=1;c.graphics.depthOfField=on;c.graphics.metering.aperture=2.2f;
            c.graphics.metering.mode=1;c.graphics.lensDebug=debug;
#endif
            capture(*r,c,time,mode,true);
        };
#ifdef GAZE_BASELINE
        macro("macro-original",.35f,false);
#else
        macro("macro-off",.35f,false);
        macro("near",.35f,true);macro("middle",.53f,true);macro("far",.773f,true);
        macro("circles",.53f,true,2);
        if(w==640) {
            fs::create_directories(out/"pull");
            for(int i=0;i<25;i++)
                macro(frameName("pull",i),mix(.35f,.773f,smoothstep(0.f,1.f,i/24.f)),true,0,i/24.f);
        }
#endif
    }
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

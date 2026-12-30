#include "Circuit.hpp"
#include <fstream>
#include <iomanip>
#include <sstream>
using namespace lab;
namespace {
void require(bool ok,const char *label) {if(!ok)throw std::runtime_error(label);}
#ifndef GAZE_BASELINE
void historyTest(fs::path out) {
    auto m=scene();
    auto &mat=material(m,vec3(1));
    mat.unlit=true;mat.tint={5,2,1};
    quad(mat,{0,0,0},{6,0,0},{0,3,0});
    auto &panel=material(m,{0,4,.1f});
    panel.unlit=true;
    quad(panel,{0,0,1},{.8f,0,0},{0,2,0});
    auto r=createOpenGL(m,{false,true,2});
    auto move=[&](float x) {
        r->sync({{0,true,mat4(1),vec4(1),12},
                 {1,true,translate(mat4(1),vec3(x,0,0)),vec4(1),14}});
    };
    move(-1);
    auto c=camera({0,0,4},{0,0,0},45);
    c.graphics.antialias=4;
    require(!r->draw(c,193,113,0).temporalHistory,"first history");
    auto first=r->readRadiance(96,56);
    c.grade.exposure=-4;
    require(r->draw(c,193,113,.05f).temporalHistory,"valid history");
    auto second=r->readRadiance(96,56);
    require(first.r>1 && length(first-second)<.015f,"history is clipped or exposure dependent");
    move(0);
    require(r->draw(c,193,113,.06f).temporalHistory,"moving panel reset all history");
    auto covered=r->readRadiance(96,56);
    require(covered.g>3.98f && covered.r<.01f,"panel left a red ghost");
    move(1);
    require(r->draw(c,193,113,.07f).temporalHistory,"moving panel reset all history");
    auto revealed=r->readRadiance(96,56);
    require(length(first-revealed)<.015f,"disocclusion ghost");
    c.eye.x=4.5f;c.target.x=4.5f;
    require(!r->draw(c,193,113,.1f).temporalHistory,"camera cut");
    require(!r->draw(c,193,113,.01f).temporalHistory,"rewind");
    require(!r->draw(c,187,115,.02f).temporalHistory,"resize");
    c.graphics.quality=0;
    require(r->draw(c,187,115,.03f).aaMode==1,"low fallback");
    std::ofstream log(out/"history.csv");
    log<<"case,red,green,blue\noriginal,"<<first.r<<','<<first.g<<','<<first.b<<"\nadapted,"<<second.r<<','<<second.g<<','<<second.b<<'\n';
    log<<"covered,"<<covered.r<<','<<covered.g<<','<<covered.b<<"\nrevealed,"<<revealed.r<<','<<revealed.g<<','<<revealed.b<<'\n';
}
#endif
}
int main(int argc,char **argv)try {
    const bool backlit=argc==5 && std::string(argv[4])=="--backlit";
    if(argc!=4 && !backlit)return 2;
    fs::path out(argv[1]);
    int w=std::stoi(argv[2]),h=std::stoi(argv[3]);
    fs::create_directories(out);
    Display display;
    display.start(w,h,true);
#ifndef GAZE_BASELINE
    if(w<1000)historyTest(out);
#endif
    size_t parts=0;
    auto m=circuit(parts);
    auto turn=backlit?mat4(1):rotate(mat4(1),3.14159265f,vec3(0,1,0));
    auto r=createOpenGL(m,{false,true,2});
    std::ofstream log(out/"frames.csv");
    log<<"case,seconds,width,height,history,wall_ms\n";
    auto capture=[&](std::string mode,int method,int count,int debug=0) {
        if(w==640)fs::create_directories(out/mode);
        for(int frame=0;frame<count;frame++) {
            // Centre the large stills on the same instant as frame 12 of each clip.
            int index=count==25?frame:frame+13-count;
            float seconds=index/30.f,shift=(index-12)*.009f;
            auto c=backlit?camera({shift,1.55f,7.88f},{shift,1.37f,0},42):
                           camera({-shift,1.55f,-7.88f},{-shift,1.37f,0},42);
            c.grade.exposure=backlit?-.44f:-.78f;
            c.graphics.taa=true;
#ifndef GAZE_BASELINE
            c.graphics.antialias=method;c.graphics.temporalDebug=debug;
            c.graphics.renderScale=2.f/3;
#endif
            auto pose=translate(mat4(1),vec3((index-12)*.22f,0,0))*rotate(mat4(1),-1.22f,vec3(0,1,0));
            std::vector<Placement> list;
            for(size_t i=0;i<m.batches.size();i++) {
                Placement p{m.batches[i].source,true,turn*(i<parts?pose:mat4(1)),{1,1,1,0}};
#ifndef GAZE_BASELINE
                p.id=100+i;
#endif
                list.push_back(p);
            }
            if(frame%2)std::reverse(list.begin(),list.end());
            r->sync(list);
            auto start=std::chrono::steady_clock::now();
            auto s=r->draw(c,w,h,seconds);
            glFinish();
            double elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
            std::ostringstream name;
            name<<mode<<"/f"<<std::setw(3)<<std::setfill('0')<<frame;
#ifndef GAZE_BASELINE
            require(s.aaMode==method && s.temporalHistory==(method>=4 && frame>0),"temporal selection");
            require(s.shadingWidth==(method==5?int(std::round(w*2.f/3)):w),"internal resolution");
            log<<name.str()<<','<<seconds<<','<<s.shadingWidth<<','<<s.shadingHeight<<','<<s.temporalHistory<<','<<elapsed<<std::endl;
#endif
            require(glGetError()==GL_NO_ERROR,"temporal GL error");
            if(count==25)r->save(out/(name.str()+".png"));
            if(index==12)r->save(out/(mode+".png"));
            if(frame==count-1)std::cout<<mode<<" "<<elapsed<<" ms"<<std::endl;
        }
    };
#ifdef GAZE_BASELINE
    capture("original",0,4);
#else
    const char *names[]={"off","fxaa","smaa","taa","upscale"};
    for(int i=0;i<5;i++)capture(names[i],i+1,w==640?25:i<3?1:4);
    if(w<1000){capture("velocity",4,2,1);capture("reject",4,2,2);}
#endif
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

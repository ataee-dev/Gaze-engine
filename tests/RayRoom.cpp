#include "ReflectionStudio.hpp"
#include <fstream>
using namespace lab;
int main(int argc,char **argv)try {
    if(argc!=4)return 2;
    fs::path out(argv[1]);
    int w=std::stoi(argv[2]),h=std::stoi(argv[3]);
    fs::create_directories(out);
    Display display;
    display.start(w,h,true);
    std::ofstream log(out/"rays.csv");
    log<<"case,wall_ms,triangles,samples,history,fallback,levels,center_R,center_G,center_B\n";
    std::ofstream device(out/"device.txt");
    device<<glGetString(GL_RENDERER)<<"\n"<<glGetString(GL_VERSION)<<"\n";
    for(auto [key,label]:{std::pair{GL_MAX_FRAGMENT_SHADER_STORAGE_BLOCKS,"fragment_blocks"},
                           std::pair{GL_MAX_SHADER_STORAGE_BUFFER_BINDINGS,"buffer_bindings"},
                           std::pair{GL_MAX_SHADER_STORAGE_BLOCK_SIZE,"bytes_per_block"}}) {
        GLint64 value;
        glGetInteger64v(key,&value);
        device<<label<<" = "<<value<<"\n";
    }
    for(bool car:{false,true}) {
        auto m=room(car);
        auto r=createOpenGL(m,{false,true,2});
        auto c=studioCamera(car);
        int frame=0;
        auto shot=[&](std::string mode) {
            std::string name=(car?"car-":"room-")+mode;
            auto start=std::chrono::steady_clock::now();
            auto stats=r->draw(c,w,h,frame++/60.f);
            glFinish();
            double elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
            int triangles=0,samples=0,history=0,fallback=0,levels=0;
            vec3 color(0);
#ifndef GAZE_BASELINE
            triangles=stats.rayTriangles;samples=stats.raySamples;history=stats.reflectionHistory;
            fallback=stats.rayFallback;levels=stats.depthLevels;
            color=r->readRadiance(w/2,h/2);
#endif
            std::cout<<name<<"  "<<elapsed<<" ms  triangles="<<triangles<<" G="<<color.g<<std::endl;
            log<<name<<','<<elapsed<<','<<triangles<<','<<samples<<','<<history<<','<<fallback<<','<<levels
                <<','<<color.r<<','<<color.g<<','<<color.b<<std::endl;
            r->save(out/(name+".png"));
#ifndef GAZE_BASELINE
            if(mode=="rays" && (!triangles || levels || !history || fallback || (!car && color.g<2.8f)))
                throw std::runtime_error("No off-screen hit or incorrect active path");
            if(mode=="screen" && (triangles || !levels || (!car && color.g>.8f)))
                throw std::runtime_error("Screen path saw an invisible light");
            if(mode=="limited" && (triangles || !fallback || !levels || history))
                throw std::runtime_error("Medium must reset and use hierarchical reflections");
            if(mode=="removed" && (color.g>.8f || !triangles))
                throw std::runtime_error("Ray scene was stale after a placement edit");
#endif
        };
#ifdef GAZE_BASELINE
        shot("original");
#else
        shot("off");
        c.graphics.screenReflections=true;
        shot("screen");
        c.graphics.rayReflections=true;
        c.graphics.rayDenoise=false;
        shot("raw");
        c.graphics.rayDenoise=true;
        shot("spatial");
        shot("rays");
        if(w<1000 && !car) {
            std::vector<Placement> items;
            for(auto &b:m.batches)items.push_back({b.source,false,mat4(1),{1,1,1,0}});
            items.pop_back();
            r->sync(items);
            shot("removed");
            c.graphics.quality=1;
            shot("limited");
        }
#endif
    }
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

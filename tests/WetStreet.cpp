#include "Avenue.hpp"
int main(int argc,char **argv)try {
    if(argc!=4)return 2;
    fs::path out(argv[1]);
    int w=std::stoi(argv[2]),h=std::stoi(argv[3]);
    fs::create_directories(out);
    Display display;
    display.start(w,h,true);
    auto m=avenue();
    auto r=createOpenGL(m,{false,true,2});
    std::ofstream log(out/"road.csv");
    log<<"case,wall_ms,wetness,planar,faces,levels,red,green,blue,mirror_pixels,screen_pixels\n";
    for(bool night:{false,true}) {
        auto c=camera({-1.42f,1.115f,6.43f},{.35f,1.31f,-2.16f},45);
        c.grade.exposure=night?.61f:-.68f;
        c.grade.bloom=.23f;
        c.sky.hour=night?22.f:17.65f;
        std::string prefix=night?"night-":"sunset-";
        std::vector<uint8_t> reference;
        auto capture=[&](std::string mode,float wet) {
            c.sky.wet=wet;
            auto start=std::chrono::steady_clock::now();
            auto stats=r->draw(c,w,h,0);
            glFinish();
            double elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
            vec3 hdr(0);int planar=0,faces=0,levels=0,mirrorPixels=0,screenPixels=0;
#ifndef GAZE_BASELINE
            planar=stats.roadMirror;faces=stats.capturedFaces;levels=stats.depthLevels;
            hdr=r->readRadiance(w/2,h/6);
            bool expected=wet>.01f && (!c.graphics.hybridRoad || (c.graphics.planarRoad));
            if(mode=="probe" || mode=="planar" || mode=="puddles" || mode=="screen") {
                std::vector<uint8_t> curr(size_t(w)*h*4);
                glGetTextureImage(GLuint(r->preview()),0,GL_RGBA,GL_UNSIGNED_BYTE,GLsizei(curr.size()),curr.data());
                // Compare the road, away from the car and the buildings, at fixed exposure.
                if(mode!="probe") {
                    int changes=0;
                    for(int i=0;i<w*(h/4);i++) {
                        int diff=0;
                        for(int k=0;k<3;k++)diff+=std::abs(int(curr[4*i+k])-int(reference[4*i+k]));
                        changes+=diff>9;
                    }
                    if(mode=="puddles")screenPixels=changes;
                    else mirrorPixels=changes;
                    if(changes<w*h/2500)throw std::runtime_error(mode+" failed to change road pixels");
                }
                reference=std::move(curr);
            }
            if(planar!=expected || !glm::all(glm::greaterThanEqual(hdr,vec3(0))))
                throw std::runtime_error("Invalid mirror state or HDR");
#endif
            log<<prefix+mode<<','<<elapsed<<','<<wet<<','<<planar<<','<<faces<<','<<levels<<','
                <<hdr.r<<','<<hdr.g<<','<<hdr.b<<','<<mirrorPixels<<','<<screenPixels<<std::endl;
            std::cout<<prefix+mode<<"  "<<elapsed<<" ms"<<std::endl;
            r->save(out/(prefix+mode+".png"));
        };
#ifdef GAZE_BASELINE
        capture("original",1);
#else
        auto &g=c.graphics;
        g.localReflections=false;
        capture("legacy",1);
        g.hybridRoad=true;g.localReflections=true;
        g.planarRoad=false;
        capture("probe",1);
        g.planarRoad=true;
        capture("planar",1);
        g.screenReflections=true;
        capture("puddles",1);
        g.planarRoad=false;
        capture("screen",1);
        g.planarRoad=true;
        capture("dry",0);
        capture("damp",.42f);
        g.roadDebug=true;
        capture("coverage",1);
#endif
    }
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

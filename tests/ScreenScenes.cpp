#include "SceneKit.hpp"
#include <fstream>
#ifndef GAZE_BASELINE
#include "DepthPyramid.hpp"
#endif
using namespace lab;
namespace {
Map concourse(bool road) {
    auto m=scene();
    auto &wall=material(m,{.115f,.135f,.16f},.84f);
    quad(wall,{0,3,-12},{12,0,0},{0,6,0});
    for(float side:{-1.f,1.f})quad(wall,{side*5,3,-2},{0,0,side*20},{0,6,0});
    if(!road)quad(wall,{0,5,-2},{10,0,0},{0,0,20});
    auto &floor=material(m,road?vec3(.033f,.042f,.051f):vec3(.83f,.85f,.88f),road?.19f:.095f,road?.11f:.94f);
    quad(floor,{0,0,-2},{10,0,0},{0,0,-20});
    auto &edge=material(m,vec3(.27f,.25f,.2f),.42f,.6f);
    for(float side:{-1.f,1.f})
        box(edge,{side*4,.014f,-2},{1.91f,.028f,20});
    auto &frame=material(m,{.028f,.03f,.043f},.45f,.46f);
    for(int k=0;k<8;++k) {
        float z=3-k*2.06f;
        for(float side:{-1.f,1.f}) {
            box(frame,{side*4.12f,2.52f,z},{.25f,5.04f,.42f});
            box(frame,{side*4.77f,2.24f,z-.93f},{.3f,3.98f,1.52f});
        }
        if(!road)box(frame,{0,4.85f,z},{8.12f,.29f,.42f});
    }
    for(float side:{-1.f,1.f}) {
        auto &neon=material(m,vec3(.36f));
        neon.emissive=side<0?vec3(.13f,2.32f,4.67f):vec3(5.3f,1.2f,.15f);
        for(int k=0;k<8;++k) {
            float z=3-k*2.06f;
            box(neon,{side*3.963f,2.19f,z},{.035f,4.19f,.115f});
            for(int j=0;j<4;++j)box(neon,{side*4.595f,1.73f,z-.43f-j*.34f},{.025f,2.52f,.054f});
            if(!road)box(neon,{side*2.61f,4.69f,z},{2.54f,.03f,.12f});
        }
        box(neon,{side*3.034f,.064f,-2},{.025f,.034f,20});
    }
    auto &mark=material(m,vec3(.72f),.28f);
    if(road) {
        for(int i=0;i<7;++i)box(mark,{0,.002f,4-i*2.24f},{.092f,.004f,1.05f});
        for(float side:{-1.f,1.f})box(mark,{2.73f*side,.002f,-2},{.046f,.004f,20});
    }
    for(int k=0;k<4;++k) {
        float x=(k-1.5f)*2.1f;
        box(mark,{x,1.66f,-11.85f},{1.32f,3.32f,.11f});
    }
    auto &halo=material(m,vec3(.82f));
    halo.emissive={5,4.75f,4.22f};
    box(halo,{0,3.56f,-11.72f},{8.04f,.095f,.07f});
    for(int k=0;k<5;++k)box(halo,{(k-2)*2.1f,1.82f,-11.72f},{.064f,3.38f,.06f});
    // A mobile sculptural light. Its reflection cannot be in the static boxes.
    auto &mobile=material(m,{.61f,.07f,.035f},.21f,.36f);
    box(mobile,{0,.71f,-1.62f},{1.15f,1.36f,.56f});
    auto &signal=material(m,vec3(.7f));
    signal.emissive={5.5f,.14f,.38f};
    for(float x:{-.53f,.53f})box(signal,{x,.72f,-1.302f},{.08f,1.3f,.03f});
    for(float y:{.09f,1.35f})box(signal,{0,y,-1.302f},{1.14f,.064f,.03f});
    for(int k=0;k<3;++k)box(signal,{k*.18f-.18f,.72f,-1.302f},{.07f,.71f-.17f*k,.03f});
#ifndef GAZE_BASELINE
    m.batches[m.batches.size()-2].inReflectionCapture=false;
    signal.inReflectionCapture=false;
    m.lighting.ambient=.15f;m.lighting.emissiveProxies=false;
    auto &key=m.lighting.lights.emplace_back();
    key.type=gaze::LightType::Directional;
    key.direction={.43f,-.89f,-1};key.intensity=2.1f;
    gaze::ReflectionBox volume;
    volume.origin={0,1.7f,0};volume.low={-5,-.35f,-12};volume.high={5,5,8};
    volume.influenceLow=volume.low;volume.influenceHigh=volume.high;
    volume.fade=.3f;
    m.reflections.push_back(volume);
#endif
    return m;
}
#ifndef GAZE_BASELINE
void verifyHierarchy(const fs::path &out) {
    GLuint z=0,vao=0;
    glCreateVertexArrays(1,&vao);
    glCreateTextures(GL_TEXTURE_2D,1,&z);
    constexpr int w=19,h=13;
    std::vector<float> depths(w*h,.84f);
    depths.back()=.12f;
    glTextureStorage2D(z,1,GL_R32F,w,h);
    glTextureSubImage2D(z,0,0,0,w,h,GL_RED,GL_FLOAT,depths.data());
    gaze::DepthPyramid pyramid;
    pyramid.build(z,vao,w,h);
    std::ofstream log(out/"odd-depth.csv");
    log<<"level,width,height,min_depth_m\n";
    for(unsigned i=0;i<pyramid.levels();++i) {
        int x=std::max(1,w>>i),y=std::max(1,h>>i);
        std::vector<float> layer(x*y);
        glGetTextureImage(pyramid.id(),i,GL_RED,GL_FLOAT,GLsizei(layer.size()*4),layer.data());
        float minZ=*std::min_element(layer.begin(),layer.end());
        log<<i<<','<<x<<','<<y<<','<<minZ<<'\n';
        if(std::abs(minZ-126.f/(1400.f-1399.91f*.12f))>.0001f || minZ!=layer.back())
            throw std::runtime_error("Lost depth at odd boundary");
    }
    glDeleteTextures(1,&z);glDeleteVertexArrays(1,&vao);
}
#endif
}
int main(int argc,char **argv)try {
    if(argc!=4)return 2;
    fs::path out(argv[1]);
    int w=std::stoi(argv[2]),h=std::stoi(argv[3]);
    fs::create_directories(out);
    Display display;
    display.start(w,h,true);
#ifndef GAZE_BASELINE
    verifyHierarchy(out);
#endif
    std::ofstream log(out/"screen.csv");
    log<<"case,wall_ms,levels,history,red_pixels,confidence_pixels\n";
    for(bool road:{false,true}) {
        auto m=concourse(road);
        std::string sceneName=road?"road":"hall";
        auto c=camera({0,1.49f,4.1f},{0,1.07f,-2},46);
        c.grade.exposure=-.44f;
        auto r=createOpenGL(m,{false,true,2});
        std::vector<Placement> items;
        for(auto &b:m.batches)items.push_back({b.source,true,mat4(1),{1,1,1,0}});
        int frame=0;
        auto capture=[&](std::string name) {
            auto start=std::chrono::steady_clock::now();
            auto stats=r->draw(c,w,h,frame++/60.f);
            glFinish();
            double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
            int levels=0,history=0,red=0,hits=0;
#ifndef GAZE_BASELINE
            levels=stats.depthLevels;history=stats.reflectionHistory;
            if(c.graphics.screenReflections && levels!=1+int(std::log2(w)))throw std::runtime_error("depth level count");
            if(w<1000 || c.graphics.reflectionDebug || name==sceneName || !c.graphics.screenReflections) {
                std::vector<uint8_t> rgb(size_t(w)*h*4);
                glGetTextureImage(GLuint(r->preview()),0,GL_RGBA,GL_UNSIGNED_BYTE,GLsizei(rgb.size()),rgb.data());
                // Bottom centre lies entirely on the reflector. Count the red sign
                // independently of the direct view, the side rails and the HUD.
                for(int y=0;y<h/5;++y)for(int x=45*w/100;x<55*w/100;++x) {
                    auto pixel=rgb.data()+(y*w+x)*4;
                    if(c.graphics.reflectionDebug)hits+=pixel[0]>100;
                    else red+=pixel[0]>pixel[1]+42 && pixel[0]>pixel[2]+28;
                }
                if(name==sceneName && (!history || red<w*h/800))
                    throw std::runtime_error("No reflected mobile sign or history");
                if(c.graphics.reflectionDebug && hits<w*h/100)
                    throw std::runtime_error("Low confidence on visible hit");
                if((name=="f100" || name=="f116" || name=="f132") && red>w*h/1500)
                    throw std::runtime_error("Stale reflection after the sign left");
            }
            if((name==sceneName+"-spatial" || !c.graphics.reflectionHistory || name=="cut") && history)
                throw std::runtime_error("Incorrect history after invalidation");
#endif
            log<<name<<','<<ms<<','<<levels<<','<<history<<','<<red<<','<<hits<<std::endl;
            std::cout<<name<<" "<<ms<<" ms  "<<levels<<" "<<history<<std::endl;
            r->save(out/(name+".png"));
        };
#ifdef GAZE_BASELINE
        capture(sceneName);
#else
        r->sync(items);
        capture(sceneName+"-off");
        c.graphics.screenReflections=true;
        capture(sceneName+"-spatial");
        capture(sceneName);
        c.graphics.reflectionDebug=true;
        capture(sceneName+"-confidence");
        c.graphics.reflectionDebug=false;
        if(w<1000 && !road) {
            for(int i=0;i<=32;i++) {
                float x=-4.85f*std::cos(i*6.2831853f/32);
                for(size_t j=items.size()-2;j<items.size();j++)
                    items[j].world=glm::translate(mat4(1),vec3(x,0,0));
                c.eye.x=.26f*std::sin(i*6.2831853f/32);
                r->sync(items);
                capture("f"+std::to_string(100+i));
            }
            c.graphics.reflectionHistory=false;
            capture("without-history");
            c.graphics.reflectionHistory=true;
            capture("restored");
            c.eye.z-=3.25f;
            capture("cut");
        }
#endif
    }
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

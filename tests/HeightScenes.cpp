#include "SceneKit.hpp"
#ifndef GAZE_BASELINE
#include "Height.hpp"
#endif
#include <fstream>
#include <stb_image_write.h>

using namespace lab;
namespace {
float hash2(int i,int j) {
    uint32_t v=uint32_t(i)*1597334677u+uint32_t(j)*3812015801u;
    v=(v^(v>>16u))*2246822519u;
    v=(v^(v>>13u))*3266489917u;
    return float(v^(v>>16u))/4294967296.f;
}
float grain(vec2 p) {
    int i=int(floor(p.x)),j=int(floor(p.y));
    auto t=fract(p);t=t*t*(3.f-2.f*t);
    return mix(mix(hash2(i,j),hash2(i+1,j),t.x),mix(hash2(i,j+1),hash2(i+1,j+1),t.x),t.y);
}
void field(Map &m) {
    constexpr int n=1024;
    std::vector<unsigned char> color(n*n*3),height(n*n);
    for(int j=0;j<n;++j)for(int i=0;i<n;++i) {
        vec2 st=(vec2(i,j)+.5f)/float(n);
        vec2 p=st*vec2(8,10);
        float fine=grain(st*340.f),wear=grain(st*69.f);
        p+=.045f*(vec2(grain(st*23.f),grain(st*27.f+6.f))-.5f)+.024f*(wear-.5f);
        p.x+=.5f*(int(floor(p.y))&1);
        auto cell=ivec2(floor(p));
        float a=hash2(cell.x,cell.y),b=hash2(cell.x+80,cell.y);
        vec2 q=abs(fract(p)-.5f)*vec2(1.63f,1)-vec2(.65f,.34f);
        float sdf=length(max(q,vec2(0)))+std::min(std::max(q.x,q.y),0.f)-.119f;
        float core=1.f-smoothstep(-.069f,.03f,sdf);
        float mottling=(grain(st*40.f)-.5f)*.1f+(fine-.5f)*.048f;
        float z=.1f+core*(.56f+.21f*a)+mottling+.07f*(wear-.5f);
        height[j*n+i]=static_cast<unsigned char>(255*std::clamp(z,0.f,1.f));
        auto brick=mix(vec3(.38f,.285f,.23f),vec3(.69f,.593f,.48f),b);
        vec3 col=mix(vec3(.28f,.258f,.23f),brick,1.f-smoothstep(-.015f,.02f,sdf));
        col+=(mottling+(hash2(i,j)-.5f)*.12f+.054f*(wear-.5f));
        for(int k=0;k<3;++k)color[3*(j*n+i)+k]=static_cast<unsigned char>(255*std::clamp(col[k],0.f,1.f));
    }
    auto append=[](void *dst,void *src,int size) {
        auto &v=static_cast<Image*>(dst)->bytes;
        auto p=static_cast<unsigned char*>(src);
        v.insert(v.end(),p,p+size);
    };
    if(!stbi_write_png_to_func(append,&m.images.emplace_back(),n,n,3,color.data(),3*n) ||
       !stbi_write_png_to_func(append,&m.images.emplace_back(),n,n,1,height.data(),n))
        throw std::runtime_error("height field encode");
}
Map courtyard() {
    auto m=scene();
    field(m);
    auto &b=material(m,vec3(1),.68f);
    quad(b,{0,.5f,0},{4.25f,0,0},{0,0,-3.25f});
    b.color=int(m.images.size()-2);
#ifndef GAZE_BASELINE
    b.heightMap=int(m.images.size()-1);
    b.heightScale=.117f;
    b.heightMode=HeightMode::Displaced;
    gaze::subdivide(b,8);
    if(b.vertices.size()!=257*257 || b.indices.size()!=6*256*256)
        throw std::runtime_error("subdivision topology");
    m.lighting.ambient=.23f;
    auto &key=m.lighting.lights.emplace_back();
    key.type=gaze::LightType::Directional;
    key.direction={.91f,-.46f,.23f};
    key.color={1,.84f,.64f};
    key.intensity=5.f;
#endif
    auto &back=material(m,{.036f,.05f,.07f});
    quad(back,{0,0,-6},{30,0,0},{0,30,0});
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
    if(units<27)return 77;
#endif
    auto m=courtyard();
    Camera c=camera({1.02f,1.67f,3.54f},{0,.49f,0},28);
    auto r=createOpenGL(m,{false,true,2});
    std::ofstream log(out/"height.csv");
    log<<"case,triangles,wall_ms,step_cap\n";
    auto capture=[&](const std::string &name) {
        auto start=std::chrono::steady_clock::now();
        auto stats=r->draw(c,w,h,0);
        glFinish();
        double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        std::cout<<name<<" "<<ms<<std::endl;
        int steps=0;
#ifndef GAZE_BASELINE
        steps=stats.parallaxSteps;
#endif
        log<<name<<','<<stats.triangles<<','<<ms<<','<<steps<<std::endl;
        if(glGetError()!=GL_NO_ERROR)throw std::runtime_error("GL error");
        r->save(out/(name+".png"));
        std::vector<unsigned char> pixels(size_t(w)*h*4);
        glGetTextureImage(GLuint(r->preview()),0,GL_RGBA,GL_UNSIGNED_BYTE,GLsizei(pixels.size()),pixels.data());
        return pixels;
    };
#ifdef GAZE_BASELINE
    capture("baseline");
#else
    c.graphics.heightLimit=HeightMode::Flat;
    auto flat=capture("flat");
    c.graphics.heightLimit=HeightMode::Normal;
    auto normal=capture("normal");
    c.graphics.heightLimit=HeightMode::Parallax;
    c.graphics.heightShadows=false;
    auto lit=capture("pom-open");
    c.graphics.heightShadows=true;
    auto pom=capture("pom");
    c.graphics.heightLimit=HeightMode::Displaced;
    auto displaced=capture("displaced");
    if(flat==normal || normal==lit || lit==pom || pom==displaced)
        throw std::runtime_error("Missing height response");
    int shadow=0;
    for(size_t i=0;i<pom.size();i+=4)if(int(lit[i])-int(pom[i])>5)++shadow;
    if(shadow<w*h/200)throw std::runtime_error("Missing parallax occlusion");
    std::cout<<shadow<<" pixels shadowed by relief"<<std::endl;
    if(w<1000) {
        for(int i=0;i<5;i++) {
            c.graphics.heightLimit=HeightMode::Parallax;
            c.graphics.quality=i;
            int steps=r->draw(c,w,h,0).parallaxSteps;
            if(steps!=3*levels[i].samples)throw std::runtime_error("quality cap");
            glFinish();
            auto start=std::chrono::steady_clock::now();
            for(int frame=0;frame<3;++frame)r->draw(c,w,h,0);
            glFinish();
            double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()/3;
            std::cout<<"tier "<<i<<" cap "<<steps<<" average wall ms "<<ms<<std::endl;
        }
    }
#endif
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

#include "SceneKit.hpp"
#include <fstream>
#include <iomanip>
#include <sstream>
using namespace lab;
namespace {
Map scenery(bool mill) {
    auto m=scene();
#ifndef GAZE_BASELINE
    m.lighting.sun=1;m.lighting.ambient=mill?.23f:.62f;m.lighting.atmosphere=false;
    m.fogVolumes.push_back({{-4,-.5f,-20},{4,3.8f,-1},{.95f,.89f,.74f},.036f,1.4f});
    m.fogVolumes.push_back({{-3,0,-12},{5,1.08f,6},{.7f,.87f,.95f},.055f,.45f});
#endif
    auto &earth=material(m,mill?vec3(.39f,.35f,.3f):vec3(.12f,.09f,.048f),.8f);
    quad(earth,{0,0,-15},{120,0,0},{0,0,-100});
    if(mill) {
        auto &plaster=material(m,{.68,.64,.59});
        box(plaster,{4.4f,3.3f,-11},{.25f,6.6f,42});
        box(plaster,{-4.4f,.63f,-11},{.25f,1.26f,42});
        box(plaster,{-4.4f,5.77f,-11},{.25f,1.7f,42});
        box(plaster,{0,3.3f,-32},{9,6.6f,.2f});
        box(plaster,{0,6.6f,-11},{9,.18f,42});
        auto &steel=material(m,{.18,.21,.23},.47f,.68f);
        for(int i=0;i<14;i++) {
            float z=8.5f-3.f*i;
            box(steel,{-4.25f,3.18f,z},{.37f,6.36f,.91f});
            box(steel,{4.2f,3.18f,z},{.24f,6.36f,.38f});
            box(steel,{0,6.16f,z},{8.5f,.53f,.21f});
            box(steel,{-4.25f,3.18f,z-1.5f},{.16f,4.4f,.105f});
        }
        for(float y:{1.23f,3.05f,4.96f})box(steel,{-4.18f,y,-11},{.23f,.12f,42});
        for(float x:{-1.1f,1.1f})box(steel,{x,.032f,-11},{.058f,.064f,40});
        auto &brass=material(m,{.69,.314,.083},.4f,.65f);
        for(float y:{2.17f,2.4f,2.63f})box(brass,{4,y,-11},{.12f,.12f,41});
        auto &pine=material(m,{.44,.224,.103},.66f);
        for(int i=0;i<13;++i) {
            vec3 p(2.85f*sin(2.04f*i)+.1f,.57f,1.f-i*2.35f);
            box(pine,p,{1.14f,1.14f,1.14f});
            for(float side:{-1.f,1.f}) {
                box(pine,p+vec3(side*.48f,0,0),{.06f,1.23f,1.22f});
                box(pine,p+vec3(0,side*.475f,0),{1.22f,.06f,1.22f});
            }
        }
#ifndef GAZE_BASELINE
        for(int i=0;i<3;i++) {
            gaze::Light l;l.type=gaze::LightType::Spot;
            l.position={2.9f,5.8f,-2.f-i*8.f};
            l.direction=normalize(vec3(-.57,-1,.27));l.color={.24,.61,1.f};
            l.intensity=125;l.range=10;l.inner=.18f;l.outer=.32f;
            m.lighting.lights.push_back(l);
        }
#endif
    } else {
        auto triangle=[](Batch &b,vec3 p,vec3 q,vec3 r,float intensity) {
            vec3 n=normalize(cross(q-p,r-p));
            auto i=uint32_t(b.vertices.size());
            for(auto v:{p,q,r}) {
                Vertex vertex{v,n,{v.x,v.y}};
                vertex.color=vec4(vec3(intensity),1);
                b.vertices.push_back(vertex);
            }
            b.indices.insert(b.indices.end(),{i,i+1,i+2});
        };
        auto &trail=material(m,{.29,.21,.115},.84f);
        for(int i=0;i<148;i++) {
            size_t first=trail.vertices.size();
            float x=.54f*sin(i*.1125f);
            box(trail,{x,.11f,6.f-i*.28f},{2.4f,.12f,.267f});
            for(size_t j=first;j<trail.vertices.size();++j)
                trail.vertices[j].color=vec4(vec3(.68f+.32f*fract(i*.618034f)),1);
        }
        for(float side:{-1.f,1.f})for(int j=0;j<20;j++) {
            float x=.54f*sin(j*.90f)+side*1.14f;
            float z=6.f-j*2.24f;
            box(trail,{x,.38f,z},{.077f,.76f,.077f});
            vec3 a{x,.724f,z},b{.54f*sin((j+1)*.90f)+side*1.14f,.724f,z-2.24f};
            triangle(trail,a,b,a+vec3(0,.044f,0),.8f);
            triangle(trail,b,b+vec3(0,.044f,0),a+vec3(0,.044f,0),.8f);
        }
        material(m,{.105,.056,.031},.91f);
        auto &leaves=material(m,{.062,.172,.051},.84f);
        auto &wood=m.batches[m.batches.size()-2];
        for(int i=0;i<235;i++) {
            float x=(i%2?-1:1)*(2.1f+17.9f*fract(i*.618034f));
            float z=5.f-52.f*fract(i*.43243f);
            float h=6.7f+7.9f*fract(i*.33956f),r=.085f+.174f*fract(i*.4256f);
            // A break in the western canopy admits light across the trail.
            float opening=z-x*.78f;
            if(x<-4 && opening>-12 && opening<3 && i%5!=0)continue;
            auto trunk=[&](int side,float y) {
                float t=side*.78539816f;
                return vec3(x,h*y,z)+vec3(cos(t),0,sin(t))*r*(1.17f-y);
            };
            for(int j=0;j<8;j++) {
                float tint=.43f+.54f*fract(j*.176f+i*.683f);
                triangle(wood,trunk(j,0),trunk(j,1),trunk(j+1,1),tint);
                triangle(wood,trunk(j,0),trunk(j+1,1),trunk(j+1,0),tint);
            }
            for(int j=0;j<13;j++) {
                float fraction=j/13.f;
                vec3 root{x,h*(.50f+.54f*fraction),z};
                for(int k=0;k<8;++k) {
                    float t=k*.78539816f+j*1.72f+i*1.873f;
                    vec3 dir(cos(t),0,sin(t)),side(-dir.z,0,dir.x);
                    float spread=(1.f-fraction)*(.94f+.73f*fract(t*3.87f));
                    vec3 tip=root+(dir-vec3(0,.29f,0))*spread;
                    float tint=.4f+.73f*fract(t*5.79f);
                    for(float sign:{-1.f,1.f}) {
                        vec3 edge=root+(.51f*dir+sign*.29f*side-vec3(0,.36f,0))*spread;
                        triangle(leaves,root,edge,tip,tint);
                        for(int s=0;s<3;s++) {
                            vec3 v=mix(root,tip,.23f+.2f*s);
                            vec3 p=v+(sign*.38f*side+dir*.26f-vec3(0,.42f,0))*spread;
                            triangle(leaves,v,p,v+.33f*spread*dir,tint*.75f);
                        }
                    }
                }
            }
        }
        auto &undergrowth=material(m,{.144,.254,.049},.94f);
        for(int i=0;i<1550;++i) {
            float z=5.f-31.f*fract(i*.4514f);
            float x=.54f*sin((6.f-z)*.402f)+(i%2?-1:1)*(1.36f+7.f*fract(.2187f*i));
            vec3 base(x,0,z);
            for(int j=0;j<10;j++) {
                float t=j*2.39f+i*3.28f,h=.14f+.61f*fract(i*.713f+j*.613f);
                vec3 dir(cos(t),0,sin(t)),side(-dir.z,0,dir.x);
                vec3 a=base+(dir*.4f+vec3(0,.69f,0))*h,b=a+side*h*.074f;
                float tint=.44f+.83f*fract(t*5.62f);
                triangle(undergrowth,base,a,b,tint);
                triangle(undergrowth,a,b,base+h*(dir*.91f+vec3(0,.51,0)),tint);
            }
        }
    }
    return m;
}
#ifndef GAZE_BASELINE
void curve(Renderer &renderer,const Stats &s,fs::path out,const Camera &c) {
    auto dim=s.fogGrid;
    std::ofstream rows(out/"transmission.csv");
    rows<<"distance_m,integrated,analytic\n";
    int x=dim.x/2,y=dim.y/2;
    vec2 ndc=2.f*(vec2(x,y)+.5f)/vec2(dim)-1.f;
    float scale=length(vec3(ndc*vec2(16.f/9,1)*std::tan(radians(c.fov)*.5f),1));
    float last=1;
    for(int k=0;k<dim.z;k++) {
        float z=.09f*std::pow(2000.f,(k+1.f)/dim.z);
        float ref=std::exp(-c.graphics.fogDensity*(z-.09f)*scale);
        auto value=renderer.readFog(x,y,k);
        rows<<z<<','<<value.a<<','<<ref<<'\n';
        if(!(value.a<=last && abs(value.a-ref)<.0015f && all(greaterThanEqual(vec3(value),vec3(0)))))
            throw std::runtime_error("Invalid volume integral");
        last=value.a;
    }
}
#endif
}
int main(int argc,char **argv)try {
    if(argc!=4)return 2;
    fs::path out(argv[1]);
    int w=std::stoi(argv[2]),h=std::stoi(argv[3]);
    fs::create_directories(out);
#ifndef GAZE_BASELINE
    if(w<1000) {
        auto fixture=out/"fog.gltf";
        fs::copy_file("tests/photometry/fixture.gltf",fixture,fs::copy_options::overwrite_existing);
        std::ofstream(out/"fog.gltf.render.json")
            <<R"({"fogVolumes":[{"low":[-2,0,-8],"high":[4,3,-2],"density":0.052,"albedo":[0.86,0.8,0.74],"fade":0.8}]})";
        Map authored(fixture);
        if(authored.fogVolumes.size()!=1 || authored.fogVolumes[0].high.z!=-2 || authored.fogVolumes[0].density!=.052f)
            throw std::runtime_error("Missing authored fog volume");
        for(int i=0;i<3;i++) {
            auto invalid=authored.fogVolumes.front();
            if(i==0)invalid.density=-.1f;
            if(i==1)invalid.albedo.x=1.1f;
            if(i==2)invalid.high.y=invalid.low.y;
            try {invalid.validate();} catch(const std::invalid_argument &) {continue;}
            throw std::runtime_error("Invalid fog volume accepted");
        }
    }
#endif
    Display display;
    display.start(w,h,true);
    std::ofstream log(out/"fog.csv");
    log<<"case,wall_ms,width,height,slices,history,lights\n";
    for(bool mill:{false,true}) {
        auto m=scenery(mill);
        auto r=createOpenGL(m,{false,true,2});
        auto c=camera({1.34f,1.86f,5.3f},{-1.41f,2.38f,-6.5f},54);
        c.grade.exposure=.08f;
        c.graphics.clouds=0;
        std::string name=mill?"mill-":"trail-";
#ifdef GAZE_BASELINE
        r->draw(c,w,h,0);r->save(out/(name+"original.png"));
#else
        auto &g=c.graphics;
        g.localShadows=mill;
        g.fogDensity=.014f;
        auto capture=[&](std::string mode,float time=0) {
            auto start=std::chrono::steady_clock::now();
            auto stats=r->draw(c,w,h,time);
            glFinish();
            double elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
            auto s=stats.fogGrid;
            std::string key=mode.starts_with("motion/")?mode:name+mode;
            log<<key<<','<<elapsed<<','<<s.x<<','<<s.y<<','<<s.z<<','<<stats.fogHistory<<','<<stats.fogLights<<std::endl;
            r->save(out/(key+".png"));
            std::cout<<key<<" "<<elapsed<<" ms "<<s.x<<" x "<<s.y<<" x "<<s.z<<std::endl;
            if((mode=="on" && s.z!=64) || ((mode=="low" || mode=="off") && s.z) ||
               (mode=="cached" && !stats.fogHistory) || (mode=="cut" && stats.fogHistory))
                throw std::runtime_error("Unexpected fog history or grid");
            return stats;
        };
        capture("off");
        g.volumetricFog=true;
        g.fogShadows=false;capture("open");
        g.fogShadows=true;capture("on");
        g.fogDebug=1;capture("transmission");
        g.fogDebug=2;capture("scattering");
        if(w<1000) {
            g.fogDebug=0;
            g.fogVolumes=false;
            auto stats=capture("uniform");
            if(mill)curve(*r,stats,out,c);
            g.fogVolumes=true;
            g.fogAnisotropy=0;capture("isotropic");
            g.fogAnisotropy=.53f;
            capture("start");
            capture("cached",.016f);
            if(mill) {
                fs::create_directories(out/"motion");
                for(int i=0;i<21;++i) {
                    c.eye.x=1.34f-.91f*(1.f-cos(i*.314159265f));
                    std::ostringstream file;
                    file<<"motion/f"<<std::setw(3)<<std::setfill('0')<<i;
                    capture(file.str(),float(i+2)/60.f);
                }
            }
            c.eye.z-=4.2f;
            capture("cut",.4f);
            g.quality=0;capture("low",.41f);
        }
#endif
    }
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

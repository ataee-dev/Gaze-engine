#include "Coupe.hpp"
#include <fstream>
#include <array>
using namespace lab;
namespace {
void finish(Batch &b,float depth,vec3 absorb,float ior=1.5f,int id=0) {
    b.dielectric=vec3(std::pow((ior-1)/(ior+1),2.f));
#ifndef GAZE_BASELINE
    b.materialId=id;
    b.ior=ior;b.extinction=absorb;b.thickness=depth;b.transmission=1;
    b.faces=gaze::Faces::Front;
#endif
}
void studio(Map &m) {
#ifndef GAZE_BASELINE
    m.lighting.sun=.4f;m.lighting.ambient=.58f;
    m.lighting.emissiveProxies=false;
    for(float side:{-1.f,1.f}) {
        auto &l=m.lighting.lights.emplace_back();
        l.position={side*3.2f,4.2f,2.1f};l.color=side>0?vec3(.69,.85,1.):vec3(1.,.79,.53);
        l.intensity=18.f;l.range=11.f;
    }
#endif
    auto &wall=material(m,{.68,.7,.69},.59f);
    quad(wall,{0,2,-1.44f},{16,0,0},{0,10,0});
    quad(wall,{0,0,0},{22,0,0},{0,0,-12});
    auto &tile=material(m,{.081,.102,.127},.27f);
    for(int i=-20;i<=20;i++)for(int j=0;j<20;j++)if((i+j)%2==0)
        quad(tile,{i*.246f,j*.246f,-1.432f},{.242f,0,0},{0,.242f,0});
    auto &rail=material(m,{.1,.07,.057},.15f,.88f);
    for(int i=-19;i<=19;i++)
        box(rail,{.23f*i,.165f,-.89f},{.132f,.33f,.068f});
}
Map tiles() {
    auto m=scene();studio(m);
    auto &bronze=material(m,{.61,.38,.16},.2f,.81f);
    for(float y:{.09f,1.165f,2.27f,3.355f})
        box(bronze,{0,y,0},{6.64f,.035f,.09f});
    for(int j=0;j<=5;j++)box(bronze,{(j-2.5f)*1.31f,1.725f,0},{.028f,3.28f,.09f});
    for(int i=0;i<5;i++) {
        auto &ball=material(m,vec3(.69,.037,.012)*(.8f+.05f*i),.24f,.31f);
        for(int j=0;j<3;j++)sphere(ball,{(i-2)*1.31f,.63f+j*1.1f,-.68f},.31f,24);
    }
    const vec3 sigma[]={{0,0,0},{3.6,.38,1.7},{.16,1.82,5.4},{6.7,1.7,.29},{0,0,0}};
    for(int j=0;j<3;j++)for(int i=0;i<5;i++) {
        float thickness=std::array{.38f,.16f,.045f}[j];
        auto &pane=material(m,vec3(1),i==4?.64f-.105f*j:.073f);
        finish(pane,thickness,sigma[i],1.52f,i+j*5);
        box(pane,{(i-2)*1.31f,.63f+j*1.1f,.04f},{1.223f,.995f,thickness});
    }
    return m;
}
// A lathed hurricane lamp with an open, rolled rim and a separate foot.
void turn(Batch &b,const std::vector<vec2> &profile) {
    constexpr int n=120;
    for(size_t j=1;j<profile.size();j++) {
        auto a=profile[j-1],z=profile[j],d=normalize(z-a);
        uint32_t base=uint32_t(b.vertices.size());
        for(int i=0;i<=n;i++) {
            float t=6.283185307f*i/n;
            vec3 radial(cos(t),0,sin(t));
            for(auto v:{a,z})b.vertices.push_back({radial*v.x+vec3(0,v.y,0),
                radial*d.y-vec3(0,d.x,0),vec2(float(i)/n,v.y*.5f)});
            uint32_t k=base+2*i;
            if(i)b.indices.insert(b.indices.end(),{k-2,k-1,k,k,k-1,k+1});
        }
    }
}
Map vessel() {
    auto m=scene();studio(m);
    auto &brass=material(m,{.73,.41,.13},.21f,.85f);
    turn(brass,{{0,0},{.75f,.006f},{.77f,.045f},{.76f,.087f},{.68f,.12f},{.28f,.158f},
                {.14f,.22f},{.08f,.3f},{.08f,.5f},{.19f,.565f},{.38f,.597f},{.4f,.655f},{0,.667f}});
    auto &wax=material(m,{.91,.73,.47},.61f);wax.emissive={.42,.156,.041};
    turn(wax,{{.24f,.64f},{.245f,1.21f},{.21f,1.263f},{0,1.244f}});
    auto &wick=material(m,vec3(.012f));
    box(wick,{0,1.29f,0},{.022f,.14f,.022f});
    auto &flame=material(m,vec3(1));flame.emissive={12,3,.32};
    ellipse(flame,{0,1.462f,0},{.068f,.147f,.069f},24);
#ifndef GAZE_BASELINE
    auto &light=m.lighting.lights.emplace_back();
    light.position={0,1.47f,.08f};light.intensity=.38f;light.color={1,.41,.068};light.range=2.2f;
#endif
    auto &body=material(m,vec3(.97f,1.f,1.f),.076f);
    finish(body,.109f,{4.9f,.89f,.45f},1.49f);
    std::vector<vec2> profile={{.32f,.624f},{.38f,.646f}};
    for(int i=1;i<=38;i++) {
        float t=float(i)/38;
        profile.emplace_back(.38f+.25f*std::sin(3.14159265f*std::pow(t,.72f))+.082f*t,.646f+1.53f*t);
    }
    profile.insert(profile.end(),{{.47f,2.185f},{.466f,2.203f},{.438f,2.211f},{.42f,2.201f},{.42f,2.176f}});
    for(int i=39;i>=1;i--)profile.push_back(profile[i]-vec2(.041f,0));
    turn(body,profile);
    return m;
}
void rounded(Batch &b,vec3 p,vec3 radius) {
    // Smooth fourth-power superellipsoid, with a continuous outward normal.
    size_t base=b.vertices.size();
    sphere(b,vec3(0),1,28);
    for(size_t i=base;i<b.vertices.size();i++) {
        auto &v=b.vertices[i];
        vec3 q=glm::sign(v.p)*glm::sqrt(glm::abs(v.p));
        v.n=normalize(q*q*q/radius);
        v.p=p+radius*q;
    }
}
void tube(Batch &b,vec3 a,vec3 z,float radius) {
    vec3 n=normalize(z-a),r=normalize(cross(n,abs(n.y)>.9f?vec3(1,0,0):vec3(0,1,0))),v=cross(n,r);
    for(int i=0;i<=16;i++) {
        float t=6.283185307f*i/16;
        vec3 normal=r*cos(t)+v*sin(t);
        uint32_t k=uint32_t(b.vertices.size());
        for(vec3 end:{a,z})b.vertices.push_back({end+radius*normal,normal,{0,0}});
        if(i)b.indices.insert(b.indices.end(),{k-2,k,k-1,k,k+1,k-1});
    }
}
Map cabin() {
    auto m=scene();
    auto &road=material(m,{.13,.14,.15},.73f);
    quad(road,{0,0,0},{36,0,0},{0,0,-36});
#ifdef GAZE_BASELINE
    road.name="Asphalt";
#else
    m.outdoor=true;
    m.lighting.sun=1;m.lighting.ambient=1;m.lighting.atmosphere=true;
    m.lighting.emissiveProxies=false;
#endif
    auto &shell=material(m,{.58f,.043f,.009f},.17f,.52f);
    ellipse(shell,{0,.52f,0},{1.18f,.39f,2.25f},48);
    ellipse(shell,{0,1.65f,-.47f},{1.019f,.062f,.821f},42);
    for(float side:{-1.f,1.f}) {
        ellipse(shell,{side*1.013f,.74f,.25f},{.16f,.26f,1.65f},32);
        tube(shell,{side*1.042f,.934f,.947f},{side*.895f,1.64f,-.044f},.063f);
        ellipse(shell,{side*1.21f,1.04f,.6f},{.18f,.073f,.124f},24);
    }
    auto &leather=material(m,{.164f,.065f,.029f},.48f);
    for(float side:{-1.f,1.f}) {
        float x=side*.51f;
        rounded(leather,{x,1.023f,-.59f},{.346f,.323f,.091f});
        rounded(leather,{x,1.469f,-.571f},{.186f,.097f,.086f});
        for(float edge:{-1.f,1.f}) {
            rounded(leather,{x+.27f*edge,1.052f,-.474f},{.084f,.268f,.087f});
        }
        for(int j=0;j<7;j++)rounded(leather,{x+.058f*(j-3),1.132f,-.493f},{.028f,.154f,.023f});
    }
    auto &rubber=material(m,vec3(.017f,.019f,.021f),.44f);
    rounded(rubber,{0,.903f,.623f},{1.085f,.096f,.232f});
    rounded(rubber,{.5f,.994f,.535f},{.253f,.105f,.131f});
    for(float side:{-1.f,1.f}) {
        tube(rubber,{side*1.007f,.938f,.971f},{side*.859f,1.622f,.001f},.023f);
        tube(rubber,{side*.86f,1.58f,-.06f},{side*.91f,.92f,-1.25f},.082f);
        rounded(rubber,{side*.978f,.95f,-.1f},{.061f,.09f,.95f});
    }
    vec3 prev{};
    for(int i=0;i<=64;i++) {
        float a=6.283185307f*i/64;
        vec3 p={.5f+.219f*cos(a),1.133f+.213f*sin(a),.31f-.084f*sin(a)};
        if(i)tube(rubber,prev,p,.022f);
        prev=p;
    }
    rounded(rubber,{.5f,1.133f,.31f},{.101f,.066f,.053f});
    rounded(rubber,{0,1.501f,.095f},{.159f,.057f,.032f});
    tube(rubber,{0,1.497f,.091f},{0,1.642f,-.035f},.017f);
    auto &chrome=material(m,vec3(.54f),.22f,.93f);
    for(float side:{-1.f,1.f}) {
        for(float edge:{-1.f,1.f})
            tube(chrome,{side*.51f+edge*.096f,1.323f,-.57f},{side*.51f+edge*.096f,1.445f,-.57f},.014f);
        tube(chrome,{.5f,1.12f,.311f},{.5f+side*.208f,1.178f,.296f},.019f);
    }
    tube(chrome,{.5f,1.12f,.311f},{.5f,.931f,.39f},.021f);
    rounded(chrome,{.5f,1.133f,.368f},{.022f,.02f,.003f});
    for(int i=0;i<18;i++) {
        float a=float(i)/18.f,b=float(i+1)/18.f;
        tube(rubber,{-.99f+a*1.98f,.97f,.92f+.17f*(1.f-pow(2.f*a-1.f,2.f))},
                    {-.99f+b*1.98f,.97f,.92f+.17f*(1.f-pow(2.f*b-1.f,2.f))},.021f);
    }
    auto &fence=material(m,{.092f,.1f,.12f},.39f,.49f);
    for(int i=-7;i<=7;i++) {
        box(fence,{i*1.4f,1.52f,-6},{.062f,3.1f,.081f});
        box(fence,{0,.2f+i*.21f+1.6f,-6},{20,.022f,.031f});
    }
    auto &screen=material(m,vec3(.9f,.97f,.99f),.076f);
    finish(screen,.014f,{14,3,5},1.515f);
    for(int y=0;y<=16;y++)for(int i=0;i<=64;i++) {
        float u=float(y)/16,x=i/32.f-1.f;
        vec3 p={x*(1.035f-u*.14f),.958f+.667f*u,.92f-u*.94f+.177f*(1.f-x*x)};
        vec3 normal=normalize(cross(vec3(1.035f-u*.14f,0,-.354f*x),vec3(-.14f*x,.667f,-.94f)));
        uint32_t k=uint32_t(screen.vertices.size());
        screen.vertices.push_back({p,normal,vec2(.5f+.5f*x,u)});
        if(i && y)screen.indices.insert(screen.indices.end(),{k-66,k-65,k,k-66,k,k-1});
    }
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
    std::ofstream log(out/"glass.csv");
    log<<"case,wall_ms,samples,draws\n";
    for(std::string scene:{"tiles","vessel","windshield"}) {
        auto m=scene=="tiles"?tiles():scene=="vessel"?vessel():cabin();
        auto r=createOpenGL(m,{false,true,2});
        auto c=scene=="tiles"?camera({.65f,1.99f,6.54f},{0,1.736f,0},35):
               scene=="vessel"?camera({.9f,1.7f,3.76f},{0,1.13f,0},37):
               camera({.74f,1.56f,3.22f},{0,1.25f,.37f},30);
        c.grade.exposure=scene=="windshield"?-.85f:-.4f;
        c.grade.bloom=.115f;c.sky.hour=15.4f;
        auto draw=[&](std::string mode) {
            auto start=std::chrono::steady_clock::now();
            auto stats=r->draw(c,w,h,0);
            glFinish();
            double elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
            std::string name=scene+"-"+mode;
            std::cout<<name<<" "<<elapsed<<" ms"<<std::endl;
#ifndef GAZE_BASELINE
            log<<name<<','<<elapsed<<','<<stats.transmissionSamples<<','<<stats.draws<<std::endl;
            if((mode=="off")!=(!stats.transmissionSamples) || glGetError()!=GL_NO_ERROR)
                throw std::runtime_error("Optical shader or GL state");
#endif
            r->save(out/(name+".png"));
        };
#ifdef GAZE_BASELINE
        draw("original");
#else
        draw("off");
        c.graphics.transmission=true;draw("on");
        if(w==640 && scene=="tiles") {
            std::vector<gaze::MaterialEdit> edits;
            for(auto &b:m.batches)if(b.transmission>0)edits.push_back(gaze::MaterialEdit::from(b));
            auto original=edits;
            for(auto &e:edits)e.roughness=.06f;
            r->materials(edits);draw("smooth");
            for(auto &e:edits)e.ior=1;
            r->materials(edits);draw("unity");
            for(auto &e:edits)e.thickness=0;
            r->materials(edits);draw("thin");
            r->materials(original);draw("restored");
        }
#endif
    }
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

// Independent CPU integrator for the two controlled, untextured studio cases.
// It never reads GL buffers or the real-time renderer's lighting output.
#include "ReflectionStudio.hpp"
#include "Transport.hpp"
#include <stb_image_write.h>
#include <atomic>
#include <fstream>
#include <thread>
using namespace lab;
namespace {
constexpr float pi=3.14159265359f;
struct Generator {
    uint32_t state;
    float sample() {
        state=state*747796405u+2891336453u;
        uint32_t word=((state>>((state>>28)+4))^state)*277803737u;
        return float(((word>>22)^word)>>8)/16777216.f;
    }
};
struct Surface { vec3 a,b,c,tint,f0;float rough,metal; };
std::vector<Surface> prepare(Map &m) {
    std::vector<Surface> result;
    for(auto &b:m.batches) {
        if(b.transforms.size()!=1)throw std::runtime_error("Expected a single studio instance");
        auto model=b.transforms.front();
        auto normal=transpose(inverse(mat3(model)));
        std::vector<uint32_t> indices;
        for(size_t i=0;i<b.indices.size();i+=3) {
            auto &a=b.vertices[b.indices[i]],&q=b.vertices[b.indices[i+1]],&r=b.vertices[b.indices[i+2]];
            auto area=cross(mat3(model)*(q.p-a.p),mat3(model)*(r.p-a.p));
            if(dot(area,area)<1.e-13f)continue;
            result.push_back({normalize(normal*a.n),normalize(normal*q.n),normalize(normal*r.n),b.tint,
                              mix(b.dielectric,b.tint,b.metallic),b.roughness,b.metallic});
            indices.insert(indices.end(),b.indices.begin()+i,b.indices.begin()+i+3);
        }
        b.indices.swap(indices);
    }
    return result;
}
struct Lobe {vec3 value;float pdf;};
float choice(const Surface &s){return s.metal==1.f?1.f:clamp(.24f+s.metal*.59f,.24f,.95f);}
Lobe evaluate(const Surface &s,vec3 n,vec3 wi,vec3 wo) {
    float nl=dot(n,wi),nv=dot(n,wo);
    if(nl<=0 || nv<=0)return {{0,0,0},0};
    vec3 h=normalize(wi+wo);
    float nh=clamp(dot(n,h),0.f,1.f),vh=clamp(dot(wo,h),.000001f,1.f);
    float a=s.rough*s.rough;
    float d=nh*nh*(a*a-1.f)+1.f;
    float distribution=a*a/(pi*d*d);
    auto smith=[&](float t){return std::sqrt(a*a+(1.f-a*a)*t*t);};
    vec3 F=s.f0+(1.f-s.f0)*std::pow(1.f-vh,5.f);
    vec3 brdf=(1.f-F)*s.tint*(1.f-s.metal)/pi+F*(.5f*distribution/(nl*smith(nv)+nv*smith(nl)));
    float pdf=mix(nl/pi,distribution*nh/(4.f*vh),choice(s));
    return {nl*brdf,pdf};
}
vec3 path(const Map &m,const gaze::Transport &scene,const std::vector<Surface> &data,
          vec3 start,vec3 ray,Generator &rng) {
    vec3 throughput(1),sum(0);
    for(int i=0;i<4;i++) {
        auto hit=scene.trace(start,ray);
        if(hit.face<0)break;
        const auto &s=data[hit.face];
        vec3 n=normalize(s.a*(1.f-hit.uv.x-hit.uv.y)+hit.uv.x*s.b+hit.uv.y*s.c);
        if(dot(n,ray)>0)n=-n;
        vec3 p=start+hit.distance*ray;
        start=p+n*.0005f;
        sum+=throughput*scene.faces()[hit.face].emission;
        for(const auto &light:m.lighting.lights) {
            auto v=light.position-p;
            float distance=length(v);
            vec3 l=v/distance;
            if(dot(n,l)<=0 || scene.trace(start,l,distance-.001f,true).face>=0)continue;
            vec3 intensity=light.color*light.intensity/(dot(v,v)+light.radius*light.radius);
            sum+=throughput*evaluate(s,n,l,-ray).value*intensity;
        }
        if(i==3)break;
        vec3 t=normalize(cross(n,std::abs(n.z)<.99f?vec3(0,0,1):vec3(1,0,0)));
        bool glossy=rng.sample()<choice(s);
        float u=rng.sample(),phi=2*pi*rng.sample(),a=s.rough*s.rough;
        float z=glossy?std::sqrt((1-u)/(1+(a*a-1)*u)):std::sqrt(1-u);
        vec3 d=n*z+std::sqrt(std::max(0.f,1-z*z))*(std::cos(phi)*t+std::sin(phi)*cross(n,t));
        auto next=glossy?reflect(ray,d):d;
        auto lobe=evaluate(s,n,next,-ray);
        if(lobe.pdf<=0.f)break;
        throughput*=lobe.value/lobe.pdf;
        ray=next;
    }
    return sum;
}
}
int main(int argc,char **argv)try {
    if(argc!=5)return 2;
    fs::path out(argv[1]);
    int w=std::stoi(argv[2]),h=std::stoi(argv[3]),samples=std::stoi(argv[4]);
    if(w<1 || w>8192 || h<1 || h>8192 || samples<1 || samples>65536)return 2;
    fs::create_directories(out);
    std::ofstream log(out/"reference.csv");
    log<<"case,width,height,spp,max_hits,wall_ms,center_R,center_G,center_B\n";
    for(bool car:{false,true}) {
        auto begin=std::chrono::steady_clock::now();
        auto m=room(car);
        auto data=prepare(m);
        gaze::Transport scene(m);
        auto c=studioCamera(car);
        auto rotation=transpose(mat3(lookAt(c.eye,c.target,vec3(0,1,0))));
        float f=h*.5f/std::tan(radians(c.fov)*.5f);
        std::vector<unsigned char> png(w*h*3);
        std::vector<vec3> linear(w*h);
        std::atomic<int> row=0;
        auto work=[&]() {
            for(int y=row++;y<h;y=row++)for(int x=0;x<w;x++) {
                Generator rng{uint32_t(x+y*w+1)*2654435761u};
                vec3 rgb(0);
                for(int s=0;s<samples;s++) {
                    float px=x+rng.sample()-.5f*w,py=.5f*h-y-rng.sample();
                    vec3 ray=normalize(rotation*vec3(px,py,-f));
                    rgb+=path(m,scene,data,c.eye,ray,rng);
                }
                linear[x+w*y]=rgb/float(samples);
                rgb=linear[x+w*y]*std::exp2(c.grade.exposure)*1.15f;
                vec3 film=rgb*(2.51f*rgb+.03f)/(rgb*(2.43f*rgb+.59f)+.14f);
                for(int k=0;k<3;k++)png[3*(x+w*y)+k]=uint8_t(255.f*std::pow(clamp(film[k],0.f,1.f),1.f/2.2f)+.5f);
            }
        };
        std::vector<std::jthread> workers;
        for(int i=0;i<3;i++)workers.emplace_back(work);
        workers.clear();
        std::string name=car?"car":"room";
        vec3 middle=linear[w/2+w*(h/2)];
        double elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();
        log<<name<<','<<w<<','<<h<<','<<samples<<",4,"<<elapsed<<','<<middle.r<<','<<middle.g<<','<<middle.b<<std::endl;
        if(!stbi_write_png((out/(name+".png")).string().c_str(),w,h,3,png.data(),w*3))return 1;
        if(!car && middle.g<2.8f)throw std::runtime_error("Reference missed the hidden panel");
    }
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

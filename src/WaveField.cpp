#include "WaveField.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>

namespace gaze {
namespace {
constexpr float tau=6.28318530718f,gravity=9.81f;
using glm::vec2;
using glm::vec3;
using glm::vec4;
}
void WaveField::inverse(std::span<Complex> a,int n) {
    if(n<=0 || n>4096 || (n&(n-1)) || int(a.size())!=n*n)
        throw std::invalid_argument("Expected a square power-of-two transform");
    // In-place radix-2 DIT, positive sign and 1/N per axis.
    for(int stride:{1,n})for(int line=0;line<n;line++) {
        Complex *p=&a[line*(n/stride)];
        for(int i=1,j=0;i<n;++i) {
            int bit=n/2;
            for(;j&bit;bit>>=1)j^=bit;
            j^=bit;
            if(i<j)std::swap(p[i*stride],p[j*stride]);
        }
        for(int size=2;size<=n;size*=2) {
            auto step=std::polar(1.f,tau/size);
            for(int start=0;start<n;start+=size) {
                Complex phase=1;
                for(int j=0;j<size/2;++j) {
                    auto &lo=p[(start+j)*stride],&hi=p[(start+j+size/2)*stride];
                    Complex t=phase*hi;
                    hi=lo-t;
                    lo+=t;
                    phase*=step;
                }
            }
        }
        for(int i=0;i<n;i++)p[i*stride]/=float(n);
    }
}
void WaveField::seed() {
    int n=state.resolution;
    initial.assign(n*n,Component{});
    transform.resize(n*n*3);
    // Sample by signed wave vector instead of generation order so changing
    // resolution keeps the phases of all shared modes.
    auto unit=[](unsigned key){
        key^=key>>16;key*=0x7feb352du;
        key^=key>>15;key*=0x846ca68bu;
        key^=key>>16;
        return (float(key>>8)+.5f)/16777216.f;
    };
    vec2 wind(std::cos(state.heading),std::sin(state.heading));
    float L=state.speed*state.speed/gravity,energy=0;
    for(int j=0;j<n;++j)for(int i=0;i<n;++i) {
        // Omit self-conjugate Nyquist lines for the odd displacement kernel.
        if((!i && !j) || i==n/2 || j==n/2)continue;
        int x=i<n/2?i:i-n,y=j<n/2?j:j-n;
        unsigned key=unsigned((y+256)*512+x+256)*2u;
        vec2 k=vec2(x,y)*(tau/period);
        float f=glm::length(k);
        vec2 d=k/f;
        float heading=glm::dot(d,wind);
        float k2=f*f;
        float phillips=std::exp(-1.f/(k2*L*L)-k2*.016f)*heading*heading/(k2*k2);
        if(heading<0)phillips*=.075f;
        float r=std::sqrt(-std::log(unit(key))*phillips);
        auto h=std::polar(r,tau*unit(key+1));
        initial[j*n+i]={h,d,std::sqrt(gravity*f)};
        energy+=2.f*std::norm(h);
    }
    // Set the expected significant height to the fully developed sea
    // estimate, with an independent artist amplitude multiplier.
    float sigma=.21f*L*.25f;
    float scale=n*n*sigma/std::sqrt(std::max(1.e-12f,energy));
    for(auto &k:initial)k.amplitude*=scale;
}
void WaveField::spectral(float seconds) {
    int n=state.resolution,count=n*n;
    for(int j=0;j<n;++j)for(int i=0;i<n;++i) {
        int p=j*n+i,opposite=((n-j)%n)*n+(n-i)%n;
        auto &k=initial[p];
        auto phase=std::polar(1.f,-seconds*k.angularFrequency);
        Complex h=state.amplitude*(k.amplitude*phase+std::conj(initial[opposite].amplitude*phase));
        Complex horizontal=Complex(0,1.21f)*h;
        transform[p]=horizontal*k.direction.x;
        transform[p+count]=h;
        transform[p+2*count]=horizontal*k.direction.y;
    }
    for(int axis=0;axis<3;++axis) {
        auto channel=std::span<Complex>(transform).subspan(axis*count,count);
        inverse(channel,n);
        for(int i=0;i<count;++i) {
            residue=std::max(residue,std::abs(channel[i].imag()));
            atlas[i][axis]=channel[i].real();
        }
    }
}
void WaveField::gerstner(float seconds) {
    int n=state.resolution;
    // Integer wave vectors make both edges of the patch continuous.
    constexpr std::array<vec2,8> vectors={vec2(2,1),{-1,3},{4,-2},{5,4},{-4,-6},{8,-3},{4,11},{-13,5}};
    constexpr float slopes[]={.117f,.084f,.067f,.058f,.044f,.042f,.031f,.022f};
    for(size_t m=0;m<vectors.size();m++) {
        vec2 k=vectors[m]*(tau/period);
        float f=glm::length(k);
        vec2 d=k/f;
        float a=slopes[m]*state.amplitude/f;
        float phase=float(m*m)*1.71f-std::sqrt(gravity*f)*seconds;
        for(int j=0;j<n;++j)for(int i=0;i<n;++i) {
            float t=glm::dot(k,vec2(i,j))*(period/n)+phase;
            float dxz=-.85f*a*std::sin(t);
            atlas[j*n+i]+=vec4(d.x*dxz,a*std::cos(t),d.y*dxz,0);
        }
    }
}
void WaveField::receivers() {
    int n=state.resolution,count=n*n;
    float cell=period/n;
    auto index=[n](int x,int y){return (x&(n-1))+(y&(n-1))*n;};
    vec3 sun=glm::normalize(state.sun);
    for(int j=0;j<n;++j)for(int i=0;i<n;++i) {
        int p=j*n+i;
        vec3 dx=vec3(1,0,0)+vec3(atlas[index(i+1,j)]-atlas[index(i-1,j)])/(2*cell);
        vec3 dz=vec3(0,0,1)+vec3(atlas[index(i,j+1)]-atlas[index(i,j-1)])/(2*cell);
        vec3 area=glm::cross(dz,dx);
        vec3 norm=area/glm::max(.0001f,glm::length(area));
        atlas[count+p]=vec4(norm,area.y);
        atlas[p].w=1-glm::smoothstep(.38f,.76f,area.y);
        if(!state.focus || sun.y<.035f)continue;
        // Transport the incident flux of this deformed surface cell. Trace
        // the refracted ray to eight horizontal receiver planes. Bilinear
        // splats conserve each cell's energy even across periodic boundaries.
        float mu=glm::dot(norm,sun);
        if(mu<=0)continue;
        vec3 ray=glm::refract(-sun,norm,1.f/state.ior);
        if(ray.y>=-.001f)continue;
        float r0=(state.ior-1.f)/(state.ior+1.f);
        float flux=glm::dot(area,sun)/sun.y*(1.f-r0*r0)*(1.f-std::pow(1.f-mu,5.f));
        vec3 d=vec3(atlas[p]);
        vec2 start=vec2(i,j)+vec2(d.x,d.z)/cell;
        vec2 slope=vec2(ray.x,ray.z)/(-ray.y*cell);
        for(int s=0;s<8;++s) {
            vec2 q=start+slope*std::max(0.f,d.y+.5f*(s+1));
            glm::ivec2 lo(glm::floor(q));
            vec2 b=glm::fract(q);
            int layer=(2+s/4)*count;
            for(int y=0;y<2;++y)for(int x=0;x<2;++x)
                atlas[layer+index(lo.x+x,lo.y+y)][s%4]+=flux*(x?b.x:1.f-b.x)*(y?b.y:1.f-b.y);
        }
    }
}
bool WaveField::update(const SeaState &s,float seconds) {
    if(!s.mode) {
        if(!state.mode)return false;
        *this=WaveField{};
        return true;
    }
    int n=s.resolution;
    float solar=glm::dot(s.sun,s.sun);
    if(n<32 || n>512 || (n&(n-1)) || s.mode<1 || s.mode>2 || !(s.ior>=1 && s.ior<=1.6f) ||
       !(s.amplitude>=0 && s.amplitude<=2 && s.speed>=1 && s.speed<=24) || !std::isfinite(seconds) ||
       !std::isfinite(s.heading) || !std::isfinite(solar) || solar<=.0001f)
        throw std::invalid_argument("Invalid water simulation parameters");
    if(state==s && seconds==clock)return false;
    bool reset=n!=state.resolution || s.mode!=state.mode || s.heading!=state.heading || s.speed!=state.speed;
    state=s;
    clock=seconds;
    period=s.mode==1?5.5f:48.f;
    atlas.assign(4*n*n,vec4(0));
    residue=0;
    if(state.mode==2) {
        if(reset)seed();
        spectral(seconds);
    } else gerstner(seconds);
    receivers();
    return true;
}
}

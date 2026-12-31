#pragma once
#include <array>
#include <cmath>
#include <glm/glm.hpp>

namespace gaze {
// Integrate the height-correlated Smith BRDF using Heitz visible normals.
// RG stores the scale and bias for Schlick Fresnel, BA the hemispherical
// average of the same quantities. The CPU table is shared across contexts.
inline const auto &directionalAlbedo() {
    static const auto lut=[] {
        constexpr int size=64, samples=1024;
        std::array<glm::vec4,size*size> pixels{};
        std::array<glm::vec2,samples> disk;
        for(int i=0;i<samples;++i) {
            float angle=i*2.39996323f;
            disk[i]=std::sqrt((i+.5f)/samples)*glm::vec2(std::cos(angle),std::sin(angle));
        }
        for(int y=0;y<size;++y) {
            float rough=std::max(.04f,float(y)/(size-1)),a=rough*rough;
            glm::vec2 mean(0);
            for(int x=0;x<size;++x) {
                float nv=std::max(.0001f,float(x)/(size-1));
                glm::vec3 v(std::sqrt(1-nv*nv),0,nv);
                float sv=std::sqrt(nv*nv*(1-a*a)+a*a);
                auto stretched=glm::normalize(glm::vec3(v.x*a,0,nv));
                glm::vec3 tangent(0,1,0),bitangent=glm::cross(stretched,tangent);
                float s=.5f*(1+stretched.z);
                glm::vec2 ab(0);
                for(auto p:disk) {
                    p.y=glm::mix(std::sqrt(std::max(0.f,1-p.x*p.x)),p.y,s);
                    auto m=tangent*p.x+bitangent*p.y+stretched*std::sqrt(std::max(0.f,1-glm::dot(p,p)));
                    auto h=glm::normalize(glm::vec3(m.x*a,m.y*a,std::max(0.f,m.z)));
                    float vh=glm::clamp(glm::dot(v,h),0.f,1.f);
                    float nl=2*vh*h.z-nv;
                    if(nl<=0)continue;
                    float sl=std::sqrt(nl*nl*(1-a*a)+a*a);
                    float g=nl*(nv+sv)/(nl*sv+nv*sl);
                    float c=1-vh,f=c*c*c*c*c;
                    ab+=g*glm::vec2(1-f,f);
                }
                ab/=float(samples);
                pixels[y*size+x]=glm::vec4(ab,0,0);
                if(x)mean+=ab*(nv*(x==size-1?1.f:2.f)/(size-1));
            }
            for(int x=0;x<size;x++) {
                pixels[y*size+x].z=mean.x;
                pixels[y*size+x].w=mean.y;
            }
        }
        return pixels;
    }();
    return lut;
}
}

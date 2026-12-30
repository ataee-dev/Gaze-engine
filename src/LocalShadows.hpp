#pragma once
#include "Lighting.hpp"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <glad/gl.h>
#include <glm/gtc/matrix_transform.hpp>
#include <stb_image_write.h>

namespace gaze {
// Positive slots are 1-based tiles. Negative slots address whole cubes.
// Unassigned lights still contribute with their full unoccluded intensity.
class LocalShadows {
    struct View {
        int light,slot;
        PackedLight emitter;
        float farPlane;
    };
    GLuint atlas=0,cubes=0;
    int side=0,grid=0,points=0,spots=0,overflow=0;
    std::vector<View> views;
    std::vector<int> slots;
    static constexpr float nearPlane=.035f;
    static void allocate(GLuint &id,int size,int layers) {
        glCreateTextures(layers?GL_TEXTURE_CUBE_MAP_ARRAY:GL_TEXTURE_2D,1,&id);
        if(layers)glTextureStorage3D(id,1,GL_DEPTH_COMPONENT24,size,size,layers*6);
        else glTextureStorage2D(id,1,GL_DEPTH_COMPONENT24,size,size);
        glTextureParameteri(id,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glTextureParameteri(id,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glTextureParameteri(id,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTextureParameteri(id,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        float clear=1;
        glClearTexImage(id,0,GL_DEPTH_COMPONENT,GL_FLOAT,&clear);
    }
    void release() {
        glDeleteTextures(1,&atlas);
        glDeleteTextures(1,&cubes);
        atlas=cubes=0;
    }
  public:
    LocalShadows()=default;
    LocalShadows(const LocalShadows &)=delete;
    ~LocalShadows(){release();}
    const std::vector<int> &plan(const Lighting &rig,int samples) {
        int cubeBudget=samples>=16?8:samples>=10?4:2;
        int spotBudget=samples>=16?25:samples>=10?16:4;
        int nextSide=samples>=16?512:samples>=10?384:256;
        int nextPoints=0,previousSpots=spots;
        views.clear();
        overflow=spots=0;
        slots.assign(rig.lights.size(),0);
        if(samples>=6)for(size_t i=0;i<rig.lights.size();++i) {
            const auto &l=rig.lights[i];
            if(!l.castsShadow || l.type==LightType::Directional || !l.intensity)continue;
            float limit=l.range>0?std::min(l.range,1400.f):1400.f;
            if(limit<=nearPlane)continue;
            // Ultra-wide cones are ill-conditioned for a single perspective map.
            bool spot=l.type==LightType::Spot && l.outer<1.38f && l.outer>.001f;
            if(spot?spots>=spotBudget:nextPoints>=cubeBudget){++overflow;continue;}
            slots[i]=spot?++spots:-(++nextPoints);
            views.push_back({int(i),slots[i],PackedLight(l),limit});
        }
        int nextGrid=int(std::ceil(std::sqrt(float(spots))));
        if(views.empty())nextSide=0;
        if(side!=nextSide || grid!=nextGrid || points!=nextPoints) {
            release();
            side=nextSide;grid=nextGrid;points=nextPoints;
            if(grid)allocate(atlas,side*grid,0);
            if(points)allocate(cubes,side,points);
        } else if(atlas && spots<previousSpots) {
            float clear=1;
            glClearTexImage(atlas,0,GL_DEPTH_COMPONENT,GL_FLOAT,&clear);
        }
        return slots;
    }
    int size() const {return side;}
    int faces() const {return spots+points*6;}
    int dropped() const {return overflow;}
    int columns() const {return grid;}
    int tiles() const {return spots;}
    size_t bytes() const {return size_t(side)*side*4*(grid*grid+points*6);}
    template<class Capture>
    void build(GLuint program,bool soft,Capture capture) {
        using namespace glm;
        const vec3 direction[]={{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};
        const vec3 up[]={{0,-1,0},{0,-1,0},{0,0,1},{0,0,-1},{0,-1,0},{0,-1,0}};
        for(const auto &v:views) {
            const auto &e=v.emitter;
            vec3 p=e.positionRange;
            if(v.slot>0) {
                int tile=v.slot-1;
                mat4 proj=perspective(2.f*std::acos(e.axisOuter.w),1.f,nearPlane,v.farPlane);
                GLuint depth=capture(proj*lookAt(p,p+vec3(e.axisOuter),vec3(e.upHeight)),p);
                glCopyImageSubData(depth,GL_TEXTURE_2D,0,0,0,0,atlas,GL_TEXTURE_2D,0,
                                   tile%grid*side,tile/grid*side,0,side,side,1);
            } else {
                mat4 proj=perspective(radians(90.f),1.f,nearPlane,v.farPlane);
                for(int face=0;face<6;++face) {
                    GLuint depth=capture(proj*lookAt(p,p+direction[face],up[face]),p);
                    glCopyImageSubData(depth,GL_TEXTURE_2D,0,0,0,0,cubes,GL_TEXTURE_CUBE_MAP_ARRAY,
                                       0,0,0,6*(-v.slot-1)+face,side,side,1);
                }
            }
        }
        glBindTextureUnit(29,atlas);
        glBindTextureUnit(30,cubes);
        glProgramUniform3i(program,349,side,grid,soft);
    }
    void save(const std::filesystem::path &directory) const {
        if(views.empty())throw std::runtime_error("Draw with local shadows before export");
        std::filesystem::create_directories(directory);
        std::ofstream table(directory/"views.csv");
        table<<"light,slot,near_m,far_m,side_px\n";
        // Visualize axial depth over the first 12 metres. Store a horizontal
        // strip of +X,-X,+Y,-Y,+Z,-Z for each cube, one cube per row.
        std::vector<float> z(side*side);
        std::vector<unsigned char> planar(grid*grid*side*side,255),omni(points*6*side*side,255);
        for(const auto &v:views) {
            table<<v.light<<','<<v.slot<<','<<nearPlane<<','<<v.farPlane<<','<<side<<'\n';
            bool spot=v.slot>0;
            for(int f=0;f<(spot?1:6);++f) {
                int slot=spot?v.slot-1:6*(-v.slot-1)+f;
                int cols=spot?grid:6;
                int x=slot%cols*side,y=slot/cols*side;
                glGetTextureSubImage(spot?atlas:cubes,0,spot?x:0,spot?y:0,spot?0:slot,side,side,1,
                                     GL_DEPTH_COMPONENT,GL_FLOAT,GLsizei(z.size()*sizeof(float)),z.data());
                for(int j=0;j<side;++j)for(int i=0;i<side;++i) {
                    float d=z[j*side+i];
                    float dist=nearPlane*v.farPlane/(v.farPlane-d*(v.farPlane-nearPlane));
                    auto &dst=spot?planar:omni;
                    dst[(y+side-1-j)*cols*side+x+i]=d>=1?255:uint8_t(std::min(254.f,dist*21.f));
                }
            }
        }
        stbi_flip_vertically_on_write(0);
        if(!table || (grid && !stbi_write_png((directory/"atlas.png").string().c_str(),side*grid,side*grid,1,planar.data(),0)) ||
           (points && !stbi_write_png((directory/"cubes.png").string().c_str(),side*6,side*points,1,omni.data(),0)))
            throw std::runtime_error("Cannot export local shadow maps");
    }
};
}

#pragma once
#include "Renderer.hpp"
#include "Cascades.hpp"
#include "Shader.hpp"
#include <algorithm>
#include <array>
#include <glad/gl.h>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace gaze {
class FroxelFog {
    std::vector<FogVolume> volumes;
    GLuint inject=0,integrate=0;
    GLuint textures[3]{};
    glm::ivec3 shape{};
    glm::mat4 previous{1};
    int frame=0,current=0;
    glm::vec3 previousSun{};
    bool history=false;
    void resize(glm::ivec3 size) {
        if(size==shape)return;
        release();
        shape=size;
        glCreateTextures(GL_TEXTURE_3D,3,textures);
        for(auto id:textures) {
            glTextureStorage3D(id,1,GL_RGBA16F,size.x,size.y,size.z);
            glTextureParameteri(id,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
            glTextureParameteri(id,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
            for(auto axis:{GL_TEXTURE_WRAP_S,GL_TEXTURE_WRAP_T,GL_TEXTURE_WRAP_R})
                glTextureParameteri(id,axis,GL_CLAMP_TO_EDGE);
        }
    }
  public:
    FroxelFog()=default;
    FroxelFog(const FroxelFog &)=delete;
    ~FroxelFog(){release();glDeleteProgram(inject);glDeleteProgram(integrate);}
    void configure(const std::vector<FogVolume> &input) {
        if(input.size()>12)throw std::invalid_argument("At most twelve fog volumes");
        for(auto &v:input)v.validate();
        volumes=input;
    }
    void invalidate(){frame=0;history=false;}
    void release() {
        glDeleteTextures(3,textures);
        textures[0]=textures[1]=textures[2]=0;
        shape=glm::ivec3(0);
        invalidate();
    }
    void scatter(const Camera &camera,int w,int h,int samples,const glm::mat4 &vp,
                 const glm::mat4 &sunVP,GLuint depth,const Cascades &splits,
                 const std::array<GLuint,4> &maps,int localSide,int tiles,
                 glm::vec3 source,float power,glm::vec3 irradiance,float fill,
                 bool physical,int lights,bool continuous) {
        using namespace glm;
        if(!inject)inject=computeProgram("fog_inject.comp");
        if(!integrate)integrate=computeProgram("fog_integrate.comp");
        const auto &g=camera.graphics;
        int tile=samples>=16?6:samples>=10?8:12;
        if(w<960)tile=std::max(3,tile/2);
        int z=samples>=16?80:samples>=10?64:40;
        resize({std::min(320,(w+tile-1)/tile),std::min(180,(h+tile-1)/tile),z});
        if(!continuous || dot(source,previousSun)<.9995f || !g.fogTemporal)invalidate();
        history=frame>0;
        current=1-current;
        glUseProgram(inject);
        glBindImageTexture(0,textures[current],0,GL_TRUE,0,GL_WRITE_ONLY,GL_RGBA16F);
        glBindTextureUnit(0,textures[1-current]);
        glBindTextureUnit(3,depth);
        for(int i=0;i<4;i++)glBindTextureUnit(11+i,maps[i]);
        glUniformMatrix4fv(0,1,GL_FALSE,value_ptr(inverse(vp)));
        glUniformMatrix4fv(4,1,GL_FALSE,value_ptr(previous));
        glUniformMatrix4fv(8,1,GL_FALSE,value_ptr(sunVP));
        glUniform3fv(12,1,value_ptr(camera.eye));
        glUniform4f(13,source.x,source.y,source.z,power);
        glUniform4f(14,irradiance.x,irradiance.y,irradiance.z,fill);
        glUniform4f(15,std::clamp(g.fogDensity,0.f,1.f),std::clamp(g.fogAnisotropy,-.9f,.9f),
                    history?.88f:0.f,float(frame%1024));
        glUniform3i(16,g.fogVolumes?int(volumes.size()):0,g.fogShadows,maps[0]!=0);
        glUniform4fv(17,1,value_ptr(splits.ends));
        glUniformMatrix4fv(18,4,GL_FALSE,value_ptr(splits.transforms[0]));
        for(size_t i=0;i<volumes.size();++i) {
            const auto &v=volumes[i];
            glUniform4f(34+3*i,v.low.x,v.low.y,v.low.z,v.density);
            glUniform4f(35+3*i,v.high.x,v.high.y,v.high.z,v.fade);
            glUniform4f(36+3*i,v.albedo.r,v.albedo.g,v.albedo.b,0);
        }
        glUniform2i(104,lights,0);
        glUniform3i(349,localSide,int(std::ceil(std::sqrt(float(tiles)))),0);
        glUniform3f(350,physical?1.f:0.f,std::clamp(std::round(camera.eye.y)*.001f,.002f,80.f),
                    power>0?glm::max(irradiance.r,glm::max(irradiance.g,irradiance.b)):0.f);
        glDispatchCompute((shape.x+3)/4,(shape.y+3)/4,(z+3)/4);
        glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT|GL_SHADER_IMAGE_ACCESS_BARRIER_BIT);
        previous=vp;
        previousSun=source;
        frame=frame%1024+1;
    }
    void accumulate(float fov,float aspect) const {
        glUseProgram(integrate);
        glBindImageTexture(0,textures[2],0,GL_TRUE,0,GL_WRITE_ONLY,GL_RGBA16F);
        glBindTextureUnit(0,textures[current]);
        float t=std::tan(glm::radians(fov)*.5f);
        glUniform2f(0,t*aspect,t);
        glDispatchCompute((shape.x+7)/8,(shape.y+7)/8,1);
        glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT|GL_SHADER_IMAGE_ACCESS_BARRIER_BIT|GL_TEXTURE_UPDATE_BARRIER_BIT);
        glBindImageTexture(0,0,0,GL_FALSE,0,GL_READ_ONLY,GL_RGBA16F);
    }
    void bind(GLuint post,int debug) const {
        glBindTextureUnit(5,textures[2]);
        glProgramUniform1i(post,11,shape.z?1+std::clamp(debug,0,2):0);
    }
    glm::vec4 at(int x,int y,int z) const {
        if(x<0 || y<0 || z<0 || x>=shape.x || y>=shape.y || z>=shape.z)
            throw std::out_of_range("Fog coordinates");
        glm::vec4 v;
        glGetTextureSubImage(textures[2],0,x,y,z,1,1,1,GL_RGBA,GL_FLOAT,sizeof(v),glm::value_ptr(v));
        return v;
    }
    glm::ivec3 size() const {return shape;}
    bool reprojected() const {return history;}
};
}

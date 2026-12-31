#pragma once
#include "Shader.hpp"
#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <algorithm>

namespace gaze {
class HorizonAO {
    GLuint raw=0,history[2]{},surface[2]{};
    GLuint gather=0,filter=0,apply=0;
    int width=0,height=0,index=0,phase=0;
    bool valid=false;
    GLuint make() const {
        GLuint image;
        glCreateTextures(GL_TEXTURE_2D,1,&image);
        glTextureStorage2D(image,1,GL_RGBA16F,width,height);
        glTextureParameteri(image,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTextureParameteri(image,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTextureParameteri(image,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTextureParameteri(image,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        return image;
    }
    void launch() const {
        glDispatchCompute((width+7)/8,(height+7)/8,1);
        glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT|GL_SHADER_IMAGE_ACCESS_BARRIER_BIT|GL_FRAMEBUFFER_BARRIER_BIT);
    }
    static void view(GLuint depth,GLuint normals,float focal,const glm::mat3 &rotation) {
        glBindTextureUnit(0,depth);glBindTextureUnit(1,normals);
        glUniformMatrix3fv(0,1,GL_FALSE,glm::value_ptr(rotation));
        glUniform1f(3,focal);
    }
public:
    ~HorizonAO() {
        release();
        for(auto id:{gather,filter,apply})if(id)glDeleteProgram(id);
    }
    void release() {
        if(raw) {
            glDeleteTextures(1,&raw);glDeleteTextures(2,history);glDeleteTextures(2,surface);
            raw=0;valid=false;
        }
    }
    bool prepare(int w,int h,bool enabled,bool continuous) {
        if(!enabled){release();return false;}
        if(!gather)gather=computeProgram("horizons.comp");
        if(!filter)filter=computeProgram("horizon_filter.comp");
        if(!apply)apply=computeProgram("horizon_apply.comp");
        if(!raw || w!=width || h!=height) {
            release();width=w;height=h;
            raw=make();
            for(auto &id:history)id=make();
            for(auto &id:surface)id=make();
        }
        continuous=continuous && valid;
        phase=continuous?(phase+1)%16:0;
        index=1-index;
        return continuous;
    }
    void integrate(GLuint depth,GLuint normals,float focal,const glm::mat3 &rotation,float radius,int samples) {
        glUseProgram(gather);
        view(depth,normals,focal,rotation);
        glBindImageTexture(0,raw,0,GL_FALSE,0,GL_WRITE_ONLY,GL_RGBA16F);
        glUniform4f(4,std::clamp(radius,.05f,4.f),samples>=16?4.f:samples>=10?3.f:2.f,
                    samples>=24?8.f:samples>=16?6.f:samples>=10?5.f:3.f,float(phase));
        launch();
    }
    void denoise(GLuint depth,GLuint normals,GLuint motion,float focal,bool continuous) {
        glUseProgram(filter);
        glBindTextureUnit(0,depth);glBindTextureUnit(1,normals);
        glBindTextureUnit(2,raw);glBindTextureUnit(3,motion);
        glBindTextureUnit(4,history[1-index]);glBindTextureUnit(5,surface[1-index]);
        glBindImageTexture(0,history[index],0,GL_FALSE,0,GL_WRITE_ONLY,GL_RGBA16F);
        glBindImageTexture(1,surface[index],0,GL_FALSE,0,GL_WRITE_ONLY,GL_RGBA16F);
        glUniform1i(0,continuous);glUniform1f(1,focal);
        launch();valid=true;
    }
    void composite(GLuint depth,GLuint normals,float focal,const glm::mat3 &rotation,GLuint color,
                   GLuint diffuse,GLuint environment,GLuint incident,GLuint reveal,float strength,int debug,bool specular) {
        glUseProgram(apply);
        view(depth,normals,focal,rotation);
        glBindTextureUnit(2,history[index]);glBindTextureUnit(3,diffuse);glBindTextureUnit(4,environment);
        glBindTextureUnit(5,incident);glBindTextureUnit(6,reveal);glBindTextureUnit(7,raw);
        glBindImageTexture(0,color,0,GL_FALSE,0,GL_READ_WRITE,GL_RGBA16F);
        glUniform4f(4,std::clamp(strength,0.f,2.f),float(debug),incident?1.f:0.f,reveal?1.f:0.f);
        glUniform1i(5,specular);
        launch();
        glBindImageTexture(0,0,0,GL_FALSE,0,GL_READ_ONLY,GL_RGBA16F);
    }
};
}

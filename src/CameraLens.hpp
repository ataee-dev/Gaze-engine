#pragma once
#include "Shader.hpp"
#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <algorithm>
#include <cmath>

namespace gaze {
class CameraLens {
    GLuint vectors=0,streak=0,aperture=0,filtering=0;
    GLuint field=0,tiles=0,moving=0,focused=0,front=0,back=0;
    int width=0,height=0,limit=0,taps=0;
    static GLuint make(int w,int h,bool filtered=false) {
        GLuint image;
        glCreateTextures(GL_TEXTURE_2D,1,&image);
        int levels=filtered?std::min(5,1+int(std::log2(std::max(w,h)))):1;
        glTextureStorage2D(image,levels,GL_RGBA16F,w,h);
        glTextureParameteri(image,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTextureParameteri(image,GL_TEXTURE_MIN_FILTER,filtered?GL_LINEAR_MIPMAP_LINEAR:GL_LINEAR);
        glTextureParameteri(image,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTextureParameteri(image,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        return image;
    }
    void release() {
        for(auto id:{field,tiles,moving,focused,front,back})if(id)glDeleteTextures(1,&id);
        field=tiles=moving=focused=front=back=0;
        width=height=0;
    }
public:
    ~CameraLens() {
        release();
        for(auto id:{vectors,streak,aperture,filtering})if(id)glDeleteProgram(id);
    }
    void prepare(int w,int h,int samples,bool shutter,bool focus) {
        if(w!=width || h!=height || bool(moving)!=shutter || bool(focused)!=focus) {
            if(field)release();
            if(!shutter && !focus)return;
            if(!vectors)vectors=computeProgram("lens_field.comp");
            if(shutter && !streak)streak=computeProgram("shutter.comp");
            if(focus && !aperture)aperture=computeProgram("defocus.comp");
            field=make(w,h);tiles=make((w+15)/16,(h+15)/16);
            if(shutter)moving=make(w,h);
            if(focus) {
                if(!filtering)filtering=computeProgram("lens_prefilter.comp");
                focused=make(w,h);
                front=make((w+1)/2,(h+1)/2,true);
                back=make((w+1)/2,(h+1)/2,true);
            }
            width=w;height=h;
        }
        limit=std::clamp(int(std::round(h*.04)),6,samples>=16?48:samples>=10?32:16);
        taps=samples>=24?96:samples>=16?64:samples>=10?40:20;
    }
    void measure(GLuint depth,GLuint velocity,float fraction,float focus,float fov,float sensor,
                 float fnumber,glm::vec4 jitter,const glm::mat4 &sky) {
        // Thin lens using vertical FOV and sensor height in millimetres.
        float film=std::clamp(sensor,4.f,70.f)*.001f;
        float f=film/(2.f*std::tan(glm::radians(fov)*.5f));
        float distance=std::max(f+.001f,focus);
        float scale=focused?.5f*height*f*f/(film*std::clamp(fnumber,.5f,64.f)*(distance-f)):0.f;
        glUseProgram(vectors);
        glBindTextureUnit(0,depth);glBindTextureUnit(1,velocity);
        glBindImageTexture(0,field,0,GL_FALSE,0,GL_WRITE_ONLY,GL_RGBA16F);
        glBindImageTexture(1,tiles,0,GL_FALSE,0,GL_WRITE_ONLY,GL_RGBA16F);
        glUniform4f(0,fraction,distance,scale,float(limit));
        glUniform4fv(1,1,glm::value_ptr(jitter));
        glUniformMatrix4fv(2,1,GL_FALSE,glm::value_ptr(sky));
        glDispatchCompute((width+15)/16,(height+15)/16,1);
        glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT|GL_SHADER_IMAGE_ACCESS_BARRIER_BIT);
    }
    void prefilter(GLuint source) {
        glUseProgram(filtering);
        glBindTextureUnit(0,source);glBindTextureUnit(1,field);
        glBindImageTexture(0,front,0,GL_FALSE,0,GL_WRITE_ONLY,GL_RGBA16F);
        glBindImageTexture(1,back,0,GL_FALSE,0,GL_WRITE_ONLY,GL_RGBA16F);
        glDispatchCompute((width+15)/16,(height+15)/16,1);
        glMemoryBarrier(GL_TEXTURE_UPDATE_BARRIER_BIT|GL_TEXTURE_FETCH_BARRIER_BIT|GL_SHADER_IMAGE_ACCESS_BARRIER_BIT);
        glGenerateTextureMipmap(front);
        glGenerateTextureMipmap(back);
    }
    void apply(GLuint source,bool focus,int debug) {
        glUseProgram(focus?aperture:streak);
        glBindTextureUnit(0,source);
        glBindTextureUnit(1,field);glBindTextureUnit(2,tiles);
        if(focus){glBindTextureUnit(3,front);glBindTextureUnit(4,back);}
        glBindImageTexture(0,focus?focused:moving,0,GL_FALSE,0,GL_WRITE_ONLY,GL_RGBA16F);
        glUniform3i(0,focus?taps:std::min(taps,32),(limit+15)/16,debug);
        glDispatchCompute((width+7)/8,(height+7)/8,1);
        glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT|GL_SHADER_IMAGE_ACCESS_BARRIER_BIT);
    }
    GLuint result() const {return focused?focused:moving;}
    GLuint motionResult() const {return moving;}
};
}

#pragma once
#include "Shader.hpp"
#include "DepthPeeling.hpp"
#include <stdexcept>
namespace gaze {
// Keep the opaque depth attachment read-only and resolve into color alone.
// The weighted sum uses 32-bit floats for high-radiance emitters.
class Transparency {
    GLuint fbo=0, accum=0, reveal=0, resolve=0;
    int width=0,height=0;
    bool precise=false;
  public:
    ~Transparency(){
        glDeleteTextures(1,&accum);glDeleteTextures(1,&reveal);
        glDeleteFramebuffers(1,&fbo);glDeleteProgram(resolve);
    }
    GLuint transmittance() const {return reveal;}
    void begin(GLuint depth,int w,int h,bool full=false) {
        if(!resolve)resolve=program("quad.vert","resolve.frag");
        if(!fbo)glCreateFramebuffers(1,&fbo);
        if(width!=w || height!=h || full!=precise) {
            precise=full;
            width=w;height=h;
            auto attach=[&](GLuint &id,GLenum format,GLenum slot) {
                glDeleteTextures(1,&id);
                glCreateTextures(GL_TEXTURE_2D,1,&id);
                glTextureStorage2D(id,1,format,w,h);
                glTextureParameteri(id,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
                glTextureParameteri(id,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
                glNamedFramebufferTexture(fbo,slot,id,0);
            };
            attach(accum,GL_RGBA32F,GL_COLOR_ATTACHMENT0);
            attach(reveal,full?GL_R32F:GL_R16F,GL_COLOR_ATTACHMENT1);
            GLenum buffers[]={GL_COLOR_ATTACHMENT0,GL_COLOR_ATTACHMENT1};
            glNamedFramebufferDrawBuffers(fbo,2,buffers);
        }
        glNamedFramebufferTexture(fbo,GL_DEPTH_ATTACHMENT,depth,0);
        if(glCheckNamedFramebufferStatus(fbo,GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)
            throw std::runtime_error("Incomplete transparency framebuffer");
        glBindFramebuffer(GL_FRAMEBUFFER,fbo);
        constexpr GLfloat zero[4]={},one[4]={1,1,1,1};
        glClearBufferfv(GL_COLOR,0,zero);
        glClearBufferfv(GL_COLOR,1,one);
        glDepthMask(GL_FALSE);
        glEnablei(GL_BLEND,0);
        glEnablei(GL_BLEND,1);
        glBlendFunci(0,GL_ONE,GL_ONE);
        glBlendFunci(1,GL_ZERO,GL_ONE_MINUS_SRC_COLOR);
    }
    void capture(const DepthPeeling &ordered,int index,GLuint surface) {
        glBindFramebuffer(GL_FRAMEBUFFER,0);
        glNamedFramebufferTexture(fbo,GL_DEPTH_ATTACHMENT,0,0);
        glDisablei(GL_BLEND,0);
        glDisablei(GL_BLEND,1);
        ordered.capture(index,accum,reveal);
        glUseProgram(surface);
    }
    void composite(GLuint target,GLuint empty,const DepthPeeling *ordered=nullptr) {
        glBindFramebuffer(GL_FRAMEBUFFER,target);
        glNamedFramebufferTexture(fbo,GL_DEPTH_ATTACHMENT,0,0);
        if(ordered)ordered->combine(accum,reveal);
        glDisablei(GL_BLEND,1);
        glDisable(GL_DEPTH_TEST);
        glBlendFuncSeparatei(0,GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA,GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
        for(int i=1;i<=7;++i)glColorMaski(i,GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);
        glUseProgram(resolve);
        glBindTextureUnit(0,accum);
        glBindTextureUnit(1,reveal);
        glBindVertexArray(empty);
        glDrawArrays(GL_TRIANGLES,0,3);
        for(int i=1;i<=7;++i)glColorMaski(i,GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
        glDisablei(GL_BLEND,0);
        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);
    }
};
}

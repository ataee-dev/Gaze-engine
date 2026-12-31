#pragma once
#include "Shader.hpp"
#include <stdexcept>

namespace gaze {
// Select each successive depth by floating-point minimum. Equal depths
// resolve together instead of depending on which batch reached D24 first.
// The opaque depth texture is never modified. The remaining layers keep
// the constant-memory weighted resolve after the requested peel budget.
class DepthPeeling {
    GLuint fbo=0,sheets=0,bounds[2]{},merge=0,store=0;
    int width=0,height=0,count=0;
  public:
    DepthPeeling()=default;
    DepthPeeling(const DepthPeeling &)=delete;
    ~DepthPeeling(){release();glDeleteProgram(merge);glDeleteProgram(store);}
    void release() {
        glDeleteTextures(2,bounds);
        glDeleteTextures(1,&sheets);
        glDeleteFramebuffers(1,&fbo);
        fbo=sheets=bounds[0]=bounds[1]=0;
        width=height=count=0;
    }
    int layers() const {return count;}
    void resize(int w,int h,int n) {
        if(width==w && height==h && count==n)return;
        if(fbo)release();
        if(!n)return;
        if(!merge)merge=computeProgram("peel.comp");
        if(!store)store=computeProgram("peel_sheet.comp");
        glCreateFramebuffers(1,&fbo);
        glCreateTextures(GL_TEXTURE_2D_ARRAY,1,&sheets);
        glTextureStorage3D(sheets,1,GL_RGBA16F,w,h,n);
        glCreateTextures(GL_TEXTURE_2D,2,bounds);
        for(auto id:bounds)glTextureStorage2D(id,1,GL_R32F,w,h);
        constexpr GLenum slots[]={GL_NONE,GL_COLOR_ATTACHMENT1};
        glNamedFramebufferDrawBuffers(fbo,2,slots);
        width=w;height=h;count=n;
    }
    void bindBound(int slice) const {
        glMemoryBarrier(GL_SHADER_IMAGE_ACCESS_BARRIER_BIT);
        glBindImageTexture(5,bounds[slice%2],0,GL_FALSE,0,GL_READ_ONLY,GL_R32F);
    }
    void select(int slice,GLuint opaque) {
        if(slice)bindBound(slice-1);
        glNamedFramebufferTexture(fbo,GL_DEPTH_ATTACHMENT,opaque,0);
        glNamedFramebufferTexture(fbo,GL_COLOR_ATTACHMENT1,bounds[slice%2],0);
        if(glCheckNamedFramebufferStatus(fbo,GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)
            throw std::runtime_error("Incomplete layer framebuffer");
        glBindFramebuffer(GL_FRAMEBUFFER,fbo);
        constexpr float farPlane[4]={1.f,1.f,1.f,1.f};
        glClearBufferfv(GL_COLOR,1,farPlane);
        glDepthMask(GL_FALSE);
        glEnablei(GL_BLEND,1);
        glBlendEquationi(1,GL_MIN);
    }
    void selected() const {
        glBlendEquationi(1,GL_FUNC_ADD);
        glDisablei(GL_BLEND,1);
        glNamedFramebufferTexture(fbo,GL_DEPTH_ATTACHMENT,0,0);
    }
    void capture(int slice,GLuint accum,GLuint reveal) const {
        glUseProgram(store);
        glBindTextureUnit(0,accum);
        glBindTextureUnit(1,reveal);
        glBindImageTexture(6,sheets,0,GL_FALSE,slice,GL_WRITE_ONLY,GL_RGBA16F);
        glDispatchCompute((width+7)/8,(height+7)/8,1);
        glMemoryBarrier(GL_SHADER_IMAGE_ACCESS_BARRIER_BIT|GL_TEXTURE_FETCH_BARRIER_BIT);
    }
    void combine(GLuint accum,GLuint reveal) const {
        glUseProgram(merge);
        glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT|GL_SHADER_IMAGE_ACCESS_BARRIER_BIT);
        glBindTextureUnit(0,sheets);
        glBindImageTexture(5,accum,0,GL_FALSE,0,GL_READ_WRITE,GL_RGBA32F);
        glBindImageTexture(6,reveal,0,GL_FALSE,0,GL_READ_WRITE,GL_R32F);
        glDispatchCompute((width+7)/8,(height+7)/8,1);
        glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT|GL_FRAMEBUFFER_BARRIER_BIT|GL_SHADER_IMAGE_ACCESS_BARRIER_BIT);
        glBindImageTexture(5,0,0,GL_FALSE,0,GL_READ_ONLY,GL_R32F);
        glBindImageTexture(6,0,0,GL_FALSE,0,GL_READ_ONLY,GL_R32F);
    }
};
}

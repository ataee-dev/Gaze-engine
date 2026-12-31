#pragma once
#include "Shader.hpp"
#include <algorithm>
#include <cmath>
#include <vector>

namespace gaze {
// Each pass reads through a one-level view and renders to the next, disjoint
// subresource. A view also prevents implicit LOD from reaching the write level.
class DepthPyramid {
    GLuint texture=0,fbo=0,reduce=0;
    int width=0,height=0;
    std::vector<GLuint> views;
  public:
    const bool farthest;
    explicit DepthPyramid(bool maximum=false):farthest(maximum){}
    DepthPyramid(const DepthPyramid &)=delete;
    ~DepthPyramid(){release();glDeleteProgram(reduce);}
    void release() {
        glDeleteTextures(GLsizei(views.size()),views.data());
        views.clear();
        glDeleteTextures(1,&texture);
        glDeleteFramebuffers(1,&fbo);
        texture=fbo=0;width=height=0;
    }
    GLuint id() const {return texture;}
    size_t levels() const {return views.size();}
    void build(GLuint depth,GLuint vao,int w,int h) {
        if(w!=width || h!=height) {
            release();
            width=w;height=h;
            glCreateFramebuffers(1,&fbo);
            glCreateTextures(GL_TEXTURE_2D,1,&texture);
            int count=1+int(std::log2(std::max(w,h)));
            glTextureStorage2D(texture,count,GL_R32F,w,h);
            glTextureParameteri(texture,GL_TEXTURE_MIN_FILTER,GL_NEAREST_MIPMAP_NEAREST);
            glTextureParameteri(texture,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
            views.resize(count);
            glGenTextures(count,views.data());
            for(int i=0;i<count;++i) {
                glTextureView(views[i],GL_TEXTURE_2D,texture,GL_R32F,i,1,0,1);
                glTextureParameteri(views[i],GL_TEXTURE_MIN_FILTER,GL_NEAREST);
                glTextureParameteri(views[i],GL_TEXTURE_MAG_FILTER,GL_NEAREST);
            }
        }
        if(!reduce)reduce=program("quad.vert","hiz.frag",farthest?"#define GAZE_FARTHEST 1\n":"");
        glDisable(GL_DEPTH_TEST);
        glBindVertexArray(vao);
        glBindFramebuffer(GL_FRAMEBUFFER,fbo);
        glUseProgram(reduce);
        for(size_t i=0;i<views.size();++i) {
            glNamedFramebufferTexture(fbo,GL_COLOR_ATTACHMENT0,views[i],0);
            if(glCheckNamedFramebufferStatus(fbo,GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)
                throw std::runtime_error("Incomplete depth pyramid");
            glViewport(0,0,w,h);
            glUniform2i(0,w,h);
            glUniform1i(1,i==0);
            glBindTextureUnit(0,i?views[i-1]:depth);
            glDrawArrays(GL_TRIANGLES,0,3);
            w=std::max(1,w/2);h=std::max(1,h/2);
        }
    }
};
}

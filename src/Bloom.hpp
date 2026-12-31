#pragma once
#include "FrameGraph.hpp"
#include "Shader.hpp"
#include <algorithm>
#include <array>
#include <cmath>

namespace gaze {
class Bloom {
    struct Level { GLuint down=0,up=0; int w=0,h=0; };
    std::array<Level,8> chain{};
    int count=0,width=0,height=0;
    GLuint reduce=0,expand=0;
    static GLuint make(int w,int h) {
        GLuint image;
        glCreateTextures(GL_TEXTURE_2D,1,&image);
        glTextureStorage2D(image,1,GL_RGBA16F,w,h);
        glTextureParameteri(image,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTextureParameteri(image,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTextureParameteri(image,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTextureParameteri(image,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        return image;
    }
    static void launch(const Level &level,GLuint target) {
        glBindImageTexture(0,target,0,GL_FALSE,0,GL_WRITE_ONLY,GL_RGBA16F);
        glDispatchCompute((level.w+7)/8,(level.h+7)/8,1);
        glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT|GL_SHADER_IMAGE_ACCESS_BARRIER_BIT);
    }
    void release() {
        for(auto &l:chain) {
            if(l.down)glDeleteTextures(1,&l.down);
            if(l.up)glDeleteTextures(1,&l.up);
            l={};
        }
        count=width=height=0;
    }
public:
    ~Bloom(){release();glDeleteProgram(reduce);glDeleteProgram(expand);}
    int prepare(int w,int h,int samples,bool active) {
        // Add one octave when resolution doubles to keep the outer lobe in screen units.
        int n=active?std::clamp(int(std::round(std::log2(std::max(1,h)/16.f))),3,8):0;
        if(samples<10)n=std::min(n,samples==0?3:4);
        while(n && std::min(w,h)<(1<<n))--n;
        if(n<2)n=0;
        if(n==count && (!n || (width==w && height==h)))return count;
        release();
        if(!n)return 0;
        if(!reduce)reduce=computeProgram("bloom_down.comp");
        if(!expand)expand=computeProgram("bloom_up.comp");
        count=n;width=w;height=h;
        for(int i=0;i<count;i++) {
            w=(w+1)/2;h=(h+1)/2;
            chain[i]={make(w,h),i+1==count?0:make(w,h),w,h};
        }
        return count;
    }
    void schedule(FrameGraph &graph,FrameGraph::Names &inputs,std::function<GLuint()> source,
                  std::function<GLuint()> exposure,
                  float ev,float threshold,float stretch) {
        std::string prev;
        for(int i=0;i<count;i++) {
            auto key="glow "+std::to_string(i);
            graph.add(i?"bloom reduce":"bloom extract",i?FrameGraph::Names{prev}:inputs,key,[=,this]{
                GLuint meter=exposure();
                glUseProgram(reduce);
                glBindTextureUnit(0,i?chain[i-1].down:source());
                glBindTextureUnit(1,meter);
                glUniform3f(0,threshold,ev,meter?1.f:0.f);
                glUniform1i(1,i==0);
                launch(chain[i],chain[i].down);
            });
            prev=key;
        }
        for(int i=count-2;i>=0;i--) {
            auto key="scatter "+std::to_string(i);
            graph.add("bloom lens",{"glow "+std::to_string(i),prev},key,[=,this]{
                auto &other=chain[i+1];
                glUseProgram(expand);
                glBindTextureUnit(0,chain[i].down);
                glBindTextureUnit(1,other.up?other.up:other.down);
                glUniform3f(0,stretch,.79f,.76f);
                launch(chain[i],chain[i].up);
            });
            prev=key;
        }
        inputs.emplace_back(prev);
    }
    GLuint texture() const {return chain[0].up;}
};
}

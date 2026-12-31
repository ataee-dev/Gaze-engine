#pragma once
#include "ReflectionBox.hpp"
#include "Shader.hpp"
#include <glm/gtc/matrix_transform.hpp>
#include <filesystem>
#include <vector>
#include <stb_image_write.h>

namespace gaze {
class LocalReflections {
    GLuint raw=0, filtered=0, framebuffer=0, convolution=0;
    int side=0;
    bool valid=false;
    std::vector<ReflectionBox> volumes;
    static void parameters(GLuint tex) {
        glTextureParameteri(tex,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
        glTextureParameteri(tex,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        for(auto axis:{GL_TEXTURE_WRAP_S,GL_TEXTURE_WRAP_T,GL_TEXTURE_WRAP_R})
            glTextureParameteri(tex,axis,GL_CLAMP_TO_EDGE);
    }
    void allocate(int size) {
        if(side==size)return;
        if(!convolution)convolution=program("quad.vert","ibl_filter.frag","#define GAZE_CUBE_INPUT 1\n");
        if(!framebuffer)glCreateFramebuffers(1,&framebuffer);
        glDeleteTextures(1,&filtered);
        glDeleteTextures(1,&raw);
        glCreateTextures(GL_TEXTURE_CUBE_MAP,1,&raw);
        glCreateTextures(GL_TEXTURE_CUBE_MAP_ARRAY,1,&filtered);
        int levels=1+int(std::log2(size));
        glTextureStorage2D(raw,levels,GL_RGBA16F,size,size);
        glTextureStorage3D(filtered,levels,GL_RGBA16F,size,size,GLsizei(6*volumes.size()));
        parameters(raw);
        parameters(filtered);
        side=size;
    }
  public:
    LocalReflections()=default;
    LocalReflections(const LocalReflections &)=delete;
    ~LocalReflections() {
        glDeleteTextures(1,&raw);glDeleteTextures(1,&filtered);
        glDeleteFramebuffers(1,&framebuffer);glDeleteProgram(convolution);
    }
    void configure(const std::vector<ReflectionBox> &boxes) {
        if(boxes.size()>8)throw std::length_error("Maximum eight local reflection volumes");
        for(const auto &b:boxes)b.validate();
        volumes=boxes;
    }
    bool enabled() const { return !volumes.empty(); }
    int count() const {return int(volumes.size());}
    bool ready(int size) const {return valid && side==size;}
    void invalidate(){valid=false;}
    void bind(GLuint shader,bool active,bool parallax) const {
        if(!enabled())return;
        glBindTextureUnit(27,active?filtered:0);
        glProgramUniform3i(shader,300,active?count():0,active?int(std::log2(side)):0,parallax);
        if(!active)return;
        for(int i=0;i<count();++i) {
            const auto &v=volumes[i];
            auto set=[&](int row,glm::vec3 p,float w=0.f) {
                glProgramUniform4f(shader,301+5*i+row,p.x,p.y,p.z,w);
            };
            set(0,v.origin,v.fade);
            set(1,v.low);
            set(2,v.high);
            set(3,v.influenceLow);
            set(4,v.influenceHigh);
        }
    }
    template<class Capture>
    void build(int size,GLuint vao,Capture capture) {
        using namespace glm;
        valid=false;
        allocate(size);
        const vec3 direction[]={{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};
        const vec3 up[]={{0,-1,0},{0,-1,0},{0,0,1},{0,0,-1},{0,-1,0},{0,-1,0}};
        auto projection=perspective(radians(90.f),1.f,.09f,1400.f);
        for(int i=0;i<count();++i) {
            vec3 eye=volumes[i].origin;
            for(int f=0;f<6;f++) {
                GLuint image=capture(projection*lookAt(eye,eye+direction[f],up[f]),eye);
                glCopyImageSubData(image,GL_TEXTURE_2D,0,0,0,0,raw,GL_TEXTURE_CUBE_MAP,0,0,0,f,side,side,1);
            }
            // Source mipmaps only provide the sample footprint for GGX.
            glGenerateTextureMipmap(raw);
            glBindFramebuffer(GL_FRAMEBUFFER,framebuffer);
            glBindTextureUnit(0,raw);
            glDisable(GL_DEPTH_TEST);
            glBindVertexArray(vao);
            glUseProgram(convolution);
            for(int lod=0,w=side;w;w>>=1,++lod) {
                glViewport(0,0,w,w);
                glUniform1f(1,lod/std::log2(float(side)));
                glUniform1i(2,lod<3?128:384);
                for(int f=0;f<6;++f) {
                    glNamedFramebufferTextureLayer(framebuffer,GL_COLOR_ATTACHMENT0,filtered,lod,i*6+f);
                    if(glCheckNamedFramebufferStatus(framebuffer,GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)
                        throw std::runtime_error("Incomplete probe filter target");
                    glUniform1i(0,f);
                    glDrawArrays(GL_TRIANGLES,0,3);
                }
            }
        }
        glNamedFramebufferTexture(framebuffer,GL_COLOR_ATTACHMENT0,0,0);
        valid=true;
    }
    void save(const std::filesystem::path &directory) const {
        if(!valid)throw std::runtime_error("No local reflection captures");
        std::filesystem::create_directories(directory);
        stbi_flip_vertically_on_write(0);
        for(int lod=0,w=side;w;w>>=1,++lod) {
            std::vector<glm::vec4> pixels(size_t(w)*w*6*count());
            glGetTextureImage(filtered,lod,GL_RGBA,GL_FLOAT,GLsizei(pixels.size()*sizeof(glm::vec4)),pixels.data());
            std::vector<unsigned char> png(pixels.size()*3);
            for(int i=0;i<count();++i)for(int f=0;f<6;++f)
                for(int y=0;y<w;++y)for(int x=0;x<w;++x)for(int ch=0;ch<3;++ch) {
                    float l=pixels[(((6*i+f)*w+y)*w+x)][ch];
                    if(!std::isfinite(l))throw std::runtime_error("Non-finite probe radiance");
                    l=std::max(l,0.f);
                    png[(((i*w+y)*6+f)*w+x)*3+ch]=static_cast<unsigned char>(255*std::pow(l/(1+l),1.f/2.2f)+.5f);
                }
            auto file=directory/("probes-"+std::to_string(lod)+".png");
            if(!stbi_write_png(file.string().c_str(),6*w,count()*w,3,png.data(),18*w))
                throw std::runtime_error("Probe image write failed");
        }
    }
};
}

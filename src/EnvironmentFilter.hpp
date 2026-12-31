#pragma once
#include "DirectionalAlbedo.hpp"
#include "Shader.hpp"
#include <algorithm>
#include <filesystem>
#include <stb_image_write.h>
#include <vector>

namespace gaze {
class EnvironmentFilter {
    GLuint radiance=0, irradiance=0, filter=0, framebuffer=0;
    int side=0;
    static constexpr int diffuseSize=32;
    void convolve(GLuint &id,int size,int levels,bool diffuse) {
        glDeleteTextures(1,&id);
        glCreateTextures(GL_TEXTURE_CUBE_MAP,1,&id);
        glTextureStorage2D(id,levels,GL_RGBA16F,size,size);
        glTextureParameteri(id,GL_TEXTURE_MIN_FILTER,levels==1?GL_LINEAR:GL_LINEAR_MIPMAP_LINEAR);
        glTextureParameteri(id,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        for(auto axis:{GL_TEXTURE_WRAP_S,GL_TEXTURE_WRAP_T,GL_TEXTURE_WRAP_R})
            glTextureParameteri(id,axis,GL_CLAMP_TO_EDGE);
        for(int level=0;level<levels;level++) {
            int w=size>>level;
            glViewport(0,0,w,w);
            glUniform1f(1,diffuse?-1.f:float(level)/(levels-1));
            glUniform1i(2,diffuse?1024:level<3?256:512);
            for(int f=0;f<6;f++) {
                glNamedFramebufferTextureLayer(framebuffer,GL_COLOR_ATTACHMENT0,id,level,f);
                if(glCheckNamedFramebufferStatus(framebuffer,GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)
                    throw std::runtime_error("Incomplete environment filter framebuffer");
                glUniform1i(0,f);
                glDrawArrays(GL_TRIANGLES,0,3);
            }
        }
        glNamedFramebufferTexture(framebuffer,GL_COLOR_ATTACHMENT0,0,0);
    }
    static void exportFaces(GLuint texture,int level,int w,const std::filesystem::path &path) {
        std::vector<float> data(size_t(w)*w*6*4);
        glGetTextureImage(texture,level,GL_RGBA,GL_FLOAT,GLsizei(data.size()*sizeof(float)),data.data());
        std::vector<unsigned char> png(size_t(w)*w*6*3);
        for(int face=0;face<6;face++)for(int y=0;y<w;++y)for(int x=0;x<w;++x)for(int i=0;i<3;i++) {
            float v=std::max(0.f,data[((face*w+y)*w+x)*4+i]);
            png[((y*6+face)*w+x)*3+i]=static_cast<unsigned char>(255*std::pow(v/(1+v),1.f/2.2f)+.5f);
        }
        if(!stbi_write_png(path.string().c_str(),6*w,w,3,png.data(),18*w))
            throw std::runtime_error("Cannot export environment faces");
    }
  public:
    EnvironmentFilter()=default;
    EnvironmentFilter(const EnvironmentFilter &)=delete;
    ~EnvironmentFilter() {
        glDeleteTextures(1,&radiance);glDeleteTextures(1,&irradiance);
        glDeleteFramebuffers(1,&framebuffer);glDeleteProgram(filter);
    }
    bool ready(int size) const {return size==side;}
    void build(GLuint source,GLuint vao,int size) {
        if(ready(size))return;
        if(!filter)filter=program("quad.vert","ibl_filter.frag");
        if(!framebuffer)glCreateFramebuffers(1,&framebuffer);
        glBindFramebuffer(GL_FRAMEBUFFER,framebuffer);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glBindVertexArray(vao);
        glUseProgram(filter);
        glBindTextureUnit(0,source);
        side=0;
        convolve(radiance,size,1+int(std::log2(size)),false);
        convolve(irradiance,diffuseSize,1,true);
        side=size;
    }
    void bind(GLuint shader,bool enabled,float yaw) const {
        glBindTextureUnit(16,enabled?radiance:0);
        glBindTextureUnit(17,enabled?irradiance:0);
        glProgramUniform3f(shader,111,enabled?std::log2(float(side)):0,std::cos(yaw),std::sin(yaw));
    }
    void save(const std::filesystem::path &out) const {
        if(!side)throw std::runtime_error("No filtered environment");
        std::filesystem::create_directories(out);
        glFinish();
        stbi_flip_vertically_on_write(0);
        for(int w=side,level=0;w;w>>=1,++level)
            exportFaces(radiance,level,w,out/("radiance-"+std::to_string(level)+".png"));
        exportFaces(irradiance,0,diffuseSize,out/"irradiance.png");
        std::vector<unsigned char> lut(64*64*3);
        for(int i=0;i<4096;i++) {
            auto ab=directionalAlbedo()[i];
            lut[i*3]=static_cast<unsigned char>(std::clamp(ab.x,0.f,1.f)*255);
            lut[i*3+1]=static_cast<unsigned char>(std::clamp(ab.y,0.f,1.f)*255);
        }
        if(!stbi_write_png((out/"brdf.png").string().c_str(),64,64,3,lut.data(),192))
            throw std::runtime_error("Cannot export BRDF table");
    }
};
}

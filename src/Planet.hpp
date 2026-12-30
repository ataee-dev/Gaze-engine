#pragma once
#include "Shader.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <glm/glm.hpp>
#include <stb_image_write.h>
#include <vector>

namespace gaze {
class Planet {
    GLuint lut=0,staging=0,fbo=0,shader=0;
    float height=-1,sunY=-2;
    static constexpr int width=192,heightPx=96,layers=20;
    static std::array<int,2> extent(int layer) {
        if(layer==1)return {32,32};
        if(layer==3)return {32,16};
        if(layer>3)return {96,48};
        return {width,heightPx};
    }
    void allocate() {
        if(!shader)shader=program("quad.vert","planet.frag");
        glCreateTextures(GL_TEXTURE_2D_ARRAY,1,&lut);
        glTextureStorage3D(lut,1,GL_RGBA16F,width,heightPx,layers);
        glTextureParameteri(lut,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTextureParameteri(lut,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTextureParameteri(lut,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTextureParameteri(lut,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glClearTexImage(lut,0,GL_RGBA,GL_FLOAT,nullptr);
        glCreateTextures(GL_TEXTURE_2D,1,&staging);
        glTextureStorage2D(staging,1,GL_RGBA16F,width,heightPx);
        glCreateFramebuffers(1,&fbo);
        glNamedFramebufferTexture(fbo,GL_COLOR_ATTACHMENT0,staging,0);
        if(glCheckNamedFramebufferStatus(fbo,GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)
            throw std::runtime_error("Atmospheric LUT framebuffer");
    }
    void release() {
        glDeleteTextures(1,&lut);glDeleteTextures(1,&staging);
        glDeleteFramebuffers(1,&fbo);
        lut=staging=fbo=0;
        height=-1;sunY=-2;
    }
  public:
    Planet()=default;
    Planet(const Planet &)=delete;
    ~Planet(){release();glDeleteProgram(shader);}
    static float altitude(float eye) {return std::clamp(std::round(eye)*.001f,.002f,80.f);}
    bool ready(float eye,float sun) const {return lut && height==altitude(eye) && sun==sunY;}
    void apply(GLuint vao,GLuint sky,GLuint surface,bool active,float eye,float sun) {
        if(!active && lut)release();
        float h=altitude(eye);
        float power=sun<-.12f?.0024f:8.f;
        for(auto id:{sky,surface})glProgramUniform3f(id,350,active?1.f:0.f,h,power);
        if(!active)return;
        bool first=!lut;
        if(first)allocate();
        glBindTextureUnit(31,lut);
        if(ready(eye,sun))return;
        glBindFramebuffer(GL_FRAMEBUFFER,fbo);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_BLEND);
        glBindVertexArray(vao);
        glUseProgram(shader);
        glUniform1f(2,sun<-.12f?-sun:sun);
        glUniform3f(350,1.f,h,power);
        for(int i=first?0:2;i<layers;++i) {
            auto [w,rows]=extent(i);
            glViewport(0,0,w,rows);
            glUniform1i(0,i);
            glUniform2f(1,float(w),float(rows));
            glDrawArrays(GL_TRIANGLES,0,3);
            // The output target and the sampled array never alias.
            glCopyImageSubData(staging,GL_TEXTURE_2D,0,0,0,0,lut,GL_TEXTURE_2D_ARRAY,0,0,0,i,w,rows,1);
        }
        height=h;sunY=sun;
    }
    void save(const std::filesystem::path &path) const {
        if(!lut)throw std::runtime_error("No physical atmosphere tables");
        std::filesystem::create_directories(path);
        std::ofstream meta(path/"layers.csv");
        meta<<"layer,width,height,min,max,mean\n";
        stbi_flip_vertically_on_write(0);
        for(int layer=0;layer<layers;++layer) {
            auto [w,h]=extent(layer);
            std::vector<float> raw(size_t(w)*h*3);
            glGetTextureSubImage(lut,0,0,0,layer,w,h,1,GL_RGB,GL_FLOAT,GLsizei(raw.size()*sizeof(float)),raw.data());
            std::vector<uint8_t> rgb(raw.size());
            double sum=0;
            float peak=*std::max_element(raw.begin(),raw.end());
            bool beam=layer==0 || (layer>=4 && layer%2==1);
            for(size_t i=0;i<raw.size();i++) {
                float c=raw[i];
                if(!std::isfinite(c) || c<0 || (beam && c>1.001f))
                    throw std::runtime_error("Unphysical atmosphere lookup");
                sum+=c;
                rgb[i]=uint8_t(255*std::sqrt(std::clamp(c/(beam?1.f:std::max(peak,.00001f)),0.f,1.f)));
            }
            meta<<layer<<','<<w<<','<<h<<','<<*std::min_element(raw.begin(),raw.end())<<','<<peak<<','<<sum/raw.size()<<'\n';
            if(!stbi_write_png((path/(std::to_string(layer)+".png")).string().c_str(),w,h,3,rgb.data(),w*3))
                throw std::runtime_error("Atmosphere table export failed");
        }
    }
};
}

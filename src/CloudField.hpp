#pragma once
#include "Renderer.hpp"
#include "Shader.hpp"
#include <algorithm>
#include <glad/gl.h>
#include <glm/gtc/type_ptr.hpp>
#include <stb_image_write.h>

namespace gaze {
class CloudField {
    GLuint shader=0,dome[2]{},beam=0,diffuse=0;
    int width=0,rows=0,index=0,frame=0;
    glm::vec3 previousEye{},previousSun{};
    float lastTime=0;
    bool reused=false;
  public:
    CloudField()=default;
    CloudField(const CloudField &)=delete;
    ~CloudField(){release();glDeleteProgram(shader);}
    void release() {
        glDeleteTextures(2,dome);
        glDeleteTextures(1,&beam);
        glDeleteTextures(1,&diffuse);
        dome[0]=dome[1]=beam=diffuse=0;
        width=rows=frame=0;
        reused=false;
    }
    void prepare(int samples) {
        int w=samples>=16?1024:samples>=10?768:512;
        if(w==width)return;
        release();
        if(!shader)shader=computeProgram("weather.comp");
        width=w;rows=w*5/16;
        glCreateTextures(GL_TEXTURE_2D,2,dome);
        for(auto id:dome) {
            glTextureStorage2D(id,1,GL_RGBA16F,width,rows);
            glTextureParameteri(id,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
            glTextureParameteri(id,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
            glTextureParameteri(id,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        }
        glCreateTextures(GL_TEXTURE_2D,1,&diffuse);
        glTextureStorage2D(diffuse,1,GL_RGBA16F,32,16);
        glCreateTextures(GL_TEXTURE_2D,1,&beam);
        glTextureStorage2D(beam,1,GL_R16F,256,256);
    }
    void render(GLuint vapor,GLuint sky,GLuint surface,const Camera &camera,glm::vec3 solar,
                float seconds,int samples,bool stable) {
        using namespace glm;
        const auto &g=camera.graphics;
        prepare(samples);
        vec3 eye=camera.eye*.001f;
        vec2 center=glm::round(vec2(eye.x,eye.z)*50.f)/50.f;
        float dt=seconds-lastTime;
        vec3 source=solar.y<-.12f?-solar:solar;
        reused=frame && g.cloudHistory && stable && dt>=0 && dt<=.55f &&
               distance(eye,previousEye)<.08f && dot(source,previousSun)>.9997f;
        if(!reused)frame=0;
        index=1-index;
        glUseProgram(shader);
        glBindTextureUnit(0,vapor);
        glBindTextureUnit(1,dome[1-index]);
        glBindImageTexture(0,dome[index],0,GL_FALSE,0,GL_WRITE_ONLY,GL_RGBA16F);
        glBindImageTexture(1,beam,0,GL_FALSE,0,GL_WRITE_ONLY,GL_R16F);
        glBindImageTexture(2,diffuse,0,GL_FALSE,0,GL_WRITE_ONLY,GL_RGBA16F);
        glUniform3fv(0,1,value_ptr(eye));
        glUniform3fv(1,1,value_ptr(source));
        glUniform4f(2,std::clamp(g.cloudCover,0.f,1.f),std::clamp(g.clouds,0.f,2.f),
                    std::clamp(g.wind,0.f,8.f),seconds);
        glUniform4f(3,previousEye.x,previousEye.y,previousEye.z,dt);
        glUniform2f(5,center.x,center.y);
        glUniform3f(350,1.f,eye.y,solar.y<-.12f?.0024f:8.f);
        int steps=samples>=16?48:samples>=10?32:20;
        glUniform4f(4,float(steps),reused,float(frame),0);
        glDispatchCompute((width+7)/8,(rows+7)/8,1);
        glUniform4f(4,float(steps),0,0,1);
        glDispatchCompute(32,32,1);
        glMemoryBarrier(GL_SHADER_IMAGE_ACCESS_BARRIER_BIT|GL_TEXTURE_FETCH_BARRIER_BIT);
        glBindTextureUnit(1,dome[index]);
        glUniform4f(4,float(steps),0,0,2);
        glDispatchCompute(4,2,1);
        glMemoryBarrier(GL_SHADER_IMAGE_ACCESS_BARRIER_BIT|GL_TEXTURE_FETCH_BARRIER_BIT|GL_TEXTURE_UPDATE_BARRIER_BIT);
        glBindImageTexture(0,0,0,GL_FALSE,0,GL_READ_ONLY,GL_RGBA16F);
        glBindImageTexture(1,beam,0,GL_FALSE,0,GL_READ_ONLY,GL_R16F);
        glBindImageTexture(2,dome[index],0,GL_FALSE,0,GL_READ_ONLY,GL_RGBA16F);
        glBindImageTexture(3,diffuse,0,GL_FALSE,0,GL_READ_ONLY,GL_RGBA16F);
        glProgramUniform4f(surface,351,1,g.cloudShadows,center.x,center.y);
        glProgramUniform1i(sky,351,1);
        previousEye=eye;previousSun=source;lastTime=seconds;
        frame=frame%1024+1;
    }
    void bindSky() const {if(width)glBindTextureUnit(1,dome[index]);}
    bool temporal() const {return reused;}
    int size() const {return width;}
    void save(const std::filesystem::path &directory) const {
        if(!width)throw std::runtime_error("Draw the cloud layer first");
        std::filesystem::create_directories(directory);
        stbi_flip_vertically_on_write(0);
        std::vector<uint8_t> pixels(std::max(width*rows,256*256));
        glGetTextureImage(beam,0,GL_RED,GL_UNSIGNED_BYTE,GLsizei(pixels.size()),pixels.data());
        if(!stbi_write_png((directory/"sun.png").string().c_str(),256,256,1,pixels.data(),256))
            throw std::runtime_error("Cloud shadow readback");
        std::vector<glm::vec4> color(width*rows);
        glGetTextureImage(dome[index],0,GL_RGBA,GL_FLOAT,GLsizei(color.size()*sizeof(glm::vec4)),color.data());
        for(int i=0;i<width*rows;++i) {
            auto c=color[i];
            if(!(c.a>=0 && c.a<=1 && std::isfinite(glm::length(c))))throw std::runtime_error("Non-finite cloud");
            pixels[i]=uint8_t(255*(1.-c.a));
        }
        if(!stbi_write_png((directory/"opacity.png").string().c_str(),width,rows,1,pixels.data(),width))
            throw std::runtime_error("Cloud opacity readback");
    }
};
}

#pragma once
#include "Renderer.hpp"
#include "Shader.hpp"
#include <algorithm>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace gaze {
// Camera-following water-equivalent mass on the uppermost solid receiver.
// A snapped grid lets the compute pass reuse texels without interpolation.
class Precipitation {
    GLuint field[2]{},accumulate=0,particles=0;
    int side=0,index=0,span=0;
    glm::vec2 origin{},background{};
    glm::vec4 drops{},grid{};
    float lastTime=0;
    int count=0;
    bool valid=false;
    void prepare(int resolution) {
        if(resolution==side)return;
        release();
        if(!accumulate)accumulate=computeProgram("precipitation.comp");
        if(!particles)particles=program("drive/precipitation.vert","drive/vfx.frag");
        glCreateTextures(GL_TEXTURE_2D,2,field);
        side=resolution;
        for(auto id:field)glTextureStorage2D(id,1,GL_RGBA32F,side,side);
    }
    void uniforms(GLuint id) const {
        glProgramUniform4fv(id,352,1,glm::value_ptr(grid));
        glProgramUniform4fv(id,353,1,glm::value_ptr(drops));
    }
  public:
    Precipitation()=default;
    Precipitation(const Precipitation &)=delete;
    ~Precipitation(){release();glDeleteProgram(accumulate);glDeleteProgram(particles);}
    void release() {
        glDeleteTextures(2,field);
        field[0]=field[1]=0;
        side=count=0;
        valid=false;
        background={};
    }
    int resolution() const {return side;}
    int instances() const {return count;}
    template<class Capture> void update(const Camera &camera,const Atmosphere &air,float t,int samples,
                                         GLuint surface,Capture capture) {
        using namespace glm;
        prepare(samples>=16?1024:samples>=10?512:256);
        span=samples>=16?160:samples>=10?128:96;
        const auto &opt=camera.graphics.precipitation;
        float scale=float(side)/64.f;
        vec2 center=glm::round(vec2(camera.eye.x,camera.eye.z)*scale)/scale;
        float y=glm::round(camera.eye.y);
        vec3 eye(center.x,y+128.f,center.y);
        mat4 top=ortho(-32.f,32.f,-32.f,32.f,0.f,256.f)*lookAt(eye,eye-vec3(0,1,0),vec3(0,0,-1));
        GLuint depth=capture(top);
        grid=vec4(center,scale,1.f);
        drops=vec4(glm::clamp(air.rain,0.f,1.f),glm::clamp(air.snow,0.f,1.f),opt.impacts?1.f:0.f,t);
        bool reuse=valid && t>=lastTime;
        float dt=reuse?t-lastTime:0.f;
        float heat=glm::clamp(opt.temperature,0.f,55.f);
        // Full rain supplies 54 mm/h, snow 9 mm/h water equivalent.
        vec4 flux=dt*vec4(.015f*drops.x,.0025f*drops.y,.00001f+.000006f*heat,.00009f*heat);
        vec2 minimum=glm::clamp(vec2(air.wet,air.cover),0.f,1.f);
        if(!reuse)background=minimum;
        ivec2 offset=ivec2(glm::round((center-origin)*vec2(scale,-scale)));
        index=1-index;
        glUseProgram(accumulate);
        glBindTextureUnit(0,depth);
        glBindTextureUnit(1,field[1-index]);
        glBindImageTexture(0,field[index],0,GL_FALSE,0,GL_WRITE_ONLY,GL_RGBA32F);
        glUniform2i(0,offset.x,offset.y);
        glUniform3f(1,y,1.f/scale,reuse?1.f:0.f);
        glUniform4fv(2,1,value_ptr(flux));
        glUniform4f(3,background.x,background.y,minimum.x,minimum.y);
        glDispatchCompute(side/8,side/8,1);
        glMemoryBarrier(GL_SHADER_IMAGE_ACCESS_BARRIER_BIT|GL_TEXTURE_FETCH_BARRIER_BIT|GL_TEXTURE_UPDATE_BARRIER_BIT);
        glBindImageTexture(0,0,0,GL_FALSE,0,GL_READ_ONLY,GL_RGBA32F);
        glBindImageTexture(4,field[index],0,GL_FALSE,0,GL_READ_ONLY,GL_RGBA32F);
        uniforms(surface);
        background+=vec2(flux);
        float melt=std::min(background.y,flux.w);
        background=glm::clamp(background+vec2(melt-flux.z,-melt),minimum,vec2(1));
        origin=center;lastTime=t;valid=true;
    }
    void draw(const glm::mat4 &vp,const glm::mat4 &lightVP,const Camera &camera,const Atmosphere &air,
              int h,int lights,int localSide,int columns,GLuint vao) {
        using namespace glm;
        auto &o=camera.graphics;
        int rain=drops.x>0?span*span:0,snow=drops.y>0?span*span:0;
        count=o.precipitation.particles?rain+snow+(o.precipitation.impacts?2*rain:0):0;
        if(!count)return;
        auto sun=air.sun.y<-.05f?-air.sun:air.sun;
        float day=glm::smoothstep(-.14f,.11f,air.sun.y);
        glUseProgram(particles);
        uniforms(particles);
        glUniformMatrix4fv(0,1,GL_FALSE,value_ptr(vp));
        glUniformMatrix4fv(4,1,GL_FALSE,value_ptr(lightVP));
        glUniform3fv(8,1,value_ptr(camera.eye));
        glUniform4f(9,sun.x,sun.y,sun.z,.12f+day*(2.5f-1.6f*std::max(drops.x,drops.y)));
        glUniform4f(10,std::clamp(o.wind,0.f,8.f),.0045f*drops.x+.006f*drops.y+.023f*air.mist,
                    2.f*std::tan(radians(camera.fov)*.5f)/h,day);
        glUniform3i(11,span,rain,snow);
        glUniform2i(104,o.precipitation.lighting?std::min(lights,32):0,1);
        glUniform3i(349,localSide,columns,0);
        glBindVertexArray(vao);
        glDepthMask(GL_FALSE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        glDrawArraysInstanced(GL_TRIANGLE_STRIP,0,4,count);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }
    glm::vec4 read(glm::vec2 point) const {
        auto cell=glm::ivec2(glm::floor((point-origin)*glm::vec2(grid.z,-grid.z)))+side/2;
        if(!valid || cell.x<0 || cell.y<0 || cell.x>=side || cell.y>=side)
            throw std::out_of_range("Outside precipitation field");
        glm::vec4 result;
        glGetTextureSubImage(field[index],0,cell.x,cell.y,0,1,1,1,GL_RGBA,GL_FLOAT,sizeof(result),glm::value_ptr(result));
        return result;
    }
};
}

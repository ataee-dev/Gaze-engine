#pragma once
#include "Renderer.hpp"
#include "Shader.hpp"
#include <algorithm>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace gaze {
struct EffectPass {
    GLuint volume=0,sprites=0,noise=0;
    std::vector<ActiveEffect> active;
    ~EffectPass(){
        glDeleteTextures(1,&noise);
        glDeleteProgram(volume);
        glDeleteProgram(sprites);
    }
    void prepare() {
        if(!sprites)sprites=program("emitter.vert","emitter.frag");
        if(!volume)volume=program("quad.vert","volume_fx.frag");
        if(noise)return;
        std::vector<unsigned char> data(64*64*64);
        uint32_t seed=374621;
        for(auto &x:data){seed=1664525u*seed+1013904223u;x=seed>>24;}
        glCreateTextures(GL_TEXTURE_3D,1,&noise);
        glTextureStorage3D(noise,1,GL_R8,64,64,64);
        glTextureSubImage3D(noise,0,0,0,0,64,64,64,GL_RED,GL_UNSIGNED_BYTE,data.data());
        glTextureParameteri(noise,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTextureParameteri(noise,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    }
    static glm::vec3 origin(const ActiveEffect &a) {
        return glm::vec3(a.root*glm::vec4(a.source.origin,1));
    }
    static glm::vec3 axis(const ActiveEffect &a) {
        glm::vec3 v=glm::mat3(a.root)*a.source.velocity;
        return length(v)>.001f?normalize(v):glm::vec3(0,1,0);
    }
    void draw(GLuint input,GLuint depth,GLuint target,int w,int h,const Camera &camera,
              const glm::mat4 &vp,int samples,Stats &stats) {
        using namespace glm;
        prepare();
        glCopyImageSubData(input,GL_TEXTURE_2D,0,0,0,0,target,GL_TEXTURE_2D,0,0,0,0,w,h,1);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glEnable(GL_BLEND);
        glBlendEquation(GL_FUNC_ADD);
        glBlendFuncSeparate(GL_ONE,GL_ONE_MINUS_SRC_ALPHA,GL_ZERO,GL_ONE);
        glBindTextureUnit(0,depth);
        glBindTextureUnit(1,noise);
        glBindTextureUnit(2,input);
        std::stable_sort(active.begin(),active.end(),[&](const auto &a,const auto &b){
            return distance(origin(a),camera.eye)>distance(origin(b),camera.eye);
        });
        int budget=samples>=16?65536:samples>=6?32768:8192;
        for(auto &a:active) {
            const auto &e=a.source;
            vec3 o=origin(a);
            float d=distance(camera.eye,o);
            if(d>1400+e.area+e.radius*5)continue;
            if(e.style==Flame || e.style==Plume || e.style==Flare || e.style==Exhaust) {
                vec3 up=axis(a);
                vec3 x=normalize(cross(up,abs(up.z)<.98f?vec3(0,0,1):vec3(1,0,0)));
                mat4 basis(vec4(x,0),vec4(up,0),vec4(cross(x,up),0),vec4(o,1));
                float stretch=e.style==Exhaust?std::clamp(.65f+e.gain*.48f,.5f,3.f):1;
                mat4 local=inverse(scale(basis,e.radius*vec3(1,stretch,1)));
                int steps=std::clamp(28+samples*3,24,96);
                if(d>e.radius*30)steps/=2;
                glUseProgram(volume);
                glUniformMatrix4fv(0,1,GL_FALSE,value_ptr(inverse(vp)));
                glUniformMatrix4fv(4,1,GL_FALSE,value_ptr(local));
                glUniform3fv(8,1,value_ptr(camera.eye));
                glUniform4f(9,a.elapsed,e.burst?a.elapsed/e.life:.24f,e.gain,e.turbulence);
                glUniform4f(10,e.wind.x,e.wind.y,e.wind.z,float(e.seed%8192)*.731f);
                glUniform2i(11,e.style,steps);
                glUniform3fv(12,1,value_ptr(e.color));
                glDrawArrays(GL_TRIANGLES,0,3);
                ++stats.volumes;
                ++stats.draws;
                continue;
            }
            int last=e.burst?e.rate-1:int(std::floor(a.elapsed*e.rate));
            int first=e.burst?0:std::max(0,int(std::floor((a.elapsed-e.life)*e.rate))+1);
            int count=std::min(budget,last-first+1);
            if(d>std::max(80.f,2*e.area))count=(count+1)/2;
            if(count<=0)continue;
            glUseProgram(sprites);
            glUniformMatrix4fv(0,1,GL_FALSE,value_ptr(vp));
            glUniformMatrix4fv(4,1,GL_FALSE,value_ptr(a.root));
            glUniform4f(8,e.origin.x,e.origin.y,e.origin.z,e.area);
            glUniform4f(9,e.velocity.x,e.velocity.y,e.velocity.z,e.spread);
            glUniform4f(10,e.gravity.x,e.gravity.y,e.gravity.z,e.floor);
            glUniform4f(11,e.wind.x,e.wind.y,e.wind.z,e.collide?e.restitution:-1.f);
            glUniform4f(12,a.elapsed,float(e.rate),e.life,1.f/tan(radians(camera.fov)*.5f));
            glUniform4f(13,e.size,e.stretch,e.gain,0);
            glUniform4i(14,e.seed,e.burst,last,e.style);
            glUniform3fv(15,1,value_ptr(e.color));
            glUniform3fv(16,1,value_ptr(e.endColor));
            glUniform2f(17,float(w),float(h));
            glDrawArraysInstanced(GL_TRIANGLE_STRIP,0,4,count);
            stats.particles+=count;
            ++stats.draws;
            stats.triangles+=2*count;
            budget-=count;
        }
        glDisable(GL_BLEND);
    }
};
}

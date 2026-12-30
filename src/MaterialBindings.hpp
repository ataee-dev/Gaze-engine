#pragma once
#include "TextureView.hpp"
#include <glad/gl.h>
#include <glm/gtc/type_ptr.hpp>
#include <vector>

namespace gaze {
class Samplers {
    std::vector<std::pair<Sampler,GLuint>> handles;
  public:
    ~Samplers(){for(auto &entry:handles)glDeleteSamplers(1,&entry.second);}
    GLuint get(Sampler state) {
        if(state==Sampler{})return 0;
        for(auto &[key,id]:handles)if(key==state)return id;
        auto &id=handles.emplace_back(state,0).second;
        glCreateSamplers(1,&id);
        glSamplerParameteri(id,GL_TEXTURE_MIN_FILTER,state.minFilter);
        glSamplerParameteri(id,GL_TEXTURE_MAG_FILTER,state.magFilter);
        glSamplerParameteri(id,GL_TEXTURE_WRAP_S,state.wrapS);
        glSamplerParameteri(id,GL_TEXTURE_WRAP_T,state.wrapT);
        return id;
    }
    bool active() const { return !handles.empty(); }
};
struct MaterialBindings {
    static constexpr size_t regular=size_t(Slot::Transmission);
    static constexpr std::array<GLuint,size_t(Slot::Count)> units{0,1,8,9,10,18,19,20,21,22,23,24,25,5,6};
    std::array<GLuint,units.size()> samplers{};
    std::array<glm::vec4,2*units.size()> rows{};
    void compile(const Views &views,Samplers &pool) {
        for(size_t i=0;i<views.size();++i) {
            const auto &v=views[i];
            // glTF V points down. Positive rotation turns UV axes counterclockwise
            // in the image plane (see Khronos TextureTransformTest).
            float c=std::cos(v.rotation),s=-std::sin(v.rotation);
            rows[2*i]={c*v.scale.x,-s*v.scale.y,v.offset.x,float(v.channel)};
            rows[2*i+1]={s*v.scale.x,c*v.scale.y,v.offset.y,0};
            samplers[i]=pool.get(v.sampler);
        }
    }
    void bind(bool depth,bool transform,bool sampling,GLuint limit) const {
        if(transform)glUniform4fv(264,depth?2:GLsizei(2*regular),glm::value_ptr(rows[0]));
        if(sampling)for(size_t i=0;i<(depth?1:regular) && units[i]<limit;++i)
            glBindSampler(units[i],samplers[i]);
    }
    void bindVolume() const {
        glUniform4fv(356,4,glm::value_ptr(rows[2*regular]));
        for(size_t i=regular;i<units.size();i++)glBindSampler(units[i],samplers[i]);
    }
    static void reset(GLuint limit) {
        for(auto unit:units)if(unit<limit)glBindSampler(unit,0);
    }
};
}

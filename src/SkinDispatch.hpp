#pragma once
#include "Animation.hpp"
#include "Shader.hpp"
namespace gaze {
struct SkinDispatch {
    GLuint shader=0,palette=0;
    struct Buffer {GLuint name=0;std::shared_ptr<const std::vector<SkinVertex>> data;};
    std::vector<Buffer> cache;
    ~SkinDispatch() {
        for(auto &b:cache)glDeleteBuffers(1,&b.name);
        glDeleteBuffers(1,&palette);
        glDeleteProgram(shader);
    }
    void run(const AnimatedBatch &p,GLuint target,size_t index) {
        static_assert(sizeof(Vertex)==21*sizeof(float) && offsetof(Vertex,tangent)==32);
        static_assert(sizeof(SkinVertex)==80);
        if(!shader) {
            shader=computeProgram("skinning.comp");
            glCreateBuffers(1,&palette);
        }
        if(cache.size()<=index)cache.resize(index+1);
        auto &b=cache[index];
        if(b.data!=p.skin) {
            if(!b.name)glCreateBuffers(1,&b.name);
            b.data=p.skin;
            glNamedBufferData(b.name,b.data->size()*sizeof(SkinVertex),b.data->data(),GL_STATIC_DRAW);
        }
        glNamedBufferData(palette,p.palette.size()*sizeof(glm::mat4),p.palette.data(),GL_STREAM_DRAW);
        glUseProgram(shader);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER,0,b.name);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER,1,palette);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER,2,target);
        glUniform1ui(0,GLuint(b.data->size()));
        glDispatchCompute(GLuint((b.data->size()+127)/128),1,1);
        glMemoryBarrier(GL_VERTEX_ATTRIB_ARRAY_BARRIER_BIT|GL_BUFFER_UPDATE_BARRIER_BIT);
    }
};
}

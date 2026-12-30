#pragma once
#include "ProbeField.hpp"
#include "Shader.hpp"
#include <glm/gtc/type_ptr.hpp>
namespace gaze {
class ProbeBuffer {
    GLuint id=0,debug=0;
    glm::ivec3 shape{0};
    glm::vec4 volume{0};
  public:
    ProbeBuffer()=default;
    ProbeBuffer(const ProbeBuffer &)=delete;
    ~ProbeBuffer() { glDeleteBuffers(1,&id);glDeleteProgram(debug); }
    bool active() const { return shape.x>0; }
    void set(const ProbeField &field) {
        if(field.probes.empty()) {shape=glm::ivec3(0);return;}
        if(field.count()!=field.probes.size())throw std::invalid_argument("Incomplete probe grid");
        GLint limit=0;
        glGetIntegerv(GL_MAX_SHADER_STORAGE_BLOCK_SIZE,&limit);
        size_t bytes=field.probes.size()*sizeof(Probe);
        if(bytes>size_t(limit))throw std::length_error("Probe buffer exceeds device limit");
        if(!id)glCreateBuffers(1,&id);
        glNamedBufferData(id,bytes,field.probes.data(),GL_DYNAMIC_DRAW);
        shape=field.shape;
        volume=glm::vec4(field.origin,field.spacing);
    }
    void bind(GLuint shader,bool enabled) {
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER,5,id);
        glm::ivec3 size=enabled?shape:glm::ivec3(0);
        glProgramUniform3iv(shader,107,1,glm::value_ptr(size));
        glProgramUniform4fv(shader,108,1,glm::value_ptr(volume));
    }
    void visualize(GLuint vao,const glm::mat4 &vp,glm::vec3 eye) {
        if(!active())return;
        if(!debug)debug=program("probe.vert","probe.frag");
        glUseProgram(debug);
        glBindVertexArray(vao);
        glEnable(GL_DEPTH_TEST);
        glUniformMatrix4fv(0,1,GL_FALSE,glm::value_ptr(vp));
        glUniform3fv(4,1,glm::value_ptr(eye));
        glUniform1f(5,volume.w*.095f);
        for(int i=1;i<=4;++i)glColorMaski(i,GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);
        glDrawArraysInstanced(GL_TRIANGLE_STRIP,0,4,shape.x*shape.y*shape.z);
        for(int i=1;i<=4;++i)glColorMaski(i,GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
    }
};
}

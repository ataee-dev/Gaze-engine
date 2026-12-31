#pragma once
#include "WaveField.hpp"
#include <glad/gl.h>
namespace gaze {
class WaveAtlas {
    WaveField field;
    GLuint image=0;
    int size=0;
public:
    ~WaveAtlas(){glDeleteTextures(1,&image);}
    void release() {
        if(!image)return;
        glBindImageTexture(7,0,0,GL_FALSE,0,GL_READ_ONLY,GL_RGBA16F);
        glDeleteTextures(1,&image);
        image=0;size=0;
        field.update({},0);
    }
    void apply(GLuint program,const SeaState &s,float time) {
        bool changed=field.update(s,time);
        bool hasPrevious=changed && size==s.resolution;
        if(size!=s.resolution) {
            glDeleteTextures(1,&image);
            glCreateTextures(GL_TEXTURE_2D_ARRAY,1,&image);
            size=s.resolution;
            glTextureStorage3D(image,1,GL_RGBA16F,size,size,5);
        }
        if(hasPrevious)
            glCopyImageSubData(image,GL_TEXTURE_2D_ARRAY,0,0,0,0,image,GL_TEXTURE_2D_ARRAY,0,0,0,4,size,size,1);
        if(changed)
            glTextureSubImage3D(image,0,0,0,0,size,size,4,GL_RGBA,GL_FLOAT,field.data().data());
        glBindImageTexture(7,image,0,GL_TRUE,0,GL_READ_ONLY,GL_RGBA16F);
        glProgramUniform4f(program,364,float(size),field.length(),s.focus?1.f:0.f,hasPrevious?4.f:0.f);
    }
};
}

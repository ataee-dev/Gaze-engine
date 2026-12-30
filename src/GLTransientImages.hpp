#pragma once
#include "TransientPool.hpp"
#include <glad/gl.h>
namespace gaze {
struct GLImages {
    struct Desc {
        int width,height;
        GLenum format;
        bool operator==(const Desc &) const=default;
    };
    struct Resource {
        GLuint name=0;
        Resource()=default;
        Resource(const Resource &)=delete;
        ~Resource(){glDeleteTextures(1,&name);}
    };
    enum class Access {Sample, ImageRead, ImageWrite, Transfer, Attachment};
    std::unique_ptr<Resource> create(Desc d) const {
        if(d.width<1 || d.height<1)throw std::invalid_argument("Invalid image extent");
        auto r=std::make_unique<Resource>();
        glCreateTextures(GL_TEXTURE_2D,1,&r->name);
        glTextureStorage2D(r->name,1,d.format,d.width,d.height);
        GLint actual=0;
        glGetTextureLevelParameteriv(r->name,0,GL_TEXTURE_WIDTH,&actual);
        if(actual!=d.width)throw std::runtime_error("Transient image storage unavailable");
        glTextureParameteri(r->name,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glTextureParameteri(r->name,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        return r;
    }
    void transition(Resource &,Access from,Access to) const {
        if(to==Access::ImageWrite) {
            glMemoryBarrier(GL_SHADER_IMAGE_ACCESS_BARRIER_BIT);
            return;
        }
        if(from!=Access::ImageWrite)return;
        // A later consumer of the same version can use a different binding.
        // Publish to all supported read domains at the first consumer.
        glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT|GL_SHADER_IMAGE_ACCESS_BARRIER_BIT|
                        GL_FRAMEBUFFER_BARRIER_BIT|GL_TEXTURE_UPDATE_BARRIER_BIT);
    }
};
using GLTransientImages=TransientPool<GLImages>;
}

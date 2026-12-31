#pragma once
#include "RenderDevice.hpp"
#include <glad/gl.h>
#include <string_view>

namespace gaze {
// The caller owns the current GL context for the device and its renderers.
class GLDevice final:public RenderDevice {
    DeviceInfo caps;
  public:
    GLDevice() {
        if(!GLAD_GL_VERSION_4_5 || !glGetString || !glGetString(GL_VERSION))
            throw std::runtime_error("Current GL 4.5 context required");
        auto text=[](GLenum k){return reinterpret_cast<const char*>(glGetString(k));};
        auto limit=[](GLenum k){GLint n=0;glGetIntegerv(k,&n);return n;};
        caps.api="OpenGL";
        caps.renderer=text(GL_RENDERER);caps.version=text(GL_VERSION);caps.vendor=text(GL_VENDOR);
        caps.maxTextureSize=limit(GL_MAX_TEXTURE_SIZE);
        caps.fragmentSamplers=limit(GL_MAX_TEXTURE_IMAGE_UNITS);
        caps.fragmentStorage=limit(GL_MAX_FRAGMENT_SHADER_STORAGE_BLOCKS);
        caps.computeInvocations=limit(GL_MAX_COMPUTE_WORK_GROUP_INVOCATIONS);
        caps.indirect=glDispatchCompute && glMultiDrawElementsIndirect && caps.computeInvocations>=64;
        caps.programBinaries=glProgramBinary && glGetProgramBinary && limit(GL_NUM_PROGRAM_BINARY_FORMATS)>0;
        GLint bits=0;
        glGetQueryiv(GL_TIMESTAMP,GL_QUERY_COUNTER_BITS,&bits);
        caps.timestamps=glQueryCounter && bits>0;
        int n=limit(GL_NUM_EXTENSIONS);
        for(int i=0;i<n;++i)
            if(std::string_view(reinterpret_cast<const char*>(glGetStringi(GL_EXTENSIONS,i)))==
               "GL_EXT_texture_compression_s3tc")caps.bc1=true;
    }
    const DeviceInfo &info() const override{return caps;}
    std::unique_ptr<Renderer> create(const Map &map,Settings options) const override {
        return createOpenGL(map,options);
    }
};
}

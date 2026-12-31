#pragma once
#include "Map.hpp"
#include <glad/gl.h>
#include <stb_image.h>
#include <map>
#include <array>
#include <algorithm>

namespace gaze {
class DecalAtlas {
    struct Layer {
        glm::vec4 center,axis,up,facing,tint,params;
    };
    static_assert(sizeof(Layer)==96);
    GLuint atlas=0,block=0;
    int unit=-1;
    struct Pixels {
        int w=0,h=0;
        std::unique_ptr<stbi_uc,decltype(&stbi_image_free)> data{nullptr,stbi_image_free};
        explicit Pixels(const Image &image) {
            int components=0;
            if(image.bytes.size()>INT32_MAX || !stbi_info_from_memory(image.bytes.data(),int(image.bytes.size()),&w,&h,&components)
               || w<1 || h<1 || w>2048 || h>2048)throw std::invalid_argument("Invalid decal image dimensions");
            data.reset(stbi_load_from_memory(image.bytes.data(),int(image.bytes.size()),&w,&h,&components,4));
            if(!data)throw std::invalid_argument("Invalid decal image");
        }
    };
  public:
    int count=0,debug=0;
    size_t bytes=0;
    bool active=false;
    DecalAtlas()=default;
    DecalAtlas(const DecalAtlas &)=delete;
    ~DecalAtlas(){glDeleteTextures(1,&atlas);glDeleteBuffers(1,&block);}
    std::string configure(const Map &map,int available,bool relief,bool specular,bool boxes) {
        if(map.decals.empty())return {};
        std::array<Layer,64> layers{};
        if(map.decals.size()>layers.size())throw std::invalid_argument("At most 64 decal projectors");
        std::map<std::pair<int,int>,int> slots;
        for(auto &d:map.decals) {
            d.validate(map.images.size());
            int slot=slots.emplace(std::pair{d.image,d.surface},int(slots.size())).first->second;
            auto n=glm::normalize(d.normal),v=glm::normalize(glm::cross(n,glm::normalize(d.right))),u=glm::cross(v,n);
            layers[count++]={{d.center,d.minCosine},{u/d.size.x,d.edge},{v/d.size.y,float(slot)},
                             {n/d.size.z,float(d.source)},{d.tint,d.opacity},
                             {d.roughness,d.metallic,d.normalScale,float(d.multiply)}};
        }
        // Select an unused sampler instead of aliasing a live 2D and array
        // sampler in the same shader. All three are static scene features.
        unit=!relief && available>26?26:!specular && available>25?25:!boxes && available>27?27:-1;
        if(unit<0){count=0;return {};}
        glCreateBuffers(1,&block);
        glNamedBufferStorage(block,sizeof(layers),layers.data(),0);
        int width=0,height=0;
        std::array<float,256> linear{};
        for(int i=0;i<256;i++) {
            float x=i/255.f;
            linear[i]=x<=.04045f?x/12.92f:std::pow((x+.055f)/1.055f,2.4f);
        }
        for(auto &[key,slot]:slots) {
            Pixels color(map.images.at(key.first));
            if(!atlas) {
                width=color.w;height=color.h;
                int levels=1+int(std::log2(std::max(width,height)));
                bytes=sizeof(layers);
                for(int l=0;l<levels;l++)bytes+=16*slots.size()*std::max(1,width>>l)*std::max(1,height>>l);
                if(bytes>128*1024*1024)throw std::length_error("Decal atlas exceeds 128 MiB");
                glCreateTextures(GL_TEXTURE_2D_ARRAY,1,&atlas);
                glTextureStorage3D(atlas,levels,GL_RGBA16F,width,height,GLsizei(2*slots.size()));
                glTextureParameteri(atlas,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
                glTextureParameteri(atlas,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
                glTextureParameteri(atlas,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
                glTextureParameteri(atlas,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
                if(GLAD_GL_EXT_texture_filter_anisotropic)glTextureParameterf(atlas,GL_TEXTURE_MAX_ANISOTROPY_EXT,4);
            }
            if(color.w!=width || color.h!=height)throw std::invalid_argument("Decal layers must have matching dimensions");
            std::unique_ptr<Pixels> packed;
            if(key.second>=0) {
                packed=std::make_unique<Pixels>(map.images.at(key.second));
                if(packed->w!=width || packed->h!=height)throw std::invalid_argument("Decal surface size mismatch");
            }
            size_t pixels=size_t(width)*height;
            std::vector<glm::vec4> texels(2*pixels);
            for(size_t i=0;i<pixels;i++) {
                auto p=color.data.get()+4*i;
                float alpha=p[3]/255.f;
                texels[i]=glm::vec4(linear[p[0]],linear[p[1]],linear[p[2]],1)*alpha;
                glm::vec4 material{0,0,1,1};
                if(packed) {
                    auto s=packed->data.get()+4*i;
                    material={std::max(-1.f,(s[0]-128)/127.f),std::max(-1.f,(s[1]-128)/127.f),
                              s[2]/255.f,s[3]/255.f};
                }
                texels[pixels+i]=material*alpha;
            }
            glTextureSubImage3D(atlas,0,0,0,slot*2,width,height,2,GL_RGBA,GL_FLOAT,texels.data());
        }
        glGenerateTextureMipmap(atlas);
        return "#define GAZE_DECALS "+std::to_string(unit)+"\n";
    }
    void bind() const {
        if(!count)return;
        glBindBufferBase(GL_UNIFORM_BUFFER,0,block);
        glBindTextureUnit(unit,atlas);
    }
    void receiver(int source,bool enabled) const {
        if(!count)return;
        glBindSampler(unit,0);
        glUniform3i(373,active && enabled?count:0,source,active?debug:0);
    }
};
}

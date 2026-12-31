#pragma once
#include "Lighting.hpp"
#include "Clusters.hpp"
#include <algorithm>
#include <glad/gl.h>
#include <stdexcept>

namespace gaze {
class LightBuffer {
    GLuint lights=0, candela=0, indices=0;
    Clusters lists;
    bool useClusters=false,debug=false,active=false;
    GLint limit=0;
    template<class T> void upload(GLuint &buffer,const std::vector<T> &data) {
        if(!buffer) glCreateBuffers(1,&buffer);
        if(data.size()>size_t(limit)/sizeof(T)) throw std::length_error("Light data exceeds GL SSBO limit");
        glNamedBufferData(buffer,GLsizeiptr(std::max(size_t(1),data.size())*sizeof(T)),
                          data.empty()?nullptr:data.data(),GL_DYNAMIC_DRAW);
    }
    std::vector<PackedLight> data;
    size_t authored=0;
    bool dirty=false;
  public:
    LightBuffer()=default;
    LightBuffer(const LightBuffer &)=delete;
    ~LightBuffer() { glDeleteBuffers(1,&indices); glDeleteBuffers(1,&candela); glDeleteBuffers(1,&lights); }
    void set(const Lighting &rig) {
        rig.validate();
        glGetIntegerv(GL_MAX_SHADER_STORAGE_BLOCK_SIZE,&limit);
        constexpr size_t stride=181*361;
        if(rig.profiles.size()>size_t(limit)/(stride*sizeof(float)) ||
           rig.lights.size()>size_t(limit)/sizeof(PackedLight))
            throw std::length_error("Light data exceeds GL SSBO limit");
        std::vector<float> atlas;
        atlas.reserve(stride*rig.profiles.size());
        for(const auto &profile:rig.profiles)
            for(int azimuth=0;azimuth<=360;++azimuth)
                for(int polar=0;polar<=180;++polar)
                    atlas.push_back(profile.sample(float(polar),float(azimuth)));
        upload(candela,atlas);
        data.clear();
        for(const auto &light:rig.lights) data.emplace_back(light);
        authored=data.size();
        dirty=true;
    }
    template<class Mesh> void proxies(const std::vector<Mesh> &meshes) {
        data.erase(data.begin()+authored,data.end());
        for(const auto &m:meshes) {
            // A point proxy cannot describe masked or textured emitters.
            if(m.kind==4 || m.mat.alphaMode==AlphaMode::Blend || m.mat.cutoff>=0 || m.mat.emission>=0 || glm::length(m.mat.emissive)<.001f)
                continue;
            for(const auto &b:m.bounds) {
                Light l;
                l.position=glm::vec3(b);
                l.color=m.mat.emissive;
                l.intensity=std::min(5.f,b.w*b.w*3.f);
                l.radius=std::max(.08f,b.w*.42f);
                data.emplace_back(l);
            }
        }
        dirty=true;
    }
    void shadowSlots(const std::vector<int> &slots) {
        if(slots.size()!=authored)throw std::logic_error("Local shadow light count");
        for(size_t i=0;i<authored;++i) {
            float id=float(slots[i]);
            if(data[i].params.w!=id) { data[i].params.w=id;dirty=true; }
        }
    }
    void bind(GLuint shader,bool enabled,int grid,bool cluster,bool heatmap) {
        active=enabled;
        useClusters=enabled && cluster && (heatmap || data.size()>16);
        debug=enabled && heatmap;
        if(dirty) { upload(lights,data); dirty=false; }
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER,1,lights);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER,2,candela);
        glProgramUniform2i(shader,104,enabled?GLint(data.size()):0,std::clamp(grid,1,16));
    }
    template<class Stats> void assign(GLuint shader,const glm::mat4 &vp,int w,int h,Stats &stats) {
        stats.lights=active?data.size():0;
        bool valid=false;
        if(useClusters) {
            valid=lists.build(data,vp,w,h,std::min(size_t(limit),size_t(32u<<20)));
            if(valid) {
                upload(indices,lists.offsets);
                glBindBufferBase(GL_SHADER_STORAGE_BUFFER,3,indices);
                stats.clusterCells=lists.cells();
                stats.lightReferences=lists.offsets.size()-lists.cells()-1;
                stats.maxLights=lists.peak;
            } else stats.clusterOverflow=true; // Always fall back to exhaustive evaluation.
        }
        glProgramUniform4i(shader,109,valid?lists.nx:0,valid?lists.ny:0,
                           Clusters::layers,debug?1:0);
    }
};
}

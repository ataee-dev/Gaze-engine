#pragma once
#include <bit>
#include "ClusterArchive.hpp"
#include "Renderer.hpp"
#include "Shader.hpp"
#include <algorithm>
#include <array>
#include <glm/gtc/type_ptr.hpp>
#include <span>

namespace gaze {
// One static world-space material per stream. The pinned vertices/indices
// start both buffers so the ordinary indexed path is always available.
class GeometryStream {
    using u32=uint32_t;
    struct Page {glm::vec4 sphere;glm::uvec4 base,detail;};
    struct Command {u32 count,instances,first,vertex,instance;};
    static_assert(sizeof(Page)==48 && sizeof(Command)==20);
    const std::shared_ptr<const ClusterArchive> source;
    std::ifstream in;
    std::vector<Page> pages;
    std::vector<glm::vec4> response;
    std::vector<u32> owner,slot;
    std::vector<bool> failed;
    std::vector<uint64_t> last;
    std::vector<u32> wanted,available;
    uint64_t frame=0;
    std::array<glm::vec4,6> earlier{};
    glm::mat4 previous{0};
    GLuint vbo=0,ibo=0,directory=0,draws=0,feedback=0,copy=0;
    GLuint visibility=0,select=0,inspect=0,debugVAO=0;
    GLsync pending=nullptr;
    u32 baseVertices=0,baseIndices=0;
    int debug=0;
    bool enabled=false;
    size_t faults=0;
    static constexpr u32 missing=UINT32_MAX;
    void receive() {
        glGetNamedBufferSubData(copy,0,GLsizeiptr(response.size()*sizeof(glm::vec4)),response.data());
    }
    void stream(Stats &s) {
        ++frame;
        wanted.clear();
        for(u32 i=0;i<pages.size();++i)
            if(response[i].x!=0 && !failed[i])wanted.push_back(i);
        // Keep a small preference for residents near the budget cutoff.
        auto priority=[&](u32 i){return std::abs(response[i].x)*(slot[i]==missing?1.f:1.08f);};
        auto n=std::min(wanted.size(),owner.size());
        std::partial_sort(wanted.begin(),wanted.begin()+n,wanted.end(),[&](u32 a,u32 b){
            // Negative priorities are speculative. They never displace a
            // page requested for the current projection.
            if((response[a].x>0)!=(response[b].x>0))return response[a].x>0;
            auto pa=priority(a),pb=priority(b);
            return pa>pb || (pa==pb && a<b);
        });
        wanted.resize(n);
        for(auto i:wanted)if(slot[i]!=missing)last[slot[i]]=frame;
        available.clear();
        for(u32 j=0;j<owner.size();++j)if(last[j]!=frame)available.push_back(j);
        auto limit=std::min<size_t>(source->uploads,available.size());
        std::partial_sort(available.begin(),available.begin()+limit,available.end(),[&](u32 a,u32 b){
            return last[a]<last[b] || (last[a]==last[b] && a<b);
        });
        size_t used=0,attempts=0;
        for(auto i:wanted) {
            if(slot[i]!=missing)continue;
            if(used==limit || attempts==source->uploads)break;
            ++attempts;
            ClusterGeometry g;
            try {g=source->load(in,i);}
            catch(const std::runtime_error &) {
                // A failed read must never evict a valid page or expose stale indices.
                failed[i]=true;
                ++faults;
                continue;
            }
            auto j=available[used++];
            if(owner[j]!=missing) {
                pages[owner[j]].detail={};
                slot[owner[j]]=missing;
                ++s.geometryEvictions;
            }
            last[j]=frame;
            slot[i]=j;
            owner[j]=i;
            u32 v=baseVertices+j*source->vertexStride,k=baseIndices+j*source->indexStride;
            auto vb=g.vertices.size()*sizeof(Vertex),ib=g.indices.size()*sizeof(u32);
            glNamedBufferSubData(vbo,v*sizeof(Vertex),vb,g.vertices.data());
            glNamedBufferSubData(ibo,k*sizeof(u32),ib,g.indices.data());
            pages[i].detail={k,v,1,0};
            s.geometryUpload+=vb+ib;
            ++s.geometryReads;
        }
        if(used)glNamedBufferSubData(directory,0,pages.size()*sizeof(Page),pages.data());
    }
  public:
    explicit GeometryStream(const Batch &b):source(b.clusters),in(source->file,std::ios::binary) {}
    GeometryStream(const GeometryStream &)=delete;
    ~GeometryStream() {
        if(pending)glDeleteSync(pending);
        GLuint names[]{directory,draws,feedback,copy};
        glDeleteBuffers(4,names);
        glDeleteVertexArrays(1,&debugVAO);
        if(visibility)glDeleteProgram(visibility);
        if(select)glDeleteProgram(select);
        if(inspect)glDeleteProgram(inspect);
    }
    void init(const Batch &b,GLuint vertices,GLuint indices) {
        vbo=vertices;ibo=indices;
        baseVertices=u32(b.vertices.size());
        baseIndices=u32(b.indices.size());
        auto n=source->pages.size();
        if(!n || source->pages.back().first+source->pages.back().count!=baseIndices ||
           !baseVertices || b.transforms.size()!=1 || b.transforms.front()!=glm::mat4(1) ||
           b.heightMap>=0 || b.terrain || !b.levels.empty() || b.transmission>0 ||
           b.response!=Response::Standard || b.foliage.height>0 || b.alphaMode!=AlphaMode::Opaque)
            throw std::invalid_argument("Cluster archives require an unchanged static opaque batch");
        for(const auto &p:source->pages)
            pages.push_back({p.sphere,{p.first,p.count,std::bit_cast<u32>(p.error),p.indices},{}});
        owner.assign(source->slots,missing);
        slot.assign(n,missing);
        last.resize(source->slots);
        failed.resize(n);
        response.assign(n,glm::vec4(0));
        select=computeProgram("geometry_select.comp");
        inspect=program("geometry_debug.vert","geometry_debug.frag");
        glNamedBufferStorage(vbo,(baseVertices+source->slots*source->vertexStride)*sizeof(Vertex),
                             nullptr,GL_DYNAMIC_STORAGE_BIT);
        glNamedBufferStorage(ibo,(baseIndices+source->slots*source->indexStride)*sizeof(u32),
                             nullptr,GL_DYNAMIC_STORAGE_BIT);
        glNamedBufferSubData(vbo,0,baseVertices*sizeof(Vertex),b.vertices.data());
        glNamedBufferSubData(ibo,0,baseIndices*sizeof(u32),b.indices.data());
        glCreateBuffers(1,&directory);glCreateBuffers(1,&draws);
        glCreateBuffers(1,&feedback);glCreateBuffers(1,&copy);
        glNamedBufferStorage(directory,n*sizeof(Page),pages.data(),GL_DYNAMIC_STORAGE_BIT);
        glNamedBufferStorage(draws,2*n*sizeof(Command),nullptr,0);
        glNamedBufferStorage(feedback,n*sizeof(glm::vec4),nullptr,0);
        glNamedBufferStorage(copy,n*sizeof(glm::vec4),nullptr,GL_CLIENT_STORAGE_BIT);
        glCreateVertexArrays(1,&debugVAO);
        glVertexArrayElementBuffer(debugVAO,ibo);
        glVertexArrayVertexBuffer(debugVAO,0,vbo,0,sizeof(Vertex));
        glVertexArrayVertexBuffer(debugVAO,1,feedback,0,sizeof(glm::vec4));
        for(GLuint i:{0u,1u}) {
            glEnableVertexArrayAttrib(debugVAO,i);
            glVertexArrayAttribFormat(debugVAO,i,i?4:3,GL_FLOAT,GL_FALSE,0);
            glVertexArrayAttribBinding(debugVAO,i,i);
        }
        glVertexArrayBindingDivisor(debugVAO,1,1);
    }
    bool active() const {return enabled;}
    void prepare(glm::mat4 vp,const glm::vec4 *planes,float scale,const Settings &opt,
                 bool use,int mode,Stats &s) {
        enabled=use;
        debug=std::clamp(mode,0,4);
        const auto n=pages.size();
        s.geometryBaseBytes+=baseVertices*sizeof(Vertex)+baseIndices*sizeof(u32);
        s.geometryPoolBytes+=owner.size()*source->slotBytes();
        s.geometryControlBytes+=n*(sizeof(Page)+sizeof(Command)*2+2*sizeof(glm::vec4));
        s.geometryClusters+=n;
        s.geometrySlots+=owner.size();
        if(pending && glClientWaitSync(pending,0,0)!=GL_TIMEOUT_EXPIRED) {
            receive();
            glDeleteSync(pending);
            pending=nullptr;
        }
        if(enabled)stream(s);
        s.geometryFaults+=faults;
        s.geometryResident+=std::count_if(owner.begin(),owner.end(),[](u32 i){return i!=missing;});
        if(!enabled){previous=glm::mat4(0);return;}

        GLint saved[3];
        for(GLuint j=0;j<3;++j)glGetIntegeri_v(GL_SHADER_STORAGE_BUFFER_BINDING,j,&saved[j]);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER,0,directory);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER,1,draws);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER,2,feedback);
        glUseProgram(select);
        glUniformMatrix4fv(0,1,GL_FALSE,glm::value_ptr(vp));
        glUniform4fv(4,6,glm::value_ptr(planes[0]));
        glUniform1ui(10,GLuint(n));
        glUniform1f(11,scale);
        glUniform1i(12,debug!=0);
        glUniform1i(13,opt.cull);
        glUniform4fv(14,6,glm::value_ptr(earlier[0]));
        auto depth=glm::transpose(previous)[3];
        glUniform4fv(20,1,glm::value_ptr(depth));
        glUniform1i(21,opt.geometryPrefetch && previous!=glm::mat4(0) && previous!=vp);
        std::copy_n(planes,6,earlier.begin());
        previous=vp;
        glDispatchCompute(GLuint((n+63)/64),1,1);
        glMemoryBarrier(GL_COMMAND_BARRIER_BIT|GL_VERTEX_ATTRIB_ARRAY_BARRIER_BIT|
                        GL_BUFFER_UPDATE_BARRIER_BIT|GL_SHADER_STORAGE_BARRIER_BIT);
        for(GLuint j=0;j<3;++j)glBindBufferBase(GL_SHADER_STORAGE_BUFFER,j,saved[j]);
        if(!pending) {
            glCopyNamedBufferSubData(feedback,copy,0,0,n*sizeof(glm::vec4));
            if(opt.exactGeometryStats)receive();
            else pending=glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE,0);
        }
        s.geometryDelayed|=!opt.exactGeometryStats;
        for(auto r:response) {
            s.geometryVisible+=r.y>0;
            s.geometryMissing+=r.z==2;
            s.geometryFine+=r.z==3;
            s.triangles+=size_t(r.y);
        }
    }
    void occlude(glm::mat4 vp,GLuint pyramid,bool exact,Stats &stats) {
        if(!enabled)return;
        if(!visibility)visibility=computeProgram("cluster_visibility.comp");
        GLint saved[2];
        for(GLuint i=0;i<2;++i)glGetIntegeri_v(GL_SHADER_STORAGE_BUFFER_BINDING,i,&saved[i]);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER,0,directory);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER,1,draws);
        glUseProgram(visibility);
        glBindTextureUnit(0,pyramid);
        glUniformMatrix4fv(0,1,GL_FALSE,glm::value_ptr(vp));
        glUniform1ui(4,GLuint(pages.size()));
        glDispatchCompute(GLuint((pages.size()+63)/64),1,1);
        glMemoryBarrier(GL_COMMAND_BARRIER_BIT|GL_SHADER_STORAGE_BARRIER_BIT|GL_BUFFER_UPDATE_BARRIER_BIT);
        for(GLuint i=0;i<2;++i)glBindBufferBase(GL_SHADER_STORAGE_BUFFER,i,saved[i]);
        if(exact) {
            std::vector<Command> commands(pages.size());
            glGetNamedBufferSubData(draws,0,commands.size()*sizeof(Command),commands.data());
            for(size_t i=0;i<commands.size();i++)if(!commands[i].count && response[i].y>0) {
                ++stats.geometryOccluded;
                --stats.geometryVisible;
                stats.triangles-=size_t(response[i].y);
                stats.geometryFine-=response[i].z==3;
                stats.geometryMissing-=response[i].z==2;
            }
        }
    }
    void issue(glm::mat4 vp,int pass,GLuint surface,GLuint vao) const {
        bool show=debug && pass==0;
        if(show) {
            glUseProgram(inspect);
            glUniformMatrix4fv(0,1,GL_FALSE,glm::value_ptr(vp));
            glUniform1i(4,debug);
            glBindVertexArray(debugVAO);
        }
        auto offset=pass==0?0:pages.size()*sizeof(Command);
        glBindBuffer(GL_DRAW_INDIRECT_BUFFER,draws);
        glMultiDrawElementsIndirect(GL_TRIANGLES,GL_UNSIGNED_INT,reinterpret_cast<void*>(offset),
                                    GLsizei(pages.size()),0);
        glBindBuffer(GL_DRAW_INDIRECT_BUFFER,0);
        if(show){glBindVertexArray(vao);glUseProgram(surface);}
    }
};
}

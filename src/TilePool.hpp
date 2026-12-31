#pragma once
#include "Renderer.hpp"
#include "TileArchive.hpp"
#include <glad/gl.h>
#include <algorithm>
#include <string_view>

namespace gaze {
class TilePool {
    using U=unsigned;
    static constexpr U pitch=TileArchive::pitch;
    static constexpr GLenum srgbBC1=0x8c4c;
    std::shared_ptr<const TileArchive> archive;
    std::ifstream input;
    struct Record {U slot=0,request=0;};
    std::vector<Record> table;
    std::vector<U> owner;
    std::vector<uint64_t> last;
    std::vector<bool> broken;
    std::vector<int> offsets;
    GLuint texture=0,buffer=0;
    U columns=0,first=0,bytes=0,faults=0;
    uint64_t frame=0;
    bool compressed=false;
    void upload(U page,U slot) {
        auto data=archive->read(input,page);
        int x=(slot%columns)*pitch,y=(slot/columns)*pitch;
        if(compressed)glCompressedTextureSubImage2D(texture,0,x,y,pitch,pitch,srgbBC1,bytes,data.data());
        else {
            if(archive->bc1)data=decodeBC1(data);
            glTextureSubImage2D(texture,0,x,y,pitch,pitch,GL_RGBA,GL_UNSIGNED_BYTE,data.data());
        }
        if(owner[slot]!=UINT32_MAX)table[owner[slot]].slot=0;
        owner[slot]=page;
        table[page].slot=slot+1;
    }
  public:
    TilePool()=default;
    TilePool(const TilePool &)=delete;
    ~TilePool(){glDeleteBuffers(1,&buffer);glDeleteTextures(1,&texture);}
    void init(std::shared_ptr<const TileArchive> a) {
        archive=a;
        input.open(a->file,std::ios::binary);
        GLint extensions=0,limit=0;
        glGetIntegerv(GL_NUM_EXTENSIONS,&extensions);
        glGetIntegerv(GL_MAX_TEXTURE_SIZE,&limit);
        for(int i=0;i<extensions && a->bc1;i++)
            if(std::string_view(reinterpret_cast<const char*>(glGetStringi(GL_EXTENSIONS,i)))=="GL_EXT_texture_compression_s3tc")
                compressed=true;
        bytes=compressed?a->bytes():4*pitch*pitch;
        offsets.assign(a->offsets.begin(),a->offsets.end());
        table.resize(a->checksums.size());
        broken.resize(table.size());
        first=U(table.size())-a->offsets[a->tail];
        U bound=U(limit)/pitch;
        auto cap=std::min({a->budget/bytes,table.size(),size_t(bound)*bound});
        if(cap<first)throw std::invalid_argument("Texture budget cannot hold pinned mips");
        columns=std::min<U>(bound,U(std::ceil(std::sqrt(double(cap)))));
        U rows=U(cap)/columns;
        if(cap==table.size()) {
            for(U i=columns;i<=bound;i++)if(cap%i==0){columns=i;rows=U(cap)/i;break;}
        }
        if(rows*columns<first){columns=first;rows=1;}
        owner.assign(columns*rows,UINT32_MAX);
        last.resize(owner.size());
        glCreateTextures(GL_TEXTURE_2D,1,&texture);
        glTextureStorage2D(texture,1,compressed?srgbBC1:GL_SRGB8_ALPHA8,columns*pitch,rows*pitch);
        glTextureParameteri(texture,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTextureParameteri(texture,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        for(U i=0;i<first;i++)upload(a->offsets[a->tail]+i,i);
        if(owner.size()==table.size())
            for(U i=0;i<offsets[archive->tail];i++)upload(i,first+i);
        glCreateBuffers(1,&buffer);
        glNamedBufferStorage(buffer,table.size()*sizeof(Record),table.data(),GL_DYNAMIC_STORAGE_BIT);
    }
    void update(bool enabled,Stats &s) {
        // Feedback comes from the previous main view. Pin every requested hit
        // before assigning any vacancies, so a stationary oversubscribed view
        // does not endlessly swap the same pages.
        glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT|GL_SHADER_STORAGE_BARRIER_BIT);
        glGetNamedBufferSubData(buffer,0,table.size()*sizeof(Record),table.data());
        ++frame;
        std::vector<U> missing;
        for(U i=archive->offsets[archive->tail];i-->0;) {
            auto &r=table[i];
            if(enabled && r.request && !broken[i]) {
                if(r.slot)last[r.slot-1]=frame;
                else missing.push_back(i);
            }
            r.request=0;
        }
        U attempts=0;
        for(auto id:missing) {
            if(attempts++>=archive->reads || first==last.size())break;
            auto it=std::min_element(last.begin()+first,last.end());
            if(*it==frame)break;
            U slot=U(it-last.begin());
            bool occupied=owner[slot]!=UINT32_MAX;
            try {upload(id,slot);}
            catch(const std::runtime_error &){broken[id]=true;++faults;continue;}
            *it=frame;
            ++s.tileReads;s.tileEvictions+=occupied;
        }
        glNamedBufferSubData(buffer,0,table.size()*sizeof(Record),table.data());
        s.tileSlots+=owner.size();
        s.tileBytes+=owner.size()*bytes;
        s.tileResident+=owner.size()-std::count(owner.begin(),owner.end(),UINT32_MAX);
        s.tileFaults+=faults;
    }
    void bind(bool main,bool enabled,int taps,int debug) const {
        glBindTextureUnit(0,texture);
        glBindSampler(0,0);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER,0,buffer);
        glUniform4i(405,archive->width,columns,archive->tail,debug);
        glUniform3i(406,main && enabled,taps,!enabled);
        glUniform1iv(407,GLsizei(offsets.size()),offsets.data());
    }
};
}

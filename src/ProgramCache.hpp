#pragma once
#include <glad/gl.h>
#include <algorithm>
#include <list>
#include <string>
#include <vector>

namespace gaze {
// Scope this object to one current context. Only driver binaries live here.
// Each hit creates an independent program with fresh uniforms. The embedded
// shader library is immutable for the lifetime of the process.
class ProgramCache {
    struct Entry {
        std::string key;
        GLenum format{};
        std::vector<unsigned char> bytes;
        size_t size() const { return key.size()+bytes.size(); }
    };
    static inline thread_local ProgramCache *active=nullptr;
    ProgramCache *parent=active;
    std::list<Entry> recent;
    size_t limit;
    GLint formats=0;
  public:
    size_t hits=0,misses=0,evicted=0,rejected=0,used=0;
    explicit ProgramCache(size_t bytes):limit(bytes) {
        glGetIntegerv(GL_NUM_PROGRAM_BINARY_FORMATS,&formats);
        active=this;
    }
    ProgramCache(const ProgramCache &)=delete;
    ~ProgramCache(){active=parent;}
    static ProgramCache *current(){return active && active->formats && active->limit?active:nullptr;}
    bool restore(GLuint program,const std::string &key) {
        auto i=std::find_if(recent.begin(),recent.end(),[&](auto &e){return key==e.key;});
        if(i!=recent.end()) {
            glProgramBinary(program,i->format,i->bytes.data(),GLsizei(i->bytes.size()));
            GLint ok=0;
            glGetProgramiv(program,GL_LINK_STATUS,&ok);
            if(ok) {
                ++hits;
                recent.splice(recent.begin(),recent,i);
                return true;
            }
            used-=i->size();
            recent.erase(i);
            ++rejected;
        }
        ++misses;
        return false;
    }
    void save(GLuint program,std::string key) {
        GLint n=0;
        glGetProgramiv(program,GL_PROGRAM_BINARY_LENGTH,&n);
        if(n<=0 || size_t(n)+key.size()>limit)return;
        Entry entry;
        entry.key=std::move(key);
        entry.bytes.resize(n);
        GLsizei written=0;
        glGetProgramBinary(program,n,&written,&entry.format,entry.bytes.data());
        if(written<=0)return;
        entry.bytes.resize(written);
        while(used+entry.size()>limit) {
            used-=recent.back().size();
            recent.pop_back();
            ++evicted;
        }
        recent.push_front(std::move(entry));
        used+=recent.front().size();
    }
};
}

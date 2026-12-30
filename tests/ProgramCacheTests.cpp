#include "Display.hpp"
#include "Shader.hpp"
void check(bool valid){if(!valid)throw std::runtime_error("Shader cache invariant");}
int main() {
    Display display;display.start(64,64,true);
    auto load=[](std::string flags=""){return program("quad.vert","hiz.frag",flags);};
    gaze::ProgramCache cache(1024*1024);
    if(!gaze::ProgramCache::current()) {
        glDeleteProgram(load());
        std::cout<<"Program binary format unavailable, source path verified\n";
        return 77;
    }
    auto a=load();
    glProgramUniform1i(a,1,1);
    auto b=load();
    GLint first=-1;
    glGetUniformiv(b,1,&first);
    check(first==0 && a!=b && cache.hits==1 && cache.misses==1);
    glDeleteProgram(a);glDeleteProgram(b);
    auto size=cache.used;
    glDeleteProgram(load("#define A 1\n"));
    glDeleteProgram(load("#define A 1\n"));
    check(cache.hits==2 && cache.misses==2);
    {
        gaze::ProgramCache small(size+128);
        glDeleteProgram(load());
        glDeleteProgram(load("#define A 1\n"));
        glDeleteProgram(load());
        check(small.used<=size+128 && small.evicted==2 && !small.hits);
    }
    glDeleteProgram(load());
    check(cache.hits==3 && !cache.rejected && glGetError()==GL_NO_ERROR);
    std::cout<<cache.hits<<" hits, "<<cache.misses<<" source links, "<<cache.used
             <<" payload bytes, independent uniforms and nested evictions passed\n";
}

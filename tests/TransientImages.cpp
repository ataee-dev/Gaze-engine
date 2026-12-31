#include "Display.hpp"
#include "GLTransientImages.hpp"
#include <fstream>
using namespace gaze;
void require(bool ok){if(!ok)throw std::runtime_error("Graph image invariant failed");}
int main(int argc,char **argv) {
    if(argc!=2)return 2;
    Display display;display.start(64,64,true);
    GLTransientImages pool;
    using A=GLImages::Access;
    const char *shader=R"(#version 450 core
    layout(local_size_x=8,local_size_y=8) in;
    layout(binding=0) uniform usampler2D source;
    layout(binding=0,r32ui) writeonly uniform uimage2D dest;
    void main(){
        ivec2 p=ivec2(gl_GlobalInvocationID.xy);
        imageStore(dest,p,texelFetch(source,p,0)+1u);
    })";
    auto program=glCreateShaderProgramv(GL_COMPUTE_SHADER,1,&shader);
    GLint linked=0;glGetProgramiv(program,GL_LINK_STATUS,&linked);require(linked);
    glUseProgram(program);
    std::ofstream trace(argv[1]);require(trace.good());
    trace<<"frame,active,output,first,last,image,allocated\n";
    for(unsigned frame=0;frame<32;++frame) {
        FrameGraph graph;
        pool.reset();
        int n=frame<16?32:64;
        bool active=frame%2;
        GLImages::Desc desc{n,n,GL_R32UI};
        pool.output("start",desc,A::Transfer);
        graph.add("clear",{},"start",[&]{
            glClearTexImage(pool.get("start").name,0,GL_RED_INTEGER,GL_UNSIGNED_INT,&frame);
        });
        auto add=[&](std::string key,std::string input){
            pool.output(key,desc,A::ImageWrite);
            pool.input(key,input,A::Sample);
            graph.add("increment",{input},key,[&,key,input]{
                auto a=pool.get(input).name,b=pool.get(key).name;
                require(a!=b);
                glBindTextureUnit(0,a);
                glBindImageTexture(0,b,0,GL_FALSE,0,GL_WRITE_ONLY,GL_R32UI);
                glDispatchCompute(n/8,n/8,1);
            });
        };
        add("optional","start");
        add("filtered",active?"optional":"start");
        add("final","filtered");
        pool.input("readback","final",A::Transfer);
        graph.add("verify",{"final"},"readback",[&]{
            std::vector<unsigned> pixels(n*n);
            glGetTextureImage(pool.get("final").name,0,GL_RED_INTEGER,GL_UNSIGNED_INT,
                              GLsizei(pixels.size()*sizeof(unsigned)),pixels.data());
            for(auto p:pixels)require(p==frame+2+active);
        });
        pool.run(graph,"readback",[&](const FrameGraph::Pass &p){
            auto life=graph.lifetimes().at(p.writes);
            trace<<frame<<','<<active<<','<<p.writes<<','<<life.first<<','<<life.last<<','
                 <<(p.writes=="readback"?0:pool.get(p.writes).name)<<','<<pool.allocated()<<'\n';
            p.issue();
        });
        require(graph.lifetimes().contains("optional")==active);
        pool.trim();require(pool.allocated()==2 && glGetError()==GL_NO_ERROR);
    }
    pool.reset();
    bool issued=false,rejected=false;
    FrameGraph bad;
    pool.output("unbound",{1,1,GL_R8},A::Transfer);
    bad.add("start",{},"unbound",[&]{issued=true;});
    bad.add("invalid",{"unbound"},"target",[]{});
    try {pool.run(bad,"target",[](auto &p){p.issue();});}
    catch(const std::logic_error &){rejected=true;}
    require(rejected && !issued);
    glDeleteProgram(program);
    std::cout<<"32 alternating GPU frames, 2 sizes, 2 physical images, invalid read rejected\n";
}

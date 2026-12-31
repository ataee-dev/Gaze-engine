#include "Display.hpp"
#include <iomanip>
#include <string_view>

// Deliberate synchronization for reproducible wall times. No swap or image encoding.
// The optional extended run uses a matched timestamp pair per frame, independent
// of the renderer's delayed timer. Keep the original CLI and CSV compatible.
int main(int argc, char **argv) try {
    Settings options;
    options.quality = qualityIndex(argc > 1 ? argv[1] : "high");
    int n = argc > 2 ? std::stoi(argv[2]) : 20;
    bool extended=argc>3;
    if(extended && argc!=6)throw std::runtime_error("Expected preset frames width height warmup");
    int w=extended?std::stoi(argv[3]):640,h=extended?std::stoi(argv[4]):360;
    int warmup=extended?std::stoi(argv[5]):1;
    if(n<3 || n>10000 || w<1 || w>8192 || h<1 || h>8192 || warmup<1 || warmup>1000)
        throw std::runtime_error("Expected 3..10000 frames, dimensions 1..8192, warmup 1..1000");
    Display display;
    display.start(w,h,true);
    auto renderer = createOpenGL(Map("assets/Solis.glb"), options);
    Camera camera{{0, 2.1, 18}, {-1, 3.55, -10}, 44};
    GLuint q[2]{};
    bool memory=false;
    if(extended) {
        GLint count=0;
        glGetIntegerv(GL_NUM_EXTENSIONS,&count);
        for(int i=0;i<count;i++)
            if(std::string_view(reinterpret_cast<const char*>(glGetStringi(GL_EXTENSIONS,i)))=="GL_NVX_gpu_memory_info")
                memory=true;
        glGenQueries(2,q);
        std::cout<<"frame,cpu_submission_ms,gl_elapsed_ms,wall_ms,draws,triangles,free_device_kib\n";
    } else std::cout << "frame,cpu_submission_ms,gpu_delayed_ms,wall_ms,draws,triangles\n";
    for(int i=0;i<n+warmup;i++) {
        if(extended)glQueryCounter(q[0],GL_TIMESTAMP);
        auto begin=std::chrono::steady_clock::now();
        auto stats=renderer->draw(camera,w,h,i/60.f);
        if(extended)glQueryCounter(q[1],GL_TIMESTAMP);
        glFinish();
        double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();
        double gpu=stats.gpuMs;
        GLint freeKiB=-1;
        if(extended) {
            GLuint64 a=0,b=0;
            glGetQueryObjectui64v(q[0],GL_QUERY_RESULT,&a);
            glGetQueryObjectui64v(q[1],GL_QUERY_RESULT,&b);
            if(b<a || glGetError()!=GL_NO_ERROR)throw std::runtime_error("Invalid timestamp pair");
            gpu=double(b-a)*1.e-6;
            if(memory)glGetIntegerv(0x9049,&freeKiB);
            if(i<warmup)continue;
        }
        std::cout<<(extended?i-warmup:i)<<','<<stats.cpuMs<<','<<gpu<<','<<ms<<','<<stats.draws<<','<<stats.triangles;
        if(extended)std::cout<<','<<freeKiB;
        std::cout<<std::endl;
    }
    if(extended)glDeleteQueries(2,q);
    return 0;
} catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}

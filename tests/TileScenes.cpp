#include "SceneKit.hpp"
#include <fstream>
#include <stb_image.h>
#include <stb_image_write.h>
#ifndef GAZE_BASELINE
#include "TileArchive.hpp"
#endif
using namespace lab;
void require(bool ok,const char *label){if(!ok)throw std::runtime_error(label);}
std::string bytes(fs::path p) {
    std::ifstream in(p,std::ios::binary);
    require(in.good(),"missing frame");
    return {std::istreambuf_iterator<char>(in),{}};
}
int main(int argc,char **argv)try {
    if(argc!=5)return 2;
    fs::path out(argv[1]);fs::create_directories(out);
    int w=std::stoi(argv[2]),h=std::stoi(argv[3]);
    Display display;display.start(w,h,true);
    Map map(argv[4]);map.batches.clear();
    constexpr int n=2048;
    std::vector<uint8_t> pixels(n*n*4,255);
    for(int lane=0;lane<4;lane++) {
        auto &img=map.images.at(4*(lane%3));
        int x,y,c;
        auto data=stbi_load_from_memory(img.bytes.data(),int(img.bytes.size()),&x,&y,&c,4);
        require(data,"decode paving");
        for(int j=0;j<n;++j)for(int i=0;i<n/4;++i) {
            auto k=4*(j*n+i+lane*n/4);
            auto p=&data[4*((j%y)*x+i%x)];
            bool paint=(i<9 || i>502) && j%230<159;
            for(int t=0;t<3;t++)pixels[k+t]=paint?uint8_t((p[t]+(t==2?100:440))/3):p[t];
        }
        stbi_image_free(data);
    }
    auto &b=material(map,vec3(1));
    quad(b,{0,0,0},{16,0,0},{0,0,-16});
    auto png=[](void *ctx,void *src,int size) {
        auto &v=*static_cast<std::vector<uint8_t>*>(ctx);
        auto p=static_cast<uint8_t*>(src);
        v.insert(v.end(),p,p+size);
    };
    b.color=int(map.images.size());
    auto &image=map.images.emplace_back();
    require(stbi_write_png_to_func(png,&image.bytes,n,n,4,pixels.data(),4*n),"paving PNG");
    std::ofstream log(out/"tiles.csv");
    log<<"case,slots,resident,reads,evictions,atlas_bytes,wall_ms\n";
    auto run=[&](std::string label) {
        auto r=createOpenGL(map,{false,true,2});
        auto capture=[&](float x,float z,std::string name,int mode=0,bool enabled=true,int taps=4) {
            auto cam=camera({x,1.12f,z},{x+.12f,0,z-.53f},47);
            cam.grade.exposure=-.25f;
#ifndef GAZE_BASELINE
            cam.graphics.streamTextures=enabled;
            cam.graphics.tileDebug=mode;cam.graphics.tileAnisotropy=taps;
            cam.graphics.antialias=1;
#endif
            auto start=std::chrono::steady_clock::now();
            auto s=r->draw(cam,w,h,.5f);
            glFinish();
            require(glGetError()==GL_NO_ERROR,"GL error");
            auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
            size_t reads=0;
            log<<label<<name;
#ifndef GAZE_BASELINE
            reads=s.tileReads;
            require(s.tileResident<=s.tileSlots && !s.tileFaults && reads<=32,"tile limit");
            log<<','<<s.tileSlots<<','<<s.tileResident<<','<<reads<<','<<s.tileEvictions<<','<<s.tileBytes;
#else
            log<<",0,0,0,0,0";
#endif
            log<<','<<ms<<std::endl;
            if(!name.starts_with("fill"))r->save(out/(label+name+".png"));
            return reads;
        };
        for(int i=0;i<4;i++) {
            float x=-4.f+4*i-.46f,z=4.f-2.45f*i;
            std::string key=std::to_string(i);
#ifdef GAZE_BASELINE
            capture(x,z,key);
#else
            if(label=="walk")capture(x,z,key+"-off",0,false);
            capture(x,z,key+"-cold",2);
            for(int j=0;j<6;j++)if(!capture(x,z,"fill"+key+"-"+std::to_string(j)))break;
            require(!capture(x,z,key),"unstable static view");
            if(label=="walk") {
                require(!capture(x,z,key+"-repeat"),"repeated upload");
                require(bytes(out/(label+key+".png"))==bytes(out/(label+key+"-repeat.png")),"frame repeat");
                capture(x,z,key+"-ready",2);
                if(!i){capture(x,z,"mips",1);capture(x,z,"isotropic",0,true,1);}
            }
#endif
        }
    };
#ifdef GAZE_BASELINE
    run("original");
#else
    // Match the native BC1 budget on drivers that need RGBA8 expansion.
    GLint count=0; glGetIntegerv(GL_NUM_EXTENSIONS,&count);
    bool compressed=false;
    for(int i=0;i<count;i++)if(std::string_view(reinterpret_cast<const char*>(glGetStringi(GL_EXTENSIONS,i)))=="GL_EXT_texture_compression_s3tc")compressed=true;
    auto file=out/"paving.gzt";
    gaze::writeTiles(file,n,pixels);
    b.color=-1;
    b.tiles=gaze::openTiles(file,25*(compressed?9248:73984),32);
    run("walk");
    b.tiles=gaze::openTiles(file,400*73984,32);
    run("large");
    for(int i=0;i<4;i++) {
        auto key=std::to_string(i);
        require(bytes(out/("walk"+key+".png"))==bytes(out/("large"+key+".png")),"pool mismatch");
    }
    fs::remove(file);
#endif
    return 0;
} catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}

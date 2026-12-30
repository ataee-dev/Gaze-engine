#include "SceneKit.hpp"
#include "GLDevice.hpp"
#include <fstream>
using namespace lab;
int main(int argc,char **argv) {
    if(argc!=2)return 2;
    Display d;d.start(321,181,true);
    gaze::GLDevice gl;
    const gaze::RenderDevice &device=gl;
    const auto &c=device.info();
    std::cout<<c.api<<" "<<c.version<<" "<<c.renderer<<" "<<c.vendor
             <<"\ntexture "<<c.maxTextureSize<<" samplers "<<c.fragmentSamplers
             <<" storage "<<c.fragmentStorage<<" compute "<<c.computeInvocations
             <<" indirect "<<c.indirect<<" timestamps "<<c.timestamps
             <<" BC1 "<<c.bc1<<" binaries "<<c.programBinaries<<" hardware tracing "<<c.hardwareTracing<<'\n';
    if(c.hardwareTracing || c.maxTextureSize<321 || c.fragmentSamplers<16)return 1;
    auto map=scene();
    auto &wall=material(map,{.8f,.17f,.065f});
    wall.unlit=true;
    quad(wall,{0,0,0},{2,0,0},{0,1.4f,0});
    auto cam=camera({0,0,3},{0,0,0},48);
    fs::path dir=argv[1];fs::create_directories(dir);
    auto capture=[&](bool host) {
        Settings opt{false,true,1};
        auto r=host?device.create(map,opt):createOpenGL(map,opt);
        auto s=r->draw(cam,321,181,.25f);
        auto file=dir/(host?"device.png":"legacy.png");
        r->save(file);
        std::ifstream in(file,std::ios::binary);
        if(!in || s.triangles!=2 || glGetError()!=GL_NO_ERROR)throw std::runtime_error("Invalid device capture");
        return std::string(std::istreambuf_iterator<char>(in),{});
    };
    auto reference=capture(false);
    if(reference.empty() || reference!=capture(true))return 1;
    std::cout<<"GL factory and device capture matched exactly\n";
}

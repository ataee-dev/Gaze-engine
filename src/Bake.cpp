#include "Map.hpp"
#include <iostream>
int main(int argc,char **argv) try {
    if(argc<3 || argc>7)throw std::runtime_error("Usage: gaze-bake scene.gltf output.glm2 [resolution rays bounces area-grid]");
    gaze::BakeSettings s;
    if(argc>3)s.resolution=std::stoul(argv[3]);
    if(argc>4)s.rays=std::stoul(argv[4]);
    if(argc>5)s.bounces=std::stoul(argv[5]);
    if(argc>6)s.areaGrid=std::stoul(argv[6]);
    Map m(argv[1]);
    auto data=gaze::bake(m,s);
    data.save(argv[2]);
    std::cout<<data.pixels.size()<<" HDR texels written\n";
    return 0;
} catch(const std::exception &e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}

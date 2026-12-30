#include "Height.hpp"
#include <fstream>
#include <iostream>

int main(int argc,char **argv)try {
    if(argc!=2)return 2;
    namespace fs=std::filesystem;
    fs::path dir(argv[1]);
    fs::create_directories(dir);
    auto src=fs::path("tests/assets/khronos/TextureTransformTest");
    for(auto &file:fs::directory_iterator(src))
        fs::copy_file(file.path(),dir/file.path().filename(),fs::copy_options::overwrite_existing);
    auto path=dir/"TextureTransformTest.gltf";
    auto profile=path.string()+".render.json";
    std::ofstream(profile)<<R"({"heights":[{"material":0,"file":"Arrow.png","mode":"displaced","scale":0.08,"subdivisions":3}]})";
    auto map=Map(path);
    auto &b=map.batches.at(0);
    if(b.heightMap!=5 || b.heightMode!=HeightMode::Displaced || b.heightScale!=.08f ||
       b.indices.size()!=6*64 || map.batches.at(1).heightMap!=-1)
        throw std::runtime_error("height import");
    std::ofstream(profile)<<R"({"heights":[{"material":0,"file":"Arrow.png","scale":-0.1}]})";
    try {Map invalid(path);}
    catch(const std::runtime_error &) {return 0;}
    throw std::runtime_error("accepted a negative displacement depth");
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

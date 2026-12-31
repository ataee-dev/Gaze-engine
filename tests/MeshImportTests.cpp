#include "GeometryLOD.hpp"
#include "MeshImport.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace glm;
namespace fs=std::filesystem;
namespace {
void require(bool ok,const char *label) {if(!ok)throw std::runtime_error(label);}
void orthogonal(const Vertex &v) {
    auto t=vec3(v.tangent);
    require(std::abs(length(v.n)-1)<1.e-5f && std::abs(length(t)-1)<1.e-5f &&
            std::abs(dot(v.n,t))<1.e-5f && std::abs(v.tangent.w)==1,"invalid tangent frame");
}
int loads(const std::vector<uint32_t> &index) {
    std::vector<uint32_t> cache;
    int count=0;
    for(auto i:index) {
        auto at=std::find(cache.begin(),cache.end(),i);
        if(at!=cache.end())cache.erase(at);
        else ++count;
        cache.push_back(i);
        if(cache.size()>16)cache.erase(cache.begin());
    }
    return count;
}
Batch grid(int width) {
    Batch b;
    for(int y=0;y<=width;y++)for(int x=0;x<=width;x++)
        b.vertices.push_back({{x,y,0},{0,0,1},{x,y},{1,0,0,1},{x,y,1,1}});
    for(int i=0;i<width*width;i++) {
        int cell=i*37%(width*width);
        uint32_t v=cell+cell/width,a=v+width+1;
        b.indices.insert(b.indices.end(),{v,v+1,a,a,v+1,a+1});
    }
    return b;
}
}
int main(int argc,char **argv)try {
    if(argc!=2)return 2;
    fs::path out(argv[1]);
    fs::create_directories(out);
    auto gltf=out/"corner.gltf";
    auto profile=out/"corner.gltf.render.json";
    std::ofstream(gltf)<<R"({
        "asset":{"version":"2.0"},
        "buffers":[{"uri":"corner.bin","byteLength":60}],
        "bufferViews":[{"buffer":0,"byteLength":48},{"buffer":0,"byteOffset":48,"byteLength":12}],
        "accessors":[{"bufferView":0,"componentType":5126,"count":4,"type":"VEC3","min":[0,0,0],"max":[1,1,1]},
                     {"bufferView":1,"componentType":5123,"count":6,"type":"SCALAR"}],
        "meshes":[{"primitives":[{"attributes":{"POSITION":0},"indices":1}]}],
        "nodes":[{"mesh":0}],"scenes":[{"nodes":[0]}],"scene":0
    })";
    {
        std::ofstream stream(out/"corner.bin",std::ios::binary);
        float coords[]={0,0,0,1,0,0,0,1,0,0,0,1};
        uint16_t indices[]={0,1,2,1,0,3};
        stream.write(reinterpret_cast<char*>(coords),sizeof(coords));
        stream.write(reinterpret_cast<char*>(indices),sizeof(indices));
    }
    std::ofstream(profile)<<"{}";
    auto plain=Map(gltf).batches.at(0);
    require(plain.vertices.size()==6 && plain.vertices[0].n==vec3(0,0,1),"flat glTF default");
    std::ofstream(profile)<<R"({"geometry":{"creaseDegrees":60}})";
    require(Map(gltf).batches[0].vertices.size()==6,"hard edge");
    std::ofstream(profile)<<R"({"geometry":{"creaseDegrees":110}})";
    auto smooth=Map(gltf).batches[0];
    require(smooth.vertices.size()==4 && distance(smooth.vertices[0].n,normalize(vec3(0,1,1)))<1.e-5f,"angle-weighted seam");
    std::ofstream(profile)<<R"({"geometry":{"creaseDegrees":110,"uvUnits":2,"tangents":true,"optimize":true}})";
    auto mapped=Map(gltf).batches[0];
    require(mapped.vertices.size()==6 && mapped.vertices[1].uv==vec2(.5f,0),"UV chart split or scale");
    require(mapped.vertices[0].n==mapped.vertices[4].n,"chart split broke smoothing");
    for(const auto &v:mapped.vertices)orthogonal(v);
    std::ofstream(profile)<<R"({"geometry":{"creaseDegrees":200}})";
    bool rejected=false;
    try{Map bad(gltf);}catch(const std::runtime_error &){rejected=true;}
    require(rejected,"bad crease accepted");
    auto mirror=grid(1);
    mirror.vertices[3].uv={0,0};
    auto map=gaze::prepareMesh(mirror,{0,0,true,false},true,true,false);
    require(map.size()==6,"mirrored islands share tangents");
    for(const auto &v:mirror.vertices)orthogonal(v);
    require(mirror.vertices.front().tangent.w==-mirror.vertices.back().tangent.w,"mirror orientation");
    auto singular=grid(1);
    for(auto &v:singular.vertices)v.uv={0,0};
    gaze::prepareMesh(singular,{0,0,true,false},true,true,false);
    for(const auto &v:singular.vertices)orthogonal(v);
    auto before=grid(32),b=before;
    auto ids=gaze::prepareMesh(b,{145,1,true,true},true,true,true);
    int cold=loads(before.indices),packed=loads(b.indices);
    require(packed<cold*9/10,"post-transform cache");
    auto faces=[](const Batch &batch,const std::vector<uint32_t> &map) {
        std::vector<std::array<uint32_t,3>> result;
        for(size_t i=0;i<batch.indices.size();i+=3) {
            std::array<uint32_t,3> face{};
            for(int j=0;j<3;j++)face[j]=map.empty()?batch.indices[i+j]:map.at(batch.indices[i+j]);
            result.push_back(face);
        }
        std::sort(result.begin(),result.end());
        return result;
    };
    require(faces(b,ids)==faces(before,{}),"triangle membership or winding");
    for(size_t i=0;i<b.vertices.size();i++) {
        auto &v=b.vertices[i],&old=before.vertices[ids.at(i)];
        require(v.p==old.p && v.n==old.n && v.uv==old.uv && v.tangent==old.tangent && v.color==old.color,"authored attributes");
    }
    b=before;b.alphaMode=gaze::AlphaMode::Blend;
    ids=gaze::prepareMesh(b,{0,0,false,true},true,true,true);
    for(size_t i=0;i<b.indices.size();i++)require(ids[b.indices[i]]==before.indices[i],"blend order");
    auto reduced=before;
    reduced.center={16,16,0};
    reduced.radius=length(reduced.center);
    gaze::generateLevels(reduced,5);
    require(!reduced.levels.empty() && reduced.indices==before.indices,"non-destructive LOD");
    auto previous=before.indices.size();
    float error=0;
    for(const auto &level:reduced.levels) {
        require(level.indices.size()<previous && level.error>error,"LOD order");
        previous=level.indices.size();error=level.error;
        std::vector<bool> used(before.vertices.size(),false);
        for(size_t i=0;i<level.indices.size();i+=3) {
            vec3 p[3];
            for(int j=0;j<3;j++) {
                auto k=level.indices.at(i+j);
                p[j]=before.vertices.at(k).p;
                used.at(k)=true;
            }
            require(cross(p[1]-p[0],p[2]-p[0]).z>0,"collapsed or inverted triangle");
        }
        for(size_t i=0;i<used.size();i++) {
            auto pos=before.vertices[i].p;
            if(pos.x==0 || pos.x==32 || pos.y==0 || pos.y==32)
                require(used[i],"unlocked outer edge");
        }
    }
    auto again=reduced;
    gaze::generateLevels(again,5);
    require(again.levels.size()==reduced.levels.size(),"unstable level count");
    for(size_t i=0;i<again.levels.size();i++)
        require(again.levels[i].indices==reduced.levels[i].indices,"unstable simplification");
    gaze::generateLevels(again,0);
    require(again.levels.empty(),"LOD disabled");
    again.alphaMode=gaze::AlphaMode::Blend;
    gaze::generateLevels(again,5);
    require(again.levels.empty(),"LOD changed blend order");
    again.alphaMode=gaze::AlphaMode::Opaque;
    again.indices.back()=UINT32_MAX;
    rejected=false;
    try{gaze::generateLevels(again,3);}catch(const std::out_of_range &){rejected=true;}
    require(rejected,"invalid LOD index");
    std::cout<<"triangle_count,source_vertices,cache16_before,cache16_after\n"
             <<b.indices.size()/3<<','<<before.vertices.size()<<','<<cold<<','<<packed<<'\n';
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

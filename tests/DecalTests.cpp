#include "SceneKit.hpp"
#include "GraphicsJson.hpp"
#include <fstream>
#include <stb_image_write.h>

using namespace lab;
using namespace gaze;
using json=nlohmann::json;
namespace {
void require(bool ok,const char *label) {if(!ok)throw std::runtime_error(label);}
Image patch(std::array<uint8_t,4> solid) {
    Image result;
    std::array<uint8_t,64> grid;
    for(size_t i=0;i<grid.size();i++)grid[i]=solid[i%4];
    stbi_write_png_to_func([](void *ctx,void *data,int n) {
        auto &buf=static_cast<Image *>(ctx)->bytes;
        auto p=static_cast<unsigned char *>(data);buf.insert(buf.end(),p,p+n);
    },&result,4,4,4,grid.data(),0);
    return result;
}
void profileTest(const fs::path &out) {
    auto file=json::parse(std::ifstream("tests/photometry/fixture.gltf"));
    file["images"]=json::array({{{"uri","mark.png"}}});
    const auto bytes=patch({255,61,23,255}).bytes;
    std::ofstream(out/"mark.png",std::ios::binary).write((const char *)bytes.data(),bytes.size());
    std::ofstream(out/"fixture.gltf")<<file;
    json d={{"image",0},{"source",0},{"size",{.8,.5,.21}},{"normal",{0,0,1}},{"center",{1,0,0}},{"opacity",.68}};
    auto load=[&](json mark) {
        std::ofstream(out/"fixture.gltf.render.json")<<json{{"decals",json::array({mark})}};
        return Map(out/"fixture.gltf");
    };
    for(auto clause:std::vector<json>{{{"size",{0,1,1}}},{{"right",{0,0,-1}}},{{"opacity",1.01}},
                    {{"source",5}},{{"image",7}},{{"surface",2}},{{"roughness",-.02}},{{"metallic",2}}}) {
        auto bad=d;bad.update(clause);
        bool fail=false;
        try{load(bad);}catch(const std::exception &){fail=true;}
        require(fail,"accepted malformed decal");
    }
    auto m=load(d);
    require(m.decals.size()==1 && m.decals[0].center==vec3(1,0,0) && m.decals[0].opacity==.68f,"decal import");
    Graphics g;g.decals=false;g.decalDebug=3;
    require(json(g).get<Graphics>()==g && json::object().get<Graphics>().decals,"settings");
}
constexpr int width=321,height=181;
using Pixel=std::array<uint8_t,4>;
Pixel sample(Renderer &r,int x,int y) {
    Pixel p{};
    glGetTextureSubImage(GLuint(r.preview()),0,x,y,0,1,1,1,GL_RGBA,GL_UNSIGNED_BYTE,4,p.data());
    return p;
}
int delta(Pixel a,Pixel b) {
    int diff=0;
    for(int k=0;k<3;k++)diff=std::max(diff,std::abs(a[k]-int(b[k])));
    return diff;
}
}
int main(int argc,char **argv)try {
    if(argc!=2)return 2;
    fs::path out(argv[1]);fs::create_directories(out);
    profileTest(out);
    Display display;display.start(width,height,true);
    auto c=camera({0,0,3},{0,0,0},39);
    c.graphics.antialias=1;c.graphics.clouds=0;
    Map m;
    m.lighting.atmosphere=false;
    const vec3 base(.34,.21,.08);
    auto &wall=material(m,base,.86f);
    quad(wall,{0,0,0},{6,0,0},{0,4,0});
    m.images={patch({255,0,0,255}),patch({0,0,255,255}),patch({128,128,255,255}),patch({0,255,0,255})};
    Decal d;
    d.normal={0,0,1};d.size={1.6f,1.3f,.04f};d.opacity=.5f;d.image=0;
    d.surface=2;d.roughness=.36f;d.metallic=.6f;
    m.decals.push_back(d);
    d.image=1;d.opacity=.25f;d.roughness=.2f;d.metallic=.1f;
    m.decals.push_back(d);
    d.opacity=1;d.image=3;d.surface=-1;
    d.source=10;m.decals.push_back(d);
    d.source=-1;d.normal.z=-1;m.decals.push_back(d);
    d.normal.z=1;d.center.z=.3f;m.decals.push_back(d);
    d.center={2.2f,0,0};m.decals.push_back(d);
    auto r=createOpenGL(m,{false,true,2});
    std::ofstream log(out/"check.csv");log<<"case,red,green,blue,count,bytes\n";
    auto capture=[&](const char *name,int expected) {
        auto result=r->draw(c,width,height,0);
        require(result.decalCount==expected && glGetError()==GL_NO_ERROR,"decal activation");
        r->save(out/(std::string(name)+".png"));
        auto p=sample(*r,width/2,height/2);
        log<<name<<','<<int(p[0])<<','<<int(p[1])<<','<<int(p[2])<<','<<result.decalCount<<','<<result.decalBytes<<std::endl;
        return p;
    };
    c.graphics.decals=false;
    Pixel off=capture("plain",0),border=sample(*r,60,90);
    c.graphics.decals=true;
    Pixel on=capture("projected",6);
    require(delta(off,on)>8 && sample(*r,60,90)==border,"decal bounds");
    c.graphics.decalDebug=1;
    capture("coverage",6);
    c.graphics.decalDebug=0;
    c.graphics.quality=0;
    capture("low",0);
    c.graphics.quality=2;c.graphics.decals=false;
    require(capture("repeat",0)==off,"stale material");
    m.decals.clear();
    wall.tint=mix(mix(base,vec3(1,0,0),.5f),vec3(0,0,1),.25f);
    wall.roughness=sqrt(mix(mix(.86f*.86f,.36f*.36f,.5f),.2f*.2f,.25f));
    wall.metallic=mix(mix(0.f,.6f,.5f),.1f,.25f);
    r=createOpenGL(m,{false,true,2});
    auto reference=capture("analytical",0);
    require(delta(reference,on)<=1,"wrong order, projection, receiver, colour or material blend");
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

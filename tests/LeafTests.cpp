#include "SceneKit.hpp"
#include "GraphicsJson.hpp"
#include "MaskMips.hpp"
#include <fstream>
#include <stb_image_write.h>

using namespace lab;
using json=nlohmann::json;
namespace {
constexpr int w=480,h=270;
constexpr float gain=1.35f,tip=1.5f,bend=.115f,t=2.19f;
using Frame=std::vector<uint8_t>;
void require(bool ok,const char *label) {if(!ok)throw std::runtime_error(label);}
void maskTest(fs::path dir) {
    constexpr int width=127,height=63;
    std::vector<uint8_t> pixels(4*width*height);
    for(int y=0;y<height;y++)for(int x=0;x<width;x++) {
        auto p=&pixels[(y*width+x)*4];
        bool leaf=x<70+(y%3) && ((x+y)%5)!=0;
        p[0]=leaf?0:255;p[1]=leaf?192:0;p[3]=leaf?255:0;
    }
    int levels=0;
    double target=0;
    std::ofstream log(dir/"mips.csv");
    log<<"level,width,height,coverage\n";
    gaze::maskMips(pixels.data(),width,height,.5f,[&](int level,int w,int h,const uint8_t *p) {
        require(level==levels++ && w==std::max(1,width>>level) && h==std::max(1,height>>level),"odd mask chain");
        int seen=0;
        for(int i=0;i<w*h;i++,p+=4) {
            if(p[3])require(!p[0] && p[1]==192,"transparent red leaked into leaf");
            seen+=p[3]>=128;
        }
        double coverage=double(seen)/(w*h);
        if(!level)target=coverage;
        log<<level<<','<<w<<','<<h<<','<<coverage<<'\n';
        if(w>=15)require(std::abs(coverage-target)<.05,"lost coverage");
    });
    require(levels==7,"missing last mip");
}
void importTest(fs::path dir) {
    auto input=dir/"leaf.gltf";
    auto file=json::parse(std::ifstream("tests/photometry/fixture.gltf"));
    file["meshes"][0]["primitives"][0]["material"]=0;
    file["materials"]=json::array({{{"pbrMetallicRoughness",{{"metallicFactor",0}}}}});
    std::ofstream(input)<<file;
    json tissue={{"material",0},{"height",tip},{"bend",bend},{"scatter",.7f},
                 {"thickness",.0003f},{"extinction",{3800,1200,4590}}};
    auto load=[&](json items) {
        std::ofstream(input.string()+".render.json")<<json{{"foliage",items}};
        return Map(input);
    };
    auto m=load(json::array({tissue}));
    auto &b=m.batches.at(0);
    require(b.foliage.height==tip && b.foliage.bend==bend && b.subsurface==.7f &&
            b.thickness==.0003f && b.extinction.y==1200 && b.faces==gaze::Faces::Both,"leaf import");
    for(auto invalid:{json::array({tissue,tissue}),json::array({{{"material",0},{"height",1},{"bend",.2}}}),
                      json::array({{{"material",1},{"height",1}}}),json::array({{{"material",0},{"height",1},{"scatter",.8}}})}) {
        bool rejected=false;
        try{load(invalid);}catch(const std::exception &){rejected=true;}
        require(rejected,"invalid profile");
    }
    load(json::array({tissue}));
    Graphics g;g.vegetation=false;
    require(!json(g).get<Graphics>().vegetation && json::object().get<Graphics>().vegetation,"vegetation toggle");
}
// Independent root-at-origin evaluation. Use finite differences for the shear.
vec3 offset(float y) {
    double u=std::clamp(double(y)/tip,0.,1.);
    double along=-.66*sin(1.91*t)+.11*sin(7.*u-5.31*t),across=.23*cos(3.17*t);
    return vec3(.8*along-.6*across,0.,.6*along+.8*across)*float(u*u*tip*bend*gain);
}
Map panel(bool bake,bool reverse,bool hole) {
    Map m;
    m.lighting.sun=1;m.lighting.ambient=.1f;m.lighting.atmosphere=false;
    gaze::Light light;light.type=gaze::LightType::Spot;light.outer=.71f;light.inner=.3f;
    light.position={0,1.3f,-2};light.direction=normalize(vec3(.1,-.28,1));
    light.range=7;light.intensity=18;
    m.lighting.lights.push_back(light);
    auto &floor=material(m,vec3(.35f));
    quad(floor,{0,0,0},{9,0,0},{0,0,-9});
    auto &leaf=material(m,{.29f,.54f,.08f});
    leaf.foliage={tip,bake?0.f:bend};
    leaf.faces=gaze::Faces::Both;
    leaf.thickness=.0003f;leaf.extinction={2200,640,4200};leaf.subsurface=.77f;
    leaf.alphaMode=gaze::AlphaMode::Mask;leaf.cutoff=.5f;leaf.color=0;
    std::vector<uint8_t> pixels(64*64*4,255);
    for(int y=0;y<64;y++)for(int x=0;x<64;x++)
        if(hole && (x-32)*(x-32)+(y-40)*(y-40)<11*11)pixels[4*(64*y+x)+3]=0;
    m.images.emplace_back();
    stbi_write_png_to_func([](void *ctx,void *data,int n) {
        auto &buf=static_cast<Image *>(ctx)->bytes;
        auto p=static_cast<unsigned char *>(data);buf.insert(buf.end(),p,p+n);
    },&m.images.front(),64,64,4,pixels.data(),0);
    for(int j=0;j<=16;j++)for(int i=0;i<2;i++) {
        float v=float(j)/16,y=tip*v;
        vec3 p{.65f*(i-.5f),y,0},n{0,0,reverse?-1.f:1.f};
        if(bake) {
            p+=offset(y);
            auto slope=j==16?vec3(0):(offset(y+.0003f)-offset(y-.0003f))/.0006f;
            n=normalize(n-vec3(0,dot(n,slope),0));
        }
        auto k=uint32_t(leaf.vertices.size());
        leaf.vertices.push_back({p,n,{i,v}});
        if(j && i)leaf.indices.insert(leaf.indices.end(),{k-3,k-2,k,k-3,k,k-1});
    }
    if(reverse)std::reverse(leaf.indices.begin(),leaf.indices.end());
    return m;
}
int changed(const Frame &a,const Frame &b) {
    int count=0;
    for(size_t i=0;i<a.size();i+=4)for(int j=0;j<3;j++)
        if(std::abs(int(a[i+j])-b[i+j])>3){++count;break;}
    return count;
}
Frame data(const fs::path &file) {
    std::ifstream stream(file,std::ios::binary);
    return {std::istreambuf_iterator<char>(stream),{}};
}
}
int main(int argc,char **argv)try {
    if(argc!=2)return 2;
    fs::path out(argv[1]);fs::create_directories(out);
    maskTest(out);
    importTest(out);
    Display display;display.start(w,h,true);
    auto camera=lab::camera({1.62,1.35,3.8},{.26,.68,0},34);
    camera.graphics.sunFilter=2;camera.graphics.localShadows=true;
    camera.graphics.clouds=0;camera.graphics.wind=gain;camera.graphics.antialias=1;
    auto render=[&](Renderer &renderer,const char *key,float time) {
        auto stats=renderer.draw(camera,w,h,time);
        require(stats.localTiles==1 && stats.fabric,"masked spot caster");
        if(std::string(key)=="moved")require(stats.shadowUpdates==4,"stale sun cache");
        renderer.save(out/(std::string(key)+".png"));
        if(!camera.graphics.temporalDebug)renderer.saveLocalShadows(out/key);
        Frame pixels(4*w*h);
        glGetTextureImage(GLuint(renderer.preview()),0,GL_RGBA,GL_UNSIGNED_BYTE,GLsizei(pixels.size()),pixels.data());
        return pixels;
    };
    auto make=[&](bool baked,bool reversed=false,bool mask=true) {
        return createOpenGL(panel(baked,reversed,mask),{false,true,2});
    };
    auto dynamic=make(false);
    camera.graphics.vegetation=false;
    auto off=render(*dynamic,"off",t);
    camera.graphics.vegetation=true;camera.graphics.wind=0;
    auto still=render(*dynamic,"still",t);
    camera.graphics.wind=gain;
    render(*dynamic,"start",0);
    auto moved=render(*dynamic,"moved",t);
    auto rigid=make(true);
    auto reference=render(*rigid,"baked",t);
    auto flipped=render(*make(true,true),"reversed",t);
    auto solid=render(*make(true,false,false),"solid",t);
    camera.graphics.antialias=4;camera.graphics.temporalDebug=1;
    render(*dynamic,"prior",t-.18f);
    auto motion=render(*dynamic,"velocity",t);
    auto hold=render(*dynamic,"held",t);
    render(*rigid,"baked-prior",t-.18f);
    auto fixed=render(*rigid,"fixed",t);
    std::ofstream(out/"leaf.csv")<<"scatter,wind,shadow_pose_error,reversed_error,mask,velocity,stationary_error\n"
        <<changed(off,still)<<','<<changed(still,moved)<<','<<changed(moved,reference)<<','
        <<changed(reference,flipped)<<','<<changed(solid,reference)<<','<<changed(motion,hold)<<','<<changed(hold,fixed)<<'\n';
    require(changed(off,still)>1000 && changed(still,moved)>1000,"missing backlight or wind");
    require(changed(moved,reference)<80 && changed(reference,flipped)<80,"surface or caster mismatch");
    require(changed(solid,reference)>100 && changed(motion,hold)>500 && changed(hold,fixed)<80,"coverage or velocity");
    auto atlas=data(out/"moved/atlas.png");
    require(!atlas.empty() && atlas==data(out/"baked/atlas.png") &&
            atlas!=data(out/"solid/atlas.png") && atlas!=data(out/"still/atlas.png"),"masked local shadow");
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

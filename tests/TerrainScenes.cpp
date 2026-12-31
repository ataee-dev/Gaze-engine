#include "SceneKit.hpp"
#include <fstream>
#include <iomanip>
#include <sstream>
#include <random>
#include <stb_image.h>
#include <stb_image_write.h>
#ifndef GAZE_BASELINE
#include "Terrain.hpp"
#endif
using namespace lab;
namespace {
constexpr unsigned n=512;
constexpr float step=.1875f;
constexpr vec2 start(-48,-65);
void require(bool ok,const char *label) {if(!ok)throw std::runtime_error(label);}
float rand2(int x,int y) {
    uint32_t a=uint32_t(x)*73856093u ^ uint32_t(y)*19349663u;
    a^=a>>16;a*=0x7feb352du;a^=a>>15;
    return float(a&65535)/32767.5f-1;
}
float field(vec2 p) {
    ivec2 i=floor(p);
    auto f=smoothstep(vec2(0),vec2(1),fract(p));
    return mix(mix(rand2(i.x,i.y),rand2(i.x+1,i.y),f.x),
               mix(rand2(i.x,i.y+1),rand2(i.x+1,i.y+1),f.x),f.y);
}
float spine(float z){return 1.65f*std::sin(z*.142f)+3.6f*std::sin(.083f*z);}
vec2 coord(unsigned x,unsigned z){return start+step*vec2(x,z);}
struct Sample {float height;vec4 weights;};
Sample sample(vec2 p) {
    float x=p.x-spine(p.y);
    float d=std::abs(x);
    float shoulder=smoothstep(2.2f,3.8f,d);
    float grain=field(p*2.9f),broad=field(p*.186f),moss=field(p*.48f);
    float h=1.6f-.017f*p.y+.155f*std::sin(.265f*p.y)-.016f*d;
    float slope=std::max(0.f,d-3.1f);
    float ledge=smoothstep(3.f,8.35f,d+1.38f*broad+.74f*moss);
    float ridge=smoothstep(6.f,27.f,d);
    float rough=.64f*field(p*.65f)+.28f*field(p*1.73f)+.08f*grain;
    float wall=(x>0?1.f:.38f)*ledge*(2.73f+1.8f*broad+.71f*rough);
    h+=slope*(.13f+.21f*ridge)+wall+ridge*(4.f+3.3f*field(p*.089f)+rough*.77f);
    h+=shoulder*(.085f*rough+.037f*grain+.31f*broad+.103f*moss);
    float rock=smoothstep(.03f,1.f,ledge+.45f*broad+.19f*grain+.26f*moss);
    float grass=(1-rock)*smoothstep(2.61f,4.23f,d+.56f*broad+.67f*moss+.34f*grain);
    float road=1-smoothstep(2.12f,2.88f,d+.07f*grain+.07f*moss);
    return {h,{road,(1-road)*std::max(0.f,1-rock-grass),grass*(1-road),rock*(1-road)}};
}
#ifndef GAZE_BASELINE
void pack(Image &img,bool normal,vec3 tint) {
    int w,h,c;
    auto data=stbi_load_from_memory(img.bytes.data(),int(img.bytes.size()),&w,&h,&c,4);
    require(data!=nullptr,"decode terrain layer");
    for(int i=0;i<w*h;i++) {
        auto *p=data+4*i;
        // The source scans lack a depth channel. Use a documented luminance
        // proxy for the blend only. The mesh itself samples the heightfield.
        if(!normal) {
            p[3]=uint8_t(std::clamp((.26f*p[0]+.66f*p[1]+.08f*p[2]-55)*1.6f,0.f,255.f));
            for(int j=0;j<3;j++)p[j]=uint8_t(std::min(255.f,p[j]*tint[j]));
        } else p[3]=255;
    }
    img.bytes.clear();
    auto write=[](void *ctx,void *src,int size) {
        auto &v=static_cast<Image*>(ctx)->bytes;
        auto p=static_cast<unsigned char*>(src);
        v.insert(v.end(),p,p+size);
    };
    int ok=stbi_write_png_to_func(write,&img,w,h,4,data,w*4);
    stbi_image_free(data);
    require(ok,"encode terrain layer");
}
#endif
Map pass(const fs::path &asset) {
    Map m(asset);
    std::erase_if(m.batches,[](const Batch &b){return b.source<11 || b.source>13;});
    require(m.batches.size()==3 && m.images.size()==15,"Vesper revision");
    std::mt19937 rng(1735);
    auto random=[&](){return float(rng()%65536)/65536;};
    for(auto &b:m.batches) {
        b.transforms.clear();
        vec3 lo(1.e20f),hi(-1.e20f);
        for(auto &v:b.vertices){lo=min(v.p,lo);hi=max(v.p,hi);}
        float width=std::max(hi.x-lo.x,hi.z-lo.z);
        for(int i=0;i<158;i++) {
            float z=12.f-69.f*random();
            float x=spine(z)+(i%3?1:-1)*(2.85f+std::pow(random(),1.7f)*9.4f);
            float size=(.16f+std::pow(random(),2.4f)*1.32f)/width;
            float y=sample({x,z}).height;
            auto p=translate(mat4(1),vec3(x,y,z))*rotate(mat4(1),random()*6.28f,vec3(0,1,0));
            vec3 anchor{(lo.x+hi.x)*.5f,lo.y+.43f*(hi.y-lo.y),(lo.z+hi.z)*.5f};
            b.transforms.push_back(scale(p,vec3(size))*translate(mat4(1),-anchor));
        }
    }
    auto &base=material(m,vec3(.69f),.8f);
    base.color=0;base.normal=1;
#ifdef GAZE_BASELINE
    base.name="Asphalt";
#else
    m.outdoor=true;
    base.response=Response::Road;
#endif
    // Static coarse control uses the same survey, sampled every 1.5 m.
    for(unsigned z=0;z<=n;z+=8)for(unsigned x=0;x<=n;x+=8) {
        auto p=coord(x,z);
        float y=sample(p).height;
        auto normal=normalize(vec3(sample(p-vec2(.5f,0)).height-sample(p+vec2(.5f,0)).height,
                                   1,sample(p-vec2(0,.5f)).height-sample(p+vec2(0,.5f)).height));
        uint32_t idx=uint32_t(base.vertices.size()),s=n/8+1;
        base.vertices.push_back({{p.x,y,p.y},normal,{p.x-spine(p.y),-p.y}});
        if(x && z)base.indices.insert(base.indices.end(),{idx-s-1,idx-1,idx,idx-s-1,idx,idx-s});
    }
    // Match the static importer with four opaque primitives. Each face
    // picks a single material at its centroid, with planar coordinates.
    auto flat=std::move(base);
    m.batches.pop_back();
    constexpr int image[]={0,4,6,8};
    constexpr float period[]={3.5f,2.14f,2.27f,5.2f};
    const vec3 tint[]={vec3(.52f),vec3(.83f,.72f,.61f),vec3(.51f,.89f,.38f),vec3(.71f,.72f,.75f)};
    auto offset=m.batches.size();
    for(int i=0;i<4;i++) {
        auto &layer=material(m,tint[i],.8f);
        layer.vertices=flat.vertices;
        layer.color=image[i];layer.normal=image[i]+1;
        if(!i) {
#ifdef GAZE_BASELINE
            layer.name=flat.name;
#else
            layer.response=Response::Road;
#endif
        } else for(auto &v:layer.vertices)v.uv=vec2(v.p.x,-v.p.z)/period[i];
    }
    for(size_t i=0;i<flat.indices.size();i+=3) {
        vec3 p(0);
        for(int j=0;j<3;j++)p+=flat.vertices[flat.indices[i+j]].p/3.f;
        auto w=sample({p.x,p.z}).weights;
        int layer=0;
        for(int j=1;j<4;j++)if(w[j]>w[layer])layer=j;
        auto &dest=m.batches[offset+layer].indices;
        dest.insert(dest.end(),flat.indices.begin()+i,flat.indices.begin()+i+3);
    }
    return m;
}
#ifndef GAZE_BASELINE
void upgrade(Map &m) {
    m.batches.resize(m.batches.size()-4);
    std::array<gaze::GroundLayer,4> layers={{{0,1,3.5f,.77f},{4,5,2.14f,.88f},{6,7,2.27f,.85f},{8,9,5.2f,.74f}}};
    vec3 tint[]={vec3(.72f),vec3(.92f,.86f,.79f),vec3(.74f,.945f,.65f),vec3(.85f,.86f,.88f)};
    for(int j=0;j<4;j++)pack(m.images[layers[j].color],false,tint[j]);
    std::vector<gaze::GroundPoint> grid;
    for(unsigned z=0;z<=n;z++)for(unsigned x=0;x<=n;x++) {
        auto s=sample(coord(x,z));
        grid.push_back({s.height,s.weights});
    }
    // Select a real embedded vertex per prop and preserve its supporting
    // cell through all camera LODs. A second vertex must stand above ground.
    gaze::Terrain survey(start,n,step,grid,layers);
    std::vector<vec2> contacts;
    for(auto &rock:m.batches)for(auto &model:rock.transforms) {
        float low=1.e10f,high=-1.e10f;
        vec2 contact{};
        for(const auto &v:rock.vertices) {
            vec3 p=model*vec4(v.p,1);
            float d=p.y-survey.elevation({p.x,p.z});
            if(d<low) {low=d;contact={p.x,p.z};}
            high=std::max(high,d);
        }
        require(high-low>.001f,"degenerate prop");
        float adjust=-mix(low,high,.72f);
        model[3].y+=adjust;
        require(low+adjust<0 && high+adjust>0,"rock contact");
        contacts.push_back(contact);
    }
    require(contacts.size()==474,"rock count");
    std::cout<<contacts.size()<<" rock contacts protected"<<std::endl;
    auto field=std::make_shared<gaze::Terrain>(start,n,step,std::move(grid),layers,contacts);
    m.batches.push_back(gaze::ground(field,0));
}
#endif
}
int main(int argc,char **argv)try {
    if(argc!=5 && argc!=6)return 2;
    float detail=argc==6?std::stof(argv[5]):80.f;
    require(detail>=6 && detail<=128,"refinement range must be between 6 and 128");
    fs::path out(argv[1]);
    int w=std::stoi(argv[2]),h=std::stoi(argv[3]);
    fs::create_directories(out);
    auto m=pass(argv[4]);
    Display d;d.start(w,h,true);
    auto renderer=createOpenGL(m,{false,true,2});
    std::ofstream log(out/"terrain.csv");
    log<<"case,terrain_triangles,morphing,bytes,visible_triangles,wall_ms\n";
    auto capture=[&](std::string key,Camera c,float range=-1,bool tri=true,bool blend=true,int debug=0) {
        if(range<0)range=detail;
        c.sky.hour=14.1f;c.grade.exposure=-.72f;
        Atmosphere weather;weather.car=c.eye;weather.sun=sunAt(c.sky.hour);
        renderer->atmosphere(weather);
#ifndef GAZE_BASELINE
        c.graphics.terrainRange=range;c.graphics.terrainTriplanar=tri;c.graphics.terrainHeights=blend;
        c.graphics.terrainDebug=debug;c.graphics.antialias=1;
        c.graphics.sunFilter=2;c.graphics.sunNormalBias=.85f;
#endif
        auto start=std::chrono::steady_clock::now();
        auto stats=renderer->draw(c,w,h,0);
        glFinish();
        double elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        size_t terrain=0,morph=0,bytes=0;
#ifndef GAZE_BASELINE
        terrain=stats.terrainTriangles;morph=stats.terrainMorphs;bytes=stats.terrainUpload;
        if(m.batches.back().terrain) {
            require(terrain>0 && stats.terrainLayers,"inactive terrain");
            if(key=="near-repeat")require(bytes==0,"static terrain re-upload");
            require(stats.triangles>terrain+4000,"no visible rock geometry");
            require(range?(terrain<2*n*n && morph>0):terrain==2*n*n,"terrain refinement");
        }
#endif
        require(glGetError()==GL_NO_ERROR,"terrain OpenGL error");
        log<<key<<','<<terrain<<','<<morph<<','<<bytes<<','<<stats.triangles<<','<<elapsed<<std::endl;
        renderer->save(out/(key+".png"));
    };
    auto near=camera({4.74f,2.69f,7.23f},{3.74f,1.67f,2.4f},52);
    auto far=camera({-7.03f,9.33f,15.92f},{.3f,3.2f,-1.05f},54);
#ifdef GAZE_BASELINE
    capture("near-original",near);capture("far-original",far);
#else
    capture("near-off",near);capture("far-off",far);
    renderer.reset();
    upgrade(m);renderer=createOpenGL(m,{false,true,2});
    capture("near-on",near);
    capture("near-repeat",near);
    capture("near-full",near,0);
    capture("weights",near,detail,true,true,1);
    capture("normals",near,detail,true,true,2);
    capture("planar",near,detail,false);
    capture("linear",near,detail,true,false);
    capture("far-on",far);
    capture("far-full",far,0);
    if(w<640) {
        // Compile and run the non-driving fragment path with coat texture
        // slots live on another material in the same scene.
        renderer.reset();
        m.outdoor=false;
        m.batches.front().coat=.5f;
        renderer=createOpenGL(m,{false,true,2,false,true});
        capture("standard",near);
    }
    if(w==640) {
        for(auto dir:{"route","dense"})fs::create_directories(out/dir);
        for(int i=0;i<=20;i++) {
            float t=smoothstep(0.f,1.f,i/20.f);
            auto view=camera(mix(near.eye,far.eye,t),mix(near.target,far.target,t),mix(52.f,54.f,t));
            std::ostringstream key;
            key<<"/f"<<std::setw(3)<<std::setfill('0')<<i;
            capture("route"+key.str(),view);
            capture("dense"+key.str(),view,0);
        }
    }
#endif
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

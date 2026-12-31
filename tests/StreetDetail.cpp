#include "Tyre.hpp"
#include "SceneKit.hpp"
#include <fstream>
#include <random>
#ifndef GAZE_BASELINE
#include "GeometryLOD.hpp"
#include "MeshImport.hpp"
#endif
using namespace lab;
namespace {
mat4 pose(vec3 p,float yaw=0,vec3 size=vec3(1)) {
    return scale(rotate(translate(mat4(1),p),yaw,vec3(0,1,0)),size);
}
void surface(Map &map,Batch &b,const fs::path &asset) {
    auto add=[&](const char *name) {
        std::ifstream stream(asset/name,std::ios::binary);
        if(!stream)throw std::runtime_error("Missing surface scan "+asset.string());
        map.images.push_back({{std::istreambuf_iterator<char>(stream),{}}});
        return int(map.images.size()-1);
    };
    b.color=add("Diffuse.jpg");b.normal=add("nor_gl.jpg");
    b.occlusion=b.mr=add("arm.jpg");
}
void props(Map &map,const fs::path &asset,const std::vector<mat4> &poses) {
    Map source(asset);
    int base=int(map.images.size());
    for(auto &image:source.images)map.images.push_back(std::move(image));
    for(auto &b:source.batches) {
        for(auto *i:{&b.color,&b.mr,&b.normal,&b.occlusion,&b.emission})if(*i>=0)*i+=base;
        b.source=int(map.batches.size());
#ifndef GAZE_BASELINE
        b.materialId=-1;
#endif
        b.transforms=poses;
        map.batches.push_back(std::move(b));
    }
}
void pavement(Batch &b,vec3 center,vec3 size,float bevel) {
    // Chamfer the top rim and vertical corners. Interpolate continuous planar
    // coordinates across the top and the short chamfer strips.
    vec2 h(size.x*.5f,size.z*.5f);
    const vec2 loop[]={{-1,-1},{-1,1},{1,1},{1,-1}};
    vec2 edge[8];
    for(int i=0;i<4;i++) {
        vec2 p=loop[i]*h;
        edge[i*2]=p+normalize(loop[(i+3)%4]-loop[i])*bevel;
        edge[i*2+1]=p+normalize(loop[(i+1)%4]-loop[i])*bevel;
    }
    auto point=[&](int i,int level) {
        vec2 u=edge[i%8];
        if(level==2)u-=sign(u)*bevel;
        return center+vec3(u.x,level==0?-size.y*.5f:size.y*.5f-(level==1?bevel:0),u.y);
    };
    auto vertex=[&](vec3 p,vec3 n) {
        b.vertices.push_back({p,n,{p.x*.57f,-p.z*.57f}});
    };
    for(int i=0;i<8;i++) {
        uint32_t first=uint32_t(b.vertices.size());
        for(int level=0;level<2;level++) {
            vec3 a=point(i,level),c=point(i+1,level),d=point(i,level+1);
            vec3 n=normalize(cross(d-a,c-a));
            vertex(a,n);vertex(d,n);vertex(point(i+1,level+1),n);vertex(c,n);
            auto k=first+4*level;
            b.indices.insert(b.indices.end(),{k,k+1,k+2,k,k+2,k+3});
        }
        vertex(point(i,2),{0,1,0});
        vertex(point(i+1,2),{0,1,0});
        vertex(center+vec3(0,size.y*.5f,0),{0,1,0});
        b.indices.insert(b.indices.end(),{first+8,first+9,first+10});
    }
}
Map street(fs::path car,const fs::path &assets,bool enhanced) {
    Map m(car);
    // Mesh order is part of the Vesper source asset. Keep the project's
    // original GT geometry, lamps, paint, glazing, brakes and wheels.
    std::erase_if(m.batches,[](const Batch &b){return b.source<15;});
    if(m.batches.size()!=18)throw std::runtime_error("Unexpected Vesper model revision");
    mat4 gt=pose({1.9f,0,-.8f},-.22f);
    for(auto &b:m.batches) {
        int mesh=b.source;
        b.source=int(&b-m.batches.data());
        b.transforms.clear();
        // The first primitive of each wheel is the rubber shell in Vesper.
        if(mesh!=15 && (b.source==8 || b.source==13)) {
            auto shell=tyre(240);
            for(auto &v:shell.vertices) {
                float radius=length(vec2(v.p));
                auto n=vec2(v.p)/radius;
                float r=.259f+(radius-.233f)*(.107f/.170f);
                v.p={1.18f*v.p.z,n.y*r,-n.x*r};
                v.n={0,0,0};
            }
            shell.radius=.42f;
#ifndef GAZE_BASELINE
            if(enhanced)gaze::prepareMesh(shell,{51,.08f,true,true},false,false,false);
            else
#endif
                flat(shell);
            b.vertices=std::move(shell.vertices);
            b.indices=std::move(shell.indices);
            b.center=vec3(0);b.radius=.42f;
            b.tint=vec3(.07f,.074f,.082f);
        }
        if(mesh==15)b.transforms.push_back(gt);
        else for(float z:{-1.39f,1.39f})b.transforms.push_back(gt*pose({mesh==16?-.86f:.86f,.366f,z}));
#ifndef GAZE_BASELINE
        b.inReflectionCapture=false;
#endif
    }
    auto &road=material(m,vec3(.69f),.79f);
    surface(m,road,assets/"asphalt_03");
#ifdef GAZE_BASELINE
    road.name="Asphalt";
#else
    m.outdoor=true;
    road.response=Response::Road;
#endif
    quad(road,{0,0,-28},{10.4f,0,0},{0,0,-88});
    for(auto &v:road.vertices)v.uv={v.p.x,-v.p.z};
    auto &stone=material(m,vec3(.52f,.49f,.455f),.8f);
    surface(m,stone,assets/"brushed_concrete");
    auto concrete=static_cast<Material&>(stone);
    std::mt19937 rng(293u);
    auto noise=[&](){return float(rng()%10000)/10000;};
    for(float side:{-1.f,1.f}) {
        for(int i=0;i<60;i++)
            pavement(stone,{side*5.055f,.054f,6-i*.72f},{.272f,.19f,.714f},.019f);
        for(int row=0;row<5;row++)for(int i=0;i<56;i++) {
            auto begin=stone.vertices.size();
            pavement(stone,{side*(5.45f+.516f*row),.063f+.002f*noise(),6-i*.71f+(row%2)*.355f},
                      {.512f,.166f,.706f},.006f);
            float light=.6f+.45f*noise();
            for(size_t j=begin;j<stone.vertices.size();j++)stone.vertices[j].color=vec4(vec3(light),1);
        }
    }
    auto &wall=material(m,{.56f,.40f,.303f},.69f);
    static_cast<Material&>(wall)=concrete;
    for(int j=0;j<20;j++)for(int i=0;i<57;i++) {
        auto begin=wall.vertices.size();
        vec3 p={7.8f+.018f*noise(),.219f+.158f*j,6-.36f*i+.18f*(j%2)};
        box(wall,p,{.42f,.152f,.356f});
        vec3 tint=mix(vec3(.24f,.225f,.21f),vec3(.95f,.89f,.83f),noise());
        for(size_t k=begin;k<wall.vertices.size();k++) {
            auto &v=wall.vertices[k];
            v.uv=vec2(v.p.z,v.p.y)*.45f;v.color=vec4(tint,1);
        }
    }
    auto &frame=material(m,{.048f,.058f,.064f},.38f,.71f);
    for(float side:{-1.f,1.f})for(int i=0;i<14;i++) {
        float z=5.f-5.8f*i;
        float offset=side*(7.68f+.31f*(i%3));
        for(int j=0;j<=5;j++)box(frame,{offset,7.3f,z-2.85f+1.14f*j},{.29f,14.6f,.078f});
        for(int j=0;j<6;j++) {
            float y=3.4f+j*2.52f;
            box(frame,{offset,y,z},{.53f,.213f,5.79f});
            box(frame,{offset-side*.04f,y+.94f,z},{.25f,.055f,5.79f});
        }
        if(i%2==0)for(int j=0;j<18;j++)
            box(frame,{offset-side*.68f,3.59f+.034f*j,z},{1.45f,.019f,5.23f});
    }
    for(int i=0;i<3;i++) {
        auto &glass=material(m,vec3(.051f,.096f,.121f)*(.65f+i*.32f),.13f,.61f);
        for(float side:{-1.f,1.f})for(int n=0;n<14;n++) {
            float x=side*(7.68f+.31f*(n%3)+.19f);
            for(int j=0;j<7+n%4;j++)for(int k=0;k<5;k++)if((j*11+n*7+k*13)%3==i)
                box(glass,{x,1.83f+(j?2.82f+(j-1)*2.52f:0),5-n*5.8f-2.28f+k*1.14f},
                          {.32f,j?2.51f:3.26f,1.135f});
        }
    }
    auto &trim=material(m,{.14f,.155f,.164f},.35f,.48f);
    for(float s:{-1.f,1.f})for(int i=0;i<14;i++) {
        float z=5-5.8f*i;
        box(trim,{s*(10.7f+.31f*(i%3)),8,z},{5.45f,16,5.84f});
        box(trim,{s*7.58f,1.8f,z+2.87f},{.48f,3.6f,.46f});
        for(int j=0;j<5;j++)box(trim,{s*7.42f,3.32f+j*2.52f,z},{.34f,.09f,5.78f});
    }
    for(int i=0;i<8;i++) {
        float height=13+7*(i%3);
        box(trim,{i*5.6f-21.f,height*.5f,-70.f-(i%3)*3.f},{5.52f,height,5.51f});
        for(int j=0;j<height/2.5f;j++)box(trim,{i*5.6f-21.f,2.5f*j,-70.f-(i%3)*3.f},{5.64f,.19f,5.84f});
    }
    auto &neon=material(m,{.76f,.58f,.33f},.24f);
    neon.emissive={3.23f,1.63f,.73f};
    for(float s:{-1.f,1.f})for(int i=0;i<14;i++) {
        float z=5-5.8f*i;
        if(i%2==0)box(neon,{s*(6.32f+.31f*(i%3)),3.56f,z},{.07f,.05f,5.18f});
        for(int j=0;j<6;j++)for(int k=0;k<5;k++)if(noise()<.137f)
            box(neon,{s*(7.69f+.31f*(i%3)),4.27f+j*2.52f,z-2.28f+k*1.14f},{.16f,1.62f,1.05f});
    }
    auto &steel=material(m,{.113f,.124f,.138f},.31f,.68f);
    surface(m,steel,assets/"metal_plate");
    for(int i=0;i<9;i++) {
        float z=3.7f-4.9f*i;
        box(steel,{4.66f,.001f,z},{.41f,.004f,.76f});
        for(int j=0;j<12;j++)box(steel,{4.66f,.006f,z-.33f+j*.059f},{.397f,.008f,.017f});
        box(steel,{6.35f,.421f,z},{.83f,.57f,2.77f});
    }
    std::vector<mat4> lamps,hedges,barriers;
    for(int j=0;j<7;j++) {
        float z=2.13f-5.8f*j;
        for(float side:{-1.f,1.f})
            lamps.push_back(pose({side*(7.675f+.31f*(j%3)),2.27f,z},-side*1.57f,{1.35f,1.53f,1.52f}));
    }
    for(int i=0;i<9;i++)hedges.push_back(pose({6.35f,.699f,4.93f-i*4.9f},-1.57f,{1.f,1.32f,2.68f}));
    for(int i=0;i<10;i++)barriers.push_back(pose({-4.22f,0,1.3f-i*1.55f},1.57f));
    props(m,assets/"lamp.glb",lamps);
    props(m,assets/"shrub.glb",hedges);
    props(m,assets/"median.glb",barriers);
    return m;
}
}
int main(int argc,char **argv)try {
    if(argc!=6)return 2;
    fs::path out(argv[1]);
    int w=std::stoi(argv[2]),h=std::stoi(argv[3]);
    fs::create_directories(out);
    auto m=street(argv[4],argv[5],false);
    Display display;display.start(w,h,true);
    auto r=createOpenGL(m,{false,true,2});
    std::ofstream log(out/"street.csv");
    log<<"case,instances,triangles,draws,reduced,saved,wall_ms\n";
    auto capture=[&](std::string mode,Camera c,float error) {
        c.sky.hour=14.9f;c.sky.wet=.45f;
        c.grade.exposure=-.52f;c.grade.bloom=.12f;
#ifndef GAZE_BASELINE
        c.graphics.meshError=error;c.graphics.antialias=1;
        c.graphics.contactShadows=true;c.graphics.contactDistance=.36f;
#endif
        auto start=std::chrono::steady_clock::now();
        auto stats=r->draw(c,w,h,0);
        glFinish();
        double elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        size_t reduced=0,saved=0;
#ifndef GAZE_BASELINE
        reduced=stats.reducedInstances;saved=stats.trianglesSaved;
#endif
        log<<mode<<','<<stats.instances<<','<<stats.triangles<<','<<stats.draws<<','<<reduced<<','<<saved<<','<<elapsed<<std::endl;
        if(glGetError()!=GL_NO_ERROR)throw std::runtime_error("Street draw failed");
        r->save(out/(mode+".png"));
    };
    auto c=camera({-1.73f,1.04f,4.58f},{2.07f,.85f,-.89f},35);
    auto close=camera({3.76f,.548f,1.71f},{2.625f,.408f,.764f},36);
#ifdef GAZE_BASELINE
    capture("gt-original",c,0);capture("rim-original",close,0);
#else
    capture("gt-off",c,0);capture("rim-off",close,0);
    m=street(argv[4],argv[5],true);
    for(auto &b:m.batches) {
        gaze::prepareMesh(b,{0,0,true,true},true,true,false);
        gaze::generateLevels(b,5);
    }
    r.reset();
    r=createOpenGL(m,{false,true,2});
    capture("gt-on",c,3);capture("rim-on",close,3);
#endif
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

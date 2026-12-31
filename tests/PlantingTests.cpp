#include "SceneKit.hpp"
#include <fstream>
#include "Planting.hpp"
#include "Terrain.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>
using namespace glm;
using namespace gaze;
namespace {
void require(bool ok,const char *label) {if(!ok)throw std::runtime_error(label);}
void render(char **argv,const std::vector<Plant> &whole,const std::vector<Plant> &tiled,
            std::vector<GroundPoint> grid) {
    fs::path out(argv[1]);
    int w=std::stoi(argv[2]),h=std::stoi(argv[3]);
    fs::create_directories(out);
    Map map("assets/Vesper.glb");
    std::erase_if(map.batches,[](const Batch &b){return b.source<7 || b.source>10;});
    require(map.batches.size()==4,"expected Vesper pine meshes");
    for(auto &b:map.batches)b.transforms={mat4(1)};
    map.outdoor=true;
    std::array<GroundLayer,4> layers={{{0,1,2.7f,.77f},{4,5,2.5f,.83f},{6,7,3.8f,.9f},{8,9,5.2f,.81f}}};
    for(int z=-64;z<=64;z++)for(int x=-64;x<=64;x++) {
        float s=std::abs(x-5*std::sin(.1f*z));
        float road=1-smoothstep(1.55f,2.6f,s);
        float grass=smoothstep(2.f,4.2f,s)*(1-smoothstep(30.f,36.f,float(x)));
        float rock=smoothstep(30.f,36.f,float(x));
        grid[(z+64)*129+x+64].weights={road,std::max(0.f,1-grass-road-rock),grass,rock};
    }
    std::vector<vec2> anchors;
    for(auto &p:whole)anchors.emplace_back(p.foot.x,p.foot.z);
    auto field=std::make_shared<Terrain>(vec2(-64),128,1,std::move(grid),layers,anchors);
    map.batches.push_back(ground(field,0));
    Display display;display.start(w,h,true);
    auto renderer=createOpenGL(map,{false,true,2});
    auto camera=lab::camera({3.61f,3.76f,18.3f},{4.01f,3.28f,4.6f},55);
    camera.grade.exposure=-.52f;
    camera.graphics.antialias=1;
    camera.graphics.sunFilter=2;
    camera.graphics.sunNormalBias=.7f;
    Atmosphere weather;weather.car=camera.eye;weather.sun=sunAt(14.55f);
    renderer->atmosphere(weather);
    std::ofstream log(out/"forest.csv");
    log<<"case,submitted,visible,draws,triangles,wall_ms\n";
    auto capture=[&](const std::string &key,const std::vector<Plant> &plants) {
        std::vector<Placement> list{{0,true,mat4(1),{1,1,1,0},1}};
        visitPlants(plants,[&](const Plant &p) {
            list.push_back(p.place(10));
            list.push_back(p.place(7+int(p.id%3)));
        });
        auto start=std::chrono::steady_clock::now();
        renderer->sync(list);
        auto stats=renderer->draw(camera,w,h,0);
        glFinish();
        double elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        require(glGetError()==GL_NO_ERROR,"forest OpenGL state");
        require(stats.submitted==list.size(),"lost foliage");
        if(!plants.empty())require(stats.instances>100 && stats.instances<stats.submitted,"forest culling");
        log<<key<<','<<stats.submitted<<','<<stats.instances<<','<<stats.draws<<','<<stats.triangles<<','<<elapsed<<std::endl;
        renderer->save(out/(key+".png"));
    };
    capture("bare",{});
    capture("whole",whole);
    capture("tiles",tiled);
    auto bytes=[&](const char *name) {
        std::ifstream f(out/name,std::ios::binary);
        return std::vector<char>(std::istreambuf_iterator<char>(f),{});
    };
    auto full=bytes("whole.png");
    require(!full.empty() && full==bytes("tiles.png") && full!=bytes("bare.png"),"chunk draw difference");
}
}
int main(int argc,char **argv)try {
    if(argc!=1 && argc!=4)return 2;
    std::vector<GroundPoint> grid;
    for(int z=-64;z<=64;z++)for(int x=-64;x<=64;x++) {
        float y=.17f*x+1.6f*std::sin(.15f*z)+2.4f*std::max(x-34,0);
        grid.push_back({y,vec4(1)});
    }
    std::array<GroundLayer,4> layers;
    layers.fill({0,1,2,.75f});
    Terrain field(vec2(-64),128,1,grid,layers);
    auto habitat=[&](vec2 p) {
        float dx=field.elevation(p+vec2(.5f,0))-field.elevation(p-vec2(.5f,0));
        float dz=field.elevation(p+vec2(0,.5f))-field.elevation(p-vec2(0,.5f));
        float distance=std::abs(p.x-5*std::sin(.1f*p.y));
        return Habitat{field.elevation(p),normalize(vec3(-dx,1,-dz)).y,
                       distance<3.25f || any(greaterThan(abs(p),vec2(62)))?0.f:.82f};
    };
    PlantingRule rule{42083,1.58f,.78f,4.8f,13.3f};
    auto full=plantTile(vec2(-62),vec2(62),rule,habitat);
    auto byId=[](auto &v) {std::sort(v.begin(),v.end(),[](auto &a,auto &b){return a.id<b.id;});};
    byId(full);
    require(full.size()>1000,"density");
    std::vector<Plant> tiles;
    for(int z=3;z>=0;--z)for(int x=3;x>=0;--x) {
        vec2 low=vec2(-62)+31.f*vec2(x,z);
        auto chunk=plantTile(low,low+31.f,rule,habitat);
        tiles.insert(tiles.end(),chunk.begin(),chunk.end());
    }
    // Compare sorted records, then submit the actual reverse tile order.
    auto reverseTiles=tiles;
    byId(tiles);
    require(tiles==full,"tile seams, order or identity");
    std::vector<Plant> ordered;
    visitPlants(reverseTiles,[&](const Plant &p){ordered.push_back(p);});
    require(ordered==full && reverseTiles!=full,"canonical draw order");
    ordered.push_back(full.front());
    bool duplicate=false;
    try{visitPlants(ordered,[](const Plant &){});}catch(const std::invalid_argument &){duplicate=true;}
    require(duplicate,"overlapping tiles");
    float closest=1000;
    for(size_t i=0;i<full.size();i++) {
        const auto &tree=full[i];
        vec2 p(tree.foot.x,tree.foot.z);
        auto h=habitat(p);
        require(h.density>0 && h.up>=rule.minUp && h.elevation==tree.foot.y,"road or slope exclusion");
        require(tree.scale>=rule.minScale && tree.scale<=rule.maxScale,"size");
        auto root=tree.place(10),leaves=tree.place(12);
        require(root.id>0 && root.id==leaves.id && root.world==leaves.world &&
                vec3(root.world[3])==tree.foot && root.single && root.source==10,"placement identity");
        for(size_t j=0;j<i;j++) {
            require(tree.id!=full[j].id,"duplicate");
            auto &o=full[j].foot;
            closest=std::min(closest,distance(p,vec2(o.x,o.z)));
        }
    }
    require(closest>=rule.spacing,"spacing violation");
    ++rule.seed;
    auto changed=plantTile(vec2(-62),vec2(62),rule,habitat);
    byId(changed);
    require(changed!=tiles,"seed ignored");
    rule.spacing=0;
    bool rejected=false;
    try{plantTile(vec2(-1),vec2(1),rule,habitat);}catch(const std::invalid_argument &){rejected=true;}
    require(rejected,"invalid spacing");
    if(argc==4)render(argv,full,reverseTiles,grid);
    std::cout<<"stems,tiles,minimum_required,closest_pair,matching_stems\n"<<full.size()<<",16,1.58,"<<closest<<','<<tiles.size()<<'\n';
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

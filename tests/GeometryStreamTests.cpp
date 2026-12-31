#include "ClusterArchive.hpp"
#include "SceneKit.hpp"
#include <fstream>
#include <stdexcept>
using namespace lab;
using namespace gaze;
void require(bool ok,const char *label){if(!ok)throw std::runtime_error(label);}
std::string bytes(fs::path p) {
    std::ifstream f(p,std::ios::binary);
    require(f.good(),"capture missing");
    return {std::istreambuf_iterator<char>(f),{}};
}
int main(int argc,char **argv)try {
    if(argc!=2)return 2;
    fs::path out(argv[1]);fs::create_directories(out);
    auto file=out/"stream.gzc";
    std::vector<ClusterPage> pages;
    for(int k=0;k<8;++k) {
        float x=8.f*k;
        ClusterGeometry base;
        for(vec3 p:{vec3(-1,-1,0),vec3(1,-1,0),vec3(1,1,0),vec3(-1,1,0)})
            base.vertices.push_back({p+vec3(x,0,0),{0,0,1},{},vec4(0),{.5f,.5f,.5f,1}});
        base.indices={0,1,2,2,3,0};
        auto high=base;
        high.vertices.push_back({{x,0,.35f},{0,0,1},{},vec4(0),{1,.05f,.015f,1}});
        high.indices={0,1,4,1,2,4,2,3,4,3,0,4};
        pages.push_back({base,high,.35f});
    }
    writeClusters(file,pages);
    auto map=scene();
    map.batches.push_back(openClusters(file,950,1));
    auto &mesh=map.batches.back();
    auto archive=mesh.clusters;
    mesh.unlit=true;
    require(archive->slots==2,"pool size");
    // Simulate one damaged detail block after loading its valid directory.
    {
        std::fstream f(file,std::ios::binary|std::ios::in|std::ios::out);
        f.seekp(std::streamoff(archive->pages[6].offset));
        f.put(127);
    }
    Display d;d.start(321,181,true);
    Settings options{false,true,1};options.exactGeometryStats=true;
    auto r=createOpenGL(map,options);
    std::ofstream log(out/"check.csv");
    log<<"case,visible,fine,miss,resident,reads,evictions,faults,triangles,delayed\n";
    auto capture=[&](int k,std::string name,bool enabled=true,int quality=1,float distance=3,float error=1) {
        auto c=camera({k*8,0,distance},{k*8,0,0},44);
        c.graphics.streamGeometry=enabled;c.graphics.antialias=1;c.graphics.quality=quality;
        c.graphics.meshError=error;
        auto s=r->draw(c,321,181,0);
        glFinish();
        r->save(out/(name+".png"));
        require(glGetError()==GL_NO_ERROR,"GL error");
        log<<name<<','<<s.geometryVisible<<','<<s.geometryFine<<','<<s.geometryMissing<<','
           <<s.geometryResident<<','<<s.geometryReads<<','<<s.geometryEvictions<<','
           <<s.geometryFaults<<','<<s.triangles<<','<<s.geometryDelayed<<std::endl;
        require(s.geometryReads<=1 && s.geometryResident<=2,"streaming caps");
        return s;
    };
    auto off=capture(0,"off",false);
    auto first=capture(0,"cold");
    auto next=capture(0,"resolved");
    require(off.triangles==16 && first.geometryVisible==1 && first.geometryMissing==1 &&
        first.triangles==2 && next.geometryFine==1 && next.triangles==4,"culling and selection");
    require(bytes(out/"off.png")==bytes(out/"cold.png") &&
        bytes(out/"off.png")!=bytes(out/"resolved.png"),"coarse and fine frames");
    require(capture(1,"move").geometryMissing==1 && capture(1,"load").geometryReads==1,"prefetch");
    require(!capture(0,"hit").geometryReads,"resident hit");
    capture(2,"turn");
    require(capture(2,"replace").geometryEvictions==1,"replacement");
    require(capture(1,"miss").geometryMissing==1,"least recent eviction");
    capture(6,"damaged");
    auto bad=capture(6,"safe");
    require(bad.geometryFaults==1 && bad.geometryFine==0 && bad.triangles==2,"failed page fallback");
    capture(7,"after");
    require(capture(7,"valid").geometryFine==1,"recover independent page");
    auto far=capture(0,"far",true,1,95,8);
    require(far.geometryFine==0 && far.geometryMissing==0 && far.geometryVisible==8,"far error");
    require(capture(0,"low",true,0).triangles==16,"low fallback");
    // An ordinary draw with the very same detailed geometry must match.
    r.reset();
    mesh.clusters.reset();
    mesh.vertices=pages[0].detail.vertices;
    mesh.indices=pages[0].detail.indices;
    r=createOpenGL(map,options);
    capture(0,"direct");
    require(bytes(out/"direct.png")==bytes(out/"resolved.png"),"direct vs indirect");
    r.reset();
    mesh=openClusters(file,950,1);
    mesh.unlit=true;
    options.exactGeometryStats=false;
    r=createOpenGL(map,options);
    capture(0,"async-start");
    require(capture(0,"async-load").geometryDelayed,"delayed stats");
    auto hit=capture(0,"async-hit");
    require(hit.geometryFine==1 && !hit.geometryReads &&
            bytes(out/"async-hit.png")==bytes(out/"direct.png"),"delayed feedback");
    std::cout<<"Selection, delayed feedback, indirect parity, LRU and safe fallback passed\n";
    return 0;
} catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}

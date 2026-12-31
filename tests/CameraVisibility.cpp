#include "SceneKit.hpp"
#include "ClusterArchive.hpp"
#include <fstream>
using namespace lab;
void check(bool ok,const char *label){if(!ok)throw std::runtime_error(label);}
std::string bytes(fs::path p) {
    std::ifstream in(p,std::ios::binary);
    check(in.good(),"missing capture");
    return {std::istreambuf_iterator<char>(in),{}};
}
int main(int argc,char **argv)try {
    if(argc!=2 && argc!=4)return 2;
    fs::path out(argv[1]);fs::create_directories(out);
    int w=argc==4?std::stoi(argv[2]):321,h=argc==4?std::stoi(argv[3]):181;
    Display display;display.start(w,h,true);
    auto m=scene();
    auto &wall=material(m,{.46f,.28f,.15f});
    box(wall,{0,0,0},{6,5,.3f});
    auto &posts=material(m,{.16f,.2f,.25f});
    box(posts,{0,0,0},{.12f,8,.12f});
    posts.transforms.clear();
    for(int i=-24;i<=24;i++)posts.transforms.push_back(translate(mat4(1),vec3(i*.53f,0,-1)));
    std::vector<gaze::ClusterPage> pages;
    for(int j=-12;j<=12;j++)for(int i=-20;i<=20;i++) {
        glm::vec3 p(i*.28f,j*.28f,-4.f);
        Batch a,b;
        box(a,p,{.19f,.19f,.19f});
        sphere(b,p,.136f,6);
        pages.push_back({{a.vertices,a.indices},{b.vertices,b.indices},.14f});
    }
    auto file=out/"blocks.gzc";
    gaze::writeClusters(file,pages);
    auto stream=gaze::openClusters(file,24*1024*1024,1200);
    stream.source=2;stream.unlit=true;stream.tint={.08f,.75f,.63f};
    m.batches.push_back(std::move(stream));
    auto cameraAt=[](int i) {
        const vec3 eyes[]={{0,0,5},{4,0,4},{-4,0,4},{0,0,-2},{0,0,5},{0,0,5}};
        auto c=camera(eyes[i],i==4?vec3(3,0,5):vec3(0,0,-4),i==5?35:61);
        c.graphics.antialias=1;c.graphics.meshError=0;
        return c;
    };
    std::ofstream log(out/"visibility.csv");
    log<<"mode,view,forward_triangles,prepass_triangles,box_rejects,hidden_clusters,remaining_clusters\n";
    size_t hidden=0,rejected=0;
    for(bool enabled:{false,true}) {
        Settings options{false,true,1};options.viewCulling=enabled;options.exactGeometryStats=true;
        auto r=createOpenGL(m,options);
        for(int i=0;i<6;i++) {
            auto c=cameraAt(i);
            if(i==0)r->draw(c,w,h,0);
            auto s=r->draw(c,w,h,0);
            auto name=std::to_string(i)+".png";
            auto path=out/((enabled?"on":"off")+name);
            r->save(path);
            check(glGetError()==GL_NO_ERROR,"visibility GL error");
            log<<enabled<<','<<i<<','<<s.triangles<<','<<s.occlusionTriangles<<','<<s.boxCulled
               <<','<<s.geometryOccluded<<','<<s.geometryVisible<<std::endl;
            if(enabled) {
                check(bytes(path)==bytes(out/("off"+name)),"camera image changed");
                hidden+=s.geometryOccluded;rejected+=s.boxCulled;
                if(i==3)check(!s.geometryOccluded && s.geometryVisible>0,"stale depth");
            }
        }
    }
    check(hidden && rejected,"no work saved");
    std::cout<<hidden<<" hidden clusters, "<<rejected<<" rejected instances, six identical camera pairs\n";
    return 0;
} catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}

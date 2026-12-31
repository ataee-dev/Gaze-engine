#include "Lab.hpp"
#include "GeometryLOD.hpp"
#include <fstream>
#include <iomanip>
#include <sstream>
namespace {
void require(bool ok,const char *label) {if(!ok)throw std::runtime_error(label);}
std::string state(Lab &lab) {
    std::ostringstream data;
    data<<std::hexfloat<<lab.broken;
    for(const auto &item:lab.items) {
        auto body=item.body;
        auto pose=lab.world.pose(body);
        auto p=pose.position,v=lab.world.velocity(body);
        auto q=pose.rotation;
        data<<' '<<body<<' '<<int(item.part);
        for(float x:{p.x,p.y,p.z,q.x,q.y,q.z,q.w,v.x,v.y,v.z})data<<' '<<x;
    }
    return data.str();
}
}
int main(int argc,char **argv)try {
    if(argc!=2)return 2;
    fs::path out(argv[1]);
    fs::create_directories(out);
    Display display;display.start(384,216,true);
    Map map("assets/Lab.glb");
    for(auto &b:map.batches)gaze::generateLevels(b,5);
    auto renderer=createOpenGL(map,{false,true,2});
    Camera cam{{2.55,1.95,7.45},{0,1.39,0},37};
    cam.grade.exposure=-.72f;
    cam.graphics.antialias=1;
    auto dir=normalize(cam.target-cam.eye);
    std::vector<std::string> reference;
    std::ofstream log(out/"colliders.csv");
    log<<"case,tick,broken,bodies,triangles,saved,matching_poses\n";
    size_t savings=0;
    for(int pass=0;pass<2;pass++) {
        Lab lab(false);
        cam.graphics.meshError=pass?8:0;
        int tick=0;
        size_t frame=0;
        for(int target:{24,48,60,72,84,96}) {
            while(tick<target) {
                if(tick==24)lab.fire({-1.6f,1.55f,-6.8f},normalize(vec3(1.6f,-.21f,6.8f)));
                lab.tick(cam.eye,dir);
                ++tick;
            }
            auto before=state(lab);
            if(!pass)reference.push_back(before);
            else require(reference.at(frame)==before,"physics replay changed");
            ++frame;
            lab.sync(*renderer,1);
            auto result=renderer->draw(cam,384,216,tick*dt);
            require(before==state(lab),"draw changed colliders");
            std::string label=(pass?"lod-":"full-")+std::to_string(tick);
            log<<label<<','<<tick<<','<<lab.broken<<','<<lab.items.size()<<','<<result.triangles<<','
               <<result.trianglesSaved<<','<<lab.items.size()<<std::endl;
            if(!pass)require(!result.trianglesSaved,"reference LOD");
            savings+=result.trianglesSaved;
            if(target==84)renderer->save(out/(label+".png"));
        }
        require(lab.broken>0,"no destructive contact");
    }
    require(savings && glGetError()==GL_NO_ERROR,"inactive collider LOD test");
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

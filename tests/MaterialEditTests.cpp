#include "SceneKit.hpp"
#include "Project.hpp"
#include <fstream>

using namespace gaze;
using namespace lab;
void check(bool ok,const char *label) {if(!ok)throw std::runtime_error(label);}
int main(int argc,char **argv)try {
    if(argc!=4)return 2;
    fs::path out(argv[1]);
    fs::create_directories(out);
    int w=std::stoi(argv[2]),h=std::stoi(argv[3]);
    Display display;
    display.start(w,h,true);
    auto m=scene();
    for(int i=-1;i<=1;i++) {
        auto &b=material(m,i?vec3(.39f,.045f,.012f):vec3(.9f,.62f,.35f),i?.56f:.21f,i?.15f:.98f);
        b.materialId=i?0:1;
        b.name="Same display name";
        sphere(b,{i*1.35f,.86f,0},.63f);
        for(auto &v:b.vertices) {
            float a=6.2831853f*v.uv.x;
            v.tangent={-std::sin(a),0,std::cos(a),1};
        }
    }
    auto &wall=material(m,vec3(.065f),.83f);
    quad(wall,{0,0,-1.7f},{16,0,0},{0,10,0});
    quad(wall,{0,.2f,0},{0,0,10},{12,0,0});
    m.lighting.ambient=.68f;
    auto &key=m.lighting.lights.emplace_back();
    key.type=LightType::Directional;
    key.direction={.43f,-.5f,-1};
    key.intensity=2.3f;
    auto r=createOpenGL(m,{false,true,2});
    Camera c=camera({0,1.26f,5},{0,.86f,0},28);
    Project p;
    p.shots.push_back({0,c});
    p.shots.front().camera.graphics.clustered=false;
    History history;
    auto capture=[&](const char *name) {
        auto stats=r->draw(c,w,h,0);
        r->save(out/(std::string(name)+".png"));
        check(glGetError()==GL_NO_ERROR,"GL error in edit");
        std::cout<<name<<"  "<<stats.cpuMs<<" ms submit"<<std::endl;
        return std::array<vec3,3>{r->readRadiance(int(w*.2f),h/2),r->readRadiance(w/2,h/2),r->readRadiance(int(w*.8f),h/2)};
    };
    auto initial=capture("original");
    history.push(p);
    auto edit=MaterialEdit::from(m.batches[0]);
    edit.base={.02f,.35f,.56f};edit.roughness=.33f;edit.metallic=.67f;
    edit.ior=1.7f;edit.anisotropy=.61f;edit.rotation=.55f;
    p.materials={edit};
    check(r->materials(p.materials) && !r->materials(p.materials),"repeated change");
    auto applied=capture("edited");
    check(applied[0].b>initial[0].b && applied[2].b>initial[2].b &&
          length(applied[1]-initial[1])<.003f,"material index routing");
    auto file=out/"parameters.gaze";
    p.save(file);
    check(history.undo(p) && r->materials(p.materials),"undo");
    auto restored=capture("undo");
    check(length(initial[0]-restored[0])<.003f,"restore defaults");
    auto loaded=Project::read(file);
    check(loaded.materials==std::vector{edit} && !loaded.camera(0).graphics.clustered,"project round trip");
    check(r->materials(loaded.materials) && capture("reload")==applied,"reload image");
    check(history.redo(p) && p.materials==loaded.materials,"redo");
    auto invalid=edit;
    invalid.id=81;
    bool caught=false;
    try{r->materials({invalid});}catch(const std::invalid_argument &){caught=true;}
    check(caught && !r->materials(loaded.materials),"unresolved override changed active state");
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

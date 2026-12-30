#include "SceneKit.hpp"
using namespace lab;
using namespace gaze;
void check(bool valid,const char *why) { if(!valid) throw std::runtime_error(why); }
void nearValue(float value,float expected,const char *why) {
    std::cout<<why<<"   "<<value<<"   expected "<<expected<<'\n';
    check(std::abs(value-expected)<.003f*std::abs(expected)+1.e-5f,why);
}
int main() try {
    Map imported("tests/photometry/fixture.gltf");
    auto &env=imported.lighting;
    check(env.lights.size()==3 && env.lights[0].position==vec3(1,2,3) &&
        env.lights[0].type==LightType::Spot && env.lights[0].outer==.6f &&
        env.lights[1].size==vec2(3,1) && env.lights[2].profile==0,"light import");
    auto ies=env.profiles.at(0);
    nearValue(ies.sample(8,45),63,"bilinear photometry");
    nearValue(ies.sample(8,225),63,"quadrant symmetry");
    nearValue(ies.sample(110,90),0,"outside profile");
    ies.vertical[2]=0;
    bool caught=false;
    try { ies.validate(); } catch(const std::invalid_argument &) { caught=true; }
    check(caught,"accepted nonmonotone angles");
    Display d;
    d.start(129,129,true);
    Map m=scene();
    auto &wall=material(m,vec3(.5f));
    wall.dielectric=vec3(0);
    quad(wall,vec3(0),{8,0,0},{0,8,0});
    auto r=createOpenGL(m,{true,true,0});
    auto c=camera({0,0,5},{0,0,0},45);
    auto &light=m.lighting.lights.emplace_back();
    light.position.z=1;
    auto read=[&] {
        r->lighting(m.lighting);
        r->draw(c,129,129,0);
        return r->readRadiance(64,64).r*6.2831853f;
    };
    nearValue(read(),1,"one candela at 1 m");
    light.position.z=2;
    nearValue(read(),.25f,"one candela at 2 m");
    light.range=2;
    nearValue(read(),0,"finite range cutoff");
    light.range=0;
    light.type=LightType::Directional; light.intensity=10;
    nearValue(read(),10,"directional lux");
    light.type=LightType::Spot;
    light.direction={0,1,-.01};
    nearValue(read(),0,"outside cone");
    light.direction={0,0,-1};
    nearValue(read(),2.5,"spot centre");
    light.type=LightType::Rectangle;
    light.size=vec2(.1f); light.intensity=400;
    nearValue(read(),1,"small rectangle far field");
    light.direction={0,0,1};
    nearValue(read(),0,"one-sided rectangle");
    light.direction={0,0,-1};
    light.type=LightType::Point;
    light.intensity=1;
    m.lighting.profiles=env.profiles;
    light.profile=0;
    nearValue(read(),22.5f,"IES peak");
    m.lighting.lights.resize(32,light);
    nearValue(read(),720,"32 overlapping emitters");
    c.graphics.directLights=false;
    nearValue(read(),0,"lights disabled");
    return 0;
} catch(const std::exception &e) { std::cerr<<e.what()<<'\n'; return 1; }

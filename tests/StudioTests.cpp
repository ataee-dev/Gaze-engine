#include "Runtime.hpp"
#include <iostream>
using namespace gaze;
void verify(bool ok, const char *msg) {
    if (!ok)
        throw std::runtime_error(msg);
}
int main(int argc, char **argv) try {
    verify(argc == 3, "usage");
    Project p;
    p.actors = {{1, 2, 0, "Cabin"}, {2, 3, 1, "Lamp"}};
    p.actors[0].transform.position.x = 2;
    p.actors[1].transform.position.x = 3;
    verify(worldOf(p.actors, 2)[3].x == 5, "world transform");
    verify(!reparent(p.actors, 1, 2), "cycle");
    p.shots = {{0, {{0, 2, 0}, {0, 0, -1}, 40}, Linear},
               {4, {{8, 2, 0}, {0, 0, -1}, 60}, Hold},
               {6, {{9, 1, 0}, {0, 0, -1}, 90}, Spline}};
    verify(p.camera(2).fov == 50 && p.camera(5).fov == 60 && p.camera(6).fov == 90, "keyframes");
    p.shots[1].camera.sky.rain = 1;
    p.shots[1].camera.graphics.quality = 3;
    p.shots[1].camera.graphics.radius = 1.25f;
    verify(p.camera(2).sky.rain == .5f, "weather interpolation");
    p.cues = {{1, 2, "First light", "dusk"}};
    verify(p.captions(1) == "First light" && p.captions(3).empty() &&
               p.srt().find("00:00:03,000") != std::string::npos,
           "captions");
    p.motion = {{0, 1, {{2, 0, 0}}, Linear}, {4, 1, {{8, 0, 0}}, Linear}};
    verify(p.sample(2)[0].transform.position.x == 5, "actor tween");
    p.script = "function on_event(tag,t) log(tag) end function on_frame(t,dt,len) move(2,7,0,0) "
               "grade('exposure',0.5) weather(19,1,0,0.2,1,0) end";
    auto file = fs::path(argv[2]) / "test.gaze";
    p.save(file);
    p = Project::read(file);
    verify(p.camera(4).graphics.quality == 3 && p.shots[1].camera.graphics.radius == 1.25f, "graphics reload");
    verify(p.shots[1].camera.sky.rain == 1 && p.shots.size() == 3, "reload");
    History h;
    h.push(p);
    p.erase(1);
    verify(p.motion.empty() && p.actors[0].parent == 0, "delete");
    verify(h.undo(p) && p.find(1) && h.redo(p) && !p.find(1) && h.undo(p), "history");
    Runtime r;
    verify(r.compile(p.script) && !r.compile("bad("), "reload invalid Lua");
    auto frame = r.evaluate(p, 1);
    verify(frame.camera.sky.hour == 19 && frame.actors[1].transform.position.x == 7 &&
               frame.camera.grade.exposure == .5f && r.messages.back() == "dusk",
           "callback");
    auto n = r.messages.size();
    r.evaluate(p, 1);
    verify(r.messages.size() == n, "event exactly once");
    verify(!r.compile("while true do end"), "budget");
    verify(r.compile("assert(os==nil and io==nil and package==nil and load==nil)"), "restricted libraries");
    r.load(argv[1]);
    auto f = r.evaluate(p, 1);
    verify(f.camera.grade.bloom > 3, "native event");
    r.plugins[0]->toggle(false);
    verify(r.evaluate(p, 1).camera.grade.bloom == 1, "disable");
    r.plugins.clear();
    verify(r.compile(readText("studio/scripts/director.lua")), "sample Lua");
    verify(r.evaluate(p, 0).camera.grade.fade == 1, "opening fade");
#ifdef GAZE_PHYSICS
    p.motion.clear();
    auto& dynamic=p.actors[0];
    dynamic.collider.mode=2;
    dynamic.collider.mass=2;
    dynamic.transform.position={0,2,0};
    auto& ground=p.actors[1];
    ground.parent=0;
    ground.collider.mode=1;
    ground.collider.half={10,.1f,10};
    ground.transform.position={0,-.1f,0};
    p.script=R"(
      function on_start()
        assert(raycast(0,5,0,0,-10,0)==1)
        impulse(1,2,0,0)
        assert(velocity(1)>.9)
      end
      function on_collision(a,b,phase,speed)
        if phase=='enter' then log('contact') end
      end
    )";
    p.save(file);
    auto loaded=Project::read(file);
    verify(loaded.actors[0].collider.mass==2 && r.compile(loaded.script),"physics reload");
    for(int i=0;i<60;++i)f=r.evaluate(loaded,i/60.f);
    verify(r.healthy() && f.actors[0].transform.position.x>.3f && r.messages.back()=="contact","Lua physics");
    verify(r.evaluate(loaded,0).actors[0].transform.position.y==2,"rewind simulation");
#endif
    std::cout << "Runtime passed\n";
    return 0;
} catch (std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}

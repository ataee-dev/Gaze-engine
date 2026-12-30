#pragma once
#include "Project.hpp"
#include "Gaze.h"
#include <span>
// Optional C++ extension. Build with the same engine headers, compiler, STL
// and configuration. Views are borrowed for one call. Do not retain, free,
// resize or replace host strings, paths or containers. Never throw across ABI.
namespace gaze::sdk {
constexpr unsigned version=2;
struct Panel {
    void (*text)(const char *);
    bool (*slider)(const char *,float *,float,float);
    bool (*button)(const char *);
};
struct Scene {
    const Project &project;
    Camera &camera;
    std::span<Actor> actors;
    std::span<Model> clips;
    std::span<Emitter> effects;
    std::span<MaterialEdit> materials;
    float seconds,delta,strength;
    void *host;
    bool (*key)(void *,int);
    bool (*impulse)(void *,int,V);
    int (*ray)(void *,V,V,float *);
    void (*log)(void *,const char *);
};
struct Hooks {
    unsigned size;
    void (*update)(Scene &);
    void (*panel)(Panel &);
    double (*command)(const char *,double);
    void (*render)(Renderer &,const Map &,const Stats *finished);
};
using Entry=const Hooks *(*)(unsigned);
}

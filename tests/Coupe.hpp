#pragma once
#include "SceneKit.hpp"
namespace lab {
inline void ellipse(Batch &batch,vec3 p,vec3 scale,int segments) {
    auto begin=batch.vertices.size();
    sphere(batch,vec3(0),1,segments);
    for(size_t i=begin;i<batch.vertices.size();i++) {
        auto &v=batch.vertices[i];
        v.p=p+v.p*scale;
        v.n=normalize(v.n/scale);
    }
}
inline void coupe(Map &m,int segments=64) {
    auto ellipse=[segments](Batch &b,vec3 p,vec3 s){lab::ellipse(b,p,s,segments);};
    auto &paint=material(m,{.52,.055,.014},.21f,.54f);
#ifdef GAZE_BASELINE
    paint.name="Vermilion";
#else
    paint.response=Response::Paint;
#endif
    paint.coat=.82f;paint.coatRoughness=.11f;
    // A rounded coupe with a tapered tail and a second continuous glass shell.
    // The local driving direction is -Z and the wheel contact plane is y=0.
    ellipse(paint,{0,.60f,-.04f},{1.03f,.38f,2.24f});
    ellipse(paint,{0,.64f,1.50f},{.99f,.29f,.62f});
    for(float side:{-1.f,1.f}) {
        ellipse(paint,{side*.762f,.59f,0},{.24f,.32f,1.93f});
        ellipse(paint,{side*.88f,.95f,-.55f},{.137f,.072f,.172f});
        for(float end:{-1.f,1.f})ellipse(paint,{side*.71f,.64f,end*1.35f},{.316f,.26f,.64f});
    }
    ellipse(paint,{0,1.215f,.02f},{.677f,.105f,.76f});
    auto &glass=material(m,{.017,.04,.055},.11f,.58f);
    ellipse(glass,{0,.749f,-.03f},{.846f,.545f,1.52f});
    auto &trim=material(m,{.012,.013,.017},.41f,.12f);
    ellipse(trim,{0,.40f,1.65f},{.93f,.234f,.476f});
    box(trim,{0,.345f,0},{1.83f,.22f,3.54f});
    ellipse(trim,{0,.71f,1.873f},{.934f,.162f,.337f});
    for(float x:{-.7f,-.58f,-.46f,-.34f,-.22f,-.11f,0.f,.11f,.22f,.34f,.46f,.58f,.7f})
        box(trim,{x,.248f,1.955f},{.022f,.138f,.275f});
    for(float side:{-1.f,1.f})for(float end:{-1.f,1.f})
        ellipse(trim,{.905f*side,.338f,end*1.34f},{.162f,.342f,.36f});
    auto &rim=material(m,{.3f,.325f,.34f},.23f,.84f);
    for(float side:{-1.f,1.f}){
        for(float end:{-1.f,1.f})
            ellipse(rim,{1.037f*side,.338f,end*1.34f},{.037f,.227f,.231f});
        ellipse(rim,{side*.657f,.379f,2.014f},{.112f,.054f,.072f});
    }
    auto &light=material(m,vec3(.09f),.19f);
    light.emissive={6.f,.08f,.013f};
    for(float side:{-1.f,1.f}) {
        for(float y:{.69f,.754f})
            box(light,{side*.568f,y,2.153f},{.539f,.03f,.063f});
        box(light,{side*.836f,.722f,2.154f},{.027f,.095f,.062f});
    }
    auto &plate=material(m,vec3(.62f),.51f);
    box(plate,{0,.53f,2.17f},{.399f,.115f,.028f});
    auto &bars=material(m,vec3(.025f),.5f);
    for(int j=0;j<7;j++)box(bars,{-.136f+j*.045f,.53f,2.188f},{.023f,.066f,.009f});
    for(auto &b:m.batches) {
        b.transforms.front()=glm::translate(mat4(1),vec3(.94f,0,-1.7f))*glm::rotate(mat4(1),.115f,vec3(0,1,0));
#ifndef GAZE_BASELINE
        b.inReflectionCapture=false;
#endif
    }
}
}

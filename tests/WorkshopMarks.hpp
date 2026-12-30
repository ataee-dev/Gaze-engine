#pragma once
#include "SceneKit.hpp"
#include <random>
#include <stb_image_write.h>

#ifndef GAZE_BASELINE
namespace repair {
// Four original procedural mask/normal/roughness pairs. They enter the
// renderer as ordinary images. No scene colour or light is baked in.
inline float randomCell(int x,int y) {
    uint32_t v=uint32_t(x)*73856093u ^ uint32_t(y)*19349663u;
    v^=v>>16;v*=0x7feb352du;v^=v>>15;v*=0x846ca68bu;v^=v>>16;
    return float(v>>8)/16777216.f;
}
inline float noise(vec2 p) {
    ivec2 i(floor(p));
    auto u=smoothstep(vec2(0),vec2(1),fract(p));
    return mix(mix(randomCell(i.x,i.y),randomCell(i.x+1,i.y),u.x),
               mix(randomCell(i.x,i.y+1),randomCell(i.x+1,i.y+1),u.x),u.y);
}
inline float segment(vec2 q,vec2 a,vec2 b) {
    auto ab=b-a;
    return length(q-a-ab*clamp(dot(q-a,ab)/dot(ab,ab),0.f,1.f));
}
inline int marks(Map &map,int type) {
    const int dim=512;
    int start=int(map.images.size());
    std::vector<uint8_t> rgb(dim*dim*4),packed(dim*dim*4,255);
    std::vector<float> depth(dim*dim);
    auto byte=[](float v){return uint8_t(255*clamp(v,0.f,1.f)+.5f);};
    for(int y=0;y<dim;y++)for(int x=0;x<dim;x++) {
        int i=y*dim+x;
        vec2 uv=(vec2(x,y)+.5f)/float(dim),p=2.f*uv-1.f;
        float grain=randomCell(x,y),cloud=noise(uv*5.f),chip=noise(uv*65.f);
        float f=.37f*cloud+.24f*noise(uv*14.f)+.17f*noise(uv*32.f)+.12f*chip+.1f*grain;
        vec3 pigment(.91f);
        float a=0,rough=.91f;
        if(type==0) {
            // Oxide, splatter and gravity streaks below metal fixings.
            float drip=noise(vec2(uv.x*138,uv.y*1.41f))*.7f+noise(vec2(uv.x*23,uv.y*3))*.3f;
            float stain=f+.49f*drip-.21f*abs(p.x)-.24f*abs(p.y);
            a=smoothstep(.22f,.66f,stain);
            pigment=mix(vec3(.94,.88,.68),vec3(.129,.057,.032),smoothstep(.2f,.81f,stain));
            depth[i]=.08f*grain+.2f*f;
        } else if(type==1) {
            // Split pavement, with a wider dusty border than the fissure.
            float jag=.25f*(noise(uv*9.f)-.5f)+.065f*(noise(uv*43.f)-.5f)+.013f*grain;
            auto q=p+vec2(jag*.33f,jag);
            float d=std::min({segment(q,{-.96,-.54},{.13,.14}),segment(q,{.13,.14},{.94,.37}),
                              segment(q,{.13,.14},{-.23,.88}),segment(q,{-.05,.52},{.44,.81}),
                              segment(q,{-.5,-.25},{-.81,.09}),segment(q,{.63,.29},{.81,-.19})});
            float line=1-smoothstep(.002f,.011f+chip*.007f,d);
            a=std::max(line,(1-smoothstep(.018f,.14f,d))*(.25f+.53f*grain));
            pigment=mix(vec3(.53,.46,.39),vec3(.044,.032,.02),line);
            depth[i]=-.84f*line;
        } else if(type==2 || type==3) {
            float shape;
            if(type==2) {
                // Workshop crest, open circular outline and chevrons.
                auto q=p+.019f*vec2(chip,grain);
                float wheel=abs(length(q)-.75f)-.061f;
                float bolt=std::min(segment(q,{-.47,-.36},{.04,.38}),segment(q,{.04,.38},{.49,-.36}))-.096f;
                float bar=segment(q,{-.09,-.17},{.17,-.17})-.054f;
                shape=std::min(std::min(wheel,bolt),bar);
            } else {
                float head=std::max(abs(p.y)+p.x*.94f-.795f,.19f-p.x);
                float shaft=std::max(abs(p.y)-.19f,std::max(-.84f-p.x,p.x-.37f));
                shape=std::min(head,shaft);
            }
            float mask=1-smoothstep(-.017f,.008f,shape+(grain-.5f)*.037f);
            float flake=smoothstep(.29f,.42f,.5f*f+.5f*chip-.085f*grain);
            a=mask*flake;
            pigment=vec3(.61f+.37f*f);
            rough=.46f+.32f*chip;
            depth[i]=a*.41f;
        } else {
            // Scuffed paint and exposed aggregate along a curb edge.
            float border=abs(p.y)-.52f;
            a=(1-smoothstep(-.16f,.19f,border+.71f*(f-.5f)))*smoothstep(.37f,.53f,f+.12f*chip);
            pigment=vec3(.61f+.39f*f);
            depth[i]=.48f*a;rough=.57f+.26f*chip;
        }
        for(int k=0;k<3;k++)rgb[4*i+k]=byte(pigment[k]);
        rgb[4*i+3]=byte(a);packed[4*i+2]=byte(rough);
    }
    for(int y=0;y<dim;y++)for(int x=0;x<dim;x++) {
        int k=y*dim+x;
        float dx=depth[k+(x+1<dim)]-depth[k-(x>0)],dy=depth[k+dim*(y+1<dim)]-depth[k-dim*(y>0)];
        vec3 n=normalize(vec3(-dx,-dy,1));
        packed[4*k]=byte(.5f+.498f*n.x);packed[4*k+1]=byte(.5f+.498f*n.y);
    }
    for(const auto &data:{&rgb,&packed}) {
        auto &image=map.images.emplace_back();
        if(!stbi_write_png_to_func([](void *ctx,void *data,int n) {
            auto &buf=static_cast<Image *>(ctx)->bytes;
            auto p=static_cast<unsigned char *>(data);buf.insert(buf.end(),p,p+n);
        },&image,dim,dim,4,data->data(),0))throw std::runtime_error("mask encode");
    }
    return start;
}
inline void project(Map &m,int wall,int curb,int pavement,int road) {
    std::array<int,5> layers;
    for(int j=0;j<5;j++)layers[j]=marks(m,j);
    auto apply=[&](int layer,int source,vec3 p,vec3 dims,vec3 ink,float opacity,bool vertical,float turn=0.f) {
        auto &d=m.decals.emplace_back();
        d.center=p;d.source=source;d.image=layers[layer];d.surface=d.image+1;
        d.normal=vertical?vec3(0,0,1):vec3(0,1,0);
        d.right=vertical?vec3(cos(turn),sin(turn),0):vec3(cos(turn),0,sin(turn));
        d.tint=ink;d.size=dims;d.roughness=1;d.opacity=opacity;
        d.multiply=layer==0;d.edge=layer==0?.21f:.055f;
    };
    for(int i=0;i<5;i++)
        apply(0,wall,{-5.f+2.46f*i,1.3f+.27f*(i%2),0},{3.74f,3.8f,.3f},vec3(1),.85f,true);
    apply(2,wall,{-.74f,1.51f,.035f},{2.58f,2.52f,.21f},{.93f,.114f,.021f},.91f,true);
    apply(1,wall,{.48f,.78f,.035f},{1.41f,1.72f,.24f},vec3(.84f),.88f,true,.81f);
    apply(4,curb,{0,.114f,1.69f},{10,.19f,.095f},{.97f,.46f,.022f},1,true);
    apply(4,curb,{0,.211f,1.61f},{10,.198f,.092f},{.97f,.46f,.022f},1,false);
    for(int i=0;i<5;i++) {
        apply(1,pavement,{-3.7f+1.57f*i,.18f,.76f},{1.66f,1.42f,.14f},vec3(.78f),.91f,false,.53f*i);
        apply(1,road,{-3.93f+2.02f*i,0,2.78f},{2.63f,2.06f,.095f},vec3(.65f),.91f,false,.37f*i);
    }
    apply(3,road,{.74f,0,3.01f},{3.23f,1.23f,.16f},{.94f,.87f,.62f},.93f,false);
    apply(0,pavement,{-.38f,.18f,.53f},{4.25f,1.34f,.13f},vec3(.84f),.84f,false);
}
}
#endif

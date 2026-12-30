#pragma once
#include "SceneKit.hpp"
#include <stb_image_write.h>
namespace {
int frond(Map &m) {
    constexpr int n=256;
    std::vector<uint8_t> pixels;
    for(int j=0;j<n;++j)for(int i=0;i<n;++i) {
        float x=(i+.5f)/n-.5f,y=(j+.5f)/n;
        float d=x-.043f*sin(5.f*y);
        bool stem=abs(d)<.009f*(1.f-.7f*y);
        float offset=abs(d);
        float row=(y-.55f*offset)*10.f+(d<0?.39f:0.f);
        float span=.43f*sqrt(std::max(0.f,1.f-std::pow((floor(row)-4.f)/5.4f,2.f)));
        float v=fract(row)-.5f+.18f*offset;
        bool leaf=row>0 && row<10 && pow((offset-span*.5f)/(.5f*span+.001f),2.f)+v*v*10.f<1.f;
        pixels.insert(pixels.end(),{uint8_t(stem?83:26+63*offset),uint8_t(100+65*y+28*abs(v)),uint8_t(45+36*y),
                                    uint8_t(leaf || stem?255:0)});
    }
    auto append=[](void *dst,void *src,int size) {
        auto &v=static_cast<Image*>(dst)->bytes;
        auto p=static_cast<uint8_t*>(src);
        v.insert(v.end(),p,p+size);
    };
    if(!stbi_write_png_to_func(append,&m.images.emplace_back(),n,n,4,pixels.data(),4*n))throw std::runtime_error("leaf texture");
    return int(m.images.size()-1);
}
}

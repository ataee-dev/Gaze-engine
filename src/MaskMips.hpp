#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace gaze {
// Generate a cutout-specific sRGB chain. Integrate linear RGB premultiplied
// by coverage. Each level derives from unscaled averages to avoid compounding
// the correction. Odd dimensions use exact fractional source footprints.
template<class Upload>
void maskMips(const uint8_t *rgba,int w,int h,float cutoff,Upload upload) {
    if(!rgba || w<1 || h<1 || !(cutoff>0 && cutoff<=1))
        throw std::invalid_argument("Invalid cutout");
    auto linear=[](float x){return x<=.04045f?x/12.92f:std::pow((x+.055f)/1.055f,2.4f);};
    auto srgb=[](float x){return x<=.0031308f?12.92f*x:1.055f*std::pow(x,1/2.4f)-.055f;};
    auto byte=[](float x){return uint8_t(std::clamp(x*255.f+.5f,0.f,255.f));};
    std::array<float,256> lut{};
    for(int i=0;i<256;i++)lut[i]=linear(i/255.f);
    using Pixel=std::array<float,4>;
    std::vector<Pixel> source;
    size_t original=0;
    for(size_t i=0;i<size_t(w)*h;i++)original+=rgba[i*4+3]/255.f>=cutoff;
    double target=double(original)/(size_t(w)*h);
    upload(0,w,h,rgba);
    for(int level=1;w>1 || h>1;level++) {
        int nw=std::max(1,w/2),nh=std::max(1,h/2);
        size_t count=size_t(nw)*nh;
        std::vector<Pixel> down(count);
        std::array<size_t,256> hist{};
        const double sx=double(w)/nw,sy=double(h)/nh;
        for(int y=0;y<nh;y++)for(int x=0;x<nw;x++) {
            double l=x*sx,r=(x+1)*sx,b=y*sy,t=(y+1)*sy;
            auto &sum=down[size_t(y)*nw+x];
            for(int j=int(b);j<t && j<h;j++)for(int i=int(l);i<r && i<w;i++) {
                size_t k=size_t(j)*w+i;
                float weight=float((std::min(r,i+1.)-std::max(l,double(i)))*
                                   (std::min(t,j+1.)-std::max(b,double(j)))/(sx*sy));
                if(level==1) {
                    const auto *p=rgba+4*k;
                    float a=weight*(p[3]/255.f);
                    for(int c=0;c<3;c++)sum[c]+=a*lut[p[c]];
                    sum[3]+=a;
                } else for(int c=0;c<4;c++)sum[c]+=weight*source[k][c];
            }
            hist[byte(sum[3])]++;
        }
        // Select the nearest attainable coverage. In a tie prefer the
        // original threshold. Do not inflate tiny isolated alpha values.
        int threshold=int(std::ceil(255*cutoff)),best=threshold;
        double error=2;
        size_t above=0;
        for(int i=255;i>0;--i) {
            above+=hist[i];
            double d=std::abs(double(above)/count-target);
            if(d<error || (d==error && std::abs(i-threshold)<std::abs(best-threshold))) {
                best=i;error=d;
            }
        }
        float factor=std::clamp((threshold-.5f)/(best-.5f),.5f,2.f);
        std::vector<uint8_t> result(count*4);
        for(size_t i=0;i<count;i++) {
            auto &p=down[i];
            for(int c=0;c<3;c++)result[i*4+c]=byte(srgb(p[c]/std::max(p[3],1.e-10f)));
            result[i*4+3]=byte(factor*p[3]);
        }
        upload(level,nw,nh,result.data());
        source.swap(down);
        w=nw;h=nh;
    }
}
}

#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace gaze {
// Integrate the Charlie distribution with Neubelt visibility over incident
// directions. The table stores the fraction of light reflected for unit sheen.
inline const auto &sheenAlbedo() {
    static const auto lut=[] {
        constexpr unsigned size=32, rings=32, slices=64;
        constexpr double pi=3.141592653589793;
        std::array<float,size*size> out{};
        for(unsigned j=0;j<size;++j)for(unsigned i=0;i<size;++i) {
            double nv=std::max(.001,double(i)/(size-1)),r=std::max(.07,double(j)/(size-1));
            double inv=1/(r*r),sum=0;
            for(unsigned k=0;k<rings;++k) {
                double nl=(k+.5)/rings;
                double lateral=std::sqrt((1-nl*nl)*(1-nv*nv));
                for(unsigned s=0;s<slices;++s) {
                    double vl=nv*nl+lateral*std::cos(2*pi*(s+.5)/slices);
                    double sin2=std::max(0.,1-(nv+nl)*(nv+nl)/(2+2*vl));
                    sum+=nl*(2+inv)*std::pow(sin2,.5*inv)/(4*(nl+nv-nl*nv));
                }
            }
            out[j*size+i]=float(sum/(rings*slices));
        }
        return out;
    }();
    return lut;
}
}

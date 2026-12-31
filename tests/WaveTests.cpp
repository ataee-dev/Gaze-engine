#include "WaveField.hpp"
#include <iostream>
#include <fstream>
#include <cmath>
#include <algorithm>
#include <stdexcept>
using namespace gaze;
namespace {
void require(bool ok,const char *label) {if(!ok)throw std::runtime_error(label);}
float transformTest() {
    using C=std::complex<float>;
    constexpr int n=8;
    std::vector<C> signal(n*n);
    for(int i=0;i<n*n;++i)signal[i]=C(std::cos(.47f*i),std::sin(1.63f*i));
    auto result=signal;
    WaveField::inverse(result,n);
    float error=0;
    for(int j=0;j<n;++j)for(int i=0;i<n;++i) {
        C sum=0;
        for(int y=0;y<n;++y)for(int x=0;x<n;++x)
            sum+=signal[y*n+x]*std::polar(1.f,6.28318530718f*(i*x+j*y)/n);
        error=std::max(error,std::abs(sum/float(n*n)-result[j*n+i]));
    }
    require(error<2.e-6f,"FFT disagrees with direct transform");
    return error;
}
}
int main(int argc,char **argv)try {
    std::ofstream out;
    if(argc>1)out.open(argv[1]);
    std::ostream &log=argc>1?out:std::cout;
    float error=transformTest();
    log<<"case,dft_error,imaginary,max_horizontal,rms_height,foam_fraction,mean_flux,flux_sigma,peak_flux,mean_motion\n";
    for(int mode:{1,2})for(int n:{64,128,256}) {
        int count=n*n;
        WaveField field;
        SeaState s{n,mode,1,10,-.5f,1.333f,glm::normalize(glm::vec3(.17f,1,-.38f)),true};
        require(field.update(s,.83f) && !field.update(s,.83f),"wave cache");
        auto data=field.data();
        float maxHorizontal=0,peak=0;
        double height=0,square=0,foam=0,mean=0,flux2=0;
        for(int i=0;i<count;++i) {
            glm::vec4 d=data[i];
            maxHorizontal=std::max(maxHorizontal,glm::length(glm::vec2(d.x,d.z)));
            height+=d.y;square+=d.y*d.y;foam+=d.w;
            float flux=data[i+count*2].z;
            mean+=flux;flux2+=flux*flux;peak=std::max(peak,flux);
        }
        mean/=count;
        double sigma=std::sqrt(flux2/count-mean*mean);
        auto residue=field.imaginaryError();
        std::vector<glm::vec4> start(data.begin(),data.end());
        field.update(s,.88f);
        double motion=0;
        for(int i=0;i<count;i++)motion+=std::abs(start[i].y-field.data()[i].y);
        motion/=count;
        log<<(mode==1?"shore":"ocean")<<n<<','<<error<<','<<residue<<','<<maxHorizontal<<','
           <<std::sqrt(square/count)<<','<<foam/count<<','<<mean<<','<<sigma<<','<<peak<<','<<motion<<std::endl;
        require(std::abs(height/count)<1.e-5 && maxHorizontal>.04f && residue<.00002f,"wave displacement");
        require(mean>.93 && mean<1.05 && sigma>.025 && peak>1.1,"focused irradiance energy");
        require(motion>.001 && motion<.2,"animated spectrum");
        field.update(s,.83f);
        require(std::equal(start.begin(),start.end(),field.data().begin()),"non-repeatable wave field");
        s.amplitude=0;
        field.update(s,.83f);
        float flat=field.data()[count*2].z;
        require(flat>.96f && flat<1 && field.data()[0].y==0,"flat transmission");
        for(int i=0;i<count;i++)require(std::abs(field.data()[i+count*2].z-flat)<.0001f,"flat caustic artefact");
        s.sun.y=-1;
        field.update(s,.83f);
        require(field.data()[count*2].z==0,"sun below horizon");
        field.update({},0);
        require(field.data().empty(),"wave release");
    }
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

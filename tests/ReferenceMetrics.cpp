// Display-referred comparisons for the two controlled, matched studio views.
// This does not accept arbitrary target photographs or crop/align images.
#include <stb_image.h>
#include <stb_image_write.h>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <vector>
namespace fs=std::filesystem;
namespace {
constexpr int width=480,height=270,count=width*height;
struct Image {
    std::unique_ptr<unsigned char,decltype(&stbi_image_free)> data{nullptr,stbi_image_free};
    explicit Image(const fs::path &path) {
        int w=0,h=0,n=0;
        data.reset(stbi_load(path.string().c_str(),&w,&h,&n,3));
        if(!data || w!=width || h!=height)throw std::runtime_error("Mismatched studio capture "+path.string());
    }
    double luma(int i) const {
        auto p=data.get()+3*i;
        return (.2126*p[0]+.7152*p[1]+.0722*p[2])/255.;
    }
};
using Moment=std::array<double,5>;
double structural(const Image &a,const Image &b) {
    // Separable 11×11 Gaussian, sigma 1.5. Use valid windows and population moments.
    double weight[11]{},mass=0;
    for(int k=-5;k<=5;k++)mass+=(weight[k+5]=std::exp(-.5*k*k/2.25));
    std::vector<Moment> horizontal(count);
    for(int y=0;y<height;y++)for(int x=5;x<width-5;x++) {
        int i=x+y*width;
        for(int k=-5;k<=5;k++) {
            double u=a.luma(i+k),v=b.luma(i+k);
            Moment m{u,v,u*u,v*v,u*v};
            for(int j=0;j<5;j++)horizontal[i][j]+=m[j]*weight[k+5]/mass;
        }
    }
    double sum=0;
    for(int y=5;y<height-5;y++)for(int x=5;x<width-5;x++) {
        Moment m{};
        for(int k=-5;k<=5;k++)for(int j=0;j<5;j++)
            m[j]+=horizontal[x+(y+k)*width][j]*weight[k+5]/mass;
        auto [p,q,pp,qq,pq]=m;
        sum+=(2*p*q+.0001)*(2*(pq-p*q)+.0009)/
             ((p*p+q*q+.0001)*(pp+qq-p*p-q*q+.0009));
    }
    return sum/((width-10)*(height-10));
}
}
int main(int argc,char **argv)try {
    if(argc!=2)return 2;
    fs::path root=argv[1];
    fs::create_directories(root/"metrics");
    std::ofstream log(root/"metrics/values.csv");
    log<<"case,ssim_luma,psnr_rgb_db,mae_rgb_8bit\n";
    for(std::string name:{"room","car"}) {
        Image ref(root/"reference"/(name+".png"));
        if(std::abs(structural(ref,ref)-1)>1.e-9)throw std::runtime_error("SSIM self-test");
        for(std::string variant:{"off","screen","raw","rays"}) {
            auto key=name+"-"+variant;
            Image frame(root/"controls"/(key+".png"));
            double sum=0,total=0;
            std::vector<unsigned char> diff(count*3);
            for(int i=0;i<count*3;i++) {
                int d=std::abs(int(ref.data.get()[i])-int(frame.data.get()[i]));
                diff[i]=static_cast<unsigned char>(d);
                sum+=d*d;
                total+=d;
            }
            double psnr=10*std::log10(255.*255.*count*3/sum);
            log<<key<<','<<structural(frame,ref)<<','<<psnr<<','<<total/(count*3)<<'\n';
            if(!stbi_write_png((root/"metrics"/(key+".png")).string().c_str(),width,height,3,diff.data(),width*3))return 1;
        }
    }
    return log.good()?0:1;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

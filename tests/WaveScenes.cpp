#include "WaterGeometry.hpp"
#include <iomanip>
#include <sstream>
namespace {
Map coast() {
    auto m=scene();
    liquid(m,true);
    int color=granite(m,false),normal=granite(m,true);
    auto &sand=material(m,{.68f,.53f,.31f},.69f);
    sand.color=color;sand.normal=normal;sand.normalScale=.33f;
    quad(sand,{-3,-2.46f,0},{68,-26,0},{0,0,-94});
    auto &ridge=material(m,{.29f,.26f,.233f},.72f);
    ridge.color=color;ridge.normal=normal;ridge.normalScale=.65f;
    for(int i=0;i<60;++i) {
        float t=1.6f*i-3,k=std::sin(51.7f*t),q=std::sin(7.7f*t);
        float a=(1.34f+.85f*k)*(1.f+t*.11f);
        rock(ridge,{-8.6f+q*2.f-t*.066f,-.5f,-t},{a*1.12f,a*(1.55f+.51f*q),a},t,15);
    }
    for(int i=0;i<18;i++) {
        float a=.51f+.3f*std::cos(i*59.f);
        rock(ridge,{-4.44f+std::sin(i*42.f),-.32f,3.8f-.79f*i},{a,a*.98f,a*1.28f},float(i),12);
    }
    rock(ridge,{13.f,-1.f,-57.f},{4.f,5.6f,3.6f},7.f,26);
    rock(ridge,{20.f,-1.47f,-55.f},{2.5f,3.2f,2.1f},9.f,25);
    return m;
}
int porcelain(Map &m) {
    // Prefilter the joints together with each tile, including the periodic edge.
    constexpr int n=128;
    std::vector<unsigned char> data(n*n*3);
    for(int y=0;y<n;y++)for(int x=0;x<n;x++) {
        int edge=std::min({x,y,n-1-x,n-1-y});
        float tone=edge<2?.53f:edge==2?.91f:.972f+.024f*glm::perlin(vec2(x,y)*.16f);
        for(int k=0;k<3;k++)data[(y*n+x)*3+k]=uint8_t(255*tone);
    }
    auto write=[](void *ctx,void *block,int bytes) {
        auto &v=static_cast<Image*>(ctx)->bytes;
        auto p=static_cast<unsigned char*>(block);
        v.insert(v.end(),p,p+bytes);
    };
    if(!stbi_write_png_to_func(write,&m.images.emplace_back(),n,n,3,data.data(),n*3))
        throw std::runtime_error("Tile texture");
    return int(m.images.size()-1);
}
Map lido() {
    auto m=scene();
    liquid(m);
    auto &bed=material(m,{.073f,.106f,.129f},.52f);
    quad(bed,{0,-1.61f,0},{24,0,0},{0,0,-24});
    int ceramic=porcelain(m);
    for(int band=0;band<2;band++) {
        auto &tiles=material(m,band?vec3(.074f,.148f,.244f):vec3(.39f,.52f,.47f),.41f);
        tiles.color=ceramic;
        for(int i=-12;i<=12;i++)for(int j=-12;j<=12;j++)
            if((std::abs(i)==8 || std::abs(j)==10)==bool(band))
                quad(tiles,{.38f*i,-1.6f,.38f*j},{.38f,0,0},{0,0,-.38f});
    }
    auto &rim=material(m,{.72f,.60f,.45f},.68f);
    int stone=granite(m,false);rim.color=stone;
    for(float side:{-1.f,1.f}) {
        box(rim,{side*5,-.8f,0},{.9f,2.37f,11.1f});
        box(rim,{0,-.8f,side*5.f},{9.1f,2.37f,.9f});
    }
    auto &deck=material(m,{.55f,.34f,.18f},.67f);
    deck.color=stone;
    for(int i=0;i<36;i++)box(deck,{0,.2f,-5.5f-.303f*i},{36,.29f,.303f});
    auto &panel=material(m,{.41f,.35f,.31f},.7f);
    panel.color=stone;
    box(panel,{0,1.52f,-8.7f},{34,2.4f,.12f});
    auto &slats=material(m,{.19f,.104f,.044f},.64f);
    for(int i=-70;i<=70;i++)box(slats,{.167f*i,1.49f,-8.52f},{.104f,2.4f,.13f});
    auto &steps=material(m,{.44f,.56f,.48f},.46f);
    for(int i=0;i<5;i++)box(steps,{-2.49f,-1.5f+.31f*i,-3.22f-.29f*i},{4.1f,.32f,2.6f-.58f*i});
    auto &steel=material(m,{.8f,.78f,.7f},.21f,.94f);
    for(float x:{-1.6f,-.7f}) {
        box(steel,{x,-.4f,-2.37f},{.049f,1.9f,.049f});
        box(steel,{x,.532f,-3.6f},{.049f,.049f,2.51f});
        box(steel,{x,.33f,-4.75f},{.049f,.48f,.049f});
    }
    auto &floatBall=material(m,{.89f,.09f,.018f},.38f);
    sphere(floatBall,{1.44f,-.08f,-1.58f},.37f,32);
    return m;
}
void require(bool ok,const char *label) {if(!ok)throw std::runtime_error(label);}
#ifndef GAZE_BASELINE
void floorProbe(const fs::path &out) {
    // Exercise the non-driving shader. The eye is already in the water and
    // looks away from the interface, so refraction cannot move the samples.
    auto m=scene();
    liquid(m);
    m.outdoor=false;
    m.lighting.ambient=0;
    auto &bed=material(m,vec3(.5f),.88f);
    quad(bed,{0,-1.5f,0},{15,0,0},{0,0,-15});
    auto r=createOpenGL(m,{false,true,2});
    auto c=camera({0,-.12f,0},{0,-1.5f,-.001f},85);
    auto &o=c.graphics.interfaceWater;
    o.enabled=true;o.waveMode=1;o.waves=1;
    o.extinction={0,0,0};o.scattering={0,0,0};
    std::ofstream log(out/"irradiance.csv");
    log<<"case,mean,sigma,peak,mean_change\n";
    std::vector<float> prior;
    auto measure=[&](std::string name,float time) {
        r->draw(c,193,113,time);
        std::vector<float> row;
        double sum=0,square=0,delta=0;
        for(int y=8;y<110;y+=8)for(int x=8;x<188;x+=8) {
            float value=r->readRadiance(x,y).g;
            if(!prior.empty())delta+=std::abs(value-prior[row.size()]);
            row.push_back(value);
            sum+=value;square+=value*value;
        }
        double mean=sum/row.size(),sigma=std::sqrt(std::max(0.,square/row.size()-mean*mean));
        float peak=*std::max_element(row.begin(),row.end());
        log<<name<<','<<mean<<','<<sigma<<','<<peak<<','<<delta/row.size()<<std::endl;
        if(name=="moving")require(delta/row.size()>.005,"static caustics");
        prior=row;
        require(glGetError()==GL_NO_ERROR,"generic water GL state");
        return sigma;
    };
    o.caustics=false;
    double off=measure("off",.83f);
    o.caustics=true;
    double focused=measure("focused",.83f);
    require(focused>off+.01,"no optical focusing on floor");
    measure("moving",.93f);
}
#endif
}
int main(int argc,char **argv)try {
    if(argc!=4)return 2;
    fs::path out(argv[1]);
    int w=std::stoi(argv[2]),h=std::stoi(argv[3]);
    fs::create_directories(out);
    Display display;
    display.start(w,h,true);
#ifndef GAZE_BASELINE
    if(w<1000)floorProbe(out);
#endif
    std::ofstream log(out/"sea.csv");
    log<<"case,seconds,wall_ms,grid,focus\n";
    for(bool ocean:{false,true}) {
        auto m=ocean?coast():lido();
        auto r=createOpenGL(m,{false,true,2});
        auto c=ocean?camera({-.5f,1.87f,3.8f},{1.53f,-1.34f,-6.61f},60):
                     camera({.18f,2.83f,3.1f},{-.28f,-.72f,-1.39f},62);
        c.sky.hour=ocean?8.21f:13.12f;
        c.grade.exposure=ocean?-1.f:-1.22f;
        std::string name=ocean?"shore":"lido";
        auto draw=[&](std::string label,float t=1.48f) {
            auto start=std::chrono::steady_clock::now();
            auto stats=r->draw(c,w,h,t);
            glFinish();
            double elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
            std::cout<<label<<" "<<elapsed<<" ms"<<std::endl;
#ifndef GAZE_BASELINE
            auto &o=c.graphics.interfaceWater;
            int tier=c.graphics.quality==-1?2:c.graphics.quality;
            int size=o.waveMode && tier?(tier>=3?256:tier==2?128:64):0;
            require(stats.waveGrid==size,"wave quality or unsupported backend");
            require(stats.solarCaustics==bool(size && o.caustics),"solar focus");
            log<<label<<','<<t<<','<<elapsed<<','<<stats.waveGrid<<','<<stats.solarCaustics<<std::endl;
#endif
            require(glGetError()==GL_NO_ERROR,"water GL state");
            r->save(out/(label+".png"));
        };
#ifdef GAZE_BASELINE
        draw(name+"-original");
#else
        auto &o=c.graphics.interfaceWater;
        o.enabled=true;
        o.scattering={.009f,.139f,.174f};
        o.waves=ocean?.93f:1.04f;
        draw(name+"-off");
        o.waveMode=ocean?2:1;
        o.caustics=false;
        draw(name+"-waves");
        o.caustics=true;
        draw(name+"-on");
        if(ocean) {
            o.debug=3;
            draw("shore-foam");
            o.debug=0;
        } else {
            auto above=c;
            c.eye={.78f,-.24f,.75f};c.target={.05f,-1.64f,-.21f};c.fov=81;
            o.caustics=false;draw("floor-off");
            o.caustics=true;draw("floor-on");
            c=above;
        }
        if(w==640) {
            fs::create_directories(out/name);
            for(int i=0;i<25;i++) {
                std::ostringstream frame;
                frame<<name<<"/f"<<std::setfill('0')<<std::setw(3)<<i;
                draw(frame.str(),1.48f+i*.05f);
            }
            draw(name+"-repeat");
            c.graphics.quality=1;draw(name+"-medium");
            c.graphics.quality=3;draw(name+"-ultra");
            c.graphics.quality=0;draw(name+"-low");
        }
#endif
    }
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

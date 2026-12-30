#include "Lighting.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <string>

namespace gaze {
namespace {
bool positive(float v) { return v>=0 && std::isfinite(v); }
bool finite(glm::vec3 v) { return std::isfinite(glm::dot(v,v)); }
void check(bool valid, const char *why) {
    if (!valid) throw std::invalid_argument(why);
}
bool ascending(const std::vector<float> &v) {
    return !v.empty() && std::all_of(v.begin(),v.end(),positive) &&
        std::adjacent_find(v.begin(),v.end(),std::greater_equal<float>())==v.end();
}
struct Interval { size_t a,b; float t; };
Interval interval(const std::vector<float> &v, float x) {
    auto i = size_t(std::upper_bound(v.begin(),v.end(),x)-v.begin());
    if(i==0) return {0,0,0};
    if(i==v.size()) return {i-1,i-1,0};
    return {i-1,i,(x-v[i-1])/(v[i]-v[i-1])};
}
}
void Photometry::validate() const {
    check(ascending(vertical) && vertical.size()>=2 && vertical.back()<=180 &&
          ascending(horizontal) && horizontal.front()==0 &&
          (horizontal.back()==0 || horizontal.back()==90 ||
           horizontal.back()==180 || horizontal.back()==360) &&
          candela.size()==horizontal.size()*vertical.size() &&
          std::all_of(candela.begin(),candela.end(),positive),"Invalid Type C photometry");
}
Photometry Photometry::load(const std::filesystem::path &path) {
    std::ifstream file(path);
    std::string line;
    while(std::getline(file,line)) {
        if(line.starts_with("TILT=")) break;
    }
    check(line=="TILT=NONE" || line=="TILT=NONE\r","Expected LM-63 TILT=NONE");
    std::string data((std::istreambuf_iterator<char>(file)),{});
    std::replace(data.begin(),data.end(),',',' ');
    std::istringstream input(data);
    input.imbue(std::locale::classic());
    int lamps,nv,nh,type,units;
    float lumens,multiplier,width,length,height,ballast,reserved,watts;
    check(bool(input>>lamps>>lumens>>multiplier>>nv>>nh>>type>>units>>width>>length
                >>height>>ballast>>reserved>>watts) && lamps>0 && positive(multiplier)
                && nv>=2 && nv<=4096 && nh>0 && nh<=4096 && type==1 &&
                (units==1 || units==2),"Unsupported LM-63 header");
    Photometry p;
    p.vertical.resize(nv); p.horizontal.resize(nh); p.candela.resize(size_t(nv)*nh);
    for(auto *table : {&p.vertical,&p.horizontal,&p.candela})
        for(float &v:*table) check(bool(input>>v),"Truncated LM-63 table");
    for(float &v:p.candela) v*=multiplier;
    p.validate();
    return p;
}
float Photometry::sample(float polar,float azimuth) const {
    if(polar<vertical.front() || polar>vertical.back()) return 0;
    float a=std::fmod(std::abs(azimuth),360.f);
    if(azimuth<0) a=360-a;
    if(horizontal.back()<=180) a=std::min(a,360-a);
    if(horizontal.back()<=90) a=std::min(a,180-a);
    auto h=interval(horizontal,a),v=interval(vertical,polar);
    auto row=[&](size_t i){
        return std::lerp(candela[i*vertical.size()+v.a],candela[i*vertical.size()+v.b],v.t);
    };
    return std::lerp(row(h.a),row(h.b),h.t);
}
void Lighting::validate() const {
    check(positive(ambient) && positive(sun),"Invalid environment multiplier");
    for(auto &p:profiles) p.validate();
    for(auto &l:lights) {
        check(l.type>=LightType::Directional && l.type<=LightType::Rectangle &&
              finite(l.position) && finite(l.color) && finite(l.direction) && finite(l.right)
              && glm::all(glm::greaterThanEqual(l.color,glm::vec3(0))) &&
              finite(l.color*l.intensity) && positive(l.intensity) && positive(l.range) &&
              positive(l.radius) && glm::length(glm::cross(l.direction,l.right))>1.e-6f,
              "Invalid emitter");
        check(l.profile>=-1 && (l.profile<0 || (size_t(l.profile)<profiles.size() &&
              (l.type==LightType::Point || l.type==LightType::Spot))),"Invalid IES assignment");
        if(l.type==LightType::Spot)
            check(positive(l.inner) && l.inner<l.outer && l.outer<=1.5707964f,"Invalid spot angles");
        if(l.type==LightType::Rectangle)
            check(l.size.x>0 && l.size.y>0 && positive(l.size.x*l.size.y),"Invalid emitting area");
    }
}
PackedLight::PackedLight(const Light &l) {
    auto z=glm::normalize(l.direction), y=glm::normalize(glm::cross(l.right,z));
    positionRange={l.position,l.range};
    powerType={l.color*l.intensity,float(l.type)};
    axisOuter={z,std::cos(l.outer)};
    rightWidth={glm::cross(z,y),.5f*l.size.x};
    upHeight={y,.5f*l.size.y};
    params={std::cos(l.inner),float(l.profile),l.radius*l.radius,0};
}
}

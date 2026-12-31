#pragma once
#include <glm/glm.hpp>
#include <filesystem>
#include <cstdint>

namespace gaze {
struct Metering {
    int mode=0,look=0; // legacy, calibrated, physical, automatic
    bool hdr=false;
    float aperture=4,shutter=.008f,iso=100;
    float rise=1.6f,fall=3.5f,local=0;
    float peak=1000,white=203;
    bool operator==(const Metering &) const=default;
};
class DisplayTransform {
    uint32_t gatherProgram=0,adaptProgram=0,histogram=0,tiles=0,state=0,lut=0,pq=0;
    int width=0,height=0,look=0;
    bool prepared=false;
    void grade(int selected);
public:
    ~DisplayTransform();
    void release();
    void histogramPass(uint32_t frame,int w,int h,const Metering &m);
    void adapt(const Metering &m,float dt,bool continuous);
    void bind(uint32_t program,const Metering &m) const;
    uint32_t exposureTexture() const {return state;}
    glm::vec4 read() const;
    void save(const std::filesystem::path &path) const;
};
}

#include "DisplayTransform.hpp"
#include "Shader.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <vector>
#include <memory>
#include <cstdlib>
#include <array>

extern "C" unsigned char *stbi_zlib_compress(unsigned char *,int,int *,int);
namespace gaze {
namespace {
GLuint image(int w,int h,GLenum format) {
    GLuint id=0;
    glCreateTextures(GL_TEXTURE_2D,1,&id);
    glTextureStorage2D(id,1,format,w,h);
    glTextureParameteri(id,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTextureParameteri(id,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTextureParameteri(id,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTextureParameteri(id,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    return id;
}
constexpr int edge=33;
void big(std::ostream &out,uint32_t x) {
    for(int s:{24,16,8,0})out.put(char(x>>s));
}
void chunk(std::ostream &out,const char *name,const uint8_t *bytes,int n) {
    static const auto table=[]{
        std::array<uint32_t,256> result{};
        for(uint32_t i=0;i<256;i++) {
            uint32_t c=i;
            for(int bit=0;bit<8;bit++)c=(c>>1)^((c&1)?0xedb88320u:0);
            result[i]=c;
        }
        return result;
    }();
    big(out,uint32_t(n));
    out.write(name,4);
    if(n)out.write(reinterpret_cast<const char*>(bytes),n);
    uint32_t crc=~0u;
    auto add=[&](uint8_t v){crc=(crc>>8)^table[(crc^v)&255];};
    for(int i=0;i<4;i++)add(uint8_t(name[i]));
    for(int i=0;i<n;++i)add(bytes[i]);
    big(out,~crc);
}
}
DisplayTransform::~DisplayTransform() {
    release();
    glDeleteProgram(gatherProgram);glDeleteProgram(adaptProgram);
}
void DisplayTransform::release() {
    glDeleteBuffers(1,&histogram);
    for(auto id:{tiles,state,lut,pq})glDeleteTextures(1,&id);
    histogram=tiles=state=lut=pq=0;
    width=height=look=0;
    prepared=false;
}
void DisplayTransform::grade(int selected) {
    if(selected==look)return;
    glDeleteTextures(1,&lut);
    lut=0;look=selected;
    if(!look)return;
    // Two 33-cubed transforms in the bounded scene-linear domain.
    // The cross-channel correction is intentionally weaker near peak white.
    std::vector<glm::vec3> encoded;
    encoded.reserve(edge*edge*edge);
    for(int b=0;b<edge;b++)for(int g=0;g<edge;g++)for(int r=0;r<edge;r++) {
        glm::vec3 c=glm::vec3(r,g,b)/float(edge-1);
        float y=glm::dot(c,glm::vec3(.2126f,.7152f,.0722f));
        glm::vec3 bias=look==1?glm::vec3(.17f,.015f,-.21f):glm::vec3(-.14f,.014f,.19f);
        glm::vec3 adjusted=c+c*(1.f-c)*(bias+(c-y)*.25f);
        encoded.push_back(adjusted);
    }
    glCreateTextures(GL_TEXTURE_3D,1,&lut);
    glTextureStorage3D(lut,1,GL_RGB16F,edge,edge,edge);
    glTextureSubImage3D(lut,0,0,0,0,edge,edge,edge,GL_RGB,GL_FLOAT,encoded.data());
    for(auto axis:{GL_TEXTURE_WRAP_S,GL_TEXTURE_WRAP_T,GL_TEXTURE_WRAP_R})
        glTextureParameteri(lut,axis,GL_CLAMP_TO_EDGE);
    glTextureParameteri(lut,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTextureParameteri(lut,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
}
void DisplayTransform::histogramPass(uint32_t frame,int w,int h,const Metering &m) {
    if(!gatherProgram)gatherProgram=computeProgram("luminance.comp");
    if(!adaptProgram)adaptProgram=computeProgram("meter.comp");
    if(width!=w || height!=h) {
        release();
        width=w;height=h;
        glCreateBuffers(1,&histogram);
        glNamedBufferStorage(histogram,256*sizeof(GLuint),nullptr,GL_DYNAMIC_STORAGE_BIT);
        tiles=image((w+15)/16,(h+15)/16,GL_R16F);
        state=image(1,1,GL_RGBA32F);
    }
    if(m.hdr && !pq)pq=image(w,h,GL_RGBA16);
    if(!m.hdr && pq){glDeleteTextures(1,&pq);pq=0;}
    grade(std::clamp(m.look,0,2));
    GLuint zero=0;
    glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);
    glClearNamedBufferData(histogram,GL_R32UI,GL_RED_INTEGER,GL_UNSIGNED_INT,&zero);
    glUseProgram(gatherProgram);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER,0,histogram);
    glBindTextureUnit(0,frame);
    glBindImageTexture(0,tiles,0,GL_FALSE,0,GL_WRITE_ONLY,GL_R16F);
    glDispatchCompute((w+15)/16,(h+15)/16,1);
    glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT|GL_TEXTURE_FETCH_BARRIER_BIT);
}
void DisplayTransform::adapt(const Metering &m,float dt,bool continuous) {
    float count=float(width)*height;
    float n=std::clamp(m.aperture,.5f,64.f);
    float t=std::clamp(m.shutter,.00001f,60.f),iso=std::clamp(m.iso,1.f,204800.f);
    float ev100=std::log2(n*n/t*100.f/iso);
    float manual=m.mode==2?-ev100-std::log2(1.2f):0.f;
    glUseProgram(adaptProgram);
    glBindImageTexture(0,state,0,GL_FALSE,0,GL_READ_WRITE,GL_RGBA32F);
    glMemoryBarrier(GL_SHADER_IMAGE_ACCESS_BARRIER_BIT);
    glUniform4f(0,count*.02f,count*.98f,-16,12);
    glUniform4f(1,glm::clamp(dt,0.f,1.f),glm::clamp(m.rise,.01f,20.f),glm::clamp(m.fall,.01f,20.f),manual);
    glUniform2i(2,m.mode==3,continuous && prepared);
    glDispatchCompute(1,1,1);
    glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT|GL_SHADER_IMAGE_ACCESS_BARRIER_BIT|GL_TEXTURE_UPDATE_BARRIER_BIT);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER,0,0);
    prepared=true;
}
void DisplayTransform::bind(uint32_t program,const Metering &m) const {
    glBindTextureUnit(6,tiles);
    glBindTextureUnit(7,state);
    glBindTextureUnit(8,lut);
    glBindImageTexture(0,pq,0,GL_FALSE,0,GL_WRITE_ONLY,GL_RGBA16);
    float peak=glm::clamp(m.peak,400.f,10000.f);
    glProgramUniform4f(program,13,1,glm::clamp(m.local,0.f,1.f),lut?float(edge):0.f,pq?peak:0.f);
    glProgramUniform1f(program,14,glm::clamp(m.white,80.f,std::min(400.f,peak)));
}
glm::vec4 DisplayTransform::read() const {
    if(!prepared)throw std::logic_error("Metering is disabled");
    glm::vec4 value;
    glGetTextureImage(state,0,GL_RGBA,GL_FLOAT,sizeof(value),&value[0]);
    return value;
}
void DisplayTransform::save(const std::filesystem::path &path) const {
    if(!pq)throw std::logic_error("Enable calibrated HDR export before drawing");
    // RGB16 PNG with cICP (BT.2020 primaries, ST 2084, identity matrix, full range).
    glMemoryBarrier(GL_TEXTURE_UPDATE_BARRIER_BIT);
    std::vector<uint16_t> pixel(size_t(width)*height*4);
    glGetTextureImage(pq,0,GL_RGBA,GL_UNSIGNED_SHORT,GLsizei(pixel.size()*2),pixel.data());
    std::vector<uint8_t> raw(size_t(width*6+1)*height);
    for(int y=0;y<height;y++) {
        auto row=raw.data()+size_t(y)*(width*6+1);
        *row++=1; // PNG Sub filter operates on bytes, not on 16-bit samples.
        for(int x=0;x<width;x++)for(int k=0;k<3;k++) {
            auto v=pixel[4*(size_t(height-1-y)*width+x)+k];
            row[6*x+2*k]=uint8_t(v>>8);row[6*x+2*k+1]=uint8_t(v);
        }
        for(int i=width*6-1;i>=6;i--)row[i]-=row[i-6];
    }
    int length=0;
    std::unique_ptr<uint8_t,decltype(&std::free)> compressed(stbi_zlib_compress(raw.data(),int(raw.size()),&length,5),&std::free);
    if(!compressed)throw std::runtime_error("HDR PNG compression failed");
    std::ofstream out(path,std::ios::binary);
    out.write("\x89PNG\r\n\x1a\n",8);
    uint8_t ihdr[]={0,0,uint8_t(width>>8),uint8_t(width),0,0,uint8_t(height>>8),uint8_t(height),16,2,0,0,0};
    uint8_t cicp[]={9,16,0,1};
    chunk(out,"IHDR",ihdr,13);chunk(out,"cICP",cicp,4);
    chunk(out,"IDAT",compressed.get(),length);chunk(out,"IEND",nullptr,0);
    out.close();
    if(!out)throw std::runtime_error("HDR PNG write failed");
}
}

#include "TileArchive.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <stdexcept>

namespace gaze {
namespace {
using u32=uint32_t;
using Bytes=std::vector<uint8_t>;
using RGB=std::array<int,3>;
constexpr unsigned side=TileArchive::side,pitch=TileArchive::pitch,border=TileArchive::border;
constexpr u32 signature=0x31545a47; // GZT1, little endian
struct Header {u32 magic,width,bc1,count,check;};
void require(bool ok){if(!ok)throw std::runtime_error("Invalid virtual texture archive");}
u32 checksum(const void *p,size_t n) {
    u32 h=2166136261u;
    auto b=static_cast<const uint8_t*>(p);
    while(n--)h=(h^*b++)*16777619u;
    return h;
}
u32 pack(RGB c){return (c[0]>>3)<<11 | (c[1]>>2)<<5 | (c[2]>>3);}
RGB unpack(u32 p) {
    int r=(p>>11)&31,g=(p>>5)&63,b=p&31;
    return {(r<<3)|(r>>2),(g<<2)|(g>>4),(b<<3)|(b>>2)};
}
using Palette=std::array<RGB,4>;
Palette palette(u32 a,u32 b) {
    Palette p{unpack(a),unpack(b)};
    for(int k=0;k<3;k++) {
        p[2][k]=(2*p[0][k]+p[1][k])/3;
        p[3][k]=(p[0][k]+2*p[1][k])/3;
    }
    return p;
}
int distance(RGB a,RGB b) {
    int d=0;
    for(int k=0;k<3;k++)d+=(a[k]-b[k])*(a[k]-b[k]);
    return d;
}
// Endpoints from two farthest-point sweeps in encoded RGB. Use only BC1's
// four-colour mode, including on constant blocks.
Bytes encode(const Bytes &tile) {
    Bytes out;out.reserve(pitch*pitch/2);
    for(unsigned y=0;y<pitch;y+=4)for(unsigned x=0;x<pitch;x+=4) {
        RGB pixels[16];
        for(unsigned i=0;i<16;++i) {
            auto p=&tile[4*((y+i/4)*pitch+x+i%4)];
            pixels[i]={p[0],p[1],p[2]};
        }
        auto far=[&](RGB a) {
            int best=-1;
            RGB b{};
            for(auto c:pixels)if(int d=distance(c,a);d>best){b=c;best=d;}
            return b;
        };
        auto start=far(pixels[0]);
        u32 a=pack(start),b=pack(far(start));
        if(a<b)std::swap(a,b);
        if(a==b){if(a==65535)--b;else ++a;}
        auto colors=palette(a,b);
        u32 indices=0;
        for(int i=0;i<16;++i) {
            int best=INT32_MAX;
            u32 choice=0;
            for(u32 j=0;j<4;++j)if(int d=distance(pixels[i],colors[j]);d<best){best=d;choice=j;}
            indices|=choice<<(2*i);
        }
        for(u32 word:{a|(b<<16),indices})for(int i=0;i<4;i++)out.push_back(uint8_t(word>>(8*i)));
    }
    return out;
}
TileArchive describe(unsigned width,bool bc1) {
    require(std::endian::native==std::endian::little && width>=side && width<=16384 && std::has_single_bit(width));
    TileArchive a;
    a.width=width;a.bc1=bc1;
    unsigned count=0;
    for(unsigned w=width;w;w>>=1) {
        if(w==side)a.tail=a.levels;
        ++a.levels;
        a.offsets.push_back(count);
        auto n=std::max(1u,w/side);
        count+=n*n;
    }
    a.checksums.resize(count);
    return a;
}
Bytes mip(const Bytes &source,unsigned w) {
    static const auto linear=[](){
        std::array<float,256> values{};
        for(int i=0;i<256;i++) {
            float s=i/255.f;
            values[i]=s<=.04045f?s/12.92f:std::pow((s+.055f)/1.055f,2.4f);
        }
        return values;
    }();
    Bytes result(w*w,255);
    for(unsigned y=0;y<w;y+=2)for(unsigned x=0;x<w;x+=2)for(int c=0;c<3;c++) {
        auto i=4*(y*w+x)+c;
        float v=.25f*(linear[source[i]]+linear[source[i+4]]+linear[source[i+4*w]]+linear[source[i+4*w+4]]);
        float s=v<=.0031308f?12.92f*v:1.055f*std::pow(v,1.f/2.4f)-.055f;
        result[y*w+2*x+c]=uint8_t(std::clamp(std::lround(s*255.f),0l,255l));
    }
    return result;
}
}
std::vector<uint8_t> decodeBC1(std::span<const uint8_t> data) {
    require(data.size()==pitch*pitch/2);
    Bytes out(pitch*pitch*4,255);
    for(unsigned y=0;y<pitch;y+=4)for(unsigned x=0;x<pitch;x+=4) {
        u32 a=data[0]+256u*data[1],b=data[2]+256u*data[3];
        require(a>b);
        auto colors=palette(a,b);
        for(unsigned i=0;i<16;++i) {
            auto c=colors[(data[4+i/4]>>(2*(i%4)))&3];
            std::copy(c.begin(),c.end(),out.begin()+4*((y+i/4)*pitch+x+i%4));
        }
        data=data.subspan(8);
    }
    return out;
}
void writeTiles(const std::filesystem::path &file,unsigned width,std::span<const uint8_t> data,bool bc1) {
    auto a=describe(width,bc1);
    require(data.size()==size_t(width)*width*4);
    for(size_t i=3;i<data.size();i+=4)require(data[i]==255);
    Bytes level(data.begin(),data.end()),tile(pitch*pitch*4);
    std::ofstream out(file,std::ios::binary);
    out.seekp(std::streamoff(sizeof(Header)+4*a.checksums.size()));
    unsigned id=0;
    for(unsigned w=width;w;w>>=1) {
        for(unsigned y=0;y<w;y+=side)for(unsigned x=0;x<w;x+=side) {
            for(unsigned j=0;j<pitch;j++)for(unsigned i=0;i<pitch;i++) {
                auto src=4*(((y+j-border)&(w-1))*w+((x+i-border)&(w-1)));
                std::copy_n(&level[src],4,&tile[4*(j*pitch+i)]);
            }
            Bytes encoded;
            if(bc1)encoded=encode(tile);
            auto &bytes=bc1?encoded:tile;
            a.checksums[id++]=checksum(bytes.data(),bytes.size());
            out.write(reinterpret_cast<const char*>(bytes.data()),std::streamsize(bytes.size()));
            require(out.good());
        }
        if(w>1)level=mip(level,w);
    }
    Header h{signature,width,u32(bc1),id,checksum(a.checksums.data(),4*id)};
    out.seekp(0);
    out.write(reinterpret_cast<const char*>(&h),sizeof(h));
    out.write(reinterpret_cast<const char*>(a.checksums.data()),4*id);
    out.close();require(out.good());
}
std::shared_ptr<const TileArchive> openTiles(const std::filesystem::path &file,size_t budget,unsigned reads) {
    Header h{};
    std::ifstream in(file,std::ios::binary);
    in.read(reinterpret_cast<char*>(&h),sizeof(h));
    require(in.good() && h.magic==signature && h.bc1<=1 && reads>0);
    auto a=std::make_shared<TileArchive>(describe(h.width,h.bc1!=0));
    require(h.count==a->checksums.size());
    in.read(reinterpret_cast<char*>(a->checksums.data()),4*h.count);
    require(in.good() && checksum(a->checksums.data(),4*h.count)==h.check);
    in.seekg(0,std::ios::end);
    require(in.good() && uint64_t(in.tellg())==sizeof(Header)+uint64_t(h.count)*(4+a->bytes()));
    a->file=std::filesystem::absolute(file);
    a->budget=budget;
    a->reads=reads;
    return a;
}
std::vector<uint8_t> TileArchive::read(std::ifstream &in,unsigned id) const {
    auto expected=checksums.at(id);
    Bytes data(bytes());
    in.clear();
    in.seekg(std::streamoff(sizeof(Header)+4*checksums.size()+uint64_t(id)*data.size()));
    in.read(reinterpret_cast<char*>(data.data()),std::streamsize(data.size()));
    require(in.good() && checksum(data.data(),data.size())==expected);
    return data;
}
}

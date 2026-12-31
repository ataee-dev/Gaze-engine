#include "Lightmap.hpp"
#include "Transport.hpp"
#include <algorithm>
#include <atomic>
#include <bit>
#include <cmath>
#include <fstream>
#include <stdexcept>
#include <thread>
namespace gaze {
using namespace glm;
namespace {
constexpr float pi=3.14159265359f;
constexpr uint32_t marker=0x324d4c47; // GLM2, little-endian format
static_assert(sizeof(Irradiance)==32);
static_assert(std::endian::native==std::endian::little);
void demand(bool ok,const char *reason) {
    if(!ok)throw std::runtime_error(reason);
}
size_t pixelCount(const Map &map,unsigned size) {
    demand(size>=4 && size<=512,"Invalid lightmap resolution");
    size_t faces=0;
    for(const auto &b:map.batches) {
        demand(b.transforms.size()==1 && b.indices.size()%3==0 &&
               b.heightMap<0 && b.alphaMode==AlphaMode::Opaque && b.metallic==0 && b.color<0 && b.mr<0 && b.cutoff<0 &&
               b.normal<0 && b.alpha==1 && b.emission<0 && b.response==Response::Standard,
               "Baker requires static, opaque, constant diffuse material and one transform per batch");
        for(auto &v:b.vertices)demand(v.color==vec4(1),"Baker requires uniform vertex colours");
        faces+=b.indices.size()/3;
    }
    demand(faces && faces<=4194304u/(size*size),"Lightmap exceeds 128 MiB, lower per-face resolution");
    return faces*size*size;
}
// A change detector for stale geometry, material or light data, independent of struct padding.
uint64_t signature(const Map &map) {
    uint64_t value=14695981039346656037ull;
    auto word=[&](uint32_t x){value=(value^x)*1099511628211ull;};
    auto real=[&](float f){word(std::bit_cast<uint32_t>(f));};
    auto vector=[&](const auto &v){for(int i=0;i<v.length();i++)real(v[i]);};
    for(const auto &b:map.batches) {
        word(uint32_t(b.indices.size()));
        for(auto i:b.indices) {vector(b.vertices.at(i).p);vector(b.vertices.at(i).n);}
        for(int i=0;i<4;i++)vector(b.transforms[0][i]);
        vector(b.tint);vector(b.dielectric);vector(b.emissive);
    }
    for(const auto &l:map.lighting.lights) {
        PackedLight p(l);
        for(auto v:{p.positionRange,p.powerType,p.axisOuter,p.rightWidth,p.upHeight,p.params})vector(v);
    }
    for(const auto &p:map.lighting.profiles)
        for(const auto *values:{&p.vertical,&p.horizontal,&p.candela}) {
            word(uint32_t(values->size()));
            for(float f:*values)real(f);
        }
    return value;
}
template<class F> void parallel(size_t n,F work) {
    std::atomic<size_t> cursor{0};
    std::vector<std::jthread> pool;
    for(unsigned i=0;i<std::clamp(std::thread::hardware_concurrency(),1u,8u);++i)
        pool.emplace_back([&]{
            while(true) {
                size_t start=cursor.fetch_add(32);
                if(start>=n)return;
                for(size_t j=start;j<std::min(n,start+32);++j)work(j);
            }
        });
}
}
Lightmap bake(const Map &map,BakeSettings s) {
    map.lighting.validate();
    const unsigned n=s.resolution;
    const auto count=pixelCount(map,n);
    demand(s.rays>0 && s.rays<=4096 && s.areaGrid>0 && s.areaGrid<=64 && s.bounces<=16,
           "Invalid sampling settings");
    demand(!s.bounces || count*s.rays<=268435456u,"Ray cache exceeds 512 MiB");
    const Transport scene(map);
    auto faces=scene.faces();
    Lightmap result{n,signature(map),std::vector<Irradiance>(count)};
    // Store only the triangular half. The other half is filled by edge dilation.
    std::vector<unsigned> active;
    active.reserve(count/2+faces.size()*n);
    for(unsigned k=0;k<count;++k) if(k%n+k/n%n<n) active.push_back(k);
    std::vector<int> links(s.bounces?active.size()*s.rays:0,-1);
    std::vector<vec3> previous(count),next(count);
    parallel(active.size(),[&](size_t index) {
        unsigned k=active[index], id=k/(n*n);
        auto &f=faces[id];
        vec2 uv=vec2(k%n,k/n%n)/float(n-1);
        // Keep edge samples just inside the chart to avoid hitting adjacent faces.
        uv=mix(uv,vec2(1.f/3),.001f);
        vec3 p=f.origin+f.u*uv.x+f.v*uv.y;
        vec3 energy=scene.direct(map.lighting,p,f.normal,s.areaGrid);
        result.pixels[k].direct=vec4(energy,0);
        previous[k]=f.reflectance*energy/pi;
        if(!s.bounces)return;
        vec3 u=normalize(f.u),v=cross(f.normal,u);
        // Cosine-weighted golden-angle hemisphere, rotated per texel.
        float phase=float((k*2654435761u)>>8)*(2*pi/16777216.f);
        for(unsigned j=0;j<s.rays;++j) {
            float r2=(j+.5f)/s.rays,phi=phase+j*2.39996323f;
            vec3 d=sqrt(r2)*(cos(phi)*u+sin(phi)*v)+sqrt(1-r2)*f.normal;
            auto hit=scene.trace(p+f.normal*.0002f,d);
            if(hit.face<0 || dot(faces[hit.face].normal,d)>=0)continue;
            unsigned x=unsigned(hit.uv.x*(n-1)+.5f);
            unsigned y=std::min(n-1-x,unsigned(hit.uv.y*(n-1)+.5f));
            links[index*s.rays+j]=int(hit.face*n*n+y*n+x);
        }
    });
    for(unsigned bounce=0;bounce<s.bounces;bounce++) {
        parallel(active.size(),[&](size_t index) {
            unsigned k=active[index];
            vec3 total(0);
            for(unsigned j=0;j<s.rays;j++) {
                int hit=links[index*s.rays+j];
                if(hit>=0)total+=previous[hit];
            }
            vec3 energy=total*(pi/s.rays);
            next[k]=faces[k/(n*n)].reflectance*energy/pi;
            result.pixels[k].indirect+=vec4(energy,0);
        });
        previous.swap(next);
    }
    // A compact tent filter on indirect irradiance never spans different faces.
    for(unsigned k:active)previous[k]=vec3(result.pixels[k].indirect);
    for(unsigned k=0;k<count;++k) {
        unsigned x=k%n,y=k/n%n,base=k/(n*n)*n*n;
        if(x+y>=n) {
            unsigned extra=x+y-n+1;
            x-=extra/2;y-=(extra+1)/2;
            result.pixels[k].direct=result.pixels[base+y*n+x].direct;
        }
        vec3 sum(0);float w=0;
        for(int j=-1;j<=1;++j)for(int i=-1;i<=1;++i) {
            int a=int(x)+i,b=int(y)+j;
            if(a<0 || b<0 || a+b>=int(n))continue;
            float weight=(i==0?2.f:1.f)*(j==0?2.f:1.f);
            sum+=weight*previous[base+b*n+a];
            w+=weight;
        }
        result.pixels[k].indirect=vec4(sum/w,0);
    }
    return result;
}
void Lightmap::save(const std::filesystem::path &path) const {
    std::ofstream out(path,std::ios::binary);
    out.write(reinterpret_cast<const char*>(&marker),4);
    out.write(reinterpret_cast<const char*>(&size),4);
    out.write(reinterpret_cast<const char*>(&signature),8);
    out.write(reinterpret_cast<const char*>(pixels.data()),std::streamsize(pixels.size()*sizeof(Irradiance)));
    out.close();
    demand(bool(out),"Cannot save lightmap");
}
Lightmap Lightmap::read(const std::filesystem::path &path,const Map &map) {
    std::ifstream in(path,std::ios::binary);
    uint32_t magic=0;
    Lightmap data;
    in.read(reinterpret_cast<char*>(&magic),4);
    in.read(reinterpret_cast<char*>(&data.size),4);
    in.read(reinterpret_cast<char*>(&data.signature),8);
    demand(in && magic==marker,"Invalid lightmap header");
    size_t count=pixelCount(map,data.size);
    demand(data.signature==gaze::signature(map) && std::filesystem::file_size(path)==16+count*sizeof(Irradiance),
           "Stale or truncated lightmap");
    data.pixels.resize(count);
    in.read(reinterpret_cast<char*>(data.pixels.data()),std::streamsize(count*sizeof(Irradiance)));
    demand(bool(in),"Lightmap read error");
    return data;
}
void install(Map &map,Lightmap data) {
    demand(pixelCount(map,data.size)==data.pixels.size() && data.signature==signature(map),"Stale lightmap");
    for(auto &p:data.pixels)for(auto v:{p.direct,p.indirect})
        for(int i=0;i<4;++i)demand(std::isfinite(v[i]) && v[i]>=0,"Invalid irradiance");
    unsigned face=0;
    for(auto &b:map.batches) {
        std::vector<Vertex> unwrapped;
        unwrapped.reserve(b.indices.size());
        for(size_t i=0;i<b.indices.size();i+=3) {
            for(unsigned j=0;j<3;++j) {
                auto v=b.vertices.at(b.indices[i+j]);
                v.lightUV=vec3(j==1?1.f:0.f,j==2?1.f:0.f,float(face));
                unwrapped.push_back(v);
            }
            ++face;
        }
        b.vertices.swap(unwrapped);
        for(size_t i=0;i<b.indices.size();++i)b.indices[i]=uint32_t(i);
    }
    map.lightmap=std::move(data);
}
}

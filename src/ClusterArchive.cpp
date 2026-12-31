#include "ClusterArchive.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <stdexcept>
#include <type_traits>

namespace gaze {
namespace {
using namespace glm;
using u32=uint32_t;
constexpr u32 signature=0x31435a47; // GZC1, little endian
constexpr u32 maxPages=65536;
struct Header {u32 magic,count,stride,checksum;};
struct Record {
    vec4 sphere;
    float error;
    u32 baseVertices,baseIndices,detailVertices,detailIndices,baseHash,detailHash;
};
static_assert(sizeof(Record)==44 && sizeof(Vertex)==84 && sizeof(Header)==16);
static_assert(std::is_trivially_copyable_v<Vertex>);
void check(bool valid) {
    if(!valid)throw std::runtime_error("Invalid or truncated Gaze cluster archive");
}
template<class T> void send(std::ostream &out,const T *data,size_t n) {
    out.write(reinterpret_cast<const char*>(data),std::streamsize(n*sizeof(T)));
    check(out.good());
}
template<class T> void receive(std::istream &in,T *data,size_t n) {
    in.read(reinterpret_cast<char*>(data),std::streamsize(n*sizeof(T)));
    check(in.good());
}
template<class T> u32 hashData(const std::vector<T> &data,u32 h=2166136261u) {
    for(auto byte:std::as_bytes(std::span(data)))h=(h^std::to_integer<u32>(byte))*16777619u;
    return h;
}
u32 checksum(const ClusterGeometry &g){return hashData(g.indices,hashData(g.vertices));}
void counts(size_t v,size_t i) {
    check(v>=3 && v<=256 && i>=3 && i<=1536 && i%3==0);
}
void validate(const ClusterGeometry &g,vec4 bound) {
    counts(g.vertices.size(),g.indices.size());
    for(const auto &v:g.vertices) {
        for(auto f:std::bit_cast<std::array<float,21>>(v))check(std::isfinite(f));
        check(distance(v.p,vec3(bound))<=bound.w);
    }
    for(auto i:g.indices)check(i<g.vertices.size());
}
ClusterGeometry readMesh(std::ifstream &in,u32 v,u32 i,u32 expected,vec4 sphere) {
    ClusterGeometry mesh;
    counts(v,i);
    mesh.vertices.resize(v);
    mesh.indices.resize(i);
    receive(in,mesh.vertices.data(),v);
    receive(in,mesh.indices.data(),i);
    check(checksum(mesh)==expected);
    validate(mesh,sphere);
    return mesh;
}
}
void writeClusters(const std::filesystem::path &file,std::span<const ClusterPage> pages) {
    check(std::endian::native==std::endian::little && !pages.empty() && pages.size()<=maxPages);
    std::vector<Record> directory;
    for(const auto &p:pages) {
        check(std::isfinite(p.error) && p.error>0 && p.detail.indices.size()>p.base.indices.size());
        vec3 lo(1.e30f),hi(-1.e30f);
        for(auto mesh:{&p.base,&p.detail})for(auto &v:mesh->vertices) {
            lo=glm::min(lo,v.p);hi=glm::max(hi,v.p);
        }
        vec4 sphere((lo+hi)*.5f,length(hi-lo)*.50001f+1.e-6f);
        check(std::isfinite(sphere.w));
        validate(p.base,sphere);validate(p.detail,sphere);
        directory.push_back({sphere,p.error,u32(p.base.vertices.size()),u32(p.base.indices.size()),
            u32(p.detail.vertices.size()),u32(p.detail.indices.size()),checksum(p.base),checksum(p.detail)});
    }
    Header header{signature,u32(pages.size()),sizeof(Vertex),hashData(directory)};
    std::ofstream out(file,std::ios::binary);
    send(out,&header,1);send(out,directory.data(),directory.size());
    for(auto member:{&ClusterPage::base,&ClusterPage::detail})for(const auto &p:pages) {
        const auto &m=p.*member;
        send(out,m.vertices.data(),m.vertices.size());
        send(out,m.indices.data(),m.indices.size());
    }
    out.close();check(out.good());
}
Batch openClusters(const std::filesystem::path &file,size_t poolBytes,u32 uploads) {
    Header header{};
    std::ifstream in(file,std::ios::binary);
    receive(in,&header,1);
    check(std::endian::native==std::endian::little && header.magic==signature &&
        header.stride==sizeof(Vertex) && header.count && header.count<=maxPages && uploads);
    std::vector<Record> directory(header.count);
    receive(in,directory.data(),directory.size());
    check(hashData(directory)==header.checksum);
    auto archive=std::make_shared<ClusterArchive>();
    archive->file=std::filesystem::absolute(file);
    Batch b;
    vec3 lo(1.e30f),hi(-1.e30f);
    uint64_t offset=uint64_t(in.tellg());
    for(auto &r:directory) {
        counts(r.baseVertices,r.baseIndices);counts(r.detailVertices,r.detailIndices);
        check(r.detailIndices>r.baseIndices && r.error>0 && std::isfinite(r.error) &&
              r.sphere.w>0 && std::isfinite(r.sphere.w) && std::isfinite(length(vec3(r.sphere))));
        offset+=r.baseVertices*sizeof(Vertex)+r.baseIndices*sizeof(u32);
    }
    for(auto &r:directory) {
        auto base=readMesh(in,r.baseVertices,r.baseIndices,r.baseHash,r.sphere);
        archive->pages.push_back({r.sphere,r.error,u32(b.indices.size()),r.baseIndices,
            r.detailVertices,r.detailIndices,r.detailHash,offset});
        offset+=r.detailVertices*sizeof(Vertex)+r.detailIndices*sizeof(u32);
        for(auto i:base.indices)b.indices.push_back(i+u32(b.vertices.size()));
        b.vertices.insert(b.vertices.end(),base.vertices.begin(),base.vertices.end());
        lo=glm::min(lo,vec3(r.sphere)-r.sphere.w);
        hi=glm::max(hi,vec3(r.sphere)+r.sphere.w);
        archive->vertexStride=std::max(archive->vertexStride,r.detailVertices);
        archive->indexStride=std::max(archive->indexStride,r.detailIndices);
    }
    in.seekg(0,std::ios::end);
    check(in.good() && offset==uint64_t(in.tellg()));
    archive->slots=u32(std::min<size_t>(header.count,poolBytes/archive->slotBytes()));
    archive->uploads=std::min(uploads,archive->slots);
    b.clusters=archive;
    b.transforms.emplace_back(1.f);
    b.center=(lo+hi)*.5f;
    b.radius=length(hi-lo)*.5f;
    return b;
}
ClusterGeometry ClusterArchive::load(std::ifstream &in,size_t page) const {
    const auto &p=pages.at(page);
    in.clear();
    in.seekg(std::streamoff(p.offset));
    return readMesh(in,p.vertices,p.indices,p.checksum,p.sphere);
}
}

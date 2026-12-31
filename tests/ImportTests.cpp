#include "SceneKit.hpp"
#include <stb_image_write.h>

using namespace lab;
using namespace gaze;
void check(bool ok,const char *label) { if(!ok)throw std::runtime_error(label); }

int main()try {
    Display display;
    display.start(97,97,true);
    auto c=camera({0,0,3},{0,0,0},30);
    auto sample=[&](const Map &m,const char *label,int x=48) {
        auto r=createOpenGL(m,{true,true,0});
        r->draw(c,97,97,0);
        auto p=r->readRadiance(x,48);
        std::cout<<label<<" "<<p.r<<" "<<p.g<<" "<<p.b<<std::endl;
        check(glGetError()==GL_NO_ERROR,"GL error");
        return p;
    };
    Map m=scene();
    auto &b=material(m,vec3(1));
    b.unlit=true;
    quad(b,{0,0,0},{3,0,0},{0,3,0});
    for(auto &v:b.vertices){v.uv={.25f,.5f};v.uv1={.75f,.5f};}
    b.color=0;
    const unsigned char pixels[]={255,0,0,64,0,255,0,255};
    auto append=[](void *dst,void *src,int size) {
        auto &v=static_cast<Image*>(dst)->bytes;
        auto p=static_cast<unsigned char*>(src);
        v.insert(v.end(),p,p+size);
    };
    check(stbi_write_png_to_func(append,&m.images.emplace_back(),2,1,4,pixels,8)!=0,"fixture");
    auto &view=b.views[size_t(Slot::Base)];
    view.sampler.magFilter=9728;
    check(sample(m,"UV0")==vec3(1,0,0),"first channel");
    view.channel=1;
    check(sample(m,"UV1")==vec3(0,1,0),"second channel");
    view.offset.x=.5f;
    check(sample(m,"repeat")==vec3(1,0,0),"UV transform");
    view.sampler.wrapS=33071;
    check(sample(m,"clamp")==vec3(0,1,0),"clamp");
    b.unlit=false;
    b.emission=0;
    b.emissive=vec3(1);
    check(sample(m,"independent emission")==vec3(1,0,0),"separate UV per usage");
    auto alpha=scene();
    auto card=[&](vec3 color,float weight,float z,float tilt=0.f) {
        auto &a=material(alpha,color);
        a.unlit=true;
        a.alphaMode=weight<1?AlphaMode::Blend:AlphaMode::Opaque;
        a.alpha=weight;
        quad(a,{0,0,z},{3,0,tilt},{0,3,0});
    };
    card({0,0,1},1,-1);
    card({1,0,0},0,0);
    check(sample(alpha,"transparent")==vec3(0,0,1),"alpha zero");
    alpha.batches.back().alpha=.5f;
    check(length(sample(alpha,"half coverage")-vec3(.5f,0,.5f))<.002f,"linear compositing");
    alpha.batches.pop_back();
    card({1,0,0},.5f,0,1);
    card({0,1,0},.4f,0,-1);
    auto first=sample(alpha,"intersect A",20);
    std::swap(alpha.batches[1],alpha.batches[2]);
    auto second=sample(alpha,"intersect B",20);
    check(first.r>0 && first.g>0 && std::abs(first.b-.3f)<.002f && length(first-second)<.002f,"intersecting blend");
    auto samples=fs::path("tests/assets/khronos");
    Map transform(samples/"TextureTransformTest/TextureTransformTest.gltf");
    check(transform.batches.size()==9 && std::abs(transform.batches[3].views[0].rotation-.392699f)<.001f &&
          transform.batches[0].vertices.at(0).n.z>.99f,"KHR_texture_transform with implicit normals");
    Map modes(samples/"AlphaBlendModeTest.glb");
    std::array<int,3> counts{};
    for(auto &a:modes.batches)counts.at(size_t(a.alphaMode))++;
    check(counts[0] && counts[1] && counts[2],"imported alpha modes");
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

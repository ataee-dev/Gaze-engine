#include "Clusters.hpp"
#include <glm/gtc/matrix_transform.hpp>
#include <iostream>
#include <random>
using namespace gaze;
using namespace glm;
int main()try {
    Clusters grid;
    std::mt19937 rng(321);
    std::uniform_real_distribution<float> d(-1,1);
    auto vp=perspective(radians(68.f),1.661f,.09f,1400.f)*
            lookAt(vec3(2,1,2),vec3(-2,2,-10),vec3(0,1,0));
    constexpr int width=931,height=561;
    int tests=0;
    for(int view=0;view<2;view++) {
        if(view)vp=scale(vp,vec3(1,-1,1));
        std::vector<PackedLight> lights;
        for(int i=0;i<320;++i) {
            Light l;
            l.position={20*d(rng),10*d(rng),30*d(rng)-12};
            l.range=i<3?0:4.5f+.4f*d(rng);
            lights.emplace_back(l);
        }
        if(!grid.build(lights,vp,width,height,32u<<20))throw std::runtime_error("budget");
        for(unsigned i=0;i<lights.size();++i)for(int j=0;j<800;++j) {
            vec3 direction(d(rng),d(rng),d(rng));
            direction/=std::max(1.f,length(direction));
            vec4 source=lights[i].positionRange;
            vec3 position=vec3(source)+direction*source.w;
            vec4 clip=vp*vec4(position,1);
            if(clip.w<=0 || any(greaterThanEqual(abs(vec3(clip)),vec3(clip.w))))continue;
            ivec2 xy=ivec2((.5f*vec2(clip)/clip.w+.5f)*vec2(width,height))/Clusters::tile;
            int k=(Clusters::slice(clip.w)*grid.ny+xy.y)*grid.nx+xy.x;
            auto begin=grid.offsets.begin()+grid.offsets[k],end=grid.offsets.begin()+grid.offsets[k+1];
            if(!std::binary_search(begin,end,i))throw std::runtime_error("visible light culled");
            ++tests;
        }
        if(grid.build(lights,vp,width,height,4*(grid.cells()+1)))
            throw std::runtime_error("overflow not reported");
    }
    std::cout<<tests<<" on-screen samples covered, overflow reported in both views\n";
    return tests>10000?0:1;
}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}

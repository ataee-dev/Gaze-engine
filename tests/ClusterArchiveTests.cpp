#include "ClusterArchive.hpp"
#include <iostream>
#include <limits>
#include <stdexcept>
using namespace gaze;
void require(bool ok){if(!ok)throw std::runtime_error("Cluster archive assertion");}
template<class F> void reject(F f){
    try { f(); } catch(const std::runtime_error &) {return;}
    throw std::runtime_error("Invalid geometry accepted");
}
int main(int argc,char **argv) {
    require(argc==2);
    std::filesystem::path file=argv[1];
    std::vector<ClusterPage> pages;
    for(int k=0;k<8;++k) {
        ClusterGeometry base;
        for(glm::vec3 p: {glm::vec3(0),glm::vec3(1,0,0),glm::vec3(0,1,0)})
            base.vertices.push_back({p+glm::vec3(k,0,0),{0,0,1},{}});
        base.indices={0,1,2};
        ClusterGeometry detail=base;
        detail.vertices.push_back({{k+.4f,.3f,.1f},{0,0,1},{}});
        detail.indices={0,1,3,1,2,3,2,0,3};
        pages.push_back({base,detail,.1f});
    }
    writeClusters(file,pages);
    auto batch=openClusters(file,800,4);
    auto &a=*batch.clusters;
    require(batch.vertices.size()==24 && batch.indices.back()==23 && a.pages.size()==8);
    require(a.slots==2 && a.uploads==2 && a.slotBytes()==372);
    require(!openClusters(file,300,1).clusters->slots);
    {
        std::ifstream in(file,std::ios::binary);
        for(unsigned j:{7,1,6,0}) {
            auto g=a.load(in,j);
            require(g.vertices[3].p.x==j+.4f && g.indices==pages[j].detail.indices);
        }
    }
    auto corrupt=[&](size_t offset){
        std::fstream f(file,std::ios::binary|std::ios::in|std::ios::out);
        f.seekg(offset);
        char c=char(f.get()^1);
        f.seekp(offset);f.put(c);
    };
    corrupt(a.pages[4].offset);
    // Opening the archive loads only the directory and pinned level.
    auto other=openClusters(file,800,1);
    {
        std::ifstream in(file,std::ios::binary);
        reject([&]{other.clusters->load(in,4);});
        require(other.clusters->load(in,5).vertices.size()==4);
    }
    std::filesystem::resize_file(file,a.pages.back().offset+1);
    reject([&]{openClusters(file,800,1);});
    for(size_t offset:{0,25,400}) {
        writeClusters(file,pages);
        corrupt(offset);
        reject([&]{openClusters(file,800,1);});
    }
    pages[1].base.indices[0]=4;
    reject([&]{writeClusters(file,pages);});
    pages[1].base.indices[0]=0;
    pages[2].detail.vertices[0].uv.x=std::numeric_limits<float>::quiet_NaN();
    reject([&]{writeClusters(file,pages);});
    std::cout<<"8 clusters, 2 slots, 4 random accesses, 7 damaged inputs rejected\n";
}

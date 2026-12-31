#pragma once
#include "Renderer.hpp"
#include <unordered_map>
#include <stdexcept>

namespace gaze {
// Match before expanding authored placements into individual mesh instances.
// A nonzero ID is unique within one source, even across a visibility change.
struct PlacementGroup {
    using Items=std::vector<const Placement*>;
    Items old,now;
    std::vector<int> links;
    struct PoseHash {
        size_t operator()(const Placement *p) const {
            size_t h=0;
            for(int i=0;i<4;i++)for(int j=0;j<4;j++)
                h^=std::hash<float>{}(p->world[i][j])+0x9e3779b9+(h<<6)+(h>>2);
            return h;
        }
    };
    struct SamePose {
        bool operator()(const Placement *a,const Placement *b) const {
            return a->world==b->world && a->single==b->single;
        }
    };
    void match() {
        links.assign(now.size(),-1);
        std::unordered_map<uint64_t,int> ids;
        std::unordered_map<const Placement*,std::vector<int>,PoseHash,SamePose> poses;
        for(int i=0;i<int(old.size());i++) {
            if(auto id=old[i]->id)ids.emplace(id,i);
            else poses[old[i]].push_back(i);
        }
        // Anonymous legacy placements retain exact poses through a reorder.
        // Only infer a moving pair when it is unambiguous. Reject history for
        // new or ambiguous instances instead of importing a neighbour's pose.
        int moving=-1;
        for(int i=0;i<int(now.size());i++) {
            auto *p=now[i];
            if(p->id) {
                auto [it,inserted]=ids.emplace(p->id,-1);
                if(!inserted) {
                    if(it->second<0)throw std::invalid_argument("Duplicate placement ID for source");
                    if(p->single==old[it->second]->single)links[i]=it->second;
                }
                ids[p->id]=-1;
            } else if(auto it=poses.find(p);it!=poses.end() && !it->second.empty()) {
                links[i]=it->second.back();
                it->second.pop_back();
            } else moving=moving==-1?i:-2;
        }
        if(moving<0)return;
        int previous=-1;
        for(auto &[key,indices]:poses)if(!indices.empty()) {
            if(indices.size()!=1 || previous!=-1)return;
            previous=indices.front();
        }
        if(previous>=0 && old[previous]->single==now[moving]->single)links[moving]=previous;
    }
    template<class Mesh> void rebuild(Mesh &mesh,bool procedural) const {
        auto count=[&](const Placement *p){return (procedural || p->single)?size_t(1):mesh.original.size();};
        std::vector<size_t> offsets(old.size()+1);
        for(size_t i=0;i<old.size();++i)offsets[i+1]=offsets[i]+count(old[i]);
        std::vector<glm::mat4> prior;
        prior.reserve(mesh.transforms.size());
        for(const auto &a:mesh.transforms)prior.push_back(a.prior);
        mesh.transforms.clear();
        mesh.bounds.clear();
        for(size_t i=0;i<now.size();++i) {
            auto *p=now[i];
            for(size_t j=0;j<count(p);++j) {
                mesh.append((procedural || p->single)?p->world:p->world*mesh.original[j],p->color);
                mesh.transforms.back().prior=links[i]<0?glm::mat4(0):prior.at(offsets[links[i]]+j);
            }
        }
    }
};
}

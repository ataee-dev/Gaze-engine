#pragma once
#include "FrameGraph.hpp"
#include <memory>

namespace gaze {
// A backend owns the physical storage. Descriptors must compare equal only
// when both the storage layout and allowed uses are interchangeable.
template<class Backend> class TransientPool {
  public:
    using Desc=typename Backend::Desc;
    using Resource=typename Backend::Resource;
    using Access=typename Backend::Access;
  private:
    struct Slot {
        Desc desc;
        std::unique_ptr<Resource> storage;
        int last=-1;
        Access previous{};
        bool initialized=false;
    };
    struct Use {Desc desc;Access write;};
    Backend device;
    std::vector<Slot> slots;
    std::map<std::string,Use> resources;
    std::map<std::pair<std::string,std::string>,Access> reads;
    std::map<std::string,size_t> assignment;
    const FrameGraph::Pass *current=nullptr;
    void transition(Slot &s,Access next) {
        if(s.initialized)device.transition(*s.storage,s.previous,next);
        s.previous=next;
        s.initialized=true;
    }
  public:
    explicit TransientPool(Backend backend={}):device(std::move(backend)){}
    void output(std::string name,Desc desc,Access write) {
        if(current || !resources.emplace(name,Use{desc,write}).second)
            throw std::logic_error("Duplicate or late transient "+name);
    }
    void input(std::string passOutput,std::string name,Access read) {
        if(current || !reads.emplace(std::make_pair(passOutput,name),read).second)
            throw std::logic_error("Duplicate or late transient input "+name);
    }
    Resource &get(const std::string &key) const {
        if(!current || (current->writes!=key &&
           std::find(current->reads.begin(),current->reads.end(),key)==current->reads.end()))
            throw std::logic_error("Transient outside declared pass "+key);
        return *slots.at(assignment.at(key)).storage;
    }
    size_t allocated() const {return slots.size();}
    void reset() {
        if(current)throw std::logic_error("Cannot reset during a pass");
        assignment.clear();resources.clear();reads.clear();
        // Keep storage and the last access type for the next frame.
        for(auto &s:slots)s.last=-1;
    }
    void trim() {
        if(current)throw std::logic_error("Cannot trim during a pass");
        std::erase_if(slots,[](const Slot &s){return s.last<0;});
        assignment.clear();
    }
    template<class Invoke> void run(FrameGraph &graph,const std::string &target,Invoke invoke) {
        if(current)throw std::logic_error("Nested transient execution");
        assignment.clear();
        for(auto &s:slots)s.last=-1;
        std::vector<FrameGraph::Pass> live;
        graph.run(target,[&](const FrameGraph::Pass &p){live.push_back(p);});
        // Validate the entire live subgraph before issuing any pass. Intervals
        // are inclusive so an input cannot alias its consumer's output.
        for(const auto &p:live) {
            for(const auto &k:p.reads)if(resources.contains(k) &&
                (!assignment.contains(k) || !reads.contains({p.writes,k})))
                throw std::logic_error("Unbound transient read "+k);
            auto it=resources.find(p.writes);
            if(it==resources.end())continue;
            auto interval=graph.lifetimes().at(p.writes);
            size_t i=0;
            for(;i<slots.size();i++)if(slots[i].last<interval.first && slots[i].desc==it->second.desc)break;
            if(i==slots.size()) {
                auto storage=device.create(it->second.desc);
                if(!storage)throw std::runtime_error("Transient allocation failed");
                slots.push_back({it->second.desc,std::move(storage)});
            }
            slots[i].last=interval.last;
            assignment.emplace(p.writes,i);
        }
        for(const auto &p:live) {
            for(const auto &k:p.reads)if(assignment.contains(k))
                transition(slots[assignment.at(k)],reads.at({p.writes,k}));
            if(assignment.contains(p.writes))
                transition(slots[assignment.at(p.writes)],resources.at(p.writes).write);
            current=&p;
            try {invoke(p);}catch(...){current=nullptr;throw;}
            current=nullptr;
        }
    }
};
}

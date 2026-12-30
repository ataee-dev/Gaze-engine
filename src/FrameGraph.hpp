#pragma once
#include <algorithm>
#include <functional>
#include <map>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace gaze {
// Resources are single-assignment versions. Persistent inputs from a previous
// frame have to be explicitly imported. No GL calls are made while compiling.
class FrameGraph {
  public:
    using Names = std::vector<std::string>;
    struct Pass {
        std::string name;
        Names reads;
        std::string writes;
        std::function<void()> issue;
    };
    struct Lifetime { int first, last; };

  private:
    std::vector<Pass> passes;
    std::map<std::string,int> owner;
    std::vector<int> order;
    std::map<std::string,Lifetime> intervals;

    void define(const std::string &key, int producer) {
        if (key.empty() || !owner.emplace(key,producer).second)
            throw std::logic_error("Duplicate or empty resource " + key);
    }

  public:
    void external(const std::string &key) { define(key,-1); }
    void add(std::string label, Names inputs, std::string output, std::function<void()> execute) {
        define(output, int(passes.size()));
        passes.push_back({std::move(label),std::move(inputs),std::move(output),std::move(execute)});
    }
    const auto &lifetimes() const { return intervals; }

    template<class Invoke>
    void run(const std::string &result, Invoke &&invoke) {
        order.clear();
        intervals.clear();
        std::vector<unsigned char> mark(passes.size());
        auto visit = [&](auto &&self, const std::string &key) -> void {
            auto it = owner.find(key);
            if (it == owner.end()) throw std::logic_error("Unproduced input " + key);
            int i = it->second;
            if (i < 0 || mark[i] == 2) return;
            if (mark[i] == 1) throw std::logic_error("Resource cycle at " + key);
            mark[i] = 1;
            for (const auto &read : passes[i].reads) self(self,read);
            mark[i] = 2;
            order.push_back(i);
        };
        visit(visit,result);
        for (int step=0; step<int(order.size()); ++step) {
            const auto &p = passes[order[step]];
            intervals.emplace(p.writes, Lifetime{step,step});
            for (const auto &k : p.reads)
                intervals.try_emplace(k,Lifetime{-1,step}).first->second.last = step;
        }
        for (int i : order) invoke(passes[i]);
    }
};
}

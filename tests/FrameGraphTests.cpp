#include "FrameGraph.hpp"
#include <iostream>

using Graph = gaze::FrameGraph;
static void check(bool result) {
    if (!result) throw std::runtime_error("graph invariant failed");
}
int main() {
    int executed = 0;
    auto run = [&](Graph &g) { g.run("image", [](const Graph::Pass &p){p.issue();}); };
    Graph graph;
    graph.external("sky");
    graph.add("post",{"scene","sky"},"image",[&]{check(executed++==1);});
    graph.add("culled",{},"unused",[]{check(false);});
    graph.add("geometry",{"sky"},"scene",[&]{check(executed++==0);});
    run(graph);
    check(executed==2 && !graph.lifetimes().contains("unused"));
    check(graph.lifetimes().at("sky").first==-1 && graph.lifetimes().at("sky").last==1);
    check(graph.lifetimes().at("scene").first==0 && graph.lifetimes().at("scene").last==1);
    for (int i=0;i<3;i++) {
        Graph bad;
        bool rejected=false;
        try {
            bad.add("post",{"scene"},"image",[]{check(false);});
            if (i==1) bad.add("cycle",{"image"},"scene",[]{check(false);});
            if (i==2) bad.external("image");
            run(bad);
        } catch (const std::logic_error &) { rejected=true; }
        check(rejected);
    }
    std::cout << "Graph order, culling, lifetimes, missing producers, cycles and duplicate writes verified\n";
}

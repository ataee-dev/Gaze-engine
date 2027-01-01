#pragma once
#include "FrameGraph.hpp"
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <glad/gl.h>
#include <sstream>

namespace gaze {
// An opt-in synchronous trace. The normal frame loop issues no extra GL
// queries or file I/O. FBO writes and texture fetches use ordered GL commands.
inline void submit(FrameGraph &graph, const std::string &result,std::vector<std::pair<std::string,double>> *times=nullptr) {
    const char *path = std::getenv("GAZE_PASS_TRACE");
    if (!path || !*path) {
        graph.run(result, [&](const auto &pass){
            auto start=std::chrono::steady_clock::now();
            pass.issue();
            if(times)times->emplace_back(pass.name,std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count());
        });
        return;
    }
    std::ofstream out(path,std::ios::app);
    if (!out) throw std::runtime_error("Cannot write pass trace");
    out << "pass,reads,writes,first_use,last_use,cpu_submit_ms,gl_elapsed_ms\n";
    graph.run(result,[&](const FrameGraph::Pass &p) {
        GLuint q[2]{};
        glGenQueries(2,q);
        glQueryCounter(q[0],GL_TIMESTAMP);
        const auto start = std::chrono::steady_clock::now();
        try { p.issue(); }
        catch (...) { glDeleteQueries(2,q); throw; }
        double cpu = std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        if(times)times->emplace_back(p.name,cpu);
        glQueryCounter(q[1],GL_TIMESTAMP);
        GLuint64 a=0,b=0;
        glGetQueryObjectui64v(q[0],GL_QUERY_RESULT,&a);
        glGetQueryObjectui64v(q[1],GL_QUERY_RESULT,&b);
        glDeleteQueries(2,q);
        const auto life = graph.lifetimes().at(p.writes);
        out << p.name << ',';
        for (const auto &k : p.reads) out << k << ' ';
        out << ',' << p.writes << ',' << life.first << ',' << life.last << ',' << cpu << ','
            << (b>=a ? double(b-a)*1.e-6 : -1.) << '\n';
    });
}
}

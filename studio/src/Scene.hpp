#pragma once
#include "Runtime.hpp"
#include "Animation.hpp"
namespace gaze {
void replay(const Project &,const fs::path &,const fs::path &,bool persistence=false);
void drawCanvas(Renderer &,const Frame &,int,int);
constexpr int particleSource=10001;
Map assemble(const Project &project,Project *addLast=nullptr);
void importModel(Project &,const fs::path &);
void playClips(Renderer &,const Map &,const Frame &,float);
std::vector<Placement> instances(const Frame &,float);
void bundle(const Project &,const fs::path &exe,const fs::path &dest,bool windows,const Runtime *plugins=nullptr);
}

#pragma once
#include "Map.hpp"

namespace gaze {
struct MeshImport {
    // All processing is opt-in. Absent glTF normals otherwise remain flat.
    float creaseDegrees=0,uvUnits=0;
    bool tangents=false,optimize=false;
    bool enabled() const {return creaseDegrees>0 || uvUnits>0 || tangents || optimize;}
};
// The result maps output vertices to input indices, including all new seams.
// Callers can use this to remap skin influences and morph deltas.
std::vector<uint32_t> prepareMesh(Batch &,const MeshImport &,bool normals,bool uv,bool tangents);
}

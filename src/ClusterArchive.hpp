#pragma once
#include "Map.hpp"
#include <fstream>
#include <span>

namespace gaze {
// Static opaque clusters. Each pair must share its boundary with neighbours
// at BOTH resolutions. Closed components need no stitching.
struct ClusterGeometry {
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
};
struct ClusterPage {
    ClusterGeometry base,detail;
    float error; // maximum geometric deviation from the base, in world units
};
struct ClusterEntry {
    glm::vec4 sphere;
    float error;
    uint32_t first,count,vertices,indices,checksum;
    uint64_t offset;
};
struct ClusterArchive {
    std::filesystem::path file;
    std::vector<ClusterEntry> pages;
    uint32_t vertexStride=0,indexStride=0;
    uint32_t slots=0,uploads=0;
    size_t slotBytes() const {return vertexStride*sizeof(Vertex)+indexStride*sizeof(uint32_t);}
    ClusterGeometry load(std::ifstream &,size_t page) const;
};
void writeClusters(const std::filesystem::path &,std::span<const ClusterPage>);
Batch openClusters(const std::filesystem::path &,size_t poolBytes,uint32_t uploadsPerFrame);
}

#pragma once
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <span>
#include <vector>

namespace gaze {
struct TileArchive {
    static constexpr unsigned side=128,border=4,pitch=side+2*border;
    std::filesystem::path file;
    unsigned width=0,levels=0,tail=0,reads=0;
    size_t budget=0;
    bool bc1=false;
    std::vector<uint32_t> offsets,checksums;
    unsigned bytes() const {return bc1?pitch*pitch/2:pitch*pitch*4;}
    std::vector<uint8_t> read(std::ifstream &,unsigned id) const;
};
void writeTiles(const std::filesystem::path &,unsigned width,std::span<const uint8_t> srgbRGBA,bool bc1=true);
std::shared_ptr<const TileArchive> openTiles(const std::filesystem::path &,size_t gpuBytes,unsigned pagesPerFrame);
std::vector<uint8_t> decodeBC1(std::span<const uint8_t>);
}

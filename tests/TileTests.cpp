#include "TileArchive.hpp"
#include <stdexcept>
void check(bool valid){if(!valid)throw std::runtime_error("Tile archive invariant");}
#include <iostream>
using namespace gaze;
int main() {
    std::vector<uint8_t> in(256*256*4,255);
    for(unsigned y=0;y<256;y++)for(unsigned x=0;x<256;x++){
        auto offset=4*(y*256+x);
        in[offset]=x; in[offset+1]=y; in[offset+2]=((x+y)%2)?255:0;
    }
    for(bool bc:{false,true}) {
        auto path=bc?"check-bc.gzt":"check-raw.gzt";
        writeTiles(path,256,in,bc);
        auto a=openTiles(path,1024*1024,8);
        check(a->checksums.size()==12 && a->levels==9 && a->tail==1);
        std::ifstream f(path,std::ios::binary);
        auto get=[&](unsigned i){auto v=a->read(f,i);return bc?decodeBC1(v):v;};
        auto p=get(0),q=get(1),wrap=get(3),mip=get(4);
        for(unsigned j=0;j<136;j++)for(unsigned i=0;i<8;i++)for(unsigned k=0;k<4;k++)
            check(p[(136*j+128+i)*4+k]==q[(136*j+i)*4+k]);
        for(unsigned j=0;j<8;j++)for(unsigned i=0;i<8;i++)for(unsigned k=0;k<4;k++)
            check(wrap[(136*(128+j)+128+i)*4+k]==p[(136*j+i)*4+k]);
        if(!bc)check(mip[2]==188);
        std::cout<<"G06 "<<(bc?"BC1":"RGBA8")<<" 9 mip levels, 12 pages and wrap borders matched\n";
    }
}

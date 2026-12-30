#include "PlacementHistory.hpp"
#include <iostream>
using namespace gaze;
int main()try {
    const Placement a{3,true,glm::mat4(1),glm::vec4(1),17};
    Placement b=a;b.id=35;
    Placement c=a;c.id=100;
    Placement d=a;d.id=0;
    Placement e=d;e.world[3].x=4;
    auto expect=[](PlacementGroup::Items old,PlacementGroup::Items now,std::vector<int> wanted) {
        PlacementGroup pair{old,now,{}};
        pair.match();
        if(pair.links!=wanted)throw std::runtime_error("Wrong previous placement");
    };
    expect({&a,&b},{&b,&c,&a},{1,-1,0});
    expect({&a,&b},{&b},{1});
    expect({&d,&e},{&e,&d},{1,0});
    Placement f=d;f.world[3].y=5;
    Placement g=d;g.world[3].z=7;
    expect({&d,&e},{&e,&f},{1,0});
    expect({&d,&e},{&g,&f},{-1,-1});
    Placement swap=b;swap.single=false;
    expect({&a,&b},{&swap,&a},{-1,0});
    bool duplicate=false;
    try{expect({&b},{&b,&b},{});}catch(const std::invalid_argument &){duplicate=true;}
    if(!duplicate)throw std::runtime_error("Duplicate ID was not rejected");
    std::cout<<"Explicit IDs, insertions, removal, reorder, ambiguity and duplicate rejection passed\n";
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

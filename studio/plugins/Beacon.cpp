#include "StudioPlugin.hpp"
#include <cmath>
using namespace gaze;
namespace {
float frequency=2;
void update(sdk::Scene &s) {
    float pulse=s.strength*(.5f+.5f*std::sin(frequency*s.seconds*6.283185f));
    s.camera.grade.bloom+=pulse;
    for(auto &e:s.effects)e.color*=1+pulse;
}
void panel(sdk::Panel &p) {
    p.text("Synchronize particle intensity with bloom");
    p.slider("Pulses per second",&frequency,.1f,8.f);
    if(p.button("Reset frequency"))frequency=2;
}
double command(const char *op,double value) {
    if(std::string_view(op)=="frequency" && value>=.1 && value<=8)frequency=float(value);
    return frequency;
}
void legacy(GazeFrame *){}
const GazePlugin plugin{GAZE_ABI,sizeof(GazePlugin),"Beacon","Animated VFX and bloom",nullptr,nullptr,legacy,nullptr};
const sdk::Hooks hooks{sizeof(sdk::Hooks),update,panel,command,nullptr};
}
extern "C" GAZE_EXPORT const GazePlugin *gaze_plugin(uint32_t v){return v==GAZE_ABI?&plugin:nullptr;}
extern "C" GAZE_EXPORT const sdk::Hooks *gaze_studio(unsigned v){return v==sdk::version?&hooks:nullptr;}

#include "Gaze.h"
#include <algorithm>
#include <cmath>
#include <cstring>
namespace {
float trigger = -20;
void start() {
    trigger = -20;
}
void event(const char *label, float time) {
    if (!std::strcmp(label, "dusk"))
        trigger = time;
}
void grade(GazeFrame *f) {
    float pulse = std::exp(-std::abs(f->seconds - trigger) * 2.5f);
    f->bloom += f->strength * (.5f + 2.1f * pulse);
    f->warmth += f->strength * (.17f + .18f * pulse);
    f->exposure += pulse * f->strength * .18f;
}
const GazePlugin plugin{GAZE_ABI,   sizeof(GazePlugin),
                        "Halation", "Warm highlights with a bloom pulse on the dusk cue.",
                        start,      event,
                        grade,      nullptr};
} // namespace
extern "C" GAZE_EXPORT const GazePlugin *gaze_plugin(uint32_t version) {
    return version == GAZE_ABI ? &plugin : nullptr;
}

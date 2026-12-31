#pragma once
#include "Map.hpp"

namespace gaze {
// Build index-only approximations for static, opaque render geometry.
// The high-detail source and any colliders remain intact.
void generateLevels(Batch &batch,unsigned levels);
}

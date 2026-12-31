#pragma once
#include "Renderer.hpp"
#include <string>

namespace gaze {
struct DeviceInfo {
    std::string api,version,renderer,vendor;
    int maxTextureSize=0,fragmentSamplers=0,fragmentStorage=0,computeInvocations=0;
    bool indirect=false,timestamps=false,bc1=false,programBinaries=false;
    // Report only operations implemented by this backend.
    bool hardwareTracing=false;
};
class RenderDevice {
  public:
    virtual ~RenderDevice()=default;
    virtual const DeviceInfo &info() const=0;
    virtual std::unique_ptr<Renderer> create(const Map &,Settings) const=0;
};
}

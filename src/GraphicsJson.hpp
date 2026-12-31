#pragma once
#include "Renderer.hpp"
#include <nlohmann/json.hpp>

NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(PrecipitationSettings,enabled,particles,impacts,lighting,temperature)

NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(WaterOptics,enabled,foam,waveMode,caustics,windSpeed,windHeading,level,ior,waves,extinction,scattering,debug)

// Keep old project keys flat while sharing a single field list between
// serializers. The library's variadic helper has a fixed argument limit.
namespace gaze {
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(Metering,mode,look,hdr,aperture,shutter,iso,rise,fall,local,peak,white)
}
#define GAZE_GRAPHICS_FIELDS(F) \
    F(streamTextures) F(tileAnisotropy) F(tileDebug) F(streamGeometry) F(geometryDebug) F(decals) F(decalDebug) F(vegetation) F(terrainRange) F(terrainTriplanar) F(terrainHeights) F(terrainDebug) F(meshError) F(horizonAO) F(aoHistory) F(aoSpecular) F(aoDebug) \
    F(motionBlur) F(depthOfField) F(shutterAngle) F(sensorHeight) F(lensDebug) \
    F(lensBloom) F(bloomDebug) F(bloomThreshold) F(bloomStretch) \
    F(metering) F(antialias) F(renderScale) F(temporalDebug) F(interfaceWater) F(transmission) F(transparencyLayers) F(precipitation) F(ao) \
    F(radius) F(contrast) F(vignette) F(water) F(quality) \
    F(clouds) F(wind) F(sharpen) F(taa) F(sunFilter) \
    F(sunRadius) F(sunNormalBias) F(sunDepthBias) F(shadowDebug) F(contactShadows) \
    F(contactDistance) F(contactDebug) F(localShadows) F(softLocalShadows) F(physicalSky) \
    F(volumetricClouds) F(cloudShadows) F(cloudHistory) F(cloudCover) F(volumetricFog) \
    F(fogTemporal) F(fogVolumes) F(fogShadows) F(fogDensity) F(fogAnisotropy) \
    F(fogDebug) F(hybridRoad) F(planarRoad) F(roadDebug) F(rayReflections) \
    F(rayDenoise) F(screenReflections) F(reflectionHistory) F(reflectionDebug) F(heightLimit) \
    F(heightShadows) F(localReflections) F(boxProjection) F(directLights) F(areaSamples) \
    F(bakedLighting) F(indirectDiffuse) F(clustered) F(clusterDebug) F(layeredCoat) \
    F(flakes) F(fabric) F(diffusion) F(multipleScattering) F(filteredIBL) \
    F(environmentYaw) F(probeGI) F(screenGI) F(probeDebug)
inline void to_json(nlohmann::json &out,const Graphics &g) {
#define GAZE_WRITE_FIELD(field) out[#field]=g.field;
    GAZE_GRAPHICS_FIELDS(GAZE_WRITE_FIELD)
#undef GAZE_WRITE_FIELD
}
inline void from_json(const nlohmann::json &in,Graphics &g) {
    g=Graphics{};
    if(in.is_null())return;
    if(!in.is_object())throw std::invalid_argument("Expected graphics object");
#define GAZE_READ_FIELD(field) if(in.contains(#field))in.at(#field).get_to(g.field);
    GAZE_GRAPHICS_FIELDS(GAZE_READ_FIELD)
#undef GAZE_READ_FIELD
}
#undef GAZE_GRAPHICS_FIELDS

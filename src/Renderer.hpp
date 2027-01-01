#pragma once
#include "Atmosphere.hpp"
#include "Pose.hpp"
#include "Effects.hpp"
#include "Graphics.hpp"
#include "DisplayTransform.hpp"
#include "Map.hpp"
#include "MaterialRegistry.hpp"
#include "ProbeField.hpp"
#include <memory>
#include <cstdint>
struct Grade {
    bool operator==(const Grade &) const = default;
    float exposure = 0, saturation = 1, warmth = 0, bloom = 1, focus = 20, blur = 0, bars = 0, fade = 0;
};
struct Placement {
    int source;
    bool single;
    glm::mat4 world;
    glm::vec4 color;
    uint64_t id=0; // stable within source, zero for anonymous legacy placements
    bool operator==(const Placement &) const = default;
};
struct WaterOptics {
    bool enabled=false,foam=true;
    int waveMode=0; // 0 ripples, 1 Gerstner, 2 FFT
    bool caustics=true;
    float windSpeed=10,windHeading=-.5f; // metres per second, radians
    float level=0,ior=1.333f,waves=.35f;
    std::array<float,3> extinction{.47f,.135f,.073f};
    std::array<float,3> scattering{.012f,.167f,.21f};
    int debug=0;
    bool operator==(const WaterOptics &) const =default;
};
struct PrecipitationSettings {
    bool enabled=false,particles=true,impacts=true,lighting=true;
    float temperature=4; // Celsius
    bool operator==(const PrecipitationSettings &) const = default;
};
struct Graphics {
    PrecipitationSettings precipitation{};
    WaterOptics interfaceWater{};
    gaze::Metering metering{};
    bool streamGeometry=true;
    bool streamTextures=true;
    int tileDebug=0,tileAnisotropy=4;
    int geometryDebug=0; // 1 clusters, 2 triangles, 3 selected LOD, 4 residency
    bool decals=true;
    int decalDebug=0; // 1 coverage, 2 shaded normal, 3 roughness/metal/coverage
    bool vegetation=true; // wind and two-sided thin tissue on authored plants
    float terrainRange=24; // refinement radius in edge lengths, zero for full resolution
    bool terrainTriplanar=true,terrainHeights=true;
    int terrainDebug=0;
    float meshError=1.5f; // maximum projected vertex displacement in pixels
    bool horizonAO=false,aoHistory=true,aoSpecular=true;
    int aoDebug=0;
    bool motionBlur=false,depthOfField=false;
    float shutterAngle=180,sensorHeight=24;
    int lensDebug=0;
    bool lensBloom=false,bloomDebug=false;
    float bloomThreshold=1,bloomStretch=1;
    bool transmission=false;
    int transparencyLayers=0; // ordered front layers before the weighted tail
    float ao = .65f, radius = .72f, contrast = 1, vignette = .6f, water = 1;
    int quality = -1;
    float clouds=1, wind=1, sharpen=.12f;
    bool taa=true, directLights=true;
    int antialias=0; // preset, off, FXAA, morphological, HDR temporal, temporal upscale
    int temporalDebug=0; // velocity or rejection/reactivity
    float renderScale=.667f;
    HeightMode heightLimit=HeightMode::Displaced;
    bool heightShadows=true, localReflections=true, boxProjection=true;
    int areaSamples=4; // side length of the rectangle quadrature grid
    bool bakedLighting=true, indirectDiffuse=true;
    bool clustered=true, clusterDebug=false;
    bool layeredCoat=true, flakes=true, fabric=true, diffusion=true;
    bool multipleScattering=false, filteredIBL=false;
    float environmentYaw=0; // radians
    int sunFilter=0; // preset, hard depth comparison, contact-hardening PCSS
    float sunRadius=.00465f, sunNormalBias=.42f, sunDepthBias=.14f;
    bool shadowDebug=false, contactShadows=false, contactDebug=false;
    float contactDistance=.36f;
    bool physicalSky=false;
    bool volumetricClouds=false,cloudShadows=true,cloudHistory=true;
    float cloudCover=.55f;
    bool volumetricFog=false,fogTemporal=true,fogVolumes=true,fogShadows=true;
    float fogDensity=.012f,fogAnisotropy=.53f;
    int fogDebug=0;
    bool localShadows=false,softLocalShadows=true;
    bool hybridRoad=false, planarRoad=true, roadDebug=false;
    bool rayReflections=false, rayDenoise=true, screenReflections=false, reflectionHistory=true, reflectionDebug=false;
    bool probeGI=true, screenGI=false, probeDebug=false;
    bool operator==(const Graphics &) const = default;
};
struct Camera {
    bool operator==(const Camera &) const = default;
    glm::vec3 eye, target;
    float fov;
    Grade grade{};
    SkyKey sky{};
    Graphics graphics{};
};
struct Settings {
    bool balanced = false, cull = true;
    int quality = -1;
    bool highway = false, coating=false;
    bool geometryPrefetch=true;
    bool exactGeometryStats=false; // diagnostic readback in the submitting frame
    bool viewCulling=true;
};
struct Stats {
    int particles=0,volumes=0;
    std::vector<std::pair<std::string,double>> passTimes;
    double cpuMs = 0, gpuMs = -1;
    bool physicalSky=false, skyUpdated=false;
    size_t boxCulled=0,geometryOccluded=0,occlusionTriangles=0;
    bool geometryDelayed=false;
    size_t tileBytes=0,tileSlots=0,tileResident=0,tileReads=0,tileEvictions=0,tileFaults=0;
    size_t geometryClusters=0,geometryVisible=0,geometryFine=0,geometryMissing=0;
    size_t geometrySlots=0,geometryResident=0,geometryReads=0,geometryEvictions=0,geometryFaults=0;
    size_t geometryPoolBytes=0,geometryBaseBytes=0,geometryControlBytes=0,geometryUpload=0;
    int decalCount=0;
    size_t decalBytes=0;
    int shadingWidth=0,shadingHeight=0,aaMode=0;
    bool temporalHistory=false,calibrated=false,hdrOutput=false;
    bool horizonActive=false,horizonHistory=false;
    bool shutterActive=false,focusActive=false,motionContinuous=false;
    int bloomLevels=0;
    int waterSteps=0,waveGrid=0;
    bool solarCaustics=false;
    bool submerged=false;
    int transmissionSamples=0;
    int transparencyLayers=0;
    int precipitationGrid=0,weatherInstances=0;
    int cloudWidth=0;
    bool cloudTemporal=false;
    glm::ivec3 fogGrid{0};
    bool fogHistory=false;
    int fogLights=0;
    int contactSteps=0;
    int localFaces=0,localTiles=0,localOverflow=0,localSide=0;
    size_t localShadowBytes=0;
    int shadowResolution=0, shadowUpdates=0, shadowFilter=0;
    int depthLevels=0, rayTriangles=0, raySamples=0;
    bool rayFallback=false;
    bool reflectionHistory=false, roadMirror=false;
    int parallaxSteps=0, reflectionBoxes=0, capturedFaces=0;
    size_t lights=0, clusterCells=0, lightReferences=0, maxLights=0;
    bool clusterOverflow=false, filteredIBL=false, layeredCoat=false, fabric=false, diffusion=false;
    size_t terrainTriangles=0,terrainMorphs=0,terrainUpload=0;
    bool terrainLayers=false;
    size_t reducedInstances=0,trianglesSaved=0;
    size_t draws = 0, instances = 0, submitted = 0, triangles = 0;
};
class Renderer {
  public:
    virtual ~Renderer() = default;
    virtual void atmosphere(const Atmosphere &state) = 0;
    virtual bool materials(const std::vector<gaze::MaterialEdit> &)=0;
    virtual void lighting(const gaze::Lighting &) = 0;
    virtual glm::vec4 readExposure() const=0;
    virtual void saveHDR(const std::filesystem::path &) const=0;
    virtual void saveClouds(const std::filesystem::path &) const=0;
    virtual void saveAtmosphere(const std::filesystem::path &) const=0;
    virtual void saveLocalShadows(const std::filesystem::path &) const=0;
    virtual void saveReflections(const std::filesystem::path &) const=0;
    virtual void saveEnvironment(const std::filesystem::path &) const = 0;
    virtual void probes(const gaze::ProbeField &) = 0;
    virtual glm::vec4 readPrecipitation(glm::vec2 xz) const=0;
    virtual glm::vec4 readFog(int x,int y,int z) const=0;
    virtual glm::vec3 readRadiance(int x,int y) const = 0;
    virtual Stats draw(const Camera &, int width, int height, float seconds) = 0;
    virtual void save(const std::filesystem::path &) = 0;
    virtual void animate(size_t clip,float seconds)=0;
    virtual void animateTrack(size_t track,size_t clip,float seconds) {
        if(track)throw std::out_of_range("Unknown animation");
        animate(clip,seconds);
    }
    virtual void poseTrack(size_t track,size_t clip,float seconds,const gaze::PoseControls &,float) {
        animateTrack(track,clip,seconds);
    }
    virtual void effects(const std::vector<gaze::ActiveEffect> &) {}
    virtual void sync(const std::vector<Placement> &) = 0;
    virtual uintptr_t preview() const = 0;
    virtual void present() = 0;
};
std::unique_ptr<Renderer> createOpenGL(const Map &, Settings);

#include "MaskMips.hpp"
#include "GeometryStream.hpp"
#include "TilePool.hpp"
#include "DecalAtlas.hpp"
#include <map>
#include "Terrain.hpp"
#include "Animation.hpp"
#include "SkinDispatch.hpp"
#include "EffectPass.hpp"
#include "Environment.hpp"
#include "EnvironmentFilter.hpp"
#include "DirectionalAlbedo.hpp"
#include "Renderer.hpp"
#include "Cascades.hpp"
#include "Irradiance.hpp"
#include "Profiler.hpp"
#include "PassCapture.hpp"
#include "LightBuffer.hpp"
#include "ProbeBuffer.hpp"
#include "Shader.hpp"
#include "Bloom.hpp"
#include "CameraLens.hpp"
#include "HorizonAO.hpp"
#include "Sheen.hpp"
#include "MaterialBindings.hpp"
#include "Transparency.hpp"
#include "LocalReflections.hpp"
#include "LocalShadows.hpp"
#include "Planet.hpp"
#include "CloudField.hpp"
#include "Precipitation.hpp"
#include "FroxelFog.hpp"
#include "DepthPyramid.hpp"
#include "RayScene.hpp"
#include "WaveAtlas.hpp"
#include "PlacementHistory.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <fstream>
#include <glad/gl.h>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <iostream>
#include <stb_image.h>
#include <stb_image_write.h>
#include <stdexcept>
using namespace glm;
namespace {
void require(bool ok, std::string msg) {
    if (!ok)
        throw std::runtime_error(msg);
}
GLuint texture(int w, int h, GLenum format, bool mip = false) {
    GLuint id;
    glCreateTextures(GL_TEXTURE_2D, 1, &id);
    glTextureStorage2D(id, mip ? 1 + int(std::log2(std::max(w, h))) : 1, format, w, h);
    glTextureParameteri(id, GL_TEXTURE_MIN_FILTER, mip ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
    glTextureParameteri(id, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    if (!mip) {
        glTextureParameteri(id, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTextureParameteri(id, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    } else if (w>1 && h>1 && GLAD_GL_EXT_texture_filter_anisotropic)
        glTextureParameterf(id, GL_TEXTURE_MAX_ANISOTROPY_EXT, 4);
    return id;
}
struct Target {
    bool colorPyramid=false;
    int w = 0, h = 0;
    GLuint fallback=0,response=0;
    GLuint motion=0, indirect=0, receiver=0, scatter=0;
    GLuint fbo = 0, color = 0, depth = 0, geometry = 0;
    void release() {
        glDeleteTextures(1,&fallback);
        glDeleteTextures(1,&response);
        fallback=response=0;
        glDeleteTextures(1,&scatter);
        scatter=0;
        glDeleteTextures(1,&receiver);
        receiver=0;
        glDeleteTextures(1,&motion);
        glDeleteTextures(1,&indirect);
        motion=indirect=0;
        glDeleteTextures(1, &geometry);
        glDeleteTextures(1, &color);
        glDeleteTextures(1, &depth);
        glDeleteFramebuffers(1, &fbo);
        geometry = color = depth = fbo = 0;
        w = h = 0;
        colorPyramid=false;
    }
    ~Target() { release(); }
    void resize(int width, int height, GLenum format, bool z = true, bool mrt = false, bool gi = false, bool sss = false, bool ssr = false) {
        if (w == width && h == height && mrt == (geometry != 0) && gi == (receiver != 0) && sss == (scatter != 0) && ssr == (fallback != 0))
            return;
        release();
        w = width;
        h = height;
        glCreateFramebuffers(1, &fbo);
        if (format) {
            color = texture(w, h, format);
            glNamedFramebufferTexture(fbo, GL_COLOR_ATTACHMENT0, color, 0);
        } else {
            glNamedFramebufferDrawBuffer(fbo, GL_NONE);
            glNamedFramebufferReadBuffer(fbo, GL_NONE);
        }
        if (mrt) {
            geometry = texture(w, h, GL_RGBA16F);
            glNamedFramebufferTexture(fbo, GL_COLOR_ATTACHMENT1, geometry, 0);
            motion=texture(w,h,GL_RGBA16F);
            indirect=texture(w,h,GL_R11F_G11F_B10F);
            glNamedFramebufferTexture(fbo,GL_COLOR_ATTACHMENT2,motion,0);
            glNamedFramebufferTexture(fbo,GL_COLOR_ATTACHMENT3,indirect,0);
            GLenum buffers[]={GL_COLOR_ATTACHMENT0,GL_COLOR_ATTACHMENT1,GL_COLOR_ATTACHMENT2,GL_COLOR_ATTACHMENT3,gi?GLenum(GL_COLOR_ATTACHMENT4):GLenum(GL_NONE),
                              sss?GLenum(GL_COLOR_ATTACHMENT5):GLenum(GL_NONE),GL_COLOR_ATTACHMENT6,GL_COLOR_ATTACHMENT7};
            if(gi) {
                receiver=texture(w,h,GL_RGBA8);
                glNamedFramebufferTexture(fbo,GL_COLOR_ATTACHMENT4,receiver,0);
            }
            if(sss) {
                scatter=texture(w,h,GL_RGBA16F);
                glNamedFramebufferTexture(fbo,GL_COLOR_ATTACHMENT5,scatter,0);
            }
            if(ssr) {
                fallback=texture(w,h,GL_R11F_G11F_B10F);
                response=texture(w,h,GL_RGB10_A2);
                glNamedFramebufferTexture(fbo,GL_COLOR_ATTACHMENT6,fallback,0);
                glNamedFramebufferTexture(fbo,GL_COLOR_ATTACHMENT7,response,0);
            }
            glNamedFramebufferDrawBuffers(fbo,ssr?8:sss?6:gi?5:4,buffers);
        }
        if (z) {
            depth = texture(w, h, GL_DEPTH_COMPONENT24);
            glNamedFramebufferTexture(fbo, GL_DEPTH_ATTACHMENT, depth, 0);
        }
        require(glCheckNamedFramebufferStatus(fbo, GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE,
                "Incomplete framebuffer");
    }
    void snapshot(GLuint source,int width,int height,bool prefilter) {
        if(colorPyramid!=prefilter)release();
        resize(width,height,GL_RGBA16F);
        if(prefilter && !colorPyramid) {
            glDeleteTextures(1,&color);
            color=texture(w,h,GL_RGBA16F,true);
            glTextureParameteri(color,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
            glTextureParameteri(color,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
            if(GLAD_GL_EXT_texture_filter_anisotropic)glTextureParameterf(color,GL_TEXTURE_MAX_ANISOTROPY_EXT,1.f);
            glNamedFramebufferTexture(fbo,GL_COLOR_ATTACHMENT0,color,0);
            colorPyramid=true;
        }
        glBlitNamedFramebuffer(source,fbo,0,0,w,h,0,0,w,h,GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT,GL_NEAREST);
        if(prefilter)glGenerateTextureMipmap(color);
    }
    void bind() {
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glViewport(0, 0, w, h);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    }
};
struct Instance {
    mat4 model;
    vec4 color;
    mat4 prior;
};
struct Mesh {
    bool rigid=false;
    vec3 boxCenter{},boxExtent{};
    bool occluder() const {
        return rigid && levels.empty() && count<=1536 && mat.alphaMode==gaze::AlphaMode::Opaque &&
               mat.cutoff<0 && mat.transmission==0 && mat.response==Response::Standard &&
               !mat.unlit && mat.alpha==1 && !transforms.empty();
    }
    int source;
    GLuint cutout=0;
    float cutoutThreshold=0;
    bool inCapture=true;
    vec3 center;
    float radius;
    std::vector<mat4> original;
    void append(mat4 m, vec4 color) {
        float s = std::max({length(vec3(m[0])), length(vec3(m[1])), length(vec3(m[2]))});
        bounds.emplace_back(vec3(m * vec4(center, 1)), radius * s);
        transforms.push_back({m, color,m});
    }
    GLuint vao = 0, vbo = 0, ibo = 0, instances = 0, col = 0, nrm = 0;
    struct Range {float error;size_t first,count;};
    std::vector<Range> levels;
    size_t vertexCount=0;
    std::shared_ptr<const gaze::Terrain> terrain;
    std::unique_ptr<gaze::GeometryStream> stream;
    gaze::TilePool *tiles=nullptr;
    vec2 terrainEye{};
    float terrainRange=-1;
    unsigned morphs=0;
    size_t refine(vec2 eye,float range,bool layers) {
        if(!terrain || (terrainEye==eye && terrainRange==range))return 0;
        auto lod=terrain->mesh(eye,range);
        if(!layers)for(auto &v:lod.vertices)v.color=vec4(1);
        auto vb=lod.vertices.size()*sizeof(Vertex),ib=lod.indices.size()*sizeof(uint32_t);
        glNamedBufferData(vbo,GLsizeiptr(vb),lod.vertices.data(),GL_DYNAMIC_DRAW);
        glNamedBufferData(ibo,GLsizeiptr(ib),lod.indices.data(),GL_DYNAMIC_DRAW);
        vertexCount=lod.vertices.size();
        count=int(lod.indices.size());
        morphs=lod.transitions;
        terrainEye=eye;terrainRange=range;
        return vb+ib;
    }
    int count = 0, kind = 0;
    vec3 tint;
    Material mat;
    gaze::MaterialBindings bindings;
    GLuint mr = 0, occ = 0, em = 0;
    std::vector<Instance> transforms;
    std::vector<vec4> bounds;
    void init(const Batch &b, const std::vector<GLuint> &ids,bool animated) {
        rigid=!animated && !b.terrain && !b.clusters && b.heightMap<0 &&
              b.foliage.height==0 && b.response!=Response::Water && !b.vertices.empty();
        if(rigid) {
            vec3 lo=b.vertices.front().p,hi=lo;
            for(const auto &v:b.vertices){lo=glm::min(lo,v.p);hi=glm::max(hi,v.p);}
            boxCenter=(lo+hi)*.5f;
            boxExtent=(hi-lo)*.5f;
        }
        tint = b.tint;
        mat = b;
        mr = b.mr < 0 ? 0 : ids.at(2 * b.mr);
        occ = b.occlusion < 0 ? 0 : ids.at(2 * b.occlusion);
        em = b.emission < 0 ? 0 : ids.at(2 * b.emission + 1);
        kind = int(b.response);
        col = b.color >= 0 ? ids.at(2 * b.color + 1) : 0;
        nrm = b.normal >= 0 ? ids.at(2 * b.normal) : 0;
        vertexCount=b.vertices.size();
        count = int(b.indices.size());
        original = b.transforms;
        source = b.source;
        inCapture=b.inReflectionCapture;
        center = b.center;
        radius = b.radius+b.foliage.padding()+(b.heightMap>=0?b.heightScale:0.f);
        for (const auto &m : original)
            append(m, {1, 1, 1, 0});
        glCreateVertexArrays(1, &vao);
        glCreateBuffers(1, &vbo);
        glCreateBuffers(1, &ibo);
        glCreateBuffers(1, &instances);
        terrain=b.terrain;
        if(b.clusters && b.clusters->slots && GLAD_GL_VERSION_4_5 &&
           glMultiDrawElementsIndirect && glDispatchCompute) {
            if(animated)throw std::invalid_argument("Cannot animate a cluster stream");
            stream=std::make_unique<gaze::GeometryStream>(b);
            stream->init(b,vbo,ibo);
        }
        if(!terrain && !stream)glNamedBufferStorage(vbo, b.vertices.size() * sizeof(Vertex), b.vertices.data(), animated?GL_DYNAMIC_STORAGE_BIT:0);
        if(terrain) {
            if(!b.levels.empty() || b.transforms.size()!=1 || b.transforms[0]!=mat4(1) ||
               b.alphaMode!=gaze::AlphaMode::Opaque || b.heightMap>=0 || b.coat>0)
                throw std::invalid_argument("Terrain needs one opaque world-space batch");
        } else if(!stream && b.levels.empty())glNamedBufferStorage(ibo,b.indices.size()*4,b.indices.data(),0);
        else if(!stream) {
            if(b.levels.size()>5)throw std::invalid_argument("Too many index levels");
            auto data=b.indices;
            for(const auto &level:b.levels) {
                if(!(level.error>0) || level.indices.empty() || level.indices.size()%3 ||
                   level.indices.size()>=b.indices.size() ||
                   *std::max_element(level.indices.begin(),level.indices.end())>=b.vertices.size())
                    throw std::invalid_argument("Invalid index level");
                levels.push_back({level.error,data.size(),level.indices.size()});
                data.insert(data.end(),level.indices.begin(),level.indices.end());
            }
            glNamedBufferStorage(ibo,data.size()*4,data.data(),0);
        }
        glVertexArrayElementBuffer(vao, ibo);
        glVertexArrayVertexBuffer(vao, 0, vbo, 0, sizeof(Vertex));
        glVertexArrayVertexBuffer(vao, 1, instances, 0, sizeof(Instance));
        glVertexArrayBindingDivisor(vao, 1, 1);
        glEnableVertexArrayAttrib(vao,15);
        glVertexArrayAttribFormat(vao,15,2,GL_FLOAT,GL_FALSE,offsetof(Vertex,uv1));
        glVertexArrayAttribBinding(vao,15,0);
        glEnableVertexArrayAttrib(vao,14);
        glVertexArrayAttribFormat(vao,14,3,GL_FLOAT,GL_FALSE,offsetof(Vertex,lightUV));
        glVertexArrayAttribBinding(vao,14,0);
        for(int i=0;i<4;i++){
            glEnableVertexArrayAttrib(vao,10+i);
            glVertexArrayAttribFormat(vao,10+i,4,GL_FLOAT,GL_FALSE,offsetof(Instance,prior)+i*sizeof(vec4));
            glVertexArrayAttribBinding(vao,10+i,1);
        }
        for (int i = 8; i <= 9; ++i) {
            glEnableVertexArrayAttrib(vao, i);
            glVertexArrayAttribFormat(vao, i, 4, GL_FLOAT, GL_FALSE,
                                      i == 8 ? offsetof(Vertex, tangent) : offsetof(Vertex, color));
            glVertexArrayAttribBinding(vao, i, 0);
        }
        for (int i = 0; i < 8; i++) {
            GLuint offset = i == 0   ? offsetof(Vertex, p)
                            : i == 1 ? offsetof(Vertex, n)
                            : i == 2 ? offsetof(Vertex, uv)
                                     : (i - 3) * sizeof(vec4);
            glEnableVertexArrayAttrib(vao, i);
            glVertexArrayAttribFormat(vao, i, i < 2 ? 3 : i == 2 ? 2 : 4, GL_FLOAT, GL_FALSE, offset);
            glVertexArrayAttribBinding(vao, i, i >= 3 ? 1 : 0);
        }
    }
    ~Mesh() {
        glDeleteVertexArrays(1, &vao);
        glDeleteBuffers(1, &vbo);
        glDeleteBuffers(1, &ibo);
        glDeleteBuffers(1, &instances);
    }
};
struct Frustum {
    vec4 planes[6];
    explicit Frustum(mat4 vp) {
        auto t = transpose(vp);
        for (int i = 0; i < 6; i++) {
            auto p = t[3] + (i % 2 ? 1.f : -1.f) * t[i / 2];
            planes[i] = p / length(vec3(p));
        }
    }
    bool intersects(const Mesh &m,const mat4 &model) const {
        vec4 c=model*vec4(m.boxCenter,1);
        for(auto p:planes) {
            float d=dot(p,c);
            if(d>=0)continue;
            vec3 normal=vec3(transpose(model)*p);
            float support=dot(abs(normal),m.boxExtent);
            if(d+support < -1.e-5f*(1.f+abs(p.w)+length(vec3(c))+support))return false;
        }
        return true;
    }
    bool contains(vec4 b) const {
        for (auto p : planes)
            if (dot(p, vec4(vec3(b), 1)) < -b.w)
                return false;
        return true;
    }
};
class GLRenderer final : public Renderer {
    Settings opt;
    gaze::EffectPass fx;
    Target fxColor;
    size_t transientLights=0;
    void effects(const std::vector<gaze::ActiveEffect> &items) override {
        fx.active=items;
        if(!transientLights && std::none_of(items.begin(),items.end(),[](auto &a){return a.source.light>0;}))return;
        auto rig=currentRig;
        rig.lights.resize(rig.lights.size()-std::min(transientLights,rig.lights.size()));
        size_t base=rig.lights.size();
        for(const auto &a:items)if(a.source.light>0) {
            auto &e=a.source;
            auto &l=rig.lights.emplace_back();
            l.position=fx.origin(a)+fx.axis(a)*(.44f*e.radius);
            l.color=max(e.color,vec3(0));
            if(e.style==gaze::Flame || e.style==gaze::Flare)l.color*=vec3(1,.27f,.045f);
            float envelope=e.burst?std::exp(-5*a.elapsed/e.life):1+.07f*std::sin(a.elapsed*27+float(e.seed));
            l.intensity=e.light*e.gain*envelope;
            l.range=12*e.radius;l.radius=.35f*e.radius;l.castsShadow=false;
        }
        selectSurface(true);
        emitters.set(rig);
        currentRig=std::move(rig);
        transientLights=currentRig.lights.size()-base;
        dirtyLights=true;
    }
    std::vector<GLuint> ids,cutouts;
    std::vector<Mesh> meshes;
    std::shared_ptr<const gaze::Animation> animation;
    std::vector<Map::Track> animationTracks;
    std::vector<Instance> visible;
    std::array<std::vector<Instance>,5> reduced;
    float lodScale=0;
    bool hasTerrain=false,layerTerrain=false,hasStreams=false;
    std::map<const gaze::TileArchive*,gaze::TilePool> tilePools;
    bool tileEnabled=false;
    int tileTaps=1,tileView=0;
    bool streaming=false;
    int geometryView=0;
    ivec4 groundMode{};
    void bindGround(const Mesh &m) const {
        glUniform4i(400,m.terrain?1:0,groundMode.y,groundMode.z,groundMode.w);
        if(!m.terrain)return;
        constexpr int slots[]={0,1,8,9,10,18,19,20};
        vec4 scale,rough;
        for(int i=0;i<4;i++) {
            const auto &layer=m.terrain->layers()[i];
            scale[i]=layer.metres;rough[i]=layer.roughness;
            glBindTextureUnit(slots[2*i],ids.at(2*layer.color+1));
            glBindTextureUnit(slots[2*i+1],ids.at(2*layer.normal));
        }
        glUniform4fv(401,1,value_ptr(scale));
        glUniform4fv(402,1,value_ptr(rough));
    }
    std::vector<Placement> previous;
    bool synced = false;
    GpuTimer timer;
    gaze::FroxelFog fog;
    bool fogVariant=false,displayVariant=false;
    gaze::DisplayTransform displayTransform;
    gaze::Bloom bloom;
    gaze::CameraLens cameraLens;
    gaze::HorizonAO horizons;
    bool previousMotion=false;
    bool bloomVariant=false;
    gaze::Precipitation precipitation;
    Target precipitationDepth;
    bool precipitationVariant=false,canPrecipitate=false;
    gaze::CloudField weatherField;
    bool cloudVariant=false;
    GLint fragmentImages=0;
    gaze::Planet planet;
    bool planetVariant=false,lastSky=false;
    gaze::LocalShadows localMaps;
    bool localVariant=false;
    Target localDepth,contactDepth, shadow, mirror, roadMirror, scene, final, opaque, diffused;
    GLuint sheenBuffer=0, diffusionProgram=0;
    bool canFabric=false, hasMedium=false;
    gaze::DepthPyramid pyramid,visibilityDepth{true};
    Target occluders;
    gaze::RayScene rayScene;
    GLuint worldReflection=0;
    bool lastWorld=false;
    int rayFrame=0;
    Target rawHit, reflectionCache[2], reflected;
    int writeIndex=0;
    bool ssrVariant=false, pcssVariant=false, contactVariant=false, hasHistory=false;
    GLuint traceReflection=0,filterReflection=0,mixReflection=0;
    GLuint incidentColor() const {return diffused.color?diffused.color:scene.color;}
    GLuint resolvedColor() const {return reflected.color?reflected.color:incidentColor();}
    gaze::MaterialRegistry registry;
    gaze::Lighting currentRig;
    gaze::Samplers samplers;
    bool hasTransmission=false,glassVariant=false;
    int transmissionSamples=0;
    gaze::Transparency transparency;
    gaze::DepthPeeling peeling;
    bool canPeel=false,peelVariant=false;
    GLint textureUnits=0;
    gaze::DecalAtlas decals;
    bool hasPlants=false,vegetation=false;
    float breeze=0;
    bool useHeight=false;
    int heightLimit=0,parallaxSteps=0,shadowSteps=0;
    bool useViews=false, specularMaps=false, hasBlend=false;
    bool refractWater = false;
    std::vector<vec3> lights;
    GLuint surface = 0, sky = 0, post = 0, depth = 0, empty = 0, env = 0;
    mat4 lightVP;
    Cascades splits;
    std::array<Target, 4> cascadeMaps;
    int cascadeSize = 0;
    gaze::LightBuffer emitters;
    gaze::EnvironmentFilter skyFilter;
    gaze::LocalReflections local;
    bool canFilter=false, canCoat=false, showFlakes=false, authoredShader=false;
    std::array<vec3,9> coefficients{};
    std::string surfaceVariant;
    void enableFabric() {
        canFabric=true;
        surfaceVariant+="#define GAZE_FABRIC 1\n";
        const auto &table=gaze::sheenAlbedo();
        glCreateBuffers(1,&sheenBuffer);
        glNamedBufferStorage(sheenBuffer,sizeof(table),table.data(),0);
    }
    void selectSurface(bool needsLights,bool force=false) {
        if(!force && surface && (!needsLights || authoredShader))return;
        // Compile loop-heavy quadrature and cluster reads only for scenes that
        // use emitters. Promote on the first runtime light edit, never per frame.
        auto define=surfaceVariant+(needsLights?"#define GAZE_EMITTERS 1\n":"");
        GLuint next=program(outdoor?"drive/scene.vert":"scene.vert",
                            outdoor?"drive/surface.frag":"surface.frag",define);
        const auto lut=gaze::brdfTable();
        glProgramUniform2fv(next,120,144,value_ptr(lut.front()));
        if(!outdoor)glProgramUniform3fv(next,34,9,value_ptr(coefficients.front()));
        glDeleteProgram(surface);
        surface=next;
        authoredShader=needsLights;
    }
    gaze::ProbeBuffer probeBuffer;
    GLuint mapBuffer=0, energyBuffer=0;
    int chartSize=0;
    bool proxies=false, dirtyLights=true;
    bool hasWater=false,waterVariant=false;
    gaze::WaveAtlas waves;
    bool canSimulate=false,waveVariant=false;
    GLuint underwater=0;
    int waterSteps=0;
    bool procedural = false, outdoor = false, driving = false;
    GLuint wave = 0, tracks = 0, vfx = 0, particleBuffer = 0;
    Atmosphere atm;
    void environment(GLuint id, float time) {
        glProgramUniform4f(id, 17, atm.sun.x, atm.sun.y, atm.sun.z, time);
        glProgramUniform4f(id, 18, atm.rain, atm.snow, atm.mist, atm.wet);
        if (procedural) glProgramUniform1i(id, 72, true);
        if (id == sky)
            return;
        glProgramUniform4f(id, 19, atm.car.x, atm.car.y, atm.car.z, atm.speed);
        glProgramUniform4f(id, 20, atm.heading.x, atm.heading.y, atm.heading.z, atm.brake);
        glProgramUniform4f(id, 21, atm.cover, atm.slip, atm.distance, atm.length);
        int count = std::min(6, int(atm.flashes.size()));
        if (procedural) glProgramUniform1i(id, 65, count);
        if (procedural && count)
            glProgramUniform4fv(id, 66, count, value_ptr(atm.flashes.front()));
        int n = std::min(6, int(lights.size()));
        glProgramUniform1i(id, 22, n);
        if (n)
            glProgramUniform3fv(id, 23, n, value_ptr(lights[0]));
    }
    void effects(const mat4 &vp, vec3 eye, float time) {
        int count = int(atm.particles.size() / 2);
        int rain = precipitation.resolution()?0:int(atm.rain * 9200);
        int snow = precipitation.resolution()?0:int(atm.snow * 5500);
        if (!(count + rain + snow))
            return;
        glUseProgram(vfx);
        glUniformMatrix4fv(0, 1, GL_FALSE, value_ptr(vp));
        glUniform3fv(4, 1, value_ptr(eye));
        glUniform4f(5, time, atm.sun.y, atm.slip, atm.cover);
        glUniform2i(6, rain, snow);
        glUniform3fv(7, 1, value_ptr(atm.car));
        glNamedBufferData(particleBuffer, std::max<size_t>(32, atm.particles.size_bytes()),
                          count ? atm.particles.data() : nullptr, GL_STREAM_DRAW);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, particleBuffer);
        glBindVertexArray(empty);
        glDepthMask(GL_FALSE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, rain + snow + count);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }
    float turbidity = 1;
    GLuint vapor=0, temporal=0;
    Target history,historyDepth,current,shortRange,morphEdges,morphWeights;
    GLuint edgeProgram=0,areaProgram=0,blendProgram=0;
    vec2 previousJitter{0};
    vec3 priorCar{0},priorHeading{0,0,-1};
    GLuint screenBounce=0;
    bool validHistory=false;
    Camera lastCamera{};
    mat4 priorVP{1};
    float previousTime=0;
    int sampleIndex=0;
    static float halton(int n,int base){
        float v=0,f=1;
        while(n){f/=base;v+=f*(n%base);n/=base;}
        return v;
    }
    bool baked = false;
    mat4 lastVP{0};
    Stats render(Target &target, mat4 vp, vec3 eye, int pass, float time) {
        const bool depthOnly=pass==2 || pass==5 || pass==6 || pass==7 || pass==8;
        target.bind();
        Stats stats;
        glDisable(GL_CULL_FACE);
        if (!depthOnly) {
            decals.bind();
            if(authoredShader)emitters.assign(surface,vp,target.w,target.h,stats);
            glDisable(GL_DEPTH_TEST);
            if (outdoor) {
                environment(sky, time);
                environment(surface, time);
                glBindTextureUnit(5, wave);
                glBindTextureUnit(6, tracks);
            }
            for(int idx=1;idx<=7;++idx) glColorMaski(idx, GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
            glBindTextureUnit(0,vapor);
            weatherField.bindSky();
            glUseProgram(sky);
            glUniformMatrix4fv(0, 1, GL_FALSE, value_ptr(inverse(vp)));
            glUniform3fv(4, 1, value_ptr(eye));
            glBindTextureUnit(2, env);
            glBindVertexArray(empty);
            glDrawArrays(GL_TRIANGLES, 0, 3);
        }
        for(int idx=1;idx<=7;++idx) glColorMaski(idx, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LESS);
        if (procedural && pass == 2) {
            glEnable(GL_POLYGON_OFFSET_FILL);
            glPolygonOffset(1.7f, 4.f);
        }
        glUseProgram(depthOnly ? depth : surface);
        glUniformMatrix4fv(0, 1, GL_FALSE, value_ptr(vp));
        if(depthOnly && opt.highway) {
            glUniform4f(19,atm.car.x,atm.car.y,atm.car.z,atm.speed);
            glUniform4f(20,atm.heading.x,atm.heading.y,atm.heading.z,atm.brake);
        }
        if (!depthOnly) {
            glUniformMatrix4fv(4, 1, GL_FALSE, value_ptr(lightVP));
            glUniform3fv(8, 1, value_ptr(eye));
            glUniform1i(9, pass);
            glUniform1f(10, time);
            glUniformMatrix4fv(100,1,GL_FALSE,value_ptr(priorVP));
            if(opt.highway) {
                glUniform3fv(370,1,value_ptr(priorCar));
                glUniform3fv(371,1,value_ptr(priorHeading));
            }
            glUniform1f(44, turbidity);
            glUniform1i(98, refractWater);
            glUniform2f(11, float(target.w), float(target.h));
            glUniform1i(64, cascadeSize);
            if (cascadeSize) {
                glUniformMatrix4fv(45, 4, GL_FALSE, value_ptr(splits.transforms[0]));
                glUniform4fv(61, 1, value_ptr(splits.ends));
                glUniform4fv(62, 1, value_ptr(splits.spans));
                glUniform4fv(63, 1, value_ptr(splits.viewDepth));
                for (int i = 0; i < 4; i++)
                    glBindTextureUnit(11 + i, cascadeMaps[i].depth);
            }
            glBindTextureUnit(3, shadow.depth);
            glBindTextureUnit(4, pass ? 0 : mirror.color);
            if (outdoor)
                glBindTextureUnit(7, pass ? 0 : roadMirror.color);
        }
        Frustum frustum(vp);
        // Both transmissive solids and water sample a separate snapshot of the opaque queue.
        int optics=pass==0?transmissionSamples:0;
        stats.transmissionSamples=optics;
        int ordered=pass==0 && hasBlend?peeling.layers():0;
        stats.transparencyLayers=ordered;
        int layers=depthOnly?1:hasBlend?3+2*ordered:pass==0?2:1;
        for (int layer = 0; layer < layers; ++layer) {
            if(layer==1 && pass==0 && (optics || (hasWater && refractWater))) {
                opaque.snapshot(target.fbo,target.w,target.h,optics!=0);
                glBindTextureUnit(7,opaque.color);
                glBindTextureUnit(15,opaque.depth);
            }
            int index=(layer-2)/2;
            bool tail=layer==2+2*ordered;
            bool front=ordered && layer>=2 && !tail;
            bool select=front && layer%2==0;
            if(select)peeling.select(index,target.depth);
            else if(front || tail) {
                if(ordered)peeling.bindBound(tail?ordered-1:index);
                transparency.begin(target.depth,target.w,target.h,ordered>0);
            }
            for (auto &m : meshes) {
                if(pass==8 && !m.occluder())continue;
                if(pass==4 && !m.inCapture)continue;
                bool glass=m.mat.alphaMode==gaze::AlphaMode::Blend || (opt.highway && m.kind==14 && m.mat.alpha<1);
                bool optical=optics && m.mat.transmission>0 && !m.mat.unlit && m.kind!=1;
                if(transmissionSamples && depthOnly && m.mat.transmission>=.999f && m.mat.transmissionMap<0 &&
                   m.mat.metallic<=.001f && !m.mat.unlit)continue;
                int materialLayer=glass?2:((m.kind==1 || optical)?1:0);
                if (std::min(layer,2) != materialLayer)
                    continue;
                if ((pass != 0 && m.kind == 1) || ((pass == 2 || pass == 6) && m.kind == 3) || (pass == 3 && m.kind == 6))
                    continue;
                stats.submitted += m.transforms.size();
                visible.clear();
                bool useLevels=lodScale>0 && !m.levels.empty() && (pass==0 || pass==5) && !glass;
                if(useLevels)for(auto &bucket:reduced)bucket.clear();
                for (size_t i = 0; i < m.transforms.size(); i++) {
                    if (procedural && depthOnly && m.transforms[i].color.w < -9.f)
                        continue;
                    if (opt.cull && !frustum.contains(m.bounds[i]))
                        continue;
                    if(opt.cull && opt.viewCulling && (pass==0 || pass==8) && m.rigid && !procedural &&
                       !(opt.highway && m.transforms[i].color.w < -1.5f) &&
                       !frustum.intersects(m,m.transforms[i].model)) {
                        ++stats.boxCulled;
                        continue;
                    }
                    // The road-specific distance tiers require a real tracking rig.
                    // Ordinary outdoor projects use the viewing frustum and projected LOD error.
                    if (driving && opt.cull && m.transforms.size() > 10) {
                        float cutoff = m.kind == 21 ? 42.f
                                       : m.kind == 22 ? 70.f
                                       : m.kind == 23 ? 38.f
                                       : m.kind == 24 ? 260.f
                                       : pass == 2     ? 140.f
                                       : m.kind == 7  ? 95.f
                                       : m.kind == 20 ? 155.f
                                       : m.kind == 2  ? 415.f
                                                      : 280.f;
                        auto diff = vec3(m.bounds[i]) - atm.car;
                        float distance2 = dot(diff, diff);
                        if (distance2 > cutoff * cutoff || (m.kind == 24 && distance2 <= 38.f * 38.f))
                            continue;
                    }
                    if(useLevels) {
                        auto b=m.bounds[i];
                        float z=(vp*vec4(vec3(b),1)).w-b.w;
                        float allowed=z*lodScale*m.radius/std::max(b.w,1.e-6f);
                        size_t level=0;
                        while(level<m.levels.size() && m.levels[level].error<=allowed)++level;
                        if(level) {reduced[level-1].push_back(m.transforms[i]);continue;}
                    }
                    visible.push_back(m.transforms[i]);
                }
                auto full=visible.size();
                if(useLevels)for(size_t i=0;i<m.levels.size();i++) {
                    const auto &bucket=reduced[i];
                    if(bucket.empty())continue;
                    stats.draws++;
                    stats.triangles+=m.levels[i].count/3*bucket.size();
                    stats.trianglesSaved+=(m.count-m.levels[i].count)/3*bucket.size();
                    stats.reducedInstances+=bucket.size();
                    visible.insert(visible.end(),bucket.begin(),bucket.end());
                }
                if (visible.empty())continue;
                stats.draws+=full>0;
                stats.instances+=visible.size();
                bool indirect=m.stream && m.stream->active();
                if(!indirect)stats.triangles+=m.count/3*full;
                glNamedBufferData(m.instances, visible.size() * sizeof(Instance), visible.data(),
                                  GL_STREAM_DRAW);
                bool useMask=m.cutout && vegetation && m.mat.alphaMode==gaze::AlphaMode::Mask &&
                             m.mat.alpha>0 && m.mat.cutoff/m.mat.alpha==m.cutoutThreshold;
                glBindTextureUnit(0,useMask?m.cutout:m.col);
                glBindTextureUnit(1, m.nrm);
                auto &a = m.mat;
                m.bindings.bind(depthOnly,useViews,samplers.active(),textureUnits);
                int blend=glass?(ordered?(tail?4:select?(index?3:2):5):1):0;
                glUniform3i(290,int(a.faces),blend,a.unlit);
                if(hasPlants)glUniform4f(372,vegetation?a.foliage.height:0.f,
                                           breeze*a.foliage.bend,time,previousTime);
                int mode=a.heightMap>=0 && useHeight?std::min(heightLimit,int(a.heightMode)):-1;
                if(useHeight) {
                    glBindTextureUnit(26,mode>0?ids.at(2*a.heightMap):0);
                    glUniform4f(292,a.heightScale,float(mode),float(parallaxSteps),float(shadowSteps));
                }
                glUniform2f(29, a.alpha, a.cutoff);
                glUniform1i(15, m.col != 0 || (!depthOnly && m.tiles));
                if(!depthOnly && !tilePools.empty()) {
                    if(m.tiles)m.tiles->bind(pass==0,tileEnabled,tileTaps,tileView);
                    else glUniform4i(405,0,0,0,0);
                }
                if (!depthOnly) {
                    decals.receiver(m.source,!glass && !optical && !a.unlit && m.kind!=1);
                    if(glassVariant) {
                        glUniform4f(354,optical?a.transmission:0.f,a.ior,a.thickness,float(optics));
                        if(optical) {
                            glUniform4f(355,a.extinction.x,a.extinction.y,a.extinction.z,
                                        float((a.transmissionMap>=0?1:0)+(a.thicknessMap>=0?2:0)));
                            m.bindings.bindVolume();
                            glBindTextureUnit(5,a.transmissionMap>=0?ids.at(2*a.transmissionMap):0);
                            glBindTextureUnit(6,a.thicknessMap>=0?ids.at(2*a.thicknessMap):0);
                        }
                    }
                    glUniform3fv(13, 1, value_ptr(m.tint));
                    glUniform1i(12, m.kind);
                    glUniform1f(14, a.roughness);
                    glBindTextureUnit(8, m.mr);
                    glBindTextureUnit(9, m.occ);
                    glBindTextureUnit(10, m.em);
                    glUniform4f(30, a.metallic, a.normalScale, a.strength, a.coat);
                    glUniform4f(31, a.emissive.x, a.emissive.y, a.emissive.z, 0);
                    glUniform4f(32, a.dielectric.x, a.dielectric.y, a.dielectric.z, a.coatRoughness);
                    glUniform3i(33, m.mr != 0, m.occ != 0, m.em != 0);
                    glUniform1i(16, m.nrm != 0 && mode!=0);
                    if(specularMaps) {
                        glBindTextureUnit(24,a.specularMap<0?0:ids.at(2*a.specularMap));
                        glBindTextureUnit(25,a.specularColorMap<0?0:ids.at(2*a.specularColorMap+1));
                        glUniform2i(291,a.specularMap>=0,a.specularColorMap>=0);
                    }
                    if(canFabric) {
                        auto image=[&](int i,int srgb=0){return i<0?0u:ids.at(2*i+srgb);};
                        glBindTextureUnit(21,image(a.directionMap));
                        glBindTextureUnit(22,image(a.sheenMap,1));
                        glBindTextureUnit(23,image(a.sheenRoughMap));
                        glUniform4f(115,a.anisotropy,a.rotation,a.sheenRoughness,
                                    a.foliage.height>0 && !vegetation?0.f:a.subsurface);
                        glUniform4f(116,a.sheen.r,a.sheen.g,a.sheen.b,a.diffusionRadius);
                        glUniform4f(117,a.extinction.x,a.extinction.y,a.extinction.z,a.thickness);
                        glUniform3i(118,a.directionMap>=0,a.sheenMap>=0,a.sheenRoughMap>=0);
                    }
                    if(canCoat) {
                        auto image=[&](int i){return i<0?0u:ids.at(2*i);};
                        glBindTextureUnit(18,image(a.coatWeightMap));
                        glBindTextureUnit(19,image(a.coatRoughMap));
                        glBindTextureUnit(20,image(a.coatNormalMap));
                        glUniform3i(112,a.coatWeightMap>=0,a.coatRoughMap>=0,a.coatNormalMap>=0);
                        glUniform3f(113,a.coatNormalScale,showFlakes?std::clamp(a.flakeCoverage,0.f,1.f):0.f,
                                    a.flakeSize);
                    }
                }
                if(!depthOnly && layerTerrain)bindGround(m);
                bool waterSurface=pass==0 && m.kind==1 && waterSteps;
                if(waterSurface) {
                    // Keep the interface in front of the eye during a crossing
                    // even when the ordinary near plane would cut it away.
                    glEnable(GL_DEPTH_CLAMP);
                    glBindTextureUnit(6,mirror.depth);
                }
                glBindVertexArray(m.vao);
                if(indirect)m.stream->issue(vp,pass,surface,m.vao);
                else if(full)glDrawElementsInstanced(GL_TRIANGLES,m.count,GL_UNSIGNED_INT,nullptr,GLsizei(full));
                if(useLevels)for(size_t i=0;i<m.levels.size();i++) {
                    auto n=reduced[i].size();
                    if(!n)continue;
                    const auto &range=m.levels[i];
                    glDrawElementsInstancedBaseInstance(GL_TRIANGLES,GLsizei(range.count),GL_UNSIGNED_INT,
                        reinterpret_cast<void*>(range.first*sizeof(uint32_t)),GLsizei(n),GLuint(full));
                    full+=n;
                }
                if(waterSurface) {
                    glDisable(GL_DEPTH_CLAMP);
                    glBindTextureUnit(6,tracks);
                }
                if(optical) {
                    glBindSampler(5,0);
                    glBindSampler(6,0);
                    glBindTextureUnit(5,wave);
                    glBindTextureUnit(6,tracks);
                }
            }
            if(samplers.active())gaze::MaterialBindings::reset(textureUnits);
            if(select)peeling.selected();
            else if(front)transparency.capture(peeling,index,surface);
            if(tail)transparency.composite(target.fbo,empty,ordered?&peeling:nullptr);
        }
        if (procedural && pass == 2)
            glDisable(GL_POLYGON_OFFSET_FILL);
        if (outdoor && pass == 0) {
            for(int idx=1;idx<=7;++idx) glColorMaski(idx, GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
            effects(vp, eye, time);
            for(int idx=1;idx<=7;++idx) glColorMaski(idx, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        }
        return stats;
    }

  public:
    GLRenderer(const Map &map, Settings s) : opt(s), meshes(map.batches.size()), animation(map.animation), animationTracks(map.tracks) {
        try {
            initialize(map);
        } catch (...) {
            destroy();
            throw;
        }
    }

  private:
    void initialize(const Map &map) {
        if (opt.quality < 0)
            opt.quality = opt.balanced ? 2 : 4;
        fog.configure(map.fogVolumes);
        procedural = map.procedural;
        outdoor = procedural || opt.highway || map.outdoor;
        const std::string variant = opt.highway ? "#define GAZE_HIGHWAY 1\n" :
                                    procedural ? "#define GAZE_CITY 1\n" : "";
        glGetIntegerv(GL_MAX_TEXTURE_IMAGE_UNITS,&textureUnits);
        glGetIntegerv(GL_MAX_FRAGMENT_IMAGE_UNIFORMS,&fragmentImages);
        GLint vertexImages=0,vertexStorage=0,imageUnits=0;
        glGetIntegerv(GL_MAX_VERTEX_IMAGE_UNIFORMS,&vertexImages);
        glGetIntegerv(GL_MAX_VERTEX_SHADER_STORAGE_BLOCKS,&vertexStorage);
        glGetIntegerv(GL_MAX_IMAGE_UNITS,&imageUnits);
        canSimulate=vertexImages>=1 && fragmentImages>=7 && imageUnits>=8;
        canPeel=fragmentImages>=6 && imageUnits>=7;
        canPrecipitate=fragmentImages>=5 && imageUnits>=5 && vertexImages>=1 && vertexStorage>=2;
        canFilter=textureUnits>=18 && !procedural;
        bool gltfCoat=!opt.highway && std::any_of(map.batches.begin(),map.batches.end(),[](auto &b) {
            return b.materialId>=0 && b.coat>0;
        });
        canCoat=(opt.coating || gltfCoat) && textureUnits>=21;
        surfaceVariant=variant+(canFilter?"#define GAZE_IBL 1\n":"")+(canCoat?"#define GAZE_COAT 1\n":"");
        for(const auto &b:map.batches) {
            b.foliage.validate();
            hasPlants|=b.foliage.height>0;
            hasTerrain|=bool(b.terrain);
            if(b.heightMap>=0) {
                require(std::isfinite(b.heightScale) && b.heightScale>0,"Invalid height depth");
                useHeight=true;
            }
            hasTransmission|=b.transmission>0;
            for(const auto &view:b.views)useViews|=view.transformed();
            specularMaps|=b.specularMap>=0 || b.specularColorMap>=0;
            hasBlend|=b.alphaMode==gaze::AlphaMode::Blend || (opt.highway && b.response==Response::Glass && b.alpha<1);
            hasMedium|=b.subsurface>0 && b.diffusionRadius>0;
            canFabric|=b.subsurface>0 || b.anisotropy>0 || dot(b.sheen,b.sheen)>0;
        }
        GLint storage=0;
        glGetIntegerv(GL_MAX_FRAGMENT_SHADER_STORAGE_BLOCKS,&storage);
        for(const auto &b:map.batches)if(b.tiles && storage>=8) {
            if(b.alphaMode!=gaze::AlphaMode::Opaque || b.response!=Response::Standard ||
               b.terrain || b.transmission>0 || b.views[0].sampler!=gaze::Sampler{})
                throw std::invalid_argument("Tiled textures require opaque repeating standard materials");
            auto [it,added]=tilePools.try_emplace(b.tiles.get());
            if(added)it->second.init(b.tiles);
        }
        if(!tilePools.empty())surfaceVariant+="#define GAZE_TILES 1\n";
        if(hasPlants)surfaceVariant+="#define GAZE_FOLIAGE 1\n";
        layerTerrain=hasTerrain && textureUnits>=21;
        if(layerTerrain)surfaceVariant+="#define GAZE_TERRAIN 1\n";
        if(!map.reflections.empty() && textureUnits>=28) {
            local.configure(map.reflections);
            surfaceVariant+="#define GAZE_LOCAL 1\n";
        }
        useHeight=useHeight && textureUnits>=27;
        if(useHeight)surfaceVariant+="#define GAZE_HEIGHT 1\n";
        if(useViews)surfaceVariant+="#define GAZE_VIEWS 1\n";
        specularMaps=specularMaps && textureUnits>=26;
        if(specularMaps)surfaceVariant+="#define GAZE_SPECULAR 1\n";
        surfaceVariant+=decals.configure(map,textureUnits,useHeight,specularMaps,local.enabled());
        canFabric=canFabric && textureUnits>=24;
        if(canFabric)enableFabric();
        sky = program("quad.vert", outdoor ? "drive/sky.frag" : "sky.frag", variant);
        temporal=program("quad.vert","temporal.frag");
        glCreateTextures(GL_TEXTURE_3D,1,&vapor);
        glTextureStorage3D(vapor,1,GL_R8,64,64,64);
        std::vector<unsigned char> noise(64*64*64);
        uint32_t seed=1234567;
        for(auto &b:noise){seed=1664525u*seed+1013904223u;b=seed>>24;}
        glTextureSubImage3D(vapor,0,0,0,0,64,64,64,GL_RED,GL_UNSIGNED_BYTE,noise.data());
        glTextureParameteri(vapor,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        if (outdoor) {
            vfx = program("drive/vfx.vert", "drive/vfx.frag", variant);
            glCreateBuffers(1, &particleBuffer);
            wave = texture(Atmosphere::grid, Atmosphere::grid, GL_R16F);
            tracks = texture(Atmosphere::bins, 1, GL_RG16F);
            glTextureParameteri(wave, GL_TEXTURE_WRAP_S, GL_REPEAT);
            glTextureParameteri(wave, GL_TEXTURE_WRAP_T, GL_REPEAT);
            glClearTexImage(wave, 0, GL_RED, GL_FLOAT, nullptr);
            glClearTexImage(tracks, 0, GL_RG, GL_FLOAT, nullptr);
            atm.sun = normalize(vec3(-.52, .32, -.78));

        }
        depth = program(outdoor?"drive/scene.vert":"scene.vert","depth.frag",variant+"#define GAZE_DEPTH 1\n"+
                      (hasPlants?"#define GAZE_FOLIAGE 1\n":"")+(useViews?"#define GAZE_VIEWS 1\n":"")+(useHeight?"#define GAZE_HEIGHT 1\n":""));
        post = program("quad.vert", "post.frag", variant);
        glCreateVertexArrays(1, &empty);
        // The same image may be referenced in both color and linear data roles.
        ids.resize(2 * map.images.size());
        std::vector<bool> used(ids.size());
        for (auto &b : map.batches) {
            if(layerTerrain && b.terrain)for(const auto &layer:b.terrain->layers()) {
                used.at(2*size_t(layer.color)+1)=true;
                used.at(2*size_t(layer.normal))=true;
            }
            for (int i : {b.color, b.emission,b.sheenMap,b.specularColorMap})
                if (i >= 0)
                    used.at(i * 2 + 1) = true;
            for (int i : {b.normal, b.occlusion, b.mr,b.coatWeightMap,b.coatRoughMap,b.coatNormalMap,b.directionMap,b.sheenRoughMap,b.specularMap,b.heightMap,b.transmissionMap,b.thicknessMap})
                if (i >= 0)
                    used.at(i * 2) = true;
        }
        // Preserve the original sampler chain for other consumers of the
        // same image, including a different alpha threshold or live edits.
        std::map<std::pair<size_t,float>,GLuint> masks;
        for(auto &b:map.batches)
            if(b.foliage.height>0 && b.color>=0 && b.alphaMode==gaze::AlphaMode::Mask &&
               b.cutoff>0 && b.alpha>=b.cutoff)masks[{2*size_t(b.color)+1,b.cutoff/b.alpha}]=0;
        for (size_t i = 0; i < ids.size(); ++i) {
            if (!used[i])
                continue;
            const auto &img = map.images[i / 2];
            int w, h, n;
            auto px = stbi_load_from_memory(img.bytes.data(), int(img.bytes.size()), &w, &h, &n, 4);
            require(px, "Image decode failed");
            GLenum fmt=i%2 ? GL_SRGB8_ALPHA8 : GL_RGBA8;
            // BC1 for large opaque color maps. Keep alpha masks and normal maps intact.
            if(opt.highway && i%2 && n==3 && w>=1024 && h>=1024) {
                GLint count=0;
                glGetIntegerv(GL_NUM_EXTENSIONS,&count);
                for(int ext=0;ext<count;ext++)
                    if(std::string((const char*)glGetStringi(GL_EXTENSIONS,ext))=="GL_EXT_texture_compression_s3tc")
                        fmt=0x8C4C; // GL_COMPRESSED_SRGB_S3TC_DXT1_EXT
            }
            auto id=ids[i]=texture(w,h,fmt,true);
            glTextureSubImage2D(id, 0, 0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px);
            glGenerateTextureMipmap(id);
            std::unique_ptr<stbi_uc,decltype(&stbi_image_free)> owned(px,stbi_image_free);
            for(auto &[key,mask]:masks)if(key.first==i) {
                mask=texture(w,h,GL_SRGB8_ALPHA8,true);
                cutouts.push_back(mask);
                gaze::maskMips(px,w,h,key.second,[&](int level,int width,int height,const uint8_t *pixels) {
                    glTextureSubImage2D(mask,level,0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
                });
            }
        }
        int w, h, n;
        // Analytic sky and neutral horizon fallback for zero-asset scenes.
        float horizon[] = {2.1f, 3.2f, 5.f, 4.f, 3.6f, 3.2f};
        w = 1;
        h = 2;
        auto hdr = procedural ? horizon : stbi_loadf("assets/sky.hdr", &w, &h, &n, 3);
        require(hdr, "Sky decode failed");
        env = texture(w, h, GL_RGB16F, true);
        glTextureSubImage2D(env, 0, 0, 0, w, h, GL_RGB, GL_FLOAT, hdr);
        glGenerateTextureMipmap(env);
        if (!outdoor) {
            coefficients=projectSky(hdr,w,h);
        }
        glTextureParameteri(env, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        if (!procedural) stbi_image_free(hdr);
        for (size_t i = 0; i < meshes.size(); i++) {
            registry.add(map.batches[i],i);
            meshes[i].bindings.compile(map.batches[i].views,samplers);
            auto track=std::upper_bound(animationTracks.begin(),animationTracks.end(),i,[](size_t n,const auto &t){return n<t.first;});
            bool dynamic=track==animationTracks.begin()?bool(animation):bool(std::prev(track)->animation);
            meshes[i].init(map.batches[i], ids,dynamic);
            hasStreams|=bool(meshes[i].stream);
            if(auto it=tilePools.find(map.batches[i].tiles.get());it!=tilePools.end())
                meshes[i].tiles=&it->second;
            const auto &b=map.batches[i];
            if(b.foliage.height>0 && b.color>=0 && b.alpha>0) {
                auto it=masks.find({2*size_t(b.color)+1,b.cutoff/b.alpha});
                if(it!=masks.end()) {
                    meshes[i].cutout=it->second;
                    meshes[i].cutoutThreshold=it->first.second;
                }
            }
            hasWater |= meshes[i].kind==1;
        }
        lighting(map.lighting);
        auto &lm=map.lightmap;
        const size_t bytes=lm.pixels.size()*sizeof(gaze::Irradiance);
        GLint limit=0;
        glGetIntegerv(GL_MAX_SHADER_STORAGE_BLOCK_SIZE,&limit);
        require(bytes<=size_t(limit),"Lightmap exceeds GL storage block limit");
        glCreateBuffers(1,&mapBuffer);
        glNamedBufferStorage(mapBuffer,bytes?bytes:32,bytes?lm.pixels.data():nullptr,0);
        chartSize=int(lm.size);
        vec3 sun = normalize(vec3(-.72, .39, -.56));
        lightVP = ortho(-48.f, 48.f, -48.f, 48.f, 1.f, 220.f) * lookAt(sun * 110.f, vec3(0), vec3(0, 1, 0));
    }
    void destroy() {
        glDeleteBuffers(1,&mapBuffer);
        glDeleteBuffers(1,&energyBuffer);
        glDeleteBuffers(1,&sheenBuffer);
        for(auto shader:{traceReflection,filterReflection,mixReflection,worldReflection})glDeleteProgram(shader);
        glDeleteProgram(diffusionProgram);
        glDeleteProgram(screenBounce);
        glDeleteProgram(underwater);
        glDeleteTextures(1,&vapor); glDeleteProgram(temporal);
        glDeleteProgram(edgeProgram);glDeleteProgram(areaProgram);glDeleteProgram(blendProgram);
        glDeleteTextures(1, &wave);
        glDeleteTextures(1, &tracks);
        glDeleteBuffers(1, &particleBuffer);
        if (vfx)
            glDeleteProgram(vfx);
        glDeleteTextures(GLsizei(ids.size()), ids.data());
        glDeleteTextures(GLsizei(cutouts.size()),cutouts.data());
        glDeleteTextures(1, &env);
        glDeleteVertexArrays(1, &empty);
        for (auto p : {surface, sky, depth, post})
            glDeleteProgram(p);
    }

  public:
    ~GLRenderer() override { destroy(); }
    void atmosphere(const Atmosphere &state) override {
        if (!outdoor)
            return;
        driving = true;
        atm = state;
        local.invalidate();
        if (atm.waves.size() == Atmosphere::grid * Atmosphere::grid)
            glTextureSubImage2D(wave, 0, 0, 0, Atmosphere::grid, Atmosphere::grid, GL_RED, GL_FLOAT,
                                atm.waves.data());
        if (atm.tracks.size() == 2 * Atmosphere::bins)
            glTextureSubImage2D(tracks, 0, 0, 0, Atmosphere::bins, 1, GL_RG, GL_FLOAT, atm.tracks.data());
    }
    Stats draw(const Camera &c, int w, int h, float time) override {
        auto start = std::chrono::steady_clock::now();
        timer.begin();
        auto &o = c.graphics;
        auto profile = levels.at(o.quality < 0 ? opt.quality : o.quality);
        if(decals.count) {
            bool enabled=o.decals && profile.samples>0;
            int debug=enabled?std::clamp(o.decalDebug,0,3):0;
            if(enabled!=decals.active || debug!=decals.debug) {
                decals.active=enabled;
                decals.debug=debug;
                validHistory=hasHistory=false;
                local.invalidate();lastVP=mat4(0);
            }
        }
        if(hasPlants) {
            float gain=o.vegetation?std::clamp(o.wind,0.f,2.f):0.f;
            bool changed=o.vegetation!=vegetation || gain!=breeze;
            if(changed || (gain>0 && time!=previousTime)) {
                baked=false;
                lastVP=mat4(0);
                local.invalidate();
            }
            if(changed)validHistory=hasHistory=false;
            vegetation=o.vegetation;
            breeze=gain;
        }
        size_t terrainUpload=0,terrainTriangles=0,terrainMorphs=0;
        if(hasTerrain) {
            const auto range=o.terrainRange>0?std::clamp(o.terrainRange,6.f,128.f):0.f;
            const ivec4 mode{1,o.terrainTriplanar,o.terrainHeights,std::clamp(o.terrainDebug,0,2)};
            for(auto &m:meshes)if(m.terrain) {
                terrainUpload+=m.refine({c.eye.x,c.eye.z},range,layerTerrain);
                terrainTriangles+=m.count/3;
                terrainMorphs+=m.morphs;
            }
            if(terrainUpload || mode!=groundMode) {
                local.invalidate();rayScene.invalidate();baked=false;lastVP=mat4(0);
                if(mode!=groundMode)hasHistory=validHistory=false;
            }
            groundMode=mode;
        }
        const int displayWidth=w,displayHeight=h;
        lodScale=std::clamp(o.meshError,0.f,8.f)*2.f*std::tan(radians(c.fov)*.5f)/float(h);
        int aa=std::clamp(o.antialias,0,5);
        if(!aa)aa=o.taa && profile.resolution>=1536?4:profile.fxaa?2:1;
        if(aa>=4 && profile.samples<10)aa=profile.fxaa?2:1;
        if(aa==5) {
            float scale=std::clamp(o.renderScale,.5f,1.f);
            w=std::max(1,int(std::round(w*scale)));
            h=std::max(1,int(std::round(h*scale)));
        }
        turbidity = o.water;
        int div = profile.reflectionDivisor;
        if(useHeight) {
            int cap=std::min(int(o.heightLimit),profile.samples?3:1);
            if(heightLimit!=cap || o.heightShadows!=lastCamera.graphics.heightShadows) {
                validHistory=hasHistory=false;baked=false;lastVP=mat4(0);
            }
            heightLimit=cap;
            parallaxSteps=cap>=2?std::min(72,3*profile.samples):0;
            shadowSteps=o.heightShadows?parallaxSteps/2:0;
        }
        if (shadow.w != profile.resolution) {
            baked = false;
            lastVP = mat4(0);
            const int size = profile.resolution;
            shadow.resize(size, size, 0);
            glTextureParameteri(shadow.depth, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
            glTextureParameteri(shadow.depth, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
        }

        if (w != scene.w || h != scene.h)
            lastVP = mat4(0);
        if (hasWater) mirror.resize(std::max(1, w / div), std::max(1, h / div), GL_RGBA16F);
        const auto &water=o.interfaceWater;
        int iterations=hasWater && water.enabled && textureUnits>=16 && profile.samples>=6?
            (profile.samples>=16?7:profile.samples>=10?5:3):0;
        bool below=iterations && c.eye.y<water.level;
        bool submerged=below && water.debug==0;
        if(iterations!=waterSteps || water!=lastCamera.graphics.interfaceWater ||
           (iterations && below!=(lastCamera.eye.y<water.level))) {
            validHistory=hasHistory=false;lastVP=mat4(0);
        }
        waterSteps=iterations;
        refractWater = waterSteps || profile.resolution >= 1536;
        int taps=hasTransmission && o.transmission && profile.samples>=6 && textureUnits>=16?
            std::min(32,profile.samples*2):0;
        if(taps!=transmissionSamples) {
            baked=validHistory=hasHistory=false;
            local.invalidate();lastVP=mat4(0);
        }
        transmissionSamples=taps;
        if(!taps && !(refractWater && hasWater) && opaque.fbo)opaque.release();
        bool localEnabled=local.enabled() && o.localReflections;
        if(local.enabled() && (o.localReflections!=lastCamera.graphics.localReflections ||
           o.boxProjection!=lastCamera.graphics.boxProjection)) {
            validHistory=hasHistory=false;
            lastVP=mat4(0);
        }
        if(local.enabled() && (o.filteredIBL!=lastCamera.graphics.filteredIBL ||
           o.environmentYaw!=lastCamera.graphics.environmentYaw || o.directLights!=lastCamera.graphics.directLights ||
           o.areaSamples!=lastCamera.graphics.areaSamples || o.heightLimit!=lastCamera.graphics.heightLimit ||
           o.heightShadows!=lastCamera.graphics.heightShadows || o.multipleScattering!=lastCamera.graphics.multipleScattering ||
           o.bakedLighting!=lastCamera.graphics.bakedLighting || o.indirectDiffuse!=lastCamera.graphics.indirectDiffuse ||
           o.probeGI!=lastCamera.graphics.probeGI || o.layeredCoat!=lastCamera.graphics.layeredCoat ||
           o.flakes!=lastCamera.graphics.flakes || o.fabric!=lastCamera.graphics.fabric ||
           o.clusterDebug!=lastCamera.graphics.clusterDebug))local.invalidate();
        const bool hybrid=outdoor && o.hybridRoad;
        bool debugRoad=hybrid && o.roadDebug;
        const bool contact=o.contactShadows && textureUnits>=29 && profile.samples>=6 && !o.shadowDebug &&
                           !o.probeDebug && !o.clusterDebug && !debugRoad;
        const bool contactDebug=contact && o.contactDebug;
        const int contactSteps=contact?std::min(32,profile.samples*2):0;
        const bool reflect=!contactDebug && (o.rayReflections || o.screenReflections) && !debugRoad && profile.samples>=6 &&
                            !o.probeDebug && !o.clusterDebug && !o.shadowDebug;
        const bool gtao=o.horizonAO && o.ao>0 && profile.samples>=6 && !debugRoad && !o.shadowDebug && !contactDebug &&
                        !o.probeDebug && !o.clusterDebug && !o.reflectionDebug && !submerged;
        const bool captureLobes=reflect || gtao;
        const bool world=reflect && o.rayReflections && !outdoor && profile.samples>=10 &&
                         !o.filteredIBL && rayScene.prepare(meshes);
        const int raySamples=world?(profile.samples>=24?8:profile.samples>=16?6:4):0;
        if(!o.rayReflections && rayScene.triangles())rayScene.release();
        if(world!=lastWorld || o.rayDenoise!=lastCamera.graphics.rayDenoise || o.rayReflections!=lastCamera.graphics.rayReflections)
            validHistory=hasHistory=false;
        lastWorld=world;
        const int sunMode=profile.samples>=10?std::clamp(o.sunFilter,0,2):0;
        bool debugShadows=o.shadowDebug && profile.samples>=10;
        bool advancedSun=sunMode || debugShadows;
        bool physicalSky=(o.physicalSky || o.volumetricClouds) && outdoor && textureUnits>=32 && profile.samples>=6 && currentRig.atmosphere;
        bool clouds=physicalSky && o.volumetricClouds && o.clouds>0 && o.cloudCover>0 && fragmentImages>=4;
        bool promoteCloud=clouds && !cloudVariant;
        bool promoteSky=physicalSky && (!planetVariant || promoteCloud);
        if(promoteSky) {
            std::string variant=opt.highway?"#define GAZE_HIGHWAY 1\n":procedural?"#define GAZE_CITY 1\n":"";
            if(promoteCloud)variant+="#define GAZE_CLOUD_FIELD 1\n";
            GLuint next=program("quad.vert","drive/sky.frag",variant+"#define GAZE_PLANET 1\n");
            glDeleteProgram(sky);
            sky=next;
            if(!planetVariant)surfaceVariant+="#define GAZE_PLANET 1\n";
            if(promoteCloud)surfaceVariant+="#define GAZE_CLOUD_FIELD 1\n";
            cloudVariant|=promoteCloud;
            planetVariant=true;
        }
        bool sameCloud=o.volumetricClouds==lastCamera.graphics.volumetricClouds &&
                       o.clouds==lastCamera.graphics.clouds && o.wind==lastCamera.graphics.wind &&
                       o.cloudCover==lastCamera.graphics.cloudCover && o.cloudHistory==lastCamera.graphics.cloudHistory &&
                       o.cloudShadows==lastCamera.graphics.cloudShadows;
        if(clouds || bool(weatherField.size()))local.invalidate();
        if(physicalSky!=lastSky || !sameCloud) {
            validHistory=hasHistory=false;
            local.invalidate();lastVP=mat4(0);
            lastSky=physicalSky;
        }
        bool localRequested=o.localShadows && o.directLights && textureUnits>=31 && profile.samples>=6;
        const auto &slots=localMaps.plan(currentRig,localRequested?profile.samples:0);
        if(authoredShader)emitters.shadowSlots(slots);
        bool drawLocal=localMaps.faces()>0;
        int sheets=canPeel && hasBlend && profile.samples>=6?
            std::clamp(o.transparencyLayers,0,profile.samples>=16?8:profile.samples>=10?6:2):0;
        if(sheets!=peeling.layers())validHistory=hasHistory=false;
        peeling.resize(w,h,sheets);
        bool promotePeel=sheets && !peelVariant;
        if(promotePeel) {
            surfaceVariant+="#define GAZE_DEPTH_PEEL 1\n";
            peelVariant=true;
        }
        bool precip=outdoor && profile.samples>=6 && canPrecipitate && o.precipitation.enabled;
        bool promotePrecip=precip && !precipitationVariant;
        if(precip || precipitation.resolution())local.invalidate();
        if(precip!=bool(precipitation.resolution()))validHistory=hasHistory=false;
        if(promotePrecip) {
            surfaceVariant+="#define GAZE_PRECIPITATION 1\n";
            precipitationVariant=true;
        }
        bool promoteGlass=transmissionSamples && !glassVariant;
        if(promoteGlass) {
            surfaceVariant+="#define GAZE_TRANSMISSION 1\n";
            glassVariant=true;
        }
        int waveMode=waterSteps && canSimulate?std::clamp(water.waveMode,0,2):0;
        bool promoteWaves=waveMode && !waveVariant;
        if(promoteWaves) {
            surfaceVariant+="#define GAZE_WAVE_FIELD 1\n";
            waveVariant=true;
        }
        bool promoteWater=waterSteps && !waterVariant;
        if(promoteWater) {
            surfaceVariant+="#define GAZE_WATER_OPTICS 1\n";
            waterVariant=true;
        }
        if(promoteWaves || promoteWater || promoteGlass || promotePeel || promotePrecip || promoteSky || (drawLocal && !localVariant) || (captureLobes && !ssrVariant) || (advancedSun && !pcssVariant) || (contact && !contactVariant)) {
            if(drawLocal && !localVariant)surfaceVariant+="#define GAZE_LOCAL_SHADOWS 1\n";
            localVariant|=drawLocal;
            if(contact && !contactVariant)surfaceVariant+="#define GAZE_CONTACT 1\n";
            if(captureLobes && !ssrVariant)surfaceVariant+="#define GAZE_SSR 1\n";
            if(advancedSun && !pcssVariant)surfaceVariant+="#define GAZE_PCSS 1\n";
            selectSurface(authoredShader,true);
            glProgramUniform3f(surface,105,currentRig.sun,currentRig.ambient,currentRig.atmosphere?1.f:0.f);
            ssrVariant|=captureLobes;
            pcssVariant|=advancedSun;
            contactVariant|=contact;
        }
        if(ssrVariant)glProgramUniform1i(surface,390,gtao);
        if(contactVariant)glProgramUniform3f(surface,344,std::clamp(o.contactDistance,.02f,1.f),
                                               float(contactSteps),contactDebug?1.f:0.f);
        if(pcssVariant) {
            glProgramUniform2i(surface,342,sunMode,debugShadows);
            glProgramUniform3f(surface,343,std::clamp(o.sunRadius,.0005f,.06f),
                               std::clamp(o.sunNormalBias,0.f,2.f),std::clamp(o.sunDepthBias,0.f,1.f));
        }
        const auto &last=lastCamera.graphics;
        if(o.contactShadows!=last.contactShadows || o.contactDebug!=last.contactDebug ||
           o.contactDistance!=last.contactDistance)validHistory=hasHistory=false;
        if(o.localShadows!=last.localShadows || o.softLocalShadows!=last.softLocalShadows ||
           (o.localShadows && o.quality!=last.quality)) {
            validHistory=hasHistory=false;
            local.invalidate();lastVP=mat4(0);
        }
        if(o.sunFilter!=last.sunFilter || o.shadowDebug!=last.shadowDebug ||
           o.sunRadius!=last.sunRadius || o.sunNormalBias!=last.sunNormalBias ||
           o.sunDepthBias!=last.sunDepthBias) {
            validHistory=hasHistory=false;
            local.invalidate();lastVP=mat4(0);
        }
        if(o.screenReflections!=lastCamera.graphics.screenReflections ||
           o.reflectionHistory!=lastCamera.graphics.reflectionHistory ||
           o.reflectionDebug!=lastCamera.graphics.reflectionDebug)validHistory=false;
        bool useFog=o.volumetricFog && profile.samples>=6 && !debugRoad && !debugShadows && !contactDebug &&
                    !o.probeDebug && !o.clusterDebug && !o.reflectionDebug;
        bool calibrated=o.metering.mode>0 && textureUnits>=9 && fragmentImages>=1;
        int bloomLevels=bloom.prepare(displayWidth,displayHeight,profile.samples,
                                      o.lensBloom && c.grade.bloom>0 && textureUnits>=10);
        float threshold=std::clamp(o.bloomThreshold,.01f,32.f);
        if((useFog && !fogVariant) || (calibrated && !displayVariant) || (bloomLevels && !bloomVariant)) {
            std::string host=opt.highway?"#define GAZE_HIGHWAY 1\n":procedural?"#define GAZE_CITY 1\n":"";
            if(bloomVariant || bloomLevels)host+="#define GAZE_BLOOM 1\n";
            bloomVariant|=bloomLevels>0;
            if(fogVariant || useFog)host+="#define GAZE_FOG 1\n";
            if(displayVariant || calibrated)host+="#define GAZE_DISPLAY 1\n";
            GLuint next=program("quad.vert","post.frag",host);
            glDeleteProgram(post);post=next;fogVariant|=useFog;displayVariant|=calibrated;
        }
        if(!calibrated && displayVariant) {
            glProgramUniform4f(post,13,0,0,0,0);
            displayTransform.release();
        }
        // Suppress legacy distance haze when the participating medium replaces
        // it. Physical aerial perspective remains a separate atmospheric term.
        if(fogVariant)glProgramUniform3f(surface,105,currentRig.sun,currentRig.ambient,
                                        currentRig.atmosphere && (!useFog || physicalSky)?1.f:0.f);
        bool stableFog=o.volumetricFog==last.volumetricFog && o.fogDensity==last.fogDensity &&
                       o.fogAnisotropy==last.fogAnisotropy && o.fogVolumes==last.fogVolumes &&
                       o.fogShadows==last.fogShadows && o.fogDebug==last.fogDebug &&
                       o.fogTemporal==last.fogTemporal && o.physicalSky==last.physicalSky &&
                       o.localShadows==last.localShadows && o.directLights==last.directLights;
        if(!stableFog)validHistory=false;
        bool useTAA=aa>=4 && !contactDebug && !debugRoad && !debugShadows;
        if(aa>=4 && !useTAA)aa=profile.fxaa?2:1;
        bool morph=aa==3;
        if(o.antialias!=last.antialias || o.renderScale!=last.renderScale ||
           o.temporalDebug!=last.temporalDebug || displayWidth!=final.w || displayHeight!=final.h)
            validHistory=hasHistory=false;
        if(o.hybridRoad!=lastCamera.graphics.hybridRoad || o.planarRoad!=lastCamera.graphics.planarRoad ||
           o.roadDebug!=lastCamera.graphics.roadDebug || w!=scene.w || h!=scene.h || time<previousTime || time-previousTime>.22f ||
           distance(c.eye,lastCamera.eye)>3.f || abs(c.fov-lastCamera.fov)>6.f ||
           c.graphics.quality!=lastCamera.graphics.quality || o.directLights!=lastCamera.graphics.directLights ||
           o.filteredIBL!=lastCamera.graphics.filteredIBL || o.environmentYaw!=lastCamera.graphics.environmentYaw ||
           o.fabric!=lastCamera.graphics.fabric || o.diffusion!=lastCamera.graphics.diffusion ||
           o.layeredCoat!=lastCamera.graphics.layeredCoat || o.flakes!=lastCamera.graphics.flakes ||
           o.multipleScattering!=lastCamera.graphics.multipleScattering ||
           o.clusterDebug!=lastCamera.graphics.clusterDebug || o.probeGI!=lastCamera.graphics.probeGI || o.screenGI!=lastCamera.graphics.screenGI ||
           o.probeDebug!=lastCamera.graphics.probeDebug || o.bakedLighting!=lastCamera.graphics.bakedLighting || o.indirectDiffuse!=lastCamera.graphics.indirectDiffuse ||
           o.areaSamples!=lastCamera.graphics.areaSamples ||
           dot(normalize(c.target-c.eye),normalize(lastCamera.target-lastCamera.eye))<.94f) {
            validHistory=false;hasHistory=false;
        }
        if(o.horizonAO!=last.horizonAO || o.aoDebug!=last.aoDebug || (gtao && (o.ao!=last.ao || o.radius!=last.radius)) ||
           o.aoSpecular!=last.aoSpecular)validHistory=false;
        bool aoContinuous=horizons.prepare(w,h,gtao,o.aoHistory && last.aoHistory && o.radius==last.radius &&
            time>previousTime && time-previousTime<.22f && distance(c.eye,lastCamera.eye)<3.f &&
            abs(c.fov-lastCamera.fov)<6.f && dot(normalize(c.target-c.eye),normalize(lastCamera.target-lastCamera.eye))>.94f);
        bool canUseLens=profile.samples>=6 && !debugRoad && !debugShadows && !contactDebug && !o.temporalDebug;
        bool blur=canUseLens && o.motionBlur && o.shutterAngle>0 && o.lensDebug!=2;
        bool focus=canUseLens && o.depthOfField && o.lensDebug!=1;
        bool motionContinuous=blur && previousMotion && displayWidth==final.w && displayHeight==final.h &&
            w==scene.w && h==scene.h && time>previousTime && time-previousTime<.22f &&
            distance(c.eye,lastCamera.eye)<3.f && abs(c.fov-lastCamera.fov)<6.f &&
            dot(normalize(c.target-c.eye),normalize(lastCamera.target-lastCamera.eye))>.94f;
        cameraLens.prepare(displayWidth,displayHeight,profile.samples,blur,focus);
        if(!useTAA)validHistory=false;
        if(!reflect || !o.reflectionHistory || o.taa!=lastCamera.graphics.taa)hasHistory=false;
        if(!validHistory)sampleIndex=0;
        if(useTAA) {
            history.resize(displayWidth,displayHeight,GL_RGBA16F,false);
            historyDepth.resize(w,h,0);
        } else if(history.fbo){history.release();historyDepth.release();}
        if(morph || useTAA)current.resize(displayWidth,displayHeight,GL_RGBA16F,false);
        else if(current.fbo)current.release();
        if(morph) {
            morphEdges.resize(w,h,GL_RG8,false);
            morphWeights.resize(w,h,GL_RGBA8,false);
            if(!edgeProgram)edgeProgram=program("quad.vert","morph_edges.frag");
            if(!areaProgram)areaProgram=program("quad.vert","morph_weights.frag");
            if(!blendProgram)blendProgram=program("quad.vert","morph_blend.frag");
        } else if(morphEdges.fbo){morphEdges.release();morphWeights.release();}
        bool dynamicGI=o.probeGI && probeBuffer.active() && o.indirectDiffuse && !(chartSize && o.bakedLighting);
        bool screenGI=dynamicGI && o.screenGI && profile.samples>0 && !o.probeDebug;
        bool diffuseMedium=hasMedium && canFabric && o.fabric && o.diffusion && profile.samples>0;
        scene.resize(w,h,GL_RGBA16F,true,profile.samples>0,screenGI,diffuseMedium,captureLobes);
        if(canFabric) {
            glProgramUniform1i(surface,119,o.fabric);
            glBindBufferBase(GL_SHADER_STORAGE_BUFFER,7,sheenBuffer);
        }
        probeBuffer.bind(surface,dynamicGI);
        showFlakes=o.flakes;
        if(canCoat)glProgramUniform1i(surface,114,o.layeredCoat);
        bool useIBL=canFilter && o.filteredIBL && !physicalSky;
        const int cubeSize=profile.resolution>=2048?256:profile.resolution>=1536?128:64;
        if(o.filteredIBL!=lastCamera.graphics.filteredIBL || o.environmentYaw!=lastCamera.graphics.environmentYaw ||
           o.multipleScattering!=lastCamera.graphics.multipleScattering)lastVP=mat4(0);
        if((o.multipleScattering || useIBL) && !energyBuffer) {
            const auto &lookup=gaze::directionalAlbedo();
            glCreateBuffers(1,&energyBuffer);
            glNamedBufferStorage(energyBuffer,sizeof(lookup),lookup.data(),0);
        }
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER,6,energyBuffer);
        glProgramUniform1i(surface,110,o.multipleScattering);
        float steps=profile.samples>=16?14.f:profile.samples>=10?8.f:profile.samples>0?4.f:0.f;
        glProgramUniform3f(sky,19,steps,o.volumetricClouds && o.cloudCover<=0?0.f:o.clouds,o.wind);
        if(!outdoor){
            glProgramUniform4f(sky,17,-.1744f,.1744f,-.969f,time);
            if(steps>0 && o.clouds>0 && (time!=previousTime || lastCamera.graphics.clouds!=o.clouds || lastCamera.graphics.wind!=o.wind))
                lastVP=mat4(0);
        }
        final.resize(displayWidth,displayHeight,GL_RGBA8,false);
        auto vp =
            perspective(radians(c.fov), float(displayWidth)/displayHeight, .09f, 1400.f) * lookAt(c.eye, c.target, vec3(0, 1, 0));
        if (outdoor) {
            if (!driving) {
                if(c.sky!=lastCamera.sky || o.hybridRoad!=lastCamera.graphics.hybridRoad)local.invalidate();
                atm.car = vec3(c.eye.x,0,c.eye.z);
                const auto forward = vec3(c.target.x-c.eye.x,0,c.target.z-c.eye.z);
                atm.heading = dot(forward,forward) > 1.e-8f ? normalize(forward) : vec3(0,0,-1);
                atm.sun = sunAt(c.sky.hour);
                atm.rain = c.sky.rain;
                atm.snow = c.sky.snow;
                atm.mist = c.sky.fog;
                atm.wet = c.sky.wet;
                atm.cover = c.sky.cover;
                for (auto &m : meshes)
                    if (m.kind == 15 && m.original.size() == 1 && !m.transforms.empty()) {
                        auto pose = m.transforms.front().model;
                        atm.car = vec3(pose[3]);
                        atm.heading = -normalize(vec3(pose[2]));
                        break;
                    }
            }
            lights.clear();
            for (auto &m : meshes)
                if (m.kind == 17 && m.original.size() > 2)
                    for (auto &a : m.transforms)
                        lights.emplace_back(a.model * vec4(-2.21, 6.21, 0, 1));
            std::sort(lights.begin(), lights.end(),
                      [&](vec3 a, vec3 b) { return distance(a, atm.car) < distance(b, atm.car); });
            vec3 source = atm.sun.y < -.05f ? -atm.sun : atm.sun;
            if(physicalSky)source=atm.sun.y<-.12f?-atm.sun:atm.sun;
            source.y = std::max(physicalSky?.004f:.09f, source.y);
            vec3 center = atm.car + atm.heading * 16.f;
            lightVP = ortho(-56.f, 56.f, -56.f, 56.f, 1.f, 340.f) *
                      lookAt(center + normalize(source) * 170.f, center, vec3(0, 1, 0));
            vec4 origin = lightVP * vec4(0, 0, 0, 1);
            vec2 grid = vec2(origin) * float(shadow.w) * .5f;
            vec2 shift = (glm::round(grid) - grid) * 2.f / float(shadow.w);
            lightVP[3] += vec4(shift, 0, 0);
            baked = false;
            lastVP = mat4(0);
        }
        float daylight=outdoor?glm::smoothstep(-.14f,.11f,atm.sun.y):1.f;
        vec3 loss=glm::max(glm::make_vec3(water.extinction.data()),vec3(0))*std::max(0.f,o.water);
        vec3 fill=glm::max(glm::make_vec3(water.scattering.data()),vec3(0))*(.035f+.965f*daylight);
        if(waterVariant) {
            glProgramUniform4f(surface,360,waterSteps?(below?-1.f:1.f):0.f,water.level,
                               std::clamp(water.ior,1.f,1.6f),std::clamp(water.waves,0.f,2.f));
            glProgramUniform4f(surface,361,loss.x,loss.y,loss.z,water.foam?1.f:0.f);
            glProgramUniform4f(surface,362,fill.x,fill.y,fill.z,float(waterSteps));
            glProgramUniform1i(surface,363,std::clamp(water.debug,0,3));
        }
        bool planar=outdoor && (atm.wet>.01f || precip) && (!hybrid || (o.planarRoad && profile.samples));
        if(outdoor)glProgramUniform3i(surface,341,hybrid,planar,debugRoad);
        if (proxies && dirtyLights) emitters.proxies(meshes);
        dirtyLights=false;
        if(authoredShader)emitters.bind(surface,o.directLights,o.areaSamples,o.clustered,o.clusterDebug);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER,4,mapBuffer);
        glProgramUniform3i(surface,106,o.bakedLighting?chartSize:0,o.directLights,o.indirectDiffuse);
        gaze::FrameGraph graph;
        Stats streamed;
        if(!tilePools.empty()) {
            bool enabled=o.streamTextures && profile.samples>0;
            int taps=std::clamp(o.tileAnisotropy,1,8),view=std::clamp(o.tileDebug,0,2);
            if(tileEnabled!=enabled || tileTaps!=taps || tileView!=view) {
                validHistory=hasHistory=false;lastVP=mat4(0);local.invalidate();
            }
            tileEnabled=enabled;tileTaps=taps;tileView=view;
            graph.external("page feedback");
            graph.add("texture residency",{"page feedback"},"tile atlas",[&]{
                for(auto &[key,pool]:tilePools)pool.update(tileEnabled,streamed);
            });
        }
        if(hasStreams) {
            const bool use=o.streamGeometry && profile.samples>0;
            if(streaming!=use || geometryView!=o.geometryDebug) {
                streaming=use;geometryView=o.geometryDebug;
                validHistory=hasHistory=false;
                baked=false;lastVP=mat4(0);local.invalidate();
            }
            if(streaming){baked=false;lastVP=mat4(0);}
            graph.external("scene data");
            graph.add("cluster pages and indirect commands",{"scene data"},"world",[&] {
                Frustum hull(vp);
                for(auto &m:meshes)if(m.stream) {
                    const bool fixed=m.transforms.size()==1 && m.transforms[0].model==mat4(1);
                    m.stream->prepare(vp,hull.planes,lodScale,opt,streaming && fixed,geometryView,streamed);
                }
            });
        } else graph.external("world");
        bool skyUpdate=physicalSky && !planet.ready(c.eye.y,atm.sun.y);
        if(physicalSky) {
            if(canFilter)skyFilter.bind(surface,false,o.environmentYaw);
            graph.add(skyUpdate?"atmosphere LUTs":"cached atmosphere",{"world"},"environment",[&] {
                planet.apply(empty,sky,surface,true,c.eye.y,atm.sun.y);
            });
        } else if(useIBL && !skyFilter.ready(cubeSize)) {
            graph.add("GGX environment", {"world"}, "environment", [&]{
                skyFilter.build(env,empty,cubeSize);
                skyFilter.bind(surface,true,o.environmentYaw);
            });
        } else {
            graph.external("environment");
            if(canFilter)skyFilter.bind(surface,useIBL,o.environmentYaw);
        }
        if(planetVariant && !physicalSky)planet.apply(empty,sky,surface,false,c.eye.y,atm.sun.y);
        glProgramUniform2f(sky,111,useIBL?1.f:0.f,o.environmentYaw);
        int shadowUpdates=0;
        graph.add("shadow maps", {"world"}, "shadows", [&] {
            if (advancedSun || profile.resolution >= 2048) {
                vec3 dir = outdoor ? (atm.sun.y < -.05f ? -atm.sun : atm.sun) : vec3(-.72, .39, -.56);
                if(physicalSky)dir=atm.sun.y<-.12f?-atm.sun:atm.sun;
                dir.y = std::max(physicalSky?.004f:.09f, dir.y);
                Cascades next;
                next.fit(c, float(w) / h, normalize(dir), profile.resolution, 180.f);
                for (int i = 0; i < 4; i++) {
                    auto &target = cascadeMaps[i];
                    if (!baked || target.w != profile.resolution || splits.transforms[i] != next.transforms[i]) {
                        target.resize(profile.resolution, profile.resolution, 0);
                        glTextureParameteri(target.depth, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
                        glTextureParameteri(target.depth, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
                        render(target, next.transforms[i], c.eye, 2, time);
                        ++shadowUpdates;
                    }
                }
                cascadeSize = profile.resolution;
                splits = next;
            } else if (cascadeSize) {
                for (auto &target : cascadeMaps)
                    target.release();
                cascadeSize = 0;
            }
            if (!baked) {
                render(shadow, lightVP, c.eye, 2, time);
                baked = true;
            }
        });
        gaze::FrameGraph::Names inputs{"world","shadows","environment"};
        if(!tilePools.empty())inputs.insert(inputs.begin(),"tile atlas");
        gaze::SeaState sea;
        if(waveMode) {
            sea.resolution=profile.samples>=16?256:profile.samples>=10?128:64;
            sea.mode=waveMode;
            sea.amplitude=std::clamp(water.waves,0.f,2.f);
            sea.speed=std::clamp(water.windSpeed,1.f,24.f);
            sea.heading=water.windHeading;
            sea.ior=std::clamp(water.ior,1.f,1.6f);
            sea.sun=outdoor?atm.sun:normalize(vec3(-.72f,.39f,-.56f));
            sea.focus=water.caustics && sea.sun.y>.035f && currentRig.sun>0;
            inputs.emplace_back("displaced water");
            graph.add(waveMode==2?"FFT ocean":"Gerstner shore",{"world"},"displaced water",[&] {
                waves.apply(surface,sea,time);
            });
            if(time!=previousTime)lastVP=mat4(0);
        } else if(waveVariant) {
            waves.release();
            glProgramUniform4f(surface,364,0,0,0,0);
        }
        if(drawLocal) {
            inputs.emplace_back("local visibility");
            graph.add("local shadow maps",{"world"},"local visibility",[&] {
                localDepth.resize(localMaps.size(),localMaps.size(),0);
                localMaps.build(surface,o.softLocalShadows,[&](mat4 projection,vec3 origin) {
                    render(localDepth,projection,origin,6,time);
                    return localDepth.depth;
                });
            });
        } else if(localDepth.fbo)localDepth.release();
        if(clouds) {
            inputs.emplace_back("weather field");
            graph.add("cloud scattering and projection",{"environment"},"weather field",[&] {
                weatherField.render(vapor,sky,surface,c,atm.sun,time,profile.samples,sameCloud);
            });
        } else if(cloudVariant) {
            if(weatherField.size())weatherField.release();
            glProgramUniform4f(surface,351,0,0,0,0);
            glProgramUniform1i(sky,351,0);
        }
        if(precip) {
            inputs.emplace_back("surface mass");
            graph.add("precipitation depth and balance",{"world"},"surface mass",[&] {
                precipitation.update(c,atm,time,profile.samples,surface,[&](mat4 projection) {
                    int size=precipitation.resolution();
                    precipitationDepth.resize(size,size,0);
                    render(precipitationDepth,projection,c.eye,7,time);
                    return precipitationDepth.depth;
                });
            });
        } else if(precipitationVariant) {
            if(precipitation.resolution()) {
                precipitation.release();
                precipitationDepth.release();
            }
            glProgramUniform4f(surface,352,0,0,0,0);
        }
        auto captureInputs=inputs;
        bool refreshLocal=localEnabled && !local.ready(cubeSize);
        if(localEnabled) {
            inputs.emplace_back("local reflections");
            if(refreshLocal)graph.add("reflection capture and GGX",captureInputs,"local reflections",[&] {
                Target face;
                face.resize(cubeSize,cubeSize,GL_RGBA16F);
                // One bounce only. Avoid reading from the array being written.
                local.bind(surface,false,false);
                local.build(cubeSize,empty,[&](mat4 captureVP,vec3 origin) {
                    render(face,captureVP,origin,4,time);
                    return face.color;
                });
                local.bind(surface,true,o.boxProjection);
            });
            else graph.external("local reflections");
        }
        if(!refreshLocal)local.bind(surface,localEnabled,o.boxProjection);
        auto reflectionInputs=inputs;
        if (hasWater) {
            inputs.emplace_back("lake");
            if (vp == lastVP) graph.external("lake");
            else graph.add("water reflection", reflectionInputs, "lake", [&] {
                float level=waterSteps?water.level:0.f;
                mat4 flip=scale(mat4(1),vec3(1,-1,1));
                flip[3].y=2.f*level;
                render(mirror,vp*flip,vec3(flip*vec4(c.eye,1)),1,time);
                lastVP = vp;
            });
        }
        if (planar) {
            inputs.emplace_back("puddles");
            graph.add("road reflection", reflectionInputs, "puddles", [&] {
                int step=hybrid?div:2;
                roadMirror.resize(std::max(1, w / step), std::max(1, h / step), GL_RGBA16F);
                vec3 up = normalize(cross(cross(atm.heading, vec3(0, 1, 0)), atm.heading));
                vec4 plane(up, -dot(up, atm.car));
                mat4 flip = mat4(1) - 2.f * outerProduct(vec4(up, 0), plane);
                render(roadMirror, vp * flip, vec3(flip * vec4(c.eye, 1)), 3, time);
            });
        } else if (roadMirror.fbo) {
            roadMirror.release();
        }
        Stats stats;
        vec2 screenJitter(0);
        mat4 colorVP=vp;
        if(useTAA && validHistory) {
            sampleIndex=sampleIndex%8+1;
            mat4 jitter(1);
            jitter[3].x=(2*halton(sampleIndex,2)-1)/w;
            jitter[3].y=(2*halton(sampleIndex,3)-1)/h;
            screenJitter=vec2(jitter[3])*.5f;
            colorVP=jitter*vp;
        } else if(!hasHistory && !motionContinuous && !aoContinuous)priorVP=vp;
        if(contact) {
            inputs.emplace_back("camera depth");
            graph.add("contact depth",{"world"},"camera depth",[&] {
                contactDepth.resize(w,h,0);
                render(contactDepth,colorVP,c.eye,5,time);
            });
        } else if(contactDepth.fbo)contactDepth.release();
        // Only opaque, undeformed, inexpensive meshes can certify occlusion.
        // Use the jittered projection for this frame, never stale depth.
        bool occlusion=streaming && opt.cull && opt.viewCulling && !procedural && !opt.highway &&
            std::any_of(meshes.begin(),meshes.end(),[](auto &m){return m.occluder();});
        if(occlusion) {
            graph.add("camera occluders",{"world"},"opaque depth",[&]{
                occluders.resize(w,h,0);
                streamed.occlusionTriangles=render(occluders,colorVP,c.eye,8,time).triangles;
            });
            graph.add("conservative cluster visibility",{"opaque depth"},"camera commands",[&]{
                visibilityDepth.build(occluders.depth,empty,w,h);
                for(auto &m:meshes)if(m.stream)
                    m.stream->occlude(colorVP,visibilityDepth.id(),opt.exactGeometryStats,streamed);
            });
            inputs.emplace_back("camera commands");
        } else if(occluders.fbo) {
            visibilityDepth.release();occluders.release();
        }
        const char *sceneOutput=submerged?"inside water":"hdr";
        graph.add("forward", inputs, precip?"lit surfaces":sceneOutput, [&] {
            vp=colorVP;
            if(contact) {
                glBindTextureUnit(28,contactDepth.depth);
                glProgramUniformMatrix4fv(surface,345,1,GL_FALSE,value_ptr(inverse(vp)));
            }
            stats = render(scene, vp, c.eye, 0, time);
            stats.triangles+=streamed.triangles;
            stats.geometryOccluded=streamed.geometryOccluded;
            stats.occlusionTriangles=streamed.occlusionTriangles;
            stats.geometryClusters=streamed.geometryClusters;
            stats.geometryVisible=streamed.geometryVisible;
            stats.geometryFine=streamed.geometryFine;
            stats.geometryMissing=streamed.geometryMissing;
            stats.geometrySlots=streamed.geometrySlots;
            stats.geometryResident=streamed.geometryResident;
            stats.geometryReads=streamed.geometryReads;
            stats.geometryEvictions=streamed.geometryEvictions;
            stats.geometryFaults=streamed.geometryFaults;
            stats.geometryBaseBytes=streamed.geometryBaseBytes;
            stats.geometryPoolBytes=streamed.geometryPoolBytes;
            stats.geometryControlBytes=streamed.geometryControlBytes;
            stats.geometryUpload=streamed.geometryUpload;
            stats.geometryDelayed=streamed.geometryDelayed;
            stats.terrainUpload=terrainUpload;
            stats.terrainTriangles=terrainTriangles;
            stats.terrainMorphs=terrainMorphs;
            stats.terrainLayers=layerTerrain;
            stats.waterSteps=waterSteps;
            stats.waveGrid=sea.resolution;
            stats.solarCaustics=sea.focus;
            stats.submerged=submerged;
            if(o.probeDebug)probeBuffer.visualize(empty,vp,c.eye);
        });
        if(precip)graph.add("lit precipitation",{"lit surfaces","surface mass","shadows"},sceneOutput,[&] {
            glBindFramebuffer(GL_FRAMEBUFFER,scene.fbo);
            glViewport(0,0,w,h);
            glEnable(GL_DEPTH_TEST);
            glBindTextureUnit(3,shadow.depth);
            for(int i=1;i<=7;++i)glColorMaski(i,GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);
            precipitation.draw(vp,lightVP,c,atm,h,int(stats.lights),localMaps.size(),localMaps.columns(),empty);
            for(int i=1;i<=7;++i)glColorMaski(i,GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
            stats.precipitationGrid=precipitation.resolution();
            stats.weatherInstances=precipitation.instances();
        });
        if(submerged)graph.add("underwater extinction",{"inside water"},"hdr",[&] {
            if(!underwater)underwater=computeProgram("submerged.comp");
            glUseProgram(underwater);
            glBindFramebuffer(GL_FRAMEBUFFER,0);
            glMemoryBarrier(GL_SHADER_IMAGE_ACCESS_BARRIER_BIT|GL_TEXTURE_FETCH_BARRIER_BIT);
            glBindImageTexture(0,scene.color,0,GL_FALSE,0,GL_READ_WRITE,GL_RGBA16F);
            glBindTextureUnit(0,scene.depth);
            glUniformMatrix4fv(0,1,GL_FALSE,value_ptr(inverse(colorVP)));
            glUniform4f(4,c.eye.x,c.eye.y,c.eye.z,water.level);
            glUniform3fv(5,1,value_ptr(loss));
            glUniform3fv(6,1,value_ptr(fill));
            glDispatchCompute((w+7)/8,(h+7)/8,1);
            glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT|GL_FRAMEBUFFER_BARRIER_BIT|GL_SHADER_IMAGE_ACCESS_BARRIER_BIT);
            glBindImageTexture(0,0,0,GL_FALSE,0,GL_READ_ONLY,GL_RGBA16F);
        });
        gaze::FrameGraph::Names postInputs{"hdr"};
        if(diffuseMedium) {
            postInputs.emplace_back("diffused");
            graph.add("subsurface diffusion", {"hdr"}, "diffused", [&] {
                if(!diffusionProgram)diffusionProgram=program("quad.vert","diffusion.frag");
                diffused.resize(w,h,GL_RGBA16F,false);
                diffused.bind();
                glDisable(GL_DEPTH_TEST);
                glUseProgram(diffusionProgram);
                glBindTextureUnit(0,scene.color);
                glBindTextureUnit(1,scene.depth);
                glBindTextureUnit(2,scene.scatter);
                glUniform1f(0,.5f*h/std::tan(radians(c.fov)*.5f));
                glUniform1i(1,std::min(128,profile.samples*6));
                glBindVertexArray(empty);
                glDrawArrays(GL_TRIANGLES,0,3);
            });
        } else if(diffused.fbo)diffused.release();
        if(reflect) {
            auto &now=reflectionCache[writeIndex];
            auto &previousHit=reflectionCache[1-writeIndex];
            gaze::FrameGraph::Names queries{"hdr"};
            if(world) {
                if(pyramid.id())pyramid.release();
                graph.external("world BVH");
                queries.emplace_back("world BVH");
            } else {
                graph.add("minimum depth pyramid",{"hdr"},"hiz",[&] {
                    pyramid.build(scene.depth,empty,w,h);
                });
                queries.emplace_back("hiz");
            }
            if(diffuseMedium)queries.emplace_back("diffused");
            graph.add(world?"world reflection rays":"hierarchical reflection rays",queries,"reflected hits",[&] {
                auto &shader=world?worldReflection:traceReflection;
                if(!shader)shader=program("quad.vert",world?"ray_reflection.frag":"reflection_trace.frag");
                rawHit.resize(w,h,GL_RGBA16F,false);
                rawHit.bind();
                glDisable(GL_DEPTH_TEST);
                glUseProgram(shader);
                glBindTextureUnit(1,scene.depth);
                glBindTextureUnit(2,scene.geometry);
                glBindTextureUnit(4,scene.response);
                mat3 rotation=mat3(lookAt(c.eye,c.target,vec3(0,1,0)));
                glUniformMatrix3fv(0,1,world?GL_TRUE:GL_FALSE,value_ptr(rotation));
                glUniform1f(3,1.f/std::tan(radians(c.fov)*.5f));
                glUniform2fv(5,1,value_ptr(screenJitter));
                if(world) {
                    rayScene.bind(shader);
                    if(!hasHistory)rayFrame=0;
                    glUniform1i(4,raySamples);
                    glUniform3fv(6,1,value_ptr(c.eye));
                    glUniform2f(8,currentRig.sun,currentRig.ambient);
                    glUniform3fv(9,9,value_ptr(coefficients.front()));
                    glUniform1f(18,halton(rayFrame+1,2));
                    rayFrame=(rayFrame+1)%64;
                    glUniform2i(104,int(stats.lights),1);
                } else {
                    glBindTextureUnit(0,incidentColor());
                    glBindTextureUnit(3,pyramid.id());
                    glUniform1i(4,std::min(144,profile.samples*7));
                }
                glBindVertexArray(empty);
                glDrawArrays(GL_TRIANGLES,0,3);
            });
            graph.external("reflection history");
            graph.add("reflection denoise",{"reflected hits","reflection history","hdr"},"filtered hits",[&] {
                if(!filterReflection)filterReflection=program("quad.vert","reflection_history.frag");
                now.resize(w,h,GL_RGBA16F);
                now.bind();
                glDisable(GL_DEPTH_TEST);
                glUseProgram(filterReflection);
                glUniform1i(0,hasHistory);
                glUniform1i(1,world?(o.rayDenoise?2:0):1);
                glBindTextureUnit(0,rawHit.color);
                glBindTextureUnit(1,scene.depth);
                glBindTextureUnit(2,scene.geometry);
                glBindTextureUnit(3,scene.motion);
                glBindTextureUnit(4,previousHit.color);
                glBindTextureUnit(5,previousHit.depth);
                glDrawArrays(GL_TRIANGLES,0,3);
                glCopyImageSubData(scene.depth,GL_TEXTURE_2D,0,0,0,0,now.depth,GL_TEXTURE_2D,0,0,0,0,w,h,1);
            });
            queries.emplace_back("filtered hits");
            graph.add("reflection blend",queries,"screen result",[&] {
                if(!mixReflection)mixReflection=program("quad.vert","reflection_mix.frag");
                reflected.resize(w,h,GL_RGBA16F,false);
                reflected.bind();
                glDisable(GL_DEPTH_TEST);
                glUseProgram(mixReflection);
                glBindTextureUnit(0,incidentColor());
                glBindTextureUnit(1,now.color);
                glBindTextureUnit(2,scene.fallback);
                glBindTextureUnit(3,scene.response);
                glBindTextureUnit(4,hasBlend?transparency.transmittance():0);
                glUniform1i(0,hasBlend);
                glUniform1i(1,o.reflectionDebug);
                glDrawArrays(GL_TRIANGLES,0,3);
            });
            postInputs.emplace_back("screen result");
        } else if(reflected.fbo) {
            rawHit.release();reflected.release();pyramid.release();
            for(auto &t:reflectionCache)t.release();
        }
        if(screenGI) {
            postInputs.emplace_back("shortRange");
            graph.add("screen diffuse", {"hdr"}, "shortRange", [&] {
                if(!screenBounce)screenBounce=program("quad.vert","ssgi.frag");
                shortRange.resize((w+1)/2,(h+1)/2,GL_RGBA16F,false);
                shortRange.bind();
                glDisable(GL_DEPTH_TEST);
                glUseProgram(screenBounce);
                glBindTextureUnit(1,scene.depth);
                glBindTextureUnit(2,scene.geometry);
                glBindTextureUnit(3,scene.indirect);
                glBindTextureUnit(4,scene.receiver);
                auto rotation=mat3(lookAt(c.eye,c.target,vec3(0,1,0)));
                glUniformMatrix3fv(4,1,GL_FALSE,value_ptr(rotation));
                glUniform1f(7,1.f/std::tan(radians(c.fov)*.5f));
                glBindVertexArray(empty);
                glDrawArrays(GL_TRIANGLES,0,3);
            });
        } else if(shortRange.fbo)shortRange.release();
        int fogLights=useFog && o.directLights?std::min(16,int(currentRig.lights.size())):0;
        if(useFog) {
            auto mediaInputs=captureInputs;
            graph.add("fog lighting",mediaInputs,"medium",[&] {
                vec3 source=normalize(vec3(-.72,.39,-.56));
                vec3 energy=vec3(1,.62,.31)*5.2f;
                if(outdoor) {
                    bool moon=atm.sun.y<(physicalSky?-.12f:-.05f);
                    source=moon?-atm.sun:atm.sun;
                    source.y=std::max(source.y,physicalSky?.004f:.09f);
                    source=normalize(source);
                    if(physicalSky)energy=vec3(moon?.0024f:8.f);
                    else energy=mix(vec3(.046,.075,.147)*3.14159265f,vec3(7.5,6.6,5.4),smoothstep(-.14f,.11f,atm.sun.y));
                }
                std::array<GLuint,4> depths{};
                if(cascadeSize)for(int i=0;i<4;++i)depths[i]=cascadeMaps[i].depth;
                bool continuous=stableFog && w==scene.w && h==scene.h && time>=previousTime && time-previousTime<.22f &&
                    distance(c.eye,lastCamera.eye)<3 && abs(c.fov-lastCamera.fov)<6 &&
                    dot(normalize(c.target-c.eye),normalize(lastCamera.target-lastCamera.eye))>.94f;
                float fill=currentRig.ambient*.04f;
                if(outdoor && atm.sun.y<-.12f)fill*=physicalSky?.0003f:.08f;
                fog.scatter(c,w,h,profile.samples,colorVP,lightVP,shadow.depth,splits,depths,localMaps.size(),localMaps.tiles(),
                            source,currentRig.sun,energy,fill,physicalSky,fogLights,continuous);
            });
            graph.add("fog integration",{"medium"},"fog",[&]{fog.accumulate(c.fov,float(w)/h);});
            postInputs.emplace_back("fog");
        } else if(fog.size().z)fog.release();
        float focal=1.f/std::tan(radians(c.fov)*.5f);
        auto aoView=mat3(lookAt(c.eye,c.target,vec3(0,1,0)));
        if(gtao) {
            graph.add("horizon integration",{"hdr"},"visibility and bent normals",[&] {
                horizons.integrate(scene.depth,scene.geometry,focal,aoView,o.radius,profile.samples);
            });
            gaze::FrameGraph::Names filterInputs{"visibility and bent normals"};
            if(aoContinuous) {
                graph.external("old visibility");
                filterInputs.emplace_back("old visibility");
            }
            graph.add("bilateral and temporal AO",filterInputs,"filtered visibility",[&] {
                horizons.denoise(scene.depth,scene.geometry,scene.motion,focal,aoContinuous);
            });
            postInputs.emplace_back("filtered visibility");
            graph.add("indirect occlusion",postInputs,"occluded image",[&] {
                glBindFramebuffer(GL_FRAMEBUFFER,0);
                horizons.composite(scene.depth,scene.geometry,focal,aoView,resolvedColor(),scene.indirect,
                    scene.fallback,reflect?incidentColor():0,hasBlend?transparency.transmittance():0,
                    o.ao,o.aoDebug,o.aoSpecular);
            });
            postInputs.emplace_back("occluded image");
        }
        bool useHistory=validHistory;
        if(useTAA) {
            auto temporalInputs=postInputs;
            if(useHistory) {
                graph.external("oldHistory");
                temporalInputs.emplace_back("oldHistory");
            }
            graph.add(aa==5?"HDR temporal upscale":"HDR temporal",temporalInputs,"resolved AA",[&] {
                current.bind();
                glDisable(GL_DEPTH_TEST);
                glUseProgram(temporal);
                glBindTextureUnit(0,resolvedColor());
                glBindTextureUnit(1,history.color);
                glBindTextureUnit(2,scene.motion);
                glBindTextureUnit(3,historyDepth.depth);
                glBindTextureUnit(4,scene.depth);
                glBindTextureUnit(5,hasBlend?transparency.transmittance():0);
                glUniform4f(0,screenJitter.x,screenJitter.y,previousJitter.x,previousJitter.y);
                glUniform4i(1,useHistory,hasBlend,aa==5,o.temporalDebug);
                mat4 skyTransform=priorVP*translate(mat4(1),lastCamera.eye-c.eye)*inverse(colorVP);
                glUniformMatrix4fv(2,1,GL_FALSE,value_ptr(skyTransform));
                glBindVertexArray(empty);
                glDrawArrays(GL_TRIANGLES,0,3);
            });
            postInputs.emplace_back("resolved AA");
        } else if(morph) {
            graph.add("SMAA edges",postInputs,"edges",[&] {
                morphEdges.bind();
                glDisable(GL_DEPTH_TEST);
                glUseProgram(edgeProgram);
                glBindTextureUnit(0,resolvedColor());
                glBindVertexArray(empty);
                glDrawArrays(GL_TRIANGLES,0,3);
            });
            graph.add("SMAA search and area",{"edges"},"coverage",[&] {
                morphWeights.bind();
                glUseProgram(areaProgram);
                glBindTextureUnit(0,morphEdges.color);
                glDrawArrays(GL_TRIANGLES,0,3);
            });
            postInputs.emplace_back("coverage");
            graph.add("SMAA neighbourhood",postInputs,"resolved AA",[&] {
                current.bind();
                glUseProgram(blendProgram);
                glBindTextureUnit(0,resolvedColor());
                glBindTextureUnit(1,morphWeights.color);
                glDrawArrays(GL_TRIANGLES,0,3);
            });
            postInputs.emplace_back("resolved AA");
        }
        auto baseImage=[&]{return useTAA || morph?current.color:resolvedColor();};
        if(!fx.active.empty()) {
            graph.add("Volume and particle lighting",postInputs,"effects HDR",[&] {
                fxColor.resize(displayWidth,displayHeight,GL_RGBA16F,false);
                fxColor.bind();
                glBindVertexArray(empty);
                fx.draw(baseImage(),scene.depth,fxColor.color,displayWidth,displayHeight,c,vp,profile.samples,stats);
            });
            postInputs.emplace_back("effects HDR");
        }
        auto lensInput=[&]{return fx.active.empty()?baseImage():fxColor.color;};
        if(blur || focus) {
            graph.add("lens vectors",postInputs,"circle and displacement",[&] {
                mat4 sky=priorVP*translate(mat4(1),lastCamera.eye-c.eye)*inverse(colorVP);
                cameraLens.measure(scene.depth,scene.motion,motionContinuous?std::clamp(o.shutterAngle/360.f,0.f,1.f):0.f,
                                   c.grade.focus,c.fov,o.sensorHeight,o.metering.aperture,vec4(screenJitter,previousJitter),sky);
            });
            postInputs.emplace_back("circle and displacement");
            if(blur) {
                graph.add("shutter",postInputs,"moving image",[&] {
                    cameraLens.apply(lensInput(),false,o.lensDebug);
                });
                postInputs.emplace_back("moving image");
            }
            if(focus) {
                graph.add("lens prefilter",postInputs,"separate lens layers",[&] {
                    cameraLens.prefilter(blur?cameraLens.motionResult():lensInput());
                });
                postInputs.emplace_back("separate lens layers");
                graph.add("depth of field",postInputs,"focused image",[&] {
                    cameraLens.apply(blur?cameraLens.motionResult():lensInput(),true,o.lensDebug);
                });
                postInputs.emplace_back("focused image");
            }
        }
        auto postSource=[&]{return blur || focus?cameraLens.result():lensInput();};
        if(calibrated) {
            graph.add("luminance histogram",postInputs,"log luminance",[&] {
                displayTransform.histogramPass(postSource(),
                                               displayWidth,displayHeight,o.metering);
            });
            graph.add("eye adaptation",{"log luminance"},"exposure",[&] {
                float dt=time-previousTime;
                bool continuous=last.metering.mode==o.metering.mode && dt>=0 && dt<=1 &&
                                distance(lastCamera.eye,c.eye)<3.f && abs(lastCamera.fov-c.fov)<6.f &&
                                dot(normalize(c.target-c.eye),normalize(lastCamera.target-lastCamera.eye))>.94f;
                displayTransform.adapt(o.metering,dt,continuous);
            });
            postInputs.emplace_back("exposure");
        }
        if(bloomLevels) {
            bloom.schedule(graph,postInputs,postSource,
                           [&]{return calibrated?displayTransform.exposureTexture():0u;},
                           c.grade.exposure,threshold,std::clamp(o.bloomStretch,1.f,2.5f));
        }
        graph.add("post", postInputs,"display", [&] {
            final.bind();
            glDisable(GL_DEPTH_TEST);
            glUseProgram(post);
            if(fogVariant)fog.bind(post,o.fogDebug);
            if(calibrated)displayTransform.bind(post,o.metering);
            if(bloomVariant) {
                glBindTextureUnit(9,bloom.texture());
                glUniform3f(15,bloomLevels?1.f:0.f,threshold,o.bloomDebug?1.f:0.f);
            }
            if (opt.highway) {
                vec4 sunClip=vp*vec4(atm.sun,0);
                glUniform4f(9,sunClip.x,sunClip.y,sunClip.w,blur?0.f:atm.speed);
            } else if (procedural) glUniform1i(8, true);
            glBindTextureUnit(0,postSource());
            glUniform1f(12,useHistory && !o.temporalDebug?std::clamp(o.sharpen,0.f,.7f):0.f);
            glBindTextureUnit(1, scene.depth);
            glBindTextureUnit(2, scene.geometry);
            glBindTextureUnit(3,scene.indirect);
            glBindTextureUnit(4,shortRange.color);
            glUniform1i(10,screenGI);
            auto rotation = mat3(lookAt(c.eye, c.target, vec3(0, 1, 0)));
            glUniformMatrix3fv(4, 1, GL_FALSE, value_ptr(rotation));
            glUniform1i(7, !reflect && !hybrid && !debugShadows && !contactDebug && profile.resolution>=2048 ? (profile.resolution == 4096 ? 36 : 20) : 0);
            const auto &g = c.grade;
            glUniform4f(2, contactDebug || gtao?0.f:o.ao, o.radius, o.contrast, o.vignette);
            glUniform3f(3, gtao?0.f:float(profile.samples), float(aa==2 || (o.antialias==0 && useTAA && !validHistory)), 1.f / std::tan(radians(c.fov) * .5f));
            glUniform4f(0, g.exposure, g.saturation, g.warmth, g.bloom);
            glUniform4f(1, g.focus, focus?0.f:g.blur, g.bars, g.fade);
            glBindVertexArray(empty);
            glDrawArrays(GL_TRIANGLES, 0, 3);
        });
        if(useTAA) {
            graph.add("store HDR history",{"display","resolved AA"},"nextHistory",[&] {
                glCopyImageSubData(current.color,GL_TEXTURE_2D,0,0,0,0,history.color,GL_TEXTURE_2D,0,0,0,0,
                                   displayWidth,displayHeight,1);
                glCopyImageSubData(scene.depth,GL_TEXTURE_2D,0,0,0,0,historyDepth.depth,GL_TEXTURE_2D,0,0,0,0,w,h,1);
            });
        }
        struct Seamless {
            bool restore;
            explicit Seamless(bool use) : restore(use && !glIsEnabled(GL_TEXTURE_CUBE_MAP_SEAMLESS)) {
                if(restore)glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);
            }
            ~Seamless(){if(restore)glDisable(GL_TEXTURE_CUBE_MAP_SEAMLESS);}
        } seamless(useIBL || localEnabled);
        std::vector<std::pair<std::string,double>> costs;
        gaze::submit(graph, useTAA ? "nextHistory" : "display", &costs);
        stats.passTimes=std::move(costs);
        stats.tileBytes=streamed.tileBytes;stats.tileResident=streamed.tileResident;
        stats.tileSlots=streamed.tileSlots;stats.tileFaults=streamed.tileFaults;
        stats.tileReads=streamed.tileReads;stats.tileEvictions=streamed.tileEvictions;
        stats.decalCount=decals.active?decals.count:0;
        stats.decalBytes=decals.bytes;
        stats.reflectionBoxes=localEnabled?local.count():0;
        stats.capturedFaces=refreshLocal?6*local.count():0;
        stats.filteredIBL=useIBL;
        stats.parallaxSteps=parallaxSteps;
        stats.fabric=canFabric && o.fabric;
        stats.diffusion=diffuseMedium;
        stats.layeredCoat=canCoat && o.layeredCoat;
        stats.rayFallback=o.rayReflections && !world;
        stats.rayTriangles=world?rayScene.triangles():0;
        stats.raySamples=raySamples;
        stats.fogGrid=fog.size();stats.fogHistory=fog.reprojected();stats.fogLights=fogLights;
        stats.cloudWidth=weatherField.size();stats.cloudTemporal=weatherField.temporal();
        stats.physicalSky=physicalSky;stats.skyUpdated=skyUpdate;
        stats.contactSteps=contactSteps;
        stats.localSide=localMaps.size();
        stats.localFaces=localMaps.faces();
        stats.localTiles=localMaps.tiles();
        stats.localOverflow=localMaps.dropped();
        stats.localShadowBytes=localMaps.bytes();
        stats.shadowFilter=sunMode;
        stats.shadowResolution=cascadeSize;
        stats.shadowUpdates=shadowUpdates;
        stats.roadMirror=planar;
        stats.depthLevels=int(pyramid.levels());
        stats.reflectionHistory=hasHistory;
        if(reflect) {

            writeIndex=1-writeIndex;
        }
        hasHistory=reflect && o.reflectionHistory && (!world || o.rayDenoise);
        stats.horizonActive=gtao;stats.horizonHistory=aoContinuous;
        stats.shutterActive=blur;stats.focusActive=focus;stats.motionContinuous=motionContinuous;
        previousMotion=blur;
        stats.bloomLevels=bloomLevels;
        stats.calibrated=calibrated;stats.hdrOutput=calibrated && o.metering.hdr;
        stats.aaMode=aa;
        stats.shadingWidth=w;stats.shadingHeight=h;
        stats.temporalHistory=useHistory;
        if(useTAA || reflect || blur || gtao)for(auto &m:meshes)for(auto &a:m.transforms) {
            a.prior=a.model;
            // Instance transforms are affine. Carry the last collision
            // parameter in an unused homogeneous component for the GPU.
            if(opt.highway)a.prior[0].w=a.color.w;
        }
        previousJitter=screenJitter;priorCar=atm.car;priorHeading=atm.heading;
        validHistory=useTAA;
        priorVP=vp; previousTime=time; lastCamera=c;
        stats.gpuMs = timer.end();
        stats.cpuMs =
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        require(glGetError() == GL_NO_ERROR, "OpenGL draw error");
        return stats;
    }
    uintptr_t preview() const override { return final.color; }
    vec4 readPrecipitation(vec2 xz) const override {return precipitation.read(xz);}
    void saveClouds(const std::filesystem::path &path) const override { weatherField.save(path); }
    void saveAtmosphere(const std::filesystem::path &path) const override { planet.save(path); }
    void saveLocalShadows(const std::filesystem::path &path) const override { localMaps.save(path); }
    void saveReflections(const std::filesystem::path &path) const override { local.save(path); }
    void saveEnvironment(const std::filesystem::path &path) const override { skyFilter.save(path); }
    void probes(const gaze::ProbeField &field) override {
        probeBuffer.set(field);
        local.invalidate();
        hasHistory=false;
        lastVP=mat4(0);
        validHistory=false;
    }
    bool materials(const std::vector<gaze::MaterialEdit> &edits) override {
        if(!registry.replace(edits,[&](size_t i,const auto &e) {
            e.apply(meshes[i].mat,meshes[i].tint);
        }))return false;
        // Promote the surface program once for newly activated lobes. Retain
        // the program on undo so dragging a slider through zero is cheap.
        bool needFabric=false,needCoat=false;
        hasTransmission=hasBlend=hasMedium=false;
        for(auto &mesh:meshes) {
            const auto &b=mesh.mat;
            hasBlend|=b.alphaMode==gaze::AlphaMode::Blend || (opt.highway && b.response==Response::Glass && b.alpha<1);
            hasMedium|=b.subsurface>0 && b.diffusionRadius>0;
            hasTransmission|=b.transmission>0;
            needFabric|=b.subsurface>0 || b.anisotropy>0 || dot(b.sheen,b.sheen)>0;
            needCoat|=b.coat>0;
        }
        bool promote=false;
        if(!canFabric && needFabric && textureUnits>=24) {
            enableFabric();
            promote=true;
        }
        if(!canCoat && needCoat && textureUnits>=21) {
            canCoat=true;
            surfaceVariant+="#define GAZE_COAT 1\n";
            promote=true;
        }
        if(promote)selectSurface(authoredShader,true);
        rayScene.invalidate();
        lighting(currentRig);
        baked=false;
        return true;
    }
    void lighting(const gaze::Lighting &rig) override {
        fog.invalidate();
        bool generate=rig.emissiveProxies && !outdoor && std::any_of(meshes.begin(),meshes.end(),[](auto &m){
            return m.kind!=4 && m.mat.alphaMode!=gaze::AlphaMode::Blend && m.mat.cutoff<0 && m.mat.emission<0 && length(m.mat.emissive)>=.001f;
        });
        selectSurface(!rig.lights.empty() || generate);
        if(authoredShader)emitters.set(rig);
        else rig.validate();
        if(&rig!=&currentRig){currentRig=rig;transientLights=0;}
        local.invalidate();
        hasHistory=false;
        chartSize=0; // The stored transport is no longer valid for this light rig.
        proxies=generate;
        dirtyLights=true;
        glProgramUniform3f(surface,105,rig.sun,rig.ambient,rig.atmosphere?1.f:0.f);
        lastVP=mat4(0);
        validHistory=false;
    }
    glm::vec4 readExposure() const override {return displayTransform.read();}
    void saveHDR(const std::filesystem::path &path) const override {displayTransform.save(path);}
    vec4 readFog(int x,int y,int z) const override { return fog.at(x,y,z); }
    vec3 readRadiance(int x,int y) const override {
        if(x<0 || y<0 || x>=final.w || y>=final.h) throw std::out_of_range("HDR coordinates");
        float pixel[4]{};
        glFinish(); // Explicit synchronous inspection, outside the render loop.
        glGetTextureSubImage(current.color?current.color:resolvedColor(),0,x,y,0,1,1,1,GL_RGBA,GL_FLOAT,sizeof(pixel),pixel);
        return make_vec3(pixel);
    }
    void animate(size_t clip,float seconds) override {
        if(!animation)throw std::logic_error("Enable geometry.animation on this map");
        applyPose(*animation,0,clip,seconds);
    }
    void animateTrack(size_t track,size_t clip,float seconds) override {
        const auto &t=animationTracks.at(track);
        if(t.animation)applyPose(*t.animation,t.first,clip,seconds);
    }
    gaze::SkinDispatch skin;
    void poseTrack(size_t track,size_t clip,float seconds,const gaze::PoseControls &ctl,float layer) override {
        const auto &t=animationTracks.at(track);
        if(t.animation)applyPose(*t.animation,t.first,clip,seconds,ctl,layer);
    }
    void applyPose(const gaze::Animation &anim,size_t offset,size_t clip,float seconds,
                   const gaze::PoseControls &ctl={},float layer=0) {
        auto pose=anim.sample(clip,seconds,ctl,layer);
        if(offset+pose.size()>meshes.size())throw std::logic_error("Animated batches removed");
        for(size_t i=0;i<pose.size();i++)
            if(meshes[offset+i].original.size()!=1 ||
               (pose[i].skin && pose[i].skin->size()!=meshes[offset+i].vertexCount) ||
               (!pose[i].vertices.empty() && pose[i].vertices.size()!=meshes[offset+i].vertexCount))
                throw std::logic_error("Animated mesh layout changed");
        for(size_t i=0;i<pose.size();i++) {
            auto &m=meshes[offset+i];
            auto &p=pose[i];
            if(p.skin || !p.vertices.empty()) {
                if(p.skin)skin.run(p,m.vbo,offset+i);
                else glNamedBufferSubData(m.vbo,0,GLsizeiptr(p.vertices.size()*sizeof(Vertex)),p.vertices.data());
                m.center=p.center;
                m.radius=p.radius+(m.mat.heightMap>=0?m.mat.heightScale:0.f);
            }
            m.original.at(0)=p.world;
            if(!synced) {
                auto prior=m.transforms.at(0).prior;
                m.transforms.clear();
                m.bounds.clear();
                m.append(p.world,{1,1,1,0});
                m.transforms.back().prior=(!p.skin && p.vertices.empty())?prior:mat4(0);
            } else {
                gaze::PlacementGroup group;
                for(auto &item:previous)if(item.source==m.source) {
                    group.old.push_back(&item);
                    group.now.push_back(&item);
                }
                group.match();
                group.rebuild(m,false);
                if(p.skin || !p.vertices.empty())for(auto &a:m.transforms)a.prior=mat4(0);
            }
        }
        chartSize=0;
        baked=false;
        dirtyLights=true;
        local.invalidate();
        rayScene.invalidate();
        lastVP=mat4(0);
    }
    void sync(const std::vector<Placement> &placements) override {
        if (synced && previous == placements)
            return;
        dirtyLights=true;
        rayScene.invalidate();
        chartSize=0; // Static charts cannot follow edited placements.
        if(procedural)local.invalidate();
        std::unordered_map<int,gaze::PlacementGroup> groups;
        for(auto &p:previous)groups[p.source].old.push_back(&p);
        for(auto &p:placements) {
            if(procedural && size_t(p.source)>=meshes.size())throw std::out_of_range("Unknown procedural source");
            groups[p.source].now.push_back(&p);
        }
        for(auto &[source,group]:groups)group.match();
        for(size_t i=0;i<meshes.size();++i) {
            auto &m=meshes[i];
            auto &group=groups[procedural?int(i):m.source];
            if(synced && group.old.size()==group.now.size() &&
               std::equal(group.old.begin(),group.old.end(),group.now.begin(),
                          [](auto *a,auto *b){return *a==*b;}))continue;
            if(m.inCapture)local.invalidate();
            group.rebuild(m,procedural);
        }
        previous = placements;
        synced = true;
        baked = false;
        lastVP = mat4(0);
    }
    void present() override {
        glBlitNamedFramebuffer(final.fbo, 0, 0, 0, final.w, final.h, 0, 0, final.w, final.h,
                               GL_COLOR_BUFFER_BIT, GL_NEAREST);
    }
    void save(const std::filesystem::path &path) override {
        std::vector<unsigned char> png(size_t(final.w) * final.h * 4);
        glGetTextureImage(final.color, 0, GL_RGBA, GL_UNSIGNED_BYTE, GLsizei(png.size()), png.data());
        stbi_flip_vertically_on_write(1);
        require(glGetError() == GL_NO_ERROR &&
                    stbi_write_png(path.string().c_str(), final.w, final.h, 4, png.data(), 4 * final.w),
                "Screenshot failed");
    }
};
} // namespace
std::unique_ptr<Renderer> createOpenGL(const Map &map, Settings settings) {
    return std::make_unique<GLRenderer>(map, settings);
}

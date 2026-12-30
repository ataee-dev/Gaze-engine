#include "Tyre.hpp"
#include "Avenue.hpp"
#include <iomanip>
#include <sstream>
#ifndef GAZE_BASELINE
#include "GeometryLOD.hpp"
#include "MeshImport.hpp"
#endif
namespace {
void require(bool ok,const char *label) {if(!ok)throw std::runtime_error(label);}
#ifndef GAZE_BASELINE
void writeFile(fs::path root,const Batch &b,bool prepared) {
    fs::create_directories(root);
    std::ofstream binary(root/"rubber.bin",std::ios::binary);
    for(const auto &v:b.vertices)binary.write(reinterpret_cast<const char*>(&v.p.x),12);
    binary.write(reinterpret_cast<const char*>(b.indices.data()),b.indices.size()*4);
    size_t positions=b.vertices.size()*12,indices=b.indices.size()*4;
    std::ofstream(root/"rubber.gltf")<<R"({"asset":{"version":"2.0"},"buffers":[{"uri":"rubber.bin","byteLength":)"
        <<positions+indices<<R"(}],"bufferViews":[{"buffer":0,"byteLength":)"<<positions
        <<R"(},{"buffer":0,"byteOffset":)"<<positions<<R"(,"byteLength":)"<<indices
        <<R"(}],"accessors":[{"bufferView":0,"componentType":5126,"count":)"<<b.vertices.size()
        <<R"(,"type":"VEC3","min":[-0.41,-0.41,-0.12],"max":[0.41,0.41,0.12]},{"bufferView":1,"componentType":5125,"count":)"
        <<b.indices.size()<<R"(,"type":"SCALAR"}],"meshes":[{"primitives":[{"attributes":{"POSITION":0},"indices":1}]}],"nodes":[{"mesh":0}],"scenes":[{"nodes":[0]}],"scene":0})";
    std::ofstream(root/"rubber.gltf.render.json")<<(prepared?
        R"({"geometry":{"creaseDegrees":51,"uvUnits":0.095,"tangents":true,"optimize":true,"lodLevels":5}})":"{}");
}
#endif
Map displayCase(fs::path root,bool prepared,bool chart) {
    auto m=avenue();
    auto mesh=tyre(240);
#ifdef GAZE_BASELINE
    flat(mesh);
#else
    writeFile(root,mesh,prepared);
    mesh=Map(root/"rubber.gltf").batches.at(0);
    if(prepared) {
        require(!mesh.levels.empty(),"no usable LOD");
        for(const auto &v:mesh.vertices)
            require(std::abs(dot(v.n,vec3(v.tangent)))<.0001f && std::abs(v.tangent.w)==1,"tyre tangent frame");
    }
    if(chart)for(auto &v:mesh.vertices) {
        float u=std::floor(v.uv.x),t=std::floor(v.uv.y);
        bool odd=std::fmod(std::abs(u+t),2.f)>.5f;
        v.color=vec4(odd?vec3(.044f,.225f,.39f):vec3(.88f,.72f,.41f),1);
    }
#endif
    mesh.source=int(m.batches.size());mesh.roughness=.56f;mesh.metallic=0;
    mesh.tint=chart?vec3(1):vec3(.063f,.068f,.072f);
    mesh.transforms.clear();
    auto pose=[](vec3 p,float yaw,float lean) {
        return translate(mat4(1),p)*rotate(mat4(1),yaw,vec3(0,1,0))*rotate(mat4(1),lean,vec3(1,0,0));
    };
    mesh.transforms.push_back(pose({-1.78f,.411f,.38f},.346f,-.223f));
    for(int j=0;j<3;j++)
        mesh.transforms.push_back(pose({-2.37f,.117f+.234f*j,-.084f},.805f*j,1.57079633f));
    for(int i=0;i<16;++i)
        mesh.transforms.push_back(pose({-4.237f,.416f,-2.f-i*2.7f},.25f,-.21f));
    m.batches.emplace_back(std::move(mesh));
    auto &tile=material(m,{.158f,.169f,.176f},.56f);
    for(int i=0;i<8;i++)for(int j=0;j<11;j++)
        box(tile,{-3.95f+i*.476f,-.042f,1.93f-j*.572f},{.473f,.091f,.57f});
    return m;
}
}
int main(int argc,char **argv)try {
    if(argc!=4)return 2;
    fs::path out(argv[1]);
    int w=std::stoi(argv[2]),h=std::stoi(argv[3]);
    fs::create_directories(out);
    Display display;display.start(w,h,true);
    std::ofstream log(out/"geometry.csv");
    log<<"case,vertices,levels,instances,reduced,triangles,saved,wall_ms\n";
    auto capture=[&](std::string mode,bool prepared,bool chart=false) {
        auto m=displayCase(out/"asset",prepared,chart);
        auto r=createOpenGL(m,{false,true,2});
        auto &mesh=m.batches[m.batches.size()-2];
        auto shot=[&](std::string key,vec3 eye,vec3 target,float error) {
            auto c=camera(eye,target,42);
            c.sky.hour=15.3f;c.grade.exposure=-.47f;
#ifndef GAZE_BASELINE
            c.graphics.localReflections=false;c.graphics.antialias=1;
            c.graphics.meshError=error;
#endif
            auto start=std::chrono::steady_clock::now();
            auto s=r->draw(c,w,h,0);glFinish();
            double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
            std::cout<<key<<" "<<ms<<" ms"<<std::endl;
#ifndef GAZE_BASELINE
            log<<key<<','<<mesh.vertices.size()<<','<<mesh.levels.size()<<','<<s.instances<<','<<s.reducedInstances
               <<','<<s.triangles<<','<<s.trianglesSaved<<','<<ms<<std::endl;
            if(key=="street-lod")require(s.reducedInstances && s.trianglesSaved,"projected error selection");
            if(error==0)require(!s.trianglesSaved,"LOD switch");
#endif
            require(glGetError()==GL_NO_ERROR,"mesh GL state");
            r->save(out/(key+".png"));
        };
        shot(mode,{-1.26f,.658f,1.954f},{-1.984f,.387f,.047f},0);
        if(!chart)shot("street-"+mode,{-3.61f,1.57f,4.52f},{-.41f,1.017f,-1.735f},0);
        if(prepared && !chart) {
            shot("street-lod",{-3.61f,1.57f,4.52f},{-.41f,1.017f,-1.735f},3.f);
            if(w==640) {
                fs::create_directories(out/"drive");
                fs::create_directories(out/"full");
                for(int i=0;i<21;i++) {
                    std::ostringstream key;
                    key<<"drive/f"<<std::setw(3)<<std::setfill('0')<<i;
                    float t=smoothstep(0.f,1.f,i/20.f);
                    vec3 p=mix(vec3(-1.26f,.658f,1.954f),vec3(-3.29f,1.802f,10.25f),t);
                    shot(key.str(),p,{-1.98f,.39f,-.29f},2.f);
                    shot("full/"+key.str().substr(6),p,{-1.98f,.39f,-.29f},0);
                }
            }
        }
    };
#ifdef GAZE_BASELINE
    capture("original",false);
#else
    capture("off",false);
    capture("on",true);
    capture("uv",true,true);
#endif
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}

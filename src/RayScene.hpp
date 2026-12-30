#pragma once
#include "Map.hpp"
#include <glad/gl.h>
#include <algorithm>
#include <cmath>

namespace gaze {
// A binary world BVH flattened in preorder. Each node has a skip address,
// so traversal in a fragment shader needs no per-lane stack or depth cap.
// Geometry is read only after an explicit request and a scene edit.
class RayScene {
    struct Node { glm::vec4 low, high; };
    struct Face {
        glm::vec4 origin,u,v,normal0,normal1,normal2;
        glm::vec4 albedo,emission,dielectric;
    };
    static_assert(sizeof(Node)==32 && sizeof(Face)==144);
    GLuint nodes=0,faces=0;
    bool dirty=true,ready=false;
    int nodeCount=0,faceCount=0;
    static void split(std::vector<Node> &tree,std::vector<Face> &tri,int start,int end) {
        using namespace glm;
        vec3 lo(1.e30f),hi(-1.e30f);
        for(int i=start;i<end;i++) {
            vec3 p(tri[i].origin);
            for(auto x:{p,p+vec3(tri[i].u),p+vec3(tri[i].v)}) {
                lo=min(lo,x);
                hi=max(hi,x);
            }
        }
        int id=int(tree.size());
        tree.emplace_back();
        int n=end-start;
        if(n>4) {
            vec3 s=hi-lo;
            int k=s.x>s.y?0:1;
            if(s.z>s[k])k=2;
            auto middle=[&](const Face &f){return 3.f*f.origin[k]+f.u[k]+f.v[k];};
            int mid=start+n/2;
            std::nth_element(tri.begin()+start,tri.begin()+mid,tri.begin()+end,
                [&](const Face &a,const Face &b){return middle(a)<middle(b);});
            split(tree,tri,start,mid);
            split(tree,tri,mid,end);
        }
        vec3 pad=glm::max(vec3(.00001f),max(abs(hi),abs(lo))*2.e-6f);
        // Positive w skips a missed subtree. Negative w references a leaf.
        tree[id]={vec4(lo-pad,n>4?float(tree.size()):-float(start+1)),vec4(hi+pad,float(n))};
    }
    template<class T> void upload(GLuint &buffer,const std::vector<T> &data) {
        if(!buffer)glCreateBuffers(1,&buffer);
        glNamedBufferData(buffer,GLsizeiptr(data.size()*sizeof(T)),data.data(),GL_STATIC_DRAW);
    }
  public:
    RayScene()=default;
    RayScene(const RayScene &)=delete;
    ~RayScene(){glDeleteBuffers(1,&nodes);glDeleteBuffers(1,&faces);}
    void invalidate(){dirty=true;}
    void release(){
        glDeleteBuffers(1,&nodes);glDeleteBuffers(1,&faces);
        nodes=faces=0;dirty=true;ready=false;nodeCount=faceCount=0;
    }
    int triangles()const{return faceCount;}
    void bind(GLuint shader) const {
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER,0,nodes);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER,4,faces);
        glProgramUniform1i(shader,7,nodeCount);
    }
    template<class Mesh> bool prepare(const std::vector<Mesh> &meshes) {
        using namespace glm;
        if(!dirty)return ready;
        release();dirty=false;
        GLint slots=0,bindings=0;
        GLint64 bytes=0;
        glGetIntegerv(GL_MAX_FRAGMENT_SHADER_STORAGE_BLOCKS,&slots);
        glGetIntegerv(GL_MAX_SHADER_STORAGE_BUFFER_BINDINGS,&bindings);
        glGetInteger64v(GL_MAX_SHADER_STORAGE_BLOCK_SIZE,&bytes);
        if(slots<4 || bindings<5 || bytes<=0)return false;
        size_t limit=std::min(size_t(1)<<20,size_t(bytes)/sizeof(Face));
        size_t total=0;
        for(const auto &m:meshes) {
            if(m.transforms.empty())continue;
            const auto &a=m.mat;
            // Do not turn alpha, textured, deformed or layered surfaces into
            // solid grey blockers. The screen path handles the whole view.
            if(m.kind!=0 || a.alphaMode!=AlphaMode::Opaque || a.cutoff>=0 || a.color>=0 ||
               a.normal>=0 || a.emission>=0 || a.mr>=0 || a.occlusion>=0 || a.heightMap>=0 ||
               a.specularMap>=0 || a.specularColorMap>=0 || a.coat>0 || a.subsurface>0 ||
               a.anisotropy>0 || dot(a.sheen,a.sheen)>0 || a.unlit || m.count%3)return false;
            if(size_t(m.count/3)>(limit-total)/m.transforms.size())return false;
            total+=size_t(m.count/3)*m.transforms.size();
        }
        if(!total)return false;
        std::vector<Face> tri;
        tri.reserve(total);
        for(const auto &m:meshes) {
            if(m.transforms.empty() || !m.count)continue;
            GLint64 length=0;
            glGetNamedBufferParameteri64v(m.vbo,GL_BUFFER_SIZE,&length);
            if(length<=0 || length>GLint64(3*limit*sizeof(Vertex)))return false;
            std::vector<Vertex> vertices(size_t(length)/sizeof(Vertex));
            std::vector<uint32_t> indices(m.count);
            glGetNamedBufferSubData(m.vbo,0,length,vertices.data());
            glGetNamedBufferSubData(m.ibo,0,m.count*4,indices.data());
            for(auto &instance:m.transforms) {
                mat3 transform(instance.model);
                if(std::abs(determinant(transform))<1.e-10f)return false;
                mat3 normals=transpose(inverse(transform));
                auto point=[&](const Vertex &v){return vec3(instance.model*vec4(v.p,1));};
                auto normal=[&](const Vertex &v){return vec4(normalize(normals*v.n),0);};
                for(int i=0;i<m.count;i+=3) {
                    auto &a=vertices.at(indices[i]),&b=vertices.at(indices[i+1]),&c=vertices.at(indices[i+2]);
                    vec3 p=point(a),u=point(b)-p,v=point(c)-p;
                    if(dot(cross(u,v),cross(u,v))<1.e-16f)continue;
                    if(a.color!=b.color || a.color!=c.color)return false;
                    auto &mat=m.mat;
                    tri.push_back({vec4(p,0),vec4(u,0),vec4(v,0),normal(a),normal(b),normal(c),
                       vec4(m.tint*vec3(instance.color)*vec3(a.color),mat.metallic),
                       vec4(mat.emissive,clamp(mat.roughness+instance.color.w,.06f,1.f)),
                       vec4(mat.dielectric,mat.faces==Faces::Front?1.f:0.f)});
                }
            }
        }
        if(tri.empty())return false;
        std::vector<Node> tree;
        split(tree,tri,0,int(tri.size()));
        upload(nodes,tree);upload(faces,tri);
        nodeCount=int(tree.size());faceCount=int(tri.size());
        return ready=true;
    }
};
}

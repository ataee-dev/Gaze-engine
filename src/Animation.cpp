#include "Animation.hpp"
#include <algorithm>
#include <cgltf.h>
#include <cmath>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtc/quaternion.hpp>
#include <stdexcept>

namespace gaze {
namespace {
using namespace glm;
void check(bool valid,const char *label) {
    if(!valid)throw std::runtime_error(label);
}
std::vector<float> unpack(const cgltf_accessor *a,cgltf_type type) {
    check(a && a->type==type && a->count && a->count<=SIZE_MAX/16,"Animation accessor shape");
    std::vector<float> values(a->count*cgltf_num_components(a->type));
    check(cgltf_accessor_unpack_floats(a,values.data(),values.size())==values.size(),"Animation accessor data");
    for(float x:values)check(std::isfinite(x),"Non-finite animation data");
    return values;
}
quat rotation(const float *v) {
    quat q(v[3],v[0],v[1],v[2]);
    check(dot(q,q)>1.e-12f,"Invalid animation quaternion");
    return normalize(q);
}
struct Node {
    size_t parent=SIZE_MAX;
    mat4 local{1};
    vec3 translation{0},scale{1};
    quat orientation{1,0,0,0};
    std::vector<float> weights;
    bool matrix=false;
};
struct Track {
    size_t node,width;
    cgltf_animation_path_type path;
    cgltf_interpolation_type interpolation;
    std::vector<float> times,values;

    void apply(Node &out,float t) const {
        auto after=std::upper_bound(times.begin(),times.end(),t);
        size_t a=after==times.begin()?0:size_t(after-times.begin()-1);
        size_t b=after==times.begin() || after==times.end() || interpolation==cgltf_interpolation_type_step?a:a+1;
        float dt=times[b]-times[a],u=dt>0?(t-times[a])/dt:0;
        bool cubic=interpolation==cgltf_interpolation_type_cubic_spline;
        const float *left=values.data()+width*(cubic?3*a+1:a);
        const float *right=values.data()+width*(cubic?3*b+1:b);
        if(path==cgltf_animation_path_type_rotation && !cubic) {
            out.orientation=normalize(slerp(rotation(left),rotation(right),u));
            return;
        }
        float attr[4]{};
        float *result=path==cgltf_animation_path_type_weights?out.weights.data():attr;
        for(size_t j=0;j<width;j++) {
            if(cubic) {
                float v=1-u;
                result[j]=(1+2*u)*v*v*left[j]+u*u*(3-2*u)*right[j]
                         +dt*(u*v*v*left[width+j]-u*u*v*(right-width)[j]);
            } else result[j]=mix(left[j],right[j],u);
            check(std::isfinite(result[j]),"Invalid animation interpolation");
        }
        if(path==cgltf_animation_path_type_rotation)out.orientation=rotation(attr);
        if(path==cgltf_animation_path_type_translation)out.translation=make_vec3(attr);
        if(path==cgltf_animation_path_type_scale)out.scale=make_vec3(attr);
    }
};
struct Delta {vec3 p{0},n{0},t{0};};
struct Influence {size_t joint;float weight;};
struct Box {
    vec3 lo{1e30f},hi{-1e30f};
    void include(vec3 v){lo=min(lo,v);hi=max(hi,v);}
};
struct Binding {
    std::shared_ptr<std::vector<SkinVertex>> gpu;
    std::vector<Box> hulls;
    size_t node;
    std::vector<Vertex> base;
    std::vector<std::vector<Delta>> targets;
    std::vector<size_t> joints;
    std::vector<mat4> inverseBind;
    std::vector<std::vector<Influence>> influences;
    std::vector<uint32_t> faces; // recompute normals if absent at import
};
void readSkin(Binding &b,const cgltf_data &raw,const cgltf_primitive &pr,
              const cgltf_skin &skin,const std::vector<uint32_t> &remap) {
    check(skin.joints_count>0,"Empty skin");
    for(size_t j=0;j<skin.joints_count;j++)b.joints.push_back(skin.joints[j]-raw.nodes);
    b.inverseBind.assign(skin.joints_count,mat4(1));
    if(auto accessor=skin.inverse_bind_matrices) {
        auto values=unpack(accessor,cgltf_type_mat4);
        check(accessor->count>=skin.joints_count,"Missing inverse bind matrices");
        for(size_t j=0;j<skin.joints_count;j++)b.inverseBind[j]=make_mat4(values.data()+16*j);
    }
    b.influences.resize(b.base.size());
    for(size_t a=0;a<pr.attributes_count;a++) {
        const auto &attribute=pr.attributes[a];
        if(attribute.type!=cgltf_attribute_type_joints)continue;
        auto indices=unpack(attribute.data,cgltf_type_vec4);
        auto weights=unpack(cgltf_find_accessor(&pr,cgltf_attribute_type_weights,attribute.index),cgltf_type_vec4);
        for(size_t k=0;k<b.base.size();k++)for(size_t j=0;j<4;j++) {
            size_t index=(remap.empty()?k:remap.at(k))*4+j;
            float id=indices.at(index),weight=weights.at(index);
            check(weight>=0 && id>=0 && id<float(skin.joints_count) && id==std::floor(id),"Bad skin influence");
            if(weight>0)b.influences[k].push_back({size_t(id),weight});
        }
    }
    for(auto &v:b.influences) {
        float total=0;
        for(auto &w:v)total+=w.weight;
        check(total>0 && std::isfinite(total),"Unweighted skin vertex");
        for(auto &w:v)w.weight/=total;
    }
}
// Linear blend skinning is a convex combination. The transformed joint
// hulls bound every vertex without reading the compute buffer back to the CPU.
void prepareSkin(Binding &b) {
    if(b.joints.empty() || !b.targets.empty() || !b.faces.empty() ||
       std::any_of(b.influences.begin(),b.influences.end(),[](auto &w){return w.size()>4;}))return;
    b.gpu=std::make_shared<std::vector<SkinVertex>>(b.base.size());
    b.hulls.resize(b.joints.size());
    for(size_t i=0;i<b.base.size();++i) {
        auto &v=b.gpu->at(i);
        v.position=vec4(b.base[i].p,1);
        v.normal=vec4(b.base[i].n,0);
        v.tangent=b.base[i].tangent;
        int j=0;
        for(auto w:b.influences[i]) {
            b.hulls[w.joint].include(b.base[i].p);
            v.indices[j]=uint32_t(w.joint);
            v.weights[j++]=w.weight;
        }
    }
}
void readTargets(Binding &b,const cgltf_primitive &pr,const std::vector<uint32_t> &remap) {
    for(size_t i=0;i<pr.targets_count;i++) {
        auto &target=pr.targets[i];
        auto &deltas=b.targets.emplace_back(b.base.size());
        for(size_t j=0;j<target.attributes_count;j++) {
            const auto &a=target.attributes[j];
            auto values=unpack(a.data,cgltf_type_vec3);
            for(size_t k=0;k<deltas.size();k++) {
                size_t source=remap.empty()?k:remap.at(k);
                check(source<a.data->count,"Missing morph delta");
                auto v=make_vec3(values.data()+3*source);
                if(a.type==cgltf_attribute_type_position)deltas[k].p=v;
                else if(a.type==cgltf_attribute_type_normal)deltas[k].n=v;
                else if(a.type==cgltf_attribute_type_tangent)deltas[k].t=v;
                else throw std::runtime_error("Unsupported morph attribute");
            }
        }
    }
}
vec3 unit(vec3 v,vec3 fallback) {
    float q=dot(v,v);
    return q>1.e-20f && std::isfinite(q)?v/std::sqrt(q):fallback;
}
AnimatedBatch deform(const Binding &b,const std::vector<mat4> &world,const Node &node,bool gpu) {
    AnimatedBatch out;
    // The global joint palette already contains ancestor transforms. Applying
    // the mesh node again would double-transform skinned assets.
    if(b.joints.empty())out.world=world.at(b.node);
    if(b.base.empty())return out;
    std::vector<mat4> palette;
    for(size_t j=0;j<b.joints.size();j++)palette.push_back(world.at(b.joints[j])*b.inverseBind[j]);
    if(gpu && b.gpu) {
        Box bounds;
        for(size_t i=0;i<palette.size();++i) {
            const auto &box=b.hulls[i];
            if(box.lo.x>box.hi.x)continue;
            for(int k=0;k<8;++k)
                bounds.include(vec3(palette[i]*vec4((k&1)?box.lo.x:box.hi.x,(k&2)?box.lo.y:box.hi.y,
                                                    (k&4)?box.lo.z:box.hi.z,1)));
        }
        out.center=.5f*(bounds.lo+bounds.hi);
        out.radius=.5f*distance(bounds.lo,bounds.hi);
        out.palette=std::move(palette);
        out.skin=b.gpu;
        return out;
    }
    out.vertices=b.base;
    vec3 lo(1.e30f),hi(-1.e30f);
    for(size_t k=0;k<b.base.size();k++) {
        auto &v=out.vertices[k];
        vec3 tangent(v.tangent);
        for(size_t j=0;j<b.targets.size();j++) {
            float weight=node.weights.at(j);
            const auto &d=b.targets[j][k];
            v.p+=weight*d.p;
            v.n+=weight*d.n;
            tangent+=weight*d.t;
        }
        if(!palette.empty()) {
            mat4 skin(0);
            for(auto &w:b.influences[k])skin+=w.weight*palette[w.joint];
            v.p=vec3(skin*vec4(v.p,1));
            mat3 linear(skin);
            float det=determinant(linear);
            if(std::abs(det)>1.e-10f)v.n=transpose(inverse(linear))*v.n;
            tangent=linear*tangent;
            if(det<0)v.tangent.w*=-1;
        }
        check(all(lessThan(abs(v.p),vec3(1.e30f))),"Invalid vertex after animation");
        v.n=b.faces.empty()?unit(v.n,b.base[k].n):vec3(0);
        v.tangent=vec4(tangent,v.tangent.w);
        lo=min(lo,v.p);hi=max(hi,v.p);
    }
    for(size_t k=0;k<b.faces.size();k+=3) {
        auto &a=out.vertices.at(b.faces[k]),&c=out.vertices.at(b.faces[k+1]),&d=out.vertices.at(b.faces[k+2]);
        vec3 normal=cross(c.p-a.p,d.p-a.p);
        a.n+=normal;c.n+=normal;d.n+=normal;
    }
    for(size_t k=0;k<out.vertices.size();k++) {
        auto &v=out.vertices[k];
        v.n=unit(v.n,b.base[k].n);
        if(v.tangent.w!=0) {
            vec3 t(v.tangent);
            auto axis=std::abs(v.n.z)<.9f?vec3(0,0,1):vec3(0,1,0);
            v.tangent=vec4(unit(t-dot(t,v.n)*v.n,normalize(cross(axis,v.n))),v.tangent.w);
        }
    }
    out.center=(lo+hi)*.5f;
    out.radius=distance(lo,hi)*.5f;
    return out;
}
}
struct Animation::Data {
    std::vector<Node> nodes;
    std::vector<size_t> order;
    std::vector<std::vector<Track>> tracks;
    std::vector<Binding> bindings;
};
Animation::Animation(const cgltf_data &raw,const Map &map,const std::vector<AnimationSource> &sources) {
    auto d=std::make_shared<Data>();
    check(map.batches.size()==sources.size(),"Animation binding count");
    for(size_t i=0;i<raw.nodes_count;i++) {
        const auto &src=raw.nodes[i];
        auto &n=d->nodes.emplace_back();
        names.emplace_back(src.name?src.name:("Node "+std::to_string(i)));
        if(src.parent)n.parent=src.parent-raw.nodes;
        else d->order.push_back(i);
        n.matrix=src.has_matrix;
        if(n.matrix)n.local=make_mat4(src.matrix);
        if(src.has_translation)n.translation=make_vec3(src.translation);
        if(src.has_scale)n.scale=make_vec3(src.scale);
        if(src.has_rotation)n.orientation=rotation(src.rotation);
        if(src.mesh && src.mesh->primitives_count) {
            n.weights.resize(src.mesh->primitives[0].targets_count);
            const float *values=src.weights?src.weights:src.mesh->weights;
            if(values) {
                check((src.weights?src.weights_count:src.mesh->weights_count)==n.weights.size(),"Morph weight count");
                std::copy_n(values,n.weights.size(),n.weights.begin());
            }
        }
    }
    for(size_t i=0;i<d->order.size();i++) {
        const auto &src=raw.nodes[d->order[i]];
        for(size_t j=0;j<src.children_count;j++)d->order.push_back(src.children[j]-raw.nodes);
        check(d->order.size()<=raw.nodes_count,"Invalid animation hierarchy");
    }
    check(d->order.size()==raw.nodes_count,"Cyclic animation hierarchy");
    for(size_t i=0;i<raw.animations_count;i++) {
        const auto &src=raw.animations[i];
        auto &tracks=d->tracks.emplace_back();
        auto &clip=clips.emplace_back();
        clip.name=src.name?src.name:std::to_string(i);
        for(size_t c=0;c<src.channels_count;c++) {
            auto &channel=src.channels[c];
            check(channel.target_node && channel.sampler,"Missing animation channel");
            auto &sampler=*channel.sampler;
            auto &tr=tracks.emplace_back();
            tr.node=channel.target_node-raw.nodes;
            tr.path=channel.target_path;
            tr.interpolation=sampler.interpolation;
            const auto &node=d->nodes.at(tr.node);
            bool weights=tr.path==cgltf_animation_path_type_weights,rot=tr.path==cgltf_animation_path_type_rotation;
            check((weights || !node.matrix) && (rot || weights || tr.path==cgltf_animation_path_type_translation ||
                  tr.path==cgltf_animation_path_type_scale),"Invalid animation target");
            tr.width=weights?node.weights.size():rot?4:3;
            tr.times=unpack(sampler.input,cgltf_type_scalar);
            tr.values=unpack(sampler.output,weights?cgltf_type_scalar:rot?cgltf_type_vec4:cgltf_type_vec3);
            size_t frames=tr.times.size()*(tr.interpolation==cgltf_interpolation_type_cubic_spline?3:1);
            check(tr.width && tr.values.size()/tr.width==frames && tr.values.size()%tr.width==0,"Animation key shape");
            float previous=-1;
            for(float t:tr.times) {
                check(t>=0 && t>previous,"Animation keys must strictly increase");
                previous=t;
            }
            clip.duration=std::max(clip.duration,previous);
        }
    }
    if(clips.empty()) {
        clips.push_back({"Rest",0});
        d->tracks.emplace_back();
    }
    for(size_t i=0;i<sources.size();i++) {
        const auto &s=sources[i];
        const auto &node=raw.nodes[s.node];
        const auto &pr=node.mesh->primitives[s.primitive];
        auto &b=d->bindings.emplace_back();
        b.node=s.node;
        if(node.skin || pr.targets_count) {
            b.base=map.batches[i].vertices;
            if(!cgltf_find_accessor(&pr,cgltf_attribute_type_normal,0))b.faces=map.batches[i].indices;
            if(node.skin)readSkin(b,raw,pr,*node.skin,s.remap);
            readTargets(b,pr,s.remap);
            prepareSkin(b);
        }
    }
    data=d;
}
int Animation::parent(int node) const {
    size_t p=data->nodes.at(node).parent;
    return p==SIZE_MAX?-1:int(p);
}
size_t Animation::morphCount() const {
    size_t n=0;
    for(const auto &node:data->nodes)n=std::max(n,node.weights.size());
    return n;
}
std::vector<AnimatedBatch> Animation::sample(size_t clip,float seconds,const PoseControls &ctl,
                                             float layerSeconds,std::vector<mat4> *skeleton) const {
    check(std::isfinite(seconds) && std::isfinite(layerSeconds),"Animation time");
    auto nodes=data->nodes;
    for(auto &track:data->tracks.at(clip))track.apply(nodes[track.node],seconds);
    if(ctl.layer>=0 && ctl.blend>0) {
        auto other=data->nodes;
        for(auto &track:data->tracks.at(ctl.layer))track.apply(other[track.node],layerSeconds);
        std::vector<bool> mask(nodes.size());
        for(auto i:data->order) {
            auto &a=nodes[i],&b=other[i];
            mask[i]=ctl.mask<0 || int(i)==ctl.mask || (a.parent!=SIZE_MAX && mask[a.parent]);
            if(!mask[i])continue;
            a.orientation=normalize(slerp(a.orientation,b.orientation,ctl.blend));
            a.translation=mix(a.translation,b.translation,ctl.blend);
            a.scale=mix(a.scale,b.scale,ctl.blend);
            for(size_t j=0;j<a.weights.size();++j)a.weights[j]=mix(a.weights[j],b.weights[j],ctl.blend);
        }
    }
    if(ctl.fk>=0)nodes.at(ctl.fk).orientation*=quat(radians(ctl.euler));
    if(ctl.root>=0)nodes.at(ctl.root).translation+=ctl.offset;
    if(ctl.morph>=0)for(auto &n:nodes)if(size_t(ctl.morph)<n.weights.size())n.weights[ctl.morph]=ctl.weight;
    std::vector<mat4> world(nodes.size());
    auto update=[&] {
        for(auto i:data->order) {
            auto &n=nodes[i];
            mat4 local=n.matrix?n.local:translate(mat4(1),n.translation)*mat4_cast(n.orientation)*scale(mat4(1),n.scale);
            world[i]=n.parent==SIZE_MAX?local:world[n.parent]*local;
        }
    };
    update();
    auto position=[&](int i){return vec3(world.at(i)[3]);};
    auto aim=[&](int joint,vec3 from,vec3 to,float weight) {
        auto &n=nodes[joint];
        check(!n.matrix,"IK requires TRS joints");
        mat3 basis=n.parent==SIZE_MAX?mat3(1):mat3(world[n.parent]);
        check(std::abs(determinant(basis))>1.e-10f,"Singular IK chain");
        from=unit(inverse(basis)*from,vec3(0,1,0));
        to=unit(inverse(basis)*to,from);
        quat delta(from,to);
        n.orientation=normalize(slerp(n.orientation,delta*n.orientation,weight));
        update();
    };
    for(const auto &ik:ctl.ik) {
        if(ik.tip<0 || ik.weight<=0)continue;
        int mid=parent(ik.tip),base=mid<0?-1:parent(mid);
        check(base>=0,"IK needs two parent bones");
        auto a=position(base),b=position(mid),c=position(ik.tip);
        float l=distance(a,b),r=distance(b,c);
        if(std::min(l,r)<1e-5f)continue;
        float d=std::clamp(distance(ik.target,a),std::abs(l-r)+1e-6f,l+r-1e-6f);
        vec3 axis=unit(ik.target-a,unit(c-a,vec3(0,-1,0)));
        vec3 pole=ik.pole-a;
        vec3 side=unit(pole-axis*dot(pole,axis),normalize(cross(axis,std::abs(axis.x)<.8f?vec3(1,0,0):vec3(0,1,0))));
        float x=(l*l-r*r+d*d)/(2*d);
        aim(base,b-a,axis*x+side*std::sqrt(std::max(0.f,l*l-x*x)),ik.weight);
        aim(mid,position(ik.tip)-position(mid),a+axis*d-position(mid),ik.weight);
        if(ik.level) {
            auto &foot=nodes[ik.tip];
            mat3 basis(world[mid]);
            for(int i=0;i<3;i++)basis[i]=unit(basis[i],mat3(1)[i]);
            auto target=inverse(normalize(quat_cast(basis)));
            foot.orientation=normalize(slerp(foot.orientation,target,ik.weight));
            update();
        }
    }
    std::vector<AnimatedBatch> pose;
    pose.reserve(data->bindings.size());
    for(auto &binding:data->bindings)pose.push_back(deform(binding,world,nodes[binding.node],ctl.gpu));
    if(skeleton)*skeleton=std::move(world);
    return pose;
}
}

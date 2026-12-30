#pragma once
#include "Map.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>

namespace gaze {
// Texture storage and geometry are immutable during parameter editing.
// The glTF material index is shared by every primitive referencing it.
struct MaterialEdit {
    int id=-1;
    glm::vec3 base{1}, sheen{0}, extinction{0};
    float roughness=1, metallic=0, ior=1.5f, normalScale=1, occlusion=1;
    float coat=0, coatRoughness=0, anisotropy=0, rotation=0, sheenRoughness=0;
    float subsurface=0, radius=0, thickness=0, alpha=1, cutoff=.5f;
    AlphaMode mode=AlphaMode::Opaque;
    bool unlit=false;
    float transmission=0;
    bool operator==(const MaterialEdit &) const=default;
    static MaterialEdit from(const Batch &b) {
        return {b.materialId,b.tint,b.sheen,b.extinction,b.roughness,b.metallic,b.ior,b.normalScale,b.strength,
                b.coat,b.coatRoughness,b.anisotropy,b.rotation,b.sheenRoughness,b.subsurface,b.diffusionRadius,
                b.thickness,b.alpha,b.cutoff>=0?b.cutoff:.5f,b.alphaMode,b.unlit,b.transmission};
    }
    void apply(Material &m,glm::vec3 &tint) const {
        tint=base;
        m.roughness=roughness;m.metallic=metallic;m.ior=ior;
        float f=(ior-1)/(ior+1);
        m.dielectric=m.specularFactor*(f*f);
        m.normalScale=normalScale;m.strength=occlusion;
        m.coat=coat;m.coatRoughness=coatRoughness;
        m.anisotropy=anisotropy;m.rotation=rotation;
        m.sheen=sheen;m.sheenRoughness=sheenRoughness;
        m.subsurface=subsurface;m.diffusionRadius=radius;
        m.thickness=thickness;m.extinction=extinction;
        m.alpha=alpha;m.alphaMode=mode;m.cutoff=mode==AlphaMode::Mask?cutoff:-1.f;
        m.unlit=unlit;m.transmission=transmission;
    }
    static void validate(const std::vector<MaterialEdit> &items) {
        std::unordered_set<int> ids;
        for(auto &e:items) {
            if(e.id<0 || !ids.insert(e.id).second || int(e.mode)<0 || int(e.mode)>2 ||
               !(e.ior==0 || (e.ior>=1 && std::isfinite(e.ior))) ||
               !std::isfinite(e.rotation) || !std::isfinite(e.normalScale))
                throw std::invalid_argument("Invalid material ID, mode or optical constant");
            for(float value:{e.base.r,e.base.g,e.base.b,e.sheen.r,e.sheen.g,e.sheen.b,
                             e.roughness,e.metallic,e.occlusion,e.coat,e.coatRoughness,
                             e.anisotropy,e.sheenRoughness,e.subsurface,e.alpha,e.transmission})
                if(!(value>=0 && value<=1))throw std::invalid_argument("Material weight outside [0,1]");
            for(float value:{e.cutoff,e.thickness,e.radius,e.extinction.r,e.extinction.g,e.extinction.b})
                if(!std::isfinite(value) || value<0)throw std::invalid_argument("Invalid material parameter");
        }
    }
};

class MaterialRegistry {
    struct Entry {
        MaterialEdit imported;
        std::vector<size_t> meshes;
    };
    std::unordered_map<int,Entry> entries;
    std::vector<MaterialEdit> active;
  public:
    void add(const Batch &b,size_t index) {
        if(b.materialId<0)return;
        auto &item=entries[b.materialId];
        if(item.meshes.empty())item.imported=MaterialEdit::from(b);
        item.meshes.push_back(index);
    }
    template<class Assign>
    bool replace(const std::vector<MaterialEdit> &next,Assign assign) {
        if(active==next)return false;
        MaterialEdit::validate(next);
        for(auto &e:next)if(!entries.contains(e.id))
            throw std::invalid_argument("Project refers to missing material "+std::to_string(e.id));
        for(auto &e:active) {
            auto &item=entries.at(e.id);
            for(auto index:item.meshes)assign(index,item.imported);
        }
        for(auto &e:next)
            for(auto index:entries.at(e.id).meshes)assign(index,e);
        active=next;
        return true;
    }
};
}

#pragma once

// Deterministic authored-asset placements for a formal exploration island.
// This is a CPU-only plan: each placement expands into every PTOWN mesh part
// in source order when a renderer loads it. Collision boxes belong to the
// first part only; resource previews remain separate from static objects.
#include "pirate_exploration_island.h"
#include "rendering/mesh/pirate_render_mesh_collision_cpu.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace PirateExplorationContent
{
namespace E = PirateExploration;

struct ColliderBox
{
    std::array<float, 3> center{};
    std::array<float, 3> half{};
    bool blocksActors = true;
    bool blocksShots = true;
    bool trigger = false;
};

struct Placement
{
    std::string assetKey;
    std::filesystem::path sourcePath;
    std::array<float, 3> position{};
    float yaw = 0.0f;
    float scale = 1.0f;
    int resourceIndex = -1;
    std::vector<ColliderBox> firstPartColliders;
};

// The original unprepared LoadAuthoredMeshes route has no collision or
// terrain-support arrays. This placement recipe replaces only its first
// part's boxes; all later parts and every authored part's terrain are empty.
// Both backends consume this same recipe, not bounds guessed from PTOWN.
inline PirateRender::RenderMeshCollisionSourceCpu PartCollisionOriginalCpu(
    const Placement& placement, std::size_t partOrdinal)
{
    PirateRender::RenderMeshCollisionSourceCpu source;
    if (partOrdinal == 0)
    {
        if (placement.firstPartColliders.size() > 16)
            throw std::runtime_error("Exploration placement collision exceeds its original bound.");
        source.boxes.reserve(placement.firstPartColliders.size());
        for (const auto& box : placement.firstPartColliders)
            source.boxes.push_back({box.center, box.half,
                box.blocksActors, box.blocksShots, box.trigger});
    }
    source.captured = true;
    source.contentHash = PirateRender::RenderMeshCollisionContentHashCpu(source);
    if (!PirateRender::ValidRenderMeshCollisionSourceCpu(source))
        throw std::runtime_error("Exploration placement collision is invalid.");
    return source;
}

struct Plan
{
    std::vector<Placement> placements;
    int generatedModuleCount = 0;
    int rejectedModuleSlotCount = 0;
};

inline std::filesystem::path AssetPath(const std::string& key)
{
    return std::filesystem::path(
        key.rfind("flower_", 0) == 0 || key.rfind("herb_", 0) == 0
            ? "island_plants" : "island_props") / (key + ".ptown");
}

inline Plan BuildPlan(const E::Island& layout, E::Point islandWorldXZ)
{
    Plan plan;
    const auto variant=[&](const char* family,uint32_t count,uint32_t channel,uint32_t member=0)
    { return std::string(family)+"_"+std::to_string((E::Mix(layout.seed^channel)%count+member)%count); };
    const auto asset=[&](const std::string& key,E::Point p,const std::vector<ColliderBox>& colliders=std::vector<ColliderBox>{},float yaw=0.f,int resourceIndex=-1,float scale=1.f)
    {
        Placement placement;
        placement.assetKey=key;
        placement.sourcePath=AssetPath(key);
        placement.position={islandWorldXZ.x+p.x,E::Height(layout,p),islandWorldXZ.z+p.z};
        placement.yaw=yaw;
        placement.scale=scale;
        placement.resourceIndex=resourceIndex;
        placement.firstPartColliders=colliders;
        plan.placements.push_back(std::move(placement));
    };
    const auto collision=[&](E::Point center,E::Point local,float halfY,std::array<float,3> half,float above=0.f)
    {
        // Retain the preceding candidate's per-foot ground heights and actor /
        // shot collision footprint; asset detail does not narrow a route.
        return ColliderBox{{local.x-center.x,E::Height(layout,local)-E::Height(layout,center)+above+halfY,local.z-center.z},half,true,true,false};
    };
    // New solid dressing must fit wholly outside routes and semantic clearances.
    const auto findDressing=[&](E::Point preferred,float radius,uint32_t channel,E::Point& result)
    {
        for(uint32_t attempt=0;attempt<128;++attempt)
        {
            const float angle=E::Random(layout.seed,channel+attempt*2)*E::kPi*2;
            const float distance=8.f+E::Random(layout.seed,channel+attempt*2+1)*15.f;
            E::Point p{preferred.x+std::cos(angle)*distance,preferred.z+std::sin(angle)*distance};
            if(std::hypot(p.x,p.z)+radius>E::Coast(layout,std::atan2(p.z,p.x))*.75f ||
                E::RouteKeepout(layout,p,radius+.8f))continue;
            result=p;return true;
        }
        return false; // Optional dressing only; never discard required route/sites.
    };
    for(const auto& slot:layout.slots)
    {
        if(slot.kind==E::SlotKind::Cover)
            asset(variant("cover",3,0x701000u+slot.localId),slot.position,
                {collision(slot.position,slot.position,1.2f,{1.2f,1.2f,1.2f})});
        else if(slot.kind==E::SlotKind::PlantPatch)
        {
            const bool flowers=slot.localId==7;
            std::array<E::Point,7> placed{};
            std::size_t placedCount=0;
            for(uint32_t n=0;n<7;++n)
            {
                const float a=E::Random(layout.seed,slot.localId*1024+n)*E::kPi*2;
                const float r=.5f+E::Random(layout.seed,slot.localId*2048+n)*1.1f;
                E::Point p{slot.position.x+std::cos(a)*r,slot.position.z+std::sin(a)*r};
                if(flowers)
                {
                    // Fill an irregular oval instead of a repeated ring. Keep
                    // the original patch envelope and deterministic save layout.
                    bool found=false;
                    for(uint32_t attempt=0;attempt<32;++attempt)
                    {
                        const uint32_t channel=0x70a000u+slot.localId*1024+n*64+attempt*2;
                        const float angle=E::Random(layout.seed,channel)*E::kPi*2.f;
                        const float radius=1.5f*std::sqrt(E::Random(layout.seed,channel+1));
                        p={slot.position.x+std::cos(angle)*radius,slot.position.z+std::sin(angle)*radius*.78f};
                        bool crowded=false;
                        for(std::size_t previous=0;previous<placedCount;++previous)
                            crowded=crowded || std::hypot(p.x-placed[previous].x,p.z-placed[previous].z)<.42f;
                        if(!crowded){found=true;break;}
                    }
                    if(!found)continue; // Optional flowers never force overlap.
                    placed[placedCount++]=p;
                }
                const float size=E::Random(layout.seed,0x70b000u+slot.localId*16+n);
                const float scale=flowers?.78f+size*.16f:.94f+size*.06f;
                const uint32_t member=flowers?E::Mix(layout.seed^0x70c000u^(slot.localId*16+n))%3:n;
                asset(variant(flowers?"flower":"herb",3,0x702000u+slot.localId,member),p,{},
                    E::Random(layout.seed,0x709000u+slot.localId*16+n)*E::kPi*2.f,
                    slot.localId==8?0:-1,scale);
            }
        }
        else if(slot.kind==E::SlotKind::Landing)
            for(uint32_t n=0;n<2;++n)
                asset(variant("beach",3,0x703000u+slot.localId,n),
                    {slot.position.x+(n?2.f:-2.f),slot.position.z});
    }
    const E::Point landmark=E::FindSlot(layout,5)->position;
    E::Point dressing{};
    if(findDressing(landmark,4.8f,0x601000u,dressing))
    {
        std::vector<ColliderBox> colliders;
        if(layout.theme==E::Template::CrescentB)
        {
            for(int n=-2;n<=2;++n)
            {
                colliders.push_back(collision(dressing,{dressing.x-1.5f,dressing.z+n*.9f},.8f,{.15f,.8f,.12f}));
                colliders.push_back(collision(dressing,{dressing.x+1.5f,dressing.z+n*.9f},.6f,{.15f,.6f,.12f}));
            }
            colliders.push_back(collision(dressing,dressing,3.8f,{.17f,3.8f,.17f}));
            asset(variant("wreck",2,0x704000u),dressing,colliders);
        }
        else if(layout.theme==E::Template::RidgeC)
        {
            colliders.push_back(collision(dressing,dressing,.6f,{1.5f,.6f,1.5f}));
            colliders.push_back(collision(dressing,dressing,1.6f,{1.05f,1.6f,1.05f},1.2f));
            asset(variant("beacon",2,0x705000u),dressing,colliders);
        }
        else
        {
            colliders.push_back(collision(dressing,{dressing.x-1.2f,dressing.z},2.8f,{.8f,2.8f,1.1f}));
            colliders.push_back(collision(dressing,{dressing.x+1.2f,dressing.z},1.9f,{.7f,1.9f,.9f}));
            asset(variant("twinrock",2,0x706000u),dressing,colliders);
        }
    }
    else ++plan.rejectedModuleSlotCount;
    E::Point camp{};
    if(findDressing(E::FindSlot(layout,4)->position,4.f,0x602000u,camp) &&
        std::hypot(camp.x-dressing.x,camp.z-dressing.z)>10.f)
    {
        std::vector<ColliderBox> colliders;
        for(float x:{-1.7f,1.7f})for(float z:{-1.3f,1.3f})
            colliders.push_back(collision(camp,{camp.x+x,camp.z+z},1.15f,{.10f,1.15f,.10f}));
        asset(variant("camp",2,0x707000u),camp,colliders);
        const E::Point crate{camp.x+2.6f,camp.z};
        asset(variant("crate",3,0x708000u),crate,{collision(crate,crate,.45f,{.5f,.45f,.5f})});
    }
    else ++plan.rejectedModuleSlotCount;
    plan.generatedModuleCount=static_cast<int>(layout.slots.size());
    return plan;
}
} // namespace PirateExplorationContent

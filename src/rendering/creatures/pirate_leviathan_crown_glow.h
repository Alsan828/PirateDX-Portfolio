#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <utility>

// Included after the committed Leviathan model and beam state. The immutable
// crown surface uses the existing unlit/additive material, not a new shader.
namespace PirateColossusTest::Control { inline bool Modal(); }
namespace PirateColossusTest::CrownGlow
{
inline RenderMesh mesh;
inline bool ready=false;

inline float Unit(float value){return std::clamp(value,0.0f,1.0f);}
inline float Ease(float value){value=Unit(value);return value*value*(3-2*value);}
inline bool Active()
{
    if(!OwnsPlayer()||inspectSeabed||Control::Modal()||!g_renderer.hwnd||
        GetForegroundWindow()!=g_renderer.hwnd||!std::isfinite(Beam::elapsed)||
        !std::isfinite(Beam::charge))return false;
    if(Beam::phase==Beam::Phase::Charging)return true;
    return Beam::phase==Beam::Phase::Firing&&std::isfinite(Beam::shotChargeProgress)&&
        std::isfinite(Beam::fireStep);
}
inline float Progress()
{
    if(!Active())return 0;
    return Beam::phase==Beam::Phase::Charging?Unit(Beam::elapsed/Beam::ChargeDuration):
        Unit(Beam::shotChargeProgress);
}
inline float Energy()
{
    // Shared by the surface and the real point-light publisher. No mesh-ready
    // dependency: light collection can happen before the surface draw call.
    if(!Active())return 0;
    const float progress=Progress();
    float power=.05f+.95f*Ease(progress);
    if(Beam::phase==Beam::Phase::Firing)
    {
        const float fire=Beam::FiringEnvelope();
        if(!std::isfinite(fire))return 0;
        power*=fire;
    }
    return Unit(power);
}

inline bool TryLocalLight(PirateRender::OriginalLocalLightValuesCpu& values)
{
    values={};
    if(!Model::ready||!std::isfinite(Model::length)||Model::length<=0)return false;
    const float energy=Energy();
    if(energy<=.002f)return false;
    const auto& world=Model::world[static_cast<std::size_t>(Model::Part::Head)];
    for(const auto& row:world.m)for(float value:row)if(!std::isfinite(value))return false;
    // Centre of the authored crown, transformed by the same committed head
    // matrix as its emitting surface. No independent animation or light clock.
    const auto position=Model::Transform({0,.13449f,.051376f},world);
    if(!Model::Finite(position))return false;
    const float radius=std::clamp(Model::length*.35f,30.0f,55.0f);
    values.positionRadius={position.x,position.y,position.z,radius};
    values.colorIntensity={1.0f,.82f,.45f,1.7f*energy};
    // y=0 avoids the lantern's scene-wide night fill. Retain the original
    // puddle input so switching this local slot cannot change wet materials.
    values.params={1,0,0,Clamp01(g_game.surfacePuddleAmount)};
    return true;
}

inline bool Gold(const PirateLeviathanBaseModel::PackedVertex& vertex)
{
    constexpr float epsilon=.0001f;
    const auto color=[&](float r,float g,float b)
    {
        return std::abs(vertex.r-r)<epsilon&&std::abs(vertex.g-g)<epsilon&&
            std::abs(vertex.b-b)<epsilon;
    };
    return color(.650f,.565f,.365f)||color(.430f,.370f,.235f);
}

inline bool Selected(std::size_t vertex,
    const PirateLeviathanBaseModel::PackedVertex& source)
{
    // Exact V13 components: the longer skull adds 156 vertices before the
    // crown; the new left brow adds 58 more before the right crown group.
    // These two gold-only runs still contain all seven prongs and eight
    // lattice bars (614 vertices, 1168 triangles), with no mixed-color faces.
    constexpr std::size_t firstBegin=1046,firstEnd=1381;
    constexpr std::size_t secondBegin=1904,secondEnd=2181;
    static_assert(firstEnd-firstBegin+1+secondEnd-secondBegin+1==614);
    return ((vertex>=firstBegin&&vertex<=firstEnd)||
        (vertex>=secondBegin&&vertex<=secondEnd))&&Gold(source);
}

inline CpuMesh Surface()
{
    const auto& source=PirateLeviathanBaseModel::kHeadVertices;
    const auto& indices=PirateLeviathanBaseModel::kHeadIndices;
    constexpr auto count=std::size(PirateLeviathanBaseModel::kHeadVertices);
    static_assert(count<std::numeric_limits<std::uint16_t>::max());
    CpuMesh result;result.vertices.reserve(614);result.indices.reserve(1168*3);
    std::array<std::uint16_t,count> remap;
    remap.fill(std::numeric_limits<std::uint16_t>::max());
    for(std::size_t triangle=0;triangle+2<std::size(indices);triangle+=3)
    {
        const std::array<std::uint16_t,3> face{{indices[triangle],indices[triangle+1],indices[triangle+2]}};
        bool selected=true;
        for(const auto index:face)
            if(index>=count||!Selected(index,source[index])){selected=false;break;}
        if(!selected)continue;
        for(const auto index:face)
        {
            if(remap[index]==std::numeric_limits<std::uint16_t>::max())
            {
                remap[index]=static_cast<std::uint16_t>(result.vertices.size());
                const auto& vertex=source[index];
                // Exact original part-local positions and original winding.
                // LESS_EQUAL transparent depth permits this coplanar glow;
                // no enlargement separates the glowing surfaces from the body.
                result.vertices.push_back({{vertex.x,vertex.y,vertex.z},
                    {1,.86f,.48f,1},{0,0},{8,0}});
            }
            result.indices.push_back(remap[index]);
        }
    }
    return result;
}

inline void Initialize()
{
    if(ready)return;
    static_assert(PirateLeviathanBaseModel::kModelRevision==13,
        "Review crown component boundaries for the new model.");
    static_assert(std::size(PirateLeviathanBaseModel::kHeadVertices)==2704);
    mesh=CreateRenderMesh(Surface());
    ready=mesh.vertexBuffer&&mesh.indexBuffer&&mesh.indexCount>0;
}

inline void Clear(){ready=false;mesh={};}

inline void AddObjects()
{
    if(!ready||!Model::ready||!std::isfinite(Model::length)||Model::length<=0)return;
    const float opacity=.5f*Energy();
    if(opacity<=.002f)return;
    const auto& world=Model::world[static_cast<std::size_t>(Model::Part::Head)];
    for(const auto& row:world.m)for(float value:row)if(!std::isfinite(value))return;
    Object object;object.mesh=mesh;object.worldOverride=world;object.useWorldOverride=true;
    // World overrides and frustum bounds have independent scale consumers.
    object.scale={Model::length,Model::length,Model::length};
    object.position={world._41,world._42,world._43};
    object.graphicsGroup=PirateGraphics::RenderGroup::Actors;
    object.effectOpacity=opacity;object.alphaBlended=true;object.additiveBlended=true;
    object.renderAfterWeather=true;object.excludeFromWaterReflection=true;
    object.directionalShadowDisabled=true;
    g_dynamicObjects.push_back(std::move(object));
    // One bounded crown object. Cancellation/focus loss already cancel
    // Beam state; Idle/Recovery/untransform emit nothing. No clock advances,
    // light publication, trace, impact, or per-frame vertex upload occurs here.
}
} // namespace PirateColossusTest::CrownGlow

#pragma once
#include "pirate_town_shadow_xy_bounds_cpu.h"

// Live Object adapter; scope/toggles/counters and original sphere stay DX11-owned.
namespace TownShadowXYBounds
{
using Projection=TownShadowXYBoundsCpu::Projection;
using Kind=TownShadowXYBoundsCpu::Kind;
using Result=TownShadowXYBoundsCpu::Result;
inline bool Scope()
{
    return g_townGameplayTestActive && g_game.worldSeed == 0x47574B40u &&
        TownQualityAppliesToCurrentGoldenwake() && !g_game.pauseMenuOpen &&
        !g_townVisualLab.enabled && !g_townWorldLightLab.enabled && !g_goldenwakeWalkLab.enabled;
}
inline bool Finite(const XMFLOAT3& p) { return TownShadowXYBoundsCpu::Finite(p); }
inline bool Prepare(Projection& projection)
{
    XMFLOAT4X4 m{}; XMStoreFloat4x4(&m,g_renderLightViewProjection);
    return TownShadowXYBoundsCpu::Prepare(projection,m,ShadowCSM::kSize);
}
inline Result Classify(const Object& object,const Projection& projection)
{
    const auto& source=object.mesh.authoredSurface;
    TownShadowXYBoundsCpu::Material material;
    if(source)material={true,source->townBuilding,source->townStaticZeroFlags,source->physicalLighting,
        source->surface.w,source->baseAlpha,source->emission.w,source->thinGlass,source->shipBreachCutout,
        source->shipTimberWeathering,source->shipRopeWeathering};
    const TownShadowXYBoundsCpu::ObjectFlags flags{object.collisionOnly,object.useWorldOverride,
        object.windResponsive,object.foliageSurface,object.firstPersonViewmodel,object.renderAfterWeather,
        object.stylizedEffectKind,object.sailOpen,object.effectOpacity,object.alphaBlended,object.additiveBlended,
        object.softWaterParticle,object.waterSpray,object.explosionTransparent};
    if(!TownShadowXYBoundsCpu::Eligible(material,flags))return {Kind::Ineligible,0};
    XMFLOAT3 center{};float radius=0;
    if(!Finite(object.position) || !Finite(object.rotation) || !Finite(object.scale) ||
        !Finite(object.mesh.localBoundsCenter) || !std::isfinite(object.mesh.localBoundsRadius) ||
        object.mesh.localBoundsRadius<0 || !ObjectWorldBoundsSphere(object,center,radius) ||
        !Finite(center) || !std::isfinite(radius) || radius<0)return {Kind::Invalid,0};
    return TownShadowXYBoundsCpu::ClassifySphere(center,radius,true,projection);
}
}

#pragma once

#include "rendering/scene/pirate_render_worldmap_weapon_lightning_cpu.h"

// Weapon-only discharge geometry. Weather lightning and electrical explosions
// retain their own paths. Shared CPU kernels do not advance any gameplay state.
constexpr size_t kWeaponArcRibbonCapacity = PirateRender::kWeaponArcRibbonCapacityCpu;
constexpr size_t kImpactArcRibbonCapacity = PirateRender::kImpactArcRibbonCapacityCpu;
static_assert(kPi==PirateRender::kWeaponArcPiCpu);
RenderMesh g_weaponArcMesh;
RenderMesh g_impactArcMesh;

float WeaponArcRandom(uint32_t seed,uint32_t index)
{
    return PirateRender::WeaponArcRandomCpu(seed,index);
}
float WeaponArcPulse(float age)
{
    return PirateRender::WeaponArcPulseCpu(age);
}
void AppendWeaponArcRibbon(CpuMesh& mesh,const XMFLOAT3& a,const XMFLOAT3& b,
    float width,const XMFLOAT3& color,float strength,size_t capacity)
{
    PirateRender::AppendWeaponArcRibbonCpu(mesh,g_game.camera.position,a,b,width,color,strength,capacity);
}
// The separate electrical-explosion renderer still calls this original
// signature; it is not included in the weapon/impact source captured below.
void AppendWeaponArc(CpuMesh& mesh,const XMFLOAT3& root,const XMFLOAT3& tip,
    uint32_t seed,float strength,float width,size_t capacity)
{
    PirateRender::AppendWeaponArcCpu(mesh,g_game.camera.position,root,tip,seed,strength,width,capacity);
}

template<class Mesh>
PirateRender::WeaponLightningOriginalsCpu<Mesh> BuildWeaponLightningOriginalsCpu()
{
    PirateRender::WeaponLightningOriginalsCpu<Mesh> original;
    original.cameraPosition=g_game.camera.position;
    original.weaponFirstPerson=g_game.playerRenderedBladeFirstPerson;
    original.weaponEligible=g_game.playerLightningEnchantTimer>0.0f && !PlayerFireEnchantActive() &&
        IsPlayerHoldingMeleeWeapon() && g_game.playerRenderedBladeValid;
    if(original.weaponEligible)
        PirateRender::BuildWeaponArcCoronaCpu(original.weapon,original.light,g_game.timeSeconds,
            original.cameraPosition,g_game.playerRenderedBladeRoot,g_game.bladeFireVisualTips[0]);
    original.effectSourceCount=g_game.effects.size();
    for(const HitEffect& effect:g_game.effects) {
        if(effect.style!=HitEffectStyle::LightningHit)continue;
        ++original.lightningEffectCount;
        // The same source traversal and ship transform provider serve both
        // backends. No hit/gameplay event, trail or rendered-blade flag is set.
        PirateRender::AppendWeaponImpactArcCpu(original.impacts,effect.age,effect.position,
            effect.scale,effect.shipLocal,ShipRight(effect.yaw),ShipForward(effect.yaw),
            original.cameraPosition,[](){return ShipVisualWorldMatrix(g_game.shipPosition,g_game.shipYaw);});
    }
    // The shared SubmitWeaponArcMesh source emits no Object for an empty mesh.
    if(!original.weapon.vertices.empty())original.weaponObject79s=PirateRender::CaptureOriginalWeaponArcObjectCpu79r(original.weaponFirstPerson);
    if(!original.impacts.vertices.empty())original.impactObject79s=PirateRender::CaptureOriginalWeaponArcObjectCpu79r(false);
    return original;
}

void SubmitWeaponArcMesh(CpuMesh& cpu, RenderMesh& gpu, size_t capacity, bool firstPerson)
{
    if (cpu.vertices.empty()) return;
    if (!gpu.vertexBuffer)
    {
        CpuMesh initial;
        for (size_t i = 0; i < capacity; ++i)
            AddLightningRibbonSegment(initial, {0, 0}, {0, 1}, 0.001f, Color(1, 1, 1), 0.0f);
        gpu = CreateDynamicRenderMesh(initial);
    }
    // Every ribbon has the same index topology; draw only the written prefix.
    UpdateDynamicRenderMeshVertices(gpu, cpu);
    gpu.indexCount = static_cast<UINT>(cpu.indices.size());
    Object object;
    object.mesh = gpu;
    object=PirateRender::MaterializeOriginalObjectCpu41(object,
        PirateRender::CaptureOriginalWeaponArcObjectCpu79r(firstPerson));
    g_dynamicObjects.push_back(object);
}

void BeginWeaponArcLightFrameCpu(float timeSeconds)
{
    // Rebuilt alongside the geometry every frame; never leave a lamp behind.
    g_game.weaponArcLightPulse = 0.0f;
    g_game.weaponArcLightFrameTime = timeSeconds;
}
void PublishWeaponArcLightOriginalCpu(const PirateRender::WeaponArcLightCpu& light)
{
    g_game.weaponArcLightPulse=light.pulse;
    if(light.positionWritten)g_game.weaponArcLightPosition=light.position;
}
void AddWeaponLightningRenderObjects()
{
    BeginWeaponArcLightFrameCpu(g_game.timeSeconds);
    auto original=BuildWeaponLightningOriginalsCpu<CpuMesh>();
    PublishWeaponArcLightOriginalCpu(original.light);
    SubmitWeaponArcMesh(original.weapon,g_weaponArcMesh,kWeaponArcRibbonCapacity,original.weaponFirstPerson);
    SubmitWeaponArcMesh(original.impacts,g_impactArcMesh,kImpactArcRibbonCapacity,false);
}

PirateRender::WorldWeaponLightningFrameCpu CaptureWorldMapWeaponLightningOriginalsCpu(float timeSeconds)
{
    PirateRender::WorldWeaponLightningFrameCpu frame;
    if(g_game.flow!=GameFlow::Playing || g_game.scene!=SceneKind::WorldMap)return frame;
    if(g_renderer.device || g_renderer.context || g_renderer.hwnd)
        throw std::runtime_error("Native weapon lightning capture found a DX11 scene owner.");
    const auto finitePoint=[](const XMFLOAT3& p){
        return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
    };
    if(!std::isfinite(timeSeconds) || timeSeconds!=g_game.timeSeconds || !finitePoint(g_game.camera.position))
        throw std::runtime_error("Native weapon lightning source has no current finite camera/time.");
    if(g_game.playerLightningEnchantTimer>0.0f && !PlayerFireEnchantActive() &&
        IsPlayerHoldingMeleeWeapon() && g_game.playerRenderedBladeValid) {
        const float cycle=timeSeconds/0.67f;
        if(cycle<0 || double(std::floor(cycle))>double(UINT32_MAX-911u) ||
            !finitePoint(g_game.playerRenderedBladeRoot) || !finitePoint(g_game.bladeFireVisualTips[0]) ||
            XMVectorGetX(XMVector3LengthSq(XMLoadFloat3(&g_game.bladeFireVisualTips[0])-
                XMLoadFloat3(&g_game.playerRenderedBladeRoot)))<0.000001f)
            throw std::runtime_error("Native weapon lightning blade or original seed is invalid.");
    }
    for(const HitEffect& effect:g_game.effects) {
        if(effect.style!=HitEffectStyle::LightningHit)continue;
        if(!std::isfinite(effect.age))
            throw std::runtime_error("Native weapon lightning impact age is nonfinite.");
        if(PirateRender::WeaponArcPulseCpu(effect.age)<0.015f)continue;
        const float seedValue=std::abs(effect.position.x*131.0f+effect.position.z*79.0f);
        if(!finitePoint(effect.position) || !std::isfinite(effect.scale) || !std::isfinite(effect.yaw) ||
            !std::isfinite(seedValue) || double(seedValue)>double(UINT32_MAX))
            throw std::runtime_error("Native weapon lightning impact or original seed is invalid.");
    }
    // Deliberately read only the actual committed blade-valid provider.
    // Pending captain inputs do not fabricate a commit, viewmodel or lamp.
    frame.original=BuildWeaponLightningOriginalsCpu<PirateRender::WeaponLightningGeometryCpu>();
    frame.captured=true;frame.playerFirstPerson=g_game.firstPerson;frame.worldSeed=g_game.worldSeed;
    frame.characterSceneEpoch=g_polygonCharacterSceneEpoch;
    frame.simulationTimeSeconds=timeSeconds;frame.gameClockSeconds=GameClockSeconds();
    PirateRender::WorldWeaponLightningFrameSignatureCpu(frame);
    return frame;
}

#pragma once
#include "resources/props/generated/pirate_throwable_geometry.generated.h"

RenderMesh g_fireBottleMesh;
RenderMesh g_lightningBottleMesh;
RenderMesh g_grenadoMesh;
RenderMesh g_firePotMesh;
RenderMesh g_powderFlaskMesh;

std::array<std::shared_ptr<const PirateRender::SceneHumanPartGeometryCpu>,
    static_cast<size_t>(PirateRender::WorldThrowableGeometryKindCpu::Count)> g_throwableGeometryOriginalCpu{};

inline bool IsAuthoredThrowableModel(int itemIndex)
{
    return itemIndex == kFireBottleItemIndex || itemIndex == kLightningBottleItemIndex ||
        itemIndex == kGrenadoItemIndex || itemIndex == kFirePotItemIndex || itemIndex == kPowderFlaskItemIndex;
}

inline PirateRender::WorldThrowableGeometryKindCpu ThrowableGeometryKindForItemCpu(int itemIndex)
{
    using Kind=PirateRender::WorldThrowableGeometryKindCpu;
    if (itemIndex == kFireBottleItemIndex) return Kind::FireBottle;
    if (itemIndex == kLightningBottleItemIndex) return Kind::LightningBottle;
    if (itemIndex == kFirePotItemIndex) return Kind::FirePot;
    if (itemIndex == kPowderFlaskItemIndex) return Kind::PowderFlask;
    return Kind::Grenado;
}

inline CpuMesh MakeThrowableOriginalGeometryCpu(PirateRender::WorldThrowableGeometryKindCpu kind)
{
    using Kind=PirateRender::WorldThrowableGeometryKindCpu;
    switch (kind) {
    case Kind::FireBottle: return ThrowableBottleGeometry::MakeFireBottle();
    case Kind::LightningBottle: return ThrowableBottleGeometry::MakeLightningBottle();
    case Kind::Grenado: return ThrowableBottleGeometry::MakeGrenado();
    case Kind::FirePot: return ThrowableBottleGeometry::MakeFirePot();
    case Kind::PowderFlask: return ThrowableBottleGeometry::MakePowderFlask();
    default: throw std::runtime_error("Invalid original throwable geometry kind.");
    }
}

inline RenderMesh CreateThrowableOriginalRenderMeshCpu(PirateRender::WorldThrowableGeometryKindCpu kind)
{
    auto prepared=PirateRender::PrepareRenderMeshCpu(MakeThrowableOriginalGeometryCpu(kind));
    g_throwableGeometryOriginalCpu.at(static_cast<size_t>(kind))=
        PirateRender::CaptureSceneHumanPartGeometryCpu(prepared);
    return CreateRenderMesh(std::move(prepared.mesh));
}

inline std::shared_ptr<const PirateRender::SceneHumanPartGeometryCpu>
ResolveThrowableOriginalGeometryCpu(PirateRender::WorldThrowableGeometryKindCpu kind)
{
    auto& original=g_throwableGeometryOriginalCpu.at(static_cast<size_t>(kind));
    if (!original) {
        // A DX11 scene must retain its actual upload, not independently reload
        // a second producer. StateOnly uses the same immutable generated mesh.
        if (g_renderer.device || g_renderer.context)
            throw std::runtime_error("DX11 throwable upload did not retain its CPU original.");
        original=PirateRender::CaptureSceneHumanPartGeometryCpu(
            PirateRender::PrepareRenderMeshCpu(MakeThrowableOriginalGeometryCpu(kind)));
    }
    return original;
}

inline const RenderMesh& ThrowableMeshForItem(int itemIndex)
{
    using Kind=PirateRender::WorldThrowableGeometryKindCpu;
    switch (ThrowableGeometryKindForItemCpu(itemIndex)) {
    case Kind::FireBottle: return g_fireBottleMesh;
    case Kind::LightningBottle: return g_lightningBottleMesh;
    case Kind::FirePot: return g_firePotMesh;
    case Kind::PowderFlask: return g_powderFlaskMesh;
    default: return g_grenadoMesh;
    }
}

inline XMMATRIX CubeRigCaptainThrowableWorldCpu(int itemIndex,
    const XMMATRIX& playerModelGrip,const XMMATRIX& actorWorld)
{
    const float heldScale=IsAuthoredThrowableModel(itemIndex) ? 0.9f : 0.48f;
    return XMMatrixScaling(heldScale,heldScale,heldScale)*playerModelGrip*actorWorld;
}

inline XMFLOAT3 ThrowableFuseTip(int itemIndex)
{
    switch (itemIndex)
    {
    case kFireBottleItemIndex: return {0.092f, 0.346f, 0.021f};
    case kLightningBottleItemIndex: return {0.0f, 0.25f, 0.0f};
    case kFirePotItemIndex: return {0.055f, 0.265f, -0.007f};
    case kPowderFlaskItemIndex: return {-0.051f, 0.29f, 0.009f};
    default: return {0.078f, 0.262f, 0.022f};
    }
}

inline int ThrowableItemForKind(PlayerThrowableKind kind)
{
    switch (kind)
    {
    case PlayerThrowableKind::FirePot: return kFirePotItemIndex;
    case PlayerThrowableKind::PowderFlask: return kPowderFlaskItemIndex;
    case PlayerThrowableKind::FireBottle: return kFireBottleItemIndex;
    case PlayerThrowableKind::LightningBottle: return kLightningBottleItemIndex;
    default: return kGrenadoItemIndex;
    }
}

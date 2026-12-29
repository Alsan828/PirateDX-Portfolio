#pragma once
#include "gameplay/ships/pirate_ship_ladder_pose.h"
#include "rendering/ships/pirate_ship_ladder_frame_cache.h"
#include "rendering/town/lighting/pirate_town_ship_lamp_filter.h"
#include "rendering/scene/pirate_render_ship_rig_motion.h"
#include "rendering/scene/pirate_render_ship_lamp_cpu.h"

// Authored player ship assets share the physical material renderer.
struct ShipSoftLadderMesh
{
    RenderMesh mesh;
    std::vector<Vertex> restVertices;
    std::vector<AuthoredNormalTangent> restBasis;
    std::vector<ShipLadderBinding> bindings;
    ShipLadderFrameCache frameCache;
    ComPtr<ID3D11ShaderResourceView> gpuInput;
    ComPtr<ID3D11UnorderedAccessView> gpuPositions,gpuBasis;
    bool rungs = false;
};
struct ShipAssetRuntime
{
    ShipHullKind hullKind = ShipHullKind::Adventurer;
    std::vector<RenderMesh> meshes;
    std::vector<ShipSoftLadderMesh> ladders;
    float ladderPoseTime = -1.0f;
    // Per-side, per-crossbar moisture on the two ropes. Never save cosmetic
    // history; a new world initializes it from the actual water contact.
    std::array<std::array<XMFLOAT2,kShipLadderNodes>,2> ladderWetness{};
    bool ladderWetnessInitialized = false;
};
inline ShipAssetRuntime g_shipAsset;
inline ShipAssetRuntime g_shipChestAsset;
XMMATRIX ObjectWorld(const Object& object);
void SetObjectWorldOverride(Object& object,const XMMATRIX& world);

inline std::array<bool,2> ShipBoardingRenderState(int ship)
{
    return {ShipBoardingLadderDeployed(ship,-1),ShipBoardingLadderDeployed(ship,1)};
}

inline bool ShipBoardingMeshVisible(const RenderMesh& mesh, int ship = 0)
{
    return !mesh.authoredSurface || PirateRender::FixedShipBoardingPartVisible(
        mesh.authoredSurface->sourceName,ShipBoardingRenderState(ship));
}

inline Object ShipBoardingLocalObject(const Object& original)
{
    Object result = original;
    if(!original.mesh.authoredSurface)return result;
    const auto& name=original.mesh.authoredSurface->sourceName;
    if(g_game.scene==SceneKind::ShipDeck &&
        (name.rfind("sail_",0)==0 || name.rfind("wheel_",0)==0 ||
         name.rfind("rudder_",0)==0 || name.rfind("boarding_gate_",0)==0 ||
         name.rfind("bow_lantern_",0)==0)) {
        // Local deck rendering starts from the immutable authored object.
        // RefreshLocalShip publishes this frame's mean fill/open for both
        // its sole CPU reef transform and the GPU running-sheet anchors.
        const auto& wind=original.mesh.stormRig;
        const PirateRender::FixedShipRigInputs rig{wind.response.x,g_game.shipRudder,
            wind.weather.w,g_game.timeSeconds,g_game.windGust,ShipBoardingRenderState(0),g_ownShipHullKind};
        SetObjectWorldOverride(result,PirateRender::FixedShipRigMotionForSource(name,rig)*ObjectWorld(original));
    } else if(name.rfind("boarding_gate_",0)==0) {
        // Preserve the established gate behavior for other local callers;
        // WorldMap sails already receive their pose from its own producer.
        SetObjectWorldOverride(result,PirateRender::FixedShipBoardingGateMotion(
            name,ShipBoardingRenderState(0),g_ownShipHullKind)*ObjectWorld(original));
    }
    return result;
}
#include "rendering/ships/pirate_ship_ladder_gpu.h"
#include "rendering/town/pirate_town_ladder_deferred_update.h"

inline void PrepareShipSoftLadder(RenderMesh& mesh, const std::vector<Vertex>& vertices,
    const std::vector<AuthoredNormalTangent>& basis)
{
    ShipStormRig::Prepare(mesh,vertices,basis,g_ownShipHullKind);
    if (mesh.authoredSurface->sourceName.rfind("ladder_",0) != 0) return;
    // Retain only the ladder's rest geometry. All scene passes share these
    // buffers, so shadows and reflections see the same pose as the main view.
    D3D11_BUFFER_DESC desc{};
    desc.Usage = D3D11_USAGE_DYNAMIC;
    desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    desc.ByteWidth = static_cast<UINT>(vertices.size()*sizeof(Vertex));
    D3D11_SUBRESOURCE_DATA initial{};
    initial.pSysMem = vertices.data();
    ComPtr<ID3D11Buffer> dynamicVertices;
    ThrowIfFailed(g_renderer.device->CreateBuffer(&desc,&initial,&dynamicVertices), "Soft ladder vertex buffer failed");
    desc.ByteWidth = static_cast<UINT>(basis.size()*sizeof(AuthoredNormalTangent));
    initial.pSysMem = basis.data();
    // Published surfaces are immutable. Prepare a private copy, then publish
    // it with both dynamic buffers ready for all ladder rendering passes.
    auto surface = std::make_shared<AuthoredMeshSurface>(*mesh.authoredSurface);
    ThrowIfFailed(g_renderer.device->CreateBuffer(&desc,&initial,surface->normalTangentBuffer.ReleaseAndGetAddressOf()), "Soft ladder basis buffer failed");
    mesh.vertexBuffer = std::move(dynamicVertices);
    mesh.authoredSurface = std::move(surface);
    mesh.localBoundsRadius += 0.95f; // Full hanging/twisting envelope relative to authored rest.
    mesh.localBoundsMinY -= 0.35f;
    mesh.localBoundsMaxY += 0.35f;
    ShipSoftLadderMesh ladder;
    ladder.mesh = mesh;
    ladder.restVertices = vertices;
    ladder.restBasis = basis;
    ladder.rungs = mesh.authoredSurface->sourceName.rfind("ladder_rungs_",0)==0 ||
        mesh.authoredSurface->sourceName.rfind("ladder_knots_",0)==0;
    ladder.bindings.reserve(vertices.size());
    for (size_t i = 0; i < vertices.size(); ++i)
        ladder.bindings.push_back(BindShipLadderVertex(vertices[i],basis[i],ladder.rungs));
    if (g_shipLadderFrameCacheEnabled) ladder.frameCache.Build(ladder.bindings);
    ShipLadderGpu::Prepare(ladder);
    mesh=ladder.mesh;
    g_shipAsset.ladders.push_back(std::move(ladder));
}

inline void UpdateShipSoftLadders()
{
    if (g_shipAsset.ladderPoseTime == g_game.timeSeconds) return;
    const auto updateStart=TownPerfClock::now();
    struct TotalTimer { TownPerfClock::time_point start;~TotalTimer(){ShipLadderGpu::totalCpuMs=std::chrono::duration<double,std::milli>(TownPerfClock::now()-start).count();} } totalTimer{updateStart};
    ShipLadderGpu::dispatches=ShipLadderGpu::verticesUpdated=0;ShipLadderGpu::dispatchCpuMs=0;
    ++ShipLadderGpu::updates;
    NavalPerformanceTimer timer(g_navalPerformance.ladderMs);
    g_shipAsset.ladderPoseTime = g_game.timeSeconds;
    const std::array<const ShipLadderPose*,2> poses{
        &CurrentShipLadderPose(-1),&CurrentShipLadderPose(1)};
    ShipLadderGpu::poseCpuMs=std::chrono::duration<double,std::milli>(TownPerfClock::now()-updateStart).count();
    const bool gpu=ShipLadderGpu::requested&&!g_shipAsset.ladders.empty();
    if(gpu){ShipLadderGpu::Dispatch(poses);if(!ShipLadderGpu::validate||ShipLadderGpu::updates%60!=0)return;}
    struct NormalBasis { XMVECTOR x, y, z; };
    std::array<std::array<NormalBasis,kShipLadderNodes>,2> rigidNormals;
    for (size_t side = 0; side < poses.size(); ++side)
        for (size_t node = 0; node < kShipLadderNodes; ++node)
        {
            const auto& frame = poses[side]->nodes[node];
            const XMVECTOR x = XMLoadFloat3(&frame.right), y = XMLoadFloat3(&frame.up), z = XMLoadFloat3(&frame.forward);
            rigidNormals[side][node] = {XMVector3Cross(y,z),XMVector3Cross(z,x),XMVector3Cross(x,y)};
        }
    for (ShipSoftLadderMesh& ladder : g_shipAsset.ladders)
    {
        if (g_shipLadderFrameCacheEnabled) ladder.frameCache.Refresh(poses);
        D3D11_MAPPED_SUBRESOURCE mappedVertices{}, mappedBasis{};
        std::vector<Vertex> expected;
        std::vector<AuthoredNormalTangent> expectedBasis;
        if(gpu){expected.resize(ladder.restVertices.size());expectedBasis.resize(ladder.restBasis.size());mappedVertices.pData=expected.data();mappedBasis.pData=expectedBasis.data();}
        else {
        ThrowIfFailed(g_renderer.context->Map(ladder.mesh.vertexBuffer.Get(),0,
            D3D11_MAP_WRITE_DISCARD,0,&mappedVertices), "Soft ladder position update failed");
        const HRESULT basisResult = g_renderer.context->Map(ladder.mesh.authoredSurface->normalTangentBuffer.Get(),0,
            D3D11_MAP_WRITE_DISCARD,0,&mappedBasis);
        if (FAILED(basisResult))
        {
            g_renderer.context->Unmap(ladder.mesh.vertexBuffer.Get(),0);
            ThrowIfFailed(basisResult,"Soft ladder basis update failed");
        }
        }
        auto* vertices = static_cast<Vertex*>(mappedVertices.pData);
        auto* basis = static_cast<AuthoredNormalTangent*>(mappedBasis.pData);
        for (size_t i = 0; i < ladder.restVertices.size(); ++i)
        {
            Vertex vertex = ladder.restVertices[i];
            const ShipLadderBinding& binding = ladder.bindings[i];
            const auto& pose = *poses[binding.side < 0 ? 0 : 1];
            ShipLadderFrame f;
            XMFLOAT3 dy;
            if (binding.node >= 0)
            {
                f = pose.nodes[binding.node];
                dy = f.up;
            }
            else
            {
                const auto& a = pose.samples[binding.sample];
                const auto& b = pose.samples[binding.sample+1];
                f = g_shipLadderFrameCacheEnabled ? ladder.frameCache.ForVertex(i) :
                    LadderInterpolate(a,b,binding.fraction);
                const float invStep = (kShipLadderSamples-1)/
                    (ShipLadderReferenceY(12)-ShipLadderReferenceY(0));
                // Jacobian includes changing crossbar orientation across a
                // rope span, so twisted rope keeps correct surface lighting.
                dy = LadderScale(LadderAdd(LadderAdd(b.center,LadderRotate(b,binding.offset)),
                    LadderScale(LadderAdd(a.center,LadderRotate(a,binding.offset)),-1)),invStep);
            }
            vertex.position = LadderAdd(f.center,LadderRotate(f,binding.offset));
            const XMVECTOR bx = XMLoadFloat3(&f.right), by = XMLoadFloat3(&dy), bz = XMLoadFloat3(&f.forward);
            const XMFLOAT3 n = binding.basis.normal;
            const XMFLOAT4 t = binding.basis.tangent;
            // Crossbars and knots share a rigid node. Compute its normal
            // cofactors once, while flexible rope retains its full Jacobian.
            const NormalBasis cofactors = binding.node >= 0 ?
                rigidNormals[binding.side < 0 ? 0 : 1][binding.node] :
                NormalBasis{XMVector3Cross(by,bz),XMVector3Cross(bz,bx),XMVector3Cross(bx,by)};
            XMVECTOR normal = XMVector3Normalize(cofactors.x*n.x+cofactors.y*n.y+cofactors.z*n.z);
            XMVECTOR tangent = bx*t.x+by*t.y+bz*t.z;
            tangent = XMVector3Normalize(tangent-normal*XMVector3Dot(normal,tangent));
            AuthoredNormalTangent frame;
            XMStoreFloat3(&frame.normal,normal);
            XMFLOAT3 tangentXYZ;
            XMStoreFloat3(&tangentXYZ,tangent);
            frame.tangent = {tangentXYZ.x,tangentXYZ.y,tangentXYZ.z,t.w};
            const auto& moisture = g_shipAsset.ladderWetness[binding.side < 0 ? 0 : 1];
            const XMFLOAT2 wa = moisture[binding.wetNode], wb = moisture[binding.wetNode+1];
            const float left = wa.x+(wb.x-wa.x)*binding.wetFraction;
            const float right = wa.y+(wb.y-wa.y)*binding.wetFraction;
            // flags.x stays zero: these are not sail vertices. Wetness is
            // confined to [0,1], below the unrelated terrain flag range.
            vertex.flags.y = std::clamp(left+(right-left)*binding.ropeAcross,0.0f,1.0f);
            vertices[i] = vertex;
            basis[i] = frame;
        }
        if(gpu)ShipLadderGpu::Verify(ladder,expected,expectedBasis);
        else {
            ShipLadderGpu::verticesUpdated+=ladder.restVertices.size();
            g_renderer.context->Unmap(ladder.mesh.authoredSurface->normalTangentBuffer.Get(),0);
            g_renderer.context->Unmap(ladder.mesh.vertexBuffer.Get(),0);
        }
    }
}

inline std::filesystem::path OwnShipFixtureModelPathCpu(PirateRender::OwnShipAuthoredFixtureCpu kind)
{
    return std::filesystem::absolute(std::filesystem::u8path(ResolveCubeRigAssetPath(
        kind==PirateRender::OwnShipAuthoredFixtureCpu::Chest ?
            "assets/models/ships/sea_chest/runtime/sea_chest.ptown" :
            "assets/models/ships/breaches/runtime/ship_breaches.ptown"))).lexically_normal();
}
inline std::vector<RenderMesh> LoadOwnShipFixtureAuthoredMeshesCpu(PirateRender::OwnShipAuthoredFixtureCpu kind)
{
    auto source=std::make_shared<PirateRender::OwnShipFixtureAuthoredModelCpu>();
    source->kind=kind;source->modelPath=OwnShipFixtureModelPathCpu(kind);source->fromDx11Upload=true;
    auto meshes=LoadAuthoredMeshes(source->modelPath,nullptr,true,false,nullptr,false,nullptr,0,false,nullptr,nullptr,&source->parts);
    if(meshes.size()!=source->parts.size())throw std::runtime_error("OwnShip loader did not retain all actual uploaded parts.");
    PirateRender::SealOwnShipFixtureAuthoredModelCpu(std::move(source));return meshes;
}
inline std::shared_ptr<const PirateRender::OwnShipFixtureAuthoredModelCpu> ResolveOwnShipFixtureAuthoredModelCpu(
    PirateRender::OwnShipAuthoredFixtureCpu kind)
{
    auto& original=PirateRender::OwnShipFixtureAuthoredStorageCpu().at(static_cast<std::size_t>(kind));
    if(!original) {
        if(g_renderer.device || g_renderer.context)
            throw std::runtime_error("OwnShip fixture has no retained actual DX11 authored upload.");
        auto source=std::make_shared<PirateRender::OwnShipFixtureAuthoredModelCpu>();
        source->kind=kind;source->modelPath=OwnShipFixtureModelPathCpu(kind);
        const auto asset=pirate::town::LoadAsset(source->modelPath);
        const PirateRender::AuthoredStaticModelPacketView packets(asset);
        source->parts.reserve(packets.PartCount());
        for(std::size_t part=0;part<packets.PartCount();++part)
            source->parts.push_back(PirateRender::BuildOwnShipFixtureAuthoredPartCpu(packets.Part(part)));
        PirateRender::SealOwnShipFixtureAuthoredModelCpu(std::move(source));
    }
    return original;
}
inline void AddAuthoredShipChest(const ShipStation& station, const XMMATRIX* shipWorld = nullptr)
{
    if (station.kind != ShipStationKind::StorageChest) return;
    if (g_shipChestAsset.meshes.empty())
        g_shipChestAsset.meshes = LoadOwnShipFixtureAuthoredMeshesCpu(PirateRender::OwnShipAuthoredFixtureCpu::Chest);
    const auto placement=PirateRender::MakeOwnShipFixturePlacementCpu(station.position,ShipStationLocalYaw(station),.5f,shipWorld);
    for (const RenderMesh& mesh : g_shipChestAsset.meshes)
    {
        Object object;
        object.mesh = mesh;
        object=PirateRender::MaterializeOwnShipFixtureFullObjectCpu42(std::move(object),placement);
        g_dynamicObjects.push_back(std::move(object));
    }
}

inline XMMATRIX FixedShipRigMotion(const RenderMesh& mesh, float fill)
{
    if (!mesh.authoredSurface) return XMMatrixIdentity();
    return PirateRender::FixedShipRigMotionForSource(
        mesh.authoredSurface->sourceName,
        {fill, g_game.shipRudder, g_game.fixedShipSailOpen,
            g_game.timeSeconds, g_game.windGust,ShipBoardingRenderState(0),g_ownShipHullKind});
}

using ShipLampConstants=PirateRender::ShipLampConstantsCpu;
inline ComPtr<ID3D11Buffer> g_shipLampConstants;

// Scope includes reflected scene geometry, but never leaks into HUD passes.
struct ShipLampPass
{
    explicit ShipLampPass(bool enabled)
    {
        enabled=enabled && PirateGraphics::showcase.localLights;
        TownShipLampFilter::Invalidate();
        if (!g_shipLampConstants)
        {
            D3D11_BUFFER_DESC desc{};
            desc.ByteWidth = sizeof(ShipLampConstants);
            desc.Usage = D3D11_USAGE_DEFAULT;
            desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
            ThrowIfFailed(g_renderer.device->CreateBuffer(&desc, nullptr, &g_shipLampConstants),
                "Ship lamp constants creation failed");
        }
        const bool localDeck = g_game.scene == SceneKind::ShipDeck;
        const XMMATRIX world = XMMatrixScaling(kFixedShipAssetScale, kFixedShipAssetScale, kFixedShipAssetScale) *
            (localDeck ? XMMatrixIdentity() : ShipVisualWorldMatrix(g_game.shipPosition, g_game.shipYaw));
        const auto cb=PirateRender::ResolveShipLampConstantsCpu(world,kFixedShipAssetScale,enabled,
            g_game.scene==SceneKind::WorldMap || localDeck,g_game.timeSeconds,g_game.windGust,
            ShipLanternTuning::settings,g_ownShipHullKind);
        g_renderer.context->UpdateSubresource(g_shipLampConstants.Get(), 0, nullptr, &cb, 0, 0);
        ID3D11Buffer* buffer = g_shipLampConstants.Get();
        g_renderer.context->PSSetConstantBuffers(6, 1, &buffer);
        TownShipLampFilter::Publish(cb.positionRadius);
    }
    ~ShipLampPass()
    {
        // The original GPU scope unbinds b6 instead of restoring an outer CB.
        // Never restore only a CPU snapshot: nested scopes must fall back.
        TownShipLampFilter::Invalidate();
        ID3D11Buffer* buffer = nullptr;
        g_renderer.context->PSSetConstantBuffers(6, 1, &buffer);
    }
};

inline constexpr const char* kShipLampShader = R"(
cbuffer ShipLamps : register(b6)
{
    matrix shipLampWorldToSource;
    float4 shipLampPositionRadius[5];
    float4 shipLampColorIntensity[5];
    float4 shipSternWindowReach;
};

bool ShipLampBoxOccludes(float3 start, float3 end, float3 lo, float3 hi)
{
    float3 delta = end - start;
    float nearT = 0.0f;
    float farT = 1.0f;
    [unroll] for (int axis = 0; axis < 3; ++axis)
    {
        if (abs(delta[axis]) < 0.00001f)
        {
            if (start[axis] < lo[axis] || start[axis] > hi[axis]) return false;
        }
        else
        {
            float a = (lo[axis] - start[axis]) / delta[axis];
            float b = (hi[axis] - start[axis]) / delta[axis];
            nearT = max(nearT, min(a, b));
            farT = min(farT, max(a, b));
        }
    }
    return nearT < farT && farT > 0.001f && nearT < 0.999f;
}

float ShipLampVisibility(float3 worldPosition, float3 normal, int index)
{
    float3 start = mul(float4(shipLampPositionRadius[index].xyz, 1), shipLampWorldToSource).xyz;
    float3 end = mul(float4(worldPosition + normal * 0.012f, 1), shipLampWorldToSource).xyz;
    // Major opaque cabin and raised deck, in the same source coordinates as the model.
    if (ShipLampBoxOccludes(start, end, float3(-1.35,1.345,-6.10), float3(1.35,3.395,-3.60)) ||
        ShipLampBoxOccludes(start, end, float3(-2.05,3.40,-6.25), float3(2.05,3.56,-3.45))) return 0;
    return 1;
}
)";

inline void PrepareOwnShipAssetPart(RenderMesh& mesh, const std::vector<Vertex>& vertices,
    const std::vector<AuthoredNormalTangent>& basis)
{
    PrepareShipSoftLadder(mesh, vertices, basis);
    const auto& source = mesh.authoredSurface;
    const char* hullTimberPart = OwnShipIsWarship() ? "static_6_0" : "static_3_0";
    if (!source || source->sourceName != hullTimberPart || !source->shipBreachCutout ||
        !source->shipTimberWeathering)
        return;

    // The runtime exporter merges static pieces by material. This identifies
    // the player hull's draw; the lighting mask selects the actual outer shell.
    auto receiver = std::make_shared<AuthoredMeshSurface>(*source);
    receiver->hullWaterLightReceiver = true;
    mesh.authoredSurface = std::move(receiver);
}

inline void LoadShipAsset()
{
    if (!g_authoredMaterial.vs || !g_authoredMaterial.ps)
        throw std::runtime_error("Ship material renderer is not initialized");
    if (!g_shipAsset.meshes.empty() && g_shipAsset.hullKind==g_ownShipHullKind) return;
    g_shipAsset = {};
    g_shipAsset.hullKind = g_ownShipHullKind;
    g_shipAsset.meshes = LoadAuthoredMeshes(std::filesystem::u8path(ResolveCubeRigAssetPath(
        OwnShipIsWarship() ? "assets/models/ships/warship_p0/runtime/warship_armed.ptown" :
            "assets/models/ships/adventurer_p0/runtime/adventurer_unarmed.ptown")),
        [](const pirate::town::Material& material) -> XMFLOAT4
        {
            return material.name == "Lantern and window amber"
                ? XMFLOAT4{0.51f, 0.282f, 0.078f, 0.0f} : XMFLOAT4{};
        }, true, true, PrepareOwnShipAssetPart);
}

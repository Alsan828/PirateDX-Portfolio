#pragma once
#include "rendering/ships/pirate_ship_lantern_motion.h"
#include "rendering/town/geometry/pirate_town_batch.h"
#include "rendering/town/geometry/pirate_town_index_upload.h"
#include "rendering/town/geometry/pirate_town_vertex_index_reuse.h"
#include "resources/town/pirate_town_lod.h"
#include "rendering/town/lighting/pirate_town_shadow_position_reuse.h"
#include "resources/town/pirate_town_texture_library.h"
#include "rendering/town/geometry/pirate_town_transform_cache.h"
#include "resources/ships/generated/pirate_ship_breach_geometry.generated.h"
#include "rendering/water/pirate_ship_deck_water_state.h"
#include "pirate_render_authored_material_constants.h"
#include "pirate_render_authored_static_packet.h"
#include "pirate_render_authored_decode_original_cpu77e.h"
#include "pirate_render_authored_model_original_cpu77i.h"
#include "pirate_render_authored_packet_identity.h"
#include "rendering/scene/pirate_render_own_ship_fixture_cpu.h"
#include "rendering/town/pirate_render_town_notice_cpu.h"

// Shared textured static-mesh renderer for authored ships and town buildings.
// Stream 0 is the scene position/color/UV layout; stream 1 preserves the basis.
using AuthoredNormalTangent = PirateRender::AuthoredBasis;
#include "rendering/ships/pirate_ship_storm_rig_dx11.h"
#include "rendering/lighting/pirate_hull_water_light_dx11.h"

struct ShipTimberWaveWetness
{
    // Nine longitudinal stations, eight heights; each vector packs L/R at
    // two adjacent heights. Source-space coordinates match ship timber UVs.
    std::array<XMFLOAT4, 36> samples{};
    bool initialized = false;
};
static_assert(std::tuple_size_v<decltype(ShipTimberWaveWetness::samples)> == PirateRender::kAuthoredWashSampleCount,
    "Ship wetness sample count must match authored material b4");
inline ShipTimberWaveWetness g_shipTimberWaveWetness;
// Set only by the isolated town visual lab, never normal gameplay.
inline int g_townMaterialDiagnostic=0;
inline constexpr float kTownNightIndirectGain = 128.0f;
inline float TownNightIndirectGain()
{
    return g_townGameplayTestActive && g_townGameplayTestNightGain > 0.0f
        ? g_townGameplayTestNightGain : kTownNightIndirectGain;
}

inline const XMFLOAT4 kShipTimberWashGrid{
    pirate::fixed_ship::kHullStern,
    (pirate::fixed_ship::kHullBow-pirate::fixed_ship::kHullStern)/8.0f,
    -0.45f, 0.45f};

inline XMFLOAT4 CurrentShipTimberWashGrid()
{
    if(!OwnShipIsWarship())return kShipTimberWashGrid;
    return {pirate::warship::kHullStern,
        (pirate::warship::kHullBow-pirate::warship::kHullStern)/8.0f,-3.14f,1.25f};
}

using AuthoredMaterialConstants = PirateRender::AuthoredMaterialConstants;
static_assert(sizeof(AuthoredMaterialConstants) == 3248, "Material CB must match both HLSL layouts");
static_assert(ShipDeckWater::kCells == PirateRender::kAuthoredDeckWashCellCount,
    "Deck wash grid must match both HLSL layouts");
static_assert(kHullDamageSpotCount == PirateRender::kAuthoredBreachCount,
    "Authored breach asset/shaders have four slots");

struct AuthoredMaterialRuntime
{
    ComPtr<ID3D11PixelShader> illustratedPs, keylinePs;
    ComPtr<ID3D11VertexShader> keylineVs;
    ComPtr<ID3D11VertexShader> vs;
    ComPtr<ID3D11VertexShader> townStaticVs;
    ComPtr<ID3D11VertexShader> townCompactVs;
    ComPtr<ID3D11InputLayout> townCompactLayout;
    const char* townCompactShaderStatus = "not_requested";
    ComPtr<ID3D11PixelShader> ps;
    ComPtr<ID3D11PixelShader> townOpaquePs;
    ComPtr<ID3D11PixelShader> townSharedSurfacePs;
    ComPtr<ID3D11PixelShader> townReceiverPs, townReceiverOpaquePs, townReceiverSharedSurfacePs;
    const char* townStaticShaderStatus = "not_requested";
    const char* townReceiverShaderStatus = "not_requested";
    ComPtr<ID3D11VertexShader> shadowVs;
    ComPtr<ID3D11PixelShader> shadowPs;
    ComPtr<ID3D11InputLayout> layout;
    ComPtr<ID3D11Buffer> constants;
    ComPtr<ID3D11SamplerState> sampler;
    bool reflectionPass = false;
    // Exact uploaded bytes, including every dynamic input. Bounded even if a
    // caller moves a building or animates its material on every frame.
    std::map<std::array<unsigned char, sizeof(AuthoredMaterialConstants)>, ComPtr<ID3D11Buffer>> townConstants;
};
inline AuthoredMaterialRuntime g_authoredMaterial;
inline const bool g_townMaterialCacheEnabled = TownEnvironmentFlag(L"PIRATEDX_TOWN_MATERIAL_CACHE", true);
inline const bool g_townMaterialRunEnabled = TownEnvironmentFlag(L"PIRATEDX_TOWN_MATERIAL_RUN", true);
inline const bool g_townEarlyDepthEnabled = TownEnvironmentFlag(L"PIRATEDX_TOWN_EARLY_DEPTH", true);
inline const bool g_townReflectionEarlyDepthEnabled = TownEnvironmentFlag(L"PIRATEDX_TOWN_REFLECTION_EARLY_DEPTH", false);
inline bool TownReflectionEarlyDepthActive()
{
    // The sea-view path uses the same proven no-discard subset as the optional
    // town reflection path. It changes only the early-depth declaration; the
    // material, geometry, draw order and reflection target remain canonical.
    return g_townReflectionEarlyDepthEnabled || TownSeaViewGoldenwakeOptimizationScope() || TownLandGeometryOptimizationScope();
}
// Independent, default-off TownTest main-view candidate; restart for A/B.
inline const bool g_townSharedSurfaceEnabled = TownEnvironmentFlag(L"PIRATEDX_TOWN_SHARED_SURFACE", false);
inline const bool g_townSoftwareOcclusionEnabled = TownEnvironmentFlag(L"PIRATEDX_TOWN_SOFTWARE_OCCLUSION", false);
#include "rendering/town/geometry/pirate_town_static_opening_policy_source_cpu77j.h"
inline uint64_t TownStaticOpeningBatchSignature(uint64_t verifiedSourceSignature)
{
    return g_townBatchEnabled && g_townStaticOpeningBatchEnabled &&
        (g_townGameplayTestActive || g_directGameplaySession) ? verifiedSourceSignature : 0;
}
inline uint64_t g_townSharedSurfaceDraws = 0; // Actual selected PS, not pixel branch hits.
// Defined after the actual b7 bind/unbind implementation in town lighting.
inline bool TownSharedSurfaceWorldBindingReady();
inline bool g_townEarlyDepthMainScope = false;
inline bool g_townEarlyDepthReflectionScope = false;
class TownEarlyDepthMainScope
{
public:
    explicit TownEarlyDepthMainScope(bool mainView) : previous_(g_townEarlyDepthMainScope)
    {
        g_townEarlyDepthMainScope = mainView && !g_authoredMaterial.reflectionPass && g_renderWaterClip.x == 0.0f;
    }
    ~TownEarlyDepthMainScope() { g_townEarlyDepthMainScope = previous_; }
private:
    bool previous_;
};

// Only the static world-object loop may opt into the ordinary reflection path.
// Underwater reflections carry a nonzero water clip and must retain all kills.
class TownEarlyDepthReflectionScope
{
public:
    explicit TownEarlyDepthReflectionScope(bool waterReflectionPass) : previous_(g_townEarlyDepthReflectionScope)
    {
        g_townEarlyDepthReflectionScope = waterReflectionPass && TownReflectionEarlyDepthActive() &&
            g_authoredMaterial.reflectionPass && g_renderWaterClip.x == 0.0f;
    }
    ~TownEarlyDepthReflectionScope() { g_townEarlyDepthReflectionScope = previous_; }
private:
    bool previous_;
};

inline bool HasAuthoredTexture(const AuthoredMeshSurface& source, std::uint32_t kind)
{
    return static_cast<bool>(source.textures[kind]) || static_cast<bool>(source.worldTextures[kind]);
}

// Legacy procedural overrides take precedence over an inherited PTEX lease
// (notably the enemy ship's generated sail). Ordinary PTEX surfaces have only
// the backend-neutral reference and resolve it for this DX11 draw.
inline ID3D11ShaderResourceView* ResolveAuthoredTextureDX11(const AuthoredMeshSurface& source, std::uint32_t kind)
{
    if (source.textures[kind]) return source.textures[kind].Get();
    return PirateRenderDX11::ResolveWorldTextureView(source.worldTextures[kind], g_renderer.device.Get(), kind);
}

#include "diagnostics/town/pirate_town_pixel_cost_probe.h"
#include "rendering/town/geometry/pirate_town_compact_vertex.h"

inline void InitializeAuthoredMaterialShaders(ID3DBlob* vs, ID3DBlob* ps, ID3DBlob* townOpaquePs, ID3DBlob* townSharedSurfacePs,
    ID3DBlob* townStaticVs = nullptr, ID3DBlob* receiverPs = nullptr,
    ID3DBlob* receiverOpaquePs = nullptr, ID3DBlob* receiverSharedSurfacePs = nullptr)
{
    TownPixelCostProbe::ValidateProcess();
    TownPixelCostProbe::Reset();
    g_authoredMaterial.townConstants.clear(); // Buffers belong to this device.
    g_authoredMaterial.townStaticVs.Reset();
    if (townStaticVs)
    {
        const HRESULT result = g_renderer.device->CreateVertexShader(townStaticVs->GetBufferPointer(), townStaticVs->GetBufferSize(),
            nullptr, &g_authoredMaterial.townStaticVs);
        g_authoredMaterial.townStaticShaderStatus = SUCCEEDED(result) ? "ready" : "creation_failed_original_shader";
    }
    g_authoredMaterial.townReceiverPs.Reset();
    g_authoredMaterial.townReceiverOpaquePs.Reset();
    g_authoredMaterial.townReceiverSharedSurfacePs.Reset();
    if (receiverPs)
    {
        const auto create = [](ID3DBlob* blob, ComPtr<ID3D11PixelShader>& shader) {
            return !blob || SUCCEEDED(g_renderer.device->CreatePixelShader(blob->GetBufferPointer(), blob->GetBufferSize(),
                nullptr, &shader));
        };
        const bool ready = create(receiverPs, g_authoredMaterial.townReceiverPs) &&
            create(receiverOpaquePs, g_authoredMaterial.townReceiverOpaquePs) &&
            create(receiverSharedSurfacePs, g_authoredMaterial.townReceiverSharedSurfacePs);
        g_authoredMaterial.townReceiverShaderStatus = ready ? "ready" : "creation_failed_original_shader";
        if (!ready)
        {
            g_authoredMaterial.townReceiverPs.Reset();
            g_authoredMaterial.townReceiverOpaquePs.Reset();
            g_authoredMaterial.townReceiverSharedSurfacePs.Reset();
        }
    }
    g_authoredMaterial.townOpaquePs.Reset();
    g_authoredMaterial.townSharedSurfacePs.Reset();
    if (townOpaquePs)
        ThrowIfFailed(g_renderer.device->CreatePixelShader(townOpaquePs->GetBufferPointer(), townOpaquePs->GetBufferSize(), nullptr,
            &g_authoredMaterial.townOpaquePs), "Town opaque early-depth PS creation failed");
    if (townSharedSurfacePs)
        ThrowIfFailed(g_renderer.device->CreatePixelShader(townSharedSurfacePs->GetBufferPointer(), townSharedSurfacePs->GetBufferSize(), nullptr,
            &g_authoredMaterial.townSharedSurfacePs), "Town shared surface PS creation failed");
    ThrowIfFailed(g_renderer.device->CreateVertexShader(vs->GetBufferPointer(), vs->GetBufferSize(), nullptr, &g_authoredMaterial.vs), "Authored material VS creation failed");
    ThrowIfFailed(g_renderer.device->CreatePixelShader(ps->GetBufferPointer(), ps->GetBufferSize(), nullptr, &g_authoredMaterial.ps), "Authored material PS creation failed");
    const D3D11_INPUT_ELEMENT_DESC input[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 28, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 1, DXGI_FORMAT_R32G32_FLOAT, 0, 36, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 1, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"TANGENT", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, 12, D3D11_INPUT_PER_VERTEX_DATA, 0}};
    ThrowIfFailed(g_renderer.device->CreateInputLayout(input, static_cast<UINT>(std::size(input)), vs->GetBufferPointer(), vs->GetBufferSize(), &g_authoredMaterial.layout), "Authored material input layout failed");
    D3D11_BUFFER_DESC cb{};
    cb.ByteWidth = sizeof(AuthoredMaterialConstants);
    cb.Usage = D3D11_USAGE_DEFAULT;
    cb.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    ThrowIfFailed(g_renderer.device->CreateBuffer(&cb, nullptr, &g_authoredMaterial.constants), "Authored material constants failed");
    D3D11_SAMPLER_DESC sampler{};
    sampler.Filter = D3D11_FILTER_ANISOTROPIC;
    sampler.AddressU = sampler.AddressV = sampler.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
    sampler.MaxAnisotropy = 16;
    sampler.ComparisonFunc = D3D11_COMPARISON_NEVER;
    sampler.MaxLOD = D3D11_FLOAT32_MAX;
    ThrowIfFailed(g_renderer.device->CreateSamplerState(&sampler, &g_authoredMaterial.sampler), "Authored material sampler failed");
}

// Capture the CPU payload at the draw site before either backend owns a GPU
// constant buffer. This still reads live scene state and must not be deferred.
inline void CaptureAuthoredMaterialConstants(const AuthoredMeshSurface& source,
    const XMMATRIX& world, AuthoredMaterialConstants& cb)
{
    cb = {};
    // C++ transposes row-vector matrices before uploading to column-major HLSL.
    float handedness;
    if (source.townBuilding && g_townTransformCacheEnabled)
    {
        const bool hit = g_townTransformCache.Resolve(world, cb.normalWorld, handedness);
        if (g_townPerfEnabled)
        {
            ++g_townPerf.transformQueries;
            g_townPerf.transformHits += hit ? 1 : 0;
        }
    }
    else
    {
        cb.normalWorld = XMMatrixInverse(nullptr, world);
        handedness = XMVectorGetX(XMMatrixDeterminant(world)) < 0.0f ? -1.0f : 1.0f;
        if (source.townBuilding && g_townPerfEnabled) ++g_townPerf.transformQueries;
    }
    cb.surface = source.surface;
    cb.maps = {HasAuthoredTexture(source, 0) ? 1.0f : 0.0f, HasAuthoredTexture(source, 1) ? 1.0f : 0.0f,
        HasAuthoredTexture(source, 2) ? 1.0f : 0.0f, handedness};
    cb.emission = source.emission;
    // Dedicated lamp groups exclude cabin windows sharing the amber material.
    // Evaluate per draw so the lighting slider also changes the visible glass.
    if (source.sourceName.rfind("bow_lantern_",0)==0 ||
        source.sourceName.rfind("stern_lantern_",0)==0) {
        const float intensity = std::clamp(ShipLanternTuning::settings.intensity, 0.0f, ShipLanternTuning::kMaxIntensity);
        cb.emission.x *= intensity;cb.emission.y *= intensity;cb.emission.z *= intensity;
    }
    // Negative w identifies normal town daylight calibration; positive values are lab views.
    // Modes 5 and 9 retain the legacy indirect response for explicit comparison.
    cb.emission.w = source.townBuilding ? (g_townMaterialDiagnostic == 0 ? -7.0f :
        (g_townMaterialDiagnostic == 5 || g_townMaterialDiagnostic == 9 ? 0.0f : static_cast<float>(g_townMaterialDiagnostic))) : -source.modelIndirectGain;
    cb.authoredPass = {g_authoredMaterial.reflectionPass ? 1.0f : 0.0f, source.physicalLighting ? 1.0f : 0.0f,
        source.thinGlass ? 1.0f : 0.0f,
        source.townBuilding ? -TownNightIndirectGain() :
        (source.shipRopeWeathering ? 2.0f : (source.shipTimberWeathering ? 1.0f : 0.0f))};
    if (source.shipTimberWeathering && g_shipTimberWaveWetness.initialized)
    {
        cb.authoredWashGrid = CurrentShipTimberWashGrid();
        std::copy(g_shipTimberWaveWetness.samples.begin(), g_shipTimberWaveWetness.samples.end(), cb.authoredWashSamples);
    }
    if (source.shipTimberWeathering && ShipDeckWater::state.initialized)
    {
        cb.authoredDeckWashGrid = ShipDeckWater::state.grid;
        std::copy(ShipDeckWater::state.cells.begin(), ShipDeckWater::state.cells.end(), cb.authoredDeckWashCells);
    }
    if (source.shipBreachCutout)
        for (int i = 0; i < kHullDamageSpotCount; ++i)
        {
            const XMFLOAT3 p = kShipBreachModelCenters[i];
            cb.authoredBreaches[i] = {p.x, p.y, p.z, ShipBreachVisible(i) ? 1.0f : 0.0f};
        }
}

inline ID3D11Buffer* ResolveAuthoredMaterialConstants(const AuthoredMeshSurface& source, const XMMATRIX& world,
    const AuthoredMaterialConstants* captured = nullptr)
{
    AuthoredMaterialConstants local;
    if (!captured) CaptureAuthoredMaterialConstants(source, world, local);
    const AuthoredMaterialConstants& cb = captured ? *captured : local;
    if (source.townBuilding && g_townPerfEnabled) ++g_townPerf.materialQueries;
    if(source.townBuilding)TownSubmissionObservation::Add(TownSubmissionObservation::Counter::MaterialQueries);
    if (source.townBuilding && g_townMaterialCacheEnabled)
    {
        std::array<unsigned char, sizeof(cb)> key;
        std::memcpy(key.data(), &cb, sizeof(cb));
        auto& cache = g_authoredMaterial.townConstants;
        const auto found = cache.find(key);
        if (found != cache.end())
        {
            if (g_townPerfEnabled) ++g_townPerf.materialHits;
            TownSubmissionObservation::Add(TownSubmissionObservation::Counter::MaterialHits);
            return found->second.Get();
        }
        // At most 4096 immutable buffers (~12.7 MiB GPU payload). When full,
        // keep the original update path; do not churn or evict in-flight data.
        if (cache.size() < 4096)
        {
            D3D11_BUFFER_DESC desc{};
            desc.ByteWidth = sizeof(cb);
            desc.Usage = D3D11_USAGE_IMMUTABLE;
            desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
            D3D11_SUBRESOURCE_DATA initial{};
            initial.pSysMem = &cb;
            ComPtr<ID3D11Buffer> buffer;
            ThrowIfFailed(g_renderer.device->CreateBuffer(&desc, &initial, &buffer), "Town material constants failed");
            if (g_townPerfEnabled) ++g_townPerf.materialCreates;
            TownSubmissionObservation::Add(TownSubmissionObservation::Counter::MaterialCreates);
            auto* immutable=cache.emplace(std::move(key), std::move(buffer)).first->second.Get();
            if(TownPixelCostProbe::requested)TownPixelCostProbe::Remember(immutable,cb);
            return immutable;
        }
    }
    g_renderer.context->UpdateSubresource(g_authoredMaterial.constants.Get(), 0, nullptr, &cb, 0, 0);
    if (source.townBuilding && g_townPerfEnabled) ++g_townPerf.materialUpdates;
    if(source.townBuilding)TownSubmissionObservation::Add(TownSubmissionObservation::Counter::MaterialUpdates);
    return g_authoredMaterial.constants.Get();
}

struct TownAuthoredBindingState
{
    bool scoped = false, bound = false, shadow = false;
    bool sceneConstantsValid = false;
    ConstantBuffer sceneConstants{};
    ID3D11Buffer* constants = nullptr;
    ID3D11VertexShader* vertexShader = nullptr;
    ID3D11PixelShader* pixelShader = nullptr;
    ID3D11Buffer* compactColor = nullptr;
    ID3D11Buffer* compactOriginalVertices = nullptr;
    std::array<ID3D11ShaderResourceView*, 3> maps{};
};
inline TownAuthoredBindingState g_townAuthoredBinding;
// Scoped packet preparation: keep the identical CPU material/shader selection,
// but leave pipeline bindings untouched until the packet is actually replayed.
inline bool g_townAuthoredCaptureOnly=false;

inline void BindAuthoredMaterialPass(const AuthoredMeshSurface& source, const XMMATRIX& world, bool shadow,
    bool townOpaqueRequested = false, bool townStaticVertexRequested = false, bool townReceiverRequested = false,
    bool compactRequested = false, ID3D11Buffer* originalVertices = nullptr,
    const AuthoredMaterialConstants* captured = nullptr)
{
    const bool compact = compactRequested && !shadow && townStaticVertexRequested && originalVertices &&
        source.townCompact && source.townCompact->vertices && source.townCompact->color &&
        source.townCompact->basisUploadSourceVerified && source.townCompact->originalBasis &&
        source.townCompact->device == g_renderer.device.Get() &&
        source.townCompact->originalVertices.Get() == originalVertices &&
        source.townCompact->originalBasis.Get() == source.normalTangentBuffer.Get() &&
        g_authoredMaterial.townCompactVs && g_authoredMaterial.townCompactLayout;
    ID3D11Buffer* constants = ResolveAuthoredMaterialConstants(source, world, captured);
    auto& state = g_townAuthoredBinding;
    const bool mainEarlyDepth = g_townEarlyDepthEnabled && g_townEarlyDepthMainScope && !g_authoredMaterial.reflectionPass;
    const bool reflectionEarlyDepth = g_townEarlyDepthReflectionScope && g_authoredMaterial.reflectionPass;
    const bool useTownOpaque = townOpaqueRequested && !shadow && (mainEarlyDepth || reflectionEarlyDepth) &&
        g_renderWaterClip.x == 0.0f &&
        g_townMaterialDiagnostic == 0 && source.townBuilding && source.townStaticZeroFlags &&
        source.baseAlpha == 1.0f && source.surface.w == 0.0f && !source.thinGlass && !source.shipBreachCutout &&
        g_authoredMaterial.townOpaquePs;
    const bool useSharedSurface = useTownOpaque && mainEarlyDepth && (g_townGameplayTestActive || g_directGameplaySession) &&
        g_townSharedSurfaceEnabled && source.physicalLighting &&
        !source.shipTimberWeathering && !source.shipRopeWeathering &&
        state.scoped && state.sceneConstantsValid && state.sceneConstants.sceneLightingParams.w == 1.0f &&
        TownSharedSurfaceWorldBindingReady() &&
        std::isfinite(TownNightIndirectGain()) && TownNightIndirectGain() > 0.0f &&
        g_authoredMaterial.townSharedSurfacePs;
    ID3D11PixelShader* pixelShader = shadow ? g_authoredMaterial.shadowPs.Get() :
        (useSharedSurface ? g_authoredMaterial.townSharedSurfacePs.Get() :
            (useTownOpaque ? g_authoredMaterial.townOpaquePs.Get() : g_authoredMaterial.ps.Get()));
    if (!shadow && townReceiverRequested)
    {
        ID3D11PixelShader* receiver = useSharedSurface ? g_authoredMaterial.townReceiverSharedSurfacePs.Get() :
            (useTownOpaque ? g_authoredMaterial.townReceiverOpaquePs.Get() : g_authoredMaterial.townReceiverPs.Get());
        if (receiver) pixelShader = receiver;
    }
    const bool useHullWaterLight = !shadow && !g_authoredMaterial.reflectionPass &&
        !townReceiverRequested && !useTownOpaque && source.hullWaterLightReceiver && HullWaterLight::ready;
    if (useHullWaterLight) pixelShader = HullWaterLight::shader.Get();
    if (!shadow && source.illustratedSubject && !townReceiverRequested && !useTownOpaque &&
        !g_townMaterialDiagnostic && g_authoredMaterial.illustratedPs)
        pixelShader=g_authoredMaterial.illustratedPs.Get();
    ID3D11VertexShader* vertexShader = shadow ? g_authoredMaterial.shadowVs.Get() :
        (townStaticVertexRequested && source.townBuilding && source.townStaticZeroFlags && g_authoredMaterial.townStaticVs
            ? g_authoredMaterial.townStaticVs.Get() : g_authoredMaterial.vs.Get());
    if (compact) vertexShader = g_authoredMaterial.townCompactVs.Get();
    if(!shadow && source.illustratedContour && g_authoredMaterial.keylineVs && g_authoredMaterial.keylinePs){
        vertexShader=g_authoredMaterial.keylineVs.Get();
        pixelShader=g_authoredMaterial.keylinePs.Get();
    }
    if(TownPixelCostProbe::requested && !g_townAuthoredCaptureOnly)
        constants=TownPixelCostProbe::Override(constants,source,pixelShader,vertexShader,shadow);
    if(g_townAuthoredCaptureOnly)
    {
        state.bound=true;state.shadow=shadow;state.constants=constants;
        state.pixelShader=pixelShader;state.vertexShader=vertexShader;
        state.maps={ResolveAuthoredTextureDX11(source,0),ResolveAuthoredTextureDX11(source,1),
            ResolveAuthoredTextureDX11(source,2)};
        return;
    }
    ShipStormRig::Disable();
    // Both real shader identities matter, including consecutive objects whose
    // pixel shader matches but whose static-vertex eligibility differs.
    const bool reuse = state.scoped && state.bound && state.shadow == shadow &&
        state.pixelShader == pixelShader && state.vertexShader == vertexShader;
    ID3D11Buffer* compactColor = compact ? source.townCompact->color.Get() : nullptr;
    const size_t compactPass = g_authoredMaterial.reflectionPass ? 1u : 0u;
    if (state.compactColor != compactColor)
    {
        g_renderer.context->VSSetConstantBuffers(13, 1, &compactColor);
        if (compact) ++TownCompactVertex::counts[compactPass].colorBinds;
        else ++TownCompactVertex::counts[compactPass].restores;
    }
    if (compact)
    {
        ID3D11Buffer* streams[] = {source.townCompact->vertices.Get(), source.townCompact->originalBasis.Get()};
        const UINT strides[] = {TownCompactVertex::kNewVertexStride, TownCompactVertex::kReusedBasisStride};
        const UINT offsets[] = {0, 0};
        g_renderer.context->IASetVertexBuffers(0, 2, streams, strides, offsets);
    }
    state.compactColor = compactColor;
    state.compactOriginalVertices = compact ? originalVertices : nullptr;
    if (!reuse || state.constants != constants)
    {
        g_renderer.context->VSSetConstantBuffers(4, 1, &constants);
        g_renderer.context->PSSetConstantBuffers(4, 1, &constants);
    }
    if ((!shadow || source.stormRig) && !compact)
    {
        const UINT stride = sizeof(AuthoredNormalTangent), offset = 0;
        ID3D11Buffer* vb = source.normalTangentBuffer.Get();
        g_renderer.context->IASetVertexBuffers(1, 1, &vb, &stride, &offset);
    }
    if (!reuse)
    {
        g_renderer.context->IASetInputLayout(shadow && !source.stormRig ? g_renderer.inputLayout.Get() :
            (compact ? g_authoredMaterial.townCompactLayout.Get() : g_authoredMaterial.layout.Get()));
        if (compact) ++TownCompactVertex::counts[compactPass].layoutBinds;
        g_renderer.context->VSSetShader(vertexShader, nullptr, 0);
        g_renderer.context->PSSetShader(pixelShader, nullptr, 0);
        ID3D11SamplerState* sampler = g_authoredMaterial.sampler.Get();
        g_renderer.context->PSSetSamplers(3, 1, &sampler);
        if (source.townBuilding && g_townPerfEnabled) ++g_townPerf.materialStateBinds;
        if(source.townBuilding)TownSubmissionObservation::Add(TownSubmissionObservation::Counter::MaterialBinds);
    }
    const std::array<ID3D11ShaderResourceView*, 3> maps{ResolveAuthoredTextureDX11(source,0),
        ResolveAuthoredTextureDX11(source,1), ResolveAuthoredTextureDX11(source,2)};
    if (!reuse || state.maps != maps) g_renderer.context->PSSetShaderResources(10, 3, maps.data());
    if (useHullWaterLight) HullWaterLight::Bind(g_renderer.context.Get());
    state.bound = true; state.shadow = shadow; state.constants = constants; state.maps = maps; state.pixelShader = pixelShader;
    state.vertexShader = vertexShader;
}

inline void BindAuthoredMaterial(const AuthoredMeshSurface& source, const XMMATRIX& world,
    bool townOpaqueRequested = false, bool townStaticVertexRequested = false, bool townReceiverRequested = false,
    bool compactRequested = false, ID3D11Buffer* originalVertices = nullptr,
    const AuthoredMaterialConstants* captured = nullptr)
{
    BindAuthoredMaterialPass(source, world, false, townOpaqueRequested, townStaticVertexRequested, townReceiverRequested,
        compactRequested, originalVertices, captured);
}

inline void RecordTownEarlyDepthDraw(unsigned pass)
{
    const bool sharedSurface = (g_authoredMaterial.townSharedSurfacePs &&
        g_townAuthoredBinding.pixelShader == g_authoredMaterial.townSharedSurfacePs.Get()) ||
        (g_authoredMaterial.townReceiverSharedSurfacePs &&
            g_townAuthoredBinding.pixelShader == g_authoredMaterial.townReceiverSharedSurfacePs.Get());
    if (g_townPerfEnabled && g_townAuthoredBinding.bound &&
        ((g_authoredMaterial.townOpaquePs && g_townAuthoredBinding.pixelShader == g_authoredMaterial.townOpaquePs.Get()) ||
            (g_authoredMaterial.townReceiverOpaquePs && g_townAuthoredBinding.pixelShader == g_authoredMaterial.townReceiverOpaquePs.Get()) || sharedSurface))
    {
        ++g_townPerf.earlyDepthDraws[pass];
        if (g_renderWaterClip.x != 0.0f) ++g_townPerf.earlyDepthUnderwaterViolations;
        if (sharedSurface) ++g_townSharedSurfaceDraws;
    }
}

inline void EndAuthoredMaterial()
{
    if(!g_townAuthoredCaptureOnly)ShipStormRig::Disable();
    if (g_townAuthoredBinding.scoped) return;
    if (g_townAuthoredBinding.compactColor)
    {
        ID3D11Buffer* empty = nullptr;
        g_renderer.context->VSSetConstantBuffers(13, 1, &empty);
        ID3D11Buffer* vb = g_townAuthoredBinding.compactOriginalVertices;
        const UINT stride = sizeof(Vertex), offset = 0;
        g_renderer.context->IASetVertexBuffers(0, 1, &vb, &stride, &offset);
        ++TownCompactVertex::counts[g_authoredMaterial.reflectionPass ? 1u : 0u].restores;
    }
    g_renderer.context->IASetInputLayout(g_renderer.inputLayout.Get());
    g_renderer.context->VSSetShader(g_renderer.meshVs.Get(), nullptr, 0);
    g_renderer.context->PSSetShader(g_renderer.meshPs.Get(), nullptr, 0);
    ID3D11ShaderResourceView* maps[3]{};
    g_renderer.context->PSSetShaderResources(10, 3, maps);
    ID3D11SamplerState* noSampler = nullptr;
    g_renderer.context->PSSetSamplers(3, 1, &noSampler);
    ID3D11Buffer* empty = nullptr;
    const UINT zero = 0;
    g_renderer.context->IASetVertexBuffers(1, 1, &empty, &zero, &zero);
    g_renderer.context->VSSetConstantBuffers(4, 1, &empty);
    g_renderer.context->PSSetConstantBuffers(4, 1, &empty);
    g_townAuthoredBinding = {};
}

// Only explicit, uninterrupted static town draw runs opt into retained state.
// Flush before another object's draw and at every pass exit. No cross-pass or
// global D3D state assumptions, and no changes to draw order or culling.
class TownAuthoredDrawScope
{
public:
    explicit TownAuthoredDrawScope(bool shadow = false) : shadow_(shadow) {}
    void BeforeObject(bool eligible)
    {
        if (!eligible || !g_townMaterialRunEnabled) Flush();
        else g_townAuthoredBinding.scoped = true;
    }
    void BeforeShadowObject(bool eligible, bool cutout)
    {
        // Solid shadows do not bind an authored material. End the previous
        // cutout run before them, restoring the ordinary shadow VS/null PS.
        if (shadow_ && shadowCutout_ != cutout) Flush();
        shadowCutout_ = cutout;
        BeforeObject(eligible);
    }
    ~TownAuthoredDrawScope() { Flush(); }
private:
    void Flush()
    {
        auto& state = g_townAuthoredBinding;
        const bool bound = state.scoped && state.bound;
        state.scoped = false;
        state.sceneConstantsValid = false;
        if (!bound) return;
        EndAuthoredMaterial();
        if (shadow_)
        {
            g_renderer.context->VSSetShader(g_renderer.shadowVs.Get(), nullptr, 0);
            g_renderer.context->PSSetShader(nullptr, nullptr, 0);
        }
    }
    bool shadow_;
    bool shadowCutout_ = false;
};

#include "rendering/lighting/pirate_reflection_budget_assets.h"
#include "resources/town/pirate_town_hlod_assets.h"

inline bool TownAuthoredIndexReuseEnabledCpu()
{
    static const bool enabled=TownEnvironmentFlag(L"PIRATEDX_TOWN_AUTHORED_INDEX_REUSE",false);
    return enabled;
}

// One complete original authored part upload. The synchronous loader and
// incremental town loader share this sink; no partially uploaded mesh escapes.
struct AuthoredMeshPartUploadDx11
{
    const std::filesystem::path* path = nullptr;
    const pirate::town::Asset* asset = nullptr;
    const PirateRender::AuthoredStaticModelPacketView* packets = nullptr;
    const std::vector<std::array<PirateRender::WorldTextureRef, 3>>* textures = nullptr;
    const std::vector<TownModelLod::Part>* lodParts = nullptr;
    std::shared_ptr<const ReflectionBudget::Proxy> reflectionProxy;
    XMFLOAT4 (*emissionForMaterial)(const pirate::town::Material&) = nullptr;
    void (*prepareMesh)(RenderMesh&, const std::vector<Vertex>&,
        const std::vector<AuthoredNormalTangent>&) = nullptr;
    bool physicalLighting = false, shipBreachCutout = false, staticTownBuilding = false;
    bool verifiedHomeportSource = false, reuseAuthoredIndices = false;
    uint64_t verifiedTownSourceSignature = 0;
    pirate::town::Asset* preparedHlod = nullptr;
    std::vector<PirateRender::OwnShipFixtureAuthoredPartCpu>* originalShipFixtureParts = nullptr;
    std::vector<PirateRender::TownNoticeModelPartCpu>* originalTownPreviewParts = nullptr;
    size_t triangles = 0;
    uint64_t reuseOriginal = 0, reuseAliased = 0, reuseChanged = 0, reuseCorners = 0;
    uint64_t indexSourceBytes = 0, indexGpuBytes = 0, index16Parts = 0, index32Parts = 0;
    double indexConversionMs = 0;
};

inline RenderMesh UploadAuthoredMeshPartDx11(AuthoredMeshPartUploadDx11& upload,
    size_t partIndex, TownHlod::Model::MediumMeshPacketIdentity* mediumIdentityOutput = nullptr)
{
    const auto& path=*upload.path;
    const auto& asset=*upload.asset;
    const auto& modelPackets=*upload.packets;
    const auto& textures=*upload.textures;
    const auto& lodParts=*upload.lodParts;
    const auto& reflectionProxy=upload.reflectionProxy;
    const auto emissionForMaterial=upload.emissionForMaterial;
    const auto prepareMesh=upload.prepareMesh;
    const auto physicalLighting=upload.physicalLighting;
    const auto shipBreachCutout=upload.shipBreachCutout;
    const auto staticTownBuilding=upload.staticTownBuilding;
    const auto verifiedHomeportSource=upload.verifiedHomeportSource;
    const auto reuseAuthoredIndices=upload.reuseAuthoredIndices;
    const auto verifiedTownSourceSignature=upload.verifiedTownSourceSignature;
    const auto preparedHlod=upload.preparedHlod;
    const auto originalShipFixtureParts=upload.originalShipFixtureParts;
    const auto originalTownPreviewParts=upload.originalTownPreviewParts;
    const bool captureVerifiedMedium=mediumIdentityOutput!=nullptr;
    auto& triangles=upload.triangles;
    auto& reuseOriginal=upload.reuseOriginal; auto& reuseAliased=upload.reuseAliased;
    auto& reuseChanged=upload.reuseChanged; auto& reuseCorners=upload.reuseCorners;
    auto& indexSourceBytes=upload.indexSourceBytes; auto& indexGpuBytes=upload.indexGpuBytes;
    auto& index16Parts=upload.index16Parts; auto& index32Parts=upload.index32Parts;
    auto& indexConversionMs=upload.indexConversionMs;
    const auto& part = asset.meshes[partIndex];
    auto freshUpload = modelPackets.FreshPart(partIndex);
    auto& packet = freshUpload.Packet();
    TownHlod::Model::MediumMeshPacketIdentity mediumIdentity;
    if (captureVerifiedMedium)
    {
        if (packet.sourcePartName.empty() ||
            packet.vertices.size() > std::numeric_limits<uint32_t>::max() ||
            packet.IndexCount() > std::numeric_limits<uint32_t>::max())
            throw std::runtime_error("Verified town medium packet identity is incomplete");
        mediumIdentity.ordinal = partIndex;
        mediumIdentity.sourcePartName = packet.sourcePartName;
        mediumIdentity.sourceMaterialName = packet.sourceMaterialName;
        mediumIdentity.vertexCount = static_cast<uint32_t>(packet.vertices.size());
        mediumIdentity.sourceIndexCount = static_cast<uint32_t>(packet.IndexCount());
        mediumIdentity.materialIndex = packet.materialIndex;
        mediumIdentity.nameFnv64 = PirateRender::AuthoredPacketNameFnv64(packet);
        mediumIdentity.packetFnv64 = PirateRender::AuthoredPacketGeometryFnv64(packet);
        mediumIdentity.materialFnv64 = PirateRender::AuthoredPacketMaterialFnv64(packet);
    }
    triangles += packet.sourceIndexCount / 3;
    const auto& material = asset.materials[packet.materialIndex];
    auto& vertices = packet.vertices;
    auto& basis = packet.basis;
    RenderMesh mesh;
    mesh.reflectionProxy = (staticTownBuilding || packet.sourcePartName.rfind("static_",0)==0) ? reflectionProxy : nullptr;
    mesh.vertexCount = static_cast<UINT>(vertices.size());
    mesh.indexCount = static_cast<UINT>(packet.sourceIndexCount);
    mesh.indexFormat = DXGI_FORMAT_R32_UINT;
    mesh.localBoundsCenter = {
        (packet.boundsMin[0] + packet.boundsMax[0]) * 0.5f,
        (packet.boundsMin[1] + packet.boundsMax[1]) * 0.5f,
        (packet.boundsMin[2] + packet.boundsMax[2]) * 0.5f};
    mesh.localBoundsMinY = packet.boundsMin[1];
    mesh.localBoundsMaxY = packet.boundsMax[1];
    float radiusSq = 0.0f;
    for (const auto& vertex : vertices)
    {
        const float x = vertex.position.x - mesh.localBoundsCenter.x;
        const float y = vertex.position.y - mesh.localBoundsCenter.y;
        const float z = vertex.position.z - mesh.localBoundsCenter.z;
        radiusSq = std::max(radiusSq, x*x + y*y + z*z);
    }
    mesh.localBoundsRadius = std::sqrt(radiusSq);
    D3D11_BUFFER_DESC buffer{};
    buffer.Usage = D3D11_USAGE_IMMUTABLE;
    buffer.ByteWidth = static_cast<UINT>(vertices.size() * sizeof(Vertex));
    buffer.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    D3D11_SUBRESOURCE_DATA data{};
    data.pSysMem = vertices.data();
    ThrowIfFailed(g_renderer.device->CreateBuffer(&buffer, &data, &mesh.vertexBuffer), "Authored vertex upload failed");
    if(TownPixelCostProbe::requested && staticTownBuilding && !prepareMesh)
        TownPixelCostProbe::Upload(mesh.vertexBuffer.Get(),data.pSysMem,buffer.ByteWidth);
    // A PTOWN vertex stores every variable shader input (position, normal,
    // tangent/handedness and UV). Color and flags are constant within this
    // part above. Full-byte corner proof preserves both uploaded streams;
    // index/triangle order stays identical. No VS VertexID is consumed.
    TownVertexIndexReuse::IndexedPlan<uint32_t> aliasPlan;
    if (reuseAuthoredIndices && staticTownBuilding && !prepareMesh && verifiedHomeportSource)
    {
        aliasPlan = TownVertexIndexReuse::Prepare(part.vertices, part.indices);
        reuseOriginal += aliasPlan.stats.originalReferenced;
        reuseAliased += aliasPlan.stats.aliasedReferenced;
        reuseChanged += aliasPlan.stats.changedIndices;
        reuseCorners += aliasPlan.stats.comparedCorners;
    }
    const auto& uploadIndices = aliasPlan.indices.empty() ? part.indices : aliasPlan.indices;
    const auto* uploadIndexData = aliasPlan.indices.empty() ? packet.sourceIndices : aliasPlan.indices.data();
    std::vector<uint16_t> packedIndices;
    const auto indexStart = g_townPerfEnabled ? TownPerfClock::now() : TownPerfClock::time_point{};
    const bool use16 = staticTownBuilding && !prepareMesh &&
        pirate::town::TryPackTownIndices16(uploadIndices, packedIndices);
    if (g_townPerfEnabled) indexConversionMs +=
        std::chrono::duration<double, std::milli>(TownPerfClock::now() - indexStart).count();
    mesh.indexFormat = use16 ? DXGI_FORMAT_R16_UINT : DXGI_FORMAT_R32_UINT;
    buffer.ByteWidth = static_cast<UINT>(packet.sourceIndexCount * (use16 ? sizeof(uint16_t) : sizeof(uint32_t)));
    buffer.BindFlags = D3D11_BIND_INDEX_BUFFER;
    data.pSysMem = use16 ? static_cast<const void*>(packedIndices.data()) : static_cast<const void*>(uploadIndexData);
    ThrowIfFailed(g_renderer.device->CreateBuffer(&buffer, &data, &mesh.indexBuffer), "Authored index upload failed");
    // Witness only this ACTUAL successful fresh VB/IB product. Copies
    // retain the pair; LOD/callback buffer overrides cannot match it. This
    // never retags a native logical decode or certifies a full F5 census.
    mesh.originalBufferFactory = freshUpload.Factory();
    mesh.originalBufferPair = std::make_shared<const RenderMesh::OriginalBufferPair>(
        RenderMesh::OriginalBufferPair{mesh.originalBufferFactory.allocation,
            mesh.vertexBuffer,mesh.indexBuffer});
    if(TownPixelCostProbe::requested && staticTownBuilding && !prepareMesh)
        TownPixelCostProbe::Upload(mesh.indexBuffer.Get(),data.pSysMem,buffer.ByteWidth);
    if(!lodParts.empty() && lodParts[partIndex].indices.size()<part.indices.size())
    {
        const auto& lod=lodParts[partIndex];std::vector<uint16_t> lodPacked;
        if(!use16 || pirate::town::TryPackTownIndices16(lod.indices,lodPacked))
        {
            D3D11_BUFFER_DESC desc=buffer;desc.ByteWidth=static_cast<UINT>(lod.indices.size()*(use16?2:4));
            D3D11_SUBRESOURCE_DATA initial{};initial.pSysMem=use16?static_cast<const void*>(lodPacked.data()):static_cast<const void*>(lod.indices.data());
            if(SUCCEEDED(g_renderer.device->CreateBuffer(&desc,&initial,&mesh.townLodIndexBuffer)))
            {mesh.townLodIndexCount=static_cast<UINT>(lod.indices.size());mesh.townLodSourceError=lod.error;mesh.townLodSourceIndexBuffer=mesh.indexBuffer;++TownModelLod::partsUploaded;}
            else ++TownModelLod::uploadFailures;
        }
    }
    indexSourceBytes += packet.sourceIndexCount * sizeof(uint32_t);
    indexGpuBytes += buffer.ByteWidth;
    if (use16) ++index16Parts; else ++index32Parts;
    auto surface = std::make_shared<AuthoredMeshSurface>();
    surface->townBuilding = staticTownBuilding;
    surface->baseAlpha = packet.baseFactor[3];
    // Upload above sets every vertex flag to zero; callbacks must opt out.
    // Base textures use LoadTexture(kind=0), an UNORM SRV, so alpha >= 0.
    surface->townStaticZeroFlags = staticTownBuilding && !prepareMesh;
    surface->localBoundsMinimum = {packet.boundsMin[0], packet.boundsMin[1], packet.boundsMin[2]};
    surface->localBoundsMaximum = {packet.boundsMax[0], packet.boundsMax[1], packet.boundsMax[2]};
    surface->sourceName = packet.sourcePartName;
    surface->originalAsset77b = packet.originalAsset77b;
    surface->originalPartOrdinal77b = packet.originalPartOrdinal77b;
    surface->worldTextures = textures[packet.materialIndex];
    surface->physicalLighting = physicalLighting;
    surface->shipBreachCutout = shipBreachCutout && packet.sourcePartName.rfind("static_", 0) == 0;
    surface->shipTimberWeathering = PirateRender::AuthoredShipTimberMaterialCpu(packet.sourceMaterialName);
    surface->shipRopeWeathering = shipBreachCutout &&
        (packet.sourceMaterialName == "Boarding hemp rope" || packet.sourceMaterialName == "Rigging");
    surface->thinGlass = packet.thinGlass;
    surface->surface = {packet.surface[0], packet.surface[1], packet.surface[2], packet.surface[3]};
    if (emissionForMaterial) surface->emission = emissionForMaterial(material);
    TownShadowPositionReuse::Prepare(*surface, vertices, part.indices, g_renderer.device.Get(),
        !preparedHlod && verifiedHomeportSource && verifiedTownSourceSignature != 0);
    D3D11_BUFFER_DESC vb{};
    vb.ByteWidth = static_cast<UINT>(basis.size() * sizeof(AuthoredNormalTangent));
    vb.Usage = D3D11_USAGE_IMMUTABLE;
    vb.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    D3D11_SUBRESOURCE_DATA initial{};
    initial.pSysMem = basis.data();
    ThrowIfFailed(g_renderer.device->CreateBuffer(&vb, &initial, &surface->normalTangentBuffer), "Authored normal/tangent upload failed");
    if(TownPixelCostProbe::requested && staticTownBuilding && !prepareMesh)
        TownPixelCostProbe::Upload(surface->normalTangentBuffer.Get(),initial.pSysMem,vb.ByteWidth);
    if (staticTownBuilding && !prepareMesh)
        TownCompactVertex::Prepare(mesh, surface, vertices, basis, part.indices, initial, path,
            verifiedHomeportSource && verifiedTownSourceSignature != 0);
    mesh.authoredSurface = std::move(surface);
    if (g_townSoftwareOcclusionEnabled && staticTownBuilding && !prepareMesh &&
        packet.baseFactor[3] == 1.f && !mesh.authoredSurface->thinGlass && packet.surface[3] == 0.f)
    {
        // Retain a few actual large opaque triangles, never fill a whole
        // mesh bounding box (which could cover doors and windows).
        std::vector<std::pair<float, MeshColliderTriangle>> candidates;
        for (size_t i=0;i+2<part.indices.size();i+=3)
        {
            const auto a=vertices[part.indices[i]].position;
            const auto b=vertices[part.indices[i+1]].position;
            const auto c=vertices[part.indices[i+2]].position;
            const auto cross=XMVector3Cross(XMVectorSubtract(XMLoadFloat3(&b),XMLoadFloat3(&a)),
                XMVectorSubtract(XMLoadFloat3(&c),XMLoadFloat3(&a)));
            const float area=XMVectorGetX(XMVector3Length(cross))*.5f;
            if (std::isfinite(area) && area>8.f) candidates.push_back({area,{a,b,c}});
        }
        const size_t count=std::min<size_t>(8,candidates.size());
        std::partial_sort(candidates.begin(),candidates.begin()+count,candidates.end(),
            [](const auto& a,const auto& b){return a.first>b.first;});
        if(count)
        {
            auto occluder=std::make_shared<TownOccluderGeometry>();
            for(size_t i=0;i<count;++i) occluder->triangles.push_back(candidates[i].second);
            occluder->sourceVertices=mesh.vertexBuffer;occluder->sourceIndices=mesh.indexBuffer;
            mesh.townOccluder=std::move(occluder);
        }
    }
    if (prepareMesh) {
        if(packet.sourcePartName.rfind("sail_",0)==0) {
            auto preparation=std::make_shared<AuthoredMeshSurface>(*mesh.authoredSurface);
            preparation->rigPreparationIndices=std::make_shared<const std::vector<std::uint32_t>>(part.indices);
            mesh.authoredSurface=std::move(preparation);
        }
        prepareMesh(mesh, vertices, basis);
        if(mesh.authoredSurface && mesh.authoredSurface->rigPreparationIndices) {
            auto published=std::make_shared<AuthoredMeshSurface>(*mesh.authoredSurface);
            published->rigPreparationIndices.reset();mesh.authoredSurface=std::move(published);
        }
    }
    if(originalShipFixtureParts)
    {
        if(mesh.indexFormat!=DXGI_FORMAT_R32_UINT)
            throw std::runtime_error("OwnShip authored fixture changed original R32 index storage.");
        originalShipFixtureParts->push_back(PirateRender::CaptureOwnShipFixtureAuthoredPartCpu(packet,mesh));
    }
    if(originalTownPreviewParts)
    {
        const auto& emission=mesh.authoredSurface->emission;
        auto retained=PirateRender::BuildTownNoticeModelPartCpu(packet,uploadIndices,
            {emission.x,emission.y,emission.z,emission.w},use16,packedIndices);
        if(!mesh.vertexBuffer || !mesh.indexBuffer || !mesh.authoredSurface->normalTangentBuffer ||
            mesh.indexFormat!=(use16?DXGI_FORMAT_R16_UINT:DXGI_FORMAT_R32_UINT) ||
            mesh.vertexCount!=retained.packet.vertices.size() || mesh.indexCount!=retained.packet.ownedIndices.size() ||
            std::memcmp(&mesh.localBoundsCenter,&retained.bounds.center,sizeof(mesh.localBoundsCenter)) ||
            mesh.localBoundsRadius!=retained.bounds.radius || mesh.localBoundsMinY!=retained.bounds.minY ||
            mesh.localBoundsMaxY!=retained.bounds.maxY)
            throw std::runtime_error("Town preview CPU source differs from its actual upload.");
        originalTownPreviewParts->push_back(std::move(retained));
    }
    if(preparedHlod && TownHlod::mergeRequested)
    {
        auto retained=std::make_shared<TownHlod::Geometry>();
        retained->vertices=std::move(vertices);retained->basis=std::move(basis);retained->indices=part.indices;
        mesh.townHlodGeometry=std::move(retained);
    }
    if (mediumIdentityOutput) *mediumIdentityOutput=std::move(mediumIdentity);
    return mesh;
}

inline std::vector<RenderMesh> LoadAuthoredMeshes(const std::filesystem::path& path,
    XMFLOAT4 (*emissionForMaterial)(const pirate::town::Material&) = nullptr, bool physicalLighting = false,
    bool shipBreachCutout = false,
    void (*prepareMesh)(RenderMesh&, const std::vector<Vertex>&,
        const std::vector<AuthoredNormalTangent>&) = nullptr, bool staticTownBuilding = false,
    pirate::town::TextureLibrary* sharedTextures = nullptr, uint64_t verifiedTownSourceSignature = 0,
    bool verifiedHomeportSource = false, pirate::town::Asset* preparedHlod = nullptr,
    TownHlod::Model* mediumPacketOwner = nullptr,
    std::vector<PirateRender::OwnShipFixtureAuthoredPartCpu>* originalShipFixtureParts = nullptr,
    std::vector<PirateRender::TownNoticeModelPartCpu>* originalTownPreviewParts = nullptr,
    std::shared_ptr<const PirateRender::AuthoredAssetSourceCpu77b>* cpuOutput77l = nullptr,
    PirateRender::VerifiedDecodedSourceCpu77e* verifiedDecoded = nullptr)
{
    if(cpuOutput77l)cpuOutput77l->reset();
    if(originalTownPreviewParts && (!originalTownPreviewParts->empty() || !physicalLighting ||
        !staticTownBuilding || shipBreachCutout || prepareMesh || preparedHlod || mediumPacketOwner || originalShipFixtureParts))
        throw std::runtime_error("Town preview retention needs the complete original static physical loader.");
    if(originalShipFixtureParts && (!originalShipFixtureParts->empty() || !physicalLighting ||
        emissionForMaterial || shipBreachCutout || prepareMesh || staticTownBuilding || sharedTextures ||
        verifiedTownSourceSignature || verifiedHomeportSource || preparedHlod || mediumPacketOwner))
        throw std::runtime_error("OwnShip source retention requires the original unbatched physical loader.");
    const auto loadStart = g_townPerfEnabled ? TownPerfClock::now() : TownPerfClock::time_point{};
    std::shared_ptr<const ReflectionBudget::Proxy> reflectionProxy;
    const pirate::town::FrozenNearSourceEvidence* frozenNearSource=nullptr;
    TownPerfClock::time_point batchStart{};
    const auto originalModel77i = PirateRender::LoadAuthoredStaticModelOriginalCpu77i(
        path, preparedHlod, verifiedTownSourceSignature,
        [&](const pirate::town::Asset&) {
            frozenNearSource=verifiedDecoded?verifiedDecoded->Evidence(path,verifiedTownSourceSignature):nullptr;
            reflectionProxy = !preparedHlod && ((staticTownBuilding && !prepareMesh) ||
                (shipBreachCutout && !prepareMesh && path.stem()==L"adventurer_unarmed")) ? ReflectionBudget::LoadProxy(path,frozenNearSource,verifiedTownSourceSignature) : nullptr;
        },
        [&] {
            batchStart = g_townPerfEnabled ? TownPerfClock::now() : TownPerfClock::time_point{};
        },
        [&] { return staticTownBuilding && !prepareMesh && g_townBatchEnabled && !preparedHlod; },
        [&](pirate::town::Asset& decodedAsset77i, pirate::town::TownBatchProductionCpu77i& production77i) {
            pirate::town::BatchStaticTownMeshes(decodedAsset77i,
                TownStaticOpeningBatchSignature(verifiedTownSourceSignature), &production77i);
        },
        [&] { return staticTownBuilding && !prepareMesh &&
            verifiedHomeportSource && verifiedTownSourceSignature; },verifiedDecoded);
    const size_t originalParts = originalModel77i.production.originalParts;
    const auto& originalAsset77b = originalModel77i.originalSource;
    const auto& asset = originalModel77i.Asset();
    const PirateRender::AuthoredStaticModelPacketView modelPackets(asset,originalAsset77b);
    const double batchMs = g_townPerfEnabled ?
        std::chrono::duration<double, std::milli>(TownPerfClock::now() - batchStart).count() : 0.0;
    size_t triangles = 0;
    const bool reuseAuthoredIndices = TownAuthoredIndexReuseEnabledCpu();
    uint64_t reuseOriginal = 0, reuseAliased = 0, reuseChanged = 0, reuseCorners = 0;
    uint64_t indexSourceBytes = 0, indexGpuBytes = 0, index16Parts = 0, index32Parts = 0;
    double indexConversionMs = 0.0;
    pirate::town::TextureLibrary localTextures(g_renderer.device.Get());
    auto& textureLibrary = sharedTextures ? *sharedTextures : localTextures;
    std::map<std::string, PirateRender::WorldTextureRef> cache;
    std::vector<std::array<PirateRender::WorldTextureRef, 3>> textures(asset.materials.size());
    for (size_t i = 0; i < asset.materials.size(); ++i)
        for (uint32_t kind = 0; kind < 3; ++kind)
            if (!asset.materials[i].textures[kind].empty())
            {
                const auto& filename = asset.materials[i].textures[kind];
                const auto key = std::to_string(kind) + ":" + filename;
                auto found = cache.find(key);
                if (found == cache.end())
                {
                    PirateRender::WorldTextureRef loaded;
                    if (staticTownBuilding || sharedTextures)
                        loaded = textureLibrary.load(asset.directory / std::filesystem::u8path(filename), kind);
                    else
                    {
                        std::shared_ptr<const pirate::town::TexturePtexSourceCpu75b> source75b;
                        auto view = pirate::town::LoadTexture(g_renderer.device.Get(),
                            asset.directory / std::filesystem::u8path(filename), kind,
                            &source75b, textureLibrary.sourceBudget75b());
                        loaded = PirateRenderDX11::OwnWorldTexture(g_renderer.device.Get(),
                            std::move(view), kind, std::move(source75b));
                    }
                    found = cache.emplace(key, std::move(loaded)).first;
                }
                textures[i][kind] = found->second;
                if(TownPixelCostProbe::requested && staticTownBuilding)
                    TownPixelCostProbe::Texture(PirateRenderDX11::ResolveWorldTextureView(
                        found->second,g_renderer.device.Get(),kind),asset.directory/std::filesystem::u8path(filename),kind);
            }
    std::vector<RenderMesh> result;
    const bool captureVerifiedMedium = mediumPacketOwner && preparedHlod &&
        staticTownBuilding && !prepareMesh && verifiedHomeportSource &&
        verifiedTownSourceSignature != 0 &&
        mediumPacketOwner->mediumSource.VerifiedSource(verifiedTownSourceSignature);
    std::vector<TownHlod::Model::MediumMeshPacketIdentity> mediumPackets;
    if (captureVerifiedMedium) mediumPackets.reserve(modelPackets.PartCount());
    const auto lodParts = staticTownBuilding && !prepareMesh && !preparedHlod ? TownModelLod::Load(asset,path) : std::vector<TownModelLod::Part>{};
    AuthoredMeshPartUploadDx11 upload;
    upload.path=&path; upload.asset=&asset; upload.packets=&modelPackets;
    upload.textures=&textures; upload.lodParts=&lodParts; upload.reflectionProxy=reflectionProxy;
    upload.emissionForMaterial=emissionForMaterial; upload.prepareMesh=prepareMesh;
    upload.physicalLighting=physicalLighting; upload.shipBreachCutout=shipBreachCutout;
    upload.staticTownBuilding=staticTownBuilding; upload.verifiedHomeportSource=verifiedHomeportSource;
    upload.reuseAuthoredIndices=reuseAuthoredIndices; upload.verifiedTownSourceSignature=verifiedTownSourceSignature;
    upload.preparedHlod=preparedHlod; upload.originalShipFixtureParts=originalShipFixtureParts;
    upload.originalTownPreviewParts=originalTownPreviewParts;
    for (size_t partIndex = 0; partIndex < modelPackets.PartCount(); ++partIndex)
    {
        TownHlod::Model::MediumMeshPacketIdentity identity;
        result.push_back(UploadAuthoredMeshPartDx11(upload,partIndex,captureVerifiedMedium?&identity:nullptr));
        if (captureVerifiedMedium) mediumPackets.push_back(std::move(identity));
    }
    triangles=upload.triangles;
    reuseOriginal=upload.reuseOriginal; reuseAliased=upload.reuseAliased;
    reuseChanged=upload.reuseChanged; reuseCorners=upload.reuseCorners;
    indexSourceBytes=upload.indexSourceBytes; indexGpuBytes=upload.indexGpuBytes;
    index16Parts=upload.index16Parts; index32Parts=upload.index32Parts;
    indexConversionMs=upload.indexConversionMs;
    if (mediumPacketOwner)
    {
        mediumPacketOwner->mediumMeshPackets.clear();
        mediumPacketOwner->verifiedOriginalSourceSignature = 0;
        if (captureVerifiedMedium && mediumPackets.size() == result.size())
        {
            mediumPacketOwner->mediumMeshPackets = std::move(mediumPackets);
            mediumPacketOwner->verifiedOriginalSourceSignature =
                verifiedTownSourceSignature;
        }
    }
    if (staticTownBuilding) TownPerformanceAsset(path, originalParts, result.size(), triangles, batchMs,
        g_townPerfEnabled ? std::chrono::duration<double, std::milli>(TownPerfClock::now() - loadStart).count() : 0.0);
    if (staticTownBuilding && g_townPerfEnabled)
    {
        static std::ofstream stream(TownPerformanceDirectory() / "index_uploads.csv");
        static bool header = false;
        if (!header)
        {
            stream << "asset,batch_profile,r16_parts,r32_parts,source_index_bytes,gpu_index_bytes,conversion_ms,reuse_original,reuse_aliased,reuse_changed,reuse_proven_corners\n";
            header = true;
        }
        stream << path.filename().u8string() << ',' << pirate::town::GetTownBatchParameters().profile << ','
            << index16Parts << ',' << index32Parts << ',' << indexSourceBytes << ',' << indexGpuBytes << ','
            << indexConversionMs << ',' << reuseOriginal << ',' << reuseAliased << ',' << reuseChanged << ',' << reuseCorners << '\n';
        stream.flush();
    }
    std::shared_ptr<PirateRender::OriginalTownHlodSourceFamilyCpu77l> source77l;
    std::shared_ptr<const PirateRender::AuthoredAssetSourceCpu77b> medium77l,far77l;
    bool farSinkSucceeded77l=false;
    PirateRender::ProduceOriginalTownHlodSourceBranchCpu77l(
        TownHlod::requested,staticTownBuilding,prepareMesh!=nullptr,preparedHlod!=nullptr,
        asset,result.size(),
        [&] {
            auto model=std::make_shared<TownHlod::Model>();
            source77l=PirateRender::BeginOriginalTownHlodSourceCpu77l(originalAsset77b);
            return model;
        },
        [&](const auto& model,bool farInput) {
            return TownHlod::Read(path,farInput?model->farError:model->error,farInput,
                farInput?nullptr:&model->mediumSource,frozenNearSource,verifiedTownSourceSignature);
        },
        [](const auto& model,const auto& groupBounds) {
            model->center=groupBounds.center;model->radius=groupBounds.radius;
        },
        [&](const auto& model,pirate::town::Asset& candidate,bool farInput) {
            if(farInput)
                model->farMeshes=LoadAuthoredMeshes(path,emissionForMaterial,physicalLighting,shipBreachCutout,nullptr,true,
                    &textureLibrary,verifiedTownSourceSignature,verifiedHomeportSource,&candidate,nullptr,nullptr,nullptr,&far77l);
            else
                model->meshes=LoadAuthoredMeshes(path,emissionForMaterial,physicalLighting,shipBreachCutout,nullptr,true,
                    &textureLibrary,verifiedTownSourceSignature,verifiedHomeportSource,&candidate,model.get(),nullptr,nullptr,&medium77l);
        },
        [](const auto& model) {
            if(model->verifiedOriginalSourceSignature && model->mediumMeshPackets.size()!=model->meshes.size())
                throw std::runtime_error("Verified town medium packet order differs from DX11 meshes");
        },
        []{return TownHlod::farRequested;},
        [&]{farSinkSucceeded77l=true;++TownHlod::farLoaded;},
        [&](const std::exception& e) {
            ++TownHlod::farFailed;OutputDebugStringA(e.what());
            WriteRuntimeDiagnostic("town_hlod_far_fallback",path.u8string()+": "+e.what());
        },
        [&](size_t i,const auto& model) {
            result[i].townHlod=model;
            if(source77l)source77l->replaceableOrdinals.push_back(i); // Reserved optional trace; no allocation here.
        },
        [&](const auto& model) {
            if(source77l && medium77l)
            {
                try
                {
                    source77l->medium=medium77l;source77l->farInput=far77l;
                    source77l->mediumIdentity=model->mediumSource;
                    source77l->bounds={model->center,model->radius};
                    source77l->error=model->error;source77l->farError=model->farError;
                    source77l->farRequested=TownHlod::farRequested;
                    source77l->farSinkSucceeded=farSinkSucceeded77l;
                    source77l->completion=PirateRender::OriginalTownHlodSourceCompletionCpu77l::OriginalDx11Model;
                    model->originalCpuSource77l=PirateRender::FinishOriginalTownHlodSourceCpu77l(std::move(source77l));
                }
                catch(const std::bad_alloc&){source77l.reset();} // Optional CPU parent cannot change original GPU success.
            }
            ++TownHlod::loaded;
            WriteRuntimeDiagnostic("town_hlod_loaded",path.u8string()+" medium="+std::to_string(model->meshes.size())+
                " far="+std::to_string(model->farMeshes.size()));
        },
        [&](const std::exception& e) {
            ++TownHlod::failed;OutputDebugStringA(e.what());
            WriteRuntimeDiagnostic("town_hlod_fallback",path.u8string()+": "+e.what());
        });
    if(cpuOutput77l)*cpuOutput77l=originalAsset77b; // Only after this ACTUAL successful complete GPU sink.
    return result;
}

// Depth-only alpha cutout uses the same base factor, UV and cutoff as color.
inline const std::string kAuthoredShadowShader = std::string(kShipBreachCutoutShader) + R"(
cbuffer CameraConstants : register(b0)
{
    matrix world;
    matrix view;
    matrix projection;
    matrix lightViewProjection;
};
cbuffer AuthoredMaterial : register(b4)
{
    matrix normalWorld;
    float4 surface;
    float4 maps;
    float4 emission;
    float4 authoredPass;
    float4 authoredBreaches[4];
    float4 authoredWashGrid;
    float4 authoredWashSamples[36];
    float4 authoredDeckWashGrid;
    float4 authoredDeckWashCells[153];
};
Texture2D baseMap : register(t10);
SamplerState materialSampler : register(s3);
struct VSIn { float3 position : POSITION; float4 color : COLOR; float2 uv : TEXCOORD0; };
struct VSOut { float4 position : SV_POSITION; float alpha : COLOR0; float2 uv : TEXCOORD0; float3 localPosition : TEXCOORD1; };
VSOut VSMain(VSIn input)
{
    VSOut output;
    output.position = mul(mul(float4(input.position, 1), world), lightViewProjection);
    output.localPosition = input.position;
    output.alpha = input.color.a;
    output.uv = input.uv;
    return output;
}
void PSMain(VSOut input)
{
    ClipShipBreaches(input.localPosition, authoredBreaches);
    float alpha = input.alpha;
    if (maps.x > 0.5f) alpha *= baseMap.Sample(materialSampler, input.uv).a;
    clip(alpha - surface.w);
}
)";

inline void InitializeAuthoredShadowShaders(ID3DBlob* vs, ID3DBlob* ps)
{
    ThrowIfFailed(g_renderer.device->CreateVertexShader(vs->GetBufferPointer(), vs->GetBufferSize(),
        nullptr, &g_authoredMaterial.shadowVs), "Authored shadow VS creation failed");
    ThrowIfFailed(g_renderer.device->CreatePixelShader(ps->GetBufferPointer(), ps->GetBufferSize(),
        nullptr, &g_authoredMaterial.shadowPs), "Authored shadow PS creation failed");
}

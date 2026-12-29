#pragma once
#include "pirate_render_authored_draw_packet.h"

// The late water-query consumer is defined later in the legacy render TU.
bool StaticMeshBridgeReflectionConsumerActive();

namespace WorldAuthoredDrawDX11
{
// A single synchronous packet has one backend-local geometry pin. Keep the
// ordinal explicit so this draw uses the same packet contract as the town run
// and the strict DX12 preview without retaining a scene Object past the draw.
struct GeometryPin
{
    ComPtr<ID3D11Buffer> vertices, basis, indices;
};

inline bool ImmutableBuffer(ID3D11Buffer* buffer, UINT bind, UINT minimumBytes)
{
    if (!buffer) return false;
    D3D11_BUFFER_DESC desc{};
    buffer->GetDesc(&desc);
    if (desc.Usage != D3D11_USAGE_IMMUTABLE || (desc.BindFlags & bind) != bind ||
        desc.ByteWidth < minimumBytes) return false;
    ComPtr<ID3D11Device> owner;
    buffer->GetDevice(&owner);
    return owner.Get() == g_renderer.device.Get();
}

inline bool MutableConstantBuffer(ID3D11Buffer* buffer, UINT minimumBytes)
{
    if (!buffer) return false;
    D3D11_BUFFER_DESC desc{};
    buffer->GetDesc(&desc);
    if (desc.Usage != D3D11_USAGE_DEFAULT ||
        (desc.BindFlags & D3D11_BIND_CONSTANT_BUFFER) == 0 ||
        desc.ByteWidth < minimumBytes) return false;
    ComPtr<ID3D11Device> owner;
    buffer->GetDevice(&owner);
    return owner.Get() == g_renderer.device.Get();
}

inline bool Eligible(const Object& object, bool formalExploration)
{
    if (!formalExploration || g_game.flow != GameFlow::Playing ||
        g_game.scene != SceneKind::WorldMap || g_authoredMaterial.reflectionPass ||
        StaticMeshBridgeReflectionConsumerActive() || g_renderWaterClip.x != 0.0f ||
        g_townMaterialDiagnostic != 0 || TownPixelCostProbe::requested ||
        g_townAuthoredCaptureOnly || g_townAuthoredBinding.scoped || g_townAuthoredBinding.bound)
        return false;
    const auto& mesh = object.mesh;
    const auto& source = mesh.authoredSurface;
    if (!source || source->townBuilding || !source->physicalLighting ||
        source->baseAlpha != 1.0f || source->surface.w != 0.0f ||
        source->thinGlass || source->shipBreachCutout ||
        source->shipTimberWeathering || source->shipRopeWeathering ||
        source->townCompact || source->stormRig || source->sourceName.rfind("ladder_", 0) == 0 ||
        source->textures[0] || source->textures[1] || source->textures[2] ||
        mesh.townLodIndexBuffer || mesh.goldenwakePerformanceIndexBuffer ||
        mesh.reflectionProxy || mesh.goldenwakeStaticZeroSailFlags ||
        object.collisionOnly || object.useWorldOverride || object.windResponsive ||
        object.foliageSurface || object.softWaterParticle || object.waterSpray ||
        object.explosionTransparent || object.alphaBlended || object.additiveBlended ||
        object.firstPersonViewmodel || object.renderAfterWeather ||
        object.stylizedEffectKind != 0.0f || object.sailFill != 0.0f ||
        object.sailOpen != 1.0f || object.foliageWindPhase != 0.0f ||
        object.effectAge != 0.0f || object.effectSeed != 0.0f ||
        object.effectOpacity != 1.0f)
        return false;
    return true;
}

// False means that the original DrawObject must run. Every rejection occurs
// before DrawIndexed, so a rejected packet cannot have written scene depth.
inline bool TryDraw(const Object& object, const XMMATRIX& view,
    const XMMATRIX& projection, bool formalExploration)
{
    if (!Eligible(object, formalExploration) || !g_renderer.device || !g_renderer.context ||
        !g_renderer.constants || !g_authoredMaterial.constants ||
        !g_authoredMaterial.vs || !g_authoredMaterial.ps ||
        !g_authoredMaterial.layout || !g_authoredMaterial.sampler)
        return false;

    const auto& mesh = object.mesh;
    const auto& source = *mesh.authoredSurface;
    // LoadAuthoredMeshes uses R32 for non-town PTOWN parts. Reject any later
    // alternate index stream rather than infer its capacity from a source IB.
    const MeshIndexBinding binding = ResolveMeshIndexBinding(mesh);
    if (binding.buffer != mesh.indexBuffer.Get() || binding.format != DXGI_FORMAT_R32_UINT ||
        mesh.indexFormat != DXGI_FORMAT_R32_UINT || !mesh.vertexCount ||
        !mesh.indexCount || mesh.indexCount % 3 ||
        mesh.vertexCount > UINT_MAX / sizeof(Vertex) ||
        mesh.vertexCount > UINT_MAX / sizeof(AuthoredNormalTangent) ||
        mesh.indexCount > UINT_MAX / sizeof(std::uint32_t) ||
        !ImmutableBuffer(mesh.vertexBuffer.Get(), D3D11_BIND_VERTEX_BUFFER,
            mesh.vertexCount * sizeof(Vertex)) ||
        !ImmutableBuffer(source.normalTangentBuffer.Get(), D3D11_BIND_VERTEX_BUFFER,
            mesh.vertexCount * sizeof(AuthoredNormalTangent)) ||
        !ImmutableBuffer(binding.buffer, D3D11_BIND_INDEX_BUFFER,
            mesh.indexCount * sizeof(std::uint32_t)) ||
        !MutableConstantBuffer(g_renderer.constants.Get(), sizeof(ConstantBuffer)) ||
        !MutableConstantBuffer(g_authoredMaterial.constants.Get(),
            sizeof(PirateRender::AuthoredMaterialConstants)))
        return false;

    // The enclosing world pass supplies b0 and has already called
    // TownAuthoredDrawScope::BeforeObject(false). Do not silently replace
    // another pass's constants or draw under a visibility predicate.
    ComPtr<ID3D11Buffer> vsB0, psB0;
    g_renderer.context->VSGetConstantBuffers(0, 1, &vsB0);
    g_renderer.context->PSGetConstantBuffers(0, 1, &psB0);
    ComPtr<ID3D11Predicate> predicate;
    BOOL predicateValue = FALSE;
    g_renderer.context->GetPredication(&predicate, &predicateValue);
    if (vsB0.Get() != g_renderer.constants.Get() ||
        psB0.Get() != g_renderer.constants.Get() || predicate)
        return false;

    PirateRender::AuthoredOpaqueDrawPacket packet{};
    packet.textures = source.worldTextures;
    packet.indexCount = mesh.indexCount;
    packet.geometryOrdinal = 0;
    packet.indexFormat = PirateRender::AuthoredIndexFormat::UInt32;
    packet.vertexVariant = PirateRender::AuthoredVertexVariant::Standard;
    packet.pixelVariant = PirateRender::AuthoredPixelVariant::General;
    std::array<GeometryPin, 1> geometry{};
    geometry[0].vertices = mesh.vertexBuffer;
    geometry[0].basis = source.normalTangentBuffer;
    geometry[0].indices = binding.buffer;
    std::array<ComPtr<ID3D11ShaderResourceView>, 3> texturePins{};
    try
    {
        for (std::uint32_t kind = 0; kind < 3; ++kind)
            texturePins[kind] = PirateRenderDX11::ResolveWorldTextureView(
                packet.textures[kind], g_renderer.device.Get(), kind);
    }
    catch (const std::exception&)
    {
        return false;
    }
    if (packet.geometryOrdinal >= geometry.size() ||
        geometry[packet.geometryOrdinal].vertices.Get() != mesh.vertexBuffer.Get() ||
        geometry[packet.geometryOrdinal].basis.Get() != source.normalTangentBuffer.Get() ||
        geometry[packet.geometryOrdinal].indices.Get() != binding.buffer ||
        packet.indexCount != mesh.indexCount ||
        packet.indexFormat != PirateRender::AuthoredIndexFormat::UInt32 ||
        packet.vertexVariant != PirateRender::AuthoredVertexVariant::Standard ||
        packet.pixelVariant != PirateRender::AuthoredPixelVariant::General ||
        packet.diagnosticMaterialOverrideRequested)
        return false;

    // Both captures use live frame state at the original draw site. No GPU
    // constant buffer is touched until all resource/variant checks have passed.
    const XMMATRIX world = PrepareMeshObjectDraw(object, view, projection,
        false, nullptr, &packet.meshConstants);
    CaptureAuthoredMaterialConstants(source, world, packet.materialConstants);
    const bool staticEligible = TownStaticVertex::Eligible(object);
    const bool compact = TownCompactVertex::Select(object, staticEligible);
    if (staticEligible || compact || TownShadowReceiver::Eligible(object))
        return false;

    // The binder resolves t10..12 from this packet's leases, rather than
    // reading the live source again. All other source fields are unchanged.
    AuthoredMeshSurface packetSource = source;
    packetSource.worldTextures = packet.textures;
    packetSource.normalTangentBuffer = geometry[packet.geometryOrdinal].basis;

    ShadowCSM::Bind();
    auto* c = g_renderer.context.Get();
    const UINT stride = sizeof(Vertex), offset = 0;
    ID3D11Buffer* vertices = geometry[packet.geometryOrdinal].vertices.Get();
    c->IASetVertexBuffers(0, 1, &vertices, &stride, &offset);
    const DXGI_FORMAT packetIndexFormat = packet.indexFormat ==
        PirateRender::AuthoredIndexFormat::UInt32 ? DXGI_FORMAT_R32_UINT : DXGI_FORMAT_R16_UINT;
    c->IASetIndexBuffer(geometry[packet.geometryOrdinal].indices.Get(),
        packetIndexFormat, 0);
    UploadAuthoredSceneConstants(packet.meshConstants, false);
    ID3D11ShaderResourceView* sceneMaps[] = {
        g_renderer.shadowDepthSrv.Get(), nullptr, g_renderer.weatherFieldSrv.Get()};
    c->PSSetShaderResources(0, 3, sceneMaps);
    ID3D11SamplerState* sceneSamplers[] = {
        g_renderer.shadowSampler.Get(), g_renderer.linearSampler.Get(),
        g_renderer.weatherFieldSampler.Get()};
    c->PSSetSamplers(0, 3, sceneSamplers);
    TownShadowReceiver::DrawScope receiverScope(object);
    try
    {
        BindAuthoredMaterial(packetSource, world, false, false, false, false,
            nullptr, &packet.materialConstants);
    }
    catch (const std::exception&)
    {
        EndAuthoredMaterial();
        return false;
    }
    const auto& state = g_townAuthoredBinding;
    if (!state.bound || state.scoped ||
        state.vertexShader != g_authoredMaterial.vs.Get() ||
        state.pixelShader != g_authoredMaterial.ps.Get() ||
        state.constants != g_authoredMaterial.constants.Get() ||
        state.maps[0] != texturePins[0].Get() ||
        state.maps[1] != texturePins[1].Get() ||
        state.maps[2] != texturePins[2].Get())
    {
        EndAuthoredMaterial();
        return false;
    }

    RecordTownEarlyDepthDraw(0);
    TownStaticVertex::RecordDraw(object);
    TownCompactVertex::RecordDraw(mesh, false);
    TownShadowReceiver::RecordDraw(receiverScope.Active());
    GoldenwakeIndexBindingAudit::Record(mesh, 0);
    DrawReflectionCandidateIndexed(packet.indexCount, false);
    EndAuthoredMaterial();
    return true;
}
}

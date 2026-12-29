#pragma once

// Retain resources only across uninterrupted ordinary-mesh draws. No sorting,
// instancing or cross-pass state assumptions; authored/glass draws end the run.
// Shared by main/reflection dynamic draws in all gameplay scenes.
class MeshDrawRun
{
    bool transparent, active = false;
    bool frameCaptured = false;
    PirateRender::MeshFrameInputs frame{};
    ID3D11Buffer* vertexBuffer = nullptr;
    ID3D11Buffer* indexBuffer = nullptr;
    DXGI_FORMAT indexFormat = DXGI_FORMAT_UNKNOWN;
public:
    explicit MeshDrawRun(bool transparentPass)
        : transparent(transparentPass) {}
    ~MeshDrawRun() { Flush(); }
    void Flush()
    {
        if (active && transparent)
            g_renderer.context->OMSetBlendState(nullptr,nullptr,0xffffffff);
        active = false;
        frameCaptured = false;
    }
    void Draw(const Object& object, const XMMATRIX& view, const XMMATRIX& projection)
    {
        const bool eligible = !object.mesh.authoredSurface &&
            !(object.stylizedEffectKind > 2.5f && object.stylizedEffectKind < 3.5f) &&
            !object.additiveBlended && !object.softWaterParticle && !object.waterSpray &&
            (transparent ? object.explosionTransparent && object.alphaBlended :
                !object.alphaBlended && object.stylizedEffectKind <= 0.5f);
        if (!eligible)
        {
            Flush();
            DrawObject(object,view,projection);
            return;
        }
        // Only eligible draws above can retain IA state. A fallback draw or
        // a new pass forces a bind even if its buffers happen to match.
        const auto indexBinding = ResolveMeshIndexBinding(object.mesh);
        const bool bindMesh = !active || vertexBuffer != object.mesh.vertexBuffer.Get() ||
            indexBuffer != indexBinding.buffer || indexFormat != indexBinding.format;
        if (!active)
        {
            ShadowCSM::Bind();
            ID3D11ShaderResourceView* resources[] = {
                g_renderer.shadowDepthSrv.Get(),nullptr,g_renderer.weatherFieldSrv.Get()};
            ID3D11SamplerState* samplers[] = {
                g_renderer.shadowSampler.Get(),g_renderer.linearSampler.Get(),g_renderer.weatherFieldSampler.Get()};
            g_renderer.context->PSSetShaderResources(0,3,resources);
            g_renderer.context->PSSetSamplers(0,3,samplers);
            g_renderer.context->PSSetShader(g_renderer.meshPs.Get(),nullptr,0);
            if (transparent)
                g_renderer.context->OMSetBlendState(g_renderer.alphaBlendState.Get(),nullptr,0xffffffff);
            active = true;
            if (g_navalPerformance.enabled)
                ++(transparent ? g_navalPerformance.smokeRuns : g_navalPerformance.opaqueRuns);
        }
        // The frame globals do not change inside an uninterrupted ordinary
        // mesh run. Capture at its first actual draw (after static/pass setup),
        // while each object's transform and effect constants remain per draw.
        if (!frameCaptured)
        {
            frame = CaptureMeshFrameInputs(view,projection);
            frameCaptured = true;
        }
        const XMMATRIX world = PrepareMeshObjectDraw(
            object,view,projection,bindMesh,nullptr,nullptr,&frame);
        vertexBuffer = object.mesh.vertexBuffer.Get();
        indexBuffer = indexBinding.buffer;
        indexFormat = indexBinding.format;
        DrawPreparedMeshObject(object,&world);
        if (g_navalPerformance.enabled)
            ++(transparent ? g_navalPerformance.smokeDraws : g_navalPerformance.opaqueDraws);
    }
};

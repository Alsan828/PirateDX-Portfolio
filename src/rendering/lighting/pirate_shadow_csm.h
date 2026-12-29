#pragma once

// CPU frame contract is independent of graphics resource ownership. b11/s7
// belong to directional shadows; the existing 608-byte mesh ABI is unchanged.
namespace ShadowCSM
{
inline constexpr unsigned kCount = 3;
inline constexpr unsigned kSize = 2048;
struct alignas(16) Constants
{
    XMMATRIX matrices[kCount];
    XMFLOAT4 cameraDepth; // world-space main camera forward, -dot(forward, eye)
    XMFLOAT4 splits;      // view depth ends, enabled
    XMFLOAT4 blendStarts;
    XMFLOAT4 metrics[kCount]; // world texel, inverse depth span, inverse size, reserved
};
static_assert(sizeof(Constants) == 288);
inline Constants payload{};
inline XMMATRIX views[kCount], projections[kCount], matrices[kCount];
inline RenderFrustum frusta[kCount];
inline bool ready = false;
inline const char* reason = "not_prepared";
inline unsigned activeLayer = 0;
inline XMMATRIX lightRotation;
inline XMFLOAT3 centers[kCount];
inline float radii[kCount], minimumDepth[kCount], maximumDepth[kCount];
struct PreparedCasterBounds
{
    XMFLOAT3 center{}, extent{};
    bool valid = false;
};
// Storage may retain capacity, but values are rebuilt for every Prepare call.
// No Object pointers survive traversal, including posed local-combat temporaries.
inline std::vector<PreparedCasterBounds> preparedCasterBounds;
inline bool CasterBounds(const Object& object, XMFLOAT3& center, XMFLOAT3& extent)
{
    const float radius=object.mesh.localBoundsRadius;
    if (!std::isfinite(radius) || radius<0) return false;
    const XMMATRIX transform=ObjectWorld(object)*lightRotation;
    XMStoreFloat3(&center,XMVector3TransformCoord(XMLoadFloat3(&object.mesh.localBoundsCenter),transform));
    XMFLOAT4X4 m{}; XMStoreFloat4x4(&m,transform);
    if (m._14!=0 || m._24!=0 || m._34!=0 || m._44!=1) return false;
    // The source sphere contains the full open sail; reefing stays within its
    // envelope. Add 1m local for bulge/flutter, transformed by the actual matrix.
    // Foliage wind (.60m) plus explosion X/Z (.65m each) fits 2m in world space.
    const float localRadius=radius+1.f;
    extent={localRadius*std::sqrt(m._11*m._11+m._21*m._21+m._31*m._31)+2.f,
        localRadius*std::sqrt(m._12*m._12+m._22*m._22+m._32*m._32)+2.f,
        localRadius*std::sqrt(m._13*m._13+m._23*m._23+m._33*m._33)+2.f};
    return std::isfinite(center.x+center.y+center.z+extent.x+extent.y+extent.z);
}
inline bool Visible(const Object& object)
{
    TownSubmissionObservation::Add(TownSubmissionObservation::Counter::VisibleQueries);
    if (!object.mesh.vertexBuffer || !object.mesh.indexBuffer) return false;
    XMFLOAT3 c{},e{};
    if (!CasterBounds(object,c,e)) { TownSubmissionObservation::Add(TownSubmissionObservation::Counter::VisiblePasses); return true; } // Prepare disables invalid frames.
    const unsigned i=activeLayer;
    const bool visible=std::abs(c.x-centers[i].x)<=radii[i]+e.x+.01f &&
        std::abs(c.y-centers[i].y)<=radii[i]+e.y+.01f &&
        c.z+e.z>=minimumDepth[i]-.01f && c.z-e.z<=maximumDepth[i]+.01f;
    if(visible)TownSubmissionObservation::Add(TownSubmissionObservation::Counter::VisiblePasses);
    return visible;
}
inline ComPtr<ID3D11Buffer> constants;
inline ID3D11Device* owner = nullptr;

template<class Visit> void Casters(Visit&& visit)
{
    if (IsLocalCombatScene())
    {
        for (const auto& object : g_shipDeckObjects)
            if (ShipBoardingMeshVisible(object.mesh)) visit(ShipBoardingLocalObject(object));
    }
    else if (!g_townVisualLab.enabled)
    {
        if (g_game.scene == SceneKind::WorldMap)
        {
            for (const auto& instance : g_worldIslandInstances) if (instance.streamed)
            {
                for (const auto& object : instance.objects) visit(object);
                for (const auto& object : instance.interactionObjects) visit(object);
            }
        }
        else for (const auto& object : g_staticObjects) visit(object);
    }
    for (const auto& object : g_dynamicObjects) visit(object);
    if (g_game.firstPerson)
        for (const auto& object : g_playerShadowObjects) visit(object);
}

inline void Bind()
{
    ID3D11Buffer* cb = constants.Get();
    g_renderer.context->PSSetConstantBuffers(11, 1, &cb);
    ID3D11SamplerState* sampler = g_renderer.shadowComparisonSampler.Get();
    g_renderer.context->PSSetSamplers(7, 1, &sampler);
}

inline void Prepare(const XMMATRIX& view, const XMMATRIX& projection, bool disabled,
    const XMFLOAT3* oceanFocus=nullptr, float halfSpan=0.f)
{
    TownSubmissionObservation::PrepareScope submissionPrepareScope;
    ready = false;
    preparedCasterBounds.clear();
    reason = disabled ? "disabled" : "invalid_projection";
    payload = {};
    if (owner != g_renderer.device.Get()) { constants.Reset(); owner = g_renderer.device.Get(); }
    if (!constants)
    {
        D3D11_BUFFER_DESC desc{};
        desc.ByteWidth = sizeof(Constants); desc.Usage = D3D11_USAGE_DEFAULT;
        desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        ThrowIfFailed(owner->CreateBuffer(&desc, nullptr, &constants), "CSM frame buffer creation failed.");
    }
    if (!disabled)
    {
        XMFLOAT4X4 p{}, v{};
        XMStoreFloat4x4(&p, projection); XMStoreFloat4x4(&v, view);
        bool finiteInputs=true;
        for (unsigned r=0;r<4;++r) for (unsigned c=0;c<4;++c)
            finiteInputs=finiteInputs && std::isfinite(p.m[r][c]) && std::isfinite(v.m[r][c]);
        // The game and its visual labs use finite LH perspective projections.
        const float nearZ = -p._43 / p._33;
        const float cameraFar = p._43 / (1.0f - p._33);
        const float farZ = std::min(96.0f, cameraFar);
        if (finiteInputs && std::isfinite(cameraFar) && std::isfinite(nearZ) && nearZ > 0 && farZ > nearZ && p._11 > 0 && p._22 > 0 &&
            p._12==0 && p._13==0 && p._14==0 && p._21==0 && p._23==0 && p._24==0 &&
            p._31==0 && p._32==0 && p._34==1 && p._41==0 && p._42==0 && p._44==0)
        {
            const XMMATRIX inverseView = XMMatrixInverse(nullptr, view);
            payload.cameraDepth = {v._13, v._23, v._33, v._43};
            // Fixed practical split policy (lambda .75, design near 1m).
            // Actual receivers still start at the actual camera near plane.
            float ends[kCount], starts[kCount];
            const float splitNear = std::min(1.0f, farZ * .1f);
            for (unsigned i = 0; i < kCount; ++i)
            {
                const float f = float(i + 1) / kCount;
                ends[i] = .75f * splitNear * std::pow(farZ / splitNear, f) +
                    .25f * (splitNear + (farZ - splitNear) * f);
                starts[i] = ends[i] - .10f * (ends[i] - (i ? ends[i-1] : nearZ));
            }
            payload.splits = {ends[0], ends[1], ends[2], 1};
            payload.blendStarts = {starts[0], starts[1], starts[2], 0};
            // The aerial observer can orbit several hundred metres from
            // the ship. Sweeping the entire frustum out to that depth would
            // cost most of the resolution on empty sky and open sea. Keep
            // the first two cascades intact. Carry just the last footprint
            // with the visible hull(s), with a continuous hand-off.
            float follow=0.f;
            if(oceanFocus && std::isfinite(halfSpan) && halfSpan>=0.f){
                const auto& eye=payload.cameraDepth;
                const float depth=eye.x*oceanFocus->x+eye.y*oceanFocus->y+eye.z*oceanFocus->z+eye.w;
                if(std::isfinite(depth) && depth>0.f){
                    const float need=depth+halfSpan;
                    const float t=std::clamp((need-54.f)/39.f,0.f,1.f);
                    follow=t*t*(3.f-2.f*t);
                    const float reach=std::min(cameraFar,std::max(farZ,need+48.f));
                    const float grow=(reach-farZ)*follow;
                    payload.splits.z+=grow;
                    payload.blendStarts.z+=grow;
                }
            }
            XMFLOAT3 direction{g_renderSceneLightDirection.x, g_renderSceneLightDirection.y, g_renderSceneLightDirection.z};
            // Keep the existing low-sun projection convention for this batch.
            if (direction.y < .16f)
            {
                const float h = std::sqrt(std::max(.0001f, direction.x*direction.x + direction.z*direction.z));
                const float scale = std::sqrt(1.0f - .16f*.16f) / h;
                direction = {direction.x*scale, .16f, direction.z*scale};
            }
            const XMVECTOR light = XMVector3Normalize(XMLoadFloat3(&direction));
            const XMVECTOR up = std::fabs(direction.y) > .92f ? XMVectorSet(0,0,1,0) : XMVectorSet(0,1,0,0);
            const XMMATRIX rotation = XMMatrixLookToLH(XMVectorZero(), -light, up);
            lightRotation=rotation;
            // All cascades share this light rotation and unchanged source
            // casters. Keep their original traversal order and exact bounds;
            // only the per-layer overlap and depth accumulation differ.
            Casters([&](const Object& object) {
                if (object.collisionOnly || object.firstPersonViewmodel || object.directionalShadowDisabled ||
                    !object.mesh.vertexBuffer || !object.mesh.indexBuffer) return;
                PreparedCasterBounds bounds;
                bounds.valid=CasterBounds(object,bounds.center,bounds.extent);
                preparedCasterBounds.push_back(bounds);
                if(TownSubmissionObservation::active)++TownSubmissionObservation::current.preparedCasters;
            });
            bool validBounds=true;
            for (unsigned i = 0; i < kCount; ++i)
            {
                const float begin = i ? starts[i-1] : nearZ;
                const float end = ends[i];
                const XMVECTOR centerView = XMVectorSet(0, 0, (begin+end)*.5f, 1);
                XMVECTOR center = XMVector3TransformCoord(centerView, inverseView);
                const bool anchored=i+1==kCount && follow>0.f;
                if(anchored)center=XMVectorLerp(center,XMVectorSetW(XMLoadFloat3(oceanFocus),1.f),follow);
                // Rotation-independent sphere. Do radius math in view space to
                // avoid world-coordinate cancellation changing its quantization.
                float radius = 0;
                for (unsigned corner = 0; corner < 8; ++corner)
                {
                    const float z = corner & 4 ? end : begin;
                    const XMVECTOR q = XMVectorSet((corner&1 ? 1.f:-1.f)*z/p._11,
                        (corner&2 ? 1.f:-1.f)*z/p._22, z, 1);
                    radius = std::max(radius, XMVectorGetX(XMVector3Length(q-centerView)));
                }
                if(anchored)radius=std::max(radius,halfSpan+48.f);
                // 4 texels cover the 2.35 PCF radius, bilinear support and snap.
                radius = std::ceil((radius / (1.0f - 8.0f/kSize))*16.f)/16.f;
                const float texel = 2*radius/kSize;
                XMFLOAT3 centerLight{};
                XMStoreFloat3(&centerLight, XMVector3TransformCoord(center, rotation));
                centerLight.x = std::floor(centerLight.x/texel+.5f)*texel;
                centerLight.y = std::floor(centerLight.y/texel+.5f)*texel;
                float minimumZ = centerLight.z-radius-1, maximumZ = centerLight.z+radius+1;
                // Extend depth from every loaded original caster overlapping XY;
                // no camera-frustum test, fixed 96m extrusion or shadow HLOD.
                for (const auto& bounds : preparedCasterBounds)
                {
                    if (!bounds.valid) { validBounds=false; continue; }
                    const auto& c=bounds.center;
                    const auto& e=bounds.extent;
                    if (std::abs(c.x-centerLight.x)>radius+e.x+.01f ||
                        std::abs(c.y-centerLight.y)>radius+e.y+.01f) continue;
                    minimumZ=std::min(minimumZ,c.z-e.z-1.f);
                    maximumZ=std::max(maximumZ,c.z+e.z+1.f);
                }
                // Quantize only outwards; source changes cannot clip a caster.
                minimumZ = std::floor(minimumZ/8.f)*8.f;
                maximumZ = std::ceil(maximumZ/8.f)*8.f;
                centers[i]=centerLight; radii[i]=radius;
                minimumDepth[i]=minimumZ; maximumDepth[i]=maximumZ;
                views[i] = rotation * XMMatrixTranslation(-centerLight.x,-centerLight.y,-minimumZ);
                projections[i] = XMMatrixOrthographicLH(2*radius,2*radius,0,maximumZ-minimumZ);
                matrices[i] = views[i]*projections[i];
                frusta[i] = BuildRenderFrustum(views[i],projections[i]);
                payload.matrices[i] = XMMatrixTranspose(matrices[i]);
                payload.metrics[i] = {texel,1.f/(maximumZ-minimumZ),1.f/kSize,0};
            }
            ready = validBounds;
            reason = ready ? "ready" : "invalid_caster_bounds";
            payload.splits.w=ready ? 1.f : 0.f;
            if (ready) g_renderLightViewProjection = matrices[0];
        }
    }
    g_renderer.context->UpdateSubresource(constants.Get(),0,nullptr,&payload,0,0);
    Bind();
}
}

#pragma once

namespace HullWaterLight
{
struct Settings
{
    bool enabled = true;
    float strength = 0.55f;
    float heightLimit = 2.2f;
    bool refractionEnabled = false;
    float refractionStrength = 1.0f;
    float refractionDepthLimit = 1.6f;
    bool fullWaveField = false;
    // Wave breakup of the ship's mirrored image in the sea (0 = original mirror).
    float reflectionRipple = 1.0f;
};
inline Settings settings;

inline void Reset()
{
    settings = {};
}

inline bool IsDefault()
{
    const Settings defaults;
    return settings.enabled == defaults.enabled && settings.strength == defaults.strength &&
        settings.heightLimit == defaults.heightLimit && settings.refractionEnabled == defaults.refractionEnabled &&
        settings.refractionStrength == defaults.refractionStrength &&
        settings.refractionDepthLimit == defaults.refractionDepthLimit &&
        settings.fullWaveField == defaults.fullWaveField &&
        settings.reflectionRipple == defaults.reflectionRipple;
}

inline bool WantsField(float cloudPressure = 0.0f, float rainfall = 0.0f)
{
    // Both above-water contributions fade to zero at these shader endpoints.
    // Underwater transmission has its own weather response.
    return (settings.enabled && settings.strength > 0.0f && cloudPressure < 0.92f && rainfall < 0.80f) ||
        (settings.refractionEnabled && settings.refractionStrength > 0.0f && settings.refractionDepthLimit > 0.0f);
}
inline constexpr UINT kGridSize = 48;
inline constexpr UINT kTextureSlot = 13;
inline constexpr UINT kConstantSlot = 12;

struct WorldHullBounds
{
    XMFLOAT2 minimum{}; // World XZ before view curvature.
    XMFLOAT2 maximum{};
    bool valid = false;
};

inline WorldHullBounds TransformHullBounds(const XMFLOAT3& minimum, const XMFLOAT3& maximum,
    FXMMATRIX world)
{
    if (minimum.x > maximum.x || minimum.y > maximum.y || minimum.z > maximum.z)
        return {};

    WorldHullBounds bounds;
    for (UINT corner = 0; corner < 8; ++corner)
    {
        const auto local = XMVectorSet(corner & 1 ? maximum.x : minimum.x,
            corner & 2 ? maximum.y : minimum.y, corner & 4 ? maximum.z : minimum.z, 1.0f);
        XMFLOAT3 position;
        XMStoreFloat3(&position, XMVector3TransformCoord(local, world));
        if (!std::isfinite(position.x) || !std::isfinite(position.z)) return {};
        if (corner == 0)
        {
            bounds.minimum = bounds.maximum = {position.x, position.z};
            continue;
        }
        bounds.minimum.x = std::min(bounds.minimum.x, position.x);
        bounds.minimum.y = std::min(bounds.minimum.y, position.z);
        bounds.maximum.x = std::max(bounds.maximum.x, position.x);
        bounds.maximum.y = std::max(bounds.maximum.y, position.z);
    }
    bounds.valid = true;
    return bounds;
}

struct WaveSampleRectangle
{
    UINT left = 0, top = 0, right = kGridSize, bottom = kGridSize;
};

inline WaveSampleRectangle ResolveWaveSampleRectangle(const WorldHullBounds& hull,
    const XMFLOAT4& lightDirection, float left, float top, float spacing)
{
    if (settings.fullWaveField || !hull.valid) return {};

    // At the default material light site the shader normalizes this biased
    // direction. Reflection ratios are independent of the normalization.
    const float sunX = lightDirection.x + 0.0001f;
    const float sunY = lightDirection.y + 0.0001f;
    const float sunZ = lightDirection.z + 0.0001f;
    if (!(sunY > 0.0f)) return {};

    float rayX = 0.0f;
    float rayZ = 0.0f;
    if (settings.enabled && settings.strength > 0.0f)
    {
        const float reach = std::max(settings.heightLimit, 0.20f) / sunY;
        rayX = sunX * reach;
        rayZ = sunZ * reach;
    }
    if (settings.refractionEnabled && settings.refractionStrength > 0.0f &&
        settings.refractionDepthLimit > 0.0f)
    {
        // Snell's law for a flat surface: horizontal displacement divided by
        // depth is bounded by eta/sqrt(1-eta^2), which is less than 1.14.
        const float reach = 1.14f * std::max(settings.refractionDepthLimit, 0.20f);
        const float sunLength = std::sqrt(sunX * sunX + sunY * sunY + sunZ * sunZ);
        if (!(sunLength > 0.0f) || !std::isfinite(sunLength)) return {};
        const float refractedX = (sunX / sunLength) * reach;
        const float refractedZ = (sunZ / sunLength) * reach;
        if (std::abs(refractedX) > std::abs(rayX)) rayX = refractedX;
        if (std::abs(refractedZ) > std::abs(rayZ)) rayZ = refractedZ;
    }

    // Receiver-local water lookup and the ray's flat-surface starting point
    // are enclosed by the hull and its sunward sweep. Four cells cover the
    // 1.125-cell Newton correction (larger than the 0.75-cell forward steps),
    // interpolation support, the one-cell slope stencil, and rounding.
    const float margin = 4.0f * spacing;
    const float firstX = (hull.minimum.x + std::min(0.0f, rayX) - margin - left) / spacing;
    const float firstZ = (hull.minimum.y + std::min(0.0f, rayZ) - margin - top) / spacing;
    const float lastX = (hull.maximum.x + std::max(0.0f, rayX) + margin - left) / spacing;
    const float lastZ = (hull.maximum.y + std::max(0.0f, rayZ) + margin - top) / spacing;
    if (!std::isfinite(rayX) || !std::isfinite(rayZ) || !std::isfinite(firstX) || !std::isfinite(firstZ) ||
        !std::isfinite(lastX) || !std::isfinite(lastZ)) return {};

    const auto clampIndex = [](float index) {
        return static_cast<UINT>(std::clamp(index, 0.0f, static_cast<float>(kGridSize)));
    };
    const WaveSampleRectangle range{clampIndex(std::floor(firstX)), clampIndex(std::floor(firstZ)),
        clampIndex(std::ceil(lastX)), clampIndex(std::ceil(lastZ))};
    return range.left < range.right && range.top < range.bottom ? range : WaveSampleRectangle{};
}

struct Constants
{
    XMFLOAT4 grid;
    XMFLOAT4 controls;
    XMFLOAT4 receiver;
};
static_assert(sizeof(Constants) == 48);

inline ComPtr<ID3D11PixelShader> shader;
inline ComPtr<ID3D11Texture2D> texture;
inline ComPtr<ID3D11ShaderResourceView> fieldView;
inline ComPtr<ID3D11Buffer> constants;
inline ComPtr<ID3D11ShaderResourceView> previousView;
inline ComPtr<ID3D11Buffer> previousConstants;
inline bool ready = false;
inline bool bound = false;
inline std::uint64_t receiverDraws = 0;

inline void ClearResources()
{
    shader.Reset();
    texture.Reset();
    fieldView.Reset();
    constants.Reset();
    previousView.Reset();
    previousConstants.Reset();
    bound = false;
    ready = false;
}

inline bool EnsureField(ID3D11Device* device)
{
    if (texture && fieldView && constants) return true;
    D3D11_TEXTURE2D_DESC tex{};
    tex.Width = tex.Height = kGridSize;
    tex.MipLevels = tex.ArraySize = 1;
    tex.Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
    tex.SampleDesc.Count = 1;
    tex.Usage = D3D11_USAGE_DEFAULT;
    tex.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_BUFFER_DESC cb{};
    cb.ByteWidth = sizeof(Constants);
    cb.Usage = D3D11_USAGE_DEFAULT;
    cb.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    ComPtr<ID3D11Texture2D> newTexture;
    ComPtr<ID3D11ShaderResourceView> newView;
    ComPtr<ID3D11Buffer> newConstants;
    if (FAILED(device->CreateTexture2D(&tex, nullptr, &newTexture)) ||
        FAILED(device->CreateShaderResourceView(newTexture.Get(), nullptr, &newView)) ||
        FAILED(device->CreateBuffer(&cb, nullptr, &newConstants)))
        return false;
    texture = std::move(newTexture);
    fieldView = std::move(newView);
    constants = std::move(newConstants);
    return true;
}

template<typename SampleHeight>
inline void Prepare(ID3D11Device* device, ID3D11DeviceContext* context, const XMFLOAT3& eye,
    const XMFLOAT3& ship, bool warship, const XMFLOAT4& lightDirection, float sunStrength,
    SampleHeight&& sampleHeight, const WorldHullBounds& receiverBounds = {})
{
    ready = false;
    if (!WantsField() || !shader || sunStrength <= 0.001f || lightDirection.y <= 0.04f)
        return;

    const float cameraHeight = std::abs(eye.y - ship.y);
    const float cameraDistanceXZ = std::hypot(eye.x - ship.x, eye.z - ship.z);
    constexpr float maxHeight = 24.0f, maxDistanceXZ = 60.0f;
    if (cameraHeight > maxHeight || cameraDistanceXZ > maxDistanceXZ || !EnsureField(device))
        return;

    const float size = warship ? 72.0f : 48.0f;
    const float spacing = size / kGridSize;
    // Snap the field to the world so the sampling grid does not swim with the boat.
    const float left = (std::floor(ship.x / spacing) - 0.5f * kGridSize) * spacing;
    const float top = (std::floor(ship.z / spacing) - 0.5f * kGridSize) * spacing;
    RenderStageTiming::CpuScope fieldTiming(RenderStageTiming::CpuStage::HullField);
    const auto range = ResolveWaveSampleRectangle(receiverBounds, lightDirection, left, top, spacing);
    std::array<XMFLOAT4, kGridSize * kGridSize> samples{};
    for (UINT z = range.top; z < range.bottom; ++z)
        for (UINT x = range.left; x < range.right; ++x)
            samples[z * kGridSize + x].x = sampleHeight(
                left + (x + 0.5f) * spacing, top + (z + 0.5f) * spacing);

    // Heights outside range are zero. Only its one-cell stencil halo can
    // acquire a slope, including the clamped samples at the texture border.
    const UINT firstZ = range.top ? range.top - 1 : 0;
    const UINT firstX = range.left ? range.left - 1 : 0;
    const UINT endZ = std::min(range.bottom + 1, kGridSize);
    const UINT endX = std::min(range.right + 1, kGridSize);
    for (UINT z = firstZ; z < endZ; ++z)
        for (UINT x = firstX; x < endX; ++x)
        {
            const UINT loX = x ? x - 1 : x, hiX = std::min(x + 1, kGridSize - 1);
            const UINT loZ = z ? z - 1 : z, hiZ = std::min(z + 1, kGridSize - 1);
            auto& sample = samples[z * kGridSize + x];
            sample.y = (samples[z * kGridSize + hiX].x - samples[z * kGridSize + loX].x) / ((hiX - loX) * spacing);
            sample.z = (samples[hiZ * kGridSize + x].x - samples[loZ * kGridSize + x].x) / ((hiZ - loZ) * spacing);
        }

    const float stern = warship ? -12.8f : -6.5f;
    const float texScale = warship ? 12.0f / 26.9f : 6.0f / 13.5f;
    // Fade the reflected pattern before the camera leaves the local wave field's draw range.
    const auto fadeAtLimit = [](float distance, float start, float end) {
        const float t = std::clamp((end - distance) / (end - start), 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    };
    const float reflectionStrength = settings.enabled ? settings.strength *
        fadeAtLimit(cameraDistanceXZ, 48.0f, maxDistanceXZ) * fadeAtLimit(cameraHeight, 16.0f, maxHeight) : 0.0f;
    const float refractionStrength = settings.refractionEnabled ? settings.refractionStrength : 0.0f;
    const Constants cb{{left, top, 1.0f / size, 1.0f / size},
        {reflectionStrength, settings.heightLimit, refractionStrength, settings.refractionDepthLimit},
        {ship.x, ship.z, stern, texScale}};
    static_assert(sizeof(XMFLOAT4) == 16);
    {
        RenderStageTiming::CpuScope uploadTiming(RenderStageTiming::CpuStage::HullUpload);
        context->UpdateSubresource(texture.Get(), 0, nullptr, samples.data(), kGridSize * sizeof(XMFLOAT4), 0);
    }
    context->UpdateSubresource(constants.Get(), 0, nullptr, &cb, 0, 0);
    ready = true;
}

inline void Bind(ID3D11DeviceContext* context)
{
    if (!bound)
    {
        context->PSGetShaderResources(kTextureSlot, 1, previousView.ReleaseAndGetAddressOf());
        context->PSGetConstantBuffers(kConstantSlot, 1, previousConstants.ReleaseAndGetAddressOf());
        bound = true;
    }
    auto* view = fieldView.Get();
    auto* cb = constants.Get();
    context->PSSetShaderResources(kTextureSlot, 1, &view);
    context->PSSetConstantBuffers(kConstantSlot, 1, &cb);
    ++receiverDraws;
}

inline void Finish(ID3D11DeviceContext* context)
{
    if (bound)
    {
        auto* view = previousView.Get();
        auto* cb = previousConstants.Get();
        context->PSSetShaderResources(kTextureSlot, 1, &view);
        context->PSSetConstantBuffers(kConstantSlot, 1, &cb);
        previousView.Reset();
        previousConstants.Reset();
        bound = false;
    }
    ready = false;
}
}

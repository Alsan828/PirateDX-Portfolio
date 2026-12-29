#pragma once

// Original fixture/blade emission, motion math, fire selection and b0 without a graphics API.
// Scene gathering/history lifecycle, complete-source authentication, GPU targets,
// depth snapshots, ray marching, bloom and HDR composition stay with owners.
#include <DirectXMath.h>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>
#include "rendering/scene/pirate_render_curved_frustum_cpu.h"

namespace PirateRender
{
inline float OriginalStableFireSeedCpu(const DirectX::XMFLOAT3& position)
{
    return std::fmod(std::abs(position.x * 12.9898f + position.y * 37.719f + position.z * 78.233f), 97.0f);
}

// Mesh identity and actual streamed membership remain with the scene owner.
template<class Fire,class Object>
inline Fire BuildOriginalCampfireObjectFireVolumeCpu(const Object& object,const Fire& defaultFire)
{
    const float horizontalScale = std::max(0.10f, std::max(std::abs(object.scale.x), std::abs(object.scale.z)));
    const float verticalScale = std::max(0.10f, std::abs(object.scale.y));
    Fire fire = defaultFire;
    fire.position = {
        object.position.x,
        object.position.y + verticalScale * 0.20f,
        object.position.z};
    fire.radius = horizontalScale * 0.58f;
    fire.height = verticalScale * 1.50f;
    fire.intensity = 0.92f;
    fire.extinction = 4.1f;
    fire.smokeIntensity = 0.30f;
    fire.desiredStepLength = 0.042f;
    fire.wind = {0.09f, 0.028f};
    fire.seed = OriginalStableFireSeedCpu(object.position);
    fire.maxSteps = 44.0f;
    return fire;
}

template<class Fire,class Object>
inline Fire BuildOriginalCampfireObjectFireVolumeCpu(const Object& object)
{
    // DX11 keeps its actual Fire constructor; native scalar carriers use the
    // overload only with a default value captured by that same game owner.
    return BuildOriginalCampfireObjectFireVolumeCpu(object,Fire{});
}

// Only the original per-source transform/optics. Admission and ordered visits
// (tavern fixtures before Goldenwake world fixtures) remain with the owner.
template<class Fire>
inline Fire TransformOriginalTownFixtureFireVolumeCpu(
    const Fire& source,const DirectX::XMMATRIX& world,float scale)
{
    using namespace DirectX;
    Fire fire = source;
    XMStoreFloat3(&fire.position, XMVector3TransformCoord(XMLoadFloat3(&source.position), world));
    fire.radius *= scale;
    fire.height *= scale;
    // Preserve visible optical depth at candle scale; campfire defaults
    // would become almost transparent over a two-centimetre ray segment.
    fire.extinction = 1.2f / fire.radius;
    fire.desiredStepLength = fire.radius * 0.12f;
    fire.minimumStepLength = fire.radius * 0.04f;
    fire.maxSteps = 64;
    fire.smokeIntensity = 0; // Indoor fixtures do not emit uncontained smoke.
    fire.wind = {fire.radius * 0.008f, fire.radius * 0.003f};
    return fire;
}

template<class Fire>
inline void TranslateOriginalGoldenwakeFireVolumeCpu(
    Fire& fire,const DirectX::XMFLOAT3& islandPosition)
{
    fire.position.x+=islandPosition.x;fire.position.z+=islandPosition.z;
}

template<class Fire>
inline bool BuildOriginalBladeFireVolumeCpu(
    const DirectX::XMFLOAT3& root,
    const DirectX::XMFLOAT3& tip,
    bool firstPerson,
    float seedOffset,
    Fire& fire)
{
    const float dx = tip.x - root.x;
    const float dy = tip.y - root.y;
    const float dz = tip.z - root.z;
    const float bladeLength = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (bladeLength <= 0.08f)
    {
        return false;
    }

    fire = Fire{};
    fire.position = root;
    fire.endPosition = tip;
    fire.shape = static_cast<decltype(fire.shape)>(1);
    fire.radius = firstPerson ? 0.052f : 0.064f;
    fire.height = (firstPerson ? 0.145f : 0.185f) + bladeLength * 0.025f;
    fire.intensity = firstPerson ? 0.54f : 0.60f;
    fire.extinction = 5.8f;
    fire.smokeIntensity = 0.0f;
    fire.desiredStepLength = firstPerson ? 0.010f : 0.014f;
    fire.wind = {0.042f, 0.014f};
    // Moving the blade must not change the noise phase itself; position-based
    // seeds make both the flame field and its light snap during fast swings.
    fire.seed = 31.7f + seedOffset;
    fire.maxSteps = firstPerson ? 30.0f : 26.0f;
    return true;
}

template<class Fire>
inline DirectX::XMFLOAT3 OriginalFireVolumeLightPositionCpu(const Fire& fire)
{
    if (static_cast<std::uint32_t>(fire.shape) == 1)
    {
        return {
            (fire.position.x + fire.endPosition.x) * 0.5f,
            (fire.position.y + fire.endPosition.y) * 0.5f + fire.height * 0.16f,
            (fire.position.z + fire.endPosition.z) * 0.5f};
    }
    return {
        fire.position.x,
        fire.position.y + fire.height * 0.34f,
        fire.position.z};
}

// One successful original blade visit; owners retain indexing, touched reset,
// missing-visit invalidation and the exact render phase. No GPU or game update.
template<class Fire,class Motion>
inline void UpdateOriginalBladeFireMotionCpu(
    Fire& fire,
    const DirectX::XMFLOAT3& root,
    const DirectX::XMFLOAT3& tip,
    bool firstPerson,
    int scene,
    float timeSeconds,
    Motion& motion)
{
    using namespace DirectX;
    const XMVECTOR rootVector = XMLoadFloat3(&root);
    const XMVECTOR tipVector = XMLoadFloat3(&tip);
    const XMVECTOR direction = XMVector3Normalize(tipVector - rootVector);
    const float dt = timeSeconds - motion.time;
    const float rootTravel = XMVectorGetX(XMVector3Length(rootVector - XMLoadFloat3(&motion.root)));
    const float tipTravel = XMVectorGetX(XMVector3Length(tipVector - XMLoadFloat3(&motion.tip)));
    const float oldLength = XMVectorGetX(XMVector3Length(XMLoadFloat3(&motion.tip) - XMLoadFloat3(&motion.root)));
    const float newLength = XMVectorGetX(XMVector3Length(tipVector - rootVector));
    const float alignment = XMVectorGetX(XMVector3Dot(XMLoadFloat3(&motion.direction), direction));
    const bool reset = !motion.valid || motion.scene != scene ||
        motion.firstPerson != firstPerson || dt < 0.0f || dt > 0.15f ||
        rootTravel > 1.5f || tipTravel > 2.0f || std::abs(oldLength - newLength) > 0.15f || alignment < -0.95f;
    XMVECTOR side;
    if (reset)
    {
        const XMVECTOR reference = std::abs(XMVectorGetY(direction)) < 0.9f
            ? XMVectorSet(0, 1, 0, 0) : XMVectorSet(1, 0, 0, 0);
        side = XMVector3Normalize(XMVector3Cross(reference, direction));
        motion.rootLag = {};
        motion.tipLag = {};
    }
    else
    {
        // Transport the previous frame instead of switching axes at vertical.
        const XMVECTOR cross = XMVector3Cross(XMLoadFloat3(&motion.direction), direction);
        const XMVECTOR rotation = XMQuaternionNormalize(XMVectorSetW(cross, 1.0f + alignment));
        side = XMVector3Rotate(XMLoadFloat3(&motion.side), rotation);
        side = XMVector3Normalize(side - direction * XMVectorGetX(XMVector3Dot(side, direction)));
        if (dt > 0.0001f)
        {
            const float response = 1.0f - std::exp(-dt * 14.0f);
            const auto updateLag = [&](XMVECTOR position, const XMFLOAT3& previous, XMFLOAT3& lag)
            {
                XMVECTOR target = (XMLoadFloat3(&previous) - position) * (0.035f / dt);
                const float length = XMVectorGetX(XMVector3Length(target));
                const float limit = fire.height * 0.90f;
                if (length > limit) target *= limit / length;
                XMStoreFloat3(&lag, XMVectorLerp(XMLoadFloat3(&lag), target, response));
            };
            updateLag(rootVector, motion.root, motion.rootLag);
            updateLag(tipVector, motion.tip, motion.tipLag);
        }
    }
    XMStoreFloat3(&motion.side, side);
    XMStoreFloat3(&motion.direction, direction);
    motion.root = root;
    motion.tip = tip;
    motion.time = timeSeconds;
    motion.scene = scene;
    motion.firstPerson = firstPerson;
    motion.valid = motion.touched = true;
    fire.bladeSide = motion.side;
    fire.bladeRootLag = motion.rootLag;
    fire.bladeTipLag = motion.tipLag;
}

template<class Fire,class Rect>
inline bool CalculateOriginalFireScissorCpu(
    const Fire& fire,
    const DirectX::XMMATRIX& viewProjection,
    const DirectX::XMFLOAT3& eyePosition,
    std::uint32_t width,
    std::uint32_t height,
    Rect& scissor,
    const CurvedFrustumInputsCpu& curvature = {})
{
    using namespace DirectX;
    const bool hasPlumeSmoke =
        static_cast<std::uint32_t>(fire.shape) == 0 && fire.smokeIntensity > 0.001f;
    const float plumeRadius = fire.radius * (hasPlumeSmoke ? 1.28f : 1.0f);
    const float plumeHeight = fire.height * (hasPlumeSmoke ? 1.52f : 1.03f);
    XMFLOAT3 boundsMin{
        fire.position.x - plumeRadius,
        fire.position.y - fire.height * 0.03f,
        fire.position.z - plumeRadius};
    XMFLOAT3 boundsMax{
        fire.position.x + plumeRadius,
        fire.position.y + plumeHeight,
        fire.position.z + plumeRadius};
    if (static_cast<std::uint32_t>(fire.shape) == 1)
    {
        // Conservative support for rising tongues, curl and bounded motion lag.
        // Keep identical to the blade ray box in the volume shader.
        const float reach = std::max(fire.height, fire.radius * 1.5f);
        const float lateralReach = fire.radius * 1.30f + reach * 0.38f;
        const XMVECTOR lagMin = XMVectorMin(XMVectorZero(),
            XMVectorMin(XMLoadFloat3(&fire.bladeRootLag), XMLoadFloat3(&fire.bladeTipLag)));
        const XMVECTOR lagMax = XMVectorMax(XMVectorZero(),
            XMVectorMax(XMLoadFloat3(&fire.bladeRootLag), XMLoadFloat3(&fire.bladeTipLag)));
        const XMVECTOR wind = XMVectorSet(fire.wind.x * reach, 0.0f, fire.wind.y * reach, 0.0f);
        boundsMin = {
            std::min(fire.position.x, fire.endPosition.x) - lateralReach,
            std::min(fire.position.y, fire.endPosition.y) - lateralReach,
            std::min(fire.position.z, fire.endPosition.z) - lateralReach};
        boundsMax = {
            std::max(fire.position.x, fire.endPosition.x) + lateralReach,
            std::max(fire.position.y, fire.endPosition.y) + lateralReach + reach,
            std::max(fire.position.z, fire.endPosition.z) + lateralReach};
        XMStoreFloat3(&boundsMin, XMLoadFloat3(&boundsMin) + lagMin + XMVectorMin(wind, XMVectorZero()));
        XMStoreFloat3(&boundsMax, XMLoadFloat3(&boundsMax) + lagMax + XMVectorMax(wind, XMVectorZero()));
    }
    if (curvature.enabled)
    {
        XMFLOAT3 curvedMin{},curvedMax{};
        if (!ConservativeCurvedBoxCpu(curvature,boundsMin,boundsMax,curvedMin,curvedMax))
        {
            scissor = {0, 0, static_cast<std::int32_t>(width), static_cast<std::int32_t>(height)};
            return true;
        }
        boundsMin=curvedMin;boundsMax=curvedMax;
    }
    if (eyePosition.x >= boundsMin.x && eyePosition.x <= boundsMax.x &&
        eyePosition.y >= boundsMin.y && eyePosition.y <= boundsMax.y &&
        eyePosition.z >= boundsMin.z && eyePosition.z <= boundsMax.z)
    {
        scissor = {0, 0, static_cast<std::int32_t>(width), static_cast<std::int32_t>(height)};
        return true;
    }

    float minX = static_cast<float>(width);
    float minY = static_cast<float>(height);
    float maxX = 0.0f;
    float maxY = 0.0f;
    bool anyInFront = false;
    bool anyBehindNearPlane = false;
    for (int y = 0; y < 2; ++y)
    {
        for (int z = -1; z <= 1; z += 2)
        {
            for (int x = -1; x <= 1; x += 2)
            {
                const XMVECTOR corner = XMVectorSet(
                    x < 0 ? boundsMin.x : boundsMax.x,
                    y == 0 ? boundsMin.y : boundsMax.y,
                    z < 0 ? boundsMin.z : boundsMax.z,
                    1.0f);
                XMFLOAT4 clip{};
                XMStoreFloat4(&clip, XMVector4Transform(corner, viewProjection));
                if (clip.w <= 0.01f)
                {
                    anyBehindNearPlane = true;
                    continue;
                }
                anyInFront = true;
                const float inverseW = 1.0f / clip.w;
                const float screenX = (clip.x * inverseW * 0.5f + 0.5f) * static_cast<float>(width);
                const float screenY = (-clip.y * inverseW * 0.5f + 0.5f) * static_cast<float>(height);
                minX = std::min(minX, screenX);
                minY = std::min(minY, screenY);
                maxX = std::max(maxX, screenX);
                maxY = std::max(maxY, screenY);
            }
        }
    }
    if (!anyInFront)
    {
        return false;
    }
    if (anyBehindNearPlane)
    {
        scissor = {0, 0, static_cast<std::int32_t>(width), static_cast<std::int32_t>(height)};
        return true;
    }
    if (maxX < 0.0f || maxY < 0.0f || minX > width || minY > height)
    {
        return false;
    }
    constexpr std::int32_t padding = 3;
    scissor.left = std::max<std::int32_t>(0, static_cast<std::int32_t>(std::floor(minX)) - padding);
    scissor.top = std::max<std::int32_t>(0, static_cast<std::int32_t>(std::floor(minY)) - padding);
    scissor.right = std::min<std::int32_t>(width, static_cast<std::int32_t>(std::ceil(maxX)) + padding);
    scissor.bottom = std::min<std::int32_t>(height, static_cast<std::int32_t>(std::ceil(maxY)) + padding);
    return scissor.right - scissor.left >= 2 && scissor.bottom - scissor.top >= 2;
}

// The input must be the whole original scene roster in its producer order.
// Do not run the quota on an explosion-only/town-only/native partial subset:
// the same original distance sort precedes the independent scene/blast quotas.
template<class Fire,class Visible>
inline void SelectOriginalVisibleFireVolumesCpu(
    const std::vector<Fire>& sceneFires,
    const DirectX::XMMATRIX& viewProjection,
    const DirectX::XMFLOAT3& eyePosition,
    std::uint32_t width,
    std::uint32_t height,
    std::vector<Visible>& visible,
    const CurvedFrustumInputsCpu& curvature = {})
{
    using namespace DirectX;
    constexpr float kMaximumFireDistance = 72.0f;
    constexpr std::size_t kMaximumVisibleFireVolumes = 16;
    visible.clear();
    for (Fire fire : sceneFires)
    {
        XMFLOAT3 volumeCenter{
            fire.position.x,
            fire.position.y + fire.height * 0.5f,
            fire.position.z};
        if (static_cast<std::uint32_t>(fire.shape) == 1)
        {
            volumeCenter = {
                (fire.position.x + fire.endPosition.x) * 0.5f,
                (fire.position.y + fire.endPosition.y) * 0.5f + fire.height * 0.28f,
                (fire.position.z + fire.endPosition.z) * 0.5f};
        }
        const float dx = eyePosition.x - volumeCenter.x;
        const float dy = eyePosition.y - volumeCenter.y;
        const float dz = eyePosition.z - volumeCenter.z;
        const float distance = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (distance > kMaximumFireDistance || fire.intensity <= 0.02f)
        {
            continue;
        }

        // Preserve world-space spacing close to the camera, then relax it in
        // two predictable LOD bands.  Fire type never dictates the sample
        // count; ray length and the desired spacing still do.
        if (distance > 34.0f)
        {
            fire.desiredStepLength *= 2.10f;
            fire.maxSteps = std::min(fire.maxSteps, 20.0f);
        }
        else if (distance > 16.0f)
        {
            fire.desiredStepLength *= 1.50f;
            fire.maxSteps = std::min(fire.maxSteps, 30.0f);
        }

        decltype(Visible{}.scissor) scissor{};
        if (!CalculateOriginalFireScissorCpu(fire, viewProjection, eyePosition, width, height, scissor, curvature))
        {
            continue;
        }
        visible.push_back({fire, distance, scissor});
    }
    std::sort(
        visible.begin(),
        visible.end(),
        [](const Visible& a, const Visible& b)
        {
            return a.cameraDistance < b.cameraDistance;
});
    // Authored fixtures have already passed distance and screen bounds checks.
    // Keep the complete visible set: a single-tavern count cap drops valid
    // candles as more finished buildings are composed into the town.
    std::size_t sceneCount = 0, explosionCount = 0;
    visible.erase(std::remove_if(visible.begin(), visible.end(), [&](const Visible& item)
    {
        if (item.volume.explosionBurst) return ++explosionCount > 48;
        if (item.volume.townFixture) return false;
        return ++sceneCount > kMaximumVisibleFireVolumes;
    }), visible.end());
}

struct alignas(16) OriginalFireVolumeConstantsCpu
{
    DirectX::XMFLOAT4X4 inverseViewProjection{};
    DirectX::XMFLOAT4 cameraPositionTime{};
    DirectX::XMFLOAT4 volumePositionRadius{};
    DirectX::XMFLOAT4 volumeParams0{};
    DirectX::XMFLOAT4 volumeParams1{};
    DirectX::XMFLOAT4 volumeSegmentEndShape{};
    DirectX::XMFLOAT4 volumeCombustionParams{};
    DirectX::XMFLOAT4 renderParams{};
    DirectX::XMFLOAT4 bladeSide{};
    DirectX::XMFLOAT4 bladeRootLag{};
    DirectX::XMFLOAT4 bladeTipLag{};
};
static_assert(sizeof(OriginalFireVolumeConstantsCpu)==224);
static_assert(offsetof(OriginalFireVolumeConstantsCpu,cameraPositionTime)==64);
static_assert(offsetof(OriginalFireVolumeConstantsCpu,volumePositionRadius)==80);
static_assert(offsetof(OriginalFireVolumeConstantsCpu,volumeCombustionParams)==144);
static_assert(offsetof(OriginalFireVolumeConstantsCpu,renderParams)==160);
static_assert(offsetof(OriginalFireVolumeConstantsCpu,bladeTipLag)==208);

inline OriginalFireVolumeConstantsCpu BuildOriginalFireVolumeFrameConstantsCpu(
    const DirectX::XMMATRIX& view,
    const DirectX::XMMATRIX& projection,
    const DirectX::XMFLOAT3& eyePosition,
    float timeSeconds,
    std::uint32_t width,
    std::uint32_t height)
{
    OriginalFireVolumeConstantsCpu fireCb{};
    const auto inverseViewProjection=DirectX::XMMatrixInverse(nullptr,view*projection);
    DirectX::XMStoreFloat4x4(&fireCb.inverseViewProjection,DirectX::XMMatrixTranspose(inverseViewProjection));
    fireCb.cameraPositionTime={eyePosition.x,eyePosition.y,eyePosition.z,timeSeconds};
    fireCb.renderParams={static_cast<float>(width),static_cast<float>(height),
        1.0f/static_cast<float>(width),1.0f/static_cast<float>(height)};
    return fireCb;
}

template<class Fire>
inline void PopulateOriginalFireVolumeConstantsCpu(
    OriginalFireVolumeConstantsCpu& fireCb,
    const Fire& fire,
    bool bladeBrightEnabled,
    float bladeEmissionStrength)
{
    fireCb.volumePositionRadius = {fire.position.x, fire.position.y, fire.position.z, fire.radius};
    fireCb.volumeParams0 = {fire.height, fire.intensity, fire.extinction, fire.desiredStepLength};
    fireCb.volumeParams1 = {fire.wind.x, fire.wind.y, fire.seed, fire.maxSteps};
    fireCb.volumeSegmentEndShape = {
        fire.endPosition.x,
        fire.endPosition.y,
        fire.endPosition.z,
        static_cast<float>(fire.shape)};
    // Emission changes the blade flame itself, independently of bloom.
    // Keep extinction, silhouette, heat distortion and other fires unchanged.
    const float emissionStrength = static_cast<std::uint32_t>(fire.shape) == 1 && bladeBrightEnabled
        ? std::clamp(bladeEmissionStrength, 1.0f, 12.0f) : 1.0f;
    fireCb.volumeCombustionParams = {fire.smokeIntensity, emissionStrength, fire.minimumStepLength, 0.0f};
    fireCb.bladeSide = {fire.bladeSide.x, fire.bladeSide.y, fire.bladeSide.z, 0.0f};
    fireCb.bladeRootLag = {fire.bladeRootLag.x, fire.bladeRootLag.y, fire.bladeRootLag.z, 0.0f};
    fireCb.bladeTipLag = {fire.bladeTipLag.x, fire.bladeTipLag.y, fire.bladeTipLag.z, 0.0f};
}
} // namespace PirateRender

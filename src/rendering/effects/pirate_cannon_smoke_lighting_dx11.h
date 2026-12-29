#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <wrl/client.h>
#include "pirate_cannon_smoke_shader.h"

// Include after live scene globals, ObjectWorld and the explosion fire-volume
// emitter. These bounded proxies are rebuilt from the actual pass's objects;
// they neither spawn particles nor advance simulation or fire-volume history.
namespace PirateCannonSmokeLighting
{
inline bool FinitePoint(const DirectX::XMFLOAT3& point) noexcept
{
    return std::isfinite(point.x) && std::isfinite(point.y) && std::isfinite(point.z);
}
inline float SquaredDistance(const DirectX::XMFLOAT3& a, const DirectX::XMFLOAT3& b) noexcept
{
    const float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
    return x * x + y * y + z * z;
}
class Scope
{
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> context;
    Microsoft::WRL::ComPtr<ID3D11Buffer> previous;
    bool bound = false;

public:
    explicit Scope(const DirectX::XMFLOAT3& eye)
    {
        if (!FinitePoint(eye)) return;
        Frame frame;
        std::array<float, kMaxLobes> lobeDistance{};
        lobeDistance.fill(std::numeric_limits<float>::max());
        unsigned lobeCount = 0;
        for (const Object& object : g_dynamicObjects)
        {
            if (object.stylizedEffectKind <= 2.5f || object.stylizedEffectKind >= 3.5f ||
                !object.explosionTransparent || !object.alphaBlended || object.additiveBlended ||
                object.collisionOnly || object.firstPersonViewmodel ||
                !std::isfinite(object.effectOpacity) || object.effectOpacity <= 0.001f ||
                !std::isfinite(object.effectAge) || !std::isfinite(object.effectSeed))
                continue;
            DirectX::XMFLOAT4X4 matrix{};
            DirectX::XMStoreFloat4x4(&matrix, ObjectWorld(object));
            const DirectX::XMFLOAT3 center{matrix._41, matrix._42, matrix._43};
            const DirectX::XMFLOAT3 major{matrix._11, matrix._12, matrix._13};
            const DirectX::XMFLOAT3 minor{matrix._21, matrix._22, matrix._23};
            if (!FinitePoint(center) || !FinitePoint(major) || !FinitePoint(minor)) continue;
            const float majorRadius = std::sqrt(major.x * major.x + major.y * major.y + major.z * major.z);
            const float minorRadius = std::sqrt(minor.x * minor.x + minor.y * minor.y + minor.z * minor.z);
            if (!std::isfinite(majorRadius) || !std::isfinite(minorRadius) ||
                majorRadius < 0.001f || minorRadius < 0.001f)
                continue;
            const float distance = SquaredDistance(center, eye);
            if (!std::isfinite(distance) || (lobeCount == kMaxLobes && distance >= lobeDistance.back())) continue;
            unsigned insertion = std::min(lobeCount, kMaxLobes - 1);
            while (insertion > 0 && distance < lobeDistance[insertion - 1])
            {
                lobeDistance[insertion] = lobeDistance[insertion - 1];
                frame.lobeCenterRadius[insertion] = frame.lobeCenterRadius[insertion - 1];
                frame.lobeAxisExtent[insertion] = frame.lobeAxisExtent[insertion - 1];
                frame.lobeOptics[insertion] = frame.lobeOptics[insertion - 1];
                --insertion;
            }
            lobeDistance[insertion] = distance;
            frame.lobeCenterRadius[insertion] = {center.x, center.y, center.z, minorRadius};
            frame.lobeAxisExtent[insertion] = {
                major.x / majorRadius, major.y / majorRadius, major.z / majorRadius, majorRadius};
            frame.lobeOptics[insertion] = {0.72f * std::clamp(object.effectOpacity, 0.0f, 1.0f),
                object.effectSeed, std::max(object.effectAge, 0.0f), 0.0f};
            lobeCount = std::min(lobeCount + 1, kMaxLobes);
        }
        // Ordinary views without cannon smoke do not collect lights, upload a
        // constant buffer or alter b1 (which other dedicated effects may own).
        if (lobeCount == 0 || !g_renderer.context || !g_renderer.cannonSmokeLightingConstants) return;
        frame.meta.x = static_cast<float>(lobeCount);

        std::array<float, kMaxLights> lightScore{};
        unsigned lightCount = 0;
        const auto addLight = [&](DirectX::XMFLOAT3 position, float radius,
            DirectX::XMFLOAT3 color, float intensity)
        {
            if (!FinitePoint(position) || !FinitePoint(color) || !std::isfinite(radius) ||
                !std::isfinite(intensity) || radius <= 0.001f || intensity <= 0.001f)
                return;
            const float luminance = std::max(0.0f, color.x * 0.2126f + color.y * 0.7152f + color.z * 0.0722f);
            const float score = luminance * intensity / (1.0f + SquaredDistance(position, eye) * 0.06f);
            if (!std::isfinite(score) || score <= 0.0f || (lightCount == kMaxLights && score <= lightScore.back()))
                return;
            // A fire unable to reach any submitted smoke cannot spend one of
            // the four light slots merely because it is close to the camera.
            bool reachesSmoke = false;
            for (unsigned index = 0; index < lobeCount; ++index)
            {
                const auto& center = frame.lobeCenterRadius[index];
                const DirectX::XMFLOAT3 smokeCenter{center.x, center.y, center.z};
                const float reach = radius + std::max(center.w, frame.lobeAxisExtent[index].w);
                if (SquaredDistance(position, smokeCenter) < reach * reach)
                {
                    reachesSmoke = true;
                    break;
                }
            }
            if (!reachesSmoke) return;
            unsigned insertion = std::min(lightCount, kMaxLights - 1);
            while (insertion > 0 && score > lightScore[insertion - 1])
            {
                lightScore[insertion] = lightScore[insertion - 1];
                frame.lightPositionRadius[insertion] = frame.lightPositionRadius[insertion - 1];
                frame.lightColorIntensity[insertion] = frame.lightColorIntensity[insertion - 1];
                --insertion;
            }
            lightScore[insertion] = score;
            frame.lightPositionRadius[insertion] = {position.x, position.y, position.z, radius};
            frame.lightColorIntensity[insertion] = {color.x, color.y, color.z, intensity};
            lightCount = std::min(lightCount + 1, kMaxLights);
        };

        for (const NavalCannonDischarge& discharge : g_game.navalCannonDischarges)
        {
            const float age = g_game.timeSeconds - discharge.started;
            if (!std::isfinite(age) || age < 0.0f || age >= 0.12f) continue;
            // Exactly the visible muzzle-flame lifetime and fade; the light
            // remains at this shot's real muzzle after the firing ship moves.
            const float envelope = 1.0f - SmoothStep01(age / 0.12f);
            const DirectX::XMFLOAT3 position{
                discharge.muzzle.x + discharge.direction.x * 0.20f,
                discharge.muzzle.y + discharge.direction.y * 0.20f,
                discharge.muzzle.z + discharge.direction.z * 0.20f};
            addLight(position, 6.5f, {1.0f, 0.66f, 0.25f}, 7.5f * envelope);
        }
        for (const ExplosionEffect& explosion : g_game.explosions)
        {
            if (explosion.surface == ExplosionSurfaceKind::Water ||
                explosion.style == ExplosionStyle::GroundImpact || explosion.style == ExplosionStyle::RockImpact ||
                !std::isfinite(explosion.age) || explosion.age < 0.0f)
                continue;
            const bool electrical = explosion.style == ExplosionStyle::Electrical;
            const ExplosionTiming timing = ExplosionTimingFor(explosion.style);
            const float flashLife = std::clamp(explosion.age / std::max(timing.flash, 0.001f), 0.0f, 1.0f);
            const float flash = electrical ? ExplosionDischargePulse(explosion.age) :
                1.0f - SmoothMeleeProgress(flashLife);
            if (flash <= 0.01f) continue;
            const DirectX::XMFLOAT3 position{
                explosion.position.x + explosion.surfaceNormal.x * 0.20f,
                explosion.position.y + explosion.surfaceNormal.y * 0.20f,
                explosion.position.z + explosion.surfaceNormal.z * 0.20f};
            addLight(position, std::max(explosion.radius * 3.0f, 0.5f),
                electrical ? DirectX::XMFLOAT3{0.38f, 0.62f, 1.0f} : DirectX::XMFLOAT3{1.0f, 0.74f, 0.36f},
                std::max(explosion.intensity, 0.0f) * flash * (electrical ? 9.0f : 8.0f));
        }
        const auto addFireVolume = [&](const FireVolume& fire)
        {
            if (!std::isfinite(fire.intensity) || fire.intensity <= 0.001f ||
                !std::isfinite(fire.radius) || fire.radius <= 0.001f ||
                !std::isfinite(fire.height) || fire.height <= 0.001f)
                return;
            DirectX::XMFLOAT3 position = fire.position;
            float radius = std::max(fire.radius * 3.0f, fire.height * 1.8f);
            if (fire.shape == FireVolumeShape::Blade)
            {
                if (!FinitePoint(fire.endPosition)) return;
                position = {(fire.position.x + fire.endPosition.x) * 0.5f,
                    (fire.position.y + fire.endPosition.y) * 0.5f,
                    (fire.position.z + fire.endPosition.z) * 0.5f};
                radius = std::max(radius, std::sqrt(SquaredDistance(fire.position, fire.endPosition)) * 1.6f);
            }
            else if (fire.shape == FireVolumeShape::Plume)
                position.y += fire.height * 0.40f;
            else return;
            addLight(position, radius, {1.0f, 0.40f, 0.10f}, fire.intensity * 3.4f);
        };
        // Residual burning areas and fire hits live in the draw-time list,
        // not g_fireVolumes. Reuse their pure emitter without advancing it.
        EmitOriginalResidualExplosionFireVolumesCpu(g_game.timeSeconds,
            [&](const FireVolume& fire, unsigned, size_t, size_t) { addFireVolume(fire); },
            [](size_t, const BurningArea&) {}, [](size_t, const HitEffect&) {});
        // Reuse the actual deterministic fire-lobe emitter, including each
        // lobe's delay, heat, growth and cooling, rather than inventing a fire
        // phase after its visible explosion flame has disappeared.
        EmitOriginalExplosionBlastFireVolumesCpu(
            [&](const FireVolume& fire, size_t sourceOrdinal, size_t)
            {
                const ExplosionStyle style = g_game.explosions[sourceOrdinal].style;
                if (style != ExplosionStyle::GroundImpact && style != ExplosionStyle::RockImpact)
                    addFireVolume(fire);
            }, [](size_t, const ExplosionEffect&) {});
        // g_fireVolumes contains real authored/retained Plume or Blade flames.
        // Gathering the complete scene here would mutate blade-motion history.
        for (const FireVolume& fire : g_fireVolumes) addFireVolume(fire);
        frame.meta.y = static_cast<float>(lightCount);

        context = g_renderer.context;
        context->PSGetConstantBuffers(1, 1, previous.GetAddressOf());
        context->UpdateSubresource(g_renderer.cannonSmokeLightingConstants.Get(), 0, nullptr, &frame, 0, 0);
        ID3D11Buffer* buffer = g_renderer.cannonSmokeLightingConstants.Get();
        context->PSSetConstantBuffers(1, 1, &buffer);
        bound = true;
    }
    Scope(const Scope&) = delete;
    Scope& operator=(const Scope&) = delete;
    ~Scope()
    {
        if (!bound) return;
        ID3D11Buffer* buffer = previous.Get();
        context->PSSetConstantBuffers(1, 1, &buffer);
    }
};
} // namespace PirateCannonSmokeLighting

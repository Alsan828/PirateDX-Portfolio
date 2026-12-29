#pragma once
#include <cstring>

// CPU-only, single-entry cache for consecutive parts of the same building.
// Its result depends solely on all 16 world-matrix components: no object IDs,
// material pointers, device state or scene-lifetime invalidation is involved.
struct TownTransformCache
{
    XMFLOAT4X4 key{};
    XMMATRIX normalWorld{};
    float handedness = 1.0f;
    bool valid = false;

    bool Resolve(const XMMATRIX& world, XMMATRIX& normal, float& handed)
    {
        XMFLOAT4X4 candidate;
        XMStoreFloat4x4(&candidate, world);
        // Exact bits also distinguish signed zero; never use epsilon equality.
        const bool hit = valid && std::memcmp(&candidate, &key, sizeof(key)) == 0;
        if (!hit)
        {
            key = candidate;
            // Retain the original operations, including determinant evaluation.
            normalWorld = XMMatrixInverse(nullptr, world);
            handedness = XMVectorGetX(XMMatrixDeterminant(world)) < 0.0f ? -1.0f : 1.0f;
            valid = true;
        }
        normal = normalWorld;
        handed = handedness;
        return hit;
    }
};
inline TownTransformCache g_townTransformCache;

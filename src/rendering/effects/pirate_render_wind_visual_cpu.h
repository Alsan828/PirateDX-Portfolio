#pragma once
#include "rendering/scene/pirate_render_scene_human_original_cpu.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

enum class WindVisualStrokeKind { Straight, Count };

constexpr float kWindVisualDensityMin = 0.0f;
constexpr float kWindVisualDensityMax = 3.0f;
constexpr float kWindVisualSpeedMin = 0.05f;
constexpr float kWindVisualSpeedMax = 3.0f;
constexpr size_t kWindVisualInstanceCapacity = 96;
constexpr float kWindVisualSpawnRateMultiplier = 1.75f;
constexpr float kWindVisualLifetimeMultiplier = 4.0f;

struct WindVisualPassConstantBuffer
{
    DirectX::XMMATRIX view;
    DirectX::XMMATRIX projection;
    DirectX::XMFLOAT4 cameraPositionTime;
    DirectX::XMFLOAT4 fogColor;
    DirectX::XMFLOAT4 fogParams; // start, inverse range, density, analytic fog enabled
    DirectX::XMFLOAT4 featureParams; // premultiplied output, trailing bias, reserved
};

struct WindVisualInstance
{
    DirectX::XMFLOAT4 worldRow0;
    DirectX::XMFLOAT4 worldRow1;
    DirectX::XMFLOAT4 worldRow2;
    DirectX::XMFLOAT4 worldRow3;
    DirectX::XMFLOAT4 strokeParams; // draw start, draw end, alpha, semantic intensity
};

static_assert(sizeof(WindVisualPassConstantBuffer) % 16u == 0u,
    "Wind visual constant-buffer size must satisfy D3D11's 16-byte alignment rule.");
static_assert(sizeof(WindVisualInstance) == 80u,
    "Wind visual input-layout offsets assume an 80-byte instance stride.");

struct WindVisualDrawItem
{
    WindVisualInstance instance{};
    uint32_t kind = 0;
    float cameraDistance = 0.0f;
    float screenSize = 0.0f;
};

struct WindVisualStroke
{
    DirectX::XMFLOAT3 position{0.0f, 0.0f, 0.0f};
    DirectX::XMFLOAT3 rotation{0.0f, 0.0f, 0.0f};
    DirectX::XMFLOAT3 scale{1.0f, 1.0f, 1.0f};
    WindVisualStrokeKind kind = WindVisualStrokeKind::Straight;
    float birthTime = 0.0f;
    float writeDuration = 1.0f;
    float eraseDuration = 1.0f;
    float lowWindLifetimeScale = 1.0f; // Frozen at birth with the fade timings.
    float alpha01 = 0.7f;
    float travelSpeed = 0.0f; // World units per visual second, not physical wind m/s.
    float advectedAge = 0.0f;
    double travelX = 0.0, travelZ = 0.0;
};

struct WindVisualRuntime
{
    std::vector<WindVisualStroke> strokes;
    std::vector<WindVisualDrawItem> drawItems;
    float lastSpawnTime = -10000.0f;
    float lastSourceTime = -10000.0f;
    float visualTime = 0.0f;
    bool clockInitialized = false;
    int nextStrokeSeed = 0;
    uint32_t spawnedInSample = 0;
    float spawnSampleStart = -1.0f;
};


struct WindVisualBoundsCpu81a
{
    DirectX::XMFLOAT3 localBoundsCenter{};
    float localBoundsRadius=0;
};
// Exact original first-96/stable depth-bucket ordering.
inline std::size_t OrderOriginalWindVisualDrawItems81a(const std::vector<WindVisualDrawItem>& items,
    bool depthBuckets,std::array<const WindVisualDrawItem*,96>& ordered)
{
    std::size_t orderedCount=0;
    for(const auto& item:items) {
        if(orderedCount>=ordered.size())break;
        ordered[orderedCount++]=&item;
    }
    if(depthBuckets) {
        const auto depthBucket=[](float distance){return distance>=28.f?2:(distance>=15.f?1:0);};
        std::stable_sort(ordered.begin(),ordered.begin()+orderedCount,
            [&](const WindVisualDrawItem* a,const WindVisualDrawItem* b) {
                const int bucketA=depthBucket(a->cameraDistance),bucketB=depthBucket(b->cameraDistance);
                if(bucketA!=bucketB)return bucketA>bucketB;
                return a->kind<b->kind;
            });
    }
    return orderedCount;
}
static_assert(sizeof(WindVisualPassConstantBuffer)==192 && sizeof(WindVisualInstance)==80);

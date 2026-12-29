#pragma once

// A device-independent description of one placed authored PTOWN model. The
// model's selected parts still come from AuthoredStaticModelPacketView after
// loading; this record owns every value needed to find and place that model.
#include <array>
#include <cstdint>
#include <string>

namespace PirateRender
{
enum class AuthoredPartSelection : std::uint8_t
{
    AllSourceParts
};

enum class AuthoredMaterialSource : std::uint8_t
{
    SiblingPtex,
    TownSharedTextures
};

enum class AuthoredLodPolicy : std::uint8_t
{
    SourceOnly,
    // Allows the existing town loader to prepare near/medium/far resources.
    // The draw path still chooses the active LOD from camera and settings.
    TownStaticBuilding
};

struct AuthoredStaticSceneInstance
{
    std::string instanceId;
    std::string sourceModelPath;
    std::uint64_t sourceSignature = 0;
    std::uint64_t stableIslandId = 0;
    std::uint32_t islandSeed = 0;
    int islandGridX = 0;
    int islandGridZ = 0;
    std::array<float, 3> worldPosition{};
    float yaw = 0;
    float uniformScale = 1;
    AuthoredPartSelection parts = AuthoredPartSelection::AllSourceParts;
    AuthoredMaterialSource materialSource = AuthoredMaterialSource::SiblingPtex;
    AuthoredLodPolicy lodPolicy = AuthoredLodPolicy::SourceOnly;
    bool physicalLighting = false;
    bool verifiedHomeportSource = false;
};
} // namespace PirateRender

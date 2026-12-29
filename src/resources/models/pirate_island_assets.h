#pragma once

const std::array<IslandCatalogDefinition, kIslandCatalogAssetCount> kIslandCatalogDefinitions{{
    {"A1", "PIRATE ROCK CLUSTER A", "assets/models/island_catalog/pmesh/A1.pmesh", {-24.5f, 0.0f, 12.0f}, 1.00f},
    {"A2", "PIRATE ROCK CLUSTER B", "assets/models/island_catalog/pmesh/A2.pmesh", {-17.5f, 0.0f, 12.0f}, 1.00f},
    {"A3", "PIRATE ROCK CLUSTER C", "assets/models/island_catalog/pmesh/A3.pmesh", {-10.5f, 0.0f, 12.0f}, 1.00f},
    {"A4", "SAND ROCK CLUSTER A", "assets/models/island_catalog/pmesh/A4.pmesh", {-3.5f, 0.0f, 12.0f}, 0.85f},
    {"A5", "LARGE ROCK A", "assets/models/island_catalog/pmesh/A5.pmesh", {3.5f, 0.0f, 12.0f}, 1.80f},
    {"A6", "LARGE ROCK C", "assets/models/island_catalog/pmesh/A6.pmesh", {10.5f, 0.0f, 12.0f}, 1.80f},
    {"A7", "TALL ROCK A", "assets/models/island_catalog/pmesh/A7.pmesh", {17.5f, 0.0f, 12.0f}, 1.80f},
    {"A8", "TALL ROCK B", "assets/models/island_catalog/pmesh/A8.pmesh", {24.5f, 0.0f, 12.0f}, 1.80f},

    {"B1", "CLIFF STRAIGHT", "assets/models/island_catalog/pmesh/B1.pmesh", {-28.0f, 0.0f, 21.0f}, 3.00f},
    {"B2", "CLIFF LARGE", "assets/models/island_catalog/pmesh/B2.pmesh", {-21.0f, 0.0f, 21.0f}, 3.00f},
    {"B3", "CLIFF OUTER CORNER", "assets/models/island_catalog/pmesh/B3.pmesh", {-14.0f, 0.0f, 21.0f}, 3.00f},
    {"B4", "CLIFF INNER CORNER", "assets/models/island_catalog/pmesh/B4.pmesh", {-7.0f, 0.0f, 21.0f}, 3.00f},
    {"B5", "CLIFF DIAGONAL", "assets/models/island_catalog/pmesh/B5.pmesh", {0.0f, 0.0f, 21.0f}, 3.00f},
    {"B6", "CLIFF TOP", "assets/models/island_catalog/pmesh/B6.pmesh", {7.0f, 0.0f, 21.0f}, 3.00f},
    {"B7", "CLIFF STEPS", "assets/models/island_catalog/pmesh/B7.pmesh", {14.0f, 0.0f, 21.0f}, 3.00f},
    {"B8", "CLIFF CAVE OPENING", "assets/models/island_catalog/pmesh/B8.pmesh", {21.0f, 0.0f, 21.0f}, 3.00f},
    {"B9", "CLIFF CAVE BLOCK", "assets/models/island_catalog/pmesh/B9.pmesh", {28.0f, 0.0f, 21.0f}, 3.00f},

    {"C7", "GRASS PATCH", "assets/models/island_catalog/pmesh/C7.pmesh", {21.0f, 0.0f, 30.0f}, 1.20f},

    {"D1", "TIMBER PLATFORM", "assets/models/island_catalog/pmesh/D1.pmesh", {-21.0f, 0.0f, 39.0f}, 1.20f},
    {"D2", "LOOSE PLATFORM PLANKS", "assets/models/island_catalog/pmesh/D2.pmesh", {-14.0f, 0.0f, 39.0f}, 1.20f},
    {"D3", "SMALL DOCK", "assets/models/island_catalog/pmesh/D3.pmesh", {-7.0f, 0.0f, 39.0f}, 0.85f},
    {"D4", "LARGE DOCK", "assets/models/island_catalog/pmesh/D4.pmesh", {0.0f, 0.0f, 39.0f}, 0.70f},
    {"D5", "WOOD BRIDGE", "assets/models/island_catalog/pmesh/D5.pmesh", {7.0f, 0.0f, 39.0f}, 1.30f},
    {"D6", "PLANK FENCE", "assets/models/island_catalog/pmesh/D6.pmesh", {14.0f, 0.0f, 39.0f}, 1.50f},
    {"D7", "FENCE GATE", "assets/models/island_catalog/pmesh/D7.pmesh", {21.0f, 0.0f, 39.0f}, 1.35f},

    {"E1", "FORT WALL", "assets/models/island_catalog/pmesh/E1.pmesh", {-17.5f, 0.0f, 48.0f}, 0.80f},
    {"E2", "FORT WINDOW WALL", "assets/models/island_catalog/pmesh/E2.pmesh", {-10.5f, 0.0f, 48.0f}, 0.80f},
    {"E3", "FORT GATE", "assets/models/island_catalog/pmesh/E3.pmesh", {-3.5f, 0.0f, 48.0f}, 0.80f},
    {"E4", "TOWER BASE DOOR", "assets/models/island_catalog/pmesh/E4.pmesh", {3.5f, 0.0f, 48.0f}, 0.80f},
    {"E5", "WATCH TOWER", "assets/models/island_catalog/pmesh/E5.pmesh", {10.5f, 0.0f, 48.0f}, 0.70f},
    {"E6", "COMPLETE SMALL TOWER", "assets/models/island_catalog/pmesh/E6.pmesh", {17.5f, 0.0f, 48.0f}, 0.60f},

    {"F1", "SHIPWRECK LANDMARK", "assets/models/island_catalog/pmesh/F1.pmesh", {-24.5f, 0.0f, 57.0f}, 0.70f},
    {"F2", "BROKEN MAST", "assets/models/island_catalog/pmesh/F2.pmesh", {-17.5f, 0.0f, 57.0f}, 0.85f},
    {"F3", "PIRATE HIGH FLAG", "assets/models/island_catalog/pmesh/F3.pmesh", {-10.5f, 0.0f, 57.0f}, 0.85f},
    {"F4", "CANOE", "assets/models/island_catalog/pmesh/F4.pmesh", {-3.5f, 0.0f, 57.0f}, 1.30f},
    {"F5", "STONE CAMPFIRE", "assets/models/island_catalog/pmesh/F5.pmesh", {3.5f, 0.0f, 57.0f}, 1.50f},
    {"F6", "TREASURE CHEST", "assets/models/island_catalog/pmesh/F6.pmesh", {10.5f, 0.0f, 57.0f}, 1.20f},
    {"F7", "BOTTLE CRATE", "assets/models/island_catalog/pmesh/F7.pmesh", {17.5f, 0.0f, 57.0f}, 1.00f},
    {"F8", "BARREL", "assets/models/island_catalog/pmesh/F8.pmesh", {24.5f, 0.0f, 57.0f}, 1.20f},

    {"G1", "QUATERNIUS ROCK 1", "assets/models/island_catalog/pmesh/G1.pmesh", {-14.0f, 0.0f, 66.0f}, 0.85f},
    {"G2", "QUATERNIUS ROCK 2", "assets/models/island_catalog/pmesh/G2.pmesh", {-7.0f, 0.0f, 66.0f}, 0.90f},
    {"G3", "QUATERNIUS ROCK 3", "assets/models/island_catalog/pmesh/G3.pmesh", {0.0f, 0.0f, 66.0f}, 0.80f},
    {"G4", "QUATERNIUS ROCK 4", "assets/models/island_catalog/pmesh/G4.pmesh", {7.0f, 0.0f, 66.0f}, 0.82f},
    {"G5", "QUATERNIUS ROCK 5", "assets/models/island_catalog/pmesh/G5.pmesh", {14.0f, 0.0f, 66.0f}, 0.78f},

    {"H3", "UNIFIED QUATERNIUS PALM", "assets/models/island_catalog/pmesh/H3.pmesh", {-10.5f, 0.0f, 75.0f}, 0.86f},
    {"H6", "QUATERNIUS BUSH", "assets/models/island_catalog/pmesh/H6.pmesh", {10.5f, 0.0f, 75.0f}, 0.78f},
    {"H7", "QUATERNIUS LARGE BUSH", "assets/models/island_catalog/pmesh/H7.pmesh", {17.5f, 0.0f, 75.0f}, 0.72f},
    {"H8", "QUATERNIUS GRASS", "assets/models/island_catalog/pmesh/H8.pmesh", {24.5f, 0.0f, 75.0f}, 0.86f}
}};

IslandAssetProfile IslandCatalogProfile(const IslandCatalogDefinition& definition)
{
    IslandAssetProfile profile;
    switch (definition.id[0])
    {
    case 'A':
        profile.category = IslandAssetCategory::Rock;
        profile.collision = IslandAssetCollision::Bounds;
        profile.zoneMask = IslandZoneBeach | IslandZoneLowland | IslandZoneHighland;
        profile.roleMask = IslandRoleDressing | IslandRoleCover;
        profile.footprintRadius = 1.15f;
        profile.clearanceRadius = 1.45f;
        profile.minScale = 0.72f;
        profile.maxScale = 1.32f;
        profile.maxSlopeDegrees = 32.0f;
        profile.spawnWeight = 1.25f;
        break;
    case 'B':
        profile.category = IslandAssetCategory::Cliff;
        profile.collision = definition.id[1] == '7'
            ? IslandAssetCollision::Walkable
            : IslandAssetCollision::Bounds;
        profile.zoneMask = IslandZoneHighland | IslandZoneCliff;
        profile.roleMask = IslandRoleBoundary | IslandRoleLandmark;
        profile.footprintRadius = 2.6f;
        profile.clearanceRadius = 2.9f;
        profile.minScale = 0.86f;
        profile.maxScale = 1.15f;
        profile.minSlopeDegrees = 8.0f;
        profile.maxSlopeDegrees = 58.0f;
        profile.spawnWeight = 0.52f;
        profile.alignToSurface = true;
        if (definition.id[1] == '7')
        {
            profile.roleMask |= IslandRoleTraversal;
        }
        if (definition.id[1] == '8')
        {
            profile.roleMask |= IslandRoleGateway;
        }
        break;
    case 'C':
        profile.category = IslandAssetCategory::Vegetation;
        profile.collision = definition.id[1] == '7'
            ? IslandAssetCollision::None
            : IslandAssetCollision::Bounds;
        profile.zoneMask = IslandZoneLowland | IslandZoneHighland;
        profile.roleMask = IslandRoleDressing;
        profile.footprintRadius = definition.id[1] == '7' ? 0.65f : 1.0f;
        profile.clearanceRadius = definition.id[1] == '7' ? 0.45f : 1.25f;
        profile.minScale = 0.78f;
        profile.maxScale = 1.28f;
        profile.maxSlopeDegrees = 22.0f;
        profile.spawnWeight = definition.id[1] == '7' ? 2.8f : 1.65f;
        profile.blocksVegetation = definition.id[1] != '7';
        profile.windResponsive = true;
        break;
    case 'D':
        profile.category = IslandAssetCategory::Traversal;
        profile.collision = IslandAssetCollision::Walkable;
        profile.zoneMask = IslandZoneBeach | IslandZoneWaterEdge | IslandZonePath;
        profile.roleMask = IslandRoleTraversal;
        profile.footprintRadius = 2.0f;
        profile.clearanceRadius = 2.2f;
        profile.minScale = 0.92f;
        profile.maxScale = 1.08f;
        profile.maxSlopeDegrees = 14.0f;
        profile.spawnWeight = 0.34f;
        if (definition.id[1] == '7')
        {
            profile.roleMask |= IslandRoleGateway;
        }
        break;
    case 'E':
        profile.category = IslandAssetCategory::Structure;
        profile.collision = IslandAssetCollision::Bounds;
        profile.zoneMask = IslandZoneLowland | IslandZoneHighland | IslandZonePoi;
        profile.roleMask = IslandRoleBoundary | IslandRoleLandmark;
        profile.footprintRadius = 2.4f;
        profile.clearanceRadius = 3.0f;
        profile.minScale = 0.96f;
        profile.maxScale = 1.04f;
        profile.maxSlopeDegrees = 8.0f;
        profile.spawnWeight = 0.18f;
        profile.minTier = 2;
        if (definition.id[1] == '3' || definition.id[1] == '4')
        {
            profile.roleMask |= IslandRoleGateway;
        }
        break;
    case 'F':
        profile.category = IslandAssetCategory::StoryProp;
        profile.collision = IslandAssetCollision::Bounds;
        profile.zoneMask = IslandZoneBeach | IslandZoneLowland | IslandZonePath | IslandZonePoi;
        profile.roleMask = IslandRoleStory;
        profile.footprintRadius = 1.0f;
        profile.clearanceRadius = 1.35f;
        profile.minScale = 0.90f;
        profile.maxScale = 1.12f;
        profile.maxSlopeDegrees = 18.0f;
        profile.spawnWeight = 0.38f;
        if (definition.id[1] == '1' || definition.id[1] == '2' || definition.id[1] == '3')
        {
            profile.roleMask |= IslandRoleLandmark;
            profile.footprintRadius = 2.2f;
            profile.clearanceRadius = 2.8f;
            profile.spawnWeight = 0.12f;
        }
        if (definition.id[1] == '4')
        {
            profile.zoneMask = IslandZoneBeach | IslandZoneWaterEdge;
        }
        if (definition.id[1] == '5' || definition.id[1] == '6')
        {
            profile.roleMask |= IslandRoleLandmark;
        }
        break;
    case 'G':
        profile.category = IslandAssetCategory::Rock;
        profile.collision = IslandAssetCollision::Bounds;
        profile.zoneMask = IslandZoneBeach | IslandZoneLowland | IslandZoneHighland;
        profile.roleMask = IslandRoleDressing | IslandRoleCover;
        profile.footprintRadius = 1.05f;
        profile.clearanceRadius = 1.35f;
        profile.minScale = 0.82f;
        profile.maxScale = 1.42f;
        profile.maxSlopeDegrees = 34.0f;
        profile.spawnWeight = 1.10f;
        break;
    case 'H':
        profile.category = IslandAssetCategory::Vegetation;
        profile.collision = definition.id[1] >= '6'
            ? IslandAssetCollision::None
            : IslandAssetCollision::Bounds;
        profile.zoneMask = IslandZoneBeach | IslandZoneLowland | IslandZoneHighland;
        profile.roleMask = IslandRoleDressing;
        profile.footprintRadius = definition.id[1] == '6'
            ? 0.70f
            : (definition.id[1] == '7' ? 1.05f : (definition.id[1] == '8' ? 0.62f : 0.95f));
        profile.clearanceRadius = definition.id[1] == '6'
            ? 0.72f
            : (definition.id[1] == '7' ? 1.10f : (definition.id[1] == '8' ? 0.68f : 1.20f));
        profile.minScale = 0.78f;
        profile.maxScale = 1.24f;
        profile.maxSlopeDegrees = 24.0f;
        profile.spawnWeight = definition.id[1] == '6'
            ? 1.85f
            : (definition.id[1] == '7' ? 1.30f : (definition.id[1] == '8' ? 2.40f : 1.55f));
        profile.blocksVegetation = definition.id[1] < '6';
        profile.windResponsive = true;
        break;
    default:
        break;
    }
    return profile;
}

float IslandCatalogMetricScale(IslandAssetCategory category)
{
    switch (category)
    {
    case IslandAssetCategory::Traversal:
    case IslandAssetCategory::Structure:
    case IslandAssetCategory::StoryProp:
        return kIslandHumanScaleMetric;
    default:
        return 1.0f;
    }
}

bool IsLooseCargoCatalogAsset(const IslandCatalogDefinition& definition)
{
    return std::strcmp(definition.id, "F6") == 0 ||
        std::strcmp(definition.id, "F7") == 0 ||
        std::strcmp(definition.id, "F8") == 0;
}

const char* IslandAssetCategoryName(IslandAssetCategory category)
{
    switch (category)
    {
    case IslandAssetCategory::Rock: return "ROCK";
    case IslandAssetCategory::Cliff: return "CLIFF";
    case IslandAssetCategory::Vegetation: return "PLANT";
    case IslandAssetCategory::Traversal: return "TRAVERSAL";
    case IslandAssetCategory::Structure: return "STRUCTURE";
    case IslandAssetCategory::StoryProp: return "STORY";
    default: return "UNKNOWN";
    }
}

const char* IslandAssetCollisionName(IslandAssetCollision collision)
{
    switch (collision)
    {
    case IslandAssetCollision::None: return "NONE";
    case IslandAssetCollision::Bounds: return "BOUNDS";
    case IslandAssetCollision::Walkable: return "WALKABLE";
    default: return "UNKNOWN";
    }
}

const char* IslandCatalogGlyph(char glyph)
{
    switch (glyph)
    {
    case 'A': return "011101000110001111111000110001";
    case 'B': return "111101000111110100011000111110";
    case 'C': return "011111000010000100001000001111";
    case 'D': return "111101000110001100011000111110";
    case 'E': return "111111000011110100001000011111";
    case 'F': return "111111000011110100001000010000";
    case 'G': return "011111000010111100011000101111";
    case 'H': return "100011000111111100011000110001";
    case 'Q': return "011101000110001101011001001101";
    case '0': return "011101000110011101011100101110";
    case '1': return "001000110000100001000010001110";
    case '2': return "011101000100001001100100011111";
    case '3': return "111100000100001011100000111110";
    case '4': return "100101001011111000100001000010";
    case '5': return "111111000011110000010000111110";
    case '6': return "011101000011110100011000101110";
    case '7': return "111110000100010001000100001000";
    case '8': return "011101000101110100011000101110";
    case '9': return "011101000110001011110000101110";
    default: return "000000000000000000000000000000";
    }
}

CpuMesh MakeIslandCatalogLabelMesh(const char* id)
{
    CpuMesh mesh;
    const XMFLOAT3 plaqueColor = Color(0.055f, 0.075f, 0.085f);
    const XMFLOAT3 glyphColor = Color(1.0f, 0.72f, 0.15f);
    AddBox(mesh, {0.0f, 0.88f, 0.0f}, {0.92f, 0.72f, 0.055f}, plaqueColor, 1.0f, false, false, false);
    AddBox(mesh, {-0.66f, 0.12f, 0.0f}, {0.055f, 0.16f, 0.055f}, Color(0.25f, 0.16f, 0.07f), 1.0f, false, false, false);
    AddBox(mesh, {0.66f, 0.12f, 0.0f}, {0.055f, 0.16f, 0.055f}, Color(0.25f, 0.16f, 0.07f), 1.0f, false, false, false);
    constexpr float pixel = 0.105f;
    for (int character = 0; character < 2 && id[character] != '\0'; ++character)
    {
        const char* pattern = IslandCatalogGlyph(id[character]);
        const float originX = character == 0 ? -0.59f : 0.12f;
        for (int row = 0; row < 7; ++row)
        {
            for (int column = 0; column < 5; ++column)
            {
                if (pattern[row * 5 + column] != '1')
                {
                    continue;
                }
                AddBox(
                    mesh,
                    {originX + static_cast<float>(column) * pixel,
                        1.18f - static_cast<float>(row) * pixel,
                        -0.075f},
                    {pixel * 0.43f, pixel * 0.43f, 0.022f},
                    glyphColor,
                    1.0f,
                    false,
                    false,
                    false);
            }
        }
    }
    return mesh;
}

constexpr std::size_t kMaximumPmeshPayloadBytes = 64u * 1024u * 1024u;

bool LoadPmeshCpu(const char* path, CpuMesh& cpu,
    std::size_t maximumPayloadBytes = kMaximumPmeshPayloadBytes)
{
    cpu = {};
    const std::string resolvedPath = ResolveCubeRigAssetPath(path);
    std::ifstream input(resolvedPath, std::ios::binary);
    if (!input)
    {
        return false;
    }

    std::array<char, 8> magic{};
    uint32_t vertexCount = 0;
    uint32_t indexCount = 0;
    input.read(magic.data(), static_cast<std::streamsize>(magic.size()));
    input.read(reinterpret_cast<char*>(&vertexCount), sizeof(vertexCount));
    input.read(reinterpret_cast<char*>(&indexCount), sizeof(indexCount));
    const std::array<char, 8> expected{{'P', 'M', 'E', 'S', 'H', '0', '1', '\0'}};
    if (!input || magic != expected ||
        vertexCount == 0 || vertexCount >= 65535 ||
        indexCount == 0 || indexCount % 3 != 0)
    {
        return false;
    }

    // Every caller is bounded before allocating, including callers which
    // explicitly pass zero. A tighter per-asset budget can only lower this cap.
    const auto payloadLimit = maximumPayloadBytes
        ? std::min(maximumPayloadBytes, kMaximumPmeshPayloadBytes)
        : kMaximumPmeshPayloadBytes;
    const std::uint64_t payloadBytes =
        static_cast<std::uint64_t>(vertexCount) * sizeof(Vertex) +
        static_cast<std::uint64_t>(indexCount) * sizeof(uint16_t);
    if (payloadBytes > payloadLimit) return false;
    const auto payloadStart = input.tellg();
    if (payloadStart < std::streampos(0)) return false;
    input.seekg(0, std::ios::end);
    const auto fileEnd = input.tellg();
    if (!input || fileEnd < payloadStart ||
        static_cast<std::uint64_t>(fileEnd - payloadStart) != payloadBytes)
        return false;
    input.seekg(payloadStart);
    if (!input) return false;

    CpuMesh candidate;
    candidate.vertices.resize(vertexCount);
    candidate.indices.resize(indexCount);
    input.read(
        reinterpret_cast<char*>(candidate.vertices.data()),
        static_cast<std::streamsize>(sizeof(Vertex) * candidate.vertices.size()));
    input.read(
        reinterpret_cast<char*>(candidate.indices.data()),
        static_cast<std::streamsize>(sizeof(uint16_t) * candidate.indices.size()));
    if (!input) return false;
    for (const auto index : candidate.indices)
        if (index >= vertexCount) return false;
    for (const auto& vertex : candidate.vertices)
    {
        const float fields[]{
            vertex.position.x, vertex.position.y, vertex.position.z,
            vertex.color.x, vertex.color.y, vertex.color.z, vertex.color.w,
            vertex.uv.x, vertex.uv.y, vertex.flags.x, vertex.flags.y};
        for (const float value : fields)
            if (!std::isfinite(value)) return false;
    }
    cpu = std::move(candidate);
    return true;
}

size_t HumanModelProfileIndex(const CharacterAppearance& appearance)
{
    constexpr int profileCount = 4;
    return static_cast<size_t>(((appearance.hat % profileCount) + profileCount) % profileCount);
}

const char* HumanModelProfileName(const CharacterAppearance& appearance)
{
    constexpr std::array<const char*, 4> profiles{
        "adventurer", "farmer", "beach", "king"};
    return profiles[HumanModelProfileIndex(appearance)];
}

const char* HumanModelDisplayName(const CharacterAppearance& appearance)
{
    constexpr std::array<const char*, 4> names{
        "ADVENTURER", "FARMER", "BEACH", "KING"};
    return names[HumanModelProfileIndex(appearance)];
}

struct HumanBakedClipSpec
{
    const char* pathName = "idle";
    size_t frameCount = 1;
    float duration = 1.0f;
    bool loop = true;
};

const HumanBakedClipSpec& HumanBakedAnimationSpec(HumanBakedClip clip)
{
    static const std::array<HumanBakedClipSpec, kHumanBakedClipCount> specs{{
        {"idle", 6, 50.0f / 30.0f, true},
        {"walk", 10, 40.0f / 30.0f, true},
        {"run", 8, 24.0f / 30.0f, true},
        {"sword_slash", 10, 31.0f / 30.0f, false},
        {"punch", 8, 25.0f / 30.0f, false},
        {"gun_shoot", 7, 18.0f / 30.0f, false},
        {"hit", 6, 17.0f / 30.0f, false},
        {"death", 10, 32.0f / 30.0f, false},
    }};
    return specs[static_cast<size_t>(clip)];
}

bool LoadHumanBakedAnimationFrameCpu(
    size_t profileIndex,
    HumanBakedClip clip,
    size_t frameIndex,
    CpuMesh& cpu)
{
    constexpr std::array<const char*, 4> profiles{
        "adventurer", "farmer", "beach", "king"};
    if (profileIndex >= profiles.size()) return false;
    const HumanBakedClipSpec& spec = HumanBakedAnimationSpec(clip);
    char path[224]{};
    std::snprintf(
        path,
        sizeof(path),
        "assets/models/characters/pmesh/%s/animations/%s/frame_%02zu.pmesh",
        profiles[profileIndex],
        spec.pathName,
        frameIndex);
    return LoadPmeshCpu(path, cpu);
}

bool LoadHumanVisualPartCpu(
    const CharacterAppearance& appearance,
    size_t partIndex,
    CpuMesh& cpu)
{
    char path[192]{};
    std::snprintf(
        path,
        sizeof(path),
        "assets/models/characters/pmesh/%s/part_%02zu.pmesh",
        HumanModelProfileName(appearance),
        partIndex);
    return LoadPmeshCpu(path, cpu);
}

CpuMesh LoadStaticHumanVisualCpu(const CharacterAppearance& appearance)
{
    char bodyPath[192]{};
    std::snprintf(
        bodyPath,
        sizeof(bodyPath),
        "assets/models/characters/pmesh/%s/body.pmesh",
        HumanModelProfileName(appearance));
    CpuMesh closedBody;
    if (LoadPmeshCpu(bodyPath, closedBody))
        return closedBody;

    constexpr std::array<CubeRigNodeId, kHumanVisualPartCount> nodes{
        CubeRigNodeId::Hips,
        CubeRigNodeId::Spine,
        CubeRigNodeId::Chest,
        CubeRigNodeId::Head,
        CubeRigNodeId::LeftShoulder,
        CubeRigNodeId::LeftElbow,
        CubeRigNodeId::LeftWrist,
        CubeRigNodeId::RightShoulder,
        CubeRigNodeId::RightElbow,
        CubeRigNodeId::RightWrist,
        CubeRigNodeId::LeftHip,
        CubeRigNodeId::LeftKnee,
        CubeRigNodeId::LeftAnkle,
        CubeRigNodeId::RightHip,
        CubeRigNodeId::RightKnee,
        CubeRigNodeId::RightAnkle};
    CpuMesh combined;
    const CubeRigModelPose pose = EvaluateCubeRigModelPose(CubeRigRestPose());
    for (size_t partIndex = 0; partIndex < nodes.size(); ++partIndex)
    {
        CpuMesh part;
        if (!LoadHumanVisualPartCpu(appearance, partIndex, part))
            continue;
        const uint16_t baseVertex = static_cast<uint16_t>(combined.vertices.size());
        const XMMATRIX transform = pose.nodes[static_cast<size_t>(nodes[partIndex])];
        for (Vertex vertex : part.vertices)
        {
            XMStoreFloat3(
                &vertex.position,
                XMVector3TransformCoord(XMLoadFloat3(&vertex.position), transform));
            combined.vertices.push_back(vertex);
        }
        for (uint16_t index : part.indices)
        {
            combined.indices.push_back(static_cast<uint16_t>(baseVertex + index));
        }
    }
    return combined;
}

CpuMesh LoadFirstPersonHumanArmCpu(const CharacterAppearance& appearance)
{
    CpuMesh combined;
    const auto append = [&combined](const CpuMesh& part, const XMFLOAT3& offset)
    {
        const uint16_t baseVertex = static_cast<uint16_t>(combined.vertices.size());
        for (Vertex vertex : part.vertices)
        {
            vertex.position.x += offset.x;
            vertex.position.y += offset.y;
            vertex.position.z += offset.z;
            combined.vertices.push_back(vertex);
        }
        for (uint16_t index : part.indices)
            combined.indices.push_back(static_cast<uint16_t>(baseVertex + index));
    };
    CpuMesh forearm;
    if (LoadHumanVisualPartCpu(appearance, 8, forearm))
        append(forearm, {0.0f, 0.0f, 0.0f});
    CpuMesh hand;
    if (LoadHumanVisualPartCpu(appearance, 9, hand))
        append(hand, {0.0f, -0.34f, 0.03f});
    return combined;
}

void AttachIslandCatalogCollision(
    CpuMesh& cpu,
    const IslandAssetProfile& profile)
{
    if (profile.collision == IslandAssetCollision::None ||
        cpu.vertices.empty())
    {
        return;
    }

    float minX = cpu.vertices.front().position.x;
    float maxX = minX;
    float minY = cpu.vertices.front().position.y;
    float maxY = minY;
    float minZ = cpu.vertices.front().position.z;
    float maxZ = minZ;
    for (const Vertex& vertex : cpu.vertices)
    {
        minX = std::min(minX, vertex.position.x);
        maxX = std::max(maxX, vertex.position.x);
        minY = std::min(minY, vertex.position.y);
        maxY = std::max(maxY, vertex.position.y);
        minZ = std::min(minZ, vertex.position.z);
        maxZ = std::max(maxZ, vertex.position.z);
    }

    float horizontalScale = 0.72f;
    if (profile.category == IslandAssetCategory::Vegetation)
    {
        // Palm collision should describe the trunk, not the leaf canopy.
        horizontalScale = 0.24f;
    }
    else if (profile.category == IslandAssetCategory::Traversal)
    {
        horizontalScale = 0.92f;
    }
    const float authoredHalfX = std::max(0.06f, (maxX - minX) * 0.5f);
    const float authoredHalfZ = std::max(0.06f, (maxZ - minZ) * 0.5f);
    const float profileHalf = std::max(0.08f, profile.footprintRadius * horizontalScale);
    MeshColliderBox box;
    box.center = {
        (minX + maxX) * 0.5f,
        (minY + maxY) * 0.5f,
        (minZ + maxZ) * 0.5f};
    box.half = {
        std::min(authoredHalfX, profileHalf),
        std::max(0.06f, (maxY - minY) * 0.5f),
        std::min(authoredHalfZ, profileHalf)};
    box.blocksActors = true;
    box.blocksShots = true;
    cpu.collisionBoxes.push_back(box);
}

void BuildIslandCatalogMeshes()
{
    static_assert(kIslandCatalogDefinitions.size() <= UINT32_MAX);
    const auto factoryGeneration = std::make_shared<const PirateRender::OriginalRenderMeshCatalogGenerationCpu>();
    g_islandCatalogFactoryGeneration = factoryGeneration;
    g_islandCatalogLoadedCount = 0;
    g_islandCatalogMetadataErrorCount = 0;
    for (size_t i = 0; i < kIslandCatalogDefinitions.size(); ++i)
    {
        const IslandAssetProfile profile = IslandCatalogProfile(kIslandCatalogDefinitions[i]);
        if (profile.zoneMask == 0 ||
            profile.roleMask == 0 ||
            profile.footprintRadius <= 0.0f ||
            profile.clearanceRadius < profile.footprintRadius ||
            profile.minScale <= 0.0f ||
            profile.maxScale < profile.minScale ||
            profile.spawnWeight <= 0.0f ||
            profile.minTier > profile.maxTier)
        {
            ++g_islandCatalogMetadataErrorCount;
        }
        CpuMesh cpu;
        if (LoadPmeshCpu(kIslandCatalogDefinitions[i].meshPath, cpu))
        {
            AttachIslandCatalogCollision(cpu, profile);
            g_islandCatalogMeshes[i] = CreateRenderMesh(cpu);
            if (!OriginalRenderMeshPairMatchesFactory(g_islandCatalogMeshes[i]))
                throw std::runtime_error("Original catalog upload lost its actual factory VB/IB pair.");
            g_islandCatalogMeshes[i].originalBufferFactory =
                PirateRender::OriginalRenderMeshFactoryCpu::WithIslandCatalog(
                    g_islandCatalogMeshes[i].originalBufferFactory,
                    static_cast<std::uint32_t>(i),factoryGeneration);
            ++g_islandCatalogLoadedCount;
        }
        else
        {
            g_islandCatalogMeshes[i] = RenderMesh{};
        }
        g_islandCatalogLabelMeshes[i] = CreateRenderMesh(
            MakeIslandCatalogLabelMesh(kIslandCatalogDefinitions[i].id));
        if (std::strcmp(kIslandCatalogDefinitions[i].id, "H3") == 0)
        {
            // One authored palm model is used by the editor, towns, wild
            // islands and showcase islands so their silhouettes stay unified.
            g_palmTrunkMesh = PirateRender::CopyOriginalRenderMeshProductCpu(g_islandCatalogMeshes[i]);
        }
    }

    const std::array<const char*, 2> islandBodyPaths{{
        "assets/models/external_trials/pmesh/I1.pmesh",
        "assets/models/external_trials/pmesh/I2.pmesh",
    }};
    for (size_t i = 0; i < islandBodyPaths.size(); ++i)
    {
        CpuMesh bodyCpu;
        g_externalIslandBodyMeshes[i] = LoadPmeshCpu(islandBodyPaths[i], bodyCpu)
            ? CreateRenderMesh(bodyCpu)
            : RenderMesh{};
    }
}

void PopulateActionTestIslandCatalog()
{
    for (size_t i = 0; i < kIslandCatalogDefinitions.size(); ++i)
    {
        if (!g_islandCatalogMeshes[i].vertexBuffer)
        {
            continue;
        }
        const IslandCatalogDefinition& definition = kIslandCatalogDefinitions[i];
        Object object;
        object.mesh = g_islandCatalogMeshes[i];
        object.position = {
            definition.position.x,
            DeckGroundY(),
            definition.position.z};
        object.scale = {definition.scale, definition.scale, definition.scale};
        object.foliageSurface = definition.id[0] == 'C' || definition.id[0] == 'H';
        object.windResponsive = definition.id[0] == 'C' || definition.id[0] == 'H';
        object.foliageWindPhase = static_cast<float>(i) * 0.47f;
        g_shipDeckObjects.push_back(object);

        Object label;
        label.mesh = g_islandCatalogLabelMeshes[i];
        label.position = {
            definition.position.x,
            DeckGroundY(),
            definition.position.z - 2.55f};
        label.scale = {1.05f, 1.05f, 1.05f};
        g_shipDeckObjects.push_back(label);
    }

}

int IslandCatalogIndexById(const char* id)
{
    for (size_t i = 0; i < kIslandCatalogDefinitions.size(); ++i)
    {
        if (std::strcmp(kIslandCatalogDefinitions[i].id, id) == 0)
        {
            return static_cast<int>(i);
        }
    }
    return -1;
}

void AppendPirateCampCatalogDressing(
    const Island& island,
    const XMFLOAT3& campLocal,
    std::vector<Object>& objects)
{
    // Legacy layout reference only. Gameplay streaming no longer calls this;
    // catalog props must be considered as part of a future authored island.
    struct CampProp
    {
        const char* id;
        XMFLOAT3 offset;
        float yaw;
        float scale;
        int minTier;
    };
    const bool fortified = island.boss || island.tier >= 3;
    const std::array<CampProp, 9> props{{
        {"F3", {-7.4f, 0.0f, -1.8f}, 0.18f, 0.92f, 1},
        {"F5", {0.0f, 0.0f, -4.8f}, 0.0f, 1.08f, 1},
        {"D1", {3.5f, 0.0f, -1.4f}, XM_PIDIV2, 0.82f, 1},
        {"D6", {-8.8f, 0.0f, 3.0f}, 0.12f, 0.92f, 1},
        {"D6", {8.6f, 0.0f, 3.4f}, -0.14f, 0.92f, 1},
        {"D7", {0.0f, 0.0f, -9.0f}, kPi, 0.92f, 2},
        {"E1", {-7.0f, 0.0f, 8.0f}, 0.0f, 0.62f, 3},
        {"E3", {0.0f, 0.0f, 9.0f}, 0.0f, 0.62f, 3},
        {"E5", {7.4f, 0.0f, 8.2f}, 0.16f, 0.58f, 3},
    }};

    for (const CampProp& prop : props)
    {
        if (island.tier < prop.minTier || (!fortified && prop.id[0] == 'E'))
        {
            continue;
        }
        const int assetIndex = IslandCatalogIndexById(prop.id);
        if (assetIndex < 0 || !g_islandCatalogMeshes[static_cast<size_t>(assetIndex)].vertexBuffer)
        {
            continue;
        }
        const IslandCatalogDefinition& definition = kIslandCatalogDefinitions[static_cast<size_t>(assetIndex)];
        const IslandAssetProfile profile = IslandCatalogProfile(definition);
        Object object;
        object.mesh = g_islandCatalogMeshes[static_cast<size_t>(assetIndex)];
        const float localX = campLocal.x + prop.offset.x;
        const float localZ = campLocal.z + prop.offset.z;
        object.position = {
            island.position.x + localX,
            IslandLocalHeightAt(island, localX, localZ),
            island.position.z + localZ};
        object.rotation = {0.0f, prop.yaw, 0.0f};
        const float finalScale =
            definition.scale *
            prop.scale *
            (island.boss ? 1.10f : 1.0f) *
            IslandCatalogMetricScale(profile.category);
        object.scale = {finalScale, finalScale, finalScale};
        objects.push_back(object);
    }
}

const IslandCatalogDefinition* NearestIslandCatalogDefinition(const XMFLOAT3& position)
{
    const IslandCatalogDefinition* nearest = nullptr;
    float nearestDistanceSq = 1.0e30f;
    for (const IslandCatalogDefinition& definition : kIslandCatalogDefinitions)
    {
        const float dx = position.x - definition.position.x;
        const float dz = position.z - definition.position.z;
        const float distanceSq = dx * dx + dz * dz;
        if (distanceSq < nearestDistanceSq)
        {
            nearestDistanceSq = distanceSq;
            nearest = &definition;
        }
    }
    return nearest;
}

struct GeneratedIslandModuleSlot
{
    IslandAssetCategory category = IslandAssetCategory::Rock;
    uint32_t zone = IslandZoneLowland;
    float angleOffset = 0.0f;
    float radiusRatio = 0.5f;
    float scaleJitter = 0.0f;
};

struct GeneratedIslandPlacement
{
    XMFLOAT3 localPosition{0.0f, 0.0f, 0.0f};
    float clearanceRadius = 0.0f;
};

struct GeneratedIslandModuleBuildResult
{
    int placed = 0;
    int rejected = 0;
};

GeneratedIslandModuleBuildResult AppendBirthModelShowcaseModules(
    const Island& island,
    std::vector<Object>& objects)
{
    GeneratedIslandModuleBuildResult result;
    const int showcaseIndex = BirthModelShowcaseIslandIndex(island);
    if (showcaseIndex < 0)
    {
        return result;
    }

    struct ShowcasePlacement
    {
        int islandIndex;
        const char* assetId;
        XMFLOAT3 local;
        float scale;
        float yaw;
    };
    const std::array<ShowcasePlacement, 16> placements{{
        {0, "G1", {-12.0f, 0.0f, -4.0f}, 1.10f, 0.15f},
        {0, "G2", {-5.5f, 0.0f, 6.0f}, 1.22f, -0.40f},
        {0, "G3", {2.0f, 0.0f, -6.5f}, 0.92f, 0.72f},
        {0, "G4", {8.5f, 0.0f, 5.0f}, 1.08f, -0.18f},
        {0, "G5", {13.0f, 0.0f, -4.5f}, 0.96f, 0.46f},

        {1, "H3", {-12.0f, 0.0f, -4.0f}, 0.92f, 0.12f},
        {1, "H3", {-6.0f, 0.0f, 7.0f}, 0.95f, -0.36f},
        {1, "H3", {0.0f, 0.0f, -7.0f}, 0.90f, 0.54f},
        {1, "H3", {7.0f, 0.0f, 6.0f}, 0.94f, -0.12f},
        {1, "H3", {12.5f, 0.0f, -3.5f}, 0.96f, 0.38f},

        {2, "H6", {-9.0f, 0.0f, -3.0f}, 0.92f, 0.10f},
        {2, "H7", {1.0f, 0.0f, 6.0f}, 0.88f, -0.32f},
        {2, "H8", {9.0f, 0.0f, -4.0f}, 1.18f, 0.44f},
        {2, "G2", {-3.0f, 0.0f, -8.0f}, 0.74f, -0.18f},
        {2, "H3", {10.0f, 0.0f, 7.0f}, 0.82f, 0.28f},
        {2, "H6", {-11.0f, 0.0f, 8.0f}, 0.72f, 0.62f},
    }};

    for (const ShowcasePlacement& placement : placements)
    {
        if (placement.islandIndex != showcaseIndex)
        {
            continue;
        }
        const int assetIndex = IslandCatalogIndexById(placement.assetId);
        if (assetIndex < 0 ||
            !g_islandCatalogMeshes[static_cast<size_t>(assetIndex)].vertexBuffer)
        {
            ++result.rejected;
            continue;
        }
        const IslandCatalogDefinition& definition =
            kIslandCatalogDefinitions[static_cast<size_t>(assetIndex)];
        const IslandAssetProfile profile = IslandCatalogProfile(definition);
        Object module;
        module.mesh = g_islandCatalogMeshes[static_cast<size_t>(assetIndex)];
        module.position = {
            island.position.x + placement.local.x,
            island.position.y + 0.04f + profile.verticalOffset,
            island.position.z + placement.local.z};
        module.rotation = {0.0f, placement.yaw, 0.0f};
        const float finalScale = definition.scale * placement.scale;
        module.scale = {finalScale, finalScale, finalScale};
        module.foliageSurface = profile.category == IslandAssetCategory::Vegetation;
        module.windResponsive = profile.windResponsive;
        module.foliageWindPhase = static_cast<float>(assetIndex) * 0.47f;
        objects.push_back(module);
        ++result.placed;
    }
    return result;
}

int SelectIslandCatalogAsset(
    IslandAssetCategory category,
    uint32_t zone,
    int tier,
    float selection)
{
    float totalWeight = 0.0f;
    for (const IslandCatalogDefinition& definition : kIslandCatalogDefinitions)
    {
        const IslandAssetProfile profile = IslandCatalogProfile(definition);
        if (!IsLooseCargoCatalogAsset(definition) &&
            profile.category == category &&
            (profile.zoneMask & zone) != 0 &&
            tier >= profile.minTier &&
            tier <= profile.maxTier)
        {
            totalWeight += profile.spawnWeight;
        }
    }
    if (totalWeight <= 0.0f)
    {
        return -1;
    }

    float target = std::clamp(selection, 0.0f, 0.9999f) * totalWeight;
    for (size_t i = 0; i < kIslandCatalogDefinitions.size(); ++i)
    {
        const IslandCatalogDefinition& definition = kIslandCatalogDefinitions[i];
        const IslandAssetProfile profile = IslandCatalogProfile(definition);
        if (IsLooseCargoCatalogAsset(definition) ||
            profile.category != category ||
            (profile.zoneMask & zone) == 0 ||
            tier < profile.minTier ||
            tier > profile.maxTier)
        {
            continue;
        }
        target -= profile.spawnWeight;
        if (target <= 0.0f)
        {
            return static_cast<int>(i);
        }
    }
    return -1;
}

bool IslandModuleMatchesZone(
    const Island& island,
    const IslandTraversalLayout& layout,
    uint32_t zone,
    const XMFLOAT3& localPosition)
{
    const float angle = std::atan2(localPosition.z, localPosition.x);
    const float dryRadius = std::max(
        0.5f,
        SampleIslandCoastAtAngle(island, angle).dryRadius);
    const float edgeRatio =
        std::sqrt(
            localPosition.x * localPosition.x +
            localPosition.z * localPosition.z) /
        dryRadius;
    const float poiDx = localPosition.x - layout.poiLocal.x;
    const float poiDz = localPosition.z - layout.poiLocal.z;
    const float poiDistance = std::sqrt(poiDx * poiDx + poiDz * poiDz);
    const float pathDistance = DistanceToIslandMainPath(layout, localPosition);

    bool matches = false;
    if ((zone & IslandZoneBeach) != 0)
    {
        matches = matches || (edgeRatio >= 0.62f && edgeRatio <= 0.90f);
    }
    if ((zone & IslandZoneLowland) != 0)
    {
        matches = matches || (edgeRatio >= 0.22f && edgeRatio <= 0.68f);
    }
    if ((zone & IslandZoneHighland) != 0)
    {
        matches = matches || (edgeRatio >= 0.18f && edgeRatio <= 0.62f);
    }
    if ((zone & IslandZoneCliff) != 0)
    {
        matches = matches || (edgeRatio >= 0.55f && edgeRatio <= 0.82f);
    }
    if ((zone & IslandZoneWaterEdge) != 0)
    {
        matches = matches || (edgeRatio >= 0.78f && edgeRatio <= 0.98f);
    }
    if ((zone & IslandZonePath) != 0)
    {
        matches = matches || pathDistance <= layout.pathHalfWidth;
    }
    if ((zone & IslandZonePoi) != 0)
    {
        matches = matches ||
            (poiDistance >= layout.poiClearanceRadius * 0.62f &&
                poiDistance <= layout.poiClearanceRadius * 1.45f);
    }
    return matches && edgeRatio <= 0.98f;
}

bool IsGeneratedIslandModulePlacementValid(
    const Island& island,
    const IslandTraversalLayout& layout,
    const IslandAssetProfile& profile,
    uint32_t requestedZone,
    float finalScale,
    const XMFLOAT3& localPosition,
    const std::vector<GeneratedIslandPlacement>& accepted)
{
    if (!IslandModuleMatchesZone(island, layout, requestedZone, localPosition))
    {
        return false;
    }

    const float slopeDegrees = IslandTerrainSlopeDegreesAt(
        island,
        localPosition.x,
        localPosition.z,
        std::max(0.55f, profile.footprintRadius * finalScale * 0.45f));
    if (slopeDegrees < profile.minSlopeDegrees ||
        slopeDegrees > profile.maxSlopeDegrees)
    {
        return false;
    }

    const float clearance = profile.clearanceRadius * finalScale;
    const float landingDx = localPosition.x - layout.landingLocal.x;
    const float landingDz = localPosition.z - layout.landingLocal.z;
    const float landingDistance =
        std::sqrt(landingDx * landingDx + landingDz * landingDz);
    if (landingDistance < layout.pathHalfWidth + clearance)
    {
        return false;
    }

    const bool mayOccupyPath =
        profile.category == IslandAssetCategory::Traversal ||
        (requestedZone & IslandZonePath) != 0;
    if (!mayOccupyPath &&
        DistanceToIslandMainPath(layout, localPosition) <
            layout.pathHalfWidth + clearance)
    {
        return false;
}

    for (const GeneratedIslandPlacement& other : accepted)
    {
        const float dx = localPosition.x - other.localPosition.x;
        const float dz = localPosition.z - other.localPosition.z;
        const float minimumDistance = clearance + other.clearanceRadius;
        if (dx * dx + dz * dz < minimumDistance * minimumDistance)
        {
            return false;
        }
    }
    return true;
}

GeneratedIslandModuleBuildResult AppendGeneratedIslandCatalogModules(
    const Island& island,
    std::vector<Object>& objects)
{
    // Legacy placement reference only; detached from gameplay island building.
    // Keep catalog resources available for model review and authored layouts.
    if (IsBirthModelShowcaseIsland(island))
    {
        return AppendBirthModelShowcaseModules(island, objects);
    }
    GeneratedIslandModuleBuildResult result;
    if (island.kind != IslandKind::Wild ||
        (island.gridX == kFirstContractIslandGridX &&
            island.gridZ == kFirstContractIslandGridZ))
    {
        return result;
    }

    const IslandGenerationProfile generation = BuildIslandGenerationProfile(island);
    const IslandTraversalLayout layout = BuildIslandTraversalLayout(island);
    const std::array<GeneratedIslandModuleSlot, 9> slots{{
        {IslandAssetCategory::Rock, IslandZoneBeach, -0.58f, 0.73f, -0.12f},
        {IslandAssetCategory::Rock, IslandZoneBeach, 0.62f, 0.76f, 0.08f},
        {IslandAssetCategory::Vegetation, IslandZoneLowland, 1.46f, 0.47f, 0.04f},
        {IslandAssetCategory::Vegetation, IslandZoneLowland, -1.34f, 0.42f, -0.06f},
        {IslandAssetCategory::Vegetation, IslandZoneHighland, 2.70f, 0.34f, 0.12f},
        {IslandAssetCategory::StoryProp, IslandZonePoi, XM_PI - 0.34f, 0.42f, 0.0f},
        {IslandAssetCategory::Vegetation, IslandZoneLowland, 2.14f, 0.58f, -0.10f},
        {IslandAssetCategory::Rock, IslandZoneHighland, 3.56f, 0.52f, -0.04f},
        {IslandAssetCategory::Vegetation, IslandZoneLowland, -2.30f, 0.56f, 0.08f}
    }};
    std::vector<GeneratedIslandPlacement> accepted;
    accepted.reserve(slots.size());

    for (size_t slotIndex = 0; slotIndex < slots.size(); ++slotIndex)
    {
        const GeneratedIslandModuleSlot& slot = slots[slotIndex];
        uint32_t hash = island.seed ^ (0x9E3779B9u * static_cast<uint32_t>(slotIndex + 1));
        hash ^= hash >> 16;
        hash *= 0x7FEB352Du;
        hash ^= hash >> 15;
        const float selection = static_cast<float>(hash & 0xFFFFu) / 65535.0f;
        const int assetIndex = SelectIslandCatalogAsset(slot.category, slot.zone, island.tier, selection);
        if (assetIndex < 0 || !g_islandCatalogMeshes[static_cast<size_t>(assetIndex)].vertexBuffer)
        {
            ++result.rejected;
            continue;
        }

        const IslandCatalogDefinition& definition =
            kIslandCatalogDefinitions[static_cast<size_t>(assetIndex)];
        const IslandAssetProfile profile = IslandCatalogProfile(definition);
        const float scaleMultiplier = std::clamp(
            1.0f + slot.scaleJitter,
            profile.minScale,
            profile.maxScale);
        const float finalScale =
            definition.scale * scaleMultiplier * IslandCatalogMetricScale(profile.category);

        XMFLOAT3 acceptedLocal{};
        float acceptedAngle = 0.0f;
        bool foundPlacement = false;
        for (int attempt = 0; attempt < 12; ++attempt)
        {
            const int side = attempt % 2 == 0 ? 1 : -1;
            const int step = (attempt + 1) / 2;
            const float angle = generation.landingAngle +
                slot.angleOffset +
                static_cast<float>(side * step) * 0.13f;
            const float radiusJitter =
                static_cast<float>((attempt % 3) - 1) * 0.035f;
            const float coastRatio = IslandTerrainOutlineAtAngle(island, angle);
            const float radialDistance =
                island.radius * coastRatio *
                std::clamp(slot.radiusRatio + radiusJitter, 0.18f, 0.88f);
            XMFLOAT3 candidate{
                std::cos(angle) * radialDistance,
                0.0f,
                std::sin(angle) * radialDistance};
            candidate.y = IslandLocalHeightAt(
                island,
                candidate.x,
                candidate.z);
            if (!IsGeneratedIslandModulePlacementValid(
                    island,
                    layout,
                    profile,
                    slot.zone,
                    finalScale,
                    candidate,
                    accepted))
            {
                continue;
            }
            acceptedLocal = candidate;
            acceptedAngle = angle;
            foundPlacement = true;
            break;
        }
        if (!foundPlacement)
        {
            ++result.rejected;
            continue;
        }

        Object module;
        module.mesh = g_islandCatalogMeshes[static_cast<size_t>(assetIndex)];
        module.position = {
            island.position.x + acceptedLocal.x,
            acceptedLocal.y + profile.verticalOffset,
            island.position.z + acceptedLocal.z};
        module.rotation = {
            0.0f,
            profile.randomYaw
                ? acceptedAngle + selection * XM_2PI
                : acceptedAngle,
            0.0f};
        module.scale = {finalScale, finalScale, finalScale};
        module.foliageSurface = profile.category == IslandAssetCategory::Vegetation;
        module.windResponsive = profile.windResponsive;
        module.foliageWindPhase = selection * XM_2PI;
        objects.push_back(module);
        accepted.push_back({
            acceptedLocal,
            profile.clearanceRadius * finalScale});
        ++result.placed;
    }
    return result;
}

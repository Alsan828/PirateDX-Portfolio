#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

// Temporary TownTest experiment; independent of authored building night gain.
// Keep -16 in sync with the generic mesh shader's discrete ground-tag gate.
inline constexpr float kTownGroundVertexTag = -16.0f;
inline unsigned int g_townGroundTaggedMeshes = 0;
inline uint64_t g_townGroundTaggedVertices = 0;
inline bool g_townGroundGeometryLoaded = false;

// Source-proven outdoor R01 approach only. Exact names deliberately exclude
// chapel tower stairs, other entrances, rails, docks and Blender suffixes.
inline constexpr std::array<const char*, 19> kTownGroundExteriorStepNames = {{
    "R01_step_3_0", "R01_step_3_1", "R01_step_3_2", "R01_step_3_3",
    "R01_step_3_4", "R01_step_3_5", "R01_step_3_6", "R01_step_3_7",
    "R01_step_3_8", "R01_step_3_9", "R01_step_3_10", "R01_step_3_11",
    "R01_step_3_12", "R01_step_3_13", "R01_step_3_14", "R01_step_3_15",
    "R01_step_3_16", "R01_landing_3_16", "I_GW01_step_0_0"
}};
struct TownGroundStepMatch
{
    unsigned int meshes = 0;
    uint64_t vertices = 0;
};
inline std::array<TownGroundStepMatch, kTownGroundExteriorStepNames.size()> g_townGroundStepMatches{};

inline size_t TownGroundExteriorStepIndex(const std::string& name)
{
    for (size_t i = 0; i < kTownGroundExteriorStepNames.size(); ++i)
        if (name == kTownGroundExteriorStepNames[i]) return i;
    return kTownGroundExteriorStepNames.size();
}

// These negative roles leave flags.x, sail motion and positive blade metadata alone.
// Keep the values/side weight in sync with the generic PBR ambient block.
inline constexpr std::array<float, 3> kTownStepFaceTags = {{-17.0f, -18.0f, -19.0f}};
inline constexpr std::array<unsigned int, 3> kTownStepExpectedFaces = {{2, 8, 2}};
inline constexpr float kTownStepSideWeight = 0.50f;
enum class TownStepFace : uint8_t { Tread, Side, Underside };

struct TownStepSideFillParameters
{
    bool requested = false;
    DWORD environmentLength = 0;
    bool validEnvironmentValue = false;
};

inline const TownStepSideFillParameters& GetTownStepSideFillParameters()
{
    static const TownStepSideFillParameters parameters = [] {
        TownStepSideFillParameters value;
        wchar_t text[8]{};
        value.environmentLength = GetEnvironmentVariableW(L"PIRATEDX_TOWN_STEP_SIDE_FILL", text, 8);
        value.validEnvironmentValue = value.environmentLength == 1 && (text[0] == L'0' || text[0] == L'1');
        value.requested = value.validEnvironmentValue && text[0] == L'1';
        return value;
    }();
    return parameters;
}

struct TownStepSideFillAudit
{
    bool applied = false; // Set only after the complete pending world is published.
    const char* reason = "not_loaded";
    const char* failedName = "";
    unsigned int validatedNames = 0;
    std::array<unsigned int, 3> triangles{}; // Complete group only; zero on rejection.
};
inline TownStepSideFillAudit g_townStepSideFillAudit{};

struct TownStepSideFillPlan
{
    std::array<std::array<TownStepFace, 12>, kTownGroundExteriorStepNames.size()> faces{};
    TownStepSideFillAudit audit{};
};

// Read-only validation of all 19 meshes. No flags are changed on any failure path.
inline bool PrepareTownStepSideFillPlan(const std::vector<CpuMesh>& meshes,
    const std::array<size_t, kTownGroundExteriorStepNames.size()>& meshIndices,
    const std::array<TownGroundStepMatch, kTownGroundExteriorStepNames.size()>& matches,
    TownStepSideFillPlan& plan)
{
    plan = {};
    const auto& parameters = GetTownStepSideFillParameters();
    if (!parameters.requested)
    {
        plan.audit.reason = parameters.validEnvironmentValue || parameters.environmentLength == 0
            ? "disabled" : "invalid_environment";
        return false;
    }
    constexpr double heightTolerance = 0.00001;
    for (size_t i = 0; i < matches.size(); ++i)
    {
        const auto reject = [&](const char* reason) {
            plan.audit.reason = reason;
            plan.audit.failedName = kTownGroundExteriorStepNames[i];
            return false;
        };
        if (matches[i].meshes != 1)
            return reject(matches[i].meshes == 0 ? "missing_name" : "duplicate_mesh");
        if (matches[i].vertices != 36 || meshIndices[i] >= meshes.size())
            return reject("mesh_layout");
        const auto& mesh = meshes[meshIndices[i]];
        if (mesh.vertices.size() != 36 || mesh.indices.size() != 36)
            return reject("vertex_count");
        double minimumY = mesh.vertices[0].position.y;
        double maximumY = minimumY;
        for (size_t j = 0; j < mesh.vertices.size(); ++j)
        {
            const auto& vertex = mesh.vertices[j];
            if (mesh.indices[j] != j) return reject("index_layout");
            if (vertex.flags.x != 0 || vertex.flags.y != kTownGroundVertexTag || vertex.color.w != 1)
                return reject("vertex_metadata");
            const auto& p = vertex.position;
            if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z))
                return reject("nonfinite_vertex");
            minimumY = std::min(minimumY, static_cast<double>(p.y));
            maximumY = std::max(maximumY, static_cast<double>(p.y));
        }
        if (maximumY - minimumY <= 2 * heightTolerance) return reject("thin_mesh");
        std::array<unsigned int, 3> counts{};
        for (size_t triangle = 0; triangle < 12; ++triangle)
        {
            const auto& a = mesh.vertices[triangle * 3].position;
            const auto& b = mesh.vertices[triangle * 3 + 1].position;
            const auto& c = mesh.vertices[triangle * 3 + 2].position;
            const double ux = static_cast<double>(b.x) - a.x, uy = static_cast<double>(b.y) - a.y;
            const double uz = static_cast<double>(b.z) - a.z;
            const double vx = static_cast<double>(c.x) - a.x, vy = static_cast<double>(c.y) - a.y;
            const double vz = static_cast<double>(c.z) - a.z;
            const double nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
            const double length = std::sqrt(nx * nx + ny * ny + nz * nz);
            if (!std::isfinite(length) || length <= 1e-10) return reject("degenerate_triangle");
            const auto atHeight = [&](double y) {
                return std::abs(a.y - y) <= heightTolerance && std::abs(b.y - y) <= heightTolerance &&
                    std::abs(c.y - y) <= heightTolerance;
            };
            TownStepFace face;
            if (atHeight(maximumY) && std::abs(ny) / length >= 0.9999) face = TownStepFace::Tread;
            else if (atHeight(minimumY) && std::abs(ny) / length >= 0.9999) face = TownStepFace::Underside;
            else if (std::abs(ny) / length <= 0.0001) face = TownStepFace::Side;
            else return reject("unclassified_triangle");
            plan.faces[i][triangle] = face;
            ++counts[static_cast<size_t>(face)];
        }
        if (counts != kTownStepExpectedFaces) return reject("face_count");
        ++plan.audit.validatedNames;
    }
    for (size_t role = 0; role < plan.audit.triangles.size(); ++role)
        plan.audit.triangles[role] = kTownStepExpectedFaces[role] * plan.audit.validatedNames;
    plan.audit.reason = "validated_pending_publish";
    return true;
}

struct TownGroundVisibilityParameters
{
    int profile = 0;
    DWORD environmentLength = 0;
    bool validEnvironmentValue = false;
};

inline const TownGroundVisibilityParameters& GetTownGroundVisibilityParameters()
{
    static const TownGroundVisibilityParameters parameters = [] {
        TownGroundVisibilityParameters value;
        wchar_t text[8]{};
        value.environmentLength = GetEnvironmentVariableW(L"PIRATEDX_TOWN_GROUND_VISIBILITY", text, 8);
        value.validEnvironmentValue = value.environmentLength == 1 && text[0] >= L'0' && text[0] <= L'3';
        if (value.validEnvironmentValue) value.profile = text[0] - L'0';
        return value;
    }();
    return parameters;
}

inline int TownGroundVisibilityActiveProfile()
{
    if (!g_townGameplayTestActive || g_game.flow != GameFlow::Playing ||
        g_game.scene != SceneKind::WorldMap || g_game.mode != PlayerMode::IslandWalk ||
        !g_game.debugPbrMaterialsEnabled) return 0;
    return GetTownGroundVisibilityParameters().profile;
}

inline float TownGroundVisibilityLevel()
{
    return 0.04f * TownGroundVisibilityActiveProfile();
}

inline void AuditTownGroundVisibility()
{
    if (!g_townGameplayTestActive || !g_townPerfEnabled || !g_townGroundGeometryLoaded) return;
    static bool written = false;
    if (written) return;
    std::ofstream stream(TownPerformanceDirectory() / "ground_visibility.csv");
    std::ofstream steps(TownPerformanceDirectory() / "ground_visibility_steps.csv");
    if (!stream || !steps) return;
    unsigned int matchedNames = 0, stepMeshes = 0;
    uint64_t stepVertices = 0;
    steps << "expected_name,matched,matched_meshes,matched_vertices,side_fill_applied,tread_triangles,side_triangles,underside_triangles\n";
    for (size_t i = 0; i < kTownGroundExteriorStepNames.size(); ++i)
    {
        const auto& match = g_townGroundStepMatches[i];
        const bool matched = match.meshes > 0 && match.vertices > 0;
        if (matched) ++matchedNames;
        stepMeshes += match.meshes;
        stepVertices += match.vertices;
        steps << kTownGroundExteriorStepNames[i] << ',' << matched << ','
            << match.meshes << ',' << match.vertices << ',' << g_townStepSideFillAudit.applied;
        for (auto count : kTownStepExpectedFaces)
            steps << ',' << (g_townStepSideFillAudit.applied ? count : 0);
        steps << '\n';
    }
    const auto& p = GetTownGroundVisibilityParameters();
    stream << "requested_profile,valid_environment_value,environment_length,actual_profile,level,tagged_meshes,tagged_vertices,pbr_enabled,terrain_meshes,terrain_vertices,step_expected_names,step_matched_names,step_meshes,step_vertices,step_inputs_complete"
        ",step_side_requested,step_side_valid_environment,step_side_environment_length,step_side_applied,step_side_active,step_side_reason,step_side_failed_name,step_side_validated_names"
        ",step_tread_triangles,step_side_triangles,step_underside_triangles,step_tread_vertices,step_side_vertices,step_underside_vertices"
        ",step_tread_tag,step_side_tag,step_underside_tag,step_side_weight\n";
    stream << p.profile << ',' << p.validEnvironmentValue << ',' << p.environmentLength << ','
        << TownGroundVisibilityActiveProfile() << ',' << TownGroundVisibilityLevel() << ','
        << g_townGroundTaggedMeshes << ',' << g_townGroundTaggedVertices << ','
        << g_game.debugPbrMaterialsEnabled << ','
        << (g_townGroundTaggedMeshes - stepMeshes) << ',' << (g_townGroundTaggedVertices - stepVertices) << ','
        << kTownGroundExteriorStepNames.size() << ',' << matchedNames << ',' << stepMeshes << ',' << stepVertices << ','
        << (matchedNames == kTownGroundExteriorStepNames.size());
    const auto& side = GetTownStepSideFillParameters();
    const auto& audit = g_townStepSideFillAudit;
    stream << ',' << side.requested << ',' << side.validEnvironmentValue << ',' << side.environmentLength
        << ',' << audit.applied << ',' << (audit.applied && TownGroundVisibilityActiveProfile() > 0)
        << ',' << audit.reason << ',' << audit.failedName << ',' << audit.validatedNames;
    for (auto count : audit.triangles) stream << ',' << count;
    for (auto count : audit.triangles) stream << ',' << count * 3;
    for (auto tag : kTownStepFaceTags) stream << ',' << tag;
    stream << ',' << kTownStepSideWeight << '\n';
    stream.flush();
    steps.flush();
    written = stream.good() && steps.good();
}

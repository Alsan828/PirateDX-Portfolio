#pragma once
#include <bcrypt.h>
#include <new>
#pragma comment(lib, "bcrypt.lib")

// Included after the validated world-light record/CB declarations.
struct TownLightGridAudit
{
    bool requested = false, applied = false;
    bool diskRequested = false, diskApplied = false;
    size_t diskRejected = 0;
    uint32_t sourceX = 0, sourceZ = 0, actualX = 0, actualZ = 0;
    size_t sourceReferences = 0, actualReferences = 0;
    uint32_t sourceMax = 0, actualMax = 0;
    float sourceCell = 0, actualCell = 0;
    const char* result = "not_loaded";
    std::string sourceSha256;
};

inline bool TownLightGrid4mRequested()
{
    // Missing or invalid values request the default candidate; explicit 0
    // retains the source grid. Existing derivation guards still apply.
    static const bool requested = TownEnvironmentFlag(L"PIRATEDX_TOWN_LIGHT_GRID_4M", true);
    return requested;
}

inline bool TownLightGridDiskRequested()
{
    static const bool requested = TownEnvironmentFlag(L"PIRATEDX_TOWN_LIGHT_GRID_DISK", true);
    return requested;
}

inline std::string TownLightGridSha256(const std::vector<uint8_t>& bytes)
{
    // Hash the exact Reader snapshot, never reopen a possibly replaced file.
    struct Handles
    {
        BCRYPT_ALG_HANDLE algorithm = nullptr;
        BCRYPT_HASH_HANDLE hash = nullptr;
        ~Handles()
        {
            if (hash) BCryptDestroyHash(hash);
            if (algorithm) BCryptCloseAlgorithmProvider(algorithm, 0);
        }
    };
    std::vector<uint8_t> object; // Outlives the hash handle's destructor.
    Handles handles;
    if (BCryptOpenAlgorithmProvider(&handles.algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0)
        return {};
    DWORD objectBytes = 0, digestBytes = 0, written = 0;
    if (BCryptGetProperty(handles.algorithm, BCRYPT_OBJECT_LENGTH,
            reinterpret_cast<PUCHAR>(&objectBytes), sizeof(objectBytes), &written, 0) < 0 ||
        BCryptGetProperty(handles.algorithm, BCRYPT_HASH_LENGTH,
            reinterpret_cast<PUCHAR>(&digestBytes), sizeof(digestBytes), &written, 0) < 0 || digestBytes != 32)
        return {};
    object.resize(objectBytes);
    if (BCryptCreateHash(handles.algorithm, &handles.hash, object.data(), objectBytes, nullptr, 0, 0) < 0)
        return {};
    for (size_t offset = 0; offset < bytes.size();)
    {
        const ULONG count = static_cast<ULONG>(std::min<size_t>(bytes.size() - offset, 1024 * 1024));
        if (BCryptHashData(handles.hash, const_cast<PUCHAR>(bytes.data() + offset), count, 0) < 0)
            return {};
        offset += count;
    }
    std::array<uint8_t, 32> digest{};
    if (BCryptFinishHash(handles.hash, digest.data(), static_cast<ULONG>(digest.size()), 0) < 0)
        return {};
    constexpr char hex[] = "0123456789abcdef";
    std::string result;
    result.reserve(64);
    for (uint8_t byte : digest) { result += hex[byte >> 4]; result += hex[byte & 15]; }
    return result;
}

inline TownLightGridAudit DeriveTownLightGrid4m(
    TownWorldLightingConstants& data, std::vector<TownWorldCell>& cells,
    std::vector<uint32_t>& indices, const std::vector<TownWorldLight>& lights,
    float sourceCell, const std::vector<uint8_t>& sourceBytes)
{
    TownLightGridAudit audit;
    audit.requested = TownLightGrid4mRequested();
    audit.diskRequested = TownLightGridDiskRequested();
    audit.sourceX = audit.actualX = data.gridDimensionsCounts.x;
    audit.sourceZ = audit.actualZ = data.gridDimensionsCounts.y;
    audit.sourceCell = audit.actualCell = sourceCell;
    audit.sourceReferences = audit.actualReferences = indices.size();
    for (const auto& c : cells) audit.sourceMax = std::max(audit.sourceMax, c.lightCount);
    audit.actualMax = audit.sourceMax;
    audit.result = "disabled";
    try
    {
        audit.sourceSha256 = TownLightGridSha256(sourceBytes);
        if (audit.sourceSha256.empty()) { audit.result = "sha256_unavailable"; return audit; }
        if (!audit.requested) return audit;

        const double minX = data.gridMinimumCellEnabled.x, minZ = data.gridMinimumCellEnabled.y;
        const double maxX = minX + static_cast<double>(audit.sourceX) * 8;
        const double maxZ = minZ + static_cast<double>(audit.sourceZ) * 8;
        audit.result = "unsupported_grid";
        if (sourceCell != 8.0f || data.gridMinimumCellEnabled.z != 0.125f || !audit.sourceX || !audit.sourceZ ||
            audit.sourceX > 64 || audit.sourceZ > 64 ||
            !std::isfinite(minX) || !std::isfinite(minZ) ||
            minX < -256 || minZ < -256 || maxX > 256 || maxZ > 256 ||
            std::floor(minX / 8) * 8 != minX || std::floor(minZ / 8) * 8 != minZ ||
            cells.size() != static_cast<size_t>(audit.sourceX) * audit.sourceZ)
            return audit;
        audit.result = "unsupported_light_range";
        for (const auto& light : lights)
        {
            const auto& p = light.positionRadius;
            if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z) ||
                !std::isfinite(p.w) || std::abs(p.x) > 256 || std::abs(p.y) > 256 ||
                std::abs(p.z) > 256 || p.w < 1 || p.w > 32)
                return audit;
        }
        // The source package has already passed the original full validation.
        // These guards additionally bound the optional derived allocation.
        constexpr size_t maxReferences = 16000000;
        audit.result = "derived_budget";
        if (indices.size() > maxReferences / 4) return audit;
        size_t referencedCount = 0;
        for (const auto& c : cells)
        {
            // Legal source ranges can overlap. Bound their SUM as well as
            // the source pool, so four copies cannot exceed the budget.
            if (c.lightCount > maxReferences / 4 - referencedCount) return audit;
            referencedCount += c.lightCount;
        }
        const uint32_t nx = audit.sourceX * 2, nz = audit.sourceZ * 2;
        std::vector<TownWorldCell> derivedCells;
        std::vector<uint32_t> derivedIndices;
        derivedCells.reserve(static_cast<size_t>(nx) * nz);
        derivedIndices.reserve(referencedCount * 4);
        uint32_t maxCount = 0;
        size_t diskRejected = 0;
        // Exact binary padding on BOTH cell bounds and light radius. See the
        // finite-domain/rounding proof in TOWN_LIGHT_GRID_4M_EXPERIMENT.
        constexpr double pad = 1.0 / 16.0;
        for (uint32_t z = 0; z < nz; ++z)
        {
            for (uint32_t x = 0; x < nx; ++x)
            {
                const auto& parent = cells[static_cast<size_t>(z / 2) * audit.sourceX + x / 2];
                TownWorldCell child{static_cast<uint32_t>(derivedIndices.size()), 0,
                    parent.zoneOffset, parent.zoneCount};
                const double left = minX + x * 4.0 - pad, right = minX + (x + 1) * 4.0 + pad;
                const double bottom = minZ + z * 4.0 - pad, top = minZ + (z + 1) * 4.0 + pad;
                for (uint32_t n = 0; n < parent.lightCount; ++n)
                {
                    const uint32_t index = indices[parent.lightOffset + n];
                    const auto& p = lights[index].positionRadius;
                    const double radius = static_cast<double>(p.w) + pad;
                    const bool separated = static_cast<double>(p.x) + radius < left ||
                        static_cast<double>(p.x) - radius > right ||
                        static_cast<double>(p.z) + radius < bottom ||
                        static_cast<double>(p.z) - radius > top;
                    if (separated) continue;
                    if (audit.diskRequested)
                    {
                        // A sphere cannot reach this cell if even its XZ disk
                        // misses the expanded rectangle. Keep both existing
                        // 1/16-unit pads and tangencies; never test receiver Y.
                        const double dx = std::max({left - static_cast<double>(p.x),
                            static_cast<double>(p.x) - right, 0.0});
                        const double dz = std::max({bottom - static_cast<double>(p.z),
                            static_cast<double>(p.z) - top, 0.0});
                        if (dx * dx + dz * dz > radius * radius)
                        {
                            ++diskRejected;
                            continue;
                        }
                    }
                    derivedIndices.push_back(index); // Stable subsequence of this parent only.
                    ++child.lightCount;
                }
                maxCount = std::max(maxCount, child.lightCount);
                derivedCells.push_back(child);
            }
        }
        // Publish all derived CPU state together; subsequent SRV failures
        // still follow the original throwing loader, never a partial fallback.
        cells.swap(derivedCells);
        indices.swap(derivedIndices);
        data.gridMinimumCellEnabled.z = 0.25f;
        data.gridDimensionsCounts.x = nx;
        data.gridDimensionsCounts.y = nz;
        audit.applied = true;
        audit.diskApplied = audit.diskRequested;
        audit.diskRejected = diskRejected;
        audit.actualX = nx; audit.actualZ = nz;
        audit.actualCell = 4;
        audit.actualReferences = indices.size(); audit.actualMax = maxCount;
        audit.result = "applied";
    }
    catch (const std::bad_alloc&)
    {
        // No source vectors/CB were changed before all derived allocation ended.
        audit.result = "allocation_fallback";
    }
    return audit;
}

inline void WriteTownLightGridAudit(const TownLightGridAudit& audit)
{
    if (!g_townPerfEnabled || !audit.sourceX || !audit.sourceZ) return;
    static std::string lastKey;
    const std::string key = audit.sourceSha256 + (audit.requested ? "1" : "0") +
        (audit.diskRequested ? "1" : "0") + audit.result;
    if (key == lastKey) return;
    static std::ofstream stream(TownPerformanceDirectory() / "world_light_grid.csv");
    static bool header = false;
    if (!header)
    {
        stream << "source_sha256,requested,applied,result,source_cell,source_x,source_z,source_refs,source_max,actual_cell,actual_x,actual_z,actual_refs,actual_max,padding_each_source_m,disk_requested,disk_applied,disk_rejected\n";
        header = true;
    }
    stream << (audit.sourceSha256.empty() ? "unavailable" : audit.sourceSha256)
        << ',' << audit.requested << ',' << audit.applied << ',' << audit.result
        << ',' << audit.sourceCell << ',' << audit.sourceX << ',' << audit.sourceZ
        << ',' << audit.sourceReferences << ',' << audit.sourceMax << ',' << audit.actualCell
        << ',' << audit.actualX << ',' << audit.actualZ << ',' << audit.actualReferences
        << ',' << audit.actualMax << ',' << (audit.applied ? 0.0625 : 0.0)
        << ',' << audit.diskRequested << ',' << audit.diskApplied << ',' << audit.diskRejected << '\n';
    stream.flush();
    if (stream) lastKey = key;
}

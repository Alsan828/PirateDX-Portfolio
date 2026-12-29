#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <unordered_map>
#include <vector>

// CPU-only exact index alias planner. It cannot modify the vertex buffer,
// original index buffer, triangle order, or any gameplay geometry.
namespace TownVertexIndexReuse
{
inline uint64_t Fingerprint(const void* data, size_t size)
{
    uint64_t value = 14695981039346656037ull;
    const auto* bytes = static_cast<const unsigned char*>(data);
    for (size_t i = 0; i < size; ++i) value = (value ^ bytes[i]) * 1099511628211ull;
    return value; // Audit checksum only; correctness uses full byte comparisons.
}

struct Statistics
{
    size_t vertices = 0, indices = 0, uniqueVertexBytes = 0;
    size_t originalReferenced = 0, aliasedReferenced = 0, changedIndices = 0, comparedCorners = 0;
    uint64_t vertexBytesBefore = 0, vertexBytesAfter = 0, originalIndexBytes = 0, aliasedIndexBytes = 0;
    bool expandedBytesEqual = false;
};
template<class Index> struct IndexedPlan
{
    std::vector<Index> indices;
    Statistics stats;
};
using Plan = IndexedPlan<uint16_t>;

template<class V, class Index> IndexedPlan<Index> Prepare(const std::vector<V>& vertices, const std::vector<Index>& indices)
{
    static_assert(std::is_trivially_copyable<V>::value, "Vertex must have a stable object representation");
    static_assert(std::is_same<Index,uint16_t>::value || std::is_same<Index,uint32_t>::value, "R16/R32 indices only");
    if (vertices.empty() || vertices.size() > std::numeric_limits<Index>::max() || indices.empty() || indices.size() % 3)
        throw std::runtime_error("Index reuse requires a nonempty representable triangle-list chunk");
    using Key = std::array<unsigned char, sizeof(V)>;
    struct Hash
    {
        size_t operator()(const Key& key) const { return static_cast<size_t>(Fingerprint(key.data(), key.size())); }
    };
    // Hash collisions are resolved by std::array byte equality. In particular,
    // float equality, epsilon, signed-zero normalization and padding omission
    // are never used as an equivalence rule.
    std::unordered_map<Key, Index, Hash> first;
    first.reserve(vertices.size());
    std::vector<Index> aliases(vertices.size());
    IndexedPlan<Index> result;
    auto& stats = result.stats;
    stats.vertices = vertices.size(); stats.indices = indices.size();
    stats.vertexBytesBefore = Fingerprint(vertices.data(), vertices.size() * sizeof(V));
    stats.originalIndexBytes = Fingerprint(indices.data(), indices.size() * sizeof(Index));
    for (size_t i = 0; i < vertices.size(); ++i)
    {
        Key key{}; std::memcpy(key.data(), &vertices[i], sizeof(V));
        aliases[i] = first.emplace(key, static_cast<Index>(i)).first->second;
    }
    stats.uniqueVertexBytes = first.size();
    result.indices.reserve(indices.size());
    std::vector<unsigned char> referencedBefore(vertices.size()), referencedAfter(vertices.size());
    for (Index index : indices)
    {
        if (index >= vertices.size()) throw std::runtime_error("Original world index is out of bounds");
        const auto aliased = aliases[index];
        // Authoritative proof for every triangle corner, not just two hashes.
        if (std::memcmp(&vertices[index], &vertices[aliased], sizeof(V)) != 0)
            throw std::runtime_error("Index reuse changed a complete vertex record");
        result.indices.push_back(aliased);
        stats.changedIndices += index != aliased;
        stats.originalReferenced += !referencedBefore[index]; referencedBefore[index] = 1;
        stats.aliasedReferenced += !referencedAfter[aliased]; referencedAfter[aliased] = 1;
        ++stats.comparedCorners;
    }
    stats.vertexBytesAfter = Fingerprint(vertices.data(), vertices.size() * sizeof(V));
    stats.aliasedIndexBytes = Fingerprint(result.indices.data(), result.indices.size() * sizeof(Index));
    if (stats.vertexBytesBefore != stats.vertexBytesAfter || result.indices.size() != indices.size())
        throw std::runtime_error("Index reuse altered the original vertex stream or topology count");
    stats.expandedBytesEqual = true;
    return result;
}
}

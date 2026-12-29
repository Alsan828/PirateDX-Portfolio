#pragma once
// Shared ORIGINAL main-color overlap-cluster order. No GPU operations, source
// production or shadow/reflection traversal; callers supply their real rows.
#include <DirectXMath.h>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>
#include <vector>

namespace PirateRender
{
bool CaptureOriginalTownOpaqueOrderRequestedCpu78i() noexcept;
struct OriginalTownOpaqueOrderStatsCpu78i
{
    std::size_t groups=0, clusters=0, movedObjects=0;
};
template<class Stats, class Excluded, class Bounds, class Eligible, class SameTransform, class World>
inline std::vector<std::size_t> BuildOriginalTownOpaqueDrawOrderCpu78i(std::size_t count,
    const DirectX::XMMATRIX& view, Stats& stats, Excluded excluded, Bounds bounds,
    Eligible canSort, SameTransform sameTransform, World objectWorld)
{
    using namespace DirectX;
    using size_t = std::size_t;
    struct Group
    {
        size_t begin, end, representative;
        XMFLOAT3 localMin, localMax, worldMin{}, worldMax{};
        float nearDepth = 0;
    };
    std::vector<size_t> order, pending;
    std::vector<Group> groups;
    order.reserve(count);
    pending.reserve(count);
    groups.reserve(64);
    const auto flush = [&] {
        if (groups.empty()) return;
        const size_t outputStart = order.size();
        stats.groups += groups.size();
        // Bound the pairwise overlap work even for unforeseen authored layouts.
        bool sortable = groups.size() > 1 && groups.size() <= 256;
        for (auto& group : groups)
        {
            if (!sortable) break;
            const XMMATRIX world = objectWorld(group.representative);
            for (unsigned corner = 0; corner < 8; ++corner)
            {
                const XMFLOAT3 local{
                    corner & 1 ? group.localMax.x : group.localMin.x,
                    corner & 2 ? group.localMax.y : group.localMin.y,
                    corner & 4 ? group.localMax.z : group.localMin.z};
                const XMVECTOR position = XMVector3TransformCoord(XMLoadFloat3(&local), world);
                XMFLOAT3 point{};
                XMStoreFloat3(&point, position);
                const float depth = XMVectorGetZ(XMVector3TransformCoord(position, view));
                if (!std::isfinite(point.x) || !std::isfinite(point.y) ||
                    !std::isfinite(point.z) || !std::isfinite(depth)) sortable = false;
                if (corner == 0)
                {
                    group.worldMin = group.worldMax = point;
                    group.nearDepth = depth;
                }
                else
                {
                    group.worldMin = {std::min(group.worldMin.x, point.x), std::min(group.worldMin.y, point.y), std::min(group.worldMin.z, point.z)};
                    group.worldMax = {std::max(group.worldMax.x, point.x), std::max(group.worldMax.y, point.y), std::max(group.worldMax.z, point.z)};
                    group.nearDepth = std::min(group.nearDepth, depth);
                }
            }
        }
        if (!sortable)
        {
            ++stats.clusters;
            order.insert(order.end(), pending.begin(), pending.end());
        }
        else
        {
            std::vector<size_t> parent(groups.size());
            for (size_t i = 0; i < parent.size(); ++i) parent[i] = i;
            const auto root = [&](size_t i) {
                while (parent[i] != i) i = parent[i];
                return i;
            };
            const auto overlaps = [](const Group& a, const Group& b) {
                constexpr float margin = 0.05f;
                return a.worldMin.x <= b.worldMax.x + margin && b.worldMin.x <= a.worldMax.x + margin &&
                    a.worldMin.y <= b.worldMax.y + margin && b.worldMin.y <= a.worldMax.y + margin &&
                    a.worldMin.z <= b.worldMax.z + margin && b.worldMin.z <= a.worldMax.z + margin;
            };
            for (size_t i = 0; i < groups.size(); ++i)
                for (size_t j = 0; j < i; ++j)
                    if (overlaps(groups[i], groups[j])) parent[root(i)] = root(j);
            struct Cluster { std::vector<size_t> members; float depth; };
            std::vector<Cluster> clusters;
            std::vector<size_t> clusterForRoot(groups.size(), groups.size());
            for (size_t i = 0; i < groups.size(); ++i)
            {
                size_t& index = clusterForRoot[root(i)];
                if (index == groups.size())
                {
                    index = clusters.size();
                    clusters.push_back({{}, groups[i].nearDepth});
                }
                clusters[index].members.push_back(i);
                clusters[index].depth = std::min(clusters[index].depth, groups[i].nearDepth);
            }
            stats.clusters += clusters.size();
            std::stable_sort(clusters.begin(), clusters.end(), [](const Cluster& a, const Cluster& b) { return a.depth < b.depth; });
            for (const auto& cluster : clusters)
                for (size_t i : cluster.members)
                    order.insert(order.end(), pending.begin() + groups[i].begin, pending.begin() + groups[i].end);
        }
        for (size_t i = 0; i < pending.size(); ++i)
            stats.movedObjects += order[outputStart + i] != pending[i] ? 1 : 0;
        groups.clear();
        pending.clear();
    };
    for (size_t i = 0; i < count; ++i)
    {
        // Excluded transparent/collision members do not split the pending
        // opaque run: this is the original traversal, not a new draw census.
        if (excluded(i)) continue;
        const auto [low, high] = bounds(i);
        const bool eligible = canSort(i, low, high);
        if (!eligible)
        {
            flush();
            order.push_back(i);
            continue;
        }
        // Contiguous meshes with one transform are one authored building.
        // Union the original authored AABBs, then transform only eight group
        // corners instead of every mesh on every camera frame. Avoid sphere
        // bounds whose excess padding could join unrelated neighboring houses.
        if (groups.empty() || !sameTransform(groups.back().representative, i))
            groups.push_back({pending.size(), pending.size(), i, low, high});
        auto& group = groups.back();
        group.localMin = {std::min(group.localMin.x, low.x), std::min(group.localMin.y, low.y), std::min(group.localMin.z, low.z)};
        group.localMax = {std::max(group.localMax.x, high.x), std::max(group.localMax.y, high.y), std::max(group.localMax.z, high.z)};
        pending.push_back(i);
        group.end = pending.size();
    }
    flush();
    return order;
}
} // namespace PirateRender


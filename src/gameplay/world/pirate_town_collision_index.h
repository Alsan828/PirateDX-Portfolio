#pragma once
#include <limits>

// Included after SceneColliderAt and the collision storage declarations.
// Only the Goldenwake static bundle opts in; moving ship colliders stay live.
struct TownCollisionNode
{
    float minX = std::numeric_limits<float>::infinity(), minZ = minX;
    float maxX = -std::numeric_limits<float>::infinity(), maxZ = maxX;
    size_t begin = 0, end = 0, left = 0, right = 0;
};
struct TownCollisionIndex
{
    uint64_t version = 0;
    size_t count = 0;
    std::vector<TownCollisionNode> nodes;

    size_t Build(size_t begin, size_t end)
    {
        const size_t index = nodes.size();
        nodes.emplace_back();
        TownCollisionNode node;
        node.begin = begin; node.end = end;
        if (end - begin > 8)
        {
            const size_t mid = begin + (end - begin) / 2;
            node.left = Build(begin, mid);
            node.right = Build(mid, end);
            const auto& a = nodes[node.left];
            const auto& b = nodes[node.right];
            node.minX = std::min(a.minX, b.minX); node.minZ = std::min(a.minZ, b.minZ);
            node.maxX = std::max(a.maxX, b.maxX); node.maxZ = std::max(a.maxZ, b.maxZ);
        }
        else for (size_t i = begin; i < end; ++i)
        {
            const auto& c = g_sceneColliders[i];
            const float cosine = std::abs(std::cos(c.yaw)), sine = std::abs(std::sin(c.yaw));
            float x = c.box ? cosine * std::abs(c.halfX) + sine * std::abs(c.halfZ) : std::abs(c.radius);
            float z = c.box ? sine * std::abs(c.halfX) + cosine * std::abs(c.halfZ) : std::abs(c.radius);
            // Narrow-phase XZ uses yaw only. Include its near-zero-distance
            // tolerance plus conservative floating-point padding at world scale.
            const float pad = 0.02f + 0.000002f * (std::abs(c.position.x) + std::abs(c.position.z) + x + z);
            x += pad; z += pad;
            if (!std::isfinite(x) || !std::isfinite(z) ||
                !std::isfinite(c.position.x) || !std::isfinite(c.position.z))
            {
                node.minX = node.minZ = -std::numeric_limits<float>::infinity();
                node.maxX = node.maxZ = std::numeric_limits<float>::infinity();
            }
            else
            {
                node.minX = std::min(node.minX, c.position.x - x); node.maxX = std::max(node.maxX, c.position.x + x);
                node.minZ = std::min(node.minZ, c.position.z - z); node.maxZ = std::max(node.maxZ, c.position.z + z);
            }
        }
        nodes[index] = node;
        return index;
    }

    void Ensure()
    {
        if (version == g_sceneCollisionVersion && count == g_sceneColliders.size()) return;
        const auto start = g_townPerfEnabled ? TownPerfClock::now() : TownPerfClock::time_point{};
        nodes.clear(); count = g_sceneColliders.size();
        nodes.reserve(count ? count * 2 : 1);
        if (count) Build(0, count);
        // All current static writes are append or ClearSceneCollision. Future
        // in-place transforms must increment g_sceneCollisionVersion as well.
        version = g_sceneCollisionVersion;
        if (g_townPerfEnabled)
        {
            ++g_townPerf.builds;
            g_townPerf.buildMs += std::chrono::duration<double, std::milli>(TownPerfClock::now() - start).count();
        }
    }
};
inline TownCollisionIndex g_townCollisionIndex;

class TownCollisionCursor
{
public:
    TownCollisionCursor() : indexed_(g_townCollisionIndexActive && !g_townCollisionLinear),
        measured_(g_townCollisionIndexActive && g_townPerfEnabled)
    {
        if (measured_)
        {
            start_ = TownPerfClock::now();
            ++g_townPerf.queries; g_townPerf.potential += SceneColliderCount();
        }
        if (indexed_)
        {
            g_townCollisionIndex.Ensure();
            if (!g_townCollisionIndex.nodes.empty()) stack_[depth_++] = 0;
            dynamic_ = g_sceneColliders.size();
        }
    }
    ~TownCollisionCursor()
    {
        Finish();
    }
    void Finish()
    {
        if (measured_) g_townPerf.queryMs +=
            std::chrono::duration<double, std::milli>(TownPerfClock::now() - start_).count();
        measured_ = false;
    }
    bool Next(const XMFLOAT3& position, float radius, size_t& result)
    {
        if (!indexed_)
        {
            if (dynamic_ >= SceneColliderCount()) return false;
            result = dynamic_++;
        }
        else
        {
            // Traverse original contiguous index ranges, left before right.
            // Read the NEW position on every call after a collision push. A
            // precomputed candidate list would miss later walls at that point.
            while (leaf_ == leafEnd_ && depth_)
            {
                const auto& node = g_townCollisionIndex.nodes[stack_[--depth_]];
                if (measured_) ++g_townPerf.nodeChecks;
                const float margin = std::abs(radius);
                if (position.x + margin < node.minX || position.x - margin > node.maxX ||
                    position.z + margin < node.minZ || position.z - margin > node.maxZ) continue;
                if (node.left)
                {
                    stack_[depth_++] = node.right;
                    stack_[depth_++] = node.left;
                }
                else { leaf_ = node.begin; leafEnd_ = node.end; }
            }
            if (leaf_ < leafEnd_) result = leaf_++;
            else
            {
                if (dynamic_ >= SceneColliderCount()) return false;
                result = dynamic_++;
            }
        }
        if (measured_) ++g_townPerf.candidates;
        return true;
    }
private:
    bool indexed_, measured_;
    // Balanced by index count; size_t bit count bounds the maximum depth.
    std::array<size_t, sizeof(size_t) * 8 + 1> stack_{};
    size_t depth_ = 0, leaf_ = 0, leafEnd_ = 0, dynamic_ = 0;
    TownPerfClock::time_point start_{};
};

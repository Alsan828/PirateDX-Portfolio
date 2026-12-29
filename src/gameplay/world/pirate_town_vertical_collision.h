#pragma once

// The horizontal resolver cannot stop an upward movement through a thin slab.
// Sweep the whole head interval, not just the endpoint (also at low FPS).
// Town-only until other gameplay scenes receive their own runtime acceptance.
inline bool ClampTownCapsuleRise(const XMFLOAT3& from, float& feetY, const ActorCapsule& actor)
{
    if (!g_townCollisionIndexActive || !IsWorldIslandWalk() || feetY <= from.y) return false;
    const float height = std::max(actor.radius * 2.0f, actor.height);
    const float oldHead = from.y + height;
    constexpr float skin = 0.002f;
    bool blocked = false;
    TownCollisionCursor candidates;
    size_t index = 0;
    while (candidates.Next(from, actor.radius, index))
    {
        const auto& c = SceneColliderAt(index);
        if (!c.heightLimited || c.trigger || !c.blocksActors || c.ownShip || c.landingShip ||
            !IsSceneColliderActive(c) || !SceneColliderContainsXZ(c, from, actor.radius)) continue;
        const float underside = c.centerY - c.halfY;
        // Only ceilings approached from below. A side overlap is handled by
        // horizontal movement; it must not eject the player through a floor.
        if (oldHead > underside + skin || feetY + height < underside - skin) continue;
        feetY = std::max(from.y, std::min(feetY, underside - height - skin));
        blocked = true;
    }
    return blocked;
}

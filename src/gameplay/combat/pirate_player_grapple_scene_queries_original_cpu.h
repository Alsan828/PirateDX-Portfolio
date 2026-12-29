#pragma once
// Include at the original query definitions. Complete formulas, ordering and
// out-parameter behavior; no renderer, pose capture or gameplay transactions.
struct PlayerGrappleSceneQueryDefaultSourcesCpu
{
    bool ShipBattleActive() const {return IsShipBattleActive();}
    bool NavalRuntime() const {return NavalRuntimeActive();}
    const ShipBattleEnemyShip* EnemyShip(int i) const {return ActiveShipBattleEnemy(i,g_game);}
    float DeckY() const {return DeckGroundY();}
    XMFLOAT3 FireStart() const {return g_game.playerGrappleFireStart;}
    bool IslandWalk() const {return IsWorldIslandWalk();}
    bool Swimming() const {return IsWorldSwimming();}
    float CameraYaw() const {return g_game.camera.yaw;}
    bool SegmentSolid(const XMFLOAT3& from,const XMFLOAT3& to,float radius,XMFLOAT3* impact) const
    {return SceneSegmentHitsSolid(from,to,radius,impact);}
    bool SurfaceSupport(const XMFLOAT3& position,float radius,float maxY,float& groundY) const
    {return WorldIslandSurfaceSupportAt(position,radius,maxY,groundY);}
    float VisualGroundY(const XMFLOAT3& position) const {return SceneVisualGroundY(position);}
};
template<class Sources>
bool FindPlayerGrappleSceneHitAlongSegmentOriginalCpu(const Sources& sources, const XMFLOAT3& from, const XMFLOAT3& to, XMFLOAT3& anchor)
{
    if (sources.ShipBattleActive() && !sources.NavalRuntime())
    {
        for (int i = 0; i < kMaxShipBattleEnemyShips; ++i)
        {
            const ShipBattleEnemyShip* enemy = sources.EnemyShip(i);
            if (!enemy || IsShipBattleEnemySinking(*enemy))
            {
                continue;
            }

            const float enemyHalfWidth = enemy->role == EnemyShipRole::Support ? 2.35f : 2.65f;
            const float enemyHalfLength = enemy->role == EnemyShipRole::Support ? 3.75f : 4.25f;
            const XMFLOAT3 closest{
                std::clamp(to.x, enemy->position.x - enemyHalfWidth, enemy->position.x + enemyHalfWidth),
                sources.DeckY() + 0.75f,
                std::clamp(to.z, enemy->position.z - enemyHalfLength, enemy->position.z + enemyHalfLength)};
            const XMFLOAT3 segment = Sub3D(to, from);
            const float segmentLengthSq = Dot3D(segment, segment);
            if (segmentLengthSq < 0.0001f)
            {
                continue;
            }
            const float t = Clamp01(Dot3D(Sub3D(closest, from), segment) / segmentLengthSq);
            const XMFLOAT3 sample = Lerp3D(from, to, t);
            if (Length3D(Sub3D(sample, closest)) < 1.35f)
            {
                anchor = closest;
                return true;
            }
        }
    }

    XMFLOAT3 impact{};
    if (sources.SegmentSolid(from, to, 0.045f, &impact))
    {
        if (Length3D(Sub3D(impact, sources.FireStart())) > 0.45f)
        {
            anchor = impact;
            anchor.y += 0.10f;
            return true;
        }
    }

    const XMFLOAT3 delta = Sub3D(to, from);
    const float length = Length3D(delta);
    const int steps = std::max(1, static_cast<int>(std::ceil(length / 0.22f)));
    for (int i = 1; i <= steps; ++i)
    {
        const float t = static_cast<float>(i) / static_cast<float>(steps);
        XMFLOAT3 sample = Lerp3D(from, to, t);
        if (Length3D(Sub3D(sample, sources.FireStart())) < 0.80f)
        {
            continue;
        }

        if (sources.IslandWalk() || sources.Swimming())
        {
            float groundY = kWorldIslandFallGroundY;
            const bool foundGround = sources.SurfaceSupport(
                sample,
                kCaptainCollisionRadius,
                sample.y + kWorldIslandMaxWalkStepUp,
                groundY);
            if (foundGround && sample.y <= groundY + 0.20f)
            {
                sample.y = groundY + 0.18f;
                anchor = sample;
                return true;
            }
        }
    }
    return false;
}

template<class Sources>
bool FindPlayerGrappleSceneAnchorOriginalCpu(const Sources& sources, const XMFLOAT3& origin, const XMFLOAT3& aim, float range, XMFLOAT3& anchor)
{
    if (sources.ShipBattleActive() && !sources.NavalRuntime())
    {
        float bestScore = -999999.0f;
        bool found = false;
        for (int i = 0; i < kMaxShipBattleEnemyShips; ++i)
        {
            const ShipBattleEnemyShip* enemy = sources.EnemyShip(i);
            if (!enemy || IsShipBattleEnemySinking(*enemy))
            {
                continue;
            }

            const XMFLOAT3 candidate{
                enemy->position.x - ShipBattleSideSign(enemy->side) * 1.6f,
                sources.DeckY() + 0.80f,
                std::clamp(enemy->position.z - 0.25f, -5.0f, 34.0f)};
            const XMFLOAT3 toCandidate = Sub3D(candidate, origin);
            const float distance = Length3D(toCandidate);
            if (distance > range || distance < 0.45f)
            {
                continue;
            }
            const XMFLOAT3 dir = Scale3D(toCandidate, 1.0f / distance);
            const float aimDot = Dot3D(dir, aim);
            if (aimDot < 0.36f)
            {
                continue;
            }

            const float rangeScore = enemy->role == EnemyShipRole::Assault ? 1.2f : 0.0f;
            const float score = aimDot * 4.0f + rangeScore - distance * 0.035f;
            if (score > bestScore)
            {
                bestScore = score;
                anchor = candidate;
                found = true;
            }
        }
        if (found)
        {
            return true;
        }
    }

    const int steps = 36;
    XMFLOAT3 previous = origin;
    for (int i = 1; i <= steps; ++i)
    {
        const float t = static_cast<float>(i) / static_cast<float>(steps);
        XMFLOAT3 sample = Add3D(origin, Scale3D(aim, range * t));
        XMFLOAT3 impact{};
        if (sources.SegmentSolid(previous, sample, 0.045f, &impact))
        {
            anchor = impact;
            anchor.y += 0.12f;
            return true;
        }

        if (sources.IslandWalk() || sources.Swimming())
        {
            float groundY = kWorldIslandFallGroundY;
            const bool foundGround = sources.SurfaceSupport(
                sample,
                kCaptainCollisionRadius,
                sample.y + kWorldIslandMaxWalkStepUp,
                groundY);
            if (foundGround && sample.y <= groundY + 0.22f && t > 0.16f)
            {
                sample.y = groundY + 0.18f;
                anchor = sample;
                return true;
            }
        }
        previous = sample;
    }
    return false;
}

template<class Sources>
bool FindPlayerGrappleAutoAnchorOriginalCpu(const Sources& sources, const XMFLOAT3& origin, const XMFLOAT3& aim, float range, XMFLOAT3& anchor)
{
    if (!sources.IslandWalk() && !sources.Swimming())
    {
        return false;
    }

    const XMFLOAT3 right = ShipRight(sources.CameraYaw());
    float bestScore = -999999.0f;
    bool found = false;
    for (int side = -1; side <= 1; side += 2)
    {
        for (int i = 0; i < 6; ++i)
        {
            const float forwardDistance = 7.0f + static_cast<float>(i) * 1.8f;
            const float sideOffset = static_cast<float>(side) * (2.4f + static_cast<float>(i % 2) * 1.3f);
            XMFLOAT3 candidate{
                origin.x + aim.x * forwardDistance + right.x * sideOffset,
                origin.y + 3.4f + static_cast<float>(i) * 0.20f,
                origin.z + aim.z * forwardDistance + right.z * sideOffset};
            float groundY = sources.VisualGroundY(candidate);
            if ((sources.IslandWalk() || sources.Swimming()) &&
                !sources.SurfaceSupport(
                    candidate,
                    kCaptainCollisionRadius,
                    candidate.y + 4.0f,
                    groundY))
            {
                continue;
            }
            candidate.y = std::max(candidate.y, groundY + 2.6f);
            const float distance = Length3D(Sub3D(candidate, origin));
            if (distance > range)
            {
                continue;
            }
            XMFLOAT3 impact{};
            if (sources.SegmentSolid(origin, candidate, 0.05f, &impact))
            {
                continue;
            }
            const float heightScore = candidate.y - origin.y;
            const float sideScore = std::abs(sideOffset) * 0.18f;
            const float forwardScore = Dot3D(Normalize3D(Sub3D(candidate, origin)), aim) * 2.2f;
            const float score = heightScore + sideScore + forwardScore;
            if (score > bestScore)
            {
                bestScore = score;
                anchor = candidate;
                found = true;
            }
        }
    }
    return found;
}


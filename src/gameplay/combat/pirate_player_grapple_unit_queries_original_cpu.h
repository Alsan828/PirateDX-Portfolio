#pragma once
// Include at the ORIGINAL query definitions, after Game/FootUnit and solid query.
// Complete original formulas/order; no pose/render roster filtering.
struct PlayerGrappleUnitQueryDefaultSourcesCpu
{
    const std::vector<FootUnit>& Units() const {return g_game.footUnits;}
    XMFLOAT3 FireStart() const {return g_game.playerGrappleFireStart;}
    bool SegmentSolid(const XMFLOAT3& from,const XMFLOAT3& to,float radius,XMFLOAT3* impact) const
    {return SceneSegmentHitsSolid(from,to,radius,impact);}
};
template<class Sources>
bool FindPlayerGrappleUnitTargetOriginalCpu(const Sources& sources, const XMFLOAT3& origin, const XMFLOAT3& aim, float range, XMFLOAT3& anchor, int& unitIndex)
{
    float bestScore = 999999.0f;
    unitIndex = -1;
    for (int i = 0; i < static_cast<int>(sources.Units().size()); ++i)
    {
        const FootUnit& unit = sources.Units()[static_cast<size_t>(i)];
        if (!unit.alive || !AreEnemies(UnitTeam::Player, unit.team))
        {
            continue;
        }

        const XMFLOAT3 target{unit.position.x, unit.position.y + 0.58f, unit.position.z};
        const XMFLOAT3 toTarget = Sub3D(target, origin);
        const float distance = Length3D(toTarget);
        if (distance > range || distance < 0.45f)
        {
            continue;
        }
        const XMFLOAT3 dir = Scale3D(toTarget, 1.0f / distance);
        const float aimDot = Dot3D(dir, aim);
        if (aimDot < 0.82f)
        {
            continue;
        }

        XMFLOAT3 impact{};
        if (sources.SegmentSolid(origin, target, 0.05f, &impact) && Length3D(Sub3D(impact, target)) > 0.55f)
        {
            continue;
        }

        const float score = distance - aimDot * 4.2f;
        if (score < bestScore)
        {
            bestScore = score;
            unitIndex = i;
            anchor = target;
        }
    }
    return unitIndex >= 0;
}

template<class Sources>
bool FindPlayerGrappleUnitHitAlongSegmentOriginalCpu(const Sources& sources, const XMFLOAT3& from, const XMFLOAT3& to, XMFLOAT3& anchor, int& unitIndex)
{
    const XMFLOAT3 segment = Sub3D(to, from);
    const float segmentLengthSq = Dot3D(segment, segment);
    if (segmentLengthSq < 0.0001f)
    {
        unitIndex = -1;
        return false;
    }

    float bestT = 2.0f;
    unitIndex = -1;
    for (int i = 0; i < static_cast<int>(sources.Units().size()); ++i)
    {
        const FootUnit& unit = sources.Units()[static_cast<size_t>(i)];
        if (!unit.alive || !AreEnemies(UnitTeam::Player, unit.team))
        {
            continue;
        }

        const XMFLOAT3 target{unit.position.x, unit.position.y + 0.58f, unit.position.z};
        const float t = Clamp01(Dot3D(Sub3D(target, from), segment) / segmentLengthSq);
        const XMFLOAT3 closest = Lerp3D(from, to, t);
        if (Length3D(Sub3D(target, closest)) > 0.46f)
        {
            continue;
        }
        if (Length3D(Sub3D(closest, sources.FireStart())) < 0.55f)
        {
            continue;
        }
        if (t < bestT)
        {
            bestT = t;
            unitIndex = i;
            anchor = target;
        }
    }
    return unitIndex >= 0;
}


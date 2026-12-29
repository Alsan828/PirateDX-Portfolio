#pragma once

// Pure melee-contact geometry.  This header intentionally owns no renderer or
// game-state dependencies: simulation may create authoritative blade segments,
// while rendering may display the same data without becoming part of combat
// resolution.

struct MeleeWeaponSegment
{
    DirectX::XMFLOAT3 root{0.0f, 0.0f, 0.0f};
    DirectX::XMFLOAT3 tip{0.0f, 0.0f, 0.0f};
    float radius = 0.0f;
    bool valid = false;
};

struct MeleeSegmentClosestPoints
{
    DirectX::XMFLOAT3 pointA{0.0f, 0.0f, 0.0f};
    DirectX::XMFLOAT3 pointB{0.0f, 0.0f, 0.0f};
    float segmentAT = 0.0f;
    float segmentBT = 0.0f;
    float distance = 0.0f;
};

struct MeleeContactSweepResult
{
    bool valid = false;
    bool contact = false;
    bool restingContact = false;
    float toi = 1.0f;
    float closestDistance = 999.0f;
    float combinedRadius = 0.0f;
    float approachSpeed = 0.0f;
    float impactSpeed = 0.0f;
    float enemyBladeT = 0.0f;
    float playerBladeT = 0.0f;
    int substepCount = 1;
    DirectX::XMFLOAT3 contactPoint{0.0f, 0.0f, 0.0f};
    DirectX::XMFLOAT3 contactNormal{0.0f, 1.0f, 0.0f};
    DirectX::XMFLOAT3 enemyBladeVelocity{0.0f, 0.0f, 0.0f};
    DirectX::XMFLOAT3 playerBladeVelocity{0.0f, 0.0f, 0.0f};
};

struct MeleeBodySweepResult
{
    bool valid = false;
    bool contact = false;
    float toi = 1.0f;
    float closestDistance = 999.0f;
    int substepCount = 1;
    DirectX::XMFLOAT3 contactPoint{0.0f, 0.0f, 0.0f};
};

enum class WeaponClashQuality : uint8_t
{
    None,
    Block,
    PerfectParry,
    GuardBreak
};

struct WeaponClashEvent
{
    int attackerIndex = -1;
    int attackSerial = -1;
    DirectX::XMFLOAT3 contactPoint{0.0f, 0.0f, 0.0f};
    DirectX::XMFLOAT3 contactNormal{0.0f, 1.0f, 0.0f};
    DirectX::XMFLOAT3 enemyBladeVelocity{0.0f, 0.0f, 0.0f};
    DirectX::XMFLOAT3 playerBladeVelocity{0.0f, 0.0f, 0.0f};
    DirectX::XMFLOAT3 relativeVelocity{0.0f, 0.0f, 0.0f};
    DirectX::XMFLOAT3 incomingDirection{0.0f, 0.0f, 1.0f};
    float impactSpeed = 0.0f;
    float playerBladeT = 0.0f;
    float enemyBladeT = 0.0f;
    float contactTimeInStep = 1.0f;
    WeaponClashQuality quality = WeaponClashQuality::None;
    bool valid = false;
};

inline DirectX::XMFLOAT3 MeleeAdd(
    const DirectX::XMFLOAT3& a,
    const DirectX::XMFLOAT3& b)
{
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}

inline DirectX::XMFLOAT3 MeleeSubtract(
    const DirectX::XMFLOAT3& a,
    const DirectX::XMFLOAT3& b)
{
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}

inline DirectX::XMFLOAT3 MeleeScale(const DirectX::XMFLOAT3& value, float scale)
{
    return {value.x * scale, value.y * scale, value.z * scale};
}

inline DirectX::XMFLOAT3 MeleeLerp(
    const DirectX::XMFLOAT3& a,
    const DirectX::XMFLOAT3& b,
    float t)
{
    return MeleeAdd(a, MeleeScale(MeleeSubtract(b, a), t));
}

inline float MeleeDot(const DirectX::XMFLOAT3& a, const DirectX::XMFLOAT3& b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline float MeleeLengthSq(const DirectX::XMFLOAT3& value)
{
    return MeleeDot(value, value);
}

inline float MeleeLength(const DirectX::XMFLOAT3& value)
{
    return std::sqrt(MeleeLengthSq(value));
}

inline DirectX::XMFLOAT3 MeleeNormalize(
    const DirectX::XMFLOAT3& value,
    const DirectX::XMFLOAT3& fallback = {0.0f, 1.0f, 0.0f})
{
    const float length = MeleeLength(value);
    return length > 0.00001f ? MeleeScale(value, 1.0f / length) : fallback;
}

inline MeleeWeaponSegment InterpolateMeleeWeaponSegment(
    const MeleeWeaponSegment& previous,
    const MeleeWeaponSegment& current,
    float t)
{
    MeleeWeaponSegment result;
    result.root = MeleeLerp(previous.root, current.root, t);
    result.tip = MeleeLerp(previous.tip, current.tip, t);
    result.radius = previous.radius + (current.radius - previous.radius) * t;
    result.valid = previous.valid && current.valid;
    return result;
}

inline MeleeSegmentClosestPoints ClosestPointsOnMeleeSegments(
    const DirectX::XMFLOAT3& p1,
    const DirectX::XMFLOAT3& q1,
    const DirectX::XMFLOAT3& p2,
    const DirectX::XMFLOAT3& q2)
{
    constexpr float epsilon = 0.000001f;
    const DirectX::XMFLOAT3 d1 = MeleeSubtract(q1, p1);
    const DirectX::XMFLOAT3 d2 = MeleeSubtract(q2, p2);
    const DirectX::XMFLOAT3 r = MeleeSubtract(p1, p2);
    const float a = MeleeDot(d1, d1);
    const float e = MeleeDot(d2, d2);
    const float f = MeleeDot(d2, r);
    float s = 0.0f;
    float t = 0.0f;

    if (a <= epsilon && e <= epsilon)
    {
        s = 0.0f;
        t = 0.0f;
    }
    else if (a <= epsilon)
    {
        t = std::clamp(f / e, 0.0f, 1.0f);
    }
    else
    {
        const float c = MeleeDot(d1, r);
        if (e <= epsilon)
        {
            s = std::clamp(-c / a, 0.0f, 1.0f);
        }
        else
        {
            const float b = MeleeDot(d1, d2);
            const float denominator = a * e - b * b;
            if (std::abs(denominator) > epsilon)
            {
                s = std::clamp((b * f - c * e) / denominator, 0.0f, 1.0f);
            }
            t = (b * s + f) / e;
            if (t < 0.0f)
            {
                t = 0.0f;
                s = std::clamp(-c / a, 0.0f, 1.0f);
            }
            else if (t > 1.0f)
            {
                t = 1.0f;
                s = std::clamp((b - c) / a, 0.0f, 1.0f);
            }
        }
    }

    MeleeSegmentClosestPoints result;
    result.pointA = MeleeAdd(p1, MeleeScale(d1, s));
    result.pointB = MeleeAdd(p2, MeleeScale(d2, t));
    result.segmentAT = s;
    result.segmentBT = t;
    result.distance = MeleeLength(MeleeSubtract(result.pointA, result.pointB));
    return result;
}

inline int MeleeAdaptiveSweepSubsteps(
    const MeleeWeaponSegment& previousA,
    const MeleeWeaponSegment& currentA,
    const MeleeWeaponSegment& previousB,
    const MeleeWeaponSegment& currentB,
    float maximumStep = 0.04f)
{
    const float maximumTravel = std::max({
        MeleeLength(MeleeSubtract(currentA.root, previousA.root)),
        MeleeLength(MeleeSubtract(currentA.tip, previousA.tip)),
        MeleeLength(MeleeSubtract(currentB.root, previousB.root)),
        MeleeLength(MeleeSubtract(currentB.tip, previousB.tip))});
    return std::clamp(
        static_cast<int>(std::ceil(maximumTravel / std::max(maximumStep, 0.005f))),
        1,
        8);
}

inline MeleeContactSweepResult SweepMeleeWeaponSegments(
    const MeleeWeaponSegment& enemyPrevious,
    const MeleeWeaponSegment& enemyCurrent,
    const MeleeWeaponSegment& playerPrevious,
    const MeleeWeaponSegment& playerCurrent,
    float stepSeconds,
    float minimumImpactSpeed = 0.20f)
{
    MeleeContactSweepResult result;
    if (!enemyPrevious.valid || !enemyCurrent.valid ||
        !playerPrevious.valid || !playerCurrent.valid || stepSeconds <= 0.00001f)
    {
        return result;
    }

    result.valid = true;
    result.combinedRadius = std::max(0.0f, enemyCurrent.radius) +
        std::max(0.0f, playerCurrent.radius);
    result.substepCount = MeleeAdaptiveSweepSubsteps(
        enemyPrevious,
        enemyCurrent,
        playerPrevious,
        playerCurrent);

    float previousDistance = 999.0f;
    for (int step = 0; step <= result.substepCount; ++step)
    {
        const float timeT = static_cast<float>(step) /
            static_cast<float>(result.substepCount);
        const MeleeWeaponSegment enemy = InterpolateMeleeWeaponSegment(
            enemyPrevious, enemyCurrent, timeT);
        const MeleeWeaponSegment player = InterpolateMeleeWeaponSegment(
            playerPrevious, playerCurrent, timeT);
        const MeleeSegmentClosestPoints closest = ClosestPointsOnMeleeSegments(
            enemy.root, enemy.tip, player.root, player.tip);

        if (closest.distance < result.closestDistance)
        {
            result.closestDistance = closest.distance;
            result.enemyBladeT = closest.segmentAT;
            result.playerBladeT = closest.segmentBT;
            result.contactPoint = MeleeScale(MeleeAdd(closest.pointA, closest.pointB), 0.5f);
            result.contactNormal = MeleeNormalize(
                MeleeSubtract(closest.pointA, closest.pointB),
                MeleeNormalize(MeleeSubtract(enemy.tip, enemy.root)));
        }

        if (step > 0)
        {
            const float previousT = static_cast<float>(step - 1) /
                static_cast<float>(result.substepCount);
            const MeleeWeaponSegment enemyAtPrevious = InterpolateMeleeWeaponSegment(
                enemyPrevious, enemyCurrent, previousT);
            const MeleeWeaponSegment playerAtPrevious = InterpolateMeleeWeaponSegment(
                playerPrevious, playerCurrent, previousT);
            const DirectX::XMFLOAT3 enemyPreviousPoint = MeleeLerp(
                enemyAtPrevious.root, enemyAtPrevious.tip, closest.segmentAT);
            const DirectX::XMFLOAT3 playerPreviousPoint = MeleeLerp(
                playerAtPrevious.root, playerAtPrevious.tip, closest.segmentBT);
            const float substepSeconds = stepSeconds /
                static_cast<float>(result.substepCount);
            const DirectX::XMFLOAT3 enemyVelocity = MeleeScale(
                MeleeSubtract(closest.pointA, enemyPreviousPoint),
                1.0f / substepSeconds);
            const DirectX::XMFLOAT3 playerVelocity = MeleeScale(
                MeleeSubtract(closest.pointB, playerPreviousPoint),
                1.0f / substepSeconds);
            // At an exact edge crossing the current separation is zero.  Use
            // the preceding separation as the fallback normal so a genuine
            // perpendicular impact does not collapse into a zero approach
            // speed merely because the two mathematical centre lines meet.
            const DirectX::XMFLOAT3 previousSeparation = MeleeSubtract(
                enemyPreviousPoint, playerPreviousPoint);
            const DirectX::XMFLOAT3 normal = MeleeNormalize(
                MeleeSubtract(closest.pointA, closest.pointB),
                MeleeNormalize(previousSeparation, result.contactNormal));
            const float approachSpeed = -MeleeDot(
                MeleeSubtract(enemyVelocity, playerVelocity),
                normal);

            if (closest.distance <= result.combinedRadius)
            {
                if (approachSpeed > minimumImpactSpeed && !result.contact)
                {
                    float intervalT = 1.0f;
                    const float distanceDelta = previousDistance - closest.distance;
                    if (previousDistance > result.combinedRadius && distanceDelta > 0.00001f)
                    {
                        intervalT = std::clamp(
                            (previousDistance - result.combinedRadius) / distanceDelta,
                            0.0f,
                            1.0f);
                    }
                    result.contact = true;
                    result.toi = (static_cast<float>(step - 1) + intervalT) /
                        static_cast<float>(result.substepCount);
                    result.approachSpeed = approachSpeed;
                    result.impactSpeed = MeleeLength(MeleeSubtract(enemyVelocity, playerVelocity));
                    result.enemyBladeT = closest.segmentAT;
                    result.playerBladeT = closest.segmentBT;
                    result.contactPoint = MeleeScale(MeleeAdd(closest.pointA, closest.pointB), 0.5f);
                    result.contactNormal = normal;
                    result.enemyBladeVelocity = enemyVelocity;
                    result.playerBladeVelocity = playerVelocity;
                }
                else if (!result.contact)
                {
                    result.restingContact = true;
                }
            }
        }
        previousDistance = closest.distance;
    }
    return result;
}

inline MeleeBodySweepResult SweepMeleeWeaponAgainstBodyCapsule(
    const MeleeWeaponSegment& weaponPrevious,
    const MeleeWeaponSegment& weaponCurrent,
    const DirectX::XMFLOAT3& bodyPreviousBottom,
    const DirectX::XMFLOAT3& bodyPreviousTop,
    const DirectX::XMFLOAT3& bodyCurrentBottom,
    const DirectX::XMFLOAT3& bodyCurrentTop,
    float bodyRadius)
{
    MeleeBodySweepResult result;
    if (!weaponPrevious.valid || !weaponCurrent.valid)
    {
        return result;
    }

    const MeleeWeaponSegment bodyPrevious{
        bodyPreviousBottom, bodyPreviousTop, std::max(0.0f, bodyRadius), true};
    const MeleeWeaponSegment bodyCurrent{
        bodyCurrentBottom, bodyCurrentTop, std::max(0.0f, bodyRadius), true};
    result.valid = true;
    result.substepCount = MeleeAdaptiveSweepSubsteps(
        weaponPrevious,
        weaponCurrent,
        bodyPrevious,
        bodyCurrent);
    const float combinedRadius = std::max(0.0f, weaponCurrent.radius) +
        std::max(0.0f, bodyRadius);
    float previousDistance = 999.0f;
    for (int step = 0; step <= result.substepCount; ++step)
    {
        const float timeT = static_cast<float>(step) /
            static_cast<float>(result.substepCount);
        const MeleeWeaponSegment weapon = InterpolateMeleeWeaponSegment(
            weaponPrevious, weaponCurrent, timeT);
        const MeleeWeaponSegment body = InterpolateMeleeWeaponSegment(
            bodyPrevious, bodyCurrent, timeT);
        const MeleeSegmentClosestPoints closest = ClosestPointsOnMeleeSegments(
            weapon.root, weapon.tip, body.root, body.tip);
        if (closest.distance < result.closestDistance)
        {
            result.closestDistance = closest.distance;
            result.contactPoint = closest.pointA;
        }
        if (!result.contact && closest.distance <= combinedRadius)
        {
            float intervalT = 1.0f;
            const float distanceDelta = previousDistance - closest.distance;
            if (step > 0 && previousDistance > combinedRadius && distanceDelta > 0.00001f)
            {
                intervalT = std::clamp(
                    (previousDistance - combinedRadius) / distanceDelta,
                    0.0f,
                    1.0f);
            }
            result.contact = true;
            result.toi = step > 0
                ? (static_cast<float>(step - 1) + intervalT) /
                    static_cast<float>(result.substepCount)
                : 0.0f;
            result.contactPoint = closest.pointA;
        }
        previousDistance = closest.distance;
    }
    return result;
}

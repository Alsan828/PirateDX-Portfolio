#pragma once
#include <algorithm>
#include <cmath>

// Rendering, AI and the deterministic connection checks share one lifecycle.
// No save, test-session, actor or renderer ownership belongs in this policy.
enum class NavalConnectionPhase { None, Closing, Lines, Deploying, Open, Releasing };
struct NavalConnection
{
    NavalConnectionPhase phase = NavalConnectionPhase::None;
    int enemy = -1;
    float side = 1.0f;
    float stableTime = 0.0f;
    float progress = 0.0f;
    float overloadTime = 0.0f;
    float restLength = 0.0f;
    float handRetry = 0.0f;
    bool approachLinedUp = false;
    bool handStaffed = false;
    bool releaseRequested = false;
    bool captainCastOff = false;
    bool boardEnemyNext = true;
};

struct NavalConnectionFrame
{
    bool targetValid = false;
    bool aligned = false;
    bool crewReady = false;
    bool canCastOff = false;
    bool captainAtLines = false;
    bool overstretched = false;
    float span = 0.0f;
    float height = 0.0f;
};
enum class NavalConnectionEvent { None, Lost, Canceled, Parted, Opened, Released };

struct NavalReleaseOccupant
{
    bool friendly = false;
    bool alive = false;
    bool crewDead = false;
    bool onHomeDeck = false;
    bool recovering = false;
    bool crossing = false;
    bool onGangway = false;
};
inline bool NavalOccupantBlocksRelease(const NavalReleaseOccupant& occupant)
{
    // Dead enemy animation/attachment can outlive combat. It cannot keep the
    // encounter open forever. Downed friendly survivors still need recovery.
    if (occupant.friendly ? occupant.crewDead : !occupant.alive) return false;
    return occupant.crossing || occupant.onGangway ||
        (occupant.friendly && (!occupant.onHomeDeck || occupant.recovering));
}

inline NavalConnectionEvent AdvanceNavalConnection(
    NavalConnection& connection, const NavalConnectionFrame& frame, float dt)
{
    if (connection.phase == NavalConnectionPhase::None || !std::isfinite(dt) || dt <= 0.0f)
        return NavalConnectionEvent::None;
    const auto clear = [&connection](NavalConnectionEvent event)
    { connection = {}; return event; };
    if (!frame.targetValid) return clear(NavalConnectionEvent::Lost);
    if (connection.releaseRequested && connection.phase <= NavalConnectionPhase::Lines)
        return clear(NavalConnectionEvent::Canceled);

    const bool releaseWorker = connection.handStaffed ||
        (connection.captainCastOff && frame.captainAtLines);
    // Do not remove support merely because an order was issued. Wait for
    // every person on the bridge and an actual worker before retracting.
    if (connection.releaseRequested && frame.canCastOff && releaseWorker)
        connection.phase = NavalConnectionPhase::Releasing;

    if (connection.phase == NavalConnectionPhase::Closing)
    {
        connection.stableTime = frame.aligned && frame.crewReady ? connection.stableTime + dt : std::max(0.0f, connection.stableTime - dt * 0.5f);
        if (connection.stableTime >= 0.45f)
        { connection.phase = NavalConnectionPhase::Lines; connection.progress = connection.overloadTime = 0.0f; }
        return NavalConnectionEvent::None;
    }
    if (connection.phase == NavalConnectionPhase::Lines)
    {
        connection.overloadTime = frame.aligned ? 0.0f : connection.overloadTime + dt;
        if (connection.overloadTime > 0.45f)
        { connection.phase = NavalConnectionPhase::Closing; connection.stableTime = connection.progress = connection.overloadTime = 0.0f; }
        else if (frame.aligned && frame.crewReady)
        {
            connection.progress = std::min(1.0f, connection.progress + dt / 0.85f);
            if (connection.progress >= 1.0f)
            { connection.restLength = frame.span; connection.phase = NavalConnectionPhase::Deploying; connection.progress = 0.0f; }
        }
        return NavalConnectionEvent::None;
    }
    connection.overloadTime = frame.overstretched ? connection.overloadTime + dt : 0.0f;
    if (connection.overloadTime > 0.60f) return clear(NavalConnectionEvent::Parted);
    if (connection.phase == NavalConnectionPhase::Deploying && frame.crewReady && frame.height < 0.65f)
    {
        connection.progress = std::min(1.0f, connection.progress + dt / 1.25f);
        if (connection.progress >= 1.0f)
        { connection.phase = NavalConnectionPhase::Open; return NavalConnectionEvent::Opened; }
    }
    else if (connection.phase == NavalConnectionPhase::Releasing && connection.releaseRequested &&
        frame.canCastOff && releaseWorker)
    {
        connection.progress = std::max(0.0f, connection.progress - dt);
        if (connection.progress <= 0.0f) return clear(NavalConnectionEvent::Released);
    }
    return NavalConnectionEvent::None;
}

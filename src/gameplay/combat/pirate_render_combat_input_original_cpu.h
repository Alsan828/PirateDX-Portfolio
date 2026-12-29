#pragma once

// The actual original nonmodal press bodies, shared without a renderer owner.
// Modal/menu ownership stays at each caller. Native resource admission is not
// inferred here; its narrower melee/unarmed caller must establish it first.
namespace OriginalGameplayCombatPointerCpu
{
template<class Capture>
inline void NormalPress(bool mouseCaptured,Capture&& capture)
{
    if (PlayerCannonActive())
    {
        if (!mouseCaptured) capture();
        else FirePlayerCannon();
        return;
    }
    if (g_game.mode == PlayerMode::ShipSteering)
    {
        if (!mouseCaptured)
        {
            capture();
        }
    }
    else
    {
        if (!mouseCaptured)
        {
            capture();
        }
        else if (IsWalkMode())
        {
            UseCurrentHeldItem();
        }
    }
}
template<class Capture>
inline void SpecialPress(bool mouseCaptured,Capture&& capture)
{
    if (PlayerCannonActive()) return;
    if (g_game.mode == PlayerMode::ShipSteering)
    {
        if (!mouseCaptured)
        {
            capture();
        }
    }
    else if (IsWalkMode())
    {
        // The first RMB press after UI/focus changes used to stop at
        // mouse capture. WM_RBUTTONUP then cleared aiming, making ADS
        // appear broken until a second press. Capture and begin aim in
        // the same input event.
        if (!mouseCaptured)
        {
            capture();
        }
        SyncPlayerEquipmentFromHeldItem();
        if (HasPlayerRanged())
        {
            BeginPlayerRangedAim();
        }
        else
        {
            TryPlayerWeaponSpecial();
        }
    }
    else if (!mouseCaptured)
    {
        capture();
    }
}
inline void NormalRelease()
{
    if (g_game.flow == GameFlow::Playing && g_game.playerBowCharging)
    {
        ReleasePlayerBowShot();
    }
}
inline void SpecialRelease()
{
    EndPlayerGuard();
    EndPlayerRangedAim();
}
} // namespace OriginalGameplayCombatPointerCpu

#pragma once
// Included after the complete ORIGINAL PrepareCaptainAppearanceRuntime.
// Only graphics factory dispatch differs; reset/action preload/order remain
// one shared original call, including the original DX11 device predicate.
namespace PirateOriginalCharacterRebuildCpu
{
template<class OriginalHost, class AfterOriginalRuntimeReset>
void RebuildCaptainAppearanceOriginalCpu(OriginalHost& host, AfterOriginalRuntimeReset&& afterReset)
{
    PrepareCaptainAppearanceRuntime();
    // Only after the ORIGINAL reset/preload/log completed, before the original
    // graphics callback. This is NOT an extra reset/finalizer/Update/first pose.
    afterReset();
    host.RebuildCaptainGraphics();
}
template<class OriginalHost>
void RebuildCaptainAppearance(OriginalHost& host)
{
    RebuildCaptainAppearanceOriginalCpu(host, [] {});
}
template<class OriginalHost>
void RebuildCrewCharacter(OriginalHost& host, int crewIndex)
{
    if (host.CrewGraphicsAvailable() && crewIndex >= 0 &&
        crewIndex < static_cast<int>(g_crewCharacterMeshes.size()))
    {
        const CharacterAppearance& appearance =
            g_game.crewMembers[static_cast<size_t>(crewIndex)].appearance;
        host.RebuildCrewGraphics(crewIndex, appearance);
    }
}
}

#pragma once
// Include after the original FootUnit candidate/aim helpers and rig globals.
// Default source keeps the exact current DX11 reader and sampler; no new scope.
struct FootUnitPoseOriginalSourcesCpu : CaptainPoseOriginalSourcesCpu
{
    bool BaseCandidate(const FootUnit& unit) const { return CubeRigFootUnitBaseCandidate(unit); }
    float RangedAimBlend(const FootUnit& unit) const { return FootUnitRangedAimBlend(unit); }
    std::size_t CrewSlotCount() const { return g_crewCubeRigMeshes.size(); }
    const auto& CrewEquipment() const { return g_game.crewEquipment; }
    bool NavalRuntime() const { return NavalRuntimeActive(); }
};

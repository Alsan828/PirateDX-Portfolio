#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>
#include <DirectXMath.h>
#include "rendering/ships/pirate_ship_lantern_motion.h"
#include "resources/ships/generated/pirate_ship_boarding_geometry.generated.h"
#include "gameplay/ships/pirate_ship_kind.h"
#include "resources/ships/generated/pirate_warship_rig.generated.h"

namespace PirateRender
{

struct FixedShipRigInputs
{
    float fill = 0.0f;
    float rudder = 0.0f;
    float sailOpen = 0.0f;
    float timeSeconds = 0.0f;
    float windGust = 0.0f;
    std::array<bool,2> boardingLadders{};
    ShipHullKind hullKind = ShipHullKind::Adventurer;
    ShipLanternTuning::Settings lanterns = ShipLanternTuning::settings;
};

inline int FixedShipBoardingPartSide(std::string_view name)
{
    if (name.find("_starboard_") != std::string_view::npos) return 1;
    if (name.find("_port_") != std::string_view::npos) return -1;
    return 0;
}

inline bool FixedShipBoardingPartVisible(std::string_view name, const std::array<bool,2>& deployed)
{
    const int side = FixedShipBoardingPartSide(name);
    if (!side) return true;
    const bool lowered = deployed[side < 0 ? 0 : 1];
    if (name.rfind("ladder_",0) == 0) return lowered;
    if (name.rfind("boarding_stowed_",0) == 0) return !lowered;
    return true;
}

inline DirectX::XMMATRIX FixedShipBoardingGateMotion(std::string_view name,
    const std::array<bool,2>& deployed, ShipHullKind hullKind = ShipHullKind::Adventurer)
{
    using namespace DirectX;
    const int side = FixedShipBoardingPartSide(name);
    if (name.rfind("boarding_gate_",0) != 0 || !side || !deployed[side < 0 ? 0 : 1])
        return XMMatrixIdentity();
    auto hinge = pirate::ship_boarding::kGateHingeStarboard;
    if(hullKind==ShipHullKind::Warship) {
        const auto p=side<0 ? pirate::warship_rig::kGatePort : pirate::warship_rig::kGateStarboard;
        hinge={p.x*side,p.y,p.z};
    }
    return XMMatrixTranslation(-hinge.x * side,-hinge.y,-hinge.z) *
        XMMatrixRotationY(pirate::ship_boarding::kGateOpenYawStarboard * side) *
        XMMatrixTranslation(hinge.x * side,hinge.y,hinge.z);
}

// Source-space rig motion shared by the DX11 scene and native DX12 packets.
// It precedes ShipVisualObjectWorldMatrix in the row-vector transform chain.
inline DirectX::XMMATRIX FixedShipRigMotionForSource(
    std::string_view sourceName, const FixedShipRigInputs& inputs)
{
    using namespace DirectX;
    const auto begins = [sourceName](std::string_view prefix) {
        return sourceName.size() >= prefix.size() &&
            sourceName.compare(0, prefix.size(), prefix) == 0;
    };
    if (begins("boarding_gate_"))
        return FixedShipBoardingGateMotion(sourceName,inputs.boardingLadders,inputs.hullKind);
    if (begins("bow_lantern_") && inputs.hullKind == ShipHullKind::Adventurer)
        return ShipBowLanternMotion(inputs.timeSeconds, inputs.windGust, inputs.lanterns);
    XMFLOAT3 pivot{};
    XMMATRIX motion = XMMatrixIdentity();
    if(inputs.hullKind==ShipHullKind::Warship) {
        if(begins("wheel_")) {
            const auto p=pirate::warship_rig::kWheel;pivot={p.x,p.y,p.z};
            motion=XMMatrixRotationZ(-inputs.rudder*2.10f);
        } else if(begins("rudder_")) {
            const auto p=pirate::warship_rig::kRudder;pivot={p.x,p.y,p.z};
            motion=XMMatrixRotationY(-inputs.rudder*.48f);
        } else if(begins("sail_")) {
            for(const auto& sail:pirate::warship_rig::kSails)if(begins(sail.prefix)) {
                pivot={sail.pivot.x,sail.pivot.y,sail.pivot.z};break;
            }
            const float open=std::clamp(inputs.sailOpen,0.0f,1.0f);
            const float fullness=std::clamp(.28f+inputs.fill*.72f,.22f,1.05f);
            motion=XMMatrixScaling(1,.045f+.955f*open,.18f+.82f*open*fullness);
        }
        return XMMatrixTranslation(-pivot.x,-pivot.y,-pivot.z)*motion*XMMatrixTranslation(pivot.x,pivot.y,pivot.z);
    }
    if (begins("wheel_"))
    {
        // Exported vertices are source X/right, Y/up, Z/bow.
        pivot = {0.0f, 4.24f, -4.48f};
        motion = XMMatrixRotationZ(-inputs.rudder * 2.10f);
    }
    else if (begins("rudder_"))
    {
        pivot = {0.0f, -0.42f, -6.26f};
        motion = XMMatrixRotationY(-inputs.rudder * 0.48f);
    }
    else if (begins("sail_"))
    {
        pivot = {0.0f, 9.17f, 0.40f};
        const float open = std::clamp(inputs.sailOpen, 0.0f, 1.0f);
        // Keep a nonzero thickness at the fully reefed endpoint.
        const float height = 0.045f + 0.955f * open;
        const float fullness = std::clamp(0.28f + inputs.fill * 0.72f,
            0.22f, 1.05f);
        motion = XMMatrixScaling(1.0f, height,
            0.18f + 0.82f * open * fullness);
    }
    return XMMatrixTranslation(-pivot.x, -pivot.y, -pivot.z) * motion *
        XMMatrixTranslation(pivot.x, pivot.y, pivot.z);
}

} // namespace PirateRender

#pragma once
#include "pirate_ship_kind.h"

// Gameplay calibration, not measured displacement or a real-world ship spec.
// Kept apart from the authored hull geometry and ocean quality settings.
struct ShipHandlingTuning
{
    float dryMass=1800.0f,buoyancy=2400.0f;
    float maxSpeed=kShipManualMaxSpeed*.75f;
    float forwardDrag=.36f,sideDrag=1.90f,angularDrag=1.30f;
    float steering=.85f,stability=1.0f;
    float acceleration=kShipThrustAcceleration,reverseAcceleration=kShipReverseAcceleration;
    float rudderResponse=5.8f,torqueScale=1.0f,lowSpeedAuthority=.16f;
    float maxYawRate=kShipMaxAngularVelocity,reverseSpeedFraction=.34f;
    float brakeForward=5.2f,brakeSide=4.8f;
};
inline const ShipHandlingTuning& ShipHandlingForHull(ShipHullKind kind)
{
    static const ShipHandlingTuning original;
    static const auto warship=[] {
        ShipHandlingTuning value;
        value.dryMass=9800.0f;value.buoyancy=13200.0f;
        value.maxSpeed=6.8f;
        value.forwardDrag=.28f;value.sideDrag=2.2f;value.angularDrag=1.0f;
        value.steering=.62f;value.stability=1.18f;
        value.acceleration=2.45f;value.reverseAcceleration=.82f;
        value.rudderResponse=2.4f;value.torqueScale=.68f;value.lowSpeedAuthority=.10f;
        value.maxYawRate=.40f;value.reverseSpeedFraction=.24f;
        value.brakeForward=2.8f;value.brakeSide=3.0f;
        return value;
    }();
    return kind==ShipHullKind::Warship ? warship : original;
}

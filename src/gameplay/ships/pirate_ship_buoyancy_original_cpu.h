#pragma once
// Include at the ORIGINAL buoyancy producer after its actual support/wetness hooks.
// Sources preserve live original writes; no copied GameState or second updater.
struct ShipBuoyancyDefaultSourcesOriginalCpu
{
    GameState& State() const {return g_game;}
    auto& TimberWetness() const {return g_shipTimberWaveWetness;}
    auto& ShipAsset() const {return g_shipAsset;}
    const auto& WorldShipLocalColliders() const {return g_worldShipLocalColliders;}
    bool CaptainHasOwnShipDeckSupport() const {return ::CaptainHasOwnShipDeckSupport();}
    XMFLOAT3 ShipVisualWorldToLocal(const XMFLOAT3& p,const XMFLOAT3& o,float yaw) const
    {return ::ShipVisualWorldToLocal(p,o,yaw);}
    float CachedShipVisibleWaterHeightAt(float x,float z) const
    {return ::CachedShipVisibleWaterHeightAt(x,z);}
    // The original wrapper owns the ONE by-value callback copy; this hook
    // passes its same const/lvalue through without another callback copy.
    template<class WaterHeight>
    FixedShipWaterSupportFit FitFixedShipDistributedSupport(WaterHeight& water) const
    {return ::FitFixedShipDistributedSupport(water);}
    float ShipHullWaterlineBowZ() const {return ::ShipHullWaterlineBowZ();}
    float ShipHullWaterlineSternZ() const {return ::ShipHullWaterlineSternZ();}
    XMFLOAT3 ShipVisualLocalToWorld(const XMFLOAT3& p,const XMFLOAT3& o,float yaw) const
    {return ::ShipVisualLocalToWorld(p,o,yaw);}
    void AddWorldShipDeckColliders() const {::AddWorldShipDeckColliders();}
    void UpdateWorldShipDeckColliderTransforms() const {::UpdateWorldShipDeckColliderTransforms();}
    void UpdateShipTimberWaveWetness(float dt) const {::UpdateShipTimberWaveWetness(dt);}
    void UpdateShipLadderWetness(float dt) const {::UpdateShipLadderWetness(dt);}
};
template<class Sources>
void UpdateShipBuoyancyOriginalCpu(const Sources& sources, float dt)
{
    GameState& state = sources.State();
    if (state.scene == SceneKind::WorldMap)
    {
        // Fit the authored hull to the sea. Carry grounded or ladder-attached
        // passengers; free swimmers and airborne actors remain independent.
        const bool ladderAttached = state.playerClimbingShipLadder && state.playerBoardShipTarget == 0;
        const bool carry = ladderAttached || sources.CaptainHasOwnShipDeckSupport();
        const XMFLOAT3 passenger = ladderAttached
            ? sources.ShipVisualWorldToLocal(state.captainPosition,state.shipPosition,state.shipYaw)
            : state.captainLocal;
        const float c = std::cos(state.shipYaw), s = std::sin(state.shipYaw);
        const auto water = [&](float x, float z)
        {
            // Use the same visible-water estimate as the attached splash roots.
            // Raw physics swell omits Seascape and the rendered legacy-wave
            // scaling, so fitting to it can lift the hull away from visible water.
            // Keep authored local Y=0 as the draft datum; do not sink the model
            // by a fixed offset or make it follow its own wake displacement.
            return sources.CachedShipVisibleWaterHeightAt(state.shipPosition.x+x*c+z*s,
                state.shipPosition.z-x*s+z*c);
        };
        const float bowZ = OwnShipIsWarship()?ShipHullBow(g_ownShipHullKind)*0.60f:pirate::fixed_ship::kHullBow*0.60f*kFixedShipAssetScale;
        const float sternZ = OwnShipIsWarship()?ShipHullStern(g_ownShipHullKind)*0.60f:pirate::fixed_ship::kHullStern*0.60f*kFixedShipAssetScale;
        const float sideX = OwnShipIsWarship()?ShipHullWaterlineHalfWidth(g_ownShipHullKind)*0.70f:pirate::fixed_ship::kWaterlineHalfWidth*0.70f*kFixedShipAssetScale;
        const float port = water(-sideX,0), starboard = water(sideX,0);
        const FixedShipWaterSupportFit support = sources.FitFixedShipDistributedSupport(water);
        const float oldBob = state.shipBuoyancyBob;
        const float oldPitch = state.shipBuoyancyPitch;
        const bool initialized = state.shipBuoyancyInitialized;
        if (!initialized)
        {
            sources.TimberWetness() = {};
            sources.ShipAsset().ladderWetness = {};
            sources.ShipAsset().ladderWetnessInitialized = false;
        }
        const float targetBob = support.height-state.shipPosition.y;
        OceanQuery::supportTargetHeight=support.height;
        OceanQuery::actualSupportHeight=state.shipPosition.y+state.shipBuoyancyBob;
        const float targetPitch = support.pitch;
        // Roll is supported along the hull, not by one pair of small wavelets.
        // Preserve the accepted forward/middle/aft roll drive independently
        // of the distributed heave/pitch support above.
        const float forwardRollZ = bowZ * 0.65f;
        const float aftRollZ = sternZ * 0.65f;
        const float rollHeightDifference = (starboard-port) * 0.50f +
            (water(sideX,forwardRollZ)-water(-sideX,forwardRollZ)) * 0.25f +
            (water(sideX,aftRollZ)-water(-sideX,aftRollZ)) * 0.25f;
        const float waveRoll = -std::atan2(rollHeightDifference,2.0f*sideX);
        const float storm = Clamp01(state.stormOcean.stormIntensity);
        const float stormBlend = SmoothStep01((storm-0.12f)/0.65f);
        const bool inertialFit = state.debugShipWaveHullResponse && initialized && dt > 0.0f;
        if (!initialized)
        {
            // Start at equilibrium after loading or changing scenes; transient
            // velocities from the previous pose must not kick the new vessel.
            state.shipBuoyancyBob = targetBob;
            state.shipBuoyancyPitch = targetPitch;
            state.shipBuoyancyBobVelocity = 0.0f;
            state.shipBuoyancyPitchVelocity = 0.0f;
        }
        else if (inertialFit)
        {
            // Calm water needs inertia too. Heave follows the supporting swell
            // sooner than pitch, so small visible ripples do not snap the bow.
            // Blend continuously into the existing full-storm response.
            const float hullLength = sources.ShipHullWaterlineBowZ()-sources.ShipHullWaterlineSternZ();
            const float hullFrequency = std::sqrt(9.81f/std::max(1.0f,hullLength));
            const float heaveOmega = (4.0f + stormBlend)*hullFrequency;
            const float pitchOmega = (2.2f + 2.05f*stormBlend)*hullFrequency;
            const int steps = std::max(1,static_cast<int>(std::ceil(dt*120.0f)));
            const float step = dt/static_cast<float>(steps);
            for (int i=0; i<steps; ++i)
            {
                state.shipBuoyancyBobVelocity += ((targetBob-state.shipBuoyancyBob)*heaveOmega*heaveOmega-
                    2.0f*0.95f*heaveOmega*state.shipBuoyancyBobVelocity)*step;
                state.shipBuoyancyPitchVelocity += ((targetPitch-state.shipBuoyancyPitch)*pitchOmega*pitchOmega-
                    2.0f*0.90f*pitchOmega*state.shipBuoyancyPitchVelocity)*step;
                state.shipBuoyancyBob += state.shipBuoyancyBobVelocity*step;
                state.shipBuoyancyPitch += state.shipBuoyancyPitchVelocity*step;
            }
        }
        else if (dt > 0.0f)
        {
            // Explicit debug comparison only; zero-delta updates hold the pose.
            state.shipBuoyancyBob = targetBob;
            state.shipBuoyancyPitch = targetPitch;
            state.shipBuoyancyBobVelocity = (targetBob-oldBob)/dt;
            state.shipBuoyancyPitchVelocity = (targetPitch-oldPitch)/dt;
        }
        const float rollGain = 1.0f + stormBlend * 0.35f;
        // Approach the roll limit smoothly, avoiding a repeated hard stop
        // when steep visible ripples alternate across the hull.
        const float rollTarget = 0.22f * std::tanh(waveRoll * rollGain / 0.22f);
        if (!initialized)
        {
            state.shipBuoyancyRoll = rollTarget;
            state.shipBuoyancyRollVelocity = 0.0f;
        }
        else if (dt > 0.0f)
        {
            // Use inertia in calm water too: instantaneous slope fitting felt
            // like wheels tracking rough ground. A low-frequency damped spring
            // keeps wave-driven rocking, with gentle overshoot and no sine loop.
            const float rollOmega = 1.50f - stormBlend * 0.20f;
            const float rollDamping = 0.72f - stormBlend * 0.06f;
            const int steps = std::max(1,static_cast<int>(std::ceil(dt*120.0f)));
            const float step = dt/static_cast<float>(steps);
            for (int i=0; i<steps; ++i)
            {
                state.shipBuoyancyRollVelocity +=
                    ((rollTarget-state.shipBuoyancyRoll)*rollOmega*rollOmega-
                        2.0f*rollDamping*rollOmega*state.shipBuoyancyRollVelocity)*step;
                state.shipBuoyancyRoll += state.shipBuoyancyRollVelocity*step;
                if (std::abs(state.shipBuoyancyRoll) > 0.26f)
                {
                    state.shipBuoyancyRoll = std::clamp(state.shipBuoyancyRoll,-0.26f,0.26f);
                    if (state.shipBuoyancyRoll*state.shipBuoyancyRollVelocity > 0.0f)
                        state.shipBuoyancyRollVelocity = 0.0f;
                }
            }
        }
        state.shipBuoyancyInitialized = true;
        if (carry)
        {
            state.captainPosition = sources.ShipVisualLocalToWorld(passenger,state.shipPosition,state.shipYaw);
            state.captainY = state.captainPosition.y;
        }
        // Refresh again after wave fitting, including while the anchor holds.
        if (sources.WorldShipLocalColliders().empty()) sources.AddWorldShipDeckColliders();
        else sources.UpdateWorldShipDeckColliderTransforms();
        sources.UpdateShipTimberWaveWetness(dt);
        sources.UpdateShipLadderWetness(dt);
        return;
    }
    if (state.scene != SceneKind::WorldMap)
    {
        state.shipBuoyancyInitialized = false;
        sources.TimberWetness() = {};
        const float settle = 1.0f - std::exp(-dt * 8.0f);
        sources.UpdateShipLadderWetness(0.0f);
        state.shipBuoyancyBob += (0.0f - state.shipBuoyancyBob) * settle;
        state.shipBuoyancyPitch += (0.0f - state.shipBuoyancyPitch) * settle;
        state.shipBuoyancyRoll += (0.0f - state.shipBuoyancyRoll) * settle;
        state.shipBuoyancyBobVelocity += (0.0f - state.shipBuoyancyBobVelocity) * settle;
        state.shipBuoyancyPitchVelocity += (0.0f - state.shipBuoyancyPitchVelocity) * settle;
        state.shipBuoyancyRollVelocity += (0.0f - state.shipBuoyancyRollVelocity) * settle;
        state.shipBowImpact += (0.0f - state.shipBowImpact) * settle;
        state.shipBowSubmergeTimer = 0.0f;
        state.shipSideImpact += (0.0f - state.shipSideImpact) * settle;
        state.shipSideImpactImpulse += (0.0f - state.shipSideImpactImpulse) * settle;
        state.shipSideImpactSide += (0.0f - state.shipSideImpactSide) * settle;
        state.shipSternDragWake += (0.0f - state.shipSternDragWake) * settle;
        state.shipBuoyancyDebug.valid = false;
        return;
    }
}

#pragma once
// Include at the original response producer after cache/once-query definitions.
struct ShipWaterResponseDefaultSourcesOriginalCpu
{
    GameState& State() const {return g_game;}
    float ShipHullWaterlineBowZ() const {return ::ShipHullWaterlineBowZ();}
    float ShipHullWaterlineSternZ() const {return ::ShipHullWaterlineSternZ();}
    XMFLOAT3 ShipForward(float yaw) const {return ::ShipForward(yaw);}
    XMFLOAT3 ShipRight(float yaw) const {return ::ShipRight(yaw);}
    float GameClockSeconds() const {return ::GameClockSeconds();}
    XMFLOAT2 OceanCurrentAt(float time) const {return ::OceanCurrentAt(time);}
    XMMATRIX ShipVisualWorldMatrix(const XMFLOAT3& p,float yaw) const
    {return ::ShipVisualWorldMatrix(p,yaw);}
    XMFLOAT3 ShipVisualLocalToWorld(const XMFLOAT3& p,const XMFLOAT3& o,float yaw) const
    {return ::ShipVisualLocalToWorld(p,o,yaw);}
    float ShipHullPhysicsLocalY() const {return ::ShipHullPhysicsLocalY();}
    const OceanSample& CachedShipPhysicsWaveSampleAt(float x,float z) const
    {return ::CachedShipPhysicsWaveSampleAt(x,z);}
    float PastPhysicsHeight(float x,float z,float sampleTime,float timeStep) const
    {return ::ShipPhysicsWaveHeightAt(x,z,sampleTime - timeStep);}
    float FixedShipSprayShoulderZ() const {return ::FixedShipSprayShoulderZ();}
    float ShipHullWaterlineHalfWidthAtZ(float z) const {return ::ShipHullWaterlineHalfWidthAtZ(z);}
    float ShipVelocityMagnitude() const {return ::ShipVelocityMagnitude();}
    XMFLOAT3 ShipLocalToWorld(const XMFLOAT3& p,const XMFLOAT3& o,float yaw) const
    {return ::ShipLocalToWorld(p,o,yaw);}
    void AddWaterWake(WaterWakeKind kind,const XMFLOAT3& p,float yaw,float duration,
        float intensity,float width,float length) const
    {::AddWaterWake(kind,p,yaw,duration,intensity,width,length);}
};
template<class Sources>
void UpdateShipWaterInteractionOriginalCpu(const Sources& sources, float dt)
{
    GameState& originalState = sources.State();
    ShipWaterInteractionState interaction{};
    if (originalState.scene != SceneKind::WorldMap)
    {
        originalState.shipWaterPreviousWorldValid = false;
        originalState.shipWaterInteraction = interaction;
        return;
    }

    const float bowZ = sources.ShipHullWaterlineBowZ();
    const float sternZ = sources.ShipHullWaterlineSternZ();
    const float hullLength = std::max(1.0f, bowZ - sternZ);
    const XMFLOAT3 forward = sources.ShipForward(originalState.shipYaw);
    const XMFLOAT3 right = sources.ShipRight(originalState.shipYaw);
    const XMFLOAT2 current = sources.OceanCurrentAt(sources.GameClockSeconds());
    const float sampleTime = originalState.timeSeconds;
    const float timeStep = std::max(1.0f / 60.0f, std::min(dt, 0.05f));
    const XMMATRIX currentWorld = sources.ShipVisualWorldMatrix(originalState.shipPosition, originalState.shipYaw);
    const XMMATRIX previousWorld = XMLoadFloat4x4(&originalState.shipWaterPreviousWorld);
    const bool hasPreviousPose = originalState.shipWaterPreviousWorldValid && dt > 0.000001f;

    const auto sampleContact = [&](float localX, float localZ)
    {
        ShipWaterContactSample sample{};
        sample.worldPosition = sources.ShipVisualLocalToWorld(
            {localX, sources.ShipHullPhysicsLocalY(), localZ},
            originalState.shipPosition,
            originalState.shipYaw);
        // One spectrum evaluation already returns height, analytic slope and
        // crest energy. The former finite differences evaluated the same wave
        // spectrum five times here, then evaluated it again for crest state.
        const OceanSample& waterSample = sources.CachedShipPhysicsWaveSampleAt(
            sample.worldPosition.x,
            sample.worldPosition.z);
        const float water = waterSample.height;
        XMFLOAT3 normal{
            -waterSample.slopeX,
            1.0f,
            -waterSample.slopeZ};
        const float normalLength = std::max(0.001f, std::sqrt(normal.x * normal.x + normal.y * normal.y + normal.z * normal.z));
        sample.waterNormal = {normal.x / normalLength, normal.y / normalLength, normal.z / normalLength};

        const float waterVerticalSpeed = OceanQuery::Active()
            ? CachedShipWaterFrameEntry(sample.worldPosition.x,sample.worldPosition.z).waterVerticalSpeed +
                current.x*waterSample.slopeX+current.y*waterSample.slopeZ
            : (water-sources.PastPhysicsHeight(sample.worldPosition.x,sample.worldPosition.z,sampleTime,timeStep))/timeStep;
        const float pointVelocityX = originalState.shipVelocity.x + right.x * (originalState.shipAngularVelocity * localZ) - forward.x * (originalState.shipAngularVelocity * localX);
        const float pointVelocityZ = originalState.shipVelocity.y + right.z * (originalState.shipAngularVelocity * localZ) - forward.z * (originalState.shipAngularVelocity * localX);
        XMFLOAT3 pointVelocity{pointVelocityX, 0.0f, pointVelocityZ};
        if (originalState.debugRebuiltShipSplashEnabled && hasPreviousPose)
        {
            const XMFLOAT3 local{localX, sources.ShipHullPhysicsLocalY(), localZ};
            XMFLOAT3 previousPoint;
            XMStoreFloat3(&previousPoint, XMVector3TransformCoord(XMLoadFloat3(&local), previousWorld));
            pointVelocity = {
                (sample.worldPosition.x - previousPoint.x) / dt,
                (sample.worldPosition.y - previousPoint.y) / dt,
                (sample.worldPosition.z - previousPoint.z) / dt};
        }
        sample.relativeVelocity = {
            pointVelocity.x - current.x,
            pointVelocity.y - waterVerticalSpeed,
            pointVelocity.z - current.y};
        sample.immersion = water - sample.worldPosition.y;
        const float normalVelocity = sample.relativeVelocity.x * sample.waterNormal.x +
            sample.relativeVelocity.y * sample.waterNormal.y +
            sample.relativeVelocity.z * sample.waterNormal.z;
        sample.normalImpact = std::max(0.0f, -normalVelocity);
        const float speedSquared = sample.relativeVelocity.x * sample.relativeVelocity.x +
            sample.relativeVelocity.y * sample.relativeVelocity.y +
            sample.relativeVelocity.z * sample.relativeVelocity.z;
        sample.tangentialSpeed = std::sqrt(std::max(0.0f, speedSquared - normalVelocity * normalVelocity));
        sample.crest = waterSample.crest;
        return sample;
    };

    const float bowSampleZ = originalState.debugRebuiltShipSplashEnabled
        ? sources.FixedShipSprayShoulderZ() : bowZ - hullLength * 0.045f;
    const float bowHalfWidth = sources.ShipHullWaterlineHalfWidthAtZ(bowSampleZ);
    interaction.bowLeft = sampleContact(-bowHalfWidth, bowSampleZ);
    interaction.bowRight = sampleContact(bowHalfWidth, bowSampleZ);
    for (int i = 0; i < 4; ++i)
    {
        const float t = (static_cast<float>(i) + 0.65f) / 4.65f;
        const float localZ = sternZ + hullLength * t;
        const float halfWidth = sources.ShipHullWaterlineHalfWidthAtZ(localZ) * 1.0f;
        interaction.sideLeft[static_cast<size_t>(i)] = sampleContact(-halfWidth, localZ);
        interaction.sideRight[static_cast<size_t>(i)] = sampleContact(halfWidth, localZ);
    }
    const float sternSampleZ = sternZ + 0.35f;
    const float sternHalfWidth = sources.ShipHullWaterlineHalfWidthAtZ(sternSampleZ) * 1.0f;
    interaction.sternLeft = sampleContact(-sternHalfWidth, sternSampleZ);
    interaction.sternRight = sampleContact(sternHalfWidth, sternSampleZ);

    interaction.valid = true;
    interaction.forwardSpeed = originalState.shipVelocity.x * forward.x + originalState.shipVelocity.y * forward.z;
    interaction.forwardFroude = std::abs(interaction.forwardSpeed) / std::sqrt(9.81f * hullLength);
    interaction.turnEnergy = std::abs(originalState.shipAngularVelocity) * hullLength;
    interaction.brakingEnergy = Clamp01(std::max(0.0f, -interaction.forwardSpeed) / 2.0f + originalState.shipSternDragWake * 0.35f);
    interaction.waveImpactEnergy = Clamp01(
        (interaction.bowLeft.normalImpact + interaction.bowRight.normalImpact) * 0.22f +
        (interaction.bowLeft.crest + interaction.bowRight.crest) * 0.24f);
    originalState.shipWaterInteraction = interaction;
    XMStoreFloat4x4(&originalState.shipWaterPreviousWorld, currentWorld);
    originalState.shipWaterPreviousWorldValid = true;
}

template<class Sources>
void EmitShipWaterResponseOriginalCpu(const Sources& sources, float)
{
    const GameState& originalState = sources.State();
    if (originalState.scene != SceneKind::WorldMap || originalState.shipBattleActive)
        return;

    const float moved = Length2D(originalState.previousShipPosition, originalState.shipPosition);
    const float speed = sources.ShipVelocityMagnitude();
    const float stoppedFromMotion = moved > 0.015f && speed < 0.42f ? Clamp01(moved * 8.0f) : 0.0f;
    if (stoppedFromMotion > 0.0f)
    {
        const XMFLOAT3 stern = sources.ShipLocalToWorld({0.0f, 0.03f, sources.ShipHullWaterlineSternZ()},
            originalState.shipPosition, originalState.shipYaw);
        sources.AddWaterWake(WaterWakeKind::Ripple, stern, originalState.shipYaw, 1.8f, stoppedFromMotion * 0.22f, 0.85f, 0.85f);
    }
}

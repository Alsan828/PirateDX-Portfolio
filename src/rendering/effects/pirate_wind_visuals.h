// World-space wind visualization. Atmospheric wind simulation remains in
// pirate_simulation.h; this module owns visible stroke generation, lifetime,
// culling, instance preparation and wind-specific telemetry.

WindVisualRuntime g_windVisualRuntime;

template<class Telemetry>
void ClearOriginalWindVisualTelemetry81a(Telemetry& telemetry)
{
    telemetry.debugWindVisualActiveCount = 0;
    telemetry.debugWindVisualVisibleCount = 0;
    telemetry.debugWindVisualDrawCalls = 0;
    telemetry.debugWindVisualMeshSwitches = 0;
    telemetry.debugWindVisualConstantUpdates = 0;
    telemetry.debugWindVisualVertices = 0;
    telemetry.debugWindVisualTriangles = 0;
    telemetry.debugWindVisualAverageLifetime = 0.0f;
    telemetry.debugWindVisualAverageScreenSize = 0.0f;
    telemetry.debugWindVisualOverdrawEstimate = 0.0f;
}

template<class Telemetry>
void ResetOriginalWindVisualRuntime81a(float sourceTime,WindVisualRuntime& runtime,Telemetry& telemetry)
{
    runtime.strokes.clear();
    if (runtime.strokes.capacity() < kWindVisualInstanceCapacity)
    {
        runtime.strokes.reserve(kWindVisualInstanceCapacity);
    }
    runtime.drawItems.clear();
    if (runtime.drawItems.capacity() < kWindVisualInstanceCapacity)
    {
        runtime.drawItems.reserve(kWindVisualInstanceCapacity);
    }
    runtime.lastSpawnTime = -10000.0f;
    runtime.lastSourceTime = sourceTime;
    runtime.visualTime = sourceTime;
    runtime.clockInitialized = true;
    runtime.spawnedInSample = 0;
    runtime.spawnSampleStart = sourceTime;
    telemetry.debugWindVisualSpawnRate = 0.0f;
    ClearOriginalWindVisualTelemetry81a(telemetry);
}

template<class Telemetry>
float AdvanceOriginalWindVisualClock81a(float sourceTime,WindVisualRuntime& runtime,Telemetry& telemetry,bool paused)
{
    if (!runtime.clockInitialized || sourceTime < runtime.lastSourceTime - 0.25f)
    {
        ResetOriginalWindVisualRuntime81a(sourceTime,runtime,telemetry);
        return runtime.visualTime;
    }
    // With animation running, advance by the full source delta so the default
    // path stays on the same timeline as the saved baseline. Updating
    // lastSourceTime while paused is what prevents a catch-up jump on resume;
    // clamping the running delta would instead slow wind after a long frame.
    const float delta = std::max(sourceTime - runtime.lastSourceTime, 0.0f);
    runtime.lastSourceTime = sourceTime;
    if (!paused)
    {
        runtime.visualTime += delta;
    }
    return runtime.visualTime;
}

void ClearWindVisualTelemetry() {ClearOriginalWindVisualTelemetry81a(g_game);}
void ResetWindVisualRuntime(float sourceTime)
{ResetOriginalWindVisualRuntime81a(sourceTime,g_windVisualRuntime,g_game);}
float AdvanceWindVisualClock(float sourceTime)
{return AdvanceOriginalWindVisualClock81a(sourceTime,g_windVisualRuntime,g_game,g_game.debugWindVisualAnimationPaused);}

float WindVisualAlphaLevel(float alpha01)
{
    static constexpr std::array<float, 5> kAlphaLevels{
        0.160f, 0.275f, 0.390f, 0.505f, 0.620f};
    const size_t index = static_cast<size_t>(std::clamp(
        static_cast<int>(Clamp01(alpha01) * static_cast<float>(kAlphaLevels.size())),
        0, static_cast<int>(kAlphaLevels.size()) - 1));
    return kAlphaLevels[index];
}

float WindVisualWeatherActivity(const WeatherState& weather)
{
    const float rain = Clamp01(LocalWeatherRain(weather));
    const float storm = Clamp01(LocalWeatherStorm(weather));
    const float pressure = Clamp01(LocalWeatherPressure(weather));
    return Clamp01(storm * 0.62f + rain * 0.30f + pressure * 0.18f);
}

template<class Telemetry,class Bounds,class Submit,class Finish>
bool ForEachOriginalWindVisualDraw81a(float timeSeconds,const XMMATRIX& view,const XMMATRIX& projection,
    WindVisualRuntime& runtime,Telemetry& telemetry,const XMFLOAT3& cameraPosition,
    Bounds&& bounds,Submit&& submit,Finish&& finish)
{
    if ((!g_game.debugWindVisualsEnabled) || (g_game.scene != SceneKind::WorldMap))
    {
        ResetOriginalWindVisualRuntime81a(timeSeconds,runtime,telemetry);
        return finish(false);
    }

    const float visualTime = AdvanceOriginalWindVisualClock81a(timeSeconds,runtime,telemetry,g_game.debugWindVisualAnimationPaused);
    if (g_game.debugWindVisualAnimationPaused)
    {
        telemetry.debugWindVisualSpawnRate = 0.0f;
    }
    const WeatherState weather = WeatherStateAtTime(GameClockSeconds());
    const float windStrength = Clamp01(std::max(LocalWeatherWind(weather), g_game.windStrength));
    const float gust = Clamp01(g_game.windGust);
    const float turbulence = Clamp01(g_game.windTurbulence);
    const float localRain = Clamp01(LocalWeatherRain(weather));
    const float localStorm = Clamp01(LocalWeatherStorm(weather));
    const float localFog = Clamp01(LocalWeatherFog(weather));
    const float weatherActivity = WindVisualWeatherActivity(weather);
    // In heavy rain the wind direction is already visible in the drifting
    // water and streaks. Keep direction aids in ordinary navigation. Let
    // the two unobstructed observation views show only physical motion.
    const bool bareSea=Tidebreak::enabled && Tidebreak::duel.hide &&
        (Tidebreak::duel.observing || Tidebreak::duel.view>=4);
    const float guideWeight=bareSea ? 0.f : 1.f-.91f*SmoothStep01((localRain+.35f*localStorm-.16f)/.70f);
    const float densityScale = std::clamp(g_game.debugWindVisualDensity, kWindVisualDensityMin, kWindVisualDensityMax);
    const float speedScale = std::clamp(g_game.debugWindVisualSpeed, kWindVisualSpeedMin, kWindVisualSpeedMax);
    if (densityScale <= 0.01f)
    {
        ResetOriginalWindVisualRuntime81a(timeSeconds,runtime,telemetry);
        return finish(false);
    }

    const float windDensity = SmoothStep01((windStrength - 0.06f) / 0.74f);
    const float gustDensity = SmoothStep01((gust - 0.08f) / 0.72f);
    // Calm information strokes linger; leave medium/high wind and strong
    // gusts on the existing response. Smooth boundaries avoid a speed tier.
    const float lowWindWeight = 1.0f - SmoothStep01((std::max(windStrength, gust) - 0.12f) / 0.38f);
    const float lowWindSpeedScale = 1.0f - 0.45f * lowWindWeight;
    const float lowWindLifetimeScale = 1.0f + 0.50f * lowWindWeight;
    const float densityDriver = Clamp01(
        windDensity * 0.72f + gustDensity * 0.20f + weatherActivity * 0.32f);
    const float energy = Clamp01(
        0.10f + (windStrength - 0.06f) * 0.82f + gust * 0.42f +
        turbulence * 0.14f + weatherActivity * 0.22f);
    XMFLOAT2 wind = Normalize2D(g_game.windDirection, {0.0f, 1.0f});
    const float shipMoveSpeed = std::sqrt(
        g_game.shipVelocity.x * g_game.shipVelocity.x + g_game.shipVelocity.y * g_game.shipVelocity.y);
    const float sailingBoost = g_game.mode == PlayerMode::ShipSteering ? Clamp01(shipMoveSpeed / 5.5f) : 0.0f;
    // Information lines express the physical surface wind's world XZ
    // blow-toward direction. Ship-relative/apparent wind cannot rotate them.
    const XMFLOAT3 shipForward = ShipForward(g_game.shipYaw);
    const XMFLOAT3 shipRight = ShipRight(g_game.shipYaw);
    const XMFLOAT2 shipForwardXZ{shipForward.x, shipForward.z};
    const XMFLOAT2 shipRightXZ{shipRight.x, shipRight.z};
    const float shipWindFacing = shipForward.x * wind.x + shipForward.z * wind.y;
    const float shipWindSpeed = g_game.shipVelocity.x * wind.x + g_game.shipVelocity.y * wind.y;
    const float downwindSailingBoost = g_game.mode == PlayerMode::ShipSteering
        ? Clamp01(std::max(0.0f, shipWindSpeed) / 5.2f) : 0.0f;
    const float headwindFacingBoost = g_game.mode == PlayerMode::ShipSteering
        ? Clamp01((-shipWindFacing - 0.12f) / 0.88f) * sailingBoost : 0.0f;
    const float headwindSailingBoost = g_game.mode == PlayerMode::ShipSteering
        ? Clamp01(std::max(0.0f, -shipWindSpeed) / 4.2f + headwindFacingBoost * 0.45f) : 0.0f;
    const float apparentWindBoost = Clamp01(sailingBoost * 0.40f + headwindSailingBoost * 0.72f);
    const float visualCatchup = Clamp01(
        downwindSailingBoost * (0.72f + windStrength * 0.28f) + sailingBoost * 0.18f);
    const float effectiveSpeedScale = std::clamp(
        speedScale * (1.0f + windDensity * 0.55f + gustDensity * 0.38f +
            weatherActivity * 0.16f + downwindSailingBoost * (1.20f + windStrength * 0.72f) +
            sailingBoost * 0.28f + headwindSailingBoost * 0.62f),
        kWindVisualSpeedMin, 3.6f);
    const float travelStretch = 1.0f + visualCatchup * (0.18f + windStrength * 0.16f) + headwindSailingBoost * 0.10f;

    // The generation domain follows the ship, while every born stroke remains
    // fixed in world space. This keeps the visible field concentrated around
    // the vessel and in the water the player is sailing toward without making
    // existing strokes chase either the ship or camera.
    const XMFLOAT3 focus=PirateControlledCreature::OwnsPlayer()
        ? XMFLOAT3{PirateControlledCreature::FocusPosition().x,0.0f,PirateControlledCreature::FocusPosition().z}
        : XMFLOAT3{g_game.shipPosition.x,0.0f,g_game.shipPosition.z};
    // Four times the life with half the births targets twice the former
    // active population before capacity/view limits, retaining the 1.75 boost.
    const float spawnRate = 0.5f * kWindVisualSpawnRateMultiplier * densityScale * (
        0.18f + windDensity * 1.55f + gustDensity * 0.55f +
        weatherActivity * 0.62f + sailingBoost * 0.32f +
        downwindSailingBoost * 0.22f + headwindSailingBoost * 0.28f);
    float spawnInterval = 1.0f / std::max(spawnRate, 0.055f);
    // Compensate the longer life even when the minimum birth rate applies;
    // do not increase steady-state pool pressure just because calm lasts longer.
    spawnInterval *= lowWindLifetimeScale;
    const bool gustPacketActive = g_game.debugWindGustPackets && gust > 0.34f;
    if (gustPacketActive)
    {
        const float packet = SmoothStep01((std::sin(visualTime * 0.72f) - 0.18f) / 0.82f);
        spawnInterval /= 1.0f + packet * (0.35f + gust * 1.20f);
    }
    if (runtime.lastSpawnTime < -9000.0f)
    {
        runtime.lastSpawnTime = visualTime - spawnInterval + 0.35f;
        runtime.spawnSampleStart = visualTime;
    }

    auto spawnStroke = [&](float spawnTime, float gustPacketSideCenter)
    {
        const int seed = runtime.nextStrokeSeed++;
        const float a = WeatherHash01(seed, 402), b = WeatherHash01(seed, 403);
        const float c = WeatherHash01(seed, 404), d = WeatherHash01(seed, 405);
        const float e = WeatherHash01(seed, 406);
        WindVisualStroke stroke;
        stroke.kind = WindVisualStrokeKind::Straight;
        const float zoneSeed = WeatherHash01(seed, 413);
        const float frontProbability = std::clamp(
            0.62f + windDensity * 0.18f + sailingBoost * 0.08f + weatherActivity * 0.06f,
            0.62f,
            0.90f);
        float shipForwardOffset = 0.0f;
        float shipSideOffset = 0.0f;
        if (zoneSeed < frontProbability)
        {
            const float forwardT = std::pow(a, 0.72f);
            const float rearReach = 4.5f + (1.0f - windDensity) * 2.5f;
            const float forwardReach = 24.0f + windDensity * 10.0f +
                weatherActivity * 5.0f + sailingBoost * 8.0f;
            shipForwardOffset = -rearReach + forwardT * (rearReach + forwardReach);
            const float corridorHalfWidth =
                (10.0f + windDensity * 5.0f + weatherActivity * 3.0f) *
                (1.0f - forwardT * 0.18f);
            shipSideOffset = gustPacketActive
                ? gustPacketSideCenter + (b - 0.5f) * 5.0f
                : (b - 0.5f) * corridorHalfWidth * 2.0f;
        }
        else
        {
            const float angle = a * XM_2PI;
            const float radius = 5.0f + std::sqrt(b) *
                (10.0f + windDensity * 4.0f + weatherActivity * 3.0f);
            shipForwardOffset = std::cos(angle) * radius;
            shipSideOffset = std::sin(angle) * radius;
        }
        const float worldX = focus.x + shipForwardXZ.x * shipForwardOffset + shipRightXZ.x * shipSideOffset;
        const float worldZ = focus.z + shipForwardXZ.y * shipForwardOffset + shipRightXZ.y * shipSideOffset;
        // Rain and squalls pull the readable layer slightly closer to the sea,
        // while wind energy still lifts individual strokes within that layer.
        float height = 2.10f + c * 2.25f + energy * 0.50f -
            localRain * 0.18f - localStorm * 0.12f;
        float layerScale = 1.0f;
        float heightAlpha = 1.0f;
        if (g_game.debugWindHeightLayers)
        {
            const float layer = WeatherHash01(seed, 412);
            if (layer < 0.70f)
            {
                height = 1.8f + c * 2.2f;
            }
            else if (layer < 0.95f)
            {
                height = 4.0f + c * 3.0f;
                layerScale = 1.08f;
                heightAlpha = 0.88f;
            }
            else
            {
                height = 7.0f + c * 3.0f;
                layerScale = 1.18f;
                heightAlpha = 0.70f;
            }
        }
        // Match the baseline catch-up path: delayed strokes sample the sea at
        // their own spawn time, not at the frame that happens to create them.
        stroke.position = {worldX, SeaWaveHeightAt(worldX, worldZ, spawnTime) + height, worldZ};
        // Positive local X points downwind. No random angular fan or wobble.
        stroke.rotation = {0.0f, -std::atan2(wind.y, wind.x), 0.0f};
        const float halfLength = (2.2f + b * 1.2f + windDensity * 1.5f) * travelStretch;
        const float thickness = 0.65f + c * 0.25f + windDensity * 0.20f;
        stroke.scale = {halfLength, thickness, thickness};
        // Use a readable lifetime, independent of travel speed. The line moves
        // through the world instead of drawing a stationary calligraphic mark.
        stroke.lowWindLifetimeScale = lowWindLifetimeScale;
        stroke.writeDuration = (0.30f + d * 0.12f) * kWindVisualLifetimeMultiplier * stroke.lowWindLifetimeScale;
        stroke.eraseDuration = (1.25f + e * 0.55f) * kWindVisualLifetimeMultiplier * stroke.lowWindLifetimeScale;
        const float driftSpeed = (1.4f + windDensity * 4.0f + gust * 1.4f) * effectiveSpeedScale;
        stroke.travelSpeed = driftSpeed * lowWindSpeedScale;
        stroke.scale.x *= layerScale;
        stroke.scale.y *= layerScale;
        stroke.scale.z *= layerScale;
        stroke.birthTime = spawnTime;
        stroke.alpha01 = Clamp01(
            (0.38f + energy * 0.27f + windDensity * 0.10f + weatherActivity * 0.08f +
                a * 0.18f + visualCatchup * 0.08f + apparentWindBoost * 0.10f) *
            heightAlpha * (1.0f - localFog * 0.18f));
        runtime.strokes.push_back(stroke);
        ++runtime.spawnedInSample;
    };

    // Free naturally expired slots before scheduling; never evict a live line.
    runtime.strokes.erase(std::remove_if(runtime.strokes.begin(), runtime.strokes.end(),
        [&](const WindVisualStroke& stroke)
        {
            return visualTime - stroke.birthTime > stroke.writeDuration + stroke.eraseDuration + 0.10f;
        }), runtime.strokes.end());
    const float occupancy = static_cast<float>(runtime.strokes.size()) / static_cast<float>(kWindVisualInstanceCapacity);
    spawnInterval *= 1.0f + 3.0f * SmoothStep01((occupancy - 0.60f) / 0.40f);

    if (!g_game.debugWindVisualAnimationPaused)
    {
        int safety = 0;
        while (visualTime - runtime.lastSpawnTime >= spawnInterval && safety++ < 4)
        {
            runtime.lastSpawnTime += spawnInterval;
            const float batchSeed = WeatherHash01(runtime.nextStrokeSeed, 408);
            const float secondaryBatchSeed = WeatherHash01(runtime.nextStrokeSeed, 414);
            int batchCount = 1;
            if (batchSeed < 0.16f + densityDriver * 0.62f || densityScale > 0.80f)
                ++batchCount;
            if ((densityDriver > 0.62f || densityScale > 1.05f) &&
                secondaryBatchSeed < 0.18f + densityDriver * 0.35f)
                ++batchCount;
            if ((sailingBoost > 0.82f || headwindSailingBoost > 0.70f) && secondaryBatchSeed > 0.62f)
                ++batchCount;
            if (gustPacketActive && batchSeed > 0.42f)
                batchCount += 1 + (batchSeed > 0.78f ? 1 : 0);
            batchCount = std::min(batchCount, 6);
            size_t cap = static_cast<size_t>(std::clamp(
                18.0f + windDensity * 36.0f + gustDensity * 10.0f +
                    weatherActivity * 12.0f + sailingBoost * 8.0f +
                    downwindSailingBoost * 6.0f + headwindSailingBoost * 8.0f,
                18.0f,
                96.0f));
            if (g_game.debugWindAdaptiveCap)
                cap = static_cast<size_t>(std::clamp(static_cast<float>(cap) * (0.55f + densityScale * 0.45f), 20.0f, 96.0f));
            cap = std::min(kWindVisualInstanceCapacity, cap + cap / 2);
            const float packetSideCenter = (batchSeed - 0.5f) *
                (16.0f + energy * 6.0f - visualCatchup * 2.0f);
            for (int i = 0; i < batchCount && runtime.strokes.size() < cap; ++i)
                spawnStroke(
                    runtime.lastSpawnTime + static_cast<float>(i) *
                        (0.34f + WeatherHash01(runtime.nextStrokeSeed + i, 409) * 0.28f),
                    packetSideCenter + (static_cast<float>(i) - static_cast<float>(batchCount - 1) * 0.5f) * 1.8f);
        }
    }

    const float spawnSampleDuration = visualTime - runtime.spawnSampleStart;
    if (spawnSampleDuration >= 1.0f)
    {
        telemetry.debugWindVisualSpawnRate = static_cast<float>(runtime.spawnedInSample) / std::max(spawnSampleDuration, 0.001f);
        runtime.spawnedInSample = 0;
        runtime.spawnSampleStart = visualTime;
    }
    telemetry.debugWindVisualActiveCount = static_cast<uint32_t>(runtime.strokes.size());
    if (runtime.strokes.empty())
    {
        ClearOriginalWindVisualTelemetry81a(telemetry);
        return finish(false);
    }

    const RenderFrustum frustum = BuildRenderFrustum(view, projection);
    std::vector<WindVisualDrawItem>& items = runtime.drawItems;
    items.clear();
    float totalLifetime = 0.0f, totalScreenSize = 0.0f, totalOverdraw = 0.0f;
    for (WindVisualStroke& stroke : runtime.strokes)
    {
        totalLifetime += stroke.writeDuration + stroke.eraseDuration;
        const float age = visualTime - stroke.birthTime;
        if (age <= 0.0f) continue;
        // Integrate only newly elapsed visual time, even while offscreen.
        // The birth anchor never follows the camera/ship. Sampling current
        // wind changes future travel, never rotates/recomputes past travel.
        // Repeated draws or paused visual time therefore add zero displacement.
        const float travelDt = std::max(age - stroke.advectedAge, 0.0f);
        stroke.travelX += static_cast<double>(wind.x) * stroke.travelSpeed * travelDt;
        stroke.travelZ += static_cast<double>(wind.y) * stroke.travelSpeed * travelDt;
        stroke.advectedAge = age;
        const float lifetime = stroke.writeDuration + stroke.eraseDuration;
        const float fadeIn = SmoothStep01(age / std::max(stroke.writeDuration, 0.001f));
        const float fadeOut = SmoothStep01((lifetime - age) /
            (0.55f * kWindVisualLifetimeMultiplier * stroke.lowWindLifetimeScale));
        // Immutable birth properties provide distinct, slow breathing phases;
        // visual age stops with pause, and no per-frame random values are used.
        const float breathPhase = stroke.alpha01 * 37.0f + stroke.eraseDuration * 11.0f;
        const float breath = 0.94f + 0.06f * std::sin(breathPhase + age * (1.1f + stroke.alpha01 * 0.5f));
        const float envelope = fadeIn * fadeOut * breath;
        if (envelope <= 0.001f) continue;

        const size_t kind = static_cast<size_t>(stroke.kind);
        if (kind >= static_cast<size_t>(WindVisualStrokeKind::Count)) continue;
        const auto sourceBounds = bounds(kind);
        if (!sourceBounds) continue;
        const auto& mesh = *sourceBounds;
        XMFLOAT3 position = stroke.position;
        position.x = static_cast<float>(static_cast<double>(stroke.position.x) + stroke.travelX);
        position.z = static_cast<float>(static_cast<double>(stroke.position.z) + stroke.travelZ);
        const float maxScale = std::max({std::abs(stroke.scale.x), std::abs(stroke.scale.y), std::abs(stroke.scale.z)});
        const XMFLOAT3 scaledCenter{
            mesh.localBoundsCenter.x * stroke.scale.x,
            mesh.localBoundsCenter.y * stroke.scale.y,
            mesh.localBoundsCenter.z * stroke.scale.z};
        const XMMATRIX rotation = XMMatrixRotationRollPitchYaw(stroke.rotation.x, stroke.rotation.y, stroke.rotation.z);
        XMFLOAT3 rotatedCenter{};
        XMStoreFloat3(&rotatedCenter, XMVector3TransformNormal(XMLoadFloat3(&scaledCenter), rotation));
        const XMFLOAT3 center{position.x + rotatedCenter.x, position.y + rotatedCenter.y, position.z + rotatedCenter.z};
        const float radius = mesh.localBoundsRadius * maxScale + 0.05f + maxScale * 1.10f;
        if (!IsSphereVisibleInFrustum(frustum, center, radius)) continue;
        const float dx = center.x - cameraPosition.x;
        const float dy = center.y - cameraPosition.y;
        const float dz = center.z - cameraPosition.z;
        const float distance = std::sqrt(dx * dx + dy * dy + dz * dz);
        const float screenSize = radius / std::max(distance, 0.25f);
        // Bound the angular size of the cue. Keep the original lifetime,
        // direction, swept bounds and emission rhythm for navigation.
        const float nearFade = SmoothStep01((distance - 3.0f) / 9.0f);
        const float apparentLength = std::abs(stroke.scale.x) / std::max(distance, 0.25f);
        const float shorten = 1.0f / std::sqrt(1.0f + 72.0f * apparentLength * apparentLength);
        const float contrast = 0.21f + 0.14f * shorten;
        // A navigation stroke is a tube of radius .032 in local space.
        // A distant, unresolved tube rasterizes as a line of bright dots.
        // Fade by its subtended width. Keep the same cutoff across the
        // adaptive render scales and keep stroke motion alive on descent.
        const float width = 2.f * .032f * .68f * std::abs(stroke.scale.y);
        const float angularWidth = width / std::max(distance, .25f);
        const float resolved = SmoothStep01((angularWidth - .00109f) / .00109f);
        const float localGuide = 1.f - SmoothStep01((std::abs(dy) - 15.f) / 17.f);
        const float alpha = WindVisualAlphaLevel(stroke.alpha01) * envelope * nearFade * contrast *
            guideWeight * resolved * localGuide;
        if(alpha<=.0005f)continue;
        totalScreenSize += screenSize;
        totalOverdraw += screenSize * screenSize * alpha;

        const XMMATRIX world = XMMatrixScaling(stroke.scale.x * shorten, stroke.scale.y * 0.68f, stroke.scale.z * 0.68f) *
            rotation * XMMatrixTranslation(position.x, position.y, position.z);
        XMFLOAT4X4 rows{};
        XMStoreFloat4x4(&rows, world);
        WindVisualDrawItem item;
        item.kind = static_cast<uint32_t>(kind);
        item.cameraDistance = distance;
        item.screenSize = screenSize;
        item.instance.worldRow0 = {rows._11, rows._12, rows._13, rows._14};
        item.instance.worldRow1 = {rows._21, rows._22, rows._23, rows._24};
        item.instance.worldRow2 = {rows._31, rows._32, rows._33, rows._34};
        item.instance.worldRow3 = {rows._41, rows._42, rows._43, rows._44};
        // Full static geometry; only one instance alpha changes with age.
        // XY remain reserved for the existing instance layout, not UV gates.
        item.instance.strokeParams = {0.0f, 1.0f, alpha, 0.0f};
        items.push_back(item);
        if (items.size() >= kWindVisualInstanceCapacity) break;
    }

    telemetry.debugWindVisualVisibleCount = static_cast<uint32_t>(items.size());
    telemetry.debugWindVisualAverageLifetime = totalLifetime / static_cast<float>(runtime.strokes.size());
    telemetry.debugWindVisualAverageScreenSize = items.empty() ? 0.0f : totalScreenSize / static_cast<float>(items.size());
    telemetry.debugWindVisualOverdrawEstimate = totalOverdraw;
    submit(items, view, projection, visualTime);
    return finish(!items.empty());
}


WindVisualPassConstantBuffer BuildOriginalWindVisualPass81a(const XMMATRIX& view,const XMMATRIX& projection,
    float timeSeconds,const XMFLOAT3& cameraPosition,const XMFLOAT4& fogColor)
{
    const WeatherState weather = WeatherStateAtTime(GameClockSeconds());
    const float localFog = Clamp01(LocalWeatherFog(weather));
    const float fogStart = 7.0f - localFog * 2.0f;
    const float fogEnd = 48.0f - localFog * 22.0f;
    WindVisualPassConstantBuffer constants{};
    constants.view = XMMatrixTranspose(view);
    constants.projection = XMMatrixTranspose(projection);
    constants.cameraPositionTime = {cameraPosition.x,cameraPosition.y,cameraPosition.z,timeSeconds};
    constants.fogColor = fogColor;
    constants.fogParams = {fogStart,1.0f/std::max(fogEnd-fogStart,0.001f),localFog,
        g_game.debugWindAnalyticFog?1.0f:0.0f};
    constants.featureParams = {g_game.debugWindPremultipliedAlpha?1.0f:0.0f,0.0f,0.0f,0.0f};
    return constants;
}

bool DrawWindVisuals(float timeSeconds, const XMMATRIX& view, const XMMATRIX& projection)
{
    const auto cpuStart = std::chrono::steady_clock::now();
    const auto finish = [&](bool executed)
    {
        const float cpuMs = static_cast<float>(std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - cpuStart).count());
        g_game.debugWindVisualCpuMs = cpuMs;
        g_game.debugWindVisualCpuAverageMs = g_game.debugWindVisualCpuAverageMs <= 0.0f
            ? cpuMs
            : g_game.debugWindVisualCpuAverageMs + (cpuMs - g_game.debugWindVisualCpuAverageMs) * 0.08f;
        g_game.debugWindVisualCpuSamplePeakMs = std::max(g_game.debugWindVisualCpuSamplePeakMs, cpuMs);
        if (g_game.debugWindVisualCpuSampleTime <= 0.0f ||
            timeSeconds < g_game.debugWindVisualCpuSampleTime)
        {
            g_game.debugWindVisualCpuSampleTime = timeSeconds;
        }
        if (timeSeconds - g_game.debugWindVisualCpuSampleTime >= 1.0f)
        {
            g_game.debugWindVisualCpuPeakMs = g_game.debugWindVisualCpuSamplePeakMs;
            g_game.debugWindVisualCpuSamplePeakMs = 0.0f;
            g_game.debugWindVisualCpuSampleTime = timeSeconds;
        }
        return executed;
    };

    const auto bounds=[](size_t kind)->std::optional<WindVisualBoundsCpu81a> {
        if(kind>=g_windVisualStrokeMeshes.size())return std::nullopt;
        const auto& mesh=g_windVisualStrokeMeshes[kind];
        return WindVisualBoundsCpu81a{mesh.localBoundsCenter,mesh.localBoundsRadius};
    };
    return ForEachOriginalWindVisualDraw81a(timeSeconds,view,projection,g_windVisualRuntime,g_game,
        g_renderCameraPosition,bounds,SubmitWindVisualDrawItems,finish);
}

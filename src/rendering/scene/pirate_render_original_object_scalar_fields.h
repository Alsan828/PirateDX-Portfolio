// Intentionally unguarded: the actual Object and its native CPU scalar product
// include the SAME original declarations, order, types and initialization expressions.
    DirectX::XMFLOAT3 position{0.0f, 0.0f, 0.0f};
    DirectX::XMFLOAT3 rotation{0.0f, 0.0f, 0.0f};
    DirectX::XMFLOAT3 scale{1.0f, 1.0f, 1.0f};
    bool waterSpray = false;
    bool softWaterParticle = false;
    float softParticleAge = 0.0f;
    float softParticleKind = 0.0f;
    float softParticleLayer = 1.0f;
    float softParticleStrength = 1.0f;
    float softParticleLodFade = 1.0f;
    DirectX::XMFLOAT4X4 worldOverride{
        1.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 1.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 1.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 1.0f};
    bool useWorldOverride = false;
    // Keeps authored collision/terrain support in the scene without drawing
    // its legacy visual mesh. Used by imported visual shells.
    bool collisionOnly = false;
    // Large terrain meshes that cross the water plane must not be drawn into
    // the mirrored water pass, otherwise their submerged cliff walls appear
    // as a second dark island silhouette above the far shoreline.
    bool excludeFromWaterReflection = false;
    bool windResponsive = false;
    bool foliageSurface = false;
    float foliageWindPhase = 0.0f;
    // World-island atmospheric hierarchy. Zero keeps ordinary scene objects
    // on the global fog path; larger values let low island mass merge into
    // sea haze sooner while preserving elevated silhouettes.
    float distantAtmosphereClass = 0.0f;
    // Distance to the owning island center. Keeping this value common across
    // all of an island's meshes prevents a far clip/fog plane from revealing
    // the near shore before the ridge and back shore.
    float distantAtmosphereDistance = 0.0f;
    // 0 = regular mesh, 1 = stylized fire, 2 = stylized smoke.
    float stylizedEffectKind = 0.0f;
    // Explosion mesh presentation; ordinary meshes keep zero fog-slot payload.
    float effectOpacity = 1.0f;
    float effectAge = 0.0f;
    float effectSeed = 0.0f;
    bool explosionTransparent = false;
    bool alphaBlended = false;
    bool additiveBlended = false;
    // Absorbing cannon flight ribbon: shared trail shader, standard alpha blend.
    bool cannonSmokeTrail = false;
    // Camera-space held items are composed in a dedicated late pass. They
    // retain depth against each other, but never test against world geometry.
    bool firstPersonViewmodel = false;
    bool directionalShadowDisabled = false;
    // Local emissive ribbons are composited after volumetric weather.  They
    // still depth-test against the scene, but clouds must not treat their
    // pixels as empty sky and wash them out.
    bool renderAfterWeather = false;
    float sailFill = 0.0f;
    float sailOpen = 1.0f;
    float windStrokeStart = 0.0f;
    float windStrokeEnd = 1.0f;
    // Procedural island shoreline material profile. These fields are ignored
    // by ordinary scene objects and avoid another shoreline lookup at draw time.
    float shorelineCoastProfile = 0.0f;
    float shorelineCoastSeedA = 0.0f;
    float shorelineCoastSeedB = 0.0f;

#pragma once
#include "pirate_render_surface_water_original_cpu.h"

template<class Append,class Visit>
inline bool EmitOriginalRebuiltShipSplashObjectsCpu(const XMFLOAT3& rebuildRenderEye,Append&& append,Visit&& visit)
{
    using Group=PirateRender::SurfaceWaterGroupCpu;
    using Kind=PirateRender::SurfaceWaterMeshCpu;
    if (!g_game.debugRebuiltShipSplashEnabled || !g_game.debugShipSprayEnabled || !ShipSplash::Supported()) return false;
    // Continuous low curls join detached sheets at the actual wet shell.
    // Their contact can retreat down the forebody as the bow rises.
    const auto forward = ShipForward(g_game.shipYaw);
    const auto current = OceanCurrentAt(GameClockSeconds());
    const XMMATRIX shipWorld = ShipVisualWorldMatrix(g_game.shipPosition, g_game.shipYaw);
    const auto windContext = ShipSplash::MakeSprayWindContext(shipWorld);
    for (int index = 0; index < 2 && g_game.shipWaterInteraction.valid; ++index)
    {
        visit(Group::RebuiltRoot,static_cast<size_t>(index));
        if (!g_game.debugShipBowSheets) continue;
        const float side = index == 0 ? -1.0f : 1.0f;
        ShipSplash::BowWaterlineContact contact;
        if (!ShipSplash::ResolveBowWaterline(contact, side, g_game.timeSeconds, shipWorld, 1.0f, true)) continue;
        const auto flow = ShipSplash::ResolveBowCruiseFlow(contact, side, forward, current);
        const float energy = flow.energy;
        if (energy <= 0.0f || ShipWake::WetAt({contact.position.x, contact.position.z}) <= 0.0f) continue;
        Object root;
        root.mesh = g_shipImpactWaterMeshes[index];
        root.position = contact.position;
        root.position.y += ShipSplash::kBowCruiseSurfaceOffset;
        root.rotation.y = std::atan2(flow.discharge.x, flow.discharge.y);
        // The low root follows the shell and points into the detached film.
        // Its lift grows where the shell actually compresses water.
        const float phase = g_game.timeSeconds * 3.10f + side * 1.73f;
        const float ripple = 1.0f + std::sin(phase) * 0.06f + std::sin(phase * 2.19f + side) * 0.035f;
        const float wetLip = std::sqrt(energy);
        root.scale = {(0.46f + energy * 0.78f) / ripple,
            (0.045f + wetLip * (0.15f + flow.pressure * 0.095f)) * ripple,
            (0.22f + wetLip * 0.81f) * ripple};
        root.softWaterParticle = true;
        root.effectAge = kHullWaterContactEffectAge; // Continuously renewed wet-shell source.
        root.effectSeed = 93.0f + index;
        root.softParticleAge = 0.32f + std::sin(g_game.timeSeconds * 0.65f + side) * 0.045f;
        root.softParticleKind = static_cast<float>(64 + (index == 0 ? 0 : 2) * 4 + (side > 0.0f ? 32 : 0));
        root.softParticleStrength = 0.90f + energy * 0.50f;
        root.softParticleLayer = 1.0f;
        root.softParticleLodFade = wetLip * (0.60f + energy * 0.22f);
        append(root,static_cast<Kind>(index),Group::RebuiltRoot,static_cast<size_t>(index),0);
    }
    size_t sourceOrdinal=0;
    for (const auto& p : g_game.shipSprayParticles)
    {
        const auto ordinal=sourceOrdinal++;
        visit(Group::RebuiltParticle,ordinal);
        if (!p.rebuilt || p.age < 0.0f) continue;
        const bool bowWhitewater = ShipSplash::BowWhitewater(p.origin);
        const bool shipMist = ShipSplash::ShipMist(p);
        if ((bowWhitewater && !ShipSplash::BowLayerVisible(p.kind)) ||
            (shipMist && !g_game.debugShipBowMist) ||
            (p.surfaceMist && !g_game.debugShipWaterlineMist)) continue;
        const float life = Clamp01(p.age / std::max(p.duration, 0.001f));
        const bool bowImpactSheet = p.kind == ShipSprayKind::Sheet && p.origin == ShipSprayOrigin::BowSlam;
        const bool volumeImpact = p.kind == ShipSprayKind::Sheet &&
            (p.origin == ShipSprayOrigin::BowSlam || p.origin == ShipSprayOrigin::WaveStrike);
        const bool volumeStream = p.kind == ShipSprayKind::Stream || p.kind == ShipSprayKind::Droplet;
        const float eventShape = std::sin(p.phase * 1.73f);
        const float grow = SmoothStep01(p.age / ((bowImpactSheet ? 0.065f : 0.11f) *
            (volumeImpact ? 1.0f + eventShape * 0.24f : 1.0f)));
        const float fade = 1.0f - SmoothStep01((life - 0.68f) / 0.32f);
        const float landedFade = p.landed ? 1.0f - Clamp01(p.landedAge / p.landedDuration) : 1.0f;
        Object object;
        const auto selectedKind=p.kind==ShipSprayKind::Sheet ? static_cast<Kind>(p.eventId%g_shipImpactWaterMeshes.size()) :
            (volumeStream ? Kind::ImpactStream : Kind::Mist);
        object.mesh = p.kind == ShipSprayKind::Sheet
            ? g_shipImpactWaterMeshes[p.eventId % g_shipImpactWaterMeshes.size()]
            : (volumeStream ? g_shipImpactStreamMesh : g_shipSprayMistMesh);
        object.position = p.position;
        object.rotation = {life * 0.35f, p.yaw, 0.0f};
        object.scale = {p.width * (0.35f + grow * 0.65f), p.height * (0.28f + grow * 0.72f), p.length};
        if (p.kind == ShipSprayKind::Sheet && !volumeImpact && !bowWhitewater)
        {
            // Continuous displacement reads as a low attached curl, not a
            // second tall impact hiding behind the new breaker.
            object.scale.y *= 0.48f;
            object.scale.z *= 0.72f;
        }
        object.softWaterParticle = true;
        object.effectAge = p.age;
        object.effectSeed = p.phase + static_cast<float>(p.eventId & 65535u);
        object.softParticleAge = p.landed ? 0.80f + (1.0f - landedFade) * 0.20f : life;
        // bit 6 selects bow whitewater and hull-impact mist. Atlas/variant/mirror keep
        // their original low six bits in both DX11 and native CPU originals.
        object.softParticleKind = static_cast<float>(static_cast<int>(p.kind) + p.atlasVariant * 4 +
            (p.side > 0.0f ? 32 : 0) + (bowWhitewater || shipMist ? 64 : 0));
        object.softParticleStrength = 0.70f + p.intensity * 0.85f;
        object.softParticleLayer = 1.0f;
        object.softParticleLodFade = fade * landedFade;
        if (p.kind == ShipSprayKind::Sheet && bowWhitewater)
        {
            const auto placement = ShipSplash::PlaceBowSheet(p);
            object.position = placement.position;
            object.rotation = placement.rotation;
            object.scale = placement.scale;
            // Entrained air brightens the torn lip, while the film loses
            // optical thickness as it opens. Keep the exact shared transform
            // so child drops still leave the mesh rim used by ShedBow.
            const float opening = SmoothStep01((life - 0.16f) / 0.68f);
            object.softParticleStrength = 0.95f + Clamp01(p.intensity) * 0.60f;
            const float thinning = bowImpactSheet ? 0.48f : 0.62f;
            object.softParticleLodFade *= (0.42f + grow * 0.58f) *
                (0.78f + Clamp01(p.intensity) * 0.17f) * (1.0f - opening * thinning);
        }
        else if (p.kind == ShipSprayKind::Sheet)
        {
            object.rotation.x = -0.14f + life * (0.42f + p.curl * 0.18f);
            if (volumeImpact)
            {
                // The water opens sideways while the crest loses height. Its
                // ballistic root and existing fragment/deposition ownership stay intact.
                const float collapseStart = 0.29f + eventShape * 0.085f;
                const float collapse = SmoothStep01((life - collapseStart) / (1.0f - collapseStart));
                object.scale.x *= 1.0f + collapse * 0.20f;
                object.scale.y *= (1.0f - collapse * 0.55f) * (0.95f + eventShape * 0.14f);
                object.scale.z *= (1.0f + collapse * 0.28f) * (1.0f + std::cos(p.phase) * 0.13f);
                object.rotation.y += eventShape * 0.085f;
                object.rotation.z = std::cos(p.phase * 1.31f) * (0.035f + collapse * 0.09f);
            }
            if (p.landed) object.scale.y *= landedFade * 0.30f;
        }
        else if (volumeStream)
        {
            // A real tapered water ligament follows velocity, never the camera.
            // Reuse its existing particle trajectory and shedding budget.
            const float horizontalSpeed = std::hypot(p.velocity.x, p.velocity.z);
            object.rotation = {std::atan2(horizontalSpeed, p.velocity.y),
                std::atan2(p.velocity.x, p.velocity.z), 0.0f};
            object.scale = {p.width, p.height * (1.0f + std::min(1.0f, std::abs(p.velocity.y) * 0.12f)), p.width};
            if (bowWhitewater)
            {
                const float speed = std::hypot(horizontalSpeed, p.velocity.y);
                if (p.kind == ShipSprayKind::Droplet)
                {
                    // Drops retain their authored size distribution and a
                    // compact body; only ligaments remain long water ropes.
                    const float roundness = 0.90f + std::sin(p.phase * 1.41f) * 0.10f;
                    object.scale = {p.width * roundness,
                        p.width * (1.18f + std::min(speed * 0.045f, 0.62f)), p.width / roundness};
                }
                else
                {
                    const float thinning = SmoothStep01(life / 0.72f);
                    object.scale.x *= 1.0f - thinning * 0.32f;
                    object.scale.y *= 1.0f - thinning * 0.42f;
                    object.scale.z *= 1.0f - thinning * 0.32f;
                    object.softParticleLodFade *= 1.0f - thinning * 0.25f;
                }
            }
            if (p.landed) object.softParticleLodFade *= landedFade;
        }
        else
        {
            // Billboard small fragments, retaining a world-space trajectory.
            const XMFLOAT3 view{rebuildRenderEye.x - p.position.x,
                rebuildRenderEye.y - p.position.y, rebuildRenderEye.z - p.position.z};
            object.rotation.y = std::atan2(view.x, view.z);
            object.rotation.x = -std::atan2(view.y, std::max(0.001f, std::hypot(view.x, view.z)));
            if (p.kind == ShipSprayKind::Droplet || p.kind == ShipSprayKind::Stream)
            {
                object.scale.x = p.width;
                object.scale.y = p.height * (1.0f + std::min(1.0f, std::abs(p.velocity.y) * 0.12f));
            }
            else
            {
                const float surfaceBlend = p.surfaceMist ? SmoothStep01(p.mistSurfaceBlend) : 0.0f;
                object.scale.x *= 1.0f + life * (shipMist ? 1.70f - surfaceBlend * 1.35f : 0.70f);
                object.scale.y *= 1.0f + life * (shipMist ? 1.10f : 0.40f);
                const float surfaceHeight = std::min(p.height, 0.32f) *
                    (0.28f + grow * 0.72f) * (1.0f + life * 0.20f);
                object.scale.y += (surfaceHeight - object.scale.y) * surfaceBlend;
                object.softParticleLodFade *= shipMist
                    ? SmoothStep01(p.age / 0.10f) * p.mistOpacity * 0.80f *
                        std::clamp(g_game.debugShipBowMistOpacity, 0.0f, 2.0f) : 0.35f;
                const float windSpread = windContext.strength*SmoothStep01(life/0.55f)*
                    ShipSplash::HullWindExposure(p.position,windContext);
                if (windSpread > 0.0f)
                {
                    // Stretch mist within the camera-facing plane along the
                    // projected wind. A head-on wind does not force a sideways streak.
                    const auto wind = Normalize2D(g_game.windDirection,{0,1});
                    const XMMATRIX facing = XMMatrixRotationRollPitchYaw(object.rotation.x,object.rotation.y,0);
                    XMFLOAT3 projected;
                    XMStoreFloat3(&projected,XMVector3TransformNormal(XMVectorSet(wind.x,0,wind.y,0),
                        XMMatrixTranspose(facing)));
                    const float projectionLength = std::hypot(projected.x,projected.y);
                    const float stretch = 1.0f+windSpread*projectionLength*0.65f;
                    if (projectionLength > 0.001f)
                    {
                        float angle = std::atan2(projected.y,projected.x);
                        if (angle > kPi*0.5f) angle -= kPi;
                        if (angle < -kPi*0.5f) angle += kPi;
                        object.rotation.z = angle*SmoothStep01(windSpread/0.35f)*projectionLength*(1.0f-surfaceBlend);
                    }
                    object.scale.x *= stretch;
                    object.scale.y /= std::sqrt(stretch);
                    object.softParticleLodFade /= std::sqrt(stretch);
                }
            }
        }
        append(object,selectedKind,Group::RebuiltParticle,ordinal,0);
    }
    return true;
}

template<class Append>
inline void EmitOriginalRebuiltShipSplashContactObjectsCpu(bool rebuiltEmitted,Append&& append)
{
    if(!rebuiltEmitted || !g_game.debugShipSplashContacts)return;
    size_t ordinal=0;
    for(const auto& contact:g_game.shipSplash.contacts) {
        const auto placement=PirateRender::RebuiltShipSplashContactPlacementCpu(contact.position,contact.armed);
        Object marker;marker.mesh=g_hitEffectMesh;
        marker.position=placement.position;marker.scale=placement.scale;
        append(marker,ordinal++,contact.armed);
    }
}

inline void AddRebuiltShipSplashObjects()
{
    ShipDeckWater::AddObjects();
    SceneRebuildObservation::DetailScope observer(SceneRebuildObservation::DetailStage::WaterSplash);
    if(!EmitOriginalRebuiltShipSplashObjectsCpu(g_renderCameraPosition,
        [](const Object& object,auto,auto,size_t,size_t){if(SceneRebuildObservation::active)++SceneRebuildObservation::current.waterSplashObjects;g_dynamicObjects.push_back(object);},
        [](auto,size_t){}))return;
    EmitOriginalRebuiltShipSplashContactObjectsCpu(true,
        [](const Object& marker,size_t,bool){if(SceneRebuildObservation::active)++SceneRebuildObservation::current.waterSplashContacts;g_dynamicObjects.push_back(marker);});
}

inline std::shared_ptr<const PirateRender::SurfaceWaterFrameCpu> CaptureOriginalSurfaceWaterFrameCpu(
    const XMFLOAT3& rebuildRenderEye,std::uint64_t renderOwnerSerial)
{
    using namespace PirateRender;
    if(g_renderer.device || g_renderer.context || !renderOwnerSerial || g_game.scene!=SceneKind::WorldMap)
        throw std::runtime_error("Surface water has no exclusive actual WorldMap Render owner.");
    auto frame=std::make_shared<SurfaceWaterFrameCpu>();
    frame->worldSeed=g_game.worldSeed;frame->characterSceneEpoch=g_polygonCharacterSceneEpoch;
    frame->renderOwnerSerial=renderOwnerSerial;frame->simulationTimeSeconds=g_game.timeSeconds;
    frame->gameClockSeconds=GameClockSeconds();frame->rebuildRenderEye=rebuildRenderEye;
    frame->deckEnabled=ShipDeckWater::state.initialized && g_game.debugShipSprayEnabled;
    frame->rebuiltEnabled=g_game.debugRebuiltShipSplashEnabled && g_game.debugShipSprayEnabled && ShipSplash::Supported();
    frame->debugContactsEnabled=g_game.debugShipSplashContacts;
    frame->sourceContactCount=g_game.shipSplash.contacts.size();
    const auto counts=[]() {
        return std::array<size_t,kSurfaceWaterGroupCountCpu>{ShipDeckWater::state.returnRipples.size(),
            ShipDeckWater::state.runoff.size(),ShipDeckWater::state.drips.size(),ShipDeckWater::state.flights.size(),
            g_game.shipWaterInteraction.valid ? 2u : 0u,g_game.shipSprayParticles.size(),SwimmerWater::state.drops.size()};
    };
    frame->sourceCounts=counts();frame->visitSignature=14695981039346656037ull;
    std::shared_ptr<const SceneHumanPartGeometryCpu> currentRipple;
    size_t rippleMeshIndex=0,dynamicBytes=0;
    const auto visit=[&](SurfaceWaterGroupCpu group,size_t ordinal) {
        const auto index=static_cast<size_t>(group);
        if(index>=kSurfaceWaterGroupCountCpu || ordinal!=frame->visitCounts[index] || ordinal>=frame->sourceCounts[index])
            throw std::runtime_error("Surface water did not visit its live source in original order.");
        ++frame->visitCounts[index];
        SceneHumanHashBytesCpu(frame->visitSignature,&group,sizeof(group));
        SceneHumanHashBytesCpu(frame->visitSignature,&ordinal,sizeof(ordinal));
    };
    const auto append=[&](const Object& object,SurfaceWaterMeshCpu kind,SurfaceWaterGroupCpu group,size_t ordinal,size_t layerOrdinal) {
        if(frame->objects.size()>=(kSurfaceWaterFrameBytesCpu-dynamicBytes)/sizeof(SurfaceWaterOriginalCpu))
            throw std::runtime_error("Surface water exceeds its bounded complete CPU payload.");
        if(!object.softWaterParticle || object.waterSpray || object.alphaBlended || object.additiveBlended ||
            object.stylizedEffectKind>0.5f)
            throw std::runtime_error("Surface water capture received a non-original Object route.");
        SurfaceWaterOriginalCpu original;
        original.originalObject79q=CaptureOriginalObjectMaterializationCpu41(object);
        original.kind=kind;original.group=group;original.sourceOrdinal=ordinal;original.layerOrdinal=layerOrdinal;
        original.placement={object.position,object.rotation,object.scale};
        original.useWorldOverride=object.useWorldOverride;
        if(object.useWorldOverride)original.worldOverride=object.worldOverride;
        original.age=object.softParticleAge;original.kindParameter=object.softParticleKind;
        original.strength=object.softParticleStrength;original.layer=object.softParticleLayer;original.lodFade=object.softParticleLodFade;
        original.meshObjectInputs=CaptureOriginalWaterMeshObjectInputsCpu(object);
        if(kind<=SurfaceWaterMeshCpu::Impact2)original.geometry=ResolveWorldShipBowWaterGeometryCpu(static_cast<size_t>(kind))->mesh;
        else if(kind==SurfaceWaterMeshCpu::ImpactStream)original.geometry=ResolveSurfaceWaterImpactStreamGeometryCpu();
        else if(kind==SurfaceWaterMeshCpu::Mist)original.geometry=ResolveLegacyShipWaterGeometryCpu(LegacyShipWaterMeshCpu::Mist);
        else if(kind==SurfaceWaterMeshCpu::ReturnRipple)original.geometry=currentRipple;
        if(!original.geometry)throw std::runtime_error("Surface water was emitted without its actual CPU geometry.");
        frame->objects.push_back(std::move(original));
    };
    ShipDeckWater::EmitOriginalObjectsCpu(append,[&](size_t index,const CpuMesh& mesh) {
        if(index!=rippleMeshIndex++)throw std::runtime_error("Deck ripple buffer order changed.");
        const auto bytes=mesh.vertices.size()*sizeof(MeshVertex)+mesh.indices.size()*sizeof(std::uint16_t);
        const auto objectBytes=frame->objects.size()*sizeof(SurfaceWaterOriginalCpu);
        if(objectBytes>kSurfaceWaterFrameBytesCpu-dynamicBytes || bytes>kSurfaceWaterFrameBytesCpu-dynamicBytes-objectBytes)
            throw std::runtime_error("Deck ripples exceed the bounded full-frame geometry payload.");
        dynamicBytes+=bytes;
        // CreateDynamicRenderMesh/Map use the raw mesh; only the Object's sphere
        // is overridden to .6m. Preserve the original +/-4 Y bounds as well.
        auto bounds=DynamicRibbonOriginalLocalBoundsCpu();bounds.radius=0.6f;
        currentRipple=CaptureSceneHumanPartGeometryCpu(PreparedRenderMeshCpu<CpuMesh>{mesh,bounds,false});
        return RenderMesh{};
    },visit);
    const bool rebuiltEmitted=EmitOriginalRebuiltShipSplashObjectsCpu(rebuildRenderEye,append,visit);
    if(rebuiltEmitted!=frame->rebuiltEnabled || counts()!=frame->sourceCounts)
        throw std::runtime_error("Surface water producer state changed during original capture.");
    EmitOriginalRebuiltShipSplashContactObjectsCpu(rebuiltEmitted,[&](const Object& marker,size_t ordinal,bool armed) {
        const auto objectBytes=frame->objects.size()*sizeof(SurfaceWaterOriginalCpu);
        if(ordinal!=frame->contacts.size() || ordinal>=frame->sourceContactCount ||
            dynamicBytes>kSurfaceWaterFrameBytesCpu-objectBytes ||
            sizeof(SurfaceWaterContactOriginalCpu)>kSurfaceWaterFrameBytesCpu-objectBytes-dynamicBytes ||
            marker.useWorldOverride || marker.collisionOnly || marker.firstPersonViewmodel ||
            marker.directionalShadowDisabled || marker.waterSpray || marker.softWaterParticle ||
            marker.alphaBlended || marker.additiveBlended || marker.stylizedEffectKind>0.5f)
            throw std::runtime_error("Rebuilt contact capture lost its full original Object route/payload.");
        SurfaceWaterContactOriginalCpu contact;
        contact.originalObject79q=CaptureOriginalObjectMaterializationCpu41(marker);
        contact.sourceOrdinal=ordinal;contact.armed=armed;
        contact.placement={marker.position,marker.rotation,marker.scale};
        contact.geometry=ResolveFootActorCueGeometryCpu(WorldFootActorCueKindCpu::HitSpark)->mesh;
        frame->contacts.push_back(std::move(contact));dynamicBytes+=sizeof(SurfaceWaterContactOriginalCpu);
    });
    SwimmerWater::EmitOriginalObjectsCpu(append,visit);
    if(counts()!=frame->sourceCounts || g_game.debugShipSplashContacts!=frame->debugContactsEnabled ||
        g_game.shipSplash.contacts.size()!=frame->sourceContactCount)
        throw std::runtime_error("Surface water live vectors/contact gate changed during original capture.");
    frame->captured=true;
    if(!SurfaceWaterFrameSignatureCpu(*frame))throw std::runtime_error("Surface water frame has no complete source signature.");
    return frame;
}

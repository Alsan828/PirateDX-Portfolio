#pragma once

#include "pirate_explosion_water_motion.h"
#include "pirate_explosion_whitewater_shader.h"
#include "rendering/water/pirate_ocean_interaction_v2_controls.h"
#include "rendering/water/pirate_splash_grains_shader.h"

// Included after the shared explosion orientation/random helpers.
template<class Append>
void EmitOriginalWaterExplosionObjectsCpu(const ExplosionEffect& explosion, float timeSeconds, Append&& append)
{
    (void)timeSeconds;
    using namespace ExplosionWaterMotion;
    using Kind = PirateRender::ExplosionWaterMeshCpu;
    const auto input = FromExplosion(explosion);
    // Use the event's birth surface as the ballistic datum. Following the
    // current wave here would move the rendered tip away from its released
    // simulated drop whenever the explosion wave changes the surface height.
    const XMFLOAT3 origin = explosion.position;
    const auto style = [&](Object& object, const Lane& lane, int index, float opacity)
    {
        object.softWaterParticle = true;
        object.effectAge = std::max(0.f,explosion.age-lane.launchAge);
        object.effectSeed = static_cast<float>(explosion.seed & 65535u) + index*.127f;
        object.softParticleAge = std::clamp((explosion.age - lane.launchAge) /
            (lane.detachAge - lane.launchAge + lane.retractDuration), 0.0f, 1.0f);
        object.softParticleKind = ExplosionWhitewater::kAppearanceTag + static_cast<float>((index % 8) * 4);
        // The white mixture strengthens at the same physical neck that
        // breaks into released water, rather than whitening the whole blast
        // according to a separate visual timer.
        object.softParticleStrength = 0.82f + Neck(lane, explosion.age) * 0.70f +
            (lane.column ? 0.04f : 0.0f);
        object.softParticleLayer = 1.0f;
        object.softParticleLodFade = opacity;
    };
    // Broad lower water walls feed the bending necks. Beam lanes overlap as
    // an open water ridge; other contacts keep their original radial recipe.
    // Each wall loses its membrane as its own physical neck thins.
    for (int index = 0; index < kCrownCount; ++index)
    {
        const auto lane = DescribeLane(input, index);
        const float neck = Neck(lane, explosion.age);
        const float opacity = Visibility(lane, explosion.age) * (1.0f - neck * 0.86f);
        if (opacity <= 0.002f) continue;
        const XMFLOAT3 shoulder = AttachedPoint(lane, explosion.age, 0.66f);
        const XMFLOAT3 span{shoulder.x - lane.root.x, shoulder.y, shoulder.z - lane.root.z};
        if (span.y <= 0.008f) continue;
        const float width = (lane.sheetWidth > 0.0f ? lane.sheetWidth :
            input.radius * (0.54f + Random(input.seed, index, 18) * 0.22f)) *
            (0.72f + Ease((explosion.age - lane.launchAge) / 0.16f) * 0.28f);
        const float depth = lane.sheetDepth > 0.0f ? lane.sheetDepth : input.radius * (0.07f + neck * 0.045f);
        const XMFLOAT3 root{origin.x + lane.root.x, origin.y - 0.025f, origin.z + lane.root.z};
        const XMMATRIX world(
            XMVectorSet(std::cos(lane.yaw) * width / 0.96f, 0, -std::sin(lane.yaw) * width / 0.96f, 0),
            XMVectorSet(span.x * 0.30f, span.y, span.z * 0.30f, 0),
            XMVectorSet(span.x * 0.90f + std::sin(lane.yaw) * depth, 0,
                span.z * 0.90f + std::cos(lane.yaw) * depth, 0),
            XMVectorSet(root.x, root.y, root.z, 1));
        const auto variant = (explosion.seed + static_cast<uint32_t>(index)) % g_shipImpactWaterMeshes.size();
        Object crown;
        crown.mesh = g_shipImpactWaterMeshes[variant];
        style(crown, lane, index, opacity);
        SetObjectWorldOverride(crown, world);
        append(crown, static_cast<Kind>(variant), static_cast<size_t>(index));
    }
    // Three independently oriented sections follow each curved material
    // strand. The crown rolls outward while the central core splits into
    // unequal rising columns, then their necks contract toward their wet root.
    for (int index = 0; index < kLaneCount; ++index)
    {
        const auto lane = DescribeLane(input, index);
        const float opacity = Visibility(lane, explosion.age);
        if (opacity <= 0.002f) continue;
        for (int segment = 0; segment < kSegmentsPerLane; ++segment)
        {
            // The exact final segment changes ownership at release. Keeping
            // it in this producer would draw a second copy over the drop.
            if (segment == kSegmentsPerLane - 1 &&
                (explosion.waterDetachedMask & (1u << index)) != 0) continue;
            const auto geometry = Segment(lane, explosion.age, segment);
            if (geometry.length <= 0.008f) continue;
            const XMVECTOR along = XMLoadFloat3(&geometry.direction);
            const XMVECTOR tangent = XMVectorSet(std::cos(lane.yaw), 0, -std::sin(lane.yaw), 0);
            // A fixed azimuth reference avoids the camera-facing flip at the
            // vertical apex and keeps every connected section in one plane.
            const XMVECTOR side = XMVector3Normalize(XMVector3Cross(along, tangent));
            const XMMATRIX basis(side, along, XMVector3Cross(side, along), XMVectorSet(0, 0, 0, 1));
            Object strand;
            strand.mesh = g_shipImpactStreamMesh;
            style(strand, lane, index, opacity);
            SetObjectWorldOverride(strand, XMMatrixScaling(geometry.width / 0.84f, geometry.length, geometry.width / 0.84f) * basis *
                XMMatrixTranslation(origin.x + geometry.begin.x, origin.y + geometry.begin.y, origin.z + geometry.begin.z));
            append(strand, Kind::ImpactStream,
                static_cast<size_t>(kCrownCount + index * kSegmentsPerLane + segment));
        }
    }
    // Persistent foam and propagating ripples are injected into the existing
    // water solver by simulation; no stationary decal rings outlive the blast.
}

void AddWaterExplosionObjects(const ExplosionEffect& explosion, float timeSeconds)
{
    const bool cannon=explosion.waterContact.kind==WaterImpactKind::CannonEntry;
    const bool coupled=explosion.localContactPlume && OceanInteractionV2Controls::enabled &&
        OceanInteractionV2Controls::contactFoamSpray && g_game.debugShipSprayEnabled;
    if(cannon || (coupled && explosion.waterContact.kind==WaterImpactKind::BodyEntry)){
        const float radius=std::max(.15f,explosion.radius);
        const float height=radius*(1.05f+.45f*std::clamp(explosion.pressure,0.f,1.8f));
        const float duration=.18f+2.25f*std::sqrt(2.f*height/9.81f);
        if(explosion.age>=0 && explosion.age<duration){
            Object plume;
            plume.mesh=g_shipImpactWaterMeshes[explosion.seed%g_shipImpactWaterMeshes.size()];
            plume.position=explosion.position;
            plume.rotation.y=explosion.yaw;
            plume.scale={radius*.96f,height,radius*1.12f};
            plume.softWaterParticle=true;
            plume.directionalShadowDisabled=true;
            plume.excludeFromWaterReflection=true;
            plume.effectSeed=float(explosion.seed&65535u);
            plume.effectAge=explosion.age;
            plume.softParticleAge=explosion.age/duration;
            plume.softParticleKind=cannon ? (coupled ? SplashGrains::LocalCannonPlume : SplashGrains::CannonPlume)
                                          : SplashGrains::LocalBodyPlume;
            plume.softParticleStrength=1.35f;
            plume.softParticleLodFade=1.f;
            g_dynamicObjects.push_back(std::move(plume));
        }
        return;
    }
    EmitOriginalWaterExplosionObjectsCpu(explosion,timeSeconds,
        [](const Object& object,auto,size_t){g_dynamicObjects.push_back(object);});
}

RenderMesh g_explosionDischargeMesh;
float StableFireSeed(const XMFLOAT3& position);
// Sustained incendiary fire and fire-hit tongues must use the same depth-aware
// density renderer as the blast. The old g_deckFireMesh is four literal boxes.
template<class Append,class VisitArea,class VisitHit>
void EmitOriginalResidualExplosionFireVolumesCpu(float timeSeconds,
    const Append& append,const VisitArea& visitArea,const VisitHit& visitHit)
{
    size_t ordinal=0;
    for (const BurningArea& area : g_game.burningAreas)
    {
        const size_t sourceOrdinal=ordinal++;visitArea(sourceOrdinal,area);
        if (area.age < 0.0f || area.duration <= 0.0f || area.age >= area.duration) continue;
        const float fade = 1.0f - SmoothStep01(Clamp01((area.age / area.duration - 0.62f) / 0.38f));
        const float appear = SmoothStep01(Clamp01(area.age / 0.16f));
        for (int i = 0; i < 7; ++i)
        {
            const float angle = i * 2.39996f;
            const float radial = area.radius * (0.12f + (i % 4) * 0.18f);
            const float flicker = 0.36f + std::sin(timeSeconds * (8.0f + i) + i) * 0.08f;
            FireVolume fire;
            fire.position = {area.position.x + std::sin(angle) * radial, area.position.y + 0.05f,
                area.position.z + std::cos(angle) * radial};
            fire.radius = (0.22f + flicker * 0.28f) * (0.65f + fade * 0.35f);
            fire.height = (0.58f + flicker) * (0.55f + fade * 0.45f);
            fire.intensity = appear * fade * (0.92f + 0.08f * std::sin(timeSeconds * 5.0f + i));
            fire.extinction = 4.0f;
            // The existing BurningArea fog owns the long smoke tail.
            fire.smokeIntensity = 0.0f;
            fire.desiredStepLength = 0.035f;
            fire.maxSteps = 40.0f;
            fire.wind = {g_game.windDirection.x * g_game.windStrength * 0.12f,
                g_game.windDirection.y * g_game.windStrength * 0.12f};
            fire.seed = StableFireSeed(area.position) + i * 7.13f;
            fire.explosionBurst = true;
            append(fire,0u,sourceOrdinal,static_cast<size_t>(i));
        }
    }
    ordinal=0;
    for (const HitEffect& effect : g_game.effects)
    {
        const size_t sourceOrdinal=ordinal++;visitHit(sourceOrdinal,effect);
        if (effect.style != HitEffectStyle::FireHit || effect.age < 0.0f ||
            effect.duration <= 0.0f || effect.age >= effect.duration) continue;
        const float t = effect.age / effect.duration;
        const float fade = 1.0f - SmoothStep01(t);
        const XMFLOAT3 right = ShipRight(effect.yaw), forward = ShipForward(effect.yaw);
        for (int i = 0; i < 5; ++i)
        {
            const float side = (i - 2.0f) * 0.095f;
            FireVolume fire;
            fire.position = {
                effect.position.x + right.x * side + forward.x * t * (0.05f + i * 0.025f),
                effect.position.y - 0.12f + t * (0.24f + (i % 3) * 0.055f),
                effect.position.z + right.z * side + forward.z * t * (0.05f + i * 0.025f)};
            fire.radius = effect.scale * (0.075f + (i % 2) * 0.015f) * (0.5f + fade * 0.5f);
            fire.height = effect.scale * (0.32f + t * 0.18f) * (0.5f + fade * 0.5f);
            fire.intensity = fade * 1.1f;
            fire.extinction = 3.4f;
            fire.desiredStepLength = 0.020f;
            fire.maxSteps = 36.0f;
            fire.wind = {forward.x * 0.10f, forward.z * 0.10f};
            fire.seed = StableFireSeed(effect.position) + i * 9.71f;
            fire.explosionBurst = true;
            append(fire,1u,sourceOrdinal,static_cast<size_t>(i));
        }
    }
}

void AppendResidualExplosionFireVolumes(std::vector<FireVolume>& volumes,float timeSeconds)
{
    EmitOriginalResidualExplosionFireVolumesCpu(timeSeconds,
        [&](const FireVolume& fire,auto,size_t,size_t){volumes.push_back(fire);},
        [](size_t,const BurningArea&){},[](size_t,const HitEffect&){});
}

template<class Append,class Visit>
void EmitOriginalExplosionBlastFireVolumesCpu(const Append& append,const Visit& visit)
{
    size_t ordinal=0;
    for (const ExplosionEffect& explosion : g_game.explosions)
    {
        const size_t sourceOrdinal=ordinal++;visit(sourceOrdinal,explosion);
        if (explosion.surface == ExplosionSurfaceKind::Water ||
            explosion.style == ExplosionStyle::Electrical ||
            explosion.heat <= 0.12f)
        {
            continue;
        }
        const ExplosionTiming timing = ExplosionTimingFor(explosion.style);
        if (explosion.age < timing.fireDelay || explosion.age >= timing.fireDelay + timing.fireDuration + 0.13f) continue;
        const int lobeCount = explosion.style == ExplosionStyle::Incendiary ? 6 :
            (explosion.style == ExplosionStyle::GroundImpact || explosion.style == ExplosionStyle::RockImpact ? 2 : 5);
        for (int i = 0; i < lobeCount; ++i)
        {
            const float delay = timing.fireDelay + ExplosionVisualRandom(explosion, i, 100u) * 0.10f;
            const float localAge = explosion.age - delay;
            const float lifetime = timing.fireDuration * (0.72f + ExplosionVisualRandom(explosion, i, 105u) * 0.28f);
            if (localAge <= 0.0f || localAge >= lifetime) continue;
            const float t = localAge / lifetime;
            const float grow = 1.0f - std::exp(-localAge / 0.045f);
            const float cool = 1.0f - SmoothStep01(Clamp01((t - 0.24f) / 0.76f));
            const float angle = ExplosionVisualRandom(explosion, i, 101u) * XM_2PI + localAge * (i % 2 == 0 ? 2.2f : -1.8f);
            const float offset = explosion.radius * (0.10f + ExplosionVisualRandom(explosion, i, 102u) * 0.32f) * grow;
            const float roll = std::sin(localAge * 9.0f + i * 1.7f);
            FireVolume fire;
            fire.position = {
                explosion.position.x + std::sin(angle) * offset + explosion.surfaceNormal.x * explosion.radius * 0.14f,
                explosion.position.y + 0.04f + explosion.surfaceNormal.y * explosion.radius * 0.12f + explosion.radius * (t * 0.34f + roll * grow * 0.045f),
                explosion.position.z + std::cos(angle) * offset + explosion.surfaceNormal.z * explosion.radius * 0.14f};
            const float lobeScale = 0.65f + ExplosionVisualRandom(explosion, i, 103u) * 0.45f;
            fire.radius = explosion.radius * (0.10f + grow * 0.30f) * lobeScale * (1.0f + roll * 0.08f);
            fire.height = fire.radius * (1.65f + t * 0.52f - roll * 0.18f);
            fire.intensity = explosion.heat * grow * cool * (explosion.style == ExplosionStyle::Incendiary ? 1.40f : 1.65f);
            fire.extinction = 3.4f + t * 1.3f;
            fire.explosionBurst = true;
            fire.smokeIntensity = explosion.smokeAmount * SmoothStep01(Clamp01((t - 0.15f) / 0.55f)) * cool;
            fire.desiredStepLength = 0.050f;
            fire.wind = {std::sin(angle) * 0.16f + g_game.windDirection.x * g_game.windStrength * 0.08f,
                std::cos(angle) * 0.16f + g_game.windDirection.y * g_game.windStrength * 0.08f};
            fire.seed = static_cast<float>(ExplosionVisualHash(explosion.seed, i, 104u) & 0xffffu) * (97.0f / 65535.0f);
            fire.maxSteps = 38.0f;
            append(fire,sourceOrdinal,static_cast<size_t>(i));
        }
    }
}

template<class Mesh,class Visit>
void BuildOriginalExplosionDischargeCpu(Mesh& arcs,const Visit& visit)
{
    constexpr size_t capacity = PirateRender::kExplosionDischargeRibbonCapacityCpu;
    size_t reverseOrdinal=0;
    // A dedicated batch prevents explosion arcs from stealing weapon arcs.
    for (auto it = g_game.explosions.rbegin(); it != g_game.explosions.rend(); ++it)
    {
        const ExplosionEffect& explosion = *it;
        visit(g_game.explosions.size()-1-reverseOrdinal++,explosion);
        if (explosion.style != ExplosionStyle::Electrical || explosion.age > 0.32f) continue;
        const bool water = explosion.surface == ExplosionSurfaceKind::Water;
        const XMFLOAT3 normal = explosion.surfaceNormal;
        const XMVECTOR n = XMLoadFloat3(&normal);
        const XMVECTOR side = XMVector3Normalize(XMVector3Cross(n,
            std::abs(normal.y) < 0.9f ? XMVectorSet(0, 1, 0, 0) : XMVectorSet(1, 0, 0, 0)));
        XMFLOAT3 tangent{}, bitangent{};
        XMStoreFloat3(&tangent, side);
        XMStoreFloat3(&bitangent, XMVector3Cross(n, side));
        float rootWater = 0.0f;
        bool rootWaterSampled = false;
        for (int channel = 0; channel < 8; ++channel)
        {
            const float delay = channel == 0 ? 0.0f : ExplosionVisualRandom(explosion, channel, 201u) * 0.032f;
            const float pulse = ExplosionDischargePulse(explosion.age - delay);
            if (pulse < 0.015f) continue;
            const float angle = ExplosionVisualRandom(explosion, channel, 202u) * XM_2PI;
            const float reach = explosion.radius * (0.38f + ExplosionVisualRandom(explosion, channel, 203u) * 0.95f);
            const XMFLOAT3 radial = Add3D(Scale3D(tangent, std::cos(angle)), Scale3D(bitangent, std::sin(angle)));
            XMFLOAT3 root = Add3D(explosion.position, Scale3D(normal, 0.16f));
            XMFLOAT3 tip = Add3D(root, Add3D(Scale3D(radial, reach),
                Scale3D(normal, channel < 2 ? explosion.radius * 0.65f : 0.08f)));
            if (water)
            {
                // All surviving channels start at the same point and time.
                if (!rootWaterSampled)
                {
                    rootWater = ShipPhysicsWaveHeightAt(root.x, root.z, g_game.timeSeconds);
                    rootWaterSampled = true;
                }
                root.y = rootWater + 0.14f;
                tip.y = ShipPhysicsWaveHeightAt(tip.x, tip.z, g_game.timeSeconds) +
                    (channel < 2 ? explosion.radius * 0.65f : 0.16f);
            }
            // Stable channels with tapered forks; only intensity restrikes.
            PirateRender::AppendWeaponArcCpu(arcs, g_game.camera.position, root, tip, ExplosionVisualHash(explosion.seed, channel, 204u),
                pulse * explosion.intensity, explosion.radius * 0.008f, capacity);
        }
    }
}

void AddExplosionDischargeObjects()
{
    CpuMesh arcs;
    BuildOriginalExplosionDischargeCpu(arcs,[](size_t,const ExplosionEffect&){});
    SubmitWeaponArcMesh(arcs,g_explosionDischargeMesh,PirateRender::kExplosionDischargeRibbonCapacityCpu,false);
}

inline std::shared_ptr<const PirateRender::ExplosionAtmosphereFrameCpu> CaptureOriginalExplosionAtmosphereFrameCpu(
    float rebuildTimeSeconds,std::uint64_t renderOwnerSerial)
{
    using namespace PirateRender;
    static_assert(static_cast<int>(HitEffectStyle::FireHit)==8 && static_cast<int>(FireVolumeShape::Plume)==0 &&
        static_cast<int>(ExplosionStyle::Electrical)==2 && static_cast<int>(ExplosionSurfaceKind::Water)==5 &&
        kExplosionDischargeRibbonCapacityCpu==8192,"Original explosion atmosphere input/capacity changed.");
    if(g_renderer.device || g_renderer.context || !renderOwnerSerial ||
        g_game.flow!=GameFlow::Playing || g_game.scene!=SceneKind::WorldMap)
        throw std::runtime_error("Explosion atmosphere has no exclusive actual WorldMap Render owner.");
    auto frame=std::make_shared<ExplosionAtmosphereFrameCpu>();
    frame->worldSeed=g_game.worldSeed;frame->characterSceneEpoch=g_polygonCharacterSceneEpoch;
    frame->renderOwnerSerial=renderOwnerSerial;frame->simulationTimeSeconds=g_game.timeSeconds;
    frame->rebuildTimeSeconds=rebuildTimeSeconds;frame->gameClockSeconds=GameClockSeconds();
    frame->gameplayEye=g_game.camera.position;frame->windDirection=g_game.windDirection;frame->windStrength=g_game.windStrength;
    const auto counts=[](){return std::array<size_t,3>{g_game.burningAreas.size(),g_game.effects.size(),g_game.explosions.size()};};
    frame->fireSourceCounts=counts();
    size_t remaining=kExplosionAtmosphereFrameBytesCpu/sizeof(ExplosionFireVisitCpu),total=0;
    for(const auto count:frame->fireSourceCounts) {
        if(count>remaining)throw std::runtime_error("Explosion atmosphere complete visits exceed payload; no truncation.");
        remaining-=count;total+=count;
    }
    if(frame->fireSourceCounts[2]>kExplosionAtmosphereFrameBytesCpu/sizeof(ExplosionDischargeVisitCpu))
        throw std::runtime_error("Explosion discharge complete visits exceed payload; no truncation.");
    frame->fireVisits.reserve(total);frame->dischargeVisits.reserve(frame->fireSourceCounts[2]);
    const auto append=[&](const FireVolume& fire,size_t group,size_t ordinal,size_t lobe) {
        const size_t offset=group==0 ? 0 : (group==1 ? frame->fireSourceCounts[0] : frame->fireSourceCounts[0]+frame->fireSourceCounts[1]);
        if(group>=3 || frame->fireVisits.size()!=offset+ordinal+1 ||
            frame->fireVolumes.size()>=kExplosionAtmosphereFrameBytesCpu/sizeof(ExplosionFireOriginalCpu))
            throw std::runtime_error("Explosion fire lost complete original visit/order/payload.");
        auto& visit=frame->fireVisits.back();
        frame->fireVolumes.push_back({frame->fireVisits.size()-1,lobe,CaptureExplosionFireVolumeCpu(fire)});++visit.volumeCount;
    };
    EmitOriginalResidualExplosionFireVolumesCpu(rebuildTimeSeconds,append,
        [&](size_t ordinal,const BurningArea& area) {
            if(frame->fireVisits.size()!=ordinal)throw std::runtime_error("Explosion burning traversal changed.");
            ExplosionFireVisitCpu visit;visit.sourceOrdinal=ordinal;visit.firstVolume=frame->fireVolumes.size();
            visit.input=BurningAreaFireInputCpu{area.position,area.age,area.duration,area.radius};
            frame->fireVisits.push_back(std::move(visit));
        },[&](size_t ordinal,const HitEffect& effect) {
            if(frame->fireVisits.size()!=frame->fireSourceCounts[0]+ordinal)throw std::runtime_error("Explosion FireHit traversal changed.");
            ExplosionFireVisitCpu visit;visit.sourceOrdinal=ordinal;visit.firstVolume=frame->fireVolumes.size();
            visit.input=FireHitVolumeInputCpu{effect.position,effect.age,effect.duration,effect.scale,effect.yaw,static_cast<int>(effect.style)};
            frame->fireVisits.push_back(std::move(visit));
        });
    EmitOriginalExplosionBlastFireVolumesCpu(
        [&](const FireVolume& fire,size_t ordinal,size_t lobe){append(fire,2,ordinal,lobe);},
        [&](size_t ordinal,const ExplosionEffect& explosion) {
            if(frame->fireVisits.size()!=frame->fireSourceCounts[0]+frame->fireSourceCounts[1]+ordinal)
                throw std::runtime_error("Explosion blast traversal changed.");
            ExplosionFireVisitCpu visit;visit.sourceOrdinal=ordinal;visit.firstVolume=frame->fireVolumes.size();
            visit.input=ExplosionAtmosphereInputFromLiveCpu(explosion);frame->fireVisits.push_back(std::move(visit));
        });
    BuildOriginalExplosionDischargeCpu(frame->discharge,[&](size_t ordinal,const ExplosionEffect& explosion) {
        if(ordinal>=frame->fireSourceCounts[2] || frame->dischargeVisits.size()!=frame->fireSourceCounts[2]-1-ordinal)
            throw std::runtime_error("Explosion discharge lost complete original reverse traversal.");
        frame->dischargeVisits.push_back({ordinal,ExplosionAtmosphereInputFromLiveCpu(explosion)});
    });
    // SubmitWeaponArcMesh emits exactly one fresh Object for a nonempty batch.
    // Share its complete assignment body; an empty producer remains no Object.
    if(!frame->discharge.vertices.empty())frame->dischargeObject79r=CaptureOriginalWeaponArcObjectCpu79r(false);
    if(counts()!=frame->fireSourceCounts || std::memcmp(&frame->gameplayEye,&g_game.camera.position,sizeof(frame->gameplayEye)) ||
        std::memcmp(&frame->windDirection,&g_game.windDirection,sizeof(frame->windDirection)) || frame->windStrength!=g_game.windStrength)
        throw std::runtime_error("Explosion atmosphere actual source/eye/wind changed during capture.");
    frame->captured=true;ExplosionAtmosphereFrameSignatureCpu(*frame);return frame;
}

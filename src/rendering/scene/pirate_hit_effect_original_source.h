#pragma once

// Original five recipes, mechanically extracted; no backend resources here.
template<class Emit>
bool EmitOriginalRangedEffectObjectsCpu(const HitEffect& effect, float timeSeconds, const Emit& emit)
{
    if (effect.style != HitEffectStyle::RangedMuzzle &&
        effect.style != HitEffectStyle::RangedImpact &&
        effect.style != HitEffectStyle::RangedSmoke)
    {
        return false;
    }

    const float t = Clamp01(effect.age / std::max(effect.duration, 0.001f));
    const XMFLOAT3 forward = ShipForward(effect.yaw);
    if (effect.style == HitEffectStyle::RangedMuzzle)
    {
        PirateRender::WorldHitEffectPlacementCpu core;
        core.mesh = PirateRender::WorldHitEffectMeshCpu::ParryFlash;
        core.position = effect.position;
        core.rotation = {0.0f, CharacterRenderYaw(effect.yaw), t * 0.22f};
        const float flash = effect.scale * (1.0f - SmoothStep01(t));
        core.scale = {flash * 0.34f, flash * 0.34f, flash * 0.56f};
        core.alphaBlended = true;
        emit(core);

        PirateRender::WorldHitEffectPlacementCpu flame;
        flame.mesh = PirateRender::WorldHitEffectMeshCpu::MeleeSlash;
        flame.position = {
            effect.position.x + forward.x * effect.scale * (0.10f + t * 0.12f),
            effect.position.y,
            effect.position.z + forward.z * effect.scale * (0.10f + t * 0.12f)};
        flame.rotation = {0.0f, CharacterRenderYaw(effect.yaw), XM_PIDIV2};
        flame.scale = {flash * 0.30f, flash * 0.18f, flash * 0.62f};
        flame.alphaBlended = true;
        emit(flame);
    }
    else if (effect.style == HitEffectStyle::RangedImpact)
    {
        PirateRender::WorldHitEffectPlacementCpu spark;
        spark.mesh = PirateRender::WorldHitEffectMeshCpu::CombatImpactCore;
        spark.position = effect.position;
        spark.rotation = {timeSeconds * 3.0f, CharacterRenderYaw(effect.yaw), timeSeconds * 6.0f};
        const float burst = effect.scale * (0.30f + t * 0.55f) * (1.0f - SmoothStep01(t));
        spark.scale = {burst, burst * 0.72f, burst};
        spark.alphaBlended = true;
        emit(spark);

        for (int i = 0; i < 5; ++i)
        {
            const float angle = effect.yaw + (static_cast<float>(i) - 2.0f) * 0.46f;
            PirateRender::WorldHitEffectPlacementCpu shard;
            shard.mesh = PirateRender::WorldHitEffectMeshCpu::CombatImpactShard;
            shard.position = effect.position;
            shard.position.x += std::sin(angle) * effect.scale * t * (0.18f + 0.055f * static_cast<float>(i));
            shard.position.y += (0.04f + 0.035f * static_cast<float>(i % 3)) * std::sin(t * kPi);
            shard.position.z += std::cos(angle) * effect.scale * t * (0.18f + 0.055f * static_cast<float>(i));
            shard.rotation = {0.0f, CharacterRenderYaw(angle), (static_cast<float>(i) - 2.0f) * 0.16f};
            const float shardSize = effect.scale * (1.0f - SmoothStep01(t)) * (0.20f + 0.035f * static_cast<float>(i % 2));
            shard.scale = {shardSize, shardSize, shardSize};
            shard.alphaBlended = true;
            emit(shard);
        }

        PirateRender::WorldHitEffectPlacementCpu ring;
        ring.mesh = PirateRender::WorldHitEffectMeshCpu::ParryRing;
        ring.position = effect.position;
        ring.rotation = {0.0f, CharacterRenderYaw(effect.yaw), 0.0f};
        const float ringSize = effect.scale * (0.18f + t * 0.82f) * (1.0f - t);
        ring.scale = {ringSize, ringSize, ringSize};
        ring.alphaBlended = true;
        emit(ring);
    }
    else
    {
        PirateRender::WorldHitEffectPlacementCpu smoke;
        smoke.mesh = PirateRender::WorldHitEffectMeshCpu::CombatSmokePuff;
        smoke.position = {effect.position.x, effect.position.y + t * effect.scale * 0.22f, effect.position.z};
        smoke.rotation = {timeSeconds * 0.25f, effect.yaw + t * 0.35f, timeSeconds * 0.18f};
        const float puff = effect.scale * (0.22f + t * 0.52f) * (1.0f - SmoothStep01(t));
        smoke.scale = {puff, puff * 0.72f, puff};
        smoke.alphaBlended = true;
        emit(smoke);
    }
    return true;
}

template<class Emit>
bool EmitOriginalElementalHitEffectObjectsCpu(const HitEffect& effect, float timeSeconds, const Emit& emit)
{
    // Dedicated batched discharge pass owns lightning hits and their envelope.
    if (effect.style == HitEffectStyle::LightningHit) return true;
    if (effect.style != HitEffectStyle::FireHit && effect.style != HitEffectStyle::LightningHit)
    {
        return false;
    }

    const float t = Clamp01(effect.age / std::max(effect.duration, 0.001f));
    const float fade = 1.0f - SmoothStep01(t);

    PirateRender::WorldHitEffectPlacementCpu core;
    core.mesh = PirateRender::WorldHitEffectMeshCpu::ParryFlash;
    core.position = effect.position;
    core.rotation = {0.0f, CharacterRenderYaw(effect.yaw), timeSeconds * 1.8f};
    const float coreSize = effect.scale * fade *
        (effect.style == HitEffectStyle::FireHit ? 0.34f : 0.42f);
    core.scale = {coreSize, coreSize, coreSize};
    core.alphaBlended = true;
    core.additiveBlended = true;
    core.renderAfterWeather = true;
    core.excludeFromWaterReflection = true;
    emit(core);

    PirateRender::WorldHitEffectPlacementCpu ring;
    ring.mesh = PirateRender::WorldHitEffectMeshCpu::ParryRing;
    ring.position = effect.position;
    ring.rotation = {0.0f, CharacterRenderYaw(effect.yaw),
        effect.style == HitEffectStyle::FireHit ? -0.24f : 0.34f};
    const float ringSize = effect.scale *
        (effect.style == HitEffectStyle::FireHit ? (0.16f + t * 0.78f) : (0.12f + t * 1.02f)) *
        (1.0f - t);
    ring.scale = {ringSize, ringSize, ringSize};
    ring.alphaBlended = true;
    ring.additiveBlended = true;
    ring.renderAfterWeather = true;
    ring.excludeFromWaterReflection = true;
    emit(ring);

    // Fire-hit tongues use the volume pass; keep only the short flash/ring here.
    return true;
}

template<class Emit>
bool EmitOriginalGeneralCombatEffectObjectsCpu(const HitEffect& effect, float timeSeconds, const Emit& emit)
{
    if (effect.shipLocal ||
        (effect.style != HitEffectStyle::Impact &&
         effect.style != HitEffectStyle::Guard &&
         effect.style != HitEffectStyle::Parry))
    {
        return false;
    }

    const float t = Clamp01(effect.age / std::max(effect.duration, 0.001f));
    const float fade = 1.0f - SmoothStep01(t);
    if (effect.style == HitEffectStyle::Guard)
    {
        PirateRender::WorldHitEffectPlacementCpu arc;
        arc.mesh = PirateRender::WorldHitEffectMeshCpu::CombatGuardArc;
        arc.position = effect.position;
        arc.rotation = {0.0f, CharacterRenderYaw(g_game.camera.yaw), -0.12f + t * 0.24f};
        const float size = effect.scale * (0.72f + t * 0.42f) * fade;
        arc.scale = {size, size, size};
        arc.alphaBlended = true;
        emit(arc);

        for (int i = 0; i < 3; ++i)
        {
            PirateRender::WorldHitEffectPlacementCpu shard = arc;
            shard.mesh = PirateRender::WorldHitEffectMeshCpu::CombatImpactShard;
            const float side = static_cast<float>(i) - 1.0f;
            shard.position.x += side * t * 0.18f;
            shard.position.y += 0.04f + std::sin(t * kPi) * (0.08f + std::abs(side) * 0.04f);
            shard.rotation.z = side * 0.54f;
            shard.scale = {size * 0.28f, size * 0.28f, size * 0.28f};
            emit(shard);
        }
        return true;
    }

    PirateRender::WorldHitEffectPlacementCpu core;
    core.mesh = effect.style == HitEffectStyle::Parry ? PirateRender::WorldHitEffectMeshCpu::ParryFlash : PirateRender::WorldHitEffectMeshCpu::CombatImpactCore;
    core.position = effect.position;
    core.rotation = {0.0f, CharacterRenderYaw(g_game.camera.yaw), timeSeconds * 0.65f};
    const float coreSize = effect.scale * (0.52f + t * 0.42f) * fade;
    core.scale = {coreSize, coreSize, coreSize};
    core.alphaBlended = true;
    emit(core);

    PirateRender::WorldHitEffectPlacementCpu ring;
    ring.mesh = PirateRender::WorldHitEffectMeshCpu::ParryRing;
    ring.position = effect.position;
    ring.rotation = {0.0f, CharacterRenderYaw(g_game.camera.yaw), -timeSeconds * 0.28f};
    const float ringSize = effect.scale * (0.24f + t * (effect.style == HitEffectStyle::Parry ? 1.42f : 0.92f)) * (1.0f - t);
    ring.scale = {ringSize, ringSize, ringSize};
    ring.alphaBlended = true;
    emit(ring);

    if (effect.style == HitEffectStyle::Impact)
    {
        for (int i = 0; i < 4; ++i)
        {
            const float angle = effect.yaw + static_cast<float>(i) * XM_PIDIV2 + 0.38f;
            PirateRender::WorldHitEffectPlacementCpu shard;
            shard.mesh = PirateRender::WorldHitEffectMeshCpu::CombatImpactShard;
            shard.position = {
                effect.position.x + std::sin(angle) * effect.scale * t * 0.24f,
                effect.position.y + std::sin(t * kPi) * (0.08f + 0.025f * static_cast<float>(i)),
                effect.position.z + std::cos(angle) * effect.scale * t * 0.24f};
            shard.rotation = {0.0f, CharacterRenderYaw(angle), 0.0f};
            const float size = effect.scale * fade * 0.22f;
            shard.scale = {size, size, size};
            shard.alphaBlended = true;
            emit(shard);
        }
    }
    return true;
}

template<class Emit>
bool EmitOriginalCombatHitEffectObjectsCpu(const HitEffect& effect, float timeSeconds, const Emit& emit)
{
    if (effect.style != HitEffectStyle::FleshHit && effect.style != HitEffectStyle::HeavyHit)
    {
        return false;
    }
    const float t = Clamp01(effect.age / std::max(effect.duration, 0.001f));
    const float fade = 1.0f - SmoothStep01(t);
    const XMFLOAT3 forward = ShipForward(effect.yaw);
    const XMFLOAT3 right = ShipRight(effect.yaw);

    PirateRender::WorldHitEffectPlacementCpu cut;
    cut.mesh = effect.style == HitEffectStyle::HeavyHit ? PirateRender::WorldHitEffectMeshCpu::FirstPersonHeavyTrail : PirateRender::WorldHitEffectMeshCpu::MeleeSlash;
    cut.position = effect.position;
    cut.position.x += forward.x * t * 0.10f;
    cut.position.z += forward.z * t * 0.10f;
    cut.rotation = {0.0f, CharacterRenderYaw(effect.yaw + XM_PIDIV2), effect.style == HitEffectStyle::HeavyHit ? -0.22f : 0.18f};
    const float cutScale = effect.scale * fade * (effect.style == HitEffectStyle::HeavyHit ? 0.66f : 0.48f);
    cut.scale = {cutScale * 1.35f, cutScale * 0.34f, cutScale};
    cut.alphaBlended = true;
    emit(cut);

    PirateRender::WorldHitEffectPlacementCpu core;
    core.mesh = PirateRender::WorldHitEffectMeshCpu::CombatImpactCore;
    core.position = effect.position;
    core.rotation = {0.0f, CharacterRenderYaw(effect.yaw), timeSeconds * 0.52f};
    const float coreScale = effect.scale * fade * (effect.style == HitEffectStyle::HeavyHit ? 0.46f : 0.32f);
    core.scale = {coreScale, coreScale, coreScale};
    core.alphaBlended = true;
    emit(core);

    const int shardCount = effect.style == HitEffectStyle::HeavyHit ? 6 : 4;
    for (int i = 0; i < shardCount; ++i)
    {
        const float side = (static_cast<float>(i) - static_cast<float>(shardCount - 1) * 0.5f) / std::max(1.0f, static_cast<float>(shardCount - 1));
        PirateRender::WorldHitEffectPlacementCpu shard;
        shard.mesh = PirateRender::WorldHitEffectMeshCpu::CombatImpactShard;
        shard.position = {
            effect.position.x + right.x * side * (0.10f + t * 0.30f) + forward.x * t * 0.12f,
            effect.position.y + 0.02f + std::sin(t * kPi) * (0.10f + std::abs(side) * 0.12f),
            effect.position.z + right.z * side * (0.10f + t * 0.30f) + forward.z * t * 0.12f};
        shard.rotation = {timeSeconds * (4.0f + i), effect.yaw, side * 0.8f};
        const float shardScale = effect.scale * fade * (0.10f + std::abs(side) * 0.055f);
        shard.scale = {shardScale, shardScale * 0.42f, shardScale * 1.55f};
        shard.alphaBlended = true;
        emit(shard);
    }

    if (effect.style == HitEffectStyle::HeavyHit)
    {
        PirateRender::WorldHitEffectPlacementCpu ring;
        ring.mesh = PirateRender::WorldHitEffectMeshCpu::ParryRing;
        ring.position = effect.position;
        ring.rotation = {0.0f, CharacterRenderYaw(effect.yaw), timeSeconds * 0.18f};
        const float ringScale = effect.scale * (0.18f + t * 0.82f) * (1.0f - t);
        ring.scale = {ringScale, ringScale, ringScale};
        ring.alphaBlended = true;
        emit(ring);
    }
    return true;
}

template<class Emit>
bool EmitOriginalTrollImpactEffectObjectsCpu(const HitEffect& effect, float timeSeconds, const Emit& emit)
{
    if (effect.style != HitEffectStyle::TrollSlam &&
        effect.style != HitEffectStyle::TrollSweep &&
        effect.style != HitEffectStyle::TrollRoar)
    {
        return false;
    }

    const float t = Clamp01(effect.age / std::max(effect.duration, 0.001f));
    const float fade = 1.0f - SmoothMeleeProgress(Clamp01((t - 0.52f) / 0.48f));
    if (effect.style == HitEffectStyle::TrollSlam)
    {
        // GroundSlam already spawns the shared material impact/residue.
        // Do not overlay the retired orange radial-crack sheet a second time.
        PirateRender::WorldHitEffectPlacementCpu pressure;
        pressure.mesh = PirateRender::WorldHitEffectMeshCpu::TrollShockwave;
        pressure.position = {effect.position.x,effect.position.y+0.025f,effect.position.z};
        pressure.rotation = {0.0f, effect.yaw, 0.0f};
        const float pressureRadius = effect.scale * (0.24f + SmoothMeleeProgress(Clamp01(t / 0.46f)) * 1.18f);
        pressure.scale = {pressureRadius, 1.0f, pressureRadius};
        pressure.alphaBlended = true;
        emit(pressure);

        PirateRender::WorldHitEffectPlacementCpu dust;
        dust.mesh = PirateRender::WorldHitEffectMeshCpu::TrollDustRing;
        dust.position = {effect.position.x, effect.position.y + 0.035f, effect.position.z};
        dust.rotation = {0.0f, -effect.yaw * 0.35f + timeSeconds * 0.18f, 0.0f};
        const float dustRadius = effect.scale * (0.16f + SmoothMeleeProgress(Clamp01((t - 0.06f) / 0.68f)) * 1.38f);
        dust.scale = {dustRadius, 0.58f + t * 0.38f, dustRadius};
        dust.alphaBlended = true;
        emit(dust);

        for (int i = 0; i < 6; ++i)
        {
            const float angle = effect.yaw + static_cast<float>(i) * 1.0472f + 0.31f;
            const float flight = SmoothMeleeProgress(Clamp01(t / 0.72f));
            const float distance = effect.scale * (0.22f + static_cast<float>(i % 3) * 0.08f) * flight;
            PirateRender::WorldHitEffectPlacementCpu debris;
            debris.mesh = PirateRender::WorldHitEffectMeshCpu::TrollDebris;
            debris.position = {
                effect.position.x + std::sin(angle) * distance,
                effect.position.y + 0.06f + std::sin(Clamp01(t / 0.70f) * kPi) * (0.42f + static_cast<float>(i % 2) * 0.16f),
                effect.position.z + std::cos(angle) * distance};
            debris.rotation = {timeSeconds * (5.0f + static_cast<float>(i)), angle, timeSeconds * (3.0f + static_cast<float>(i) * 0.7f)};
            const float debrisScale = (0.48f + static_cast<float>(i % 3) * 0.12f) * fade;
            debris.scale = {debrisScale, debrisScale, debrisScale};
            emit(debris);
        }
    }
    else if (effect.style == HitEffectStyle::TrollSweep)
    {
        const XMFLOAT3 forward = ShipForward(effect.yaw);
        PirateRender::WorldHitEffectPlacementCpu sweep;
        sweep.mesh = PirateRender::WorldHitEffectMeshCpu::TrollSweepImpact;
        sweep.position = {
            effect.position.x + forward.x * effect.scale * 0.42f,
            effect.position.y + 0.08f,
            effect.position.z + forward.z * effect.scale * 0.42f};
        sweep.rotation = {0.0f, effect.yaw, 0.0f};
        const float travel = SmoothMeleeProgress(Clamp01(t / 0.56f));
        sweep.position.x += forward.x * effect.scale * travel * 0.22f;
        sweep.position.z += forward.z * effect.scale * travel * 0.22f;
        sweep.scale = {effect.scale * (0.72f + travel * 0.46f), 0.70f + t * 0.45f, effect.scale * (0.46f + travel * 0.26f)};
        sweep.alphaBlended = true;
        emit(sweep);
    }
    else
    {
        for (int layer = 0; layer < 2; ++layer)
        {
            const float delay = static_cast<float>(layer) * 0.18f;
            const float layerT = Clamp01((t - delay) / std::max(1.0f - delay, 0.001f));
            if (t < delay)
            {
                continue;
            }
            PirateRender::WorldHitEffectPlacementCpu ring;
            ring.mesh = PirateRender::WorldHitEffectMeshCpu::TrollShockwave;
            ring.position = {effect.position.x, effect.position.y + 0.16f + static_cast<float>(layer) * 0.16f, effect.position.z};
            ring.rotation = {0.0f, timeSeconds * (layer == 0 ? 0.24f : -0.18f), 0.0f};
            const float radius = effect.scale * (0.14f + SmoothMeleeProgress(layerT) * 1.05f);
            ring.scale = {radius, 1.0f + layerT * 0.24f, radius};
            ring.alphaBlended = true;
            emit(ring);
        }
    }
    return true;
}

void MaterializeWorldHitEffectOriginalCpu(const PirateRender::WorldHitEffectPlacementCpu& placement)
{
    using Kind=PirateRender::WorldHitEffectMeshCpu;
    Object object;
    switch(placement.mesh) {
    case Kind::MeleeSlash:object.mesh=g_meleeSlashMesh;break;
    case Kind::CombatImpactCore:object.mesh=g_combatImpactCoreMesh;break;
    case Kind::CombatImpactShard:object.mesh=g_combatImpactShardMesh;break;
    case Kind::CombatSmokePuff:object.mesh=g_combatSmokePuffMesh;break;
    case Kind::CombatGuardArc:object.mesh=g_combatGuardArcMesh;break;
    case Kind::ParryFlash:object.mesh=g_parryFlashMesh;break;
    case Kind::ParryRing:object.mesh=g_parryRingMesh;break;
    case Kind::TrollDustRing:object.mesh=g_trollDustRingMesh;break;
    case Kind::TrollSweepImpact:object.mesh=g_trollSweepImpactMesh;break;
    case Kind::TrollDebris:object.mesh=g_trollDebrisMesh;break;
    case Kind::TrollShockwave:object.mesh=g_trollShockwaveMesh;break;
    case Kind::FirstPersonHeavyTrail:object.mesh=g_firstPersonHeavyTrailMesh;break;
    default:throw std::runtime_error("World HitEffect has no actual DX11 mesh kind.");
    }
    object=PirateRender::MaterializeOriginalObjectCpu41(std::move(object),
        PirateRender::CaptureWorldHitEffectObjectCpu79p(placement));
    g_dynamicObjects.push_back(std::move(object));
}
bool AddRangedEffectObjects(const HitEffect& effect,float timeSeconds)
{
    return EmitOriginalRangedEffectObjectsCpu(effect,timeSeconds,MaterializeWorldHitEffectOriginalCpu);
}

template<class Emit>
PirateRender::WorldHitEffectRouteCpu EmitOriginalWorldHitEffectVisitCpu(
    const HitEffect& effect,float timeSeconds,const XMMATRIX& shipWorldMatrix,const Emit& emit)
{
    using Route=PirateRender::WorldHitEffectRouteCpu;
    using Kind=PirateRender::WorldHitEffectMeshCpu;
    if(EmitOriginalTrollImpactEffectObjectsCpu(effect,timeSeconds,emit))return Route::Troll;
    if(EmitOriginalRangedEffectObjectsCpu(effect,timeSeconds,emit))return Route::Ranged;
    if(EmitOriginalElementalHitEffectObjectsCpu(effect,timeSeconds,emit))return Route::Elemental;
    if(EmitOriginalCombatHitEffectObjectsCpu(effect,timeSeconds,emit))return Route::Combat;
    if(EmitOriginalGeneralCombatEffectObjectsCpu(effect,timeSeconds,emit))return Route::General;
    const float t = Clamp01(effect.age / std::max(effect.duration, 0.001f));
    PirateRender::WorldHitEffectPlacementCpu spark;
    spark.mesh = effect.style == HitEffectStyle::Parry ? Kind::ParryFlash : Kind::CombatImpactCore;
    spark.position = effect.position;
    spark.rotation = effect.style == HitEffectStyle::Parry
        ? XMFLOAT3{0.0f, CharacterRenderYaw(g_game.camera.yaw), t * 0.35f}
        : XMFLOAT3{timeSeconds * 4.0f, timeSeconds * 8.0f, 0.0f};
    const float size = effect.scale * (effect.style == HitEffectStyle::Parry
        ? (0.70f + t * 0.55f) * (1.0f - SmoothStep01(t))
        : (1.0f - t));
    ApplyEditorRouteMotionCpu(spark, EditorTarget::HitSpark, timeSeconds, effect.position.x * 0.41f + effect.position.z * 0.23f + effect.age * 2.0f + 1.17f);
    spark.scale = ApplyEditorScale({size, size, size}, EditorTarget::HitSpark);
    if(effect.shipLocal) {
        // Use the unchanged original helper, including its world-origin side
        // effect. No device, mesh or gameplay operation occurs in this adapter.
        Object adapter;adapter.position=spark.position;adapter.rotation=spark.rotation;adapter.scale=spark.scale;
        SetObjectWorldOverride(adapter,ShipVisualObjectWorldMatrix(adapter,shipWorldMatrix));
        spark.position=adapter.position;spark.worldOverride=adapter.worldOverride;
    }
    emit(spark);
    if(effect.style==HitEffectStyle::Parry) {
        auto ring = spark;
        ring.mesh = Kind::ParryRing;
        ring.rotation.z = -t * 0.52f;
        const float ringSize = effect.scale * (0.55f + t * 1.30f) * (1.0f - t);
        ring.scale = {ringSize, ringSize, ringSize};
        // Original ring copies the already-set override; do not recompute it.
        emit(ring);
    }
    return Route::Fallback;
}

inline auto CaptureOriginalWorldHitEffectFrameCpu(float timeSeconds,std::uint64_t renderOwnerSerial)
{
    using namespace PirateRender;
    static_assert(static_cast<int>(HitEffectStyle::Impact)==0 && static_cast<int>(HitEffectStyle::Guard)==1 &&
        static_cast<int>(HitEffectStyle::Parry)==2 && static_cast<int>(HitEffectStyle::RangedMuzzle)==3 &&
        static_cast<int>(HitEffectStyle::RangedImpact)==4 && static_cast<int>(HitEffectStyle::RangedSmoke)==5 &&
        static_cast<int>(HitEffectStyle::FleshHit)==6 && static_cast<int>(HitEffectStyle::HeavyHit)==7 &&
        static_cast<int>(HitEffectStyle::FireHit)==8 && static_cast<int>(HitEffectStyle::LightningHit)==9 &&
        static_cast<int>(HitEffectStyle::TrollSlam)==10 && static_cast<int>(HitEffectStyle::TrollSweep)==11 &&
        static_cast<int>(HitEffectStyle::TrollRoar)==12,"Original HitEffect style mapping changed.");
    if(g_renderer.device || g_renderer.context || !renderOwnerSerial ||
        g_game.flow!=GameFlow::Playing || g_game.scene!=SceneKind::WorldMap)
        throw std::runtime_error("World HitEffect has no exclusive actual WorldMap Render owner.");
    WorldHitEffectFrameCpu frame;
    frame.captured=true;frame.worldSeed=g_game.worldSeed;frame.characterSceneEpoch=g_polygonCharacterSceneEpoch;
    frame.renderOwnerSerial=renderOwnerSerial;frame.simulationTimeSeconds=g_game.timeSeconds;
    frame.rebuildTimeSeconds=timeSeconds;frame.gameClockSeconds=GameClockSeconds();frame.cameraYaw=g_game.camera.yaw;
    const auto shipWorld=ShipVisualWorldMatrix(g_game.shipPosition,g_game.shipYaw);
    XMStoreFloat4x4(&frame.shipWorld,shipWorld);
    const auto& tweak=ConstEditorTweakFor(EditorTarget::HitSpark);
    frame.hitSparkRoute=tweak.route;frame.hitSparkShape=tweak.shape;frame.hitSparkSize=tweak.size;
    if(g_game.effects.size()>kWorldHitEffectVisitBytesCpu/sizeof(WorldHitEffectVisitCpu))
        throw std::runtime_error("World HitEffect complete visit payload exceeds its bound; no truncation.");
    frame.visits.reserve(g_game.effects.size());
    for(size_t ordinal=0;ordinal<g_game.effects.size();++ordinal) {
        const auto& effect=g_game.effects[ordinal];
        WorldHitEffectVisitCpu visit;
        visit.sourceOrdinal=ordinal;visit.firstObject=frame.objects.size();visit.input=WorldHitEffectInputFromLiveCpu(effect);
        visit.route=EmitOriginalWorldHitEffectVisitCpu(effect,timeSeconds,shipWorld,[&](const auto& placement){
            if(frame.objects.size()>=kWorldHitEffectObjectBytesCpu/sizeof(WorldHitEffectOriginalCpu))
                throw std::runtime_error("World HitEffect complete object payload exceeds its bound; no truncation.");
            WorldHitEffectOriginalCpu original;
            original.sourceOrdinal=ordinal;original.emissionOrdinal=frame.objects.size()-visit.firstObject;
            original.placement=placement;original.geometry=ResolveWorldHitEffectGeometryCpu(placement.mesh);
            original.originalObject79p=CaptureWorldHitEffectObjectCpu79p(placement);
            frame.objects.push_back(std::move(original));
        });
        visit.objectCount=frame.objects.size()-visit.firstObject;frame.visits.push_back(std::move(visit));
    }
    WorldHitEffectFrameSignatureCpu(frame);
    return std::make_shared<const WorldHitEffectFrameCpu>(std::move(frame));
}


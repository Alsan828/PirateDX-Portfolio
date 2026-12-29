#pragma once

// Actual CubeRig bodies/weapons, animals, follow-grapple, legacy base bodies
// and legacy limbs/weapons/Troll held rock. Cue sources retain original pass
// flags; original pre-water opaque/alpha cues join the partial color emitter. Effects
// and complete legacy actors remain open;
// this partial frame is never a full dynamic roster.
#include "pirate_render_worldmap_foot_actor_selection_cpu.h"
#include "pirate_render_scene_human_original_cpu.h"
#include "pirate_render_worldmap_pickup_loot_original_cpu.h"
#include "pirate_render_worldmap_foot_actor_primitive_cpu.h"
#include "pirate_render_worldmap_foot_actor_cue_cpu.h"
#include "pirate_render_worldmap_foot_shot_cpu.h"
#include "pirate_render_worldmap_captain_pose_cpu.h"


namespace PirateRender
{
// Mirrored gameplay enum identities, compile-checked by the actual producer.
constexpr int kWorldFootActorAllyTeamCpu = 1;
constexpr int kWorldFootActorFirstMonsterKindCpu = 11;
constexpr int kWorldFootActorLastMonsterKindCpu = 16;
constexpr int kWorldFootActorAnchorOgreKindCpu = 14;
constexpr int kWorldFootActorTrollKindCpu = 10;
enum class WorldMapFootActorBodyRouteCpu : std::uint8_t
{ AnimalOriginal, LegacyBodyPartial, CubeRigPoseUnavailable, MeleeCubeRig, RangedCubeRig };
enum class WorldMapFootActorBodyProfileCpu : std::uint8_t { Enemy, Crew, Monster };
enum class WorldMapFootActorWeaponKindCpu : std::uint8_t { None, MeleeItem, RangedItem, Anchor };

struct WorldMapFootActorWeaponPlacementCpu
{
    WorldMapFootActorWeaponKindCpu kind = WorldMapFootActorWeaponKindCpu::None;
    int itemIndex = -1;
    DirectX::XMFLOAT4X4 world{};
};
struct WorldMapFootActorWeaponOriginalCpu
{
    WorldMapFootActorWeaponPlacementCpu placement;
    std::shared_ptr<const WorldPickupLootGeometryCpu> itemGeometry;
    std::shared_ptr<const SceneHumanPartGeometryCpu> anchorGeometry;
    std::optional<OriginalObjectMaterializationCpu41> originalObject79j;
};
struct WorldMapFootActorLegacyWeaponOriginalCpu
{
    int itemIndex = -1;
    WorldFootActorNonOverrideCpu placement;
    std::shared_ptr<const WorldPickupLootGeometryCpu> geometry;
    WorldMapFootActorWeaponKindCpu kind = WorldMapFootActorWeaponKindCpu::MeleeItem;
    bool catalogRoleValid = true;
    OriginalObjectMaterializationCpu41 originalObject79j;
};

// Pending inputs of the original NPC blade producers, not gameplay writes.
// captureTrail=false is NO CALL, not an inactive CaptureBladeTrail call: the
// original idle CubeRig/legacy branch leaves its previous trail untouched.
enum class WorldFootActorBladeProducerCpu : std::uint8_t
{ CubeRigMelee, CubeRigAnchor, LegacyTroll, LegacyGeneric };
struct WorldFootActorBladeInputCpu
{
    WorldFootActorBladeProducerCpu producer = WorldFootActorBladeProducerCpu::CubeRigMelee;
    int itemIndex = -1, family = 0;
    bool captureTrail = false, active = false, critical = false, fireAffix = false;
    float attackProgress = -1.0f, localBoundsMaxY = 0.0f;
    std::uint64_t weaponGeometryHash = 0;
    DirectX::XMFLOAT4X4 weaponWorld{};
    BladeWeaponAttachmentPointsCpu attachments{};
};

struct WorldMapFootActorBodyCpu
{
    std::size_t sourceOrdinal = 0;
    WorldMapFootActorBodyRouteCpu route = WorldMapFootActorBodyRouteCpu::LegacyBodyPartial;
    WorldMapFootActorBodyProfileCpu profile = WorldMapFootActorBodyProfileCpu::Enemy;
    int profileIndex = -1;
    std::shared_ptr<const SceneHumanVisualGeometryCpu> geometry;
    std::array<WorldSceneHumanPartOriginalCpu, 16> parts{};
    // Exact rig basis; the selected weapon world/source are retained below.
    // Neither render record certifies gameplay blade or trail side effects.
    DirectX::XMFLOAT4X4 actorWorld{}, gripModel{};
    WorldMapFootActorWeaponOriginalCpu weapon;
    // The melee attempt clears this flag before sampling, even if that pose
    // fails. Ranged/unadmitted/legacy/animal branches do not clear it.
    bool clearRenderedBlade = false;
    // Field-wise original gameplay/pose inputs, excluding the blade/trail
    // outputs that this render owner will mutate. Never hash FootUnit padding.
    std::uint64_t gameplayBladeSourceSignature = 0;
    std::optional<WorldFootActorBladeInputCpu> bladeInput;
    bool softLockActive = false;
    std::vector<WorldFootActorCueOriginalCpu> softLockPrefix;
    bool followGrappleActive = false;
    DirectX::XMFLOAT3 grappleStart{}, grappleEnd{};
    std::vector<WorldFootActorPrimitiveOriginalCpu> grapple;
    std::vector<WorldFootActorCueOriginalCpu> navalWindMagePrefix;
    // Original melee-rig warning Objects occur after body parts, before item.
    // Late/additive flags stay captured even while their GPU pass is pending.
    std::vector<WorldFootActorCueOriginalCpu> rigCues;
    std::optional<WorldFootActorPrimitiveOriginalCpu> animal;
    std::optional<WorldFootActorPrimitiveOriginalCpu> legacyBody;
    // Original legacy cue order is base -> cues -> limbs, with pass flags
    // preserved independently of the partial opaque body emitter below.
    std::vector<WorldFootActorCueOriginalCpu> legacyCues;
    // Original legacy limbs/weapons/Troll held rock;
    // no complete legacy actor proof.
    std::vector<WorldFootActorPrimitiveOriginalCpu> legacyTrollLimbs;
    std::vector<WorldFootActorPrimitiveOriginalCpu> legacyGenericLimbs;
    std::optional<WorldMapFootActorLegacyWeaponOriginalCpu> legacyGenericWeapon;
    std::optional<WorldMapFootActorLegacyWeaponOriginalCpu> legacyTrollWeapon;
    int legacyTrollSpecialState = 0;
    float legacyTrollSpecialProgress = -1.0f;
    std::optional<WorldFootActorPrimitiveOriginalCpu> legacyTrollHeldRock;
    // Appended to preserve existing aggregate order. Current rigid BODY only:
    // exact fresh Object + SetObjectWorldOverride at the original node producer.
    // Never a weighted-skin surrogate.
    std::array<OriginalObjectMaterializationCpu41,16> originalBodyObjects79k{};
};

inline void CaptureWorldFootActorPlainOriginalsCpu79j(WorldMapFootActorBodyCpu& actor,bool navalDeck)
{
    const auto primitive=[](WorldFootActorPrimitiveOriginalCpu& object,bool allowOverride=false) {
        object.originalObject79j=CaptureWorldFootActorPlainObjectCpu79j(object.placement,allowOverride);
    };
    for(auto& object:actor.grapple)primitive(object);
    if(actor.animal)primitive(*actor.animal);
    if(actor.legacyBody)primitive(*actor.legacyBody,navalDeck);
    for(auto& object:actor.legacyGenericLimbs)primitive(object);
    for(auto& object:actor.legacyTrollLimbs)primitive(object);
    if(actor.legacyTrollHeldRock)primitive(*actor.legacyTrollHeldRock);
    for(auto* weapon:{&actor.legacyGenericWeapon,&actor.legacyTrollWeapon})
        if(*weapon)(*weapon)->originalObject79j=CaptureWorldFootActorPlainObjectCpu79j((*weapon)->placement);
    if(actor.weapon.placement.kind!=WorldMapFootActorWeaponKindCpu::None)
        actor.weapon.originalObject79j=CaptureWorldFootActorFreshOverrideCpu79j(DirectX::XMLoadFloat4x4(&actor.weapon.placement.world));
    // Rigid BODY values are captured directly by the original node emitter;
    // the inactive weighted producer is not represented by this plain phase.
}

struct WorldMapFootActorBodyFrameCpu
{
    bool captured = false;
    WorldMapFootActorSelectionFrameCpu selection;
    int islandIndex = -1;
    std::uint32_t islandSeed = 0;
    // Zero means the live interaction lifecycle is absent, not a synthetic
    // generation suitable for GPU reuse or a complete scene receipt.
    std::uint64_t sourceEpoch = 0;
    std::uint64_t characterSceneEpoch = 0;
    // Naval groups are captured by the actual Render owner, not island epochs.
    std::uint64_t renderOwnerSerial = 0;
    std::vector<WorldMapFootActorBodyCpu> actors;
    // The original gated WorldMap FootShots loop follows all FootActors.
    std::size_t visitedFootShotCount = 0;
    std::vector<WorldFootShotOriginalCpu> footShots;
};

inline bool WorldMapFootActorHasBodyCpu(WorldMapFootActorBodyRouteCpu route) noexcept
{
    return route == WorldMapFootActorBodyRouteCpu::MeleeCubeRig ||
        route == WorldMapFootActorBodyRouteCpu::RangedCubeRig;
}

// Clears, rendered collision blade writes, and original trail calls. Counts
// describe just this original NPC phase, never a full dynamic/CSM roster.
inline std::array<std::size_t,3> WorldFootActorBladeCommitCountsCpu(const WorldMapFootActorBodyFrameCpu& frame)
{
    std::array<std::size_t,3> counts{};
    for(const auto& actor:frame.actors)
    {
        if(actor.clearRenderedBlade) ++counts[0];
        if(!actor.bladeInput) continue;
        if(actor.bladeInput->producer==WorldFootActorBladeProducerCpu::CubeRigMelee) ++counts[1];
        if(actor.bladeInput->captureTrail) ++counts[2];
    }
    return counts;
}

inline std::uint64_t WorldFootActorBladeInputSignatureCpu(const WorldMapFootActorBodyCpu& actor,
    const WorldMapFootActorSelectionCpu& selected, bool navalDeck = false)
{
    std::uint64_t hash = 14695981039346656037ull;
    const auto add = [&hash](const auto& value) { SceneHumanHashBytesCpu(hash,&value,sizeof(value)); };
    if (!actor.gameplayBladeSourceSignature)
        throw std::runtime_error("FootActor pending blade has no original live-input identity.");
    add(actor.gameplayBladeSourceSignature);
    if ((actor.clearRenderedBlade && (!selected.cubeRigCandidate || selected.hasRanged ||
            (actor.route != WorldMapFootActorBodyRouteCpu::MeleeCubeRig &&
                actor.route != WorldMapFootActorBodyRouteCpu::CubeRigPoseUnavailable))) ||
        (actor.route == WorldMapFootActorBodyRouteCpu::MeleeCubeRig && !actor.clearRenderedBlade))
        throw std::runtime_error("FootActor pending blade clear escaped the original melee attempt.");
    add(actor.clearRenderedBlade);
    const auto rigKind = actor.weapon.placement.kind;
    const bool rigMelee = actor.route == WorldMapFootActorBodyRouteCpu::MeleeCubeRig &&
        rigKind == WorldMapFootActorWeaponKindCpu::MeleeItem;
    const bool anchor = actor.route == WorldMapFootActorBodyRouteCpu::MeleeCubeRig &&
        rigKind == WorldMapFootActorWeaponKindCpu::Anchor;
    const bool troll = !navalDeck && actor.route == WorldMapFootActorBodyRouteCpu::LegacyBodyPartial &&
        selected.kind == kWorldFootActorTrollKindCpu;
    const bool generic = actor.route == WorldMapFootActorBodyRouteCpu::LegacyBodyPartial && !troll &&
        actor.legacyGenericWeapon && actor.legacyGenericWeapon->kind == WorldMapFootActorWeaponKindCpu::MeleeItem;
    if (bool(actor.bladeInput) != (rigMelee || anchor || troll || generic))
        throw std::runtime_error("FootActor pending blade omitted or substituted an original producer.");
    add(bool(actor.bladeInput));
    if (!actor.bladeInput) return hash ? hash : 1;
    const auto& input = *actor.bladeInput;
    const auto producer = rigMelee ? WorldFootActorBladeProducerCpu::CubeRigMelee :
        anchor ? WorldFootActorBladeProducerCpu::CubeRigAnchor :
        troll ? WorldFootActorBladeProducerCpu::LegacyTroll : WorldFootActorBladeProducerCpu::LegacyGeneric;
    const int item = anchor ? 4 : selected.meleeItemIndex;
    DirectX::XMFLOAT4X4 world{};
    std::uint64_t geometryHash = 0;
    float maxY = 0;
    if (rigMelee || anchor)
    {
        world = actor.weapon.placement.world;
    }
    if (anchor)
    {
        if (!actor.weapon.anchorGeometry) throw std::runtime_error("Pending anchor has no original geometry.");
        geometryHash = actor.weapon.anchorGeometry->contentHash;
        maxY = actor.weapon.anchorGeometry->localBounds.maxY;
    }
    else if (rigMelee)
    {
        if (!actor.weapon.itemGeometry) throw std::runtime_error("Pending melee has no original geometry.");
        geometryHash = actor.weapon.itemGeometry->contentHash;
        maxY = actor.weapon.itemGeometry->localBounds.maxY;
    }
    else
    {
        const auto& weapon = troll ? actor.legacyTrollWeapon : actor.legacyGenericWeapon;
        if (!weapon || !weapon->geometry) throw std::runtime_error("Pending legacy blade has no original geometry.");
        DirectX::XMStoreFloat4x4(&world,WorldFootActorPrimitiveWorldCpu(weapon->placement));
        geometryHash = weapon->geometry->contentHash;
        maxY = weapon->geometry->localBounds.maxY;
    }
    if (input.producer != producer || input.itemIndex != item || input.family < 0 || input.family > 4 ||
        ((anchor || troll) && input.family != 3) || !geometryHash || input.weaponGeometryHash != geometryHash ||
        !std::isfinite(input.localBoundsMaxY) || input.localBoundsMaxY != maxY ||
        !std::isfinite(input.attackProgress) || input.attackProgress < -1.0f || input.attackProgress > 1.0f ||
        (input.active && !input.captureTrail) || (input.fireAffix && (!rigMelee || !input.captureTrail ||
            selected.team != kWorldFootActorAllyTeamCpu || selected.crewIndex < 0)) ||
        ((rigMelee || anchor) && input.captureTrail != (input.attackProgress >= 0.0f)) ||
        (troll && !input.captureTrail) || (anchor && !input.critical))
        throw std::runtime_error("FootActor pending blade lost its original source/action identity.");
    if ((rigMelee && input.active != (input.captureTrail && input.attackProgress >= 0.34f && input.attackProgress < 0.76f)) ||
        (anchor && input.active != (input.captureTrail && input.attackProgress >= 0.32f && input.attackProgress < 0.78f)) ||
        (troll && (input.attackProgress != actor.legacyTrollSpecialProgress ||
            input.active != (input.attackProgress >= 0.0f && input.attackProgress > 0.48f && input.attackProgress < 0.92f &&
                (actor.legacyTrollSpecialState == 2 || actor.legacyTrollSpecialState == 3 || actor.legacyTrollSpecialState == 5)))) ||
        (generic && input.active != (input.captureTrail && input.attackProgress > 0.18f && input.attackProgress < 0.82f)))
        throw std::runtime_error("FootActor pending blade changed its original active window.");
    add(input.producer); add(input.itemIndex); add(input.family); add(input.captureTrail);
    add(input.active); add(input.critical); add(input.fireAffix); add(input.attackProgress);
    add(input.localBoundsMaxY); add(input.weaponGeometryHash);
    for (std::size_t row = 0; row < 4; ++row) for (std::size_t col = 0; col < 4; ++col)
    {
        const float value = input.weaponWorld.m[row][col];
        if (!std::isfinite(value) || value != world.m[row][col])
            throw std::runtime_error("FootActor pending blade changed its same-pose weapon world.");
        add(value);
    }
    const auto point = [&add](const DirectX::XMFLOAT3& value) {
        for (float component : {value.x,value.y,value.z}) {
            if (!std::isfinite(component)) throw std::runtime_error("FootActor pending blade point is nonfinite.");
            add(component);
        }
    };
    const auto bind = [&point,&world](const DirectX::XMFLOAT3& local,const DirectX::XMFLOAT3& actual) {
        point(local); point(actual);
        const auto expected = TransformBladeWeaponPointCpu(DirectX::XMLoadFloat4x4(&world),local);
        if (actual.x != expected.x || actual.y != expected.y || actual.z != expected.z)
            throw std::runtime_error("FootActor pending blade points differ from its original weapon transform.");
    };
    if (input.attachments.localFireTip.y != maxY)
        throw std::runtime_error("FootActor pending fire tip lost the original mesh height.");
    bind(input.attachments.localRoot,input.attachments.worldRoot);
    bind(input.attachments.localTip,input.attachments.worldTip);
    bind(input.attachments.localFireTip,input.attachments.worldFireTip);
    return hash ? hash : 1;
}

inline std::vector<WorldFootActorCuePlacementCpu> WorldNavalWindMagePlacementsCpu(
    const WorldMapFootActorSelectionCpu& selected, bool navalRuntime, float timeSeconds, float cameraYaw)
{
    std::vector<WorldFootActorCuePlacementCpu> result;
    if (!navalRuntime || !selected.navalWindMage || !selected.alive || selected.health <= 0) return result;
    const int rings = selected.navalWindCasting ? 3 : 1;
    for (int r = 0; r < rings; ++r) {
        WorldFootActorCuePlacementCpu sigil;
        sigil.kind = WorldFootActorCueKindCpu::NavalWindMageRing;
        sigil.position = {selected.sourcePosition.x, selected.sourcePosition.y + 0.95f + r * 0.12f, selected.sourcePosition.z};
        sigil.rotation = {r == 0 ? 0.0f : DirectX::XM_PIDIV2, r == 0 ? cameraYaw : timeSeconds + r, 0.0f};
        const float size = r == 0 ? 0.28f : 0.75f + std::sin(timeSeconds * 3.0f + r) * 0.08f;
        sigil.scale = {size,size,size}; sigil.alphaBlended = true;
        result.push_back(sigil);
    }
    return result;
}

inline std::uint64_t WorldMapFootActorBodySignatureCpu(const WorldMapFootActorBodyFrameCpu& frame)
{
    if (!frame.captured) return 0;
    const bool deck = frame.selection.group == WorldMapFootActorGroupCpu::NavalDeck;
    const auto selectionSignature = WorldMapFootActorSelectionSignatureCpu(frame.selection);
    if (!selectionSignature || frame.actors.size() != frame.selection.actors.size() ||
        (!deck && frame.selection.interactionGate && (frame.islandIndex < 0 || !frame.islandSeed)) ||
        (deck && (!frame.renderOwnerSerial || frame.islandIndex != -1 || frame.islandSeed || frame.sourceEpoch)))
        throw std::runtime_error("WorldMap FootActors body frame identity or selection coverage is invalid.");
    std::uint64_t hash = 14695981039346656037ull;
    const auto add = [&hash](const auto& value) { SceneHumanHashBytesCpu(hash, &value, sizeof(value)); };
    const auto matrix = [&add](const DirectX::XMFLOAT4X4& value) {
        for (const auto& row : value.m) for (float element : row)
        {
            if (!std::isfinite(element)) throw std::runtime_error("WorldMap FootActors body matrix is invalid.");
            add(element);
        }
    };
    const auto primitive = [&add](const WorldFootActorPrimitiveOriginalCpu& object,
        const WorldFootActorPrimitivePlacementCpu& expected, bool allowOriginalBaseOverride = false) {
        const auto& placement = object.placement;
        if (!allowOriginalBaseOverride && (placement.worldOverride || expected.worldOverride))
            throw std::runtime_error("Non-base FootActor primitive cannot introduce a world override.");
        if (placement.kind != expected.kind || !object.geometry || object.geometry->kind != expected.kind ||
            !object.geometry->mesh || !object.geometry->mesh->contentHash)
            throw std::runtime_error("FootActor primitive lost its original producer kind.");
        add(placement.kind); add(object.geometry->mesh->contentHash);
        if(!SameOriginalObjectMaterializationCpu41(object.originalObject79j,
            CaptureWorldFootActorPlainObjectCpu79j(placement,allowOriginalBaseOverride)))
            throw std::runtime_error("FootActor primitive lost its complete actual Object fields.");
        VisitOriginalObjectMaterializationCpu41(object.originalObject79j,add);
        for (const auto& pair : {std::pair{placement.position,expected.position},
            std::pair{placement.rotation,expected.rotation},std::pair{placement.scale,expected.scale}})
        {
            if (!std::isfinite(pair.first.x) || !std::isfinite(pair.first.y) || !std::isfinite(pair.first.z) ||
                pair.first.x != pair.second.x || pair.first.y != pair.second.y || pair.first.z != pair.second.z)
                throw std::runtime_error("FootActor primitive placement differs from its actual input.");
            add(pair.first.x); add(pair.first.y); add(pair.first.z);
        }
        if (placement.scale.x <= 0 || placement.scale.y <= 0 || placement.scale.z <= 0)
            throw std::runtime_error("FootActor primitive scale is invalid.");
        if (bool(placement.worldOverride) != bool(expected.worldOverride))
            throw std::runtime_error("FootActor primitive changed its original override route.");
        add(bool(placement.worldOverride));
        if (placement.worldOverride) for (std::size_t row=0;row<4;++row) for (std::size_t col=0;col<4;++col) {
            const float value=placement.worldOverride->m[row][col];
            if (!std::isfinite(value) || value!=expected.worldOverride->m[row][col])
                throw std::runtime_error("FootActor primitive lost its original override matrix.");
            add(value);
        }
    };
    add(selectionSignature); add(frame.islandIndex); add(frame.islandSeed); add(frame.sourceEpoch);
    add(frame.characterSceneEpoch); add(frame.renderOwnerSerial);
    const auto cue = [&add](const WorldFootActorCueOriginalCpu& object, bool softLock) {
        const auto& p = object.placement;
        if (p.worldOverride)
            throw std::runtime_error("FootActor cue cannot introduce a world override.");
        if ((p.kind == WorldFootActorCueKindCpu::SoftLock) != softLock ||
            !WorldFootActorCuePassMatchesOriginalCpu(p) || !object.geometry ||
            object.geometry->kind != p.kind || !object.geometry->mesh || !object.geometry->mesh->contentHash)
            throw std::runtime_error("FootActor cue lost its original producer or pass classification.");
        add(p.kind); add(p.alphaBlended); add(p.additiveBlended); add(p.renderAfterWeather);
        if(!SameOriginalObjectMaterializationCpu41(object.originalObject79i,CaptureWorldFootActorCueObjectCpu79i(p)))
            throw std::runtime_error("FootActor cue lost complete original scalar producer fields.");
        VisitOriginalObjectMaterializationCpu41(object.originalObject79i,add);
        add(object.geometry->mesh->contentHash);
        for (const auto& value : {p.position,p.rotation,p.scale})
        {
            if (!std::isfinite(value.x) || !std::isfinite(value.y) || !std::isfinite(value.z))
                throw std::runtime_error("FootActor cue transform is nonfinite.");
            add(value.x); add(value.y); add(value.z);
        }
        if (p.scale.x <= 0 || p.scale.y <= 0 || p.scale.z <= 0)
            throw std::runtime_error("FootActor cue scale is invalid.");
    };
    constexpr std::array<std::uint8_t, 16> shapes{0,1,2,3,4,4,5,5,6,6,7,7,8,8,9,9};
    constexpr std::array<std::uint8_t, 16> nodes{1,2,3,5,7,12,8,13,9,14,16,20,17,21,18,22};
    for (std::size_t i = 0; i < frame.actors.size(); ++i)
    {
        const auto& actor = frame.actors[i];
        const auto& selected = frame.selection.actors[i];
        const bool animal = selected.legacyShape == WorldMapFootActorLegacyShapeCpu::Crab ||
            selected.legacyShape == WorldMapFootActorLegacyShapeCpu::Seabird;
        if (actor.sourceOrdinal != selected.sourceOrdinal ||
            actor.route > WorldMapFootActorBodyRouteCpu::RangedCubeRig ||
            (animal && actor.route != WorldMapFootActorBodyRouteCpu::AnimalOriginal) ||
            (!animal && !selected.cubeRigCandidate && actor.route != WorldMapFootActorBodyRouteCpu::LegacyBodyPartial) ||
            (!animal && selected.cubeRigCandidate && (actor.route == WorldMapFootActorBodyRouteCpu::AnimalOriginal ||
                actor.route == WorldMapFootActorBodyRouteCpu::LegacyBodyPartial)))
            throw std::runtime_error("WorldMap FootActors body route differs from original selection.");
        add(actor.sourceOrdinal); add(actor.route);
        add(WorldFootActorBladeInputSignatureCpu(actor,selected,deck));
        const auto windMage = deck ? WorldNavalWindMagePlacementsCpu(selected,frame.selection.navalRuntime,
            frame.selection.simulationTimeSeconds,frame.selection.gameplayCameraYaw) : std::vector<WorldFootActorCuePlacementCpu>{};
        if (actor.navalWindMagePrefix.size()!=windMage.size())
            throw std::runtime_error("Naval wind-mage prefix lost its original live gate.");
        add(actor.navalWindMagePrefix.size());
        for (std::size_t index=0;index<windMage.size();++index) {
            const auto& actual=actor.navalWindMagePrefix[index]; const auto& expected=windMage[index];
            cue(actual,false);
            if (actual.placement.kind!=expected.kind || actual.placement.worldOverride)
                throw std::runtime_error("Naval wind-mage prefix changed its original producer.");
            for (const auto& pair : {std::pair{actual.placement.position,expected.position},
                std::pair{actual.placement.rotation,expected.rotation},std::pair{actual.placement.scale,expected.scale}})
                if (pair.first.x!=pair.second.x || pair.first.y!=pair.second.y || pair.first.z!=pair.second.z)
                    throw std::runtime_error("Naval wind-mage prefix changed its original placement order.");
        }
        if (deck && (actor.softLockActive || !actor.softLockPrefix.empty()))
            throw std::runtime_error("Naval deck group contains island soft-lock substitutes.");
        add(actor.softLockActive);
        if (actor.softLockPrefix.size() != (actor.softLockActive ? 2u : 0u))
            throw std::runtime_error("FootActor soft-lock prefix differs from its actual target gate.");
        add(actor.softLockPrefix.size());
        for (const auto& object : actor.softLockPrefix) cue(object,true);
        add(actor.followGrappleActive);
        if (actor.followGrappleActive)
        {
            if ((!deck && selected.team != kWorldFootActorAllyTeamCpu) || (deck && frame.selection.navalRuntime))
                throw std::runtime_error("FootActor grapple escaped its actual ally gate.");
            const auto placements = BuildWorldFootActorGrapplePlacementsCpu(actor.grappleStart,actor.grappleEnd,0.18f);
            if (actor.grapple.size() != placements.size())
                throw std::runtime_error("FootActor grapple segment traversal is incomplete.");
            for (float value : {actor.grappleStart.x,actor.grappleStart.y,actor.grappleStart.z,
                actor.grappleEnd.x,actor.grappleEnd.y,actor.grappleEnd.z}) add(value);
            add(actor.grapple.size());
            for (std::size_t segment = 0; segment < placements.size(); ++segment)
                primitive(actor.grapple[segment],placements[segment]);
        }
        else if (!actor.grapple.empty()) throw std::runtime_error("Inactive FootActor grapple has extra segments.");
        if (animal)
        {
            if (!actor.animal) throw std::runtime_error("FootActor animal original is missing.");
            const auto kind = selected.legacyShape == WorldMapFootActorLegacyShapeCpu::Crab
                ? WorldFootActorPrimitiveKindCpu::Crab : WorldFootActorPrimitiveKindCpu::Seabird;
            primitive(*actor.animal,{kind,selected.position,selected.rotation,selected.scale});
        }
        else if (actor.animal) throw std::runtime_error("Non-animal FootActor contains an animal substitute.");
        if (actor.route == WorldMapFootActorBodyRouteCpu::LegacyBodyPartial)
        {
            if (actor.legacyCues.size() > 64u || (deck && !actor.legacyCues.empty()))
                throw std::runtime_error("FootActor legacy cue traversal exceeds its original bounded producers.");
            add(actor.legacyCues.size());
            for (const auto& object : actor.legacyCues) cue(object,false);
            if (!actor.legacyBody) throw std::runtime_error("Legacy FootActor original body is missing.");
            const auto kind = selected.legacyShape == WorldMapFootActorLegacyShapeCpu::Troll
                ? WorldFootActorPrimitiveKindCpu::TrollBody : WorldFootActorPrimitiveKindCpu::LegacyHumanBody;
            WorldFootActorPrimitivePlacementCpu expectedBody{kind,selected.position,selected.rotation,selected.scale};
            if (deck && !frame.selection.navalRuntime) {
                DirectX::XMFLOAT4X4 world;
                DirectX::XMStoreFloat4x4(&world,WorldFootActorPrimitiveWorldCpu(expectedBody)*DirectX::XMLoadFloat4x4(&frame.selection.shipWorld));
                expectedBody.worldOverride=world;
                DirectX::XMStoreFloat3(&expectedBody.position,DirectX::XMVector3TransformCoord(DirectX::XMVectorZero(),DirectX::XMLoadFloat4x4(&world)));
            }
            primitive(*actor.legacyBody,expectedBody,true);
            const std::size_t expectedLimbs = !deck && selected.kind == kWorldFootActorTrollKindCpu ? 4 : 0;
            if (actor.legacyTrollLimbs.size() != expectedLimbs)
                throw std::runtime_error("Legacy FootActor Troll limb traversal differs from its original kind.");
            add(actor.legacyTrollLimbs.size());
            for (std::size_t limb = 0; limb < actor.legacyTrollLimbs.size(); ++limb)
            {
                auto expected = actor.legacyTrollLimbs[limb].placement;
                expected.kind = limb < 2 ? WorldFootActorPrimitiveKindCpu::TrollArm : WorldFootActorPrimitiveKindCpu::TrollLeg;
                primitive(actor.legacyTrollLimbs[limb],expected);
            }
            const std::size_t expectedGenericLimbs = expectedLimbs ? 0 : 4;
            if (actor.legacyGenericLimbs.size() != expectedGenericLimbs)
                throw std::runtime_error("Legacy FootActor generic limb traversal is incomplete or substituted.");
            add(actor.legacyGenericLimbs.size());
            for (std::size_t limb = 0; limb < actor.legacyGenericLimbs.size(); ++limb)
            {
                auto expected = actor.legacyGenericLimbs[limb].placement;
                // The actual WorldMap legacy loop defaults to these meshes,
                // even for non-Troll generic procedural actors.
                expected.kind = limb < 2 ? WorldFootActorPrimitiveKindCpu::TrollArm : WorldFootActorPrimitiveKindCpu::TrollLeg;
                primitive(actor.legacyGenericLimbs[limb],expected);
            }
            if (expectedLimbs)
            {
                if (!actor.legacyTrollWeapon || !std::isfinite(actor.legacyTrollSpecialProgress))
                    throw std::runtime_error("Troll original attachment source is absent or invalid.");
                add(actor.legacyTrollSpecialState); add(actor.legacyTrollSpecialProgress);
                const auto& weapon = *actor.legacyTrollWeapon;
                if (weapon.placement.worldOverride)
                    throw std::runtime_error("Troll weapon cannot introduce a world override.");
                if (weapon.kind != WorldMapFootActorWeaponKindCpu::MeleeItem || !weapon.catalogRoleValid ||
                    weapon.itemIndex != selected.meleeItemIndex || weapon.itemIndex < 0 || weapon.itemIndex >= 80 ||
                    !weapon.geometry || !weapon.geometry->contentHash ||
                    weapon.geometry->key.first != WorldPickupLootMeshCpu::ItemDisplay ||
                    (weapon.geometry->key.second != weapon.itemIndex && weapon.geometry->key.second != -2))
                    throw std::runtime_error("Troll weapon differs from its actual melee display producer.");
                add(weapon.kind); add(weapon.catalogRoleValid);
                add(weapon.itemIndex); add(weapon.geometry->key.first); add(weapon.geometry->key.second);
                add(weapon.geometry->contentHash);
                if(!SameOriginalObjectMaterializationCpu41(weapon.originalObject79j,CaptureWorldFootActorPlainObjectCpu79j(weapon.placement)))
                    throw std::runtime_error("Troll weapon lost its complete actual Object fields.");
                VisitOriginalObjectMaterializationCpu41(weapon.originalObject79j,add);
                for (const auto& value : {weapon.placement.position,weapon.placement.rotation,weapon.placement.scale})
                {
                    if (!std::isfinite(value.x) || !std::isfinite(value.y) || !std::isfinite(value.z))
                        throw std::runtime_error("Troll weapon placement is nonfinite.");
                    add(value.x); add(value.y); add(value.z);
                }
                if (weapon.placement.scale.x <= 0 || weapon.placement.scale.y <= 0 || weapon.placement.scale.z <= 0)
                    throw std::runtime_error("Troll weapon scale is invalid.");
                const bool held = actor.legacyTrollSpecialState == 5 &&
                    actor.legacyTrollSpecialProgress >= 0.0f && actor.legacyTrollSpecialProgress < 0.96f;
                if (actor.legacyTrollHeldRock.has_value() != held)
                    throw std::runtime_error("Troll held-rock presence differs from its original special phase.");
                add(held);
                if (held)
                {
                    auto expected = actor.legacyTrollHeldRock->placement;
                    expected.kind = WorldFootActorPrimitiveKindCpu::TrollHeldRock;
                    primitive(*actor.legacyTrollHeldRock,expected);
                }
            }
            else if (actor.legacyTrollWeapon || actor.legacyTrollHeldRock ||
                actor.legacyTrollSpecialState || actor.legacyTrollSpecialProgress != -1.0f)
                throw std::runtime_error("Non-Troll legacy actor contains Troll attachments.");
            const auto genericWeaponKind = expectedGenericLimbs
                ? (selected.hasMelee ? WorldMapFootActorWeaponKindCpu::MeleeItem
                : selected.hasRanged ? WorldMapFootActorWeaponKindCpu::RangedItem : WorldMapFootActorWeaponKindCpu::None)
                : WorldMapFootActorWeaponKindCpu::None;
            if (actor.legacyGenericWeapon.has_value() != (genericWeaponKind != WorldMapFootActorWeaponKindCpu::None))
                throw std::runtime_error("Generic legacy weapon presence differs from original melee/ranged priority.");
            add(genericWeaponKind);
            if (actor.legacyGenericWeapon)
            {
                const auto& weapon = *actor.legacyGenericWeapon;
                if (weapon.placement.worldOverride)
                    throw std::runtime_error("Generic legacy weapon cannot introduce a world override.");
                const int item = genericWeaponKind == WorldMapFootActorWeaponKindCpu::MeleeItem
                    ? selected.meleeItemIndex : selected.rangedItemIndex;
                const int fallback = genericWeaponKind == WorldMapFootActorWeaponKindCpu::MeleeItem ? -2 : -3;
                if (weapon.kind != genericWeaponKind || weapon.itemIndex != item || !weapon.geometry ||
                    !weapon.geometry->contentHash || weapon.geometry->key.first != WorldPickupLootMeshCpu::ItemDisplay ||
                    (weapon.catalogRoleValid ? item < 0 || item >= 80 ||
                        (weapon.geometry->key.second != item && weapon.geometry->key.second != fallback)
                        : weapon.geometry->key.second != fallback))
                    throw std::runtime_error("Generic legacy weapon differs from its actual display/fallback producer.");
                add(weapon.itemIndex); add(weapon.catalogRoleValid);
                add(weapon.geometry->key.first); add(weapon.geometry->key.second); add(weapon.geometry->contentHash);
                if(!SameOriginalObjectMaterializationCpu41(weapon.originalObject79j,CaptureWorldFootActorPlainObjectCpu79j(weapon.placement)))
                    throw std::runtime_error("Legacy weapon lost its complete actual Object fields.");
                VisitOriginalObjectMaterializationCpu41(weapon.originalObject79j,add);
                for (const auto& value : {weapon.placement.position,weapon.placement.rotation,weapon.placement.scale})
                {
                    if (!std::isfinite(value.x) || !std::isfinite(value.y) || !std::isfinite(value.z))
                        throw std::runtime_error("Generic legacy weapon transform is nonfinite.");
                    add(value.x); add(value.y); add(value.z);
                }
                if (weapon.placement.scale.x <= 0 || weapon.placement.scale.y <= 0 || weapon.placement.scale.z <= 0)
                    throw std::runtime_error("Generic legacy weapon scale is invalid.");
            }
        }
        else if (actor.legacyBody || !actor.legacyCues.empty() || !actor.legacyTrollLimbs.empty() || !actor.legacyGenericLimbs.empty() ||
            actor.legacyGenericWeapon || actor.legacyTrollWeapon ||
            actor.legacyTrollHeldRock || actor.legacyTrollSpecialState || actor.legacyTrollSpecialProgress != -1.0f)
            throw std::runtime_error("Non-legacy FootActor contains substituted legacy parts.");
        if (!WorldMapFootActorHasBodyCpu(actor.route))
        {
            for(const auto& full:actor.originalBodyObjects79k)
                if(full.captured)throw std::runtime_error("Unavailable FootActor pose acquired a full rigid BODY Object.");
            if (!actor.rigCues.empty() || actor.geometry || actor.weapon.placement.kind != WorldMapFootActorWeaponKindCpu::None ||
                actor.weapon.itemGeometry || actor.weapon.anchorGeometry || actor.weapon.originalObject79j)
                throw std::runtime_error("Uncaptured FootActor route contains substituted geometry.");
            continue;
        }
        const bool crew = selected.team == kWorldFootActorAllyTeamCpu;
        const bool monster = !crew && actor.route == WorldMapFootActorBodyRouteCpu::MeleeCubeRig &&
            selected.kind >= kWorldFootActorFirstMonsterKindCpu && selected.kind <= kWorldFootActorLastMonsterKindCpu;
        const auto expectedProfile = crew ? WorldMapFootActorBodyProfileCpu::Crew :
            (monster ? WorldMapFootActorBodyProfileCpu::Monster : WorldMapFootActorBodyProfileCpu::Enemy);
        const int expectedIndex = crew ? selected.crewIndex :
            (monster ? selected.kind - kWorldFootActorFirstMonsterKindCpu : -1);
        if (!actor.geometry || actor.profile > WorldMapFootActorBodyProfileCpu::Monster ||
            actor.profile != expectedProfile || actor.profileIndex != expectedIndex ||
            (actor.route == WorldMapFootActorBodyRouteCpu::MeleeCubeRig && selected.hasRanged) ||
            (actor.route == WorldMapFootActorBodyRouteCpu::RangedCubeRig && !selected.hasRanged) ||
            (actor.profile == WorldMapFootActorBodyProfileCpu::Enemy && actor.profileIndex != -1) ||
            (actor.profile == WorldMapFootActorBodyProfileCpu::Crew && (actor.profileIndex < 0 || actor.profileIndex >= 10)) ||
            (actor.profile == WorldMapFootActorBodyProfileCpu::Monster && (actor.profileIndex < 0 || actor.profileIndex >= 6)))
            throw std::runtime_error("WorldMap FootActors selected body producer is missing or invalid.");
        add(actor.profile); add(actor.profileIndex);
        if (actor.rigCues.size()>64u || (actor.route!=WorldMapFootActorBodyRouteCpu::MeleeCubeRig && !actor.rigCues.empty()))
            throw std::runtime_error("FootActor rig cue source escaped its original melee route.");
        add(actor.rigCues.size());
        for (const auto& original:actor.rigCues) cue(original,false);
        for (int value : actor.geometry->appearance) add(value);
        for (const auto& geometry : actor.geometry->parts)
        {
            if (!geometry || !geometry->contentHash)
                throw std::runtime_error("WorldMap FootActors selected body shape is absent.");
            add(geometry->contentHash);
        }
        matrix(actor.actorWorld); matrix(actor.gripModel);
        for (std::size_t partIndex = 0; partIndex < actor.parts.size(); ++partIndex)
        {
            const auto& part = actor.parts[partIndex];
            if (part.shapeIndex != shapes[partIndex] || part.nodeIndex != nodes[partIndex])
                throw std::runtime_error("WorldMap FootActors body-node source order changed.");
            add(part.shapeIndex); add(part.nodeIndex); matrix(part.world);
            const auto& full=actor.originalBodyObjects79k[partIndex];
            if(!SameOriginalObjectMaterializationCpu41(full,
                CaptureWorldFootActorFreshOverrideCpu79j(DirectX::XMLoadFloat4x4(&part.world))))
                throw std::runtime_error("FootActor rigid BODY lost its complete original node Object.");
            VisitOriginalObjectMaterializationCpu41(full,add);
        }
        // Weapon suppression uses actual monster kind even for an ally whose
        // BODY producer is crew-human. Never infer this from body profile.
        const bool monsterKind = selected.kind >= kWorldFootActorFirstMonsterKindCpu &&
            selected.kind <= kWorldFootActorLastMonsterKindCpu;
        const auto expectedWeapon = actor.route == WorldMapFootActorBodyRouteCpu::RangedCubeRig
            ? WorldMapFootActorWeaponKindCpu::RangedItem
            : selected.hasMelee && !monsterKind ? WorldMapFootActorWeaponKindCpu::MeleeItem
            : selected.kind == kWorldFootActorAnchorOgreKindCpu ? WorldMapFootActorWeaponKindCpu::Anchor
            : WorldMapFootActorWeaponKindCpu::None;
        const auto& weapon = actor.weapon;
        const auto& placement = weapon.placement;
        const int expectedItem = expectedWeapon == WorldMapFootActorWeaponKindCpu::MeleeItem
            ? selected.meleeItemIndex : expectedWeapon == WorldMapFootActorWeaponKindCpu::RangedItem
                ? selected.rangedItemIndex : -1;
        if (placement.kind != expectedWeapon || placement.itemIndex != expectedItem)
            throw std::runtime_error("WorldMap FootActors weapon route differs from original equipment.");
        add(placement.kind); add(placement.itemIndex);
        if (expectedWeapon == WorldMapFootActorWeaponKindCpu::None)
        {
            if (weapon.itemGeometry || weapon.anchorGeometry || weapon.originalObject79j)
                throw std::runtime_error("Unarmed FootActor contains substituted weapon geometry.");
            continue;
        }
        matrix(placement.world);
        if(!weapon.originalObject79j || !SameOriginalObjectMaterializationCpu41(*weapon.originalObject79j,
            CaptureWorldFootActorFreshOverrideCpu79j(DirectX::XMLoadFloat4x4(&placement.world))))
            throw std::runtime_error("Equipped rig weapon lost its complete fresh override Object.");
        VisitOriginalObjectMaterializationCpu41(*weapon.originalObject79j,add);
        if (expectedWeapon == WorldMapFootActorWeaponKindCpu::Anchor)
        {
            if (weapon.itemGeometry || !weapon.anchorGeometry || !weapon.anchorGeometry->contentHash)
                throw std::runtime_error("FootActor anchor lacks its actual producer.");
            add(weapon.anchorGeometry->contentHash);
        }
        else
        {
            const int fallback = expectedWeapon == WorldMapFootActorWeaponKindCpu::MeleeItem ? -2 : -3;
            if (weapon.anchorGeometry || !weapon.itemGeometry || !weapon.itemGeometry->contentHash ||
                expectedItem < 0 || expectedItem >= 80 ||
                weapon.itemGeometry->key.first != WorldPickupLootMeshCpu::ItemDisplay ||
                (weapon.itemGeometry->key.second != expectedItem && weapon.itemGeometry->key.second != fallback))
                throw std::runtime_error("FootActor weapon geometry differs from its display producer.");
            add(weapon.itemGeometry->key.first); add(weapon.itemGeometry->key.second);
            add(weapon.itemGeometry->contentHash);
        }
    }
    if (frame.footShots.size() != frame.visitedFootShotCount ||
        ((!frame.selection.interactionGate || deck) && (frame.visitedFootShotCount || !frame.footShots.empty())))
        throw std::runtime_error("WorldMap FootShots traversal is incomplete or escaped its gate.");
    add(frame.visitedFootShotCount);
    for (std::size_t ordinal = 0; ordinal < frame.footShots.size(); ++ordinal)
    {
        const auto& original = frame.footShots[ordinal];
        const auto& p = original.placement;
        const auto kind = !original.arrow ? WorldFootShotMeshCpu::Firearm
            : original.enemy ? WorldFootShotMeshCpu::EnemyArrow : WorldFootShotMeshCpu::PlayerArrow;
        if (original.sourceOrdinal != ordinal || p.kind != kind || !original.geometry ||
            original.geometry->kind != kind || !original.geometry->mesh || !original.geometry->mesh->contentHash ||
            p.ember.has_value() != original.explosiveArrow)
            throw std::runtime_error("WorldMap FootShot differs from its actual ordered producer.");
        add(ordinal); add(original.arrow); add(original.enemy); add(original.explosiveArrow); add(kind);
        add(original.geometry->mesh->contentHash);
        const auto transform = [&add](const WorldFootActorNonOverrideCpu& placement) {
            if (placement.worldOverride)
                throw std::runtime_error("WorldMap FootShot cannot introduce a world override.");
            for (const auto& v : {placement.position,placement.rotation,placement.scale})
            {
                if (!std::isfinite(v.x) || !std::isfinite(v.y) || !std::isfinite(v.z))
                    throw std::runtime_error("WorldMap FootShot transform is nonfinite.");
                add(v.x); add(v.y); add(v.z);
            }
            if (placement.scale.x <= 0 || placement.scale.y <= 0 || placement.scale.z <= 0)
                throw std::runtime_error("WorldMap FootShot scale is invalid.");
        };
        transform(p.shot);
        const auto fullShot79h=[&](const auto& placement,const auto& full) {
            if(!SameOriginalObjectMaterializationCpu41(full,CaptureWorldFootShotObjectCpu79h(placement)))
                throw std::runtime_error("FootShot lost its complete original scalar producer.");
            VisitOriginalObjectMaterializationCpu41(full,add);
        };
        fullShot79h(p.shot,p.shotObject79h);
        if(bool(p.ember)!=bool(p.emberObject79h))throw std::runtime_error("FootShot original ember Object presence changed.");
        if (p.ember)
        {
            if (!original.emberGeometry || original.emberGeometry->kind != WorldFootActorCueKindCpu::HitSpark ||
                !original.emberGeometry->mesh || !original.emberGeometry->mesh->contentHash)
                throw std::runtime_error("WorldMap FootShot explosive ember lost its actual HitSpark producer.");
            add(original.emberGeometry->mesh->contentHash);
            transform(*p.ember);
            fullShot79h(*p.ember,*p.emberObject79h);
        }
        else if (original.emberGeometry) throw std::runtime_error("Non-explosive FootShot contains an ember substitute.");
    }
    return hash ? hash : 1;
}

// Relative pre-water main order: follow-grapple prefix, animal, legacy base
// then original opaque/alpha cues inline, limbs/weapon/held rock, or rig
// parts/item. Fifth callback argument selects original straight-alpha state.
// Late additive warning/soft-lock cues remain outside this main emitter.
template<class Emit>
inline void EmitWorldMapFootActorMainMeshesCpu(const WorldMapFootActorBodyCpu& actor, Emit&& emit)
{
    for (const auto& segment : actor.grapple)
        EmitWorldFootActorFullMainCpu79j(segment.geometry->mesh,256u * 1024u,&segment.placement,segment.originalObject79j,emit);
    for (const auto& cue : actor.navalWindMagePrefix)
        EmitWorldFootActorMainCueCpu79i(cue,emit);
    if (actor.animal)
        EmitWorldFootActorFullMainCpu79j(actor.animal->geometry->mesh,256u * 1024u,&actor.animal->placement,actor.animal->originalObject79j,emit);
    if (actor.legacyBody)
        EmitWorldFootActorFullMainCpu79j(actor.legacyBody->geometry->mesh,WorldFootActorPrimitivePayloadLimitCpu(actor.legacyBody->placement.kind),
            &actor.legacyBody->placement,actor.legacyBody->originalObject79j,emit);
    for (const auto& cue : actor.legacyCues)
        if (WorldFootActorCueUsesMainPassCpu(cue.placement))
            EmitWorldFootActorMainCueCpu79i(cue,emit);
    for (const auto& limb : actor.legacyGenericLimbs)
        EmitWorldFootActorFullMainCpu79j(limb.geometry->mesh,256u * 1024u,&limb.placement,limb.originalObject79j,emit);
    if (actor.legacyGenericWeapon)
        EmitWorldFootActorFullMainCpu79j(actor.legacyGenericWeapon->geometry,4u * 1024u * 1024u,
            &actor.legacyGenericWeapon->placement,actor.legacyGenericWeapon->originalObject79j,emit);
    for (const auto& limb : actor.legacyTrollLimbs)
        EmitWorldFootActorFullMainCpu79j(limb.geometry->mesh,256u * 1024u,&limb.placement,limb.originalObject79j,emit);
    if (actor.legacyTrollWeapon)
        EmitWorldFootActorFullMainCpu79j(actor.legacyTrollWeapon->geometry,4u * 1024u * 1024u,
            &actor.legacyTrollWeapon->placement,actor.legacyTrollWeapon->originalObject79j,emit);
    if (actor.legacyTrollHeldRock)
        EmitWorldFootActorFullMainCpu79j(actor.legacyTrollHeldRock->geometry->mesh,256u * 1024u,
            &actor.legacyTrollHeldRock->placement,actor.legacyTrollHeldRock->originalObject79j,emit);
    if (!WorldMapFootActorHasBodyCpu(actor.route)) return;
    for (std::size_t i=0;i<actor.parts.size();++i)
        EmitWorldFootActorFullMainCpu79j(actor.geometry->parts[actor.parts[i].shapeIndex],256u * 1024u,nullptr,
            actor.originalBodyObjects79k[i],emit);
    for (const auto& cue : actor.rigCues)
        if (WorldFootActorCueUsesMainPassCpu(cue.placement))
            EmitWorldFootActorMainCueCpu79i(cue,emit);
    const auto& weapon = actor.weapon;
    if (weapon.anchorGeometry)
        EmitWorldFootActorFullMainCpu79j(weapon.anchorGeometry,1024u * 1024u,nullptr,weapon.originalObject79j.value(),emit);
    else if (weapon.itemGeometry)
        EmitWorldFootActorFullMainCpu79j(weapon.itemGeometry,4u * 1024u * 1024u,nullptr,weapon.originalObject79j.value(),emit);
}
template<class Emit>
inline void EmitWorldMapFootActorMainFrameMeshesCpu(const WorldMapFootActorBodyFrameCpu& frame, Emit&& emit)
{
    for (const auto& actor : frame.actors) EmitWorldMapFootActorMainMeshesCpu(actor,emit);
    for (const auto& shot : frame.footShots) EmitWorldFootShotOriginalMeshesCpu(shot,emit);
}
} // namespace PirateRender

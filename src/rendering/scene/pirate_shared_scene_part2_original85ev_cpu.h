#pragma once
#include <cstddef>
#include <cstdint>
#include <tuple>
#include <vector>
namespace PirateSharedScenePart2Original85evCpu
{
enum class Target : std::uint8_t
{
    TavernTable,MusicStage,FirearmShot,PlayerShot,EnemyShot,HitEffect,
    ShipFoam,ShipRipple,ShipSpraySheet,ShipImpactWater,ShipImpactStream,
    ShipSprayStream,ShipSprayDroplet,ShipSprayMist,ShipSideRibbon,WeaponTrail,
    DeckFire,DeckSmoke,MerchantCharacter,MerchantCubeRig,Captain,CaptainArm,
    CaptainCubeRig,EnemyCubeRig,MonsterCubeRig,MonsterPreview,EnemyCrew,
    Troll,TrollArm,TrollLeg,TrollBerserkEye,TrollShockwave,TrollSweepTrail,
    AnchorBlade,MonsterSpell,MonsterTidePool,FirstPersonHeavyTrail,
    FirstPersonThrustTrail,FirstPersonGuardFlash,TrainingDummy,Unpublished
};
using Label=std::tuple<Target,std::size_t,std::size_t>;
inline constexpr std::size_t kActualPart2PairCount=247;
inline std::vector<Label> OriginalPublicationOrder()
{
    std::vector<Label> result;
    const auto one=[&](Target t,std::size_t i=0,std::size_t j=0){result.emplace_back(t,i,j);};
    for(auto t:{Target::TavernTable,Target::MusicStage,Target::FirearmShot,Target::PlayerShot,
        Target::EnemyShot,Target::HitEffect,Target::ShipFoam,Target::ShipRipple,Target::ShipSpraySheet})one(t);
    for(std::size_t i=0;i<3;++i)one(Target::ShipImpactWater,i);
    for(auto t:{Target::ShipImpactStream,Target::ShipSprayStream,Target::ShipSprayDroplet,Target::ShipSprayMist})one(t);
    for(std::size_t i=0;i<2;++i)one(Target::ShipSideRibbon,i);
    for(std::size_t i=0;i<96;++i)one(Target::WeaponTrail,i);
    one(Target::DeckFire);one(Target::DeckSmoke);one(Target::MerchantCharacter);
    for(std::size_t i=0;i<16;++i)one(Target::MerchantCubeRig,i);
    one(Target::Captain);one(Target::CaptainArm);
    for(auto t:{Target::CaptainCubeRig,Target::EnemyCubeRig})for(std::size_t i=0;i<16;++i)one(t,i);
    for(std::size_t i=0;i<6;++i) {
        for(std::size_t j=0;j<10;++j)one(Target::MonsterCubeRig,i,j);
        one(Target::MonsterPreview,i);
    }
    for(auto t:{Target::EnemyCrew,Target::Troll,Target::TrollArm,Target::TrollLeg,Target::TrollBerserkEye,
        Target::TrollShockwave,Target::TrollSweepTrail,Target::AnchorBlade,Target::MonsterSpell,
        Target::MonsterTidePool,Target::FirstPersonHeavyTrail,Target::FirstPersonThrustTrail,
        Target::FirstPersonGuardFlash,Target::TrainingDummy})one(t);
    return result;
}
}

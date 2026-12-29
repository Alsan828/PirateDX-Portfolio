#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <stdexcept>

namespace PirateRender
{
// A read-only original choice identity, never a replacement GameState or an
// instruction to create/finish a battle. Actual transaction functions below
// still recheck current gameplay/crew/ledger rules at their original caller.
enum class OriginalNavalChoiceKindCpu : std::uint8_t {None,Sighting,Victory};
struct OriginalNavalChoiceSourceCpu
{
    bool captured=false,battleActive=false,merchant=false,choiceOpen=false;
    bool battleWon=false,scuttling=false,formalSession=false,testSession=false;
    OriginalNavalChoiceKindCpu kind=OriginalNavalChoiceKindCpu::None;
    std::uint32_t worldSeed=0,encounterSerial=0,formalEncounter=0,pendingSeed=0;
    std::uint64_t characterSceneEpoch=0;
    float simulationTime=0,daylightTime=0;
    float sightingTimer=0,sightingDuration=0,preparationTimer=0,openingDistance=0;
    std::int32_t battlePhase=0,pendingTier=0,pendingEnemyCount=0,namedCaptain=-1;
};
template<class GameQueries>
inline OriginalNavalChoiceSourceCpu ProduceOriginalNavalChoiceSourceCpu(const GameQueries& game)
{
    using Phase=typename GameQueries::PhaseType;
    using Faction=typename GameQueries::FactionType;
    const auto& state=game.CurrentState(); // actual original state, not copied
    OriginalNavalChoiceSourceCpu source;
    source.captured=true;source.worldSeed=state.worldSeed;source.characterSceneEpoch=game.CharacterSceneEpoch();
    source.simulationTime=state.timeSeconds;source.daylightTime=game.ClockSeconds();
    source.battleActive=state.shipBattleActive;source.battlePhase=static_cast<std::int32_t>(state.shipBattlePhase);
    source.merchant=state.seaEncounter.pending.faction==Faction::Merchant;
    source.choiceOpen=state.seaEncounter.choiceOpen;source.battleWon=state.shipBattleWon;
    source.scuttling=state.shipBattleScuttling;source.formalSession=game.FormalSession();
    source.testSession=game.TestSession();source.encounterSerial=state.seaEncounter.encounterSerial;
    source.formalEncounter=game.FormalEncounter();source.pendingSeed=state.seaEncounter.pending.seed;
    source.pendingTier=state.seaEncounter.pending.tier;source.pendingEnemyCount=state.seaEncounter.pending.enemyCount;
    source.namedCaptain=state.seaEncounter.pending.namedCaptainIndex;
    source.sightingTimer=state.seaEncounter.sightingTimer;source.sightingDuration=state.seaEncounter.sightingDuration;
    source.preparationTimer=state.seaEncounter.preparationTimer;source.openingDistance=state.seaEncounter.pending.openingDistance;
    // Exact original keyboard predicates and order, not the passive HUD flag.
    if(state.shipBattleActive&&state.shipBattlePhase==Phase::Sighting)
        source.kind=OriginalNavalChoiceKindCpu::Sighting;
    else if(game.VictoryChoiceOpen())source.kind=OriginalNavalChoiceKindCpu::Victory;
    return source;
}
inline std::uint64_t OriginalNavalChoiceSignatureCpu(const OriginalNavalChoiceSourceCpu& source)
{
    if(!source.captured||!source.worldSeed||!std::isfinite(source.simulationTime)||!std::isfinite(source.daylightTime)||
        !std::isfinite(source.sightingTimer)||!std::isfinite(source.sightingDuration)||
        !std::isfinite(source.preparationTimer)||!std::isfinite(source.openingDistance)||
        source.battlePhase<0||source.battlePhase>6||source.pendingTier<0||source.pendingTier>4||
        source.pendingEnemyCount<0||source.pendingEnemyCount>2||source.namedCaptain<-1||
        static_cast<unsigned>(source.kind)>2||
        (source.kind==OriginalNavalChoiceKindCpu::Sighting&&(!source.battleActive||source.battlePhase!=1))||
        (source.kind==OriginalNavalChoiceKindCpu::Victory&&(!source.battleActive||source.battlePhase!=6||source.scuttling||source.testSession)))
        throw std::runtime_error("Original naval choice lost its actual current encounter identity.");
    std::uint64_t hash=14695981039346656037ull;
    const auto value=[&](const auto& item) {
        const auto* bytes=reinterpret_cast<const unsigned char*>(&item);
        for(std::size_t i=0;i<sizeof(item);++i){hash^=bytes[i];hash*=1099511628211ull;}
    };
    value(source.captured);value(source.battleActive);value(source.merchant);value(source.choiceOpen);
    value(source.battleWon);value(source.scuttling);value(source.formalSession);value(source.testSession);value(source.kind);
    value(source.worldSeed);value(source.encounterSerial);value(source.formalEncounter);value(source.pendingSeed);
    value(source.characterSceneEpoch);value(source.simulationTime);value(source.daylightTime);value(source.battlePhase);
    value(source.pendingTier);value(source.pendingEnemyCount);value(source.namedCaptain);
    value(source.sightingTimer);value(source.sightingDuration);value(source.preparationTimer);value(source.openingDistance);
    return hash?hash:1;
}
}

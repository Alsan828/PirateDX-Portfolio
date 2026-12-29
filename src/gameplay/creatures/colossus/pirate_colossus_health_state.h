#pragma once
#include "pirate_colossus_test_state.h"
#include "gameplay/creatures/sky_ravager/pirate_sky_ravager_state.h"
#include <cstdint>

namespace PirateColossusHealth
{
enum class Kind { None,Leviathan,SkyRavager };
inline constexpr int LeviathanMaximum=1000,SkyRavagerMaximum=1000;
struct State {int health=0,maximum=0,lastDamage=0;std::uint64_t hits=0;};
inline State sea{},sky{};
inline bool sessionReady=false;
inline Kind pendingDefeat=Kind::None;
inline Kind CurrentKind()
{
    return PirateSkyRavager::OwnsPlayer()?Kind::SkyRavager:
        PirateColossusTest::OwnsPlayer()?Kind::Leviathan:Kind::None;
}
inline State& For(Kind kind){return kind==Kind::SkyRavager?sky:sea;}
inline void ResetSession()
{
    sea={LeviathanMaximum,LeviathanMaximum,0,0};
    sky={SkyRavagerMaximum,SkyRavagerMaximum,0,0};
    pendingDefeat=Kind::None;sessionReady=true;
}
inline void EndSession(){sessionReady=false;pendingDefeat=Kind::None;}
inline bool DefeatPending(){return pendingDefeat!=Kind::None;}
inline bool CanUseSea(){return sessionReady && sea.health>0;}
inline bool CanUseSky(){return sessionReady && sky.health>0;}
inline int Health(){const auto k=CurrentKind();return sessionReady&&k!=Kind::None?For(k).health:0;}
inline int MaxHealth(){const auto k=CurrentKind();return sessionReady&&k!=Kind::None?For(k).maximum:0;}
inline const char* Name()
{return CurrentKind()==Kind::SkyRavager?"SKY RAVAGER":"LEVIATHAN";}
}

void ResolvePlayerColossusDefeat();
void BeginPlayerColossusContactFrame(float dt);

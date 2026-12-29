#pragma once
// Existing FoodBarrel/Galley/Hammock effects, shared by stations and cabin UI.
// Caller owns availability, action duration and cooldown; this is one synchronous
// resource commit, not a fake hidden station or a second inventory.
inline bool ApplyShipLifeService(ShipStationKind kind,int crewIndex)
{
    if(crewIndex< -1||crewIndex>=ActiveCrewCount())return false;
    CrewMember* member=crewIndex>=0?&g_game.crewMembers[static_cast<size_t>(crewIndex)]:nullptr;
    if(member&&member->needsTownRecovery)return false;
    switch(kind)
    {
    case ShipStationKind::Galley:
        if(g_game.ship.fish<=0)return false;
        --g_game.ship.fish;++g_game.ship.food;
        if(member){member->morale=Clamp01(member->morale+.06f);member->fatigue=Clamp01(member->fatigue+.03f);}
        else g_game.playerMorale=Clamp01(g_game.playerMorale+.06f);
        return true;
    case ShipStationKind::FoodBarrel:
        if(g_game.ship.food<=0)return false;
        --g_game.ship.food;
        if(member){member->hunger=Clamp01(member->hunger+.48f);member->morale=Clamp01(member->morale+.05f);}
        else{g_game.playerHunger=Clamp01(g_game.playerHunger+.48f);
            g_game.playerHealth=std::min(g_game.playerMaxHealth,g_game.playerHealth+4);}
        return true;
    case ShipStationKind::Hammock:
        if(member){member->fatigue=std::max(0.0f,member->fatigue-.36f);member->morale=Clamp01(member->morale+.04f);}
        else{g_game.stamina=Clamp01(g_game.stamina+.35f);g_game.playerMorale=Clamp01(g_game.playerMorale+.08f);}
        return true;
    default:return false;
    }
}

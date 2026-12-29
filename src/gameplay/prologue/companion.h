#pragma once
// Included inside PiratePrologue::Cove after the landing helpers. Reserve the last two crew visuals.
inline int CrewSlot(int i) { return int(g_crewCubeRigMeshes.size())-2+i; }
inline CharacterAppearance MateLook(int i){
    return i==0 ? CharacterAppearance{2,0,1,2} : CharacterAppearance{3,0,4,0};
}
inline void PrepareEscorts()
{
    if(!g_renderer.device)return;
    for(int i=0;i<2;++i){
        const int slot=CrewSlot(i);
        if(slot<ActiveCrewCount())continue;
        auto& member=g_game.crewMembers[static_cast<size_t>(slot)];
        member.appearance=MateLook(i);
        RebuildCrewCharacterMesh(slot);
    }
}
// Choose again each tick. World streaming and kills can invalidate unit indices.
inline int FindThreat(const Escort& mate){
    if(Stage()!=4 || route.shrineOpen || !mate.visible)return -1;
    int result=-1;
    float best=26.f;
    for(int i=0;i<int(g_game.footUnits.size());++i){
        const auto& enemy=g_game.footUnits[i];
        if(!enemy.alive || enemy.team!=UnitTeam::Enemy ||
           (enemy.kind!=FootUnitKind::Pirate && enemy.kind!=FootUnitKind::PirateGunner))continue;
        if(Length2D(enemy.position,g_game.captainPosition)>19.f)continue;
        // Finish a committed gesture before choosing a closer opponent.
        if(i==route.foe && route.swing>=0.f && route.swing<.39f)return i;
        const float d=Length2D(enemy.position,mate.feet)-(i==route.foe?1.25f:0.f);
        if(d<best){result=i;best=d;}
    }
    return result;
}
inline void FollowEscorts(float dt)
{
    const auto captain=g_game.captainPosition;
    if(dt<=0)return;
    if(!IsWorldIslandWalk() || g_game.activeWorldIslandIndex!=route.island){
        auto& waiting=route.escorts[0];
        waiting.pace=waiting.vx=waiting.vz=0.f;
        route.foe=-1;route.swing=-1.f;
        return;
    }
    const auto outer=OnPier(0.f),inner=OnPier(1.f);
    const float stride=Length2D(captain,route.priorFeet);
    if(!route.tracking || stride>10.f){
        route.travelYaw=g_game.captainYaw;
        route.escorts={};
        route.tracking=true;
        route.foe=-1;
    }else if(stride>.001f || (Auto() && Stage()==5 && Elapsed()>7.6f && Elapsed()<10.f)){
        // Joe turns toward the west path during his warning. Give him
        // room to go around Bell before Bell starts the return run.
        const auto goal=stride>.001f?captain:Homeward();
        const float heading=stride>.001f?
            std::atan2(captain.x-route.priorFeet.x,captain.z-route.priorFeet.z):
            std::atan2(goal.x-captain.x,goal.z-captain.z);
        const float gain=1.f-std::exp(-(stride>.001f?17.f:2.6f)*dt);
        route.travelYaw=WrapAngle(route.travelYaw+std::clamp(gain*WrapAngle(heading-route.travelYaw),-4.f*dt,4.f*dt));
    }
    route.priorFeet=captain;
    auto& mate=route.escorts[0];
    const bool home=Stage()==5;
    const float spread=SmoothStep01(Clamp01((captain.z-inner.z)/(home?7.8f:3.f)));
    const float s=std::sin(route.travelYaw),c=std::cos(route.travelYaw);
    const float trailZ=captain.z+(home?1.12f:-1.35f);
    if(!mate.visible && trailZ<outer.z+.08f)return;
    // Single file on the boards. On the trail let Joe scout the open
    // flank instead of walking just behind the following camera. Lead
    // includes the distance the velocity filter loses at walking speed.
    const float age=Stage()==3 && route.tracksAt>=0?Total()-route.tracksAt:-1.f;
    const bool atTracks=age>=0.f && age<3.55f &&
        std::abs(captain.x-2.1f)<2.5f && captain.z<365.6f;
    float width=1.08f,lead=-.44f,face=route.travelYaw;
    if(Auto() && age>=0.f){
        const float slow=PirateGullhook::Ramp(381.f,399.f,captain.z);
        width=1.01f+.19f*slow;
        lead=1.26f-.38f*PirateGullhook::Ramp(3.55f,7.3f,age)-.66f*slow;
    }else if(Auto() && Stage()==4 && route.shrineOpen){
        const float arrive=PirateGullhook::Ramp(451.f,459.f,captain.z);
        width=1.13f;
        lead=.81f-.77f*arrive;
        face+=.42f*arrive;
    }else if(Auto() && home){
        const float depart=PirateGullhook::Ramp(7.6f,10.f,Elapsed());
        width=1.13f-.13f*depart-.18f*PirateGullhook::Ramp(4.6f,5.6f,Elapsed())*(1.f-depart);
        lead=.04f+1.04f*depart;
        face+=(1.12f-.52f*PirateGullhook::Ramp(6.5f,7.26f,Elapsed()))*(1.f-depart);
    }
    float x=outer.x+(captain.x-c*width+s*lead-outer.x)*spread;
    float z=std::max(outer.z+.08f,trailZ+(captain.z+s*width+c*lead-trailZ)*spread);
    if(atTracks || (Auto() && Stage()==3 && age<0.f)){
        const float approach=atTracks?1.f:PirateGullhook::Ramp(360.9f,363.f,captain.z);
        x+=(1.04f-x)*approach; z+=(364.28f-z)*approach;
    }
    const int foe=FindThreat(mate);
    if(foe!=route.foe){
        if(Review())WriteRuntimeDiagnostic("prologue_joe",foe<0?"follow":"pursue");
        route.foe=foe;
        route.swing=-1;
    }
    route.recovery=std::max(0.f,route.recovery-dt);
    if(foe>=0){
        const auto e=g_game.footUnits[foe].position;
        const float dist=std::max(.01f,Length2D(e,captain));
        // Stay off Bell's line of approach. Stop on the near flank.
        x=e.x-(.86f*(e.z-captain.z)+.49f*(e.x-captain.x))/dist;
        z=e.z+(.86f*(e.x-captain.x)-.49f*(e.z-captain.z))/dist;
    }
    XMFLOAT3 target{x,0,z};
    // Large player warps reset tracking above. Ordinary changes of enemy
    // or heading must never teleport the escort across the clearing.
    const bool placed=!mate.visible;
    const auto before=mate.feet;
    if(placed){
        mate.feet=target;
        mate.vx=mate.vz=0.f;
        mate.yaw=route.travelYaw;
        mate.visible=true;
    }
    const float d=Length2D(mate.feet,target);
    // Limit acceleration in world space. A change of flank or a 180-degree
    // turn should spend momentum before the feet accelerate in a new direction.
    const bool anchored=foe>=0 && route.swing>=.06f && route.swing<.39f &&
        Length2D(mate.feet,g_game.footUnits[foe].position)<1.48f;
    const float desired=anchored?0.f:std::clamp((d-.065f)*5.65f,0.f,foe>=0?4.4f:5.4f);
    const float gain=desired/std::max(d,.001f);
    const float ax=(x-mate.feet.x)*gain-mate.vx,az=(z-mate.feet.z)*gain-mate.vz;
    const float brake=(ax*mate.vx+az*mate.vz)<0.f?22.f:14.f;
    const float mix=std::min(1.f,brake*dt/std::max(.0001f,std::sqrt(ax*ax+az*az)));
    mate.vx+=ax*mix;mate.vz+=az*mix;
    const float budget=dt*std::sqrt(mate.vx*mate.vx+mate.vz*mate.vz);
    if(!placed){
        const float duration=dt*std::min(1.f,d/std::max(.0001f,budget));
        mate.feet.x+=mate.vx*duration;mate.feet.z+=mate.vz*duration;
        const float gap=Length2D(mate.feet,captain);
        if(gap<.62f && spread>.75f && foe<0){
            const float push=std::min(.62f-gap,3.2f*dt);
            mate.feet.x+=push*(gap>.001f?(mate.feet.x-captain.x)/gap:-c);
            mate.feet.z+=push*(gap>.001f?(mate.feet.z-captain.z)/gap:s);
        }
    }
    if(mate.feet.z<=inner.z && std::abs(mate.feet.x-outer.x)<1.4f){
        const auto rail=OnPier(Clamp01((mate.feet.z-outer.z)/(inner.z-outer.z)));
        // Correct across the plank continuously, never warp a body width.
        mate.feet.x+=std::clamp(rail.x-mate.feet.x,-1.4f*dt,1.4f*dt);
        mate.feet.y=rail.y;mate.feet.z=rail.z;
    }else{
        mate.feet=Point(mate.feet.x,mate.feet.z);
        if(mate.feet.y<.02f && spread>.5f){
            const auto from=placed?captain:before;
            const float t=std::min(1.f,budget/std::max(.001f,Length2D(from,captain)));
            mate.feet=Point(from.x+(captain.x-from.x)*t,from.z+(captain.z-from.z)*t);
        }
    }
    const float actual=placed?0.f:Length2D(before,mate.feet)/dt;
    mate.pace=std::min(5.6f,actual);
    const auto look=foe>=0?g_game.footUnits[foe].position:target;
    float yaw=std::atan2(look.x-mate.feet.x,look.z-mate.feet.z);
    const float travel=mate.pace>.15f ?
        std::atan2(mate.feet.x-before.x,mate.feet.z-before.z):yaw;
    if(foe<0){
        const float settle=SmoothStep01(Clamp01((.58f-d)/.40f));
        yaw=travel+WrapAngle((atTracks?.91f:face)-travel)*settle;
    }else if(route.swing<0.f){
        yaw+=WrapAngle(travel-yaw)*SmoothStep01(Clamp01((d-.62f)/1.3f));
    }
    float turn=WrapAngle(yaw-mate.yaw)*(1.f-std::exp(-(foe<0?11.f:19.f)*dt));
    mate.yaw=WrapAngle(mate.yaw+std::clamp(turn,-7.f*dt,7.f*dt));
    GullhookArt::TrackMate(before,mate.feet,mate.yaw,mate.pace,dt,placed,mate.phase);
    if(foe<0)return;
    const float range=Length2D(mate.feet,look);
    if(route.swing<0 && route.recovery<=0 && range<1.32f){
        route.swing=0;
        route.recovery=1.28f;
        route.strikeDone=false;
    }
    if(route.swing>=0){
        route.swing+=dt;
        if(!route.strikeDone && route.swing>=.30f){
            route.strikeDone=true;
            if(range<1.58f && std::abs(WrapAngle(yaw-mate.yaw))<.82f){
                DamageFootUnit(size_t(foe),6,mate.feet,.18f);
                if(Review())WriteRuntimeDiagnostic("prologue_joe","hit");
            }
        }
        if(route.swing>=.62f)route.swing=-1;
    }
}

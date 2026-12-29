#pragma once

// Included in the game TU after the voyage, camera and flying form definitions.
// Only the weather sources are authored here. The normal regional field still
// computes cloud mass, surface wind, rain, lightning, wave energy and shadows.
namespace PiratePrologue {
namespace Cinema {
struct Session {
    bool live=false;
    uint32_t seed=0;
    int count=0, preset=0;
    bool manual=false, voyageClock=false;
    float transition=0, offset=0, clock=0;
    std::array<float,kDebugWeatherPresetCount> weights{}, source{};
    std::array<WeatherBlob,kMaxWeatherBlobs> cells{};
    float frontSeconds=0;
    float thunderDelay=0, nextThunder=0;
    bool firstFlash=false,followJoe=false;
    uint32_t seenFlash=0;
    float closingYaw=0, closingPitch=0, closingDistance=0, closingFov=0;
};
inline Session run;
inline float Curve(float x) { return SmoothStep01(Clamp01(x)); }

// Reserve three quest cells on this voyage. Keep Verdant's slot outside the
// range so the normal side-quest update cannot recycle the incoming front.
inline void Bank(int index, WeatherBlobType type, XMFLOAT2 center, float radius, float core,
                 WeatherBlobIntensityProfile p, float weight)
{
    auto& b=g_game.weatherBlobs[index];
    b={};
    b.type=type;
    b.questAnchored=true;
    b.center=center;
    b.windDirection={-.92f,.392f};
    b.radius=b.matureRadius=radius;
    b.innerRadius=radius*core;
    b.matureInnerRatio=core;
    b.lifecycleWeight=weight;
    b.lifecyclePhase01=.5f;
    b.matureIntensity=p;
    b.rain=p.rain; b.wind=p.wind; b.wave=p.wave; b.fog=p.fog;
    b.cloudDarkness=p.cloudDarkness; b.lightning=p.lightning; b.storm=p.storm;
}

inline void Front(int stage)
{
    const float approach=Curve(run.frontSeconds/36.f);
    const float clearing=stage>=9 ? 1.f : stage==8 ? Curve((Elapsed()-1.75f)/21.f) : 0.f;
    // The northern rain bank is visible from departure. Its southern edge
    // gradually wets the approach; a change of course or a skipped crossing
    // samples the same spatial field. No convection before the shrine.
    static_assert(kVerdantQuestWeatherBlobIndex>=3);
    g_game.weatherBlobCount=3;
    Bank(0,WeatherBlobType::StrongWindZone,{55.f,-105.f},315.f,.25f,
         {0.f,.32f,.39f,.06f,.43f,0.f,0.f},.79f);
    // The lower deck outlives the rain. Breaks between its tops still
    // reveal the ocean. All cloud shapes use the voyage weather field.
    Bank(1,WeatherBlobType::RainCloud,{-295.f,-1580.f+1380.f*clearing},
         1450.f+2390.f*clearing,.47f+.22f*clearing,
         {.02f+.23f*clearing,.23f,.32f,.07f,.47f+.46f*clearing,0.f,0.f},.69f+.30f*clearing);
    // The charged core spreads out of the existing shower. Keep the same
    // mature field and high-altitude clearing as the original naval route.
    const float charge=stage<6?0.f:Curve(run.frontSeconds/15.f)*
        (stage==6 && story.fromShore?Curve((Elapsed()-4.f)/12.f):1.f);
    // Allow the shower to build after pickup and the squall to reach full
    // density by departure. Waves and lightning keep their authored timing.
    const float landfall=Curve((run.frontSeconds-9.f)/25.f);
    const float damp=stage<=4?0.f:stage==5?.573f*Anchorage::rain():
        1.f-(1.f-.573f*Anchorage::rain())*Anchorage::weight();
    Bank(2,WeatherBlobType::StormCloud,
         {-10.f-30.f*approach-545.f*clearing,546.f-474.f*approach+320.f*clearing},
         655.f+725.f*approach,.47f-.04f*approach,
         {(.61f+.13f*approach)*damp,.34f+(.19f+.42f*approach)*damp,.27f+(.05f+.66f*approach)*damp,
           .021f+.097f*landfall+.148f*Anchorage::mist()*Anchorage::weight(),
          .72f+.15f*landfall,.94f*charge,charge},
         (.91f+.07f*approach)*(1.f-.60f*clearing));
}

inline void ShrineThunder(float dt)
{
    auto& r=run;
    if(!g_game.debugCloudLightningEnabled || g_game.debugCloudLightningDensity<=0.f){
        r.thunderDelay=0.f;
        return;
    }
    if(!r.firstFlash && Elapsed()>=.42f) {
        // The first deliberate strike happens offshore. Subsequent flashes
        // use the existing regional scheduler.
        for(auto& e:g_game.lightningEvents)if(!e.active) {
            e={}; e.active=true;
            e.worldPosition={-52.f,86.f};
            e.duration=.90f; e.intensity=1.23f;
            e.seed=(++g_game.lightningEventCounter)*0x9e3779b9u+0x7f4a7c15u;
            g_game.lightningLastStrikePosition=e.worldPosition;
            g_game.lightningLastStrikeValid=true;
            r.firstFlash=true;
            if(Review())WriteRuntimeDiagnostic("prologue_weather","first lightning offshore");
            break;
        }
    }
    // The generic thunder scheduler only runs for painted cloud layouts.
    // Use its prepared clip here without mutating the editor's state.
    if(r.firstFlash && r.seenFlash!=g_game.lightningEventCounter) {
        r.seenFlash=g_game.lightningEventCounter;
        if(Elapsed()>=r.nextThunder) {
            r.thunderDelay=r.nextThunder==0.f ? 1.15f : 1.9f;
            r.nextThunder=Elapsed()+11.f;
        }
    }
    if(r.thunderDelay>0.f) {
        r.thunderDelay-=dt;
        if(r.thunderDelay<=0.f) {
            if(ExplosionSfxEnabled())
                PlayExplosionSfxLayerNow(CloudThunder::path,6.f,.56f*g_game.masterVolume,true,true);
            if(Review())WriteRuntimeDiagnostic("prologue_weather","thunder cue");
        }
    }
}

inline void Publish()
{
    ++g_game.weatherRevision;
    g_game.weatherFieldForceImmediate=true;
    g_game.weatherFieldUpdateAccumulator=0;
    RebuildWeatherField();
    g_game.currentWeatherBlend=g_game.targetWeatherBlend=TargetWeatherBlobBlend();
    g_game.windDirection=OceanWindDirection(GameClockSeconds());
    g_game.windStrength=Clamp01(g_game.currentWeatherBlend.wind);
    g_game.localEnvironment.initialized=false;
    UpdateLocalEnvironmentState(0.f);
    g_game.stormOcean=ResolveStormOceanParams(g_game.timeSeconds);
}

inline void Opening()
{
    if(g_game.mode!=PlayerMode::ShipSteering || PirateGraphics::flyCamera.enabled)return;
    // Move from just ahead of the bow down the starboard side, then rise
    // clear of the stern and settle at the normal helm camera distance.
    const float t=Elapsed();
    const float pass=Curve(t/14.5f), rise=Curve((t-6.f)/13.f), join=Curve((t-13.f)/7.f);
    const float side=(ShipHullWaterlineHalfWidth(g_ownShipHullKind)+5.8f)*(1.f-join);
    const float bow=ShipHullBow(g_ownShipHullKind)+6.f;
    const float aft=std::min(ShipHullStern(g_ownShipHullKind)-4.f,-11.f);
    const float along=(bow+(aft-bow)*pass)*(1.f-join)-9.4f*g_game.shipChaseZoom*join;
    XMFLOAT3 eye=ShipLocalToWorld({side,0,along},g_game.shipPosition,g_game.shipYaw);
    const float surface=ShipPhysicsWaveHeightAt(eye.x,eye.z,g_game.timeSeconds);
    const float low=std::max(.90f+surface*.32f,surface+.59f);
    const XMFLOAT3 deck=ShipVisualLocalToWorld({0,kDeckGroundY,0},g_game.shipPosition,g_game.shipYaw);
    eye.y=low+(deck.y+4.8f*g_game.shipChaseZoom-low)*rise;
    const float aimForward=2.7f*(1.f-pass);
    g_game.camera.position=eye;
    g_game.camera.yaw=g_game.shipYaw+std::atan2(-side,aimForward-along);
    g_game.camera.pitch=.055f+.055f*std::sin(pass*DirectX::XM_PI)-.255f*rise;
}

// The attract route is free to leave the wheel. Manual control always
// retains the standard camera, zoom, look input and collision behaviour.
inline void Survey()
{
    const float t=Elapsed();
    auto& cam=g_game.camera;
    const auto ship=g_game.shipPosition;
    const auto captain=g_game.captainPosition;
    // Short cuts on the automatic route only. Take positions from the same
    // local deck support as the performers, including the ship's heave.
    const auto deckShot=[&](int role,float side,float along,float glide){
        const auto ref=role==2?ShipVisualLocalToWorld(ShipHelmLocalPosition(),ship,g_game.shipYaw):Cove::DeckPost(role);
        const float k=role==0?.408f:role==1?.634f:.323f;
        cam.position=ShipLocalToWorld({k*side,(role==2?.66f:role==1?.604f:.67f)+glide*.037f,k*along},ref,g_game.shipYaw);
        story.shotTarget=ShipLocalToWorld({0,role==2?.59f:.56f,role==2?.158f:0.f},ref,g_game.shipYaw);
        story.directedView=true;
    };
    if(Stage()==1){
        if(t>=5.55f && t<9.38f){
            const float u=Curve((t-5.55f)/3.83f);
            deckShot(0,.59f-.15f*u,-1.48f+.12f*u,u);return;
        }
        if(t>=9.38f && t<11.65f){deckShot(2,1.73f,2.45f,Curve((t-9.38f)/2.27f));return;}
        if(t>=11.65f && t<14.74f){deckShot(0,.31f,-1.34f,Curve((t-11.65f)/3.09f));return;}
        if(t>=14.74f && t<17.32f){deckShot(1,-.47f,.68f,Curve((t-14.74f)/2.58f));return;}
        if(t>=17.32f && t<21.61f){
            const float u=Curve((t-17.32f)/4.29f);
            deckShot(0,.49f+.14f*u,-1.42f+.08f*u,u);return;
        }
    }
    const auto frame=[&](XMFLOAT3 eye,XMFLOAT3 aim,float lens){
        cam.position=eye;story.shotTarget=aim;
        story.directedView=true;story.shotFov=lens;
    };
    const auto sail=[&](float x,float y,float z,float dx,float dy,float dz,float lens){
        auto eye=ShipLocalToWorld({x,0,z},ship,g_game.shipYaw);
        eye.y=y+.15f*ShipPhysicsWaveHeightAt(eye.x,eye.z,g_game.timeSeconds);
        auto aim=ShipLocalToWorld({dx,0,dz},ship,g_game.shipYaw);
        aim.y=dy;
        frame(eye,aim,lens);
    };
    if(Stage()==1 && t>=21.61f && t<41.62f){
        if(t<30.9f){
            const float u=Curve((t-21.61f)/9.29f);
            sail(7.8f+4.3f*u,1.12f+1.31f*u,9.f-9.f*u,0,2.28f,.16f,51.f);return;
        }
        const float u=Curve((t-30.9f)/10.72f);
        sail(14.f+4.f*u,4.1f+3.5f*u,-10.f+6.f*u,0,3.3f,1.44f,46.f);return;
    }
    if(Stage()==1 && t>=41.62f && t<58.8f){
        if(t<45.22f)deckShot(0,.15f,-1.51f,Curve((t-41.62f)/3.6f));
        else if(t<49.42f)deckShot(2,1.72f,2.57f,Curve((t-45.22f)/4.2f));
        else if(t<53.78f)deckShot(0,.43f,-1.32f,Curve((t-49.42f)/4.36f));
        else {const float u=Curve((t-53.78f)/5.02f);deckShot(1,-.81f+.13f*u,.49f+.11f*u,u);}
        return;
    }
    if((Stage()==1 && t>=58.8f) || (Stage()==2 && t<4.85f)){
        float u=Curve(((Stage()==1?t-58.8f:t+11.2f))/16.05f);
        sail(9.f-3.8f*u,3.72f-1.92f*u,13.5f-2.4f*u,0,2.28f,1.75f,47.f);return;
    }
    if(Stage()==2 && t<9.1f){
        const float u=Curve((t-4.85f)/4.25f);
        deckShot(0,1.35f+.31f*u,.83f-.33f*u,u);return;
    }
    if(Stage()==2 && t<16.14f){
        const float u=Curve((t-9.1f)/7.04f);
        sail(2.85f+.94f*u,3.48f+3.35f*u,1.f+4.6f*u,.47f,10.34f+.48f*u,73.f,29.5f-5.2f*u);return;
    }
    if(Stage()==2 && t<21.1f){deckShot(1,-.55f,.7f,Curve((t-16.14f)/4.96f));return;}
    if(Stage()==2 && t<26.7f){
        const float u=Curve((t-21.1f)/5.6f);
        sail(10.95f-2.2f*u,6.2f+3.1f*u,-19.1f-3.2f*u,2.2f,3.8f,5.5f+4.6f*u,39.f);return;
    }
    if(Stage()==2 && t<41.05f){
        if(t<33.1f)deckShot(2,1.87f,2.63f,Curve((t-26.7f)/6.4f));
        else if(t>=35.35f && t<38.07f)deckShot(0,.45f,-1.43f,Curve((t-35.35f)/2.72f));
        else deckShot(1,-.73f,.5f,Curve((t-33.1f)/7.95f));
        return;
    }
    if(Stage()==2 && t<51.55f){
        const float u=Curve((t-41.05f)/10.5f);
        sail(-8.f-4.f*u,1.48f+3.9f*u,12.f-20.f*u,0,3.54f,1.66f,47.f);return;
    }
    if(Stage()==3 && t<14.54f && !Cove::route.ashore){
        // Cut before the deck-walk transfer. The second reply stays on
        // Joe through the hand flourish, then Lora calls after them.
        if(t<3.81f)deckShot(1,-.66f,.62f,Curve(t/3.81f));
        else if(t<6.04f)deckShot(2,1.61f,2.6f,Curve((t-3.81f)/2.23f));
        else if(t<8.29f)deckShot(0,.24f,-1.46f,Curve((t-6.04f)/2.25f));
        else if(t<9.69f && !Cove::route.berthed)deckShot(2,1.69f,2.37f,Curve((t-8.29f)/1.4f));
        else if(t<13.01f)deckShot(0,.43f,-1.38f,Curve((t-9.69f)/3.32f));
        else deckShot(1,-.56f,.61f,Curve((t-13.01f)/1.53f));
        return;
    }
    if(Stage()==3 && Cove::route.tracksAt>=0){
        const float age=Total()-Cove::route.tracksAt;
        if(age>.31f && age<6.38f){
            // Cut on the reaching arm, after Joe's reply. Hold through
            // the brush of the fingertip and cut back on Bell's recovery.
            if(age>1.257f && age<2.135f){
                const float f=Curve((age-1.257f)/.878f);
                const auto patch=Cove::Point(2.09f,363.185f);
                frame({patch.x+.607f-.041f*f,patch.y+.464f-.035f*f,patch.z+.248f-.082f*f},
                      {patch.x-.028f,patch.y+.051f-.018f*f,patch.z+.021f*f},22.9f);
                return;
            }
            // Start just beyond the two prints. Keep the hand, the trail
            // and Joe on a single diagonal. Rise with Bell and lead the turn.
            const float kneel=Curve((age-.75f)/.81f)*(1.f-Curve((age-2.02f)/1.12f));
            const float rise=Curve((age-1.99f)/1.87f),glide=Curve((age-.75f)/5.63f);
            const float walk=std::max(0.f,captain.z-363.f);
            const auto trail=Cove::Point(2.f-.044f*walk,363.f+walk);
            frame({trail.x+1.361f-.076f*kneel+.235f*rise,trail.y+.522f-.086f*kneel+.374f*rise,
                   trail.z+.782f-.411f*glide},
                  {trail.x-.34f,trail.y+.302f-.096f*kneel+.083f*rise,
                   trail.z+.457f+.108f*glide},39.4f+2.2f*rise);
            return;
        }
    }
    if(Stage()==5 && Cove::route.hailAt>=0){
        const float age=Total()-Cove::route.hailAt;
        if(age<5.62f){
            const float u=Curve(age/5.62f);
            deckShot(1,-.34f+.21f*u,-1.12f+.18f*u,u);
            return;
        }
    }
    if(Stage()==1){
        const float u=Curve(t/5.55f);
        sail(4.3f+3.5f*u,5.4f-1.1f*u,-12.5f+2.1f*u,0,2.46f,1.05f,52.f);
    } else if(Stage()==2 || (Stage()==3 && !Cove::route.berthed)){
        const float u=Curve((Stage()==2?t-51.55f:6.45f+t)/15.1f);
        sail(10.6f-3.5f*u,8.3f-4.6f*u,-13.2f+5.3f*u,1.6f,1.94f,5.f,46.f);
    } else if(Stage()==3 && Cove::route.berthed && !Cove::route.ashore){
        const float u=Curve(Cove::route.boardingWait/5.f);
        frame({8.7f-1.8f*u,2.6f+.73f*u,354.f+2.5f*u},{.55f,1.69f,349.8f+1.54f*u},48.f);
    } else if((Stage()==3 || Stage()==5) && (Cove::route.crossing>=0.f ||
               (Stage()==3 && (Cove::route.tracksAt<0.f || Total()-Cove::route.tracksAt<=.75f)))){
        // Continue the side shot past the last plank. Cutting behind Bell
        // here would put the second walker right inside the lens.
        const float u=Curve(Cove::route.crossing>=0.f?Cove::route.crossing:1.f);
        const float dir=Stage()==3?1.f:-1.f;
        // Aim between the walkers, who pass the piles in single file.
        frame({captain.x+3.13f+.52f*u,captain.y+1.45f,captain.z-dir*(1.96f-.98f*u)},
              {captain.x,captain.y+.45f,captain.z-dir*(Cove::route.crossing>=0.f?.74f:.54f)},40.f);
    } else if(Stage()==3){
        const float camp=Curve((captain.z-383.f)/16.f);
        const float drift=Curve((captain.z-365.f)/22.f);
        frame({captain.x+.58f-1.46f*drift,captain.y+1.05f+.53f*camp,captain.z-2.02f-.57f*camp},
              {captain.x-.51f,captain.y+.48f+.20f*camp,captain.z+.52f+.28f*camp},42.f+3.f*camp);
    } else if(Stage()==4 && !Cove::route.shrineOpen){
        if(run.followJoe && Cove::route.escorts[0].visible){
            const auto j=Cove::route.escorts[0].feet;
            const float pan=Curve((t-5.35f)/5.2f);
            frame({j.x+2.61f,j.y+1.24f-.21f*pan,j.z-1.69f+.68f*pan},
                  {j.x+.12f,j.y+.43f,j.z+.55f},40.f);
        }else{
            const float u=Curve((captain.z-402.f)/6.f);
            frame({captain.x+1.16f+.76f*u,captain.y+1.44f+.20f*u,captain.z-2.38f+.51f*u},
                  {captain.x-.38f,captain.y+.44f,captain.z+.78f},44.f);
        }
    } else if(Stage()==4 && captain.z>=434.f && captain.z<443.f){
        const float pan=Curve((captain.z-434.f)/9.f);
        const auto rock=Cove::Point(0.f,475.f);
        frame({-6.1f+3.4f*pan,rock.y+12.6f+1.65f*pan,451.f+3.f*pan},{rock.x,rock.y+14.65f,rock.z},49.f);
    } else if(Stage()==4){
        const float climb=Curve((captain.z-426.f)/6.f)*(1.f-Curve((captain.z-450.f)/7.f));
        const float reveal=Curve((Cove::route.shrineWait-.55f)/6.95f);
        const auto altar=Cove::Shrine();
        const auto mix=[](float a,float b,float u){return a+(b-a)*u;};
        frame({captain.x-.18f-.91f*reveal,captain.y+1.02f+.91f*reveal,captain.z-2.55f+2.94f*reveal},
              {mix(captain.x-.48f,altar.x,reveal),mix(captain.y+.555f+.146f*climb,altar.y+1.85f,reveal),
               mix(captain.z+.52f,altar.z,reveal)},42.f-1.5f*reveal);
    } else if(Stage()==5 && t<10.f){
        if(t<7.92f){
            // Match the held speaking mark until Joe has cleared the line.
            const auto j=Auto()?XMFLOAT3{captain.x-1.039f,captain.y,captain.z+.04f}:Cove::route.escorts[0].feet;
            const float move=Curve((t-4.8f)/3.12f);
            const auto focus=TideCompass::Mix(j,captain,.513f-.049f*move);
            frame({focus.x-.158f+.359f*move,focus.y+.616f+.026f*move,focus.z+1.463f-.121f*move},
                  {focus.x,focus.y+.546f,focus.z},36.3f);return;
        }
        const float pan=Curve((t-7.92f)/2.08f);
        frame({-10.5f-1.6f*pan,18.1f+1.2f*pan,446.f-6.f*pan},
              {ship.x,3.4f,ship.z},46.f);
    } else if(Stage()==5){
        const float turn=Curve((424.f-captain.z)/47.f);
        const float close=Curve((381.f-captain.z)/18.f);
        // The west column stands at (-5.9,450.5). Stay west until
        // both travellers clear it, then follow the beachward tangent.
        const float west=1.f-Curve((t-15.0f)/4.4f);
        frame({captain.x+1.78f-2.39f*turn-3.29f*west,captain.y+1.52f+.51f*close+.3f*west,captain.z+2.75f},
              {captain.x+.38f+.51f*turn,captain.y+.35f+.24f*close,captain.z-.69f},45.f);
    } else if(Stage()==6) {
        // The two ships arrive on opposite sides. Preserve the screen
        // direction when the closest simulation target changes or founders.
        const int cue=BattleCue();
        const float beat=t-Blockade::run.beat;
        if(cue==67 && beat<2.46f){
            deckShot(1,-.64f,.61f,Curve(beat/2.46f));return;
        }
        if(cue==67 && beat>4.73f && beat<6.83f){
            deckShot(0,.33f,-1.4f,Curve((beat-4.73f)/2.1f));return;
        }
        if(cue==62 && beat<3.26f){
            if(beat<1.74f)deckShot(0,.47f,-1.44f,Curve(beat/1.74f));
            else deckShot(2,1.87f,2.37f,Curve((beat-1.74f)/1.52f));
            return;
        }
        if(cue==60){
            // Heading out of the inlet. A water-level tracking shot followed
            // by a clear horizon before the two smaller sails appear.
            const float u=Curve(t/10.f);
            if(t<10.f)sail(11.3f+2.8f*u,3.65f+1.84f*u,6.8f-11.5f*u,0.f,3.05f,1.5f,44.f);
            else{
                const float v=Curve((t-10.f)/14.5f);
                sail(6.8f-6.f*v,6.5f+5.3f*v,-12.f-6.f*v,0.f,2.9f,3.85f+4.87f*v,44.f+7.f*v);
            }
        }else if(cue==67 && g_game.enemyShipCount>=2){
            const float u=Curve(beat/10.f);
            const auto left=g_game.enemyShips[0].worldPosition;
            const auto right=g_game.enemyShips[1].worldPosition;
            const auto lead=ShipVisualWorldToLocal({(left.x+right.x)*.5f,0,(left.z+right.z)*.5f},ship,g_game.shipYaw);
            const float width=Length2D(left,right);
            const float range=std::max(17.f,width*.673f-std::max(0.f,lead.z)*.81f);
            sail(1.8f-3.6f*u,12.3f+14.6f*u,-range,lead.x*.5f,3.6f,
                4.5f+std::max(lead.z,0.f)*.38f,55.f+4.f*u);
        }else if(cue==61 || cue==62){
            // Time the reverse angles to the incoming wake, not to the
            // current HUD focus. Projectiles can outlive the lock.
            auto& d=Tidebreak::duel;
            const float clock=d.time*(37.f/31.5f);
            const auto cut=[&](int who,float begin,float duration,float across,float along,
                               float rise,float move,float lift,float target,float fov){
                const auto other=g_game.enemyShips[who].worldPosition;
                const float yaw=std::atan2(other.x-ship.x,other.z-ship.z);
                const float r=Length2D(ship,other);
                const float u=Curve((clock-begin)/duration);
                const float side=(who?.98f:-.98f);
                const float jolts=.034f*d.kick*std::sin(43.f*clock)+.084f*d.shock*std::sin(32.f*clock);
                auto eye=ShipLocalToWorld({side*(across+move*u),0.f,along*r},ship,yaw);
                eye.y=std::max(rise+lift*u,ShipPhysicsWaveHeightAt(eye.x,eye.z,g_game.timeSeconds)+1.92f);
                auto aim=ShipLocalToWorld({0.f,0.f,target*r},ship,yaw);
                aim.y=3.16f+jolts;
                frame(eye,aim,fov);
            };
            if(clock<4.5f)cut(0,0.f,4.5f,12.f,-.42f,9.3f,-3.4f,-2.2f,.33f,53.f);
            else if(clock<9.54f)cut(1,4.5f,5.04f,21.f,-.39f,15.1f,-8.5f,-8.7f,.27f,57.f);
            else if(clock<12.95f)cut(1,9.54f,3.41f,12.f,1.33f,4.1f,-3.7f,2.4f,.82f,53.f);
            else if(clock<16.81f)cut(0,12.95f,3.86f,16.f,-.43f,7.26f,-2.1f,3.2f,.32f,53.f);
            else if(clock<22.82f)cut(1,16.81f,6.01f,14.f,-.47f,11.2f,3.f,-6.84f,.33f,53.f);
            else if(clock<25.42f)cut(1,22.82f,2.6f,9.f,1.45f,6.3f,3.f,-2.f,.61f,51.f);
            else if(clock<29.92f)cut(0,25.42f,4.5f,12.f,1.36f,6.3f,2.36f,1.9f,.92f,49.f);
            else if(clock<33.58f)cut(1,29.92f,3.66f,15.f,-.41f,11.8f,-3.8f,-4.1f,.43f,52.f);
            else if(clock<36.4f)cut(1,33.58f,2.82f,14.f,1.34f,6.62f,-2.95f,-2.83f,.92f,45.f);
            else{
                const float u=Curve((clock-36.4f)/4.f);
                sail(-11.f-4.f*u,4.6f+2.4f*u,6.9f+2.7f*u,0.f,3.27f,0.f,49.f);
            }
        }
    }
}
// Frame the flagship from inside the rain curtain, then cut back to a
// two-shot on the first flash. Use the direction of the actual enemy, even
// if the helmsman left the approach line during the patrol encounter.
inline void Broadside(int cue)
{
    const auto ship=g_game.shipPosition;
    auto enemy=ShipLocalToWorld({38.f,0,22.f},ship,g_game.shipYaw);
    if(g_game.enemyShipCount>0 && g_game.enemyShips[0].active)
        enemy=g_game.enemyShips[0].worldPosition;
    const float yaw=std::atan2(enemy.x-ship.x,enemy.z-ship.z);
    const float age=std::max(0.f,WreckAge());
    const float sink=Curve((age-.75f)/4.2f);
    const float recoil=std::max(0.f,1.f-age/.85f)*(cue==65?1.f:0.f);
    const auto look=[&](XMFLOAT3 eye,const XMFLOAT3& aim){
        auto& cam=g_game.camera;
        eye.y=std::max(eye.y,ShipPhysicsWaveHeightAt(eye.x,eye.z,g_game.timeSeconds)+1.7f);
        cam.position=eye;
        cam.yaw=std::atan2(aim.x-eye.x,aim.z-eye.z)+recoil*.013f*std::sin(35.f*age);
        cam.pitch=std::atan2(aim.y-eye.y,std::max(1.f,Length2D(eye,aim)))+recoil*.022f*std::sin(27.f*age);
    };
    if(cue==63 && Auto() && Elapsed()-Blockade::run.beat>=5.55f){
        const float u=Curve((Elapsed()-Blockade::run.beat-5.55f)/2.45f);
        const auto helm=ShipVisualLocalToWorld(ShipHelmLocalPosition(),ship,g_game.shipYaw);
        const auto aim=ShipLocalToWorld({0,.58f-.059f*u,.12f},helm,g_game.shipYaw);
        const auto eye=ShipLocalToWorld({.71f-.069f*u,.65f,.705f-.12f*u},helm,g_game.shipYaw);
        auto& c=g_game.camera;c.position=eye;story.shotTarget=aim;story.directedView=true;story.shotFov=46.f;
        c.yaw=std::atan2(aim.x-eye.x,aim.z-eye.z);
        c.pitch=std::atan2(aim.y-eye.y,Length2D(eye,aim));return;
    }
    if(cue==63 && Auto() && Elapsed()-Blockade::run.beat>=3.4f && Elapsed()-Blockade::run.beat<5.55f){
        for(const auto& captain:g_game.footUnits)if(captain.gullhookFlagCaptain && captain.alive && captain.navalFrameShip>0){
            const float u=Curve((Elapsed()-Blockade::run.beat-3.4f)/3.1f);
            const auto p=captain.position;
            const auto eye=ShipLocalToWorld({-.234f+.133f*u,.522f-.063f*u,.872f-.065f*u},p,captain.yaw);
            const auto aim=ShipLocalToWorld({-.011f-.048f*u,.454f-.021f*u,.022f},p,captain.yaw);
            auto& c=g_game.camera;c.position=eye;
            story.shotTarget=aim;story.directedView=true;story.shotFov=28.87f;
            c.yaw=std::atan2(aim.x-eye.x,aim.z-eye.z);
            c.pitch=std::atan2(aim.y-eye.y,Length2D(eye,aim));
            return;
        }
    }
    if(cue==63) {
        // A low view of the broadside makes the size change legible.
        const float drift=std::sin(Elapsed()*.36f);
        auto eye=ShipLocalToWorld({6.8f+drift*4.f,0,-21.f},enemy,yaw);
        eye.y=5.5f+.6f*drift;
        look(eye,{enemy.x,6.4f,enemy.z});
        return;
    }
    auto eye=ShipLocalToWorld({10.f-3.f*sink,0,-15.5f+6.f*sink},ship,yaw);
    eye.y=10.2f-5.4f*sink;
    auto aim=ShipLocalToWorld({0,0,9.f-6.f*sink},ship,yaw);
    aim.y=3.9f-2.4f*sink;
    look(eye,aim);
}

// Included inside PiratePrologue::Cinema after the actor cameras have been
// published. Their seed, movement, heading and orbit inputs remain untouched.
inline void FormReveal()
{
    if(!Auto())return;
    auto& camera=PirateGraphics::flyCamera;
    if(!camera.enabled || !camera.initialized || !camera.seedReady)return;
    namespace Sea=PirateColossusTest;
    namespace Sky=PirateSkyRavager;
    const bool sea=Stage()==7 && story.rescued && Sea::OwnsPlayer() &&
        Sea::Model::ready && Sea::Control::cameraReady;
    const bool sky=Stage()==8 && Sky::OwnsPlayer() &&
        Sky::Model::ready && Sky::Control::cameraReady;
    if(!sea && !sky)return;

    float mix,azimuth,radius,height;
    XMFLOAT3 focus;
    if(sea){
        // Read the face in profile during the first roar. Unwind around the
        // head, not through it. The normal view has sole ownership by 7.7 s.
        const float age=Elapsed()-story.rescuedAt;
        if(age<0.f || age>=7.7f || Sea::Beam::aimBlend>.0001f)return;
        mix=1.f-Curve((age-.32f)/7.38f);
        azimuth=2.04f*mix;
        focus=Sea::Control::cameraFocus;
        focus.y-=.060f*Sea::Model::length*mix;
        radius=.62f*Sea::Model::length;
        height=-.027f*Sea::Model::length;
    }else{
        // Move in alongside the silhouette while traversing the cloud bank.
        // Fade at actual altitude, leaving a delayed takeoff and the title
        // orbit in the flight controller's ordinary world-space view.
        const float altitude=Sky::Model::root.y;
        if(altitude<=32.f || altitude>=1160.f)return;
        mix=Curve((altitude-32.f)/230.f)*(1.f-Curve((altitude-916.f)/244.f));
        azimuth=.94f*mix;
        focus=Sky::Model::Add(Sky::Model::cameraTarget,
                             Sky::Model::Mul(Sky::Control::velocity,.09f*(1.f-mix)));
        // Keep the head in front of the densest part of the cloud instead
        // of tracking the full length of the trailing particles.
        radius=.51f*Sky::Model::length;
        height=-.084f*Sky::Model::length;
    }
    if(mix<=0.f)return;
    const auto& src=camera.seed;
    const float x=src.position[0]-focus.x,z=src.position[2]-focus.z;
    const float distance=std::hypot(x,z);
    if(distance<.01f)return;
    const float arm=distance+(radius-distance)*mix;
    const float cs=std::cos(azimuth),sn=std::sin(azimuth);
    XMFLOAT3 eye{focus.x+(x*cs+z*sn)*(arm/distance),
                 src.position[1]+(focus.y+height-src.position[1])*mix,
                 focus.z+(z*cs-x*sn)*(arm/distance)};
    if(sea){
        const float surf=Sea::Contacts::AmbientHeight(eye);
        if(std::isfinite(surf))eye.y=std::max(eye.y,surf+4.f);
        Sea::viewPosition=eye;
    }else Sky::viewPosition=eye;
    // Keep the controller's screen-space roar response over this framing.
    const float yawFx=sea ? camera.pose.yaw-src.yaw : 0.f;
    const float pitchFx=sea ? camera.pose.pitch-src.pitch : 0.f;
    camera.pose.position={eye.x,eye.y,eye.z};
    camera.pose.yaw=std::atan2(focus.x-eye.x,focus.z-eye.z)+yawFx;
    camera.pose.pitch=std::atan2(focus.y-eye.y,arm)+pitchFx;
}

inline void Closing()
{
    namespace Sky=PirateSkyRavager;
    auto& camera=PirateGraphics::flyCamera;
    if(!Sky::active || !Sky::Model::ready || !camera.enabled || !camera.initialized)return;
    // Interpolate on an orbit, never through the creature. Leave the sky
    // clear for the end title by framing the flying form below centre.
    const float t=Curve(Elapsed()/(Auto()?12.f:8.f));
    const float from=run.closingYaw;
    const float yaw=from+std::remainder(Sky::Control::heading+.64f-from,DirectX::XM_2PI)*t;
    const float pitch=run.closingPitch+(.175f-run.closingPitch)*t;
    const float distance=Sky::Model::length*(run.closingDistance+(3.15f-run.closingDistance)*t);
    const auto target=Sky::Model::cameraTarget;
    const auto eye=Sky::Model::Add(target,{-distance*std::sin(yaw)*std::cos(pitch),
        distance*std::sin(pitch),-distance*std::cos(yaw)*std::cos(pitch)});
    camera.pose.position={eye.x,eye.y,eye.z};
    camera.pose.yaw=yaw;
    camera.pose.pitch=-pitch+.17f*t;
    camera.pose.fov=run.closingFov+(58.f-run.closingFov)*t;
    camera.seed=camera.pose;
    Sky::viewPosition=eye;
    Sky::viewReady=true;
}
}

inline void LookHome(){
    using namespace Passage;
    auto& cam=PirateGraphics::flyCamera;
    if(!cam.enabled || !cam.initialized || !crew.rider[0].valid)return;
    const bool sky=Flying();
    if(!sky&&!Sea::OwnsPlayer())return;
    const V seat=Mid();
    const float time=Elapsed();
    const float yaw=sky?Sky::Control::heading:Sea::Model::heading;
    auto shot=[&](V eye,V target,float fov,float amount=1.f){
        if(amount<=0.f)return;
        V source{cam.pose.position[0],cam.pose.position[1],cam.pose.position[2]};
        const float heading=std::atan2(target.x-eye.x,target.z-eye.z);
        const float tilt=std::atan2(target.y-eye.y,std::max(.001f,Length2D(target,eye)));
        eye=Mix(source,eye,amount);
        cam.pose.position={eye.x,eye.y,eye.z};
        cam.pose.yaw=WrapAngle(cam.pose.yaw+WrapAngle(heading-cam.pose.yaw)*amount);
        cam.pose.pitch+=(tilt-cam.pose.pitch)*amount;
        cam.pose.fov+=(fov-cam.pose.fov)*amount;
        if(sky)Sky::viewPosition=eye;else Sea::viewPosition=eye;
        if(!sky && Stage()==7 && Review() && !Immersion() && Crest()<3.58f &&
            TownEnvironmentFlag(L"PIRATEDX_STUDIO_KINESIS",false)){
            static std::ofstream output=[](){
                wchar_t path[2048]{},saved[2048]{};
                const auto a=GetEnvironmentVariableW(L"PIRATEDX_UI_VALIDATION_DIRECTORY",path,2048);
                const auto b=GetEnvironmentVariableW(L"PIRATEDX_SAVE_DIRECTORY",saved,2048);
                if(a && a<2048 && a==b && std::wstring(path)==saved &&
                   std::wstring(path).find(L"ui_validation")!=std::wstring::npos)
                    return std::ofstream(std::filesystem::path(path)/L"brio.lens",std::ios::binary);
                return std::ofstream();
            }();
            if(output.is_open() && output){
                const float stamp[]={Elapsed(),Total(),Crest(),eye.x,eye.y,eye.z,
                    target.x,target.y,target.z,cam.pose.yaw,cam.pose.pitch,cam.pose.fov,amount};
                output.write(reinterpret_cast<const char*>(stamp),sizeof(stamp));
            }
        }
    };
    auto watch=[&](V arm,V aim,float fov,float mix=1.f){
        const auto& root=Plate(sky);
        auto attached=[&](V delta){
            V v;
            XMStoreFloat3(&v,XMVector3TransformNormal(XMLoadFloat3(&delta),XMLoadFloat4x4(&root)));
            return Shift(seat,v,1.f/(sky?Sky::Model::length:Sea::Model::length));
        };
        shot(attached(arm),attached(aim),fov,mix);
    };
    // The same reverse angle follows the giant's eye on both routes.
    // Face the flagship the lookout stands on. The player and both crew
    // members stay on the near side of the cut, even on a late activation.
    if(!sky && Witness::part() && Nightwatch::Enabled() && Crest()>=Witness::end &&
       Crest()<Witness::homeEnd()){
        const auto enemy=Blockade::run.sinking;
        const float towards=std::atan2(enemy.x-seat.x,enemy.z-seat.z);
        const float push=Fade(Crest(),4.693f,6.585f);
        const float wide=Fade(Crest(),5.88f,8.92f);
        const V arm={-17.1f+1.16f*push-4.41f*wide,
                       10.32f-.84f*push+2.04f*wide,-10.5f+.92f*push-4.01f*wide};
        const auto focus=Mix(Shift(seat,{0,-2.1f,0}),Shift(enemy,{0,2.f,0}),.417f+.039f*wide);
        shot(Local(seat,arm,towards),focus,50.2f-1.62f*push+2.61f*wide);
        if(Review() && story.witnessReady){
            char line[184];
            std::snprintf(line,sizeof line,"age=%.4f auto=%d before=%.2f reach=%.2f angle=%.4f",
                 Crest(),int(Auto()),Witness::end,Length2D(enemy,seat),towards);
            WriteRuntimeDiagnostic("player_reverse",line);
        }
        story.witnessReady=false;
        return;
    }
    // Work in the head plate's axes, in world distances. The support can
    // heave and bank without the eyes disappearing through the edge of a cut.
    // Keep the wider geographical views before and after each exchange.
    if(Auto() && Nightwatch::Enabled()){
        const auto axes=RidgeAxes(Plate(sky));
        auto close=[&](V arm,V aim,float fov){
            auto along=[&](V delta){
                V distance;
                XMStoreFloat3(&distance,XMVector3TransformNormal(XMLoadFloat3(&delta),axes));
                return Shift(seat,distance);
            };
            shot(along(arm),along(aim),fov);
        };
        const float age=sky?ChangeAge():Crest();
        if(!sky && Stage()==7 && !story.returnBegan && age>=Witness::reply && age<8.64f){
            if(age<7.032f){
                const float u=Fade(age,5.944f,7.152f);
                close({.956f-.119f*u,.253f-.042f*u,1.869f-.114f*u},
                      {-.032f-.071f*u,.169f+.014f*u,1.057f+.055f*u},21.71f-.639f*u);
            }else{
                const float u=Fade(age,6.743f,8.928f);
                close({.647f-.15f*u,.34f-.101f*u,.368f-.047f*u},
                      {.136f+.048f*u,.172f+.024f*u,-.405f+.028f*u},27.93f-.77f*u);
            }
            return;
        }
        if(!sky && Stage()==7 && story.returnBegan){
            const float a=time-story.surfAt;
            if(a>3.292f && a<6.684f){
                const float u=Fade(a,3.292f,6.684f);
                close({2.475f-.235f*u,.496f+.161f*u,1.204f+.198f*u},
                      {.017f+.007f*u,.051f,.211f-.037f*u},34.19f-.41f*u);
                return;
            }
            if(a>6.684f && a<8.574f){
                const float u=Fade(a,6.684f,8.574f);
                close({.495f+.269f*u,.258f-.137f*u,1.948f+.141f*u},
                    {-.054f,.129f,1.072f},27.4f);
                return;
            }
            if(a>10.472f && a<12.064f){
                const float u=Fade(a,10.472f,12.064f);
                close({.806f+.086f*u,.32f,.512f+.109f*u},{.079f,.122f,-.377f},28.1f);
                return;
            }
        }
        if(sky && story.sunAt<0.f){
            const float rise=story.takeoffAt<0.f?-1.f:time-story.takeoffAt;
            if(rise>=1.604f && rise<3.731f){
                const float u=Fade(rise,1.604f,3.731f);
                close({.156f+.013f*u,1.184f-.04f*u,1.879f-.009f*u},
                      {-.067f+.108f*u,-.115f+.196f*u,.631f+.216f*u},33.31f-.415f*u);
                return;
            }
            if(age>8.993f && age<11.936f){
                const float u=Fade(age,8.993f,11.936f);
                close({.726f+.199f*u,.241f+.142f*u,.549f+.049f*u},
                    {.008f,.089f,-.328f},27.8f);
                return;
            }
        }
        if(sky && story.sunAt>=0.f){
            const float t=time-story.sunAt;
            if(t>=0.f && t<2.487f){
                const float u=Fade(t,0.f,2.487f);
                // Travel beside the ridge. Looking across the centre line lets
                // the raised plate cut through the projected silhouette of the arm.
                close({.803f-.010f*u,.561f-.011f*u,1.915f-.012f*u},
                     {-.173f+.132f*u,-.057f+.098f*u,.634f+.193f*u},34.92f+1.51f*u);
                return;
            }
            if(t>=2.487f && t<4.975f){
                const float u=Fade(t,2.487f,4.975f);
                close({.639f+.113f*u,.325f+.045f*u,.721f-.042f*u},{.029f,.059f,-.345f},29.51f);
                return;
            }
        }
    }
    if(!sky){
        const float age=Crest();
        if(Stage()==8 || story.returnBegan){
            const float wait=Stage()==8?13.f:time-story.surfAt;
            const float calm=Fade(wait,0,2.2f);
            if(wait<3.2f && Stage()==7){
                const V at=story.exitAim;
                const float towards=std::atan2(at.x-seat.x,at.z-seat.z);
                shot(Local(seat,{7.f+2.f*calm,4.8f,-10.f},towards),Local(seat,{0,.19f,4.f},towards),54.f);
            }else{
                const float arc=Fade(wait,3.2f,11.6f);
                watch({5.8f+6.6f*arc,3.27f+2.9f*arc,4.8f+2.9f*arc},{0,.14f,-.86f*arc},53.f);
            }
            return;
        }
        if(age<1.452f){
            const V top=Base();
            const float u=Fade(age,.012f,1.672f);
            const float r=Fade(age,.143f,1.561f);
            V eye=Local(top,{17.84f+15.62f*r,0.f,15.22f+3.29f*u},yaw);
            const float arc=Fade(age,.06f,1.2f);
            eye.y=4.44f+2.34f*u+(.454f+.784f*arc)*top.y;
            const float aimY=-1.14f-.09f*u+2.52f*Fade(age,.479f,.98f);
            const V look=Local(top,{0.f,aimY,7.56f-1.213f*u+2.6f*Fade(age,.234f,1.1f)},yaw);
            shot(eye,look,46.44f-1.22f*r);
            return;
        }
        if(age<Witness::start && Nightwatch::Enabled()){
            const auto axes=RidgeAxes(Plate(false));
            auto relative=[&](V delta){
                V v;
                XMStoreFloat3(&v,XMVector3TransformNormal(XMLoadFloat3(&delta),axes));
                return Shift(seat,v);
            };
            const float u=Fade(age,1.29f,2.57f);
            const V arm={2.954f-.199f*u,2.398f-.152f*u,2.436f-.2f*u};
            const V aim={.048f+.011f*u,-.078f,.167f+.024f*u};
            shot(relative(arm),relative(aim),28.72f+.23f*u);
            return;
        }
        if(age<2.12f){
            // Only after the breach, cut in to Joe and Lola bracing on Bell.
            const float push=Fade(age,1.361f,2.295f);
            watch({3.63f-.81f*push,3.39f-.38f*push,1.19f+.51f*push},
                  {0,.194f,.23f},45.8f-1.4f*push);
            return;
        }
        if(!Auto() && age>=13.16f && story.hullGoneAt<0){
            // Maintain shoulder clearance through aim, pulse and recovery.
            // Pivot on player orbit input. Never lock the lens to a selected ship.
            const auto origin=Sea::Beam::MouthPosition();
            const float yawAim=Sea::Control::orbitYaw+XM_PI;
            const float pitchAim=Sea::Control::orbitPitch;
            const float charge=Fade(Sea::Beam::aimBlend,0.f,.96f);
            const float follow=1.f-Fade(Sea::Control::orbitZoom,.52f,.92f);
            const float back=34.f-18.f*charge;
            const auto eye=Local(origin,{24.f-8.f*charge,15.f+back*std::sin(pitchAim),-back*std::cos(pitchAim)},yawAim);
            const auto focus=Local(origin,{-6.8f+5.6f*charge,-85.f*std::sin(pitchAim),85.f*std::cos(pitchAim)},yawAim);
            shot(eye,focus,53.f-11.f*charge,follow*(1.f-Fade(pitchAim,.89f,1.3f)));
            return;
        }
        if(Witness::deck() && Nightwatch::Enabled()){
            story.witnessReady=false;
            // One human-height nodal point throughout. First take the
            // lookout's eyeline, then cut lenses on the same axis. Set the
            // field of view by the visible span of the actual cornea.
            for(const auto& guard:g_game.footUnits){
                if(guard.team!=UnitTeam::Enemy || guard.gullhookFlagCaptain || !guard.alive ||
                   guard.navalFrameShip<=0)continue;
                const auto& orbit=Nightwatch::Anatomy::sea[2];
                const auto& origin=PirateLeviathanBaseModel::kPartBindOrigins[6];
                const auto plate=XMLoadFloat4x4(&Plate(false));
                auto place=[&](const V& pos){return Point(plate,Shift(pos,origin,-1.f));};
                const auto iris=place(orbit.iris);
                story.witnessEye=iris;
                story.witnessRim=place(Shift(orbit.iris,orbit.hinge,orbit.width));
                const float t=Witness::time(),u=Fade(t,.046f,.96f);
                const float breath=Witness::heave();
                const float azimuth=std::atan2(iris.x-guard.position.x,iris.z-guard.position.z);
                const V eye=Local(guard.position,{.211f+.036f*u,.488f+.016f*u,-.456f+.017f*u},azimuth);
                const float dist=XMVectorGetX(XMVector3Length(XMLoadFloat3(&iris)-XMLoadFloat3(&eye)));
                const float h=Length2D(iris,eye);
                const float lift=std::atan2(iris.y-eye.y,h);
                const float toward=Fade(t,.521f,1.524f);
                auto target=Local(eye,{h*(-.055f-.066f*toward),
                    h*std::tan(.055f+(lift-.254f)*u+.032f*breath),h},azimuth);
                float fov=48.4f-6.6f*toward;
                if(Witness::close()){
                    const float snap=Fade(t,1.401f,2.827f);
                    target=Local(iris,{-.191f+.101f*snap,.283f-.197f*snap,0.f},azimuth);
                    fov=XMConvertToDegrees(2.f*std::atan((2.412f-.681f*snap)/std::max(3.f,dist)));
                }
                shot(eye,target,fov);
                story.witnessReady=true;
                if(Review() && t>=story.witnessNext){
                    story.witnessNext=t+.108f;
                    char msg[427]{};
                    std::snprintf(msg,sizeof(msg),"age=%.3f t=%.3f deck=%.3f station=(%.2f %.2f %.2f) sailorYaw=%.3f azimuth=%.3f cam=(%.3f %.3f %.3f) pitch=%.3f fov=%.3f iris=(%.3f %.3f %.3f) distance=%.3f breath=%.3f lens=%d open=%.3f",
                        age,t,guard.position.y,guard.navalDeckLocal.x,guard.navalDeckLocal.y,guard.navalDeckLocal.z,guard.yaw,azimuth,eye.x,eye.y,eye.z,cam.pose.pitch,fov,
                        iris.x,iris.y,iris.z,dist,breath,int(Witness::close()),Nightwatch::Anatomy::Aperture(false,2,Total()));
                    WriteRuntimeDiagnostic("enemy_deck",msg);
                }
                return;
            }
        }
        if(age<Witness::end){
            const float sweep=Fade(age,2.12f,5.62f);
            const V aim=Local(Sea::Model::root,{0,26.2f,8.f},yaw);
            shot(Local(aim,{75.f+12.f*sweep,-9.2f+7.4f*sweep,52.f-36.f*sweep},yaw),aim,55.6f);
        }else if(age<8.64f){
            const float push=Fade(age,5.09f,8.64f);
            watch({7.4f+3.1f*push,6.1f+1.7f*push,2.3f+2.8f*push},{0,.12f,-.54f},54.f);
        }else if(story.hullGoneAt>=0.f){
            const auto enemy=story.exitAim;
            const float t=Fade(time-story.hullGoneAt,.06f,6.6f);
            const float view=std::atan2(enemy.x-seat.x,enemy.z-seat.z);
            if(time-story.hullGoneAt<2.2f){
                const auto focus=Mix(Shift(enemy,{0,4,0}),seat,.29f);
                shot(Local(enemy,{-45.f-12.f*t,19.f,58.f},view),focus,54.f);
            }else{
                auto aim=Mix(enemy,seat,.62f);
                aim.y+=5;
                shot(Local(enemy,{-80.f-8.f*t,23.f+17.f*t,50.f-36.f*t},view),aim,58.f);
            }
        }else{
            // The shoulder view tracks both ends of the live beam. An
            // opposing angle shows the relative size of the two ships.
            const auto enemy=Blockade::run.sinking;
            const float view=std::atan2(enemy.x-seat.x,enemy.z-seat.z);
            if(age>=10.84f && age<12.46f){
                for(const auto& enemyCaptain:g_game.footUnits){
                    if(!enemyCaptain.gullhookFlagCaptain || !enemyCaptain.alive ||
                        enemyCaptain.navalFrameShip<=0)continue;
                    const V head=Shift(enemyCaptain.position,{0,.437f,0});
                    // The sea camera has a 0.4 m near plane. Keep the entire
                    // moving hand in front of it even at full reach.
                    const float u=Fade(age,10.84f,12.46f);
                    const V eye=Local(head,{-.127f+.046f*u,-.078f-.047f*u,.872f-.072f*u},enemyCaptain.yaw);
                    const V look=Local(head,{-.055f-.038f*u,.019f-.011f*u,.038f},enemyCaptain.yaw);
                    shot(eye,look,30.92f);
                    return;
                }
            }
            if(age<14.5f){
                const float f=Fade(age,8.64f,14.5f);
                auto focus=Mix(seat,enemy,.63f);
                shot(Local(enemy,{43.f+26.f*f,12.f+6.f*f,48.f-39.f*f},view),focus,59.f);
            }else if(age<19.12f){
                const float drift=Fade(age,14.5f,19.12f);
                const auto focus=Mix(seat,enemy,.56f);
                shot(Local(seat,{-46.f-25.f*drift,14.f-6.f*drift,-18.f+39.f*drift},view),focus,59.f);
            }else if(age<21.82f){
                const auto at=Shift(enemy,{0,10.f,0});
                shot(Local(at,{19.f+8.f*Fade(age,19.12f,21.82f),-5.f,29.f},view),Mix(at,seat,.152f),58.f);
            }else{
                const float drift=Fade(age,21.82f,24.8f);
                shot(Local(enemy,{-46.f,19.f,41.f+17.f*drift},view),Mix(Shift(enemy,{0,4,0}),seat,.29f),54.f);
            }
        }
    }else{
        const float t=story.sunAt>=0 ? 26.8f+time-story.sunAt : ChangeAge();
        auto orbital=[&](float range,float arc,float height,float fov){
            const auto focus=Sky::Model::cameraTarget;
            shot(Local(focus,{std::sin(arc)*range,height,-std::cos(arc)*range},yaw),focus,fov);
        };
        if(t<1.6f){
            watch({12.4f,6.17f,7.7f},{0,.14f,-.86f},53.f);
        }else if(!Auto() && story.sunAt<0 && t>=5.28f){
            return;
        }else if(t<8.4f){
            const float k=Fade(t,1.6f,8.4f);
            orbital(32.f+17.f*k,-2.13f+.76f*k,4.f+6.f*k,58.f);
        }else if(t<13.3f){
            const float k=Fade(t,8.4f,13.3f);
            orbital(48.f+11.f*k,-1.37f+.94f*k,10.f+5.f*k,54.f);
        }else if(t<22.2f){
            const float k=Fade(t,13.3f,22.2f);
            orbital(59.f-22.f*k,-.43f+.78f*k,15.f-18.f*k,54.f+4.f*k);
        }else if(story.sunAt<0){
            orbital(37.f,.35f+1.21f*Fade(t,22.2f,26.8f),-3.f,58.f);
        }else if(t<31.6f){
            const float k=Fade(t,26.8f,31.6f);
            watch({-5.7f-9.3f*k,3.28f+3.62f*k,5.12f+3.7f*k},{0,.14f,-2.f*k},51.f);
        }else{
            const float k=Fade(t,31.6f,36.5f);
            orbital(45.f+19.f*k,-1.33f+.51f*k,11.f+5.6f*k,51.f);
        }
    }
}

inline float HoardAge(){return Cove::route.clearAt>=0.f ? Total()-Cove::route.clearAt : -1.f;}
inline void BeginCinema(int stage)
{
    auto& r=Cinema::run;
    r.followJoe=false;
    if(!r.live) {
        r.live=true;
        r.seed=g_game.weatherSeed; r.count=g_game.weatherBlobCount; r.cells=g_game.weatherBlobs;
        r.preset=g_game.debugWeatherPreset; r.manual=g_game.debugWeatherManual;
        r.weights=g_game.debugWeatherPresetWeights; r.source=g_game.debugWeatherPresetTransitionSource;
        r.transition=g_game.debugWeatherPresetTransitionAlpha;
        r.voyageClock=g_game.weatherPresetUsesVoyageClock;
        r.offset=g_game.debugWeatherTimeOffset; r.clock=g_game.gameTimeSeconds;
        g_game.weatherSeed=2109u;
        g_game.debugWeatherManual=false;
        g_game.debugWeatherPreset=0;
        g_game.debugWeatherPresetWeights.fill(0.f);
        g_game.debugWeatherPresetWeights[0]=1.f;
        g_game.debugWeatherPresetTransitionSource=g_game.debugWeatherPresetWeights;
        g_game.debugWeatherPresetTransitionAlpha=1.f;
        g_game.weatherPresetUsesVoyageClock=true;
        g_game.debugWeatherTimeOffset=0.f;
    }
    // Ready() enters the opening before staging a checkpoint. Re-sample at
    // the real destination after its ship, player or form has been placed.
    if(stage==0 || (stage==story.checkpoint && Total()==0.f)) {
        constexpr float seconds[]={0,20,90,140,190,260,300,370,440,480};
        g_game.gameTimeSeconds=kVoyageStartClockSeconds+seconds[std::clamp(stage,0,9)]*kGameSecondsPerRealSecond;
        r.frontSeconds=stage>=6 ? 36.f : 0.f;
        Cinema::Front(stage);
        Cinema::Publish();
    } else if(stage==3) {
        // A direct jump to the pier must not inherit the clear local
        // envelope, surface state or rain exposure of the departure point.
        Cinema::Front(stage);
        Cinema::Publish();
    }
    if(stage==5) {
        r.seenFlash=g_game.lightningEventCounter;
        r.firstFlash=false;
        r.thunderDelay=r.nextThunder=0.f;
    }
    if(stage==9) {
        r.closingFov=std::clamp(PirateGraphics::flyCamera.pose.fov,35.f,95.f);
        const auto& v=PirateGraphics::flyCamera.pose;
        const auto centre=PirateSkyRavager::Model::cameraTarget;
        const float x=centre.x-v.position[0],z=centre.z-v.position[2],y=v.position[1]-centre.y;
        r.closingYaw=std::atan2(x,z);
        r.closingPitch=std::atan2(y,std::max(.1f,std::hypot(x,z)));
        r.closingDistance=std::clamp(std::sqrt(x*x+y*y+z*z)/PirateSkyRavager::Model::length,.5f,3.f);
    }
}

inline void TickCinema(float dt)
{
    auto& r=Cinema::run;
    if(!r.live || !Active())return;
    // Keep daylight for players who stay on the beach. Do not accelerate
    // or rewind the wave clock on quest transitions.
    g_game.gameTimeSeconds=std::min(g_game.gameTimeSeconds,16.75f*3600.f);
    if(Stage()>=5 && (r.frontSeconds<36.f || (Stage()==6 && Elapsed()<17.f) || Stage()==8 || Stage()==9)) {
        r.frontSeconds=std::min(36.f,r.frontSeconds+std::max(0.f,dt)*(Stage()==5?1.f:2.4f));
        Cinema::Front(Stage());
    }
    // Reserve the first lightning stroke for the open sea.
    if(Stage()==6 && story.fromShore && Elapsed()>=12.f)Cinema::ShrineThunder(dt);
    if(Witness::cut() && !story.heardBreak && Witness::time()>=1.084f){
        story.heardBreak=true;
        if(g_game.debugCloudLightningEnabled && g_game.debugCloudLightningDensity>0.f && ExplosionSfxEnabled())
            PlayExplosionSfxLayerNow(CloudThunder::path,5.2f,.37f*g_game.masterVolume,true,true);
        if(Review())WriteRuntimeDiagnostic("studio_lookout","return stroke");
    }
    if(Stage()==4 && Auto() && !Cove::route.shrineOpen && Elapsed()>4.5f &&
       Cove::route.escorts[0].visible && Cove::route.escorts[0].feet.z>g_game.captainPosition.z+4.25f)
        r.followJoe=true;
}

inline void FrameCinema()
{
    story.directedView=false;
    story.shotFov=0.f;
    if(!Active() || !Cinema::run.live || g_game.flow!=GameFlow::Playing)return;
    const auto track=[](const XMFLOAT3& eye,const XMFLOAT3& aim){
        auto& c=g_game.camera;c.position=eye;
        c.yaw=std::atan2(aim.x-eye.x,aim.z-eye.z);
        c.pitch=std::atan2(aim.y-eye.y,std::max(.001f,Length2D(aim,eye)));
    };
    if(Stage()==5 && PickupAge()<2.4f){
        const float pan=Cinema::Curve(PickupAge()/2.4f);
        // Frame the face and compass together throughout the pickup.
        // Follow the hand down to the pouch without losing the face.
        const float tuck=Cinema::Curve((PickupAge()-1.12f)/.85f);
        // Both manual and automatic shots need an explicit target. The
        // walking camera otherwise substitutes the player's eye height.
        story.directedView=true;
        const float readDial=Auto() && PickupAge()>=.60f && PickupAge()<1.38f?1.f:0.f;
        story.shotFov=40.f+5.5f*tuck-25.7f*readDial;
        story.shotTarget=ShipLocalToWorld({-.049f-.043f*readDial,.582f-.112f*tuck-.002f*readDial,.065f+.124f*readDial},story.pickup,story.pickupYaw);
        if(readDial!=0.f && GullhookArt::Studio::HasRelic()){
            // Look across the palm from above the shoulder. Follow a
            // fraction of the lift so the needle clears the far rim.
            const float t=Cinema::Curve((PickupAge()-.60f)/.78f);
            const float lift=std::sin(t*DirectX::XM_PI);
            story.shotFov=14.9f-1.06f*t;
            story.shotTarget=ShipLocalToWorld({-.082f+.004f*t,.581f+.021f*lift-.006f*t,.199f-.017f*lift-.005f*t},story.pickup,story.pickupYaw);
            track(ShipLocalToWorld({-.329f+.064f*t,1.013f+.071f*t,.588f-.065f*t},story.pickup,story.pickupYaw),story.shotTarget);
            return;
        }
        // Preserve the close insert and its cut times. In the surrounding
        // shot allow for the feather and the higher silhouette of the new cuffs.
        if(readDial==0.f && GullhookArt::Studio::HasRelic()){
            story.shotTarget.y+=.014f+.096f*tuck;
            story.shotFov+=.47f+.81f*tuck;
        }
        track(ShipLocalToWorld({-.401f+.062f*pan+.092f*readDial,.703f-.056f*pan+.19f*readDial,.708f-.047f*pan-.048f*readDial},story.pickup,story.pickupYaw),
              story.shotTarget);
        return;
    }
    if(Immersion()){
        const float t=FallSeconds(),settle=Cinema::Curve((t-.15f)/2.31f);
        const float draw=Cinema::Curve((t-2.5f)/2.65f);
        const auto f=Castaway();
        const float a=Becoming::age(),follow=Becoming::heading(t);
        // Stay with Bell and the light. Let the cut itself reveal his new scale.
        const float riseIntoFrame=Cinema::Curve((t-1.07f)/1.28f)*(1.f-Cinema::Curve((t-5.81f)/3.28f));
        const float approach=TideCompass::Fade(t,5.594f,7.679f);
        // Hold Bell alone while the compass waits for the player. Keep the
        // same horizontal frame for the group on narrow displays. In the
        // close-up an extra headroom adjustment protects the hat feathers.
        const float portrait=TideCompass::Fade(t,6.227f,7.26f);
        const float aspectScale=std::clamp((9.f*float(g_renderer.width))/(16.f*float(std::max(1u,g_renderer.height))),.74f,1.35f);
        const float panorama=std::max(0.f,aspectScale-1.f)*portrait;
        const float open=TideCompass::Fade(a,.154f,.614f);
        const float recoil=TideCompass::Fade(a,.012f,.294f)*(1.f-TideCompass::Fade(a,.318f,.621f));
        // Begin against the burning hull. Follow the outward throw, then
        // descend below the three separate impacts in a single move.
        const float blast=1.f-TideCompass::Fade(t,.041f,1.307f);
        const float jolt=.043f*std::exp(-3.37f*t);
        const auto early=Passage::Local(f,{-.66f+1.63f*(1-settle)+.94f*draw+.98f*blast+jolt*std::sin(41.f*t),
             .54f+2.54f*(1-settle)+.24f*draw-1.66f*riseIntoFrame-1.34f*blast+jolt*std::cos(33.f*t),
             3.50f+1.32f*(1-settle)-.63f*draw+1.18f*blast},follow);
        const float arc=.038f*std::sin(t*.93f);
        // Ride the breathing cycle slowly into the eyes. Keep some of the
        // drift if the player waits through a second breath before pressing G.
        const float lean=TideCompass::Fade(t,8.191f,10.198f)*(.5f+.5f*std::cos((t-10.229f)*1.163553f));
        const float yaw=.178f+arc+.081f*open-.041f*lean;
        const float radius=1.431f-.06f*recoil-.058f*open-.112f*lean;
        const auto shoulder=Passage::Local(f,{.092f+radius*std::sin(yaw),
               .733f-.064f*recoil+.041f*open,radius*std::cos(yaw)},follow);
        const auto eye=TideCompass::Mix(early,shoulder,approach);
        const auto aim=Passage::Local(f,{.067f*approach+.074f*portrait-.026f*open-.05f*lean,
                 .67f+.208f*approach-.029f*recoil+.058f*open-.057f*lean+(.254f-.115f*lean)*panorama,.025f},follow);
        story.directedView=true;story.shotTarget=aim;
        story.shotFov=45.f+6.6f*blast-6.9f*approach-2.02f*portrait-.34f*open;
        const float format=1.f+panorama+std::min(0.f,aspectScale-1.f);
        if(format!=1.f)
            story.shotFov=XMConvertToDegrees(2.f*std::atan(std::tan(.5f*XMConvertToRadians(story.shotFov))/format));
        track(eye,aim);return;
    }
    if(Stage()==0)Cinema::Opening();
    if((Stage()==6 || Stage()==7) && !PirateControlledCreature::OwnsPlayer()) {
        const int cue=BattleCue();
        if((cue>=63 && cue<=65) || cue==70) {
            Cinema::Broadside(cue);
            return;
        }
    }
    if(Auto() && Stage()>=1 && Stage()<=6){
        Cinema::Survey();
        if(story.directedView)track(g_game.camera.position,story.shotTarget);
    }
    if(Stage()==7 || Stage()==8){
        Cinema::FormReveal();
        LookHome();
    }
    if(Stage()==9)Cinema::Closing();
    if(Review() && Total()>=story.nextLensSample){
        if(Anchorage::shore()){
            static float reportAt=-1.f;
            if(Total()>=reportAt || Total()+1.f<reportAt){
                reportAt=Total()+.47f;
                const auto& f=g_game.localEnvironment;
                char text[250]{};
                std::snprintf(text,sizeof(text),"stage=%d t=%.3f first=%d cover=%.4f mist=%.4f rain=%.4f storm=%.4f flash=%.4f",
                    Stage(),Elapsed(),int(g_game.firstPerson),f.cloud.cloudMass,f.fog.nearSurfaceDensity,f.rain.precipitation,
                    f.field.convection*f.field.instability,g_game.lightningFlashIntensity);
                WriteRuntimeDiagnostic("cove_light",text);
            }
        }
        story.nextLensSample=Total()+.09f;
        const auto& v=g_game.camera;const auto& e=v.position;
        const auto& b=g_game.captainPosition;const auto& j=Cove::route.escorts[0].feet;
        char line[350]{};
        std::snprintf(line,sizeof(line),"stage=%d t=%.3f total=%.3f lens=%.1f yaw=%.4f pitch=%.4f eye=(%.3f,%.3f,%.3f) bell=(%.2f,%.2f,%.2f) joe=(%.2f,%.2f,%.2f)",
            Stage(),Elapsed(),Total(),story.shotFov,v.yaw,v.pitch,e.x,e.y,e.z,b.x,b.y,b.z,j.x,j.y,j.z);
        WriteRuntimeDiagnostic("prologue_lens",line);
    }
}

inline void EndCinema()
{
    auto& r=Cinema::run;
    if(!r.live)return;
    g_game.weatherSeed=r.seed; g_game.weatherBlobCount=r.count; g_game.weatherBlobs=r.cells;
    g_game.debugWeatherPreset=r.preset; g_game.debugWeatherManual=r.manual;
    g_game.debugWeatherPresetWeights=r.weights; g_game.debugWeatherPresetTransitionSource=r.source;
    g_game.debugWeatherPresetTransitionAlpha=r.transition;
    g_game.weatherPresetUsesVoyageClock=r.voyageClock;
    g_game.debugWeatherTimeOffset=r.offset; g_game.gameTimeSeconds=r.clock;
    story.leavingCinema=true;
    Cinema::Publish();
    story.leavingCinema=false;
    r={};
}
}

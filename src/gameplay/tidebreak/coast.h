#pragma once
// Included inside Tidebreak, after the voyage and visual-pose helpers.
inline void TrimSails(){
    auto& d=duel;
    if(d.result||d.gust>0||d.speed<=.015f)return;
    d.gust=gustDelay;d.boost=2.7f;
    Log("surge");
}
namespace Coast {
// Local game units. The three Nightwatch hulls share these envelopes across
// art revisions. Decorative spars, canvas and the wake are deliberately excluded.
struct Profile {
    float length,width,centre,rail,mass; // half length, half width, z, height, relative mass
    int effects;
    float interval,delay;
};
constexpr Profile bell{4.12f,1.36f,.15f,1.46f,1.f,1,4.85f,.49f};
constexpr Profile interceptor{4.09f,1.43f,.12f,1.42f,.88f,1,7.15f,0};
constexpr Profile flagship{8.21f,2.46f,.40f,3.37f,3.65f,5,cooldown,.61f};
static_assert(bell.effects<=count && interceptor.effects<=count && flagship.effects<=count);
inline const Profile& Shape(int id){
    if(!InStory())return flagship;
    if(!id)return bell;
    return crossing.phase==Passage::Flag?flagship:interceptor;
}
inline bool Alive(int id){
    if(!id)return g_game.ship.hull>0;
    const auto& e=g_game.enemyShips[id-1];
    return e.active && e.hull>0 && e.sinkingTimer<=0;
}
inline Vec Pos(int id){return id?g_game.enemyShips[id-1].worldPosition:Mine();}
inline Vec Vel(int id){return id?g_game.enemyShips[id-1].worldVelocity:Sailing();}
inline float Heading(int id){return id?g_game.enemyShips[id-1].yaw:g_game.shipYaw;}
inline ShipBattleObb Bounds(int id){
    const auto& h=Shape(id);const float yaw=Heading(id);
    return {Plus(Pos(id),ShipForward(yaw),h.centre),ShipRight(yaw),ShipForward(yaw),{h.width,h.length}};
}
// Time interval of overlap on each of the four hull axes. One continuous
// sweep at the current velocity, recalculated as soon as either ship turns.
// This is only an advisory, never an impulse or a damage event.
inline float ClosingTime(int id){
    constexpr float horizon=2.15f;
    if(!Alive(id) || !Alive(0) || duel.rub[0][id]>0)return 0;
    const auto a=Bounds(0),b=Bounds(id);
    const auto gap=Sub3D(b.center,a.center),v=Sub3D(Vel(id),Vel(0));
    const float speed2=Dot2D(v,v);
    if(speed2<2.25f || Dot2D(gap,v)>=0.f)return 0;
    const auto span=[](const ShipBattleObb& box,Vec axis){
        return std::abs(Dot2D(axis,box.axisX))*box.half.x+std::abs(Dot2D(axis,box.axisZ))*box.half.y;
    };
    float entry=0,exit=horizon;
    for(Vec axis:{a.axisX,a.axisZ,b.axisX,b.axisZ}){
        const float d=Dot2D(axis,gap),s=Dot2D(axis,v),width=span(a,axis)+span(b,axis);
        if(std::abs(s)<.0001f){
            if(std::abs(d)>width)return 0;
            continue;
        }
        const float x=(-width-d)/s,y=(width-d)/s;
        entry=std::max(entry,std::min(x,y));
        exit=std::min(exit,std::max(x,y));
        if(entry>=exit)return 0;
    }
    return entry;
}
inline void Lookout(float dt){
    auto& d=duel;
    d.warningRest=std::max(0.f,d.warningRest-dt);
    d.collisionIn=0;d.crossingShip=0;
    if(!Playable())return;
    for(int id=1;id<=Vessels();++id){
        const float time=ClosingTime(id);
        if(time>0 && (!d.crossingShip||time<d.collisionIn)){
            d.collisionIn=time;d.crossingShip=id;
        }
    }
    if(d.crossingShip && d.warningRest<=0){
        const auto delta=Sub3D(Pos(d.crossingShip),Mine());
        const float side=Dot2D(delta,ShipRight(g_game.shipYaw))/std::max(1.f,Length2D(Pos(d.crossingShip),Mine()));
        Chime::Play(Chime::Note::Crossing,side);
        d.warningRest=3.45f;
        char msg[96];std::snprintf(msg,sizeof(msg),"ship=%d sec=%.2f ahead=%.3f",d.crossingShip,d.time,d.collisionIn);
        WriteRuntimeDiagnostic("tide_lookout",msg);
    }
}
inline void Offset(int id,Vec shift,Vec push,float yaw){
    if(id){
        auto& e=g_game.enemyShips[id-1];
        e.worldPosition=Plus(e.worldPosition,shift);
        e.worldVelocity=Plus(e.worldVelocity,push);
        e.angularVelocity+=yaw;e.yaw=WrapAngle(e.yaw+yaw*.12f);
    }else{
        g_game.shipPosition=Plus(Mine(),shift);
        g_game.shipVelocity.x+=push.x;g_game.shipVelocity.y+=push.z;
        g_game.shipSpeed=Dot2D(Sailing(),ShipForward(g_game.shipYaw));
        duel.heel=std::clamp(duel.heel+yaw,-.48f,.48f);
        g_game.shipAngularVelocity+=yaw*.35f;
    }
}
inline void Contacts(float dt){
    Lookout(dt);
    auto& d=duel;
    for(int a=0;a<Vessels();++a)for(int b=a+1;b<=Vessels();++b){
        float& lock=d.rub[a][b];lock=std::max(0.f,lock-dt);
        if(!Alive(a)||!Alive(b))continue;
        const auto A=Bounds(a),B=Bounds(b);
        if(Length2D(A.center,B.center)>A.half.y+B.half.y+2.f)continue;
        const auto contact=ShipBattleFindContact(A,B);
        if(!contact.hit)continue;
        Vec n=contact.normal;
        Vec relative=Sub3D(Vel(a),Vel(b));
        const float closing=std::max(0.f,Dot2D(relative,n));
        const Vec tangent=Plus(relative,n,-Dot2D(relative,n));
        const float share=Shape(b).mass/(Shape(a).mass+Shape(b).mass);
        const auto shift=Scale3D(n,contact.penetration+.002f);
        // Let ships slide along one another. A grazing touch cannot reverse course.
        const auto push=Plus(Scale3D(n,1.08f*closing),tangent,std::min(.12f,dt*(.65f+closing*.6f)));
        auto torque=[&](const ShipBattleObb& body){
            return std::clamp(Dot2D(Sub3D(contact.point,body.center),body.axisZ)/body.half.y,-1.f,1.f)*
                   Dot2D(n,body.axisX)*std::min(.53f,closing*.11f);
        };
        Offset(a,Scale3D(shift,-share),Scale3D(push,-share),-torque(A)*share);
        Offset(b,Scale3D(shift,1-share),Scale3D(push,1-share),torque(B)*(1-share));
        if(lock>0||closing<.7f)continue;
        lock=1.50f;
        ++d.contacts;
        float jolt=std::min(.38f,closing*.056f);
        d.wear[a].rate-=jolt*Dot2D(n,A.axisX);
        d.wear[b].rate+=jolt*Dot2D(n,B.axisX);
        if(!a){d.shock=std::max(d.shock,jolt*1.2f);Chime::Play(Chime::Note::Rattle);}
        if(closing>3.1f){
            auto dent=[&](int id,float part){
                int& hp=id?g_game.enemyShips[id-1].hull:g_game.ship.hull;
                d.lost[id]=std::max(d.lost[id],float(hp));d.wake[id]=1.05f;
                const int amount=int(std::min(42.f,(closing-2.6f)*5.4f)*part+.5f);
                hp=std::max(0,hp-(id?amount:d.guard.Absorb(amount)));
            };
            dent(a,share);dent(b,1-share);
            if(!a)d.collisionCue=.88f;
        }
        char m[112];std::snprintf(m,sizeof(m),"pair=%d,%d sec=%.2f closing=%.3f depth=%.3f",a,b,d.time,closing,contact.penetration);
        WriteRuntimeDiagnostic("tide_contact",m);
    }
    for(int i=0;i<Vessels();++i){
        auto& e=g_game.enemyShips[i];
        if(Alive(i+1))e.position=ShipVisualWorldToLocal(e.worldPosition,Mine(),g_game.shipYaw);
    }
}
// One snapshot per simulation update, independent of the camera and Tab lock.
struct Paths {
    XMFLOAT4X4 previous[fleetSize]{},current[fleetSize]{};
    Paths(){
        for(int id=0;id<=Vessels();++id){
            auto& h=duel.hullFrames[id];
            if(!Alive(id)){h.valid=false;continue;}
            const auto pose=id?NavalEnemyWorldMatrix(g_game.enemyShips[id-1]):ShipVisualWorldMatrix(Mine(),g_game.shipYaw);
            XMStoreFloat4x4(&current[id],XMMatrixInverse(nullptr,pose));
            previous[id]=h.valid?h.inverse:current[id];
            h.inverse=current[id];h.valid=true;
        }
    }
};
inline float Width(const Profile& h,float z){
    return h.width*(1.f-.69f*Clamp01((std::abs((z-h.centre)/h.length)-.60f)/.40f));
}
// Clip the visual frame segment against a tapered, moving hull in local space.
// Clip both tapered ends; a fast projectile can cross the entire beam in one tick.
inline float Entry(Vec a,Vec b,const Profile& h){
    float lo=0,hi=1;
    auto plane=[&](float x,float y){
        if(x>0 && y>0)return false;
        if(x>0)lo=std::max(lo,x/(x-y));
        else if(y>0)hi=std::min(hi,x/(x-y));
        return lo<=hi;
    };
    a.z-=h.centre;b.z-=h.centre;
    const float k=.69f*h.width/(.40f*h.length);
    for(float s:{-1.f,1.f}){
        if(!plane(s*a.z-h.length,s*b.z-h.length)||!plane(s*a.x-h.width,s*b.x-h.width))return 2.f;
        for(float r:{-1.f,1.f})
            if(!plane(s*a.x-h.width+k*(r*a.z-.6f*h.length),s*b.x-h.width+k*(r*b.z-.6f*h.length)))return 2.f;
    }
    return plane(-.59f-a.y,-.59f-b.y)&&plane(a.y-h.rail,b.y-h.rail)?lo:2.f;
}
struct Hit {int ship=-2;float at=2;Vec point{};};
inline Hit Trace(const Paths& paths,Vec a,Vec b,int source,bool launched){
    Hit hit;
    const auto delta=Sub3D(b,a);
    for(int id=0;id<=Vessels();++id){
        if(id==source||!Alive(id))continue;
        const Vec x=NavalTransformPoint(a,XMLoadFloat4x4(launched?&paths.current[id]:&paths.previous[id]));
        const Vec y=NavalTransformPoint(b,XMLoadFloat4x4(&paths.current[id]));
        const float at=Entry(x,y,Shape(id));
        if(at<hit.at)hit={id,at,Plus(a,delta,at)};
    }
    const auto water=[&](Vec v){return ShipPhysicsWaveHeightAt(v.x,v.z,g_game.timeSeconds);};
    const float end=std::min(1.f,hit.at);
    const int steps=std::max(1,int(std::ceil(Length3D(delta)*end/1.05f)));
    float lo=0.f;
    for(int i=0;i<=steps;++i){
        float hi=end*float(i)/steps;
        Vec p=Plus(a,delta,hi);
        if(p.y<=water(p)){
            for(int j=0;j<6;++j){
                const float mid=(lo+hi)*.5f;
                const Vec q=Plus(a,delta,mid);
                if(q.y>water(q))lo=mid;else hi=mid;
            }
            p=Plus(a,delta,hi);p.y=water(p);return {-1,hi,p};
        }
        lo=hi;
    }
    return hit;
}
} // Coast
namespace Coast {
inline float Soonest(const BankState& bank){
    if(!bank.used)return 999.f;
    float best=bank.port[0].wait;
    for(int i=1;i<bank.used;++i)best=std::min(best,bank.port[i].wait);
    return std::max(best,bank.gap);
}
inline void Clocks(float dt){
    for(int ship=0;ship<=Vessels();++ship)for(int side=0;side<2;++side){
        auto& bank=duel.mounts[ship][side];
        bank.gap=std::max(0.f,bank.gap-dt);
        for(int i=0;i<bank.used;++i)bank.port[i].wait=std::max(0.f,bank.port[i].wait-dt);
        if(ship==0)duel.ready[side]=Soonest(bank);
    }
}
inline void Stations(){
    // Resolve installed mounts once per encounter. Some cinematic presets
    // omit stations entirely; use the hull's authored game sockets in that case.
    static_assert(portsPerSide==pirate::warship_cannons::kGunsPerSide);
    for(int ship=0;ship<=Vessels();++ship)for(int b=0;b<2;++b){
        auto& bank=duel.mounts[ship][b];bank={};
        const float side=b?1.f:-1.f;
        const bool large=Shape(ship).length>5;
        const auto kind=large?ShipHullKind::Warship:ShipHullKind::Adventurer;
        const int limit=large?portsPerSide:(!ship?kFixedPlayerCannonMountCount/2:std::clamp(g_game.enemyShips[ship-1].cannons,1,4));
        auto add=[&](int slot,Vec base,uint64_t stable){
            if(slot<0||slot>=limit||bank.used>=portsPerSide)return;
            for(int j=0;j<bank.used;++j)if(bank.port[j].gun==slot)return;
            auto& port=bank.port[bank.used++];
            port.gun=slot;port.station=stable;
            port.source=NavalCannonMuzzleLocal(kind,slot,side,base,side*XM_PIDIV2,0);
        };
        if(!ship)for(const auto& station:g_game.shipStations){
            const int slot=NavalCannonStationSlot(station);
            if(slot>=0 && slot%2==b)add(slot/2,station.position,station.stableId);
        }
        const int authored=bank.used;
        if(!bank.used)for(int j=0;j<limit;++j){
            const auto base=ship?NavalEnemyCannonBase(g_game.enemyShips[ship-1],j,side):NavalPlayerCannonMount(2*j+b);
            add(j,base,0);
        }
        char msg[152];std::snprintf(msg,sizeof msg,"ship=%d bank=%d installed=%d slots=%d first=(%.2f,%.2f,%.2f)",ship,b,authored,bank.used,
            bank.port[0].source.x,bank.port[0].source.y,bank.port[0].source.z);
        WriteRuntimeDiagnostic("tide_mount",msg);
    }
    Clocks(0);
}
inline int TakePort(BankState& bank,int source,Spark& s){
    for(int i=0;i<bank.used;++i){
        const int n=(i+bank.cursor)%bank.used;auto& port=bank.port[n];
        if(port.wait>0)continue;
        s.socket=port.source;s.gun=port.gun;s.station=port.station;
        port.wait=Shape(source).interval;bank.cursor=(n+1)%bank.used;
        bank.gap=Shape(source).delay;
        return n;
    }
    return -1;
}
inline int Claim(int source,int side,Spark& s){
    return TakePort(duel.mounts[source][side],source,s);
}
} // Coast

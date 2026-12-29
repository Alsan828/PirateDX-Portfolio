#pragma once
// Included in Wake. No reservations, no FX, no writing the history used by
// Coast::Trace. Even the two outside strokes use only the ready subset.
namespace Sight {
struct Preview {
    Spark shot{};
    float end=1.f;
    int contact=-2;
    Vec PointAt(float fraction)const{return SparkPoint(shot,fraction*end,true);}
};
inline float WaterGap(const Spark& s,float u){
    const Vec v=SparkPoint(s,u,true);
    return v.y-ShipPhysicsWaveHeightAt(v.x,v.z,g_game.timeSeconds+std::max(0.f,u*s.duration-s.age));
}
inline Preview Forecast(const Spark& s){
    // Visual estimate only. Use the last known hull pose and a short drift.
    // A future turn, wave or contact can change the actual end of the trail.
    const float start=s.age/s.duration;
    float a=start;
    Vec p=SparkPoint(s,a,true);
    if(WaterGap(s,a)<=0)return {s,a,-1};
    for(int step=1;step<=31 && a<1.55f;++step){
        const float b=std::min(1.55f,start+.05f*step);
        const Vec q=SparkPoint(s,b,true);
        float end=b;
        int contact=-2;
        for(int id=1;id<=Vessels();++id){
            const auto& history=duel.hullFrames[id];
            if(!history.valid||!Coast::Alive(id))continue;
            const Vec v=g_game.enemyShips[id-1].worldVelocity;
            const auto inverse=XMLoadFloat4x4(&history.inverse);
            const auto local=[&](Vec at,float u){
                return NavalTransformPoint(Plus(at,v,-s.duration*(u-start)),inverse);
            };
            const float h=Coast::Entry(local(p,a),local(q,b),Coast::Shape(id));
            if(h<=1 && a+(b-a)*h<=end){end=a+(b-a)*h;contact=id;}
        }
        if(WaterGap(s,end)<=0){
            float lo=a;
            for(int n=0;n<6;++n){
                const float mid=(lo+end)*.5f;
                if(WaterGap(s,mid)>0)lo=mid;else end=mid;
            }
            return {s,end,-1};
        }
        if(contact>=0)return {s,end,contact};
        a=b;p=q;
    }
    return {s,1.55f,-2};
}
inline Preview Predict(Spark s,int index,int total){
    PlaceSpark(s,index,total,Aim(),Span(),true,false,Opponent());
    s.from=NavalTransformPoint(s.socket,ShipVisualWorldMatrix(Mine(),g_game.shipYaw));
    return Forecast(s);
}
inline float Distance(Point a,Point b){
    const float x=a.x-b.x,y=a.y-b.y;
    return std::sqrt(x*x+y*y);
}
inline Point MixPoint(Point a,Point b,float t){return {a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t};}
struct Brush {
    ImDrawList& pen;
    float scale;
    void Stroke(Point a,Point b,Ink c,float opacity,float weight)const{
        if(opacity<=.01f)return;
        pen.AddLine(a,b,Rgba(Depth,.82f*opacity),(weight+2.5f)*scale);
        pen.AddLine(a,b,Rgba(c,opacity),weight*scale);
    }
    void Bead(Point p,float r,float opacity)const{
        pen.AddCircleFilled(p,(r+1.35f)*scale,Rgba(Depth,.78f*opacity),12);
        pen.AddCircleFilled(p,r*scale,Rgba(Pearl,opacity),12);
    }
    void Ring(Point p,float radius,float opacity,bool ready)const{
        // Breaks in the rim keep the centre of the splash visible.
        for(int j=0;j<4;++j){
            const float a=XM_PIDIV2*j+.26f;
            for(int layer=0;layer<2;++layer){
                pen.PathArcTo(p,radius*scale,a,a+XM_PIDIV2-.52f,9);
                pen.PathStroke(layer?Rgba(ready?Gold:Mist,opacity):Rgba(Depth,opacity*.82f),
                    0,(layer?2.1f:4.55f)*scale);
            }
        }
        Bead(p,2.5f,opacity);
    }
    void Trail(const Preview& preview,float strength,float energy)const{
        if(preview.end<=0)return;
        const bool deck=duel.view==3;
        const float cadence=std::fmod(duel.time*.89f,1.f);
        const float dash=(deck?15.f:18.f)*scale;
        // Project first. A constant pitch in screen pixels avoids crowding
        // the far end. Never connect samples across the camera's near plane.
        Point last{};
        bool visible=false;
        float run=0;
        constexpr int segments=48;
        for(int i=0;i<=segments;++i){
            const float u=float(i)/segments;
            Point p;
            if(!OnScreen(preview.PointAt(u),p) || p.x<area.TopLeftX-.1f*area.Width ||
               p.x>area.TopLeftX+1.1f*area.Width || p.y<area.TopLeftY-.1f*area.Height ||
               p.y>area.TopLeftY+1.1f*area.Height){
                visible=false;continue;
            }
            if(visible){
                const float len=Distance(last,p);
                const float phase=std::abs(u-cadence);
                const float glint=Ease(1-phase*6.5f)*energy;
                const float safe=Ease((area.TopLeftY+.83f*area.Height-p.y)/(.09f*area.Height));
                const float fade=Ease(u*7.f)*Ease((1.f-u)*15.f)*safe;
                const Ink tone=Mix(Gold,Pearl,.55f+.45f*glint);
                const float alpha=fade*(strength+.23f*glint);
                for(float begin=0;begin<len-.01f;){
                    const float at=std::fmod(run+begin,dash);
                    const float stop=std::min(len,begin+std::max(.08f,.63f*dash-at));
                    if(at<.63f*dash)
                        Stroke(MixPoint(last,p,begin/len),MixPoint(last,p,stop/len),tone,alpha,2.1f+.81f*glint);
                    begin=std::min(len,begin+std::max(.08f,dash-at));
                }
                run+=len;
            }
            last=p;visible=true;
        }
        Point pulse;
        if(energy>.02f && OnScreen(preview.PointAt(cadence),pulse))
            Bead(pulse,3.f,energy*Ease(cadence*6.f)*Ease((1.f-cadence)*9.f)*
                Ease((area.TopLeftY+.83f*area.Height-pulse.y)/(.09f*area.Height)));
    }
};
// In chart view the next reticle tracks the moving target immediately.
// Keep a single contracting white ring with the latest committed single.
// It belongs to world space, so a camera cut cannot drag it along the sea.
inline void InFlight(const Brush& brush,const Point* next){
    if(duel.view!=1)return;
    const Spark* current=nullptr;
    for(int i=0;i<playerSlots;++i){
        const auto& wave=duel.waves[i];
        if(!wave.live||!wave.friendly||wave.size!=1||wave.vessel!=duel.target)continue;
        const auto& shot=wave.shots[0];
        if(shot.launched&&!shot.done&&(!current||shot.age<current->age))current=&shot;
    }
    if(!current)return;
    const auto arrival=Forecast(*current);
    Point at;
    if(!OnScreen(arrival.PointAt(1),at))return;
    const float fade=next?Ease((Distance(at,*next)/brush.scale-24.f)/12.f):1.f;
    if(fade<=0)return;
    const float left=Clamp(1-current->age/std::max(.01f,current->duration*arrival.end));
    const float radius=(5.f+9.f*left)*brush.scale;
    brush.pen.AddCircle(at,radius,Rgba(Depth,.7f*fade),24,3.3f*brush.scale);
    brush.pen.AddCircle(at,radius,Rgba(Pearl,.9f*fade),24,1.6f*brush.scale);
}
inline void DrawGuide(ImDrawList& pen){
    const auto& d=duel;
    if(!Playable()||!Bearing()||d.guard.cover>0||d.sighted>=0||(d.orbit&&d.view!=1)||!Coast::Alive(Opponent()))return;
    const bool chart=d.view==1;
    const float active=Ease(std::max({d.aimPulse,d.cameraPulse,d.focusCue,1.5f-d.time})/.46f);
    BankState bank=d.mounts[0][Bank()];
    const Brush brush{pen,std::clamp(area.Height/960.f,.86f,2.1f)};
    const float sc=brush.scale;
    if(Coast::Soonest(bank)>0){
        InFlight(brush,nullptr);
        if(active>0 && !chart){
            Vec a=Aim();
            a.y=ShipPhysicsWaveHeightAt(a.x,a.z,g_game.timeSeconds);
            Point p;
            if(OnScreen(a,p))brush.Ring(p,7.f,.52f*active,false);
        }
        return;
    }
    Spark first{},outer{};
    if(Coast::TakePort(bank,0,first)<0)return;
    int n=1;
    while(n<bank.used && Coast::TakePort(bank,0,outer)>=0)++n;
    const auto single=Predict(first,0,1);
    const float emphasis=Warning()?.85f:1.f;
    if(!chart)brush.Trail(single,emphasis*(.61f+.37f*active),active);
    const Vec landing=single.PointAt(1);
    Point center;
    if(!OnScreen(landing,center))return;
    InFlight(brush,&center);
    if(PirateUiValidationInput::Enabled()){
        static auto last=0ull;
        if(frameStep||last!=PirateUiValidation::lastRequest){
            last=PirateUiValidation::lastRequest;
            Point anchor{},tip{};
            OnScreen(SightAnchor(),anchor);OnScreen(Aim(),tip);
            char note[300];
            std::snprintf(note,sizeof note,"id=%llu sec=%.3f view=%d off=%.3f,%.3f delta=%.2f,%.2f end=%.2f,%.2f mark=%.3f,%.3f,%.3f contact=%d slot=%d ready=%d",
                last,d.time,d.view,d.offset,d.depth,tip.x-anchor.x,tip.y-anchor.y,center.x,center.y,
                landing.x,landing.y,landing.z,single.contact,first.gun,n);
            WriteRuntimeDiagnostic("tide_sight",note);
        }
    }
    if(n>1 && (chart||active>0)){
        for(int i:{0,n-1}){
            const auto edge=Predict(i?outer:first,i,n);
            Point p;
            if(!OnScreen(edge.PointAt(1),p)||Distance(center,p)<19*sc)continue;
            const float alpha=emphasis*(chart?.74f+.24f*active:.90f*active);
            // Two tiny end-caps, never a fan of overlapping trails.
            const float len=Distance(center,p);
            const float x=(p.x-center.x)/len*sc,y=(p.y-center.y)/len*sc;
            brush.Stroke({p.x-6*y,p.y+6*x},{p.x+6*y,p.y-6*x},Gold,alpha,2.2f);
            brush.Stroke(p,{p.x-8*x,p.y-8*y},Pearl,alpha,1.85f);
        }
    }
    const float radius=(chart?13.f:9.3f)+active*1.8f;
    brush.Ring(center,radius,.72f+.28f*active,true);
    // The contact can stop against a moving hull while the player's cursor
    // moves beyond it. A brief fine cross shows the actual input independently.
    Point cursor;
    if(d.aimPulse>0 && std::abs(d.offset)+std::abs(d.depth)>.1f && OnScreen(Aim(),cursor)){
        const float separation=Distance(cursor,center)/sc;
        const float opacity=Ease(d.aimPulse/.4f)*Ease((separation-radius-5)/9);
        if(opacity>0){
            for(float sign:{-1.f,1.f}){
                brush.Stroke({cursor.x+sign*2*sc,cursor.y},{cursor.x+sign*8*sc,cursor.y},Pearl,opacity,1.85f);
                brush.Stroke({cursor.x,cursor.y+sign*2*sc},{cursor.x,cursor.y+sign*8*sc},Pearl,opacity,1.85f);
            }
        }
    }
    if(chart){
        for(float sign:{-1.f,1.f})
            brush.Stroke({center.x+sign*(radius+3)*sc,center.y},
                         {center.x+sign*(radius+9)*sc,center.y},Pearl,.69f+.26f*active,1.6f);
    }
}
} // Sight


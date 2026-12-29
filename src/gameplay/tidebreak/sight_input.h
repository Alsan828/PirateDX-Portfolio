#pragma once
// In Tidebreak. Retain adjustments in the moving target's frame. Only a new
// gesture uses the view frame; a cut, zoom or orbit cannot retarget a shot.
inline Vec SightAnchor(){return Plus(Theirs(),Rival().worldVelocity,Span()+.1f);}
inline Vec Aim(){
    const Vec anchor=SightAnchor();
    const float axis=Yaw(Mine(),anchor);
    return Plus(Plus(anchor,ShipRight(axis),duel.offset),ShipForward(axis),duel.depth);
}
inline float FollowYaw(float across){
    const int view=duel.view;
    if(view==1)return g_game.shipYaw;
    return Yaw(Mine(),Theirs())-(view==0?.64f:view==2?.585f:0.f)*across;
}
inline void NudgeSight(float x,float up){
    auto& d=duel;
    const Vec anchor=SightAnchor();
    const float axis=Yaw(Mine(),anchor);
    const bool presented=d.observed && !d.prime;
    const float yaw=presented?d.cameraYaw+d.look:
        FollowYaw(std::clamp(2.55f*std::sin(Yaw(Mine(),Theirs())-g_game.shipYaw),-1.f,1.f));
    const Vec right=ShipRight(yaw),forward=ShipForward(yaw);
    // In perspective the shoulder camera puts the target well off centre.
    // Move along the local vertical screen column on a level reference plane.
    // Do not unproject through the horizon: waterline and deck can graze it.
    float drift=0.f;
    if(presented){
        const Vec v=Sub3D(Aim(),d.eye);
        const float c=std::cos(d.viewPitch);
        const float depth=Dot2D(v,forward)*c-v.y*std::sin(d.viewPitch);
        if(depth>1.f)drift=std::clamp(Dot2D(v,right)*c/depth,-1.6f,1.6f);
    }
    const float step=up/std::sqrt(1+drift*drift);
    const Vec delta=Plus(Scale3D(right,x+drift*step),forward,step);
    d.offset=std::clamp(d.offset+Dot2D(delta,ShipRight(axis)),-17.f,17.f);
    d.depth=std::clamp(d.depth+Dot2D(delta,ShipForward(axis)),-16.f,16.f);
    d.aimPulse=1.35f;
}


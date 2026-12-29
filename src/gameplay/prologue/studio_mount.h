#pragma once
// Inside PiratePrologue::Passage. The game supplies both the elapsed time
// and the current plate transform. Do not advance or write the simulation.
inline XMMATRIX RidgeAxes(const M& plate){
    XMMATRIX a=XMLoadFloat4x4(&plate);
    a.r[3]=XMVectorSet(0,0,0,1);
    for(int j=0;j<3;++j)a.r[j]=XMVectorSetW(XMVector3Normalize(a.r[j]),0);
    return a;
}
// The flight rig nods and faces a slightly different way than the
// outgoing rig. Carry its rendered surface, local light and both passengers
// round the same pivot. Game-space controls and collisions keep their frame.
inline XMMATRIX LiftAlignment(){
    if(!Active() || Stage()!=8 || !crew.changing || !Flying())return XMMatrixIdentity();
    const float age=ChangeAge();
    if(age<0.f || age>=.472f)return XMMatrixIdentity();
    const auto back=XMMatrixTranspose(RidgeAxes(Plate(true)))*RidgeAxes(crew.from[6]);
    const auto delta=XMQuaternionNormalize(XMQuaternionRotationMatrix(back));
    const auto q=XMQuaternionSlerp(delta,XMQuaternionIdentity(),Fade(age,0,.472f));
    const auto origin=At(Centre(true));
    return XMMatrixInverse(nullptr,origin)*XMMatrixRotationQuaternion(q)*origin;
}
inline XMMATRIX RidgeFrame(int i,float unit){
    const bool sky=Flying();
    auto orientation=RidgeAxes(Plate(sky));
    auto seat=Surface(sky,i);
    float scale=unit;
    if(!sky && Lifting())seat=Shift(Base(),Shift(seat,Centre(false),-1.f));
    return XMMatrixScaling(scale,scale,scale)*orientation*At(seat);
}
// Rebase a change between the two riding poses in local joint space.
inline void CrossRidge(const GullhookArt::Studio::Library& lib,GullhookArt::Studio::Pose& dest,
    const GullhookArt::Studio::Pose& incoming,const GullhookArt::Studio::Pose& entry,
    const GullhookArt::Studio::Pose& mark,float t){
    namespace A=GullhookArt::Studio;
    if(t>=1.f)return;
    if(t<=0.f){dest=incoming;return;}
    static constexpr int parent[67]={-1,0,1,2,3,4,5,4,7,8,9,8,9,10,13,14,10,16,17,10,19,20,10,22,23,10,25,26,
        1,28,29,30,6,4,33,34,35,34,35,36,39,40,36,42,43,36,45,46,36,48,49,36,51,52,1,54,55,56,6,1,59,1,6,62,63,64,65};
    const A::Pose wanted=dest;
    const auto local=[&](const A::Pose& a,int j){
        return j?XMQuaternionMultiply(a.bone[j].q,XMQuaternionConjugate(a.bone[parent[j]].q)):a.bone[0].q;
    };
    A::Mix(lib,dest,incoming,1.f-t);
    for(int j=0;j<int(lib.joints.size());++j){
        const int k=parent[j];
        const auto from=local(entry,j),to=local(mark,j);
        const auto a=XMQuaternionMultiply(local(incoming,j),XMQuaternionConjugate(from));
        const auto b=XMQuaternionMultiply(local(wanted,j),XMQuaternionConjugate(to));
        const auto q=XMQuaternionMultiply(A::BlendRotation(a,b,t),XMQuaternionSlerp(from,to,t));
        dest.bone[j].q=XMQuaternionNormalize(j?XMQuaternionMultiply(q,dest.bone[k].q):q);
        if(j<2)continue;
        const auto v=XMLoadFloat3(&lib.joints[j].centre)-XMLoadFloat3(&lib.joints[k].centre);
        dest.bone[j].p=dest.bone[k].p+XMVector3Rotate(v,dest.bone[k].q);
    }
}
// Body accents use the same clocks as the live dialogue. Aim the head
// first. Let the ribs follow later within the reach of both planted hands.
inline XMFLOAT3 RideCall(const GullhookArt::Studio::Library& actor,GullhookArt::Studio::Pose& p,
                            int i,bool flying,float age){
    namespace Art=GullhookArt::Studio;
    float pitch=0.f,yaw=0.f,roll=0.f,up=0.f,side=0.f,alert=0.f,close=0.f;
    XMFLOAT3 torso{};
    auto beat=[](float t,float a,float b,float c,float d){return Fade(t,a,b)*(1.f-Fade(t,c,d));};
    if(!flying && !story.returnBegan){
        const float look=beat(age,4.35f,4.868f,5.509f,6.368f);
        const float name=beat(age,5.112f,5.533f,5.873f,6.114f);
        const float reply=beat(age,5.767f,6.283f,7.36f,8.366f);
        const float seek=beat(age,6.92f,7.573f,7.924f,8.466f);
        const float call=beat(age,7.346f,7.593f,7.706f,7.985f);
        const float hear=beat(age,8.48f,8.872f,9.649f,10.292f);
        const float brace=beat(age,9.726f,10.13f,10.984f,11.95f);
        if(!i){
            // Joe checks below his palm, waits, then turns his ear back to Lola.
            yaw=.302f*look+.154f*name+.253f*reply-.194f*hear;
            pitch=.237f*look-.132f*name-.087f*reply+.189f*brace;
            roll=-.088f*look+.127f*name-.084f*reply;
            alert=.531f*look+.537f*hear;up=-.283f*look+.313f*reply;
            side=.327f*name-.516f*reply;
            torso={.058f*look-.051f*name+.057f*brace,.036f*reply,-.075f*reply+.037f*look};
        }else{
            yaw=.189f*look+.437f*reply-.132f*seek-.182f*hear;
            pitch=-.143f*reply+.294f*seek-.108f*call+.211f*brace;
            roll=.122f*reply-.141f*seek+.043f*hear;
            alert=.457f*reply+.234f*call+.281f*hear;
            up=.23f*reply-.575f*seek;side=-.42f*reply+.161f*seek;
            torso={-.058f*reply+.077f*seek+.051f*brace,.055f*reply,-.058f*seek+.042f*reply};
            close=beat(age,6.056f,6.134f,6.173f,6.269f);
        }
        if(Stage()==7 && age>.935f && age<2.9f){
            // Compression peaks under the riders just before the close cut.
            // Lola reacts a little later. Look ahead of the shoulder release.
            const float t=age-(i?.112f:0.f);
            const float dip=beat(t,1.148f,1.487f,1.509f,1.788f);
            const float upstroke=beat(t,1.499f,1.856f,1.947f,2.233f);
            const float second=beat(t,1.918f,2.119f,2.138f,2.493f);
            const float sight=beat(t,1.486f,1.852f,2.158f,2.784f);
            const float search=beat(t,1.582f,1.877f,2.272f,2.666f);
            const float heel=i?-1.f:1.f;
            pitch+=.189f*dip-.199f*upstroke+.097f*second;
            roll+=heel*(.107f*dip-.169f*upstroke+.058f*second);
            yaw+=i?-.138f*dip+.559f*sight:-.221f*dip+.306f*sight;
            close=beat(t,1.282f,1.387f,1.474f,1.601f);
            alert+=.672f*sight;
            side+=i?.358f*search:.431f*search;
            up+=.499f*search-.362f*dip;
            const float load=beat(t,1.178f,1.474f,1.505f,1.718f);
            const float free=beat(t,1.509f,1.824f,1.89f,2.167f);
            const float settle=beat(t,1.904f,2.077f,2.122f,2.437f);
            torso.x+=(i?.241f:.213f)*load-.128f*free+.099f*settle;
            torso.y+=heel*(-.073f*load+.121f*free-.041f*settle);
            torso.z+=heel*(.145f*load-.128f*free+.057f*settle);
        }
    }else if(!flying && story.returnBegan){
        const float t=Elapsed()-story.surfAt;
        const float ask=beat(t,.0f,.527f,1.893f,2.323f);
        const float doubt=beat(t,2.933f,3.589f,4.134f,4.868f);
        const float wreck=beat(t,4.116f,5.352f,6.01f,6.738f);
        const float home=beat(t,6.47f,7.13f,8.101f,8.675f);
        const float notice=beat(t,9.882f,10.685f,11.535f,12.202f);
        const float bend=beat(t,12.051f,12.548f,12.804f,12.972f);
        pitch=.217f*ask-(i?.043f:.212f)*doubt-.113f*home+.127f*notice+.213f*bend;
        yaw=i?.133f*ask-.149f*doubt+.523f*wreck-.123f*home+.227f*notice:
            .36f*ask+.324f*doubt+.218f*wreck+.473f*home-.132f*notice;
        roll=(i?1.f:-1.f)*(.065f*ask-.172f*doubt+.135f*wreck+.085f*home);
        up=.28f*doubt-.32f*notice;side=-.54f*wreck+.37f*home;
        alert=(i?.227f:.523f)*doubt+.422f*notice;
        torso={.046f*ask-.061f*doubt+.07f*bend,.038f*wreck,.084f*home-.043f*notice};
    }else if(story.sunAt<0.f){
        const float t=story.takeoffAt>=0.f?Elapsed()-story.takeoffAt:-1.f;
        const float shove=beat(age,.452f,1.009f,1.279f,1.982f);
        const float call=beat(t,-.07f,.341f,1.216f,1.723f);
        const float sky=beat(t,1.327f,1.971f,2.824f,3.697f);
        const float what=beat(t,2.26f,2.518f,2.736f,3.143f);
        const float squint=beat(age,8.223f,9.413f,10.837f,12.36f);
        const float flash=beat(age,9.196f,9.644f,9.855f,10.413f);
        const float open=beat(age,10.185f,10.736f,11.423f,12.473f);
        pitch=.127f*shove-(i?.112f:.264f)*sky+.112f*what+.138f*flash-.206f*open;
        yaw=i?.364f*call+.119f*shove+.263f*squint-.211f*flash:-.093f*sky+.134f*what+.201f*open;
        roll=i?-.063f*shove+.112f*call+.084f*squint:.137f*sky-.124f*what-.059f*flash;
        up=.531f*sky+.45f*open-.32f*flash;side=-.241f*call+.172f*what;
        alert=(i?.28f:.687f)*sky+.296f*open+.426f*call;
        torso={.061f*shove-.037f*call-.043f*sky+.059f*flash-.041f*open,.025f*call,.057f*sky-.057f*squint};
        close=beat(age,i?9.474f:9.023f,i?9.53f:9.084f,i?9.63f:9.134f,i?9.766f:9.356f);
    }else{
        const float t=Elapsed()-story.sunAt;
        const float smile=beat(t,0,.628f,1.923f,2.628f);
        const float wonder=i?0.f:beat(t,.226f,.935f,1.902f,2.691f);
        const float glance=i?0.f:beat(t,.142f,.373f,.844f,1.591f);
        const float west=beat(t,1.963f,2.786f,3.378f,4.433f);
        const float turn=beat(t,3.319f,4.065f,4.682f,5.619f);
        const float yes=beat(t,5.097f,5.642f,6.188f,6.782f);
        pitch=-.139f*smile+.081f*west-.115f*turn+.123f*yes;
        yaw=i?.178f*smile+.321f*west+.442f*turn-.147f*yes:.272f*smile+.297f*wonder+.349f*west-.111f*turn;
        roll=(i?1.f:-1.f)*(.104f*smile-.071f*west+.112f*turn);
        up=.34f*smile-.124f*yes;side=-.41f*turn-.314f*west-.36f*glance;
        alert=.264f*wonder;
        torso={-.048f*smile+.034f*yes,.013f*west+.023f*turn+.045f*wonder,.047f*smile-.075f*turn};
    }
    Art::Gaze(actor,p,XMQuaternionRotationRollPitchYaw(pitch,yaw,roll));
    auto accent=[&](const char* key,float v){
        const int id=actor.Index(key);
        if(id>=0 && v>0.f)p.value[id]=std::max(v,p.value[id]);
    };
    accent("EyeWide",alert);accent("BrowLift",.73f*alert);
    accent("LookUp",up);accent("LookDown",-up);accent("LookLeft",side);accent("LookRight",-side);
    accent("Blink.L",close);accent("Blink.R",close);
    return torso;
}
// A new crest arrives below the right hand before the feet leave the
// lower shelf. Take weight with the left palm and reach up first. Preserve
// the shoulder, the elbow plane and all finger lengths during the re-grip.
inline void OverCrest(const GullhookArt::Studio::Library& m,GullhookArt::Studio::Pose& p,
        const GullhookArt::Studio::Pose& sea,const GullhookArt::Studio::Pose& air,int i,float t,bool onAir){
    namespace A=GullhookArt::Studio;
    if(t<=-.36f || t>=.355f)return;
    auto ease=[&](float a,float b){return SmoothStep01(Clamp01((t-a)/(b-a)));};
    const float drop=ease(.0f,.355f);
    const float up=ease(-.224f,-.013f);
    const float weight=up*(1.f-drop);
    auto& b=p.bone;
    const float y=i?.013f:.043f;
    // The rear rider absorbs a second, very small beat through the trunk.
    // Leave room for the low knuckles when a trough coincides with touchdown.
    const float catchBreath=i?.0058f*ease(.113f,.246f)*(1.f-ease(.246f,.355f)):0.f;
    const auto lift=XMVectorSet(0,y*weight+catchBreath,0,0);
    for(int k=0;k<int(m.joints.size());++k)b[k].p+=lift;
    auto keepPlace=[&](){
        // Offsets from the centre of each paired patch, in character space.
        // Match the old contact point for one beat then settle on the upper one.
        const float share=i?.416f:.987f;
        const float travel=(i?-1.f:1.f)*weight*((onAir?1.f:0.f)-share)/(i?.617f:.652f);
        const auto offset=XMVectorSet(-.0375f,-.012f,0,0)*travel;
        for(int k=0;k<int(m.joints.size());++k)b[k].p+=offset;
    };
    if(i){keepPlace();return;}
    auto norm=[](XMVECTOR v){return XMVector3Normalize(v);};
    auto between=[&](XMVECTOR a,XMVECTOR d){
        auto s=norm(a),e=norm(d);
        return XMQuaternionNormalize(XMVectorSetW(XMVector3Cross(s,e),1.f+XMVectorGetX(XMVector3Dot(s,e))));
    };
    auto length=[](XMVECTOR v){return XMVectorGetX(XMVector3Length(v));};
    for(int arm:{8,34}){
        const bool inside=arm==8;
        const int wrist=arm+2;
        const float reach=inside?ease(-.36f,-.035f):drop;
        const float rise=inside?std::sin(XM_PI*reach)*.076f+.038f*weight:.027f*weight;
        const auto shelf=sea.bone[wrist].p;
        const auto arc=XMVectorSet((inside?.042f:-.039f)*std::sin(XM_PI*reach),rise,-(inside?.051f:.047f)*std::sin(XM_PI*reach),0);
        const auto goal=XMVectorLerp(shelf,air.bone[wrist].p,reach)+arc;
        const auto root=b[arm].p,mid=b[arm+1].p,hand=b[wrist].p;
        const auto u=mid-root,v=hand-mid;
        const float a=length(u),d=length(v);
        const auto axis=norm(goal-root);
        const auto span=std::clamp(length(goal-root),std::abs(a-d)+.004f,a+d-.004f);
        const auto side=XMVector3Rotate(u,between(u+v,axis));
        const auto pole=norm(side-axis*XMVector3Dot(side,axis));
        const float along=(a*a-d*d+span*span)/(2.f*span);
        const auto upper=axis*along+pole*std::sqrt(std::max(0.f,a*a-along*along));
        const auto lower=axis*span-upper;
        const auto roll=between(u,upper),hinge=between(v,lower);
        for(int k:{arm,arm+3}){
            b[k].p=root+XMVector3Rotate(b[k].p-root,roll);
            b[k].q=XMQuaternionNormalize(XMQuaternionMultiply(b[k].q,roll));
        }
        for(int k:{arm+1,arm+4}){
            b[k].p=root+upper+XMVector3Rotate(b[k].p-mid,hinge);
            b[k].q=XMQuaternionNormalize(XMQuaternionMultiply(b[k].q,hinge));
        }
        b[wrist].p=root+axis*span;
        b[wrist].q=A::BlendRotation(sea.bone[wrist].q,air.bone[wrist].q,reach);
        for(int digit=0;digit<15;++digit){
            const int k=arm+5+digit,h=digit%3?k-1:wrist;
            const auto delta=XMLoadFloat3(&m.joints[k].centre)-XMLoadFloat3(&m.joints[h].centre);
            b[k].p=b[h].p+XMVector3Rotate(delta,b[h].q);
            b[k].q=A::BlendRotation(sea.bone[k].q,air.bone[k].q,reach);
        }
    }
    keepPlace();
}
// Turn the authored wrist locks into a moving response to changes of course.
// Hip, both knees and both palms remain in the sampled surface frame. The
// shoulder advances on the unloaded side, the bent arm follows with a softer arc.
// The thighs bear weight against the saddle of the ridge. A trailing
// foot rises after the swell. Lola draws one heel in as she regains
// balance, Joe flexes the opposite knee to look back over his shoulder.
inline void FollowWake(GullhookArt::Studio::Pose& pose,int i,float t,float amount,float air,float surge){
    if(amount<=.00001f)return;
    auto& b=pose.bone;
    const float phase=t*(i?2.392f:2.148f)+(i?1.74f:.39f);
    const float skip=.5f+.5f*std::sin(phase+.76f*std::sin(.611f*t));
    const float wind=.5f+.5f*std::sin(1.146f*t+(i?4.316f:.45f));
    const float tuck=Fade(std::sin(.858f*t+(i?1.452f:.119f)),-.64f,.789f);
    for(int side=0;side<2;++side){
        const bool leading=i?(side==0):(side==1);
        const int calf=side?55:29,boot=calf+1,toe=calf+2;
        const float roll=leading?skip:1.f-skip;
        const float active=i?.246f+.104f*roll+.248f*tuck+.084f*wind:
                              .063f+.058f*roll+.115f*tuck+.059f*wind;
        const float base=leading?active:.016f+.036f*roll+.023f*wind;
        const float up=std::max(0.f,base*(1.f-.383f*air)+surge*(leading?.06f:.03f))*amount;
        const float follow=amount*std::sin(phase-.389f+(side?0.f:XM_PI))*.023f;
        // Feet lag as the crown clears the water. Use a different release
        // for each ankle and rotate about the knee without stretching a shin.
        float toss=0.f,tip=0.f;
        if(!Flying() && Stage()==7 && !story.returnBegan){
            const bool swing=side==1;
            const float age=Crest()-(i?.117f:0.f)-(swing?0.f:.093f);
            auto floatUp=[](float s){
                const float kick=Fade(s,1.347f,1.813f)*(1.f-Fade(s,1.826f,2.211f));
                const float fall=Fade(s,1.936f,2.236f)*(1.f-Fade(s,2.251f,2.694f));
                return kick+.153f*fall;
            };
            const float travel=(swing?(i?.423f:.385f):.119f)*amount;
            toss=travel*floatUp(age);
            tip=travel*floatUp(age-.058f)*.48f;
        }
        const float flex=up+toss;
        const auto kneeLift=XMQuaternionRotationRollPitchYaw(flex,(side?-1.f:1.f)*.081f*flex,0.f);
        const auto trail=XMQuaternionRotationRollPitchYaw(.36f*up+follow+tip,0.f,(side?-1.f:1.f)*flex*.129f);
        const auto ankle=b[boot].p;
        const auto pivot=b[calf].p;
        const auto target=pivot+XMVector3Rotate(ankle-pivot,kneeLift);
        b[boot].p=target;b[toe].p=target+XMVector3Rotate(b[toe].p-ankle,trail);
        b[calf].q=XMQuaternionNormalize(XMQuaternionMultiply(b[calf].q,kneeLift));
        for(int j:{boot,toe})b[j].q=XMQuaternionNormalize(XMQuaternionMultiply(b[j].q,trail));
        // Turn the femur along its own axis. The knee stays down as the
        // lower leg follows the turn, away from the next pair of fingers.
        if(!i && !side && Stage()==7 && !Flying() && !story.returnBegan){
            const float heave=Crest();
            const float shift=Fade(heave,1.129f,1.559f)*(1.f-Fade(heave,2.041f,2.476f));
            const float heel=Fade(heave,1.476f,1.836f)*(1.f-Fade(heave,1.878f,2.162f));
            const float rad=(.137f*shift+.053f*heel)*amount;
            if(rad>0.f){
                const auto turn=XMQuaternionRotationAxis(b[calf-1].p-pivot,rad);
                for(int j:{boot,toe})b[j].p=pivot+XMVector3Rotate(b[j].p-pivot,turn);
                for(int j:{calf-1,calf,boot,toe})
                    b[j].q=XMQuaternionNormalize(XMQuaternionMultiply(b[j].q,turn));
            }
        }
    }
}
inline void Cling(GullhookArt::Studio::Pose& pose,int n,int i,float unit,float amount,float high,XMFLOAT3 intent={},float toAir=-1.f){
    if(n!=(i?67:62) || amount<=0.f)return;
    auto& b=pose.bone;
    const auto& r=crew.rider[i];
    const float age=Total()-std::max(crew.lastShot,crew.lastHit);
    const float recoil=Fade(age,0.f,.119f)*(1.f-Fade(age,.119f,.807f));
    const auto pivot=b[3].p;
    const float duck=.069f*recoil+.035f*r.lift-.035f*high;
    const auto lean=XMQuaternionRotationRollPitchYaw(duck+intent.x,.062f*r.twist+intent.y,.104f*r.lag+intent.z);
    auto distance=[](FXMVECTOR p){return XMVectorGetX(XMVector3Length(p));};
    auto rotated=[&](int j,FXMVECTOR q){return pivot+XMVector3Rotate(b[j].p-pivot,q);};
    auto valid=[&](FXMVECTOR q){
        for(int arm:{8,34}){
            const float upper=distance(b[arm+1].p-b[arm].p),lower=distance(b[arm+2].p-b[arm+1].p);
            const float span=distance(b[arm+2].p-rotated(arm,q));
            if(span>upper+lower-.004f/unit || span<std::abs(upper-lower)+.005f/unit)return false;
        }
        return true;
    };
    auto q=XMQuaternionSlerp(XMQuaternionIdentity(),lean,amount);
    if(!valid(q)){
        float lo=0.f,hi=amount;
        for(int pass=0;pass<9;++pass){
            float mid=.5f*(lo+hi);
            if(valid(XMQuaternionSlerp(XMQuaternionIdentity(),lean,mid)))lo=mid;else hi=mid;
        }
        q=XMQuaternionSlerp(XMQuaternionIdentity(),lean,lo);
    }
    auto adjust=[&](int j,FXMVECTOR rot,FXMVECTOR point){
        b[j].p=point;
        b[j].q=XMQuaternionNormalize(XMQuaternionMultiply(b[j].q,rot));
    };
    auto fromTo=[](FXMVECTOR x,FXMVECTOR y){
        auto u=XMVector3Normalize(x),v=XMVector3Normalize(y);
        return XMQuaternionNormalize(XMVectorSetW(XMVector3Cross(u,v),1.f+XMVectorGetX(XMVector3Dot(u,v))));
    };
    for(int j:{3,4,5,6,7,32,33,58})adjust(j,q,rotated(j,q));
    for(int j=62;j<n;++j)adjust(j,q,rotated(j,q));
    for(int arm:{8,34}){
        const auto old=b[arm].p,mid=b[arm+1].p,grip=b[arm+2].p;
        const auto a=rotated(arm,q);
        const float upper=distance(mid-old),lower=distance(grip-mid),length=distance(grip-a);
        const auto axis=XMVector3Normalize(grip-a);
        const auto advance=fromTo(grip-old,axis);
        const auto side=XMVector3Rotate(mid-old,advance);
        const auto pole=XMVector3Normalize(side-axis*XMVector3Dot(side,axis));
        const float along=(upper*upper-lower*lower+length*length)/std::max(.0001f,2.f*length);
        const float out=std::sqrt(std::max(0.f,upper*upper-along*along));
        const auto elbow=a+axis*along+pole*out;
        const auto move=fromTo(mid-old,elbow-a),flex=fromTo(grip-mid,grip-elbow);
        adjust(arm,move,a);
        adjust(arm+1,flex,elbow);
        adjust(arm+3,move,a+XMVector3Rotate(b[arm+3].p-old,move));
        adjust(arm+4,flex,elbow+XMVector3Rotate(b[arm+4].p-mid,flex));
    }
    const float sky=toAir>=0.f?toAir:(Flying()?1.f:0.f);
    FollowWake(pose,i,Total(),amount,sky,std::clamp(recoil+.4f*r.lift,-.21f,1.f));
}
// Signed angular changes from the articulated hand in the sea clips.
// All angles turn in the local tangent plane. Rebuild child positions from
// their original segments. No scaling or interpolation of finger lengths.
inline void HoldScutes(GullhookArt::Studio::Pose& p,int i,bool flying,float age){
    if(flying && (!crew.changing || age>=.326f))return;
    struct Pad {float x,z; float arc[16];};
    static constexpr Pad pad[]={
        {0.9855468f,0.1694035f,{6.000f,-5.160f,-14.679f,-26.238f,7.369f,-39.046f,-79.486f,21.566f,-16.552f,-51.697f,21.479f,-12.764f,-48.796f,27.988f,-10.308f,-44.147f}},
        {0.9993791f,-0.0352351f,{6.000f,-5.160f,-14.679f,-26.238f,10.298f,-32.175f,-72.677f,14.828f,-28.815f,-65.068f,20.609f,-11.809f,-46.206f,28.903f,-2.517f,-26.952f}},
        {0.9835785f,0.1804810f,{6.000f,-5.160f,-14.679f,-26.238f,6.697f,-39.001f,-77.509f,17.431f,-18.754f,-45.351f,16.820f,-15.894f,-45.143f,22.695f,-9.665f,-38.691f}},
        {0.9938261f,-0.1109494f,{6.000f,-5.160f,-14.679f,-26.238f,10.828f,-30.997f,-66.301f,18.021f,-21.412f,-50.736f,17.925f,-19.679f,-54.079f,23.522f,-12.507f,-41.246f}}
    };
    const float handoff=flying?age:Stage()==7?(story.returnBegan?
        std::min(0.f,Elapsed()-story.surfAt-12.98f):-1.f):.0f;
    auto& b=p.bone;
    for(int side=0;side<2;++side){
        // Joe reaches the upper hold with his right hand before takeoff.
        // Uncurl as the wrist turns so the old grip doesn't turn into
        // the new one. The other three hands leave on the lift itself.
        const float carry=!i && !side?1.f-Fade(handoff,-.36f,-.035f):1.f-Fade(handoff,.0f,.326f);
        const auto& bend=pad[i*2+side];
        const int wrist=side?36:10;
        const float lead=(i?.097f:0.f)+(!side?.042f:0.f);
        const float stamp=age-lead;
        const float start=!flying && Stage()==7?1.f-Fade(stamp,.036f,.814f):0.f;
        const float free=Fade(handoff,-.717f,side?-.203f:-.322f);
        const float set=Fade(stamp,1.209f,1.457f)*(1.f-Fade(stamp,1.499f,1.796f));
        const float loose=std::max(start,free);
        const auto axis=XMVectorSet(bend.x,0.f,bend.z,0.f);
        auto apply=[&](int k,float relax){
            const float tilt=(bend.arc[k]+relax)*carry;
            auto q=XMQuaternionRotationNormal(axis,-tilt*(XM_PI/180.f));
            // Joe's trailing little finger takes a shallower patch off to
            // the side. Fan the whole finger from the first knuckle.
            if(!i && !side && k>=13){
                const auto spread=XMQuaternionRotationNormal(XMVectorSet(0,1,0,0),6.25f*(XM_PI/180.f)*carry);
                q=XMQuaternionNormalize(XMQuaternionMultiply(q,spread));
            }
            const int joint=k?wrist+2+k:wrist;
            b[joint].q=XMQuaternionNormalize(XMQuaternionMultiply(b[joint].q,q));
            return q;
        };
        const auto hand=apply(0,5.32f*loose-.176f*set);
        for(int digit=0;digit<5;++digit){
            int previous=wrist;
            auto at=b[wrist].p;
            auto delta=hand;
            const float fan=.048f*float(4-digit);
            const float opening=!flying?1.f-Fade(stamp-fan,.017f,.79f):0.f;
            const float reach=std::max(opening,free);
            for(int j=0;j<3;++j){
                const int k=digit*3+j+1;
                const int joint=wrist+2+k;
                const auto origin=b[joint].p;
                b[joint].p=b[previous].p+XMVector3Rotate(origin-at,delta);
                const float relax=digit==0?(2.f+4.f*float(j)):j==0?1.98f:j==1?8.42f:22.36f;
                const float wave=.5f+.5f*std::sin(age*4.41f+float(i*7+side*4+digit));
                const float ease=reach*relax+.104f*wave*float(j);
                delta=apply(k,ease);
                at=origin;
                previous=joint;
            }
        }
    }
}
inline bool Mounted(int i,const CubeRigModelPose& cube,const XMMATRIX& previous,float unit){
    namespace Art=GullhookArt::Studio;
    if(Immersion() || !Nightwatch::Enabled())return false;
    const auto id=i?GullhookArt::Lola:GullhookArt::Joe;
    auto* lib=Art::Load(id);
    if(!lib || lib->joints.size()!=(i?67u:62u) || !lib->Find("WakeRide") || !lib->Find("CloudRide")
        || !lib->Find("TakeHold") || !lib->Find("SurgeUp"))return false;
    Art::ActingScope timed;
    auto& actor=*lib;
    const float mount=Mount();
    const bool flying=Flying();
    // Chapter time resets while the outgoing creature is still in view.
    // Keep the same grip and breathing clock until the new surface exists.
    const float clock=Total();
    static float seaStart[2]{};
    if(!flying && Stage()==7)seaStart[i]=clock-Crest();
    const float time=flying?std::max(0.f,ChangeAge()):(Stage()==7?Crest():std::max(2.31f,clock-seaStart[i]));
    const auto alignment=LiftAlignment();
    auto matrix=RidgeFrame(i,unit)*alignment;
    Art::Pose p;Art::FromRig(actor,p,cube);
    const char* action=flying?(time<3.8f?"SurgeUp":"CloudRide"):(time<2.3f?"TakeHold":"WakeRide");
    // The cut skips the approach. Both riders hit the surface with palms
    // already loaded, then settle independently into the moving hold.
    const float catchTime=i?1.69f:1.71f;
    const float phase=flying?(time>=3.8f?time-3.8f:time):
                      time<2.3f?catchTime+time*(1.f-catchTime/2.3f):time;
    if(!Art::Layer(actor,p,action,phase))return false;
    if(!flying && (Stage()>7 || story.returnBegan)){
        const float lead=Stage()==7?std::min(0.f,Elapsed()-story.surfAt-12.98f):0.f;
        if(lead>-.36f){
            const Art::Pose loaded=p;
            Art::Pose air;
            if(Art::Layer(actor,air,"SurgeUp",0.f))OverCrest(actor,p,loaded,air,i,lead,false);
        }
    }
    if(flying && crew.changing && time<.427f){
        const float handover=Fade(time,.0f,.355f);
        const float prev=clock-seaStart[i]-time;
        if(handover<1.f){
            Art::Pose last,atLift,from;
            if(Art::Layer(actor,last,"WakeRide",prev+.31f*(1.f-std::exp(-time/.31f))) &&
                Art::Layer(actor,from,"WakeRide",prev) && Art::Layer(actor,atLift,"SurgeUp",0.f)){
                const Art::Pose air=p;
                CrossRidge(actor,p,last,from,atLift,handover);
                OverCrest(actor,p,last,air,i,time,true);
            }
        }
    }
    // Relax at the end of the climb. A small lag in the head follows turns.
    const auto& rider=crew.rider[i];
    const float high=flying?Fade(time,20.7f,27.6f):0.f;
    const float glance=(i?1.f:-1.f)*(.16f*high+.078f*std::sin(.67f*clock));
    Art::Gaze(actor,p,XMQuaternionRotationRollPitchYaw(-.086f*high+.073f*rider.lift,
        .126f*rider.twist+glance,-.058f*rider.lag),mount);
    auto intent=RideCall(actor,p,i,flying,time);
    if(!flying && Stage()==7 && time<2.2f){
        // A staggered weight shift against the acceleration. The existing
        // two-link solver keeps both palms at their authored contacts.
        const float beat=time-(i?.096f:0.f);
        const float load=Fade(beat,-.09f,.217f)*(1.f-Fade(beat,.254f,.91f));
        const float recover=Fade(beat,.73f,1.386f)*(1.f-Fade(beat,1.41f,2.061f));
        intent.x+=.121f*load-.064f*recover;
        intent.z+=(i?-.061f:.053f)*(load-.43f*recover);
    }
    Art::Reading(actor,p,id,action);
    Cling(p,int(actor.joints.size()),i,unit,flying?1.f:.45f+.55f*Fade(time,.22f,1.86f),high,intent,flying?Fade(time,0.f,1.814f):0.f);
    HoldScutes(p,i,flying,time);
    XMStoreFloat3(&crew.rider[i].head,XMVector3TransformCoord(p.bone[actor.Joint("head")].p,matrix));
    const auto platform=RidgeAxes(Plate(flying))*At(Mid())*alignment;
    V spot{};XMStoreFloat3(&spot,platform.r[3]);
    auto axes=platform;axes.r[3]=XMVectorSet(0,0,0,1);
    Art::groundLight.Ride(i,actor,p,matrix,axes,spot,1.f);
    Art::Mark(id,previous,matrix,p,actor,action,-1);
    if(Review()){
        // Record the actual support origin separately from the camera.
        if(i==0 && !flying && time<=1.205f && Stage()==7){
            const auto centre=Base();
            char location[180]{};
            std::snprintf(location,sizeof location,"age %.8f centre %.8f %.8f %.8f scale %.8f",time,centre.x,centre.y,centre.z,Scale());
            WriteRuntimeDiagnostic("studio_crest_origin",location);
        }
        Art::ReviewPose(actor,p,id,matrix,action,-1,&platform,time);
        // Full body skin for the first seconds of the optional rotating model.
        if(!i && !flying && Stage()==7 && time<3.58f &&
            TownEnvironmentFlag(L"PIRATEDX_STUDIO_KINESIS",false)){
            static std::ofstream output=[](){
                wchar_t path[2048]{},saved[2048]{};
                const auto a=GetEnvironmentVariableW(L"PIRATEDX_UI_VALIDATION_DIRECTORY",path,2048);
                const auto b=GetEnvironmentVariableW(L"PIRATEDX_SAVE_DIRECTORY",saved,2048);
                if(a && a<2048 && a==b && std::wstring(path)==saved &&
                   std::wstring(path).find(L"ui_validation")!=std::wstring::npos)
                    return std::ofstream(std::filesystem::path(path)/L"brio.plate",std::ios::binary);
                return std::ofstream();
            }();
            if(output.is_open() && output){
                const auto& rest=PirateLeviathanBaseModel::kPartBindOrigins;
                const auto& shell=Sea::Model::world;
                static_assert(sizeof(shell)==8*sizeof(XMFLOAT4X4));
                static_assert(sizeof(rest)==8*sizeof(XMFLOAT3));
                const auto centre=Base();
                const float stamp[]={Elapsed(),Total(),time,centre.x,centre.y,centre.z};
                output.write(reinterpret_cast<const char*>(stamp),sizeof(stamp));
                output.write(reinterpret_cast<const char*>(rest.data()),sizeof(rest));
                output.write(reinterpret_cast<const char*>(shell.data()),sizeof(shell));
            }
        }
        static float next[2]{};
        if(time<=.6f || Total()>=next[i] || Total()<next[i]-.75f){
            next[i]=Total()+.35f;
            const auto hip=XMVector3TransformCoord(p.bone[actor.Joint("pelvis")].p,matrix);
            const auto left=XMVector3TransformCoord(p.bone[actor.Joint("hand_l")].p,matrix);
            const auto right=XMVector3TransformCoord(p.bone[actor.Joint("hand_r")].p,matrix);
            char info[470]{};
            std::snprintf(info,sizeof info,"id=%d sky=%d stage=%d total=%.5f age=%.5f amount=%.4f hip=(%.6f,%.6f,%.6f) left=(%.6f,%.6f,%.6f) right=(%.6f,%.6f,%.6f)",
                i,int(flying),Stage(),Total(),time,mount,XMVectorGetX(hip),XMVectorGetY(hip),XMVectorGetZ(hip),
                XMVectorGetX(left),XMVectorGetY(left),XMVectorGetZ(left),XMVectorGetX(right),XMVectorGetY(right),XMVectorGetZ(right));
            WriteRuntimeDiagnostic("studio_seat",info);
        }
    }
    return Art::Submit(id,actor,p,matrix,g_dynamicObjects);
}

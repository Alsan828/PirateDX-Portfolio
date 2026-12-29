#pragma once
// Included inside GullhookArt. Project the animated contact points into the
// local sky fill of the sand. Nothing is baked into the heightfield or save.
namespace Studio {
struct GroundLight {
    // x,y,z = world position, w = metres to scene units. See SurfaceShader.
    struct CastLight { XMFLOAT4 pelvis,heel[2],toe[2],knee[2],hand[2],digit[2]; };
    struct SideLight { XMFLOAT4 heel,knee,elbow,wrist,knuckle,end[5]; };
    struct WakeLight { XMFLOAT4 pelvis,chest,head; SideLight arm[2]; };
    struct Message { XMFLOAT4 active; CastLight body[2]; XMFLOAT4 plate[3]; WakeLight rider[2]; };
    static_assert(sizeof(Message)==(23+3+46)*16);
    Message data{};
    ComPtr<ID3D11Buffer> buffer;

    void Clear(){ data.active={}; data.plate[0]={}; }
    // The shrine and the rider use separate scenes. The three axes here
    // transform a palm sample to the actual dial, including the pickup blend.
    void RestOnPalm(const XMFLOAT3& center,const XMMATRIX& basis,float diameter){
        if(diameter<.006f)return;
        XMStoreFloat4(&data.plate[0],XMVectorSetW(basis.r[0]/diameter,center.x));
        XMStoreFloat4(&data.plate[1],XMVectorSetW(basis.r[1]/diameter,center.y));
        XMStoreFloat4(&data.plate[2],XMVectorSetW(basis.r[2]/diameter,center.z));
    }
    void Add(Id id,const Library& m,const Pose& p,const XMMATRIX& world){
        if(id>Joe || m.cursor || g_game.mode!=PlayerMode::IslandWalk)return;
        const int chapter=PiratePrologue::Stage();
        if(chapter<3 || chapter>5)return;
        const float unit=XMVectorGetX(XMVector3Length(world.r[0]));
        if(unit<.34f || unit>.48f)return;
        const auto point=[&](XMVECTOR x){
            XMFLOAT4 out;
            XMStoreFloat4(&out,XMVectorSetW(XMVector3TransformCoord(x,world),unit));
            return out;
        };
        const int pelvis=m.Joint("pelvis");
        if(pelvis<0)return;
        auto& a=data.body[id];
        a.pelvis=point(p.bone[pelvis].p);
        for(int j=0;j<2;++j){
            const int ankle=m.Joint(j?"foot_l":"foot_r"),ball=m.Joint(j?"ball_l":"ball_r");
            const int knee=m.Joint(j?"calf_l":"calf_r"),hand=m.Joint(j?"hand_l":"hand_r");
            if(std::min({ankle,ball,knee,hand})<0)return;
            // Plantar axis in the bind mesh. A separate forefoot joint lets
            // the heel lift in a stride and when resting on one knee.
            const auto tread=[&](int k,float z){
                auto& joint=p.bone[k];
                const auto local=XMVectorSet(0.f,-m.joints[k].centre.y,z,0);
                return point(joint.p+XMVector3Rotate(local,joint.q));
            };
            a.heel[j]=tread(ankle,-.021f);
            a.toe[j]=tread(ball,.021f);
            a.knee[j]=point(p.bone[knee].p);
            a.hand[j]=point(p.bone[hand].p);
            a.digit[j]=a.hand[j];
            const int tip=m.Joint(j?"index_03_l":"index_03_r");
            const int middle=m.Joint(j?"index_02_l":"index_02_r");
            if(tip>=0 && middle>=0){
                const auto finger=XMLoadFloat3(&m.joints[tip].centre)-XMLoadFloat3(&m.joints[middle].centre);
                a.digit[j]=point(p.bone[tip].p+.894f*XMVector3Rotate(finger,p.bone[tip].q));
            }
        }
        data.active.x=1257.f;
        data.active.w=chapter==3 && PiratePrologue::Auto()?PiratePrologue::InvestigationAge():-1.f;
        (id==Bell?data.active.y:data.active.z)=1.f;
    }
    // Pins for the creature's curved surface. Each endpoint shares
    // the same animated frame and scale as the skin submitted below.
    void Ride(int rider,const Library& m,const Pose& p,const XMMATRIX& world,
              const XMMATRIX& axes,const XMFLOAT3& seat,float strength){
        if(unsigned(rider)>1u || m.joints.size()!=(rider?67u:62u) || strength<=0.f)return;
        const float unit=XMVectorGetX(XMVector3Length(world.r[0]));
        if(unit<.55f || unit>.78f)return;
        const auto point=[&](XMVECTOR x){
            XMFLOAT4 value;
            XMStoreFloat4(&value,XMVectorSetW(XMVector3TransformCoord(x,world),unit));
            return value;
        };
        auto& a=data.rider[rider];
        a.pelvis=point(p.bone[1].p);
        a.chest=point(p.bone[4].p);
        a.head=point(p.bone[6].p);
        for(int side=0;side<2;++side){
            auto& b=a.arm[side];int k=26*side;
            b.heel=point(p.bone[k+30].p);
            b.knee=point(p.bone[k+29].p);
            b.elbow=point(p.bone[k+9].p);
            b.wrist=point(p.bone[k+10].p);
            b.knuckle=point((p.bone[k+16].p+p.bone[k+22].p)*.5f);
            for(int j=0;j<5;++j){
                const int end=k+15+j*3;
                const auto v=XMLoadFloat3(&m.joints[end].centre)-XMLoadFloat3(&m.joints[end-1].centre);
                b.end[j]=point(p.bone[end].p+XMVector3Rotate(v*.848f,p.bone[end].q));
            }
        }
        data.active.x=1863.f;
        (rider==0?data.active.y:data.active.z)=strength;
        // Scale texture coordinates and cast shadows in the moving frame.
        XMStoreFloat4(&data.plate[0],XMVectorSetW(axes.r[0],seat.x));
        XMStoreFloat4(&data.plate[1],XMVectorSetW(axes.r[1],seat.y));
        XMStoreFloat4(&data.plate[2],XMVectorSetW(axes.r[2],seat.z));
    }
    bool Bind(ID3D11Device* dx,ID3D11DeviceContext* ctx,ComPtr<ID3D11Buffer>& previous){
        if(!data.active.x || !PiratePrologue::Active() || !dx || !ctx)return false;
        static const bool omit=PiratePrologue::Review() && TownEnvironmentFlag(L"PIRATEDX_STUDIO_NOFOOT",false);
        if(omit)return false;
        if(!buffer){
            D3D11_BUFFER_DESC desc{};
            desc.ByteWidth=UINT(sizeof(data));desc.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
            desc.Usage=D3D11_USAGE_DEFAULT;
            if(FAILED(dx->CreateBuffer(&desc,nullptr,buffer.GetAddressOf())))return false;
        }
        ctx->UpdateSubresource(buffer.Get(),0,nullptr,&data,0,0);
        ctx->PSGetConstantBuffers(1,1,previous.GetAddressOf());
        ctx->PSSetConstantBuffers(1,1,buffer.GetAddressOf());
        return true;
    }
};
inline GroundLight groundLight;
}

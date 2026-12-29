#pragma once
// Included inside Studio. Refit the coat profile in the rib frame after mixing
// gait, braking and the previous gesture. The uploaded mesh stays untouched.
struct ArmPassage {
    static constexpr int Levels=47,Facets=20;
    struct Probe {
        XMFLOAT3 rest;XMFLOAT4 weights;
        uint8_t joint[4];
        XMVECTOR At(const XMMATRIX* bones)const{
            const auto x=XMLoadFloat3(&rest);
            auto v=XMVector3TransformCoord(x,bones[joint[0]])*weights.x;
            if(weights.y>.000001f)v+=XMVector3TransformCoord(x,bones[joint[1]])*weights.y;
            if(weights.z>.000001f)v+=XMVector3TransformCoord(x,bones[joint[2]])*weights.z;
            if(weights.w>.000001f)v+=XMVector3TransformCoord(x,bones[joint[3]])*weights.w;
            return XMVectorSetW(v,0);
        }
    };
    std::vector<Probe> coat,hand[2];
    XMFLOAT2 slope[Facets]{};
    XMVECTOR offset[2]{};
    int shoulder[2]{};
    void Fit(const Library& m){
        shoulder[0]=m.Joint("upperarm_r");
        shoulder[1]=m.Joint("upperarm_l");
        const int neck=m.Joint("neck_01");
        if(neck<0 || shoulder[0]<0 || shoulder[1]<0)return;
        const float top=m.joints[neck].centre.y+.047f;
        for(int i=0;i<Facets;++i){
            const float a=XM_2PI*i/float(Facets);
            slope[i]=XMFLOAT2(std::cos(a),std::sin(a));
        }
        // Rest-space thinning is deterministic and runs once per performer.
        // Store weights as well as positions so a satchel can move independently.
        std::vector<uint8_t> grid(1u<<20,0);
        const auto right=m.joints[m.Joint("hand_r")].centre;
        const auto left=m.joints[m.Joint("hand_l")].centre;
        for(const auto& v:m.points){
            const auto group=m.joints[v.joints[0]].source;
            const bool finger=group==9 || group==14;
            const bool sleeve=group==8 || group==13;
            if(sleeve){
                const auto& wrist=group==13?right:left;
                const float a=v.xyz.x-wrist.x,b=v.xyz.y-wrist.y,c=v.xyz.z-wrist.z;
                if(a*a+b*b+c*c>.023104f)continue;
            }
            if(!finger && !sleeve && ((group>=6 && group<=15) || v.xyz.y<.481f || v.xyz.y>top))continue;
            const float s=finger?93.f:sleeve?69.f:42.f;
            const auto key=[s](float a){return unsigned(int(std::floor(a*s)));};
            const auto h=(key(v.xyz.x)*73856093u^key(v.xyz.y)*19349663u^key(v.xyz.z)*83492791u)&((1u<<20)-1u);
            if(grid[h])continue;
            grid[h]=1;
            Probe q{v.xyz,v.weights,{v.joints[0],v.joints[1],v.joints[2],v.joints[3]}};
            if(finger || sleeve)hand[group>=12?0:1].push_back(q);
            else coat.push_back(q);
        }
    }
    struct Slice { float r[Facets]; };
    static float Level(XMVECTOR v){return 34.f+XMVectorGetY(v)*36.f;}
    void Profile(const XMMATRIX* skin,Slice* grid)const{
        for(int i=0;i<Levels;++i)for(float& k:grid[i].r)k=-1.f;
        for(const auto& v:coat){
            const auto x=v.At(skin);
            const int row=int(std::floor(Level(x)+.5f));
            if(row<0 || row>=Levels)continue;
            const float a=XMVectorGetX(x),b=XMVectorGetZ(x);
            for(int k=0;k<Facets;++k)
                grid[row].r[k]=std::max(grid[row].r[k],a*slope[k].x+b*slope[k].y);
        }
    }
    XMVECTOR Demand(int side,const Slice* grid,XMVECTOR x,XMVECTOR pivot)const{
        const float f=Level(x);
        const int row=int(std::floor(f));
        if(row<1 || row+2>=Levels)return XMVectorZero();
        const float blend=f-row;
        const float a=XMVectorGetX(x),b=XMVectorGetZ(x);
        float gap=-3.f,runner=-3.f;
        int normal=0,other=0;
        for(int k=0;k<Facets;++k){
            if((side==0?-1.f:1.f)*slope[k].x>.12f)continue;
            const float h0=grid[row].r[k],h1=grid[row+1].r[k];
            const float h=h0+(h1-h0)*blend;
            const float g=a*slope[k].x+b*slope[k].y-h;
            if(g>.0242f)return XMVectorZero();
            if(g>gap){runner=gap;other=normal;gap=g;normal=k;}
            else if(g>runner){runner=g;other=k;}
        }
        const float mix=.5f*(1.f-Rise(gap-runner,0.f,.014f));
        const auto dir=XMVector3Normalize(XMVectorSet(slope[normal].x*(1.f-mix)+slope[other].x*mix,0.f,
               slope[normal].y*(1.f-mix)+slope[other].y*mix,0));
        const auto axis=XMVector3Cross(x-pivot,dir);
        const float depth=.0242f-gap;
        return axis*(depth*Rise(depth,0.f,.02f)/(.0064f+Dot3(axis,axis)));
    }
    void Guide(const Library& m,Pose& p,float dt){
        if(coat.empty())return;
        const auto pivot=p.bone[4];
        const auto inv=XMQuaternionConjugate(pivot.q);
        XMMATRIX local[MaxJoints];
        for(int j=0;j<int(m.joints.size());++j){
            const auto r=XMQuaternionMultiply(p.bone[j].q,inv);
            const auto x=XMVector3Rotate(p.bone[j].p-pivot.p,inv)-XMVector3Rotate(CentreOf(m,j),r);
            local[j]=XMMatrixRotationQuaternion(r);
            local[j].r[3]=XMVectorSetW(x,1);
        }
        Slice grid[Levels];
        Profile(local,grid);
        for(int s=0;s<2;++s){
            const auto origin=p.bone[shoulder[s]].p;
            const auto root=XMVector3Rotate(origin-pivot.p,inv);
            auto turn=XMVectorZero();
            for(int pass=0;pass<3;++pass){
                const float size=Magnitude(turn);
                if(pass && size<.0004f)break;
                const auto rotation=pass?XMQuaternionRotationAxis(turn,size):XMQuaternionIdentity();
                auto guide=XMVectorZero();float norm=0.f,longest=0.f;
                for(const auto& v:hand[s]){
                    const auto x=v.At(local);
                    const auto y=pass?root+XMVector3Rotate(x-root,rotation):x;
                    const auto correction=Demand(s,grid,y,root);
                    const float d=Dot3(correction,correction);
                    if(d<.00000001f)continue;
                    const float w=d*d;
                    guide+=correction*w;norm+=w;longest=std::max(longest,d);
                }
                if(norm<=1.e-16f)break;
                turn=LimitLength(turn+XMVector3Normalize(guide/norm)*std::sqrt(longest),.347f);
            }
            const float speed=Magnitude(turn)>Magnitude(offset[s])?20.7f:21.9f;
            const float u=1.f-std::exp(-speed*dt);
            const auto next=XMVectorLerp(offset[s],turn,u);
            // Release tangentially as the normal turns around the coat's edge.
            const float size=Magnitude(turn);
            const auto axis=turn/std::max(.0001f,size);
            offset[s]=next+axis*std::max(0.f,size-.0091f-Dot3(next,axis));
            const float delta=Magnitude(offset[s]);
            if(delta<.00001f)continue;
            const auto q=XMQuaternionRotationAxis(XMVector3Rotate(offset[s],pivot.q),delta);
            for(int j=0;j<int(m.joints.size());++j){
                const auto g=m.joints[j].source;
                if(s==0?(g<12 || g>14):(g<7 || g>9))continue;
                p.bone[j].p=origin+XMVector3Rotate(p.bone[j].p-origin,q);
                p.bone[j].q=XMQuaternionMultiply(p.bone[j].q,q);
            }
        }
    }
};

#pragma once
// Art pass for the hold. Part of DeepWater. All pieces are reusable render
// meshes: no colliders, dynamic texture uploads or simulated rigid bodies.
namespace Hold {
using Pos=XMFLOAT3;
inline RenderMesh chest,cask,rig;
inline XMFLOAT4X4 inverse[4]{};
inline Pos oak{.647f,.373f,.158f},edge{.892f,.586f,.31f},pitch{.09f,.052f,.034f};
inline Pos rope{.54f,.379f,.172f},iron{.161f,.184f,.201f},stud{1.021f,.76f,.296f};
inline Pos T(Pos c,float a){return {c.x*a,c.y*a,c.z*a};}
inline Pos D(Pos p,Pos d,float f=1.f){return {p.x+d.x*f,p.y+d.y*f,p.z+d.z*f};}
inline Pos Basis(XMVECTOR v){
    Pos p;XMStoreFloat3(&p,v);return p;
}
inline void Beam(CpuMesh& m,Pos p,Pos q,float radius,float halfDepth,Pos color){
    auto axis=XMVector3Normalize(XMLoadFloat3(&q)-XMLoadFloat3(&p));
    const auto u=XMVector3Normalize(XMVector3Cross(axis,XMVectorSet(0,0,1,0)));
    const auto v=XMVector3Cross(axis,u);
    const Pos x=Basis(u*radius),z=Basis(v*halfDepth);
    Pos a[4],b[4];
    for(int i=0;i<4;++i){
        const Pos delta=D(T(x,i==0||i==3?-1.f:1.f),z,i<2?-1.f:1.f);
        a[i]=D(p,delta);b[i]=D(q,delta);
    }
    for(int i=0;i<4;++i){
        const int j=(i+1)%4;
        AddQuad(m,a[i],b[i],b[j],a[j],T(color,.814f+.13f*i));
    }
    AddQuad(m,a[0],a[1],a[2],a[3],T(color,.75f));
    AddQuad(m,b[3],b[2],b[1],b[0],color);
}
inline RenderMesh Case(){
    CpuMesh m;
    auto box=[&](Pos p,Pos half,Pos c){AddBox(m,p,half,c,1.f,false,false,false);};
    box({},{.353f,.233f,.249f},pitch);
    for(int k=0;k<6;++k){
        const float x=.118f*(k-2.5f);
        box({x,0,0},{.057f,.247f,.256f},T(oak,.756f+.49f*Random(9800+k)));
    }
    for(float s:{-1.f,1.f}){
        for(int k=0;k<4;++k){
            box({.356f*s,.113f*(k-1.5f),0},{.007f,.054f,.252f},T(oak,.752f+.391f*Random(127+k)));
        }
        for(float h:{-1.f,1.f}){
            box({0,.214f*h,.269f*s},{.36f,.035f,.014f},edge);
            box({.361f*s,.214f*h,0},{.016f,.035f,.281f},oak);
            box({.322f*h,0,.268f*s},{.035f,.18f,.013f},edge);
            box({.234f*s,.251f*h,0},{.015f,.0046f,.264f},iron);
            box({.233f*h,0,.258f*s},{.014f,.179f,.0041f},iron);
            for(float side:{-1.f,1.f}){
                box({.326f*side,.216f*h,.284f*s},{.028f,.033f,.003f},iron);
                box({.326f*side,.216f*h,.288f*s},{.007f,.007f,.004f},stud);
            }
        }
        // Brackets continue around the lid and the underside.
        box({0,.249f*s,.215f},{.353f,.0041f,.029f},edge);
        box({0,.249f*s,-.215f},{.353f,.0041f,.029f},T(edge,.883f));
        for(float z0:{-.171f,.171f}){
            box({0,.248f*s,z0},{.349f,.0018f,.0041f},pitch);
            box({.376f*s,0,z0},{.003f,.193f,.012f},iron);
            for(float h:{-.151f,.151f})
                box({.379f*s,h,z0},{.003f,.009f,.009f},stud);
        }
        const float z=.273f*s;
        Beam(m,{-.282f,-.155f,z},{.282f,.155f,z},.027f,.009f,edge);
        Beam(m,{-.282f,.155f,z+.006f*s},{.282f,-.155f,z+.006f*s},.027f,.009f,T(edge,.893f));
        box({0,0,.296f*s},{.037f,.039f,.008f},iron);
        box({0,0,.306f*s},{.018f,.018f,.004f},stud);
        box({.371f*s,.042f,0.f},{.009f,.027f,.092f},pitch);
    }
    return CreateRenderMesh(std::move(m));
}
inline RenderMesh Barrel(){
    CpuMesh m;
    constexpr unsigned count=22u;
    const auto radius=[](float h){return .292f-.392f*h*h;};
    const auto p=[&](float j,float h,float f=0.f){
        const float a=j*(XM_2PI/count),r=radius(h)+f;
        return Pos{r*std::cos(a),h,r*std::sin(a)};
    };
    for(unsigned i=0;i<count;++i){
        const float j=float(i),a=j+.015f,b=j+.985f;
        const Pos c=T(oak,.723f+.516f*Random(1793+i));
        for(int k=0;k<8;++k){
            const float h=(k-4.f)*.092f;
            AddQuad(m,p(a,h),p(b,h),p(b,h+.092f),p(a,h+.092f),c);
            AddQuad(m,p(b,h),p(b+.03f,h),p(b+.03f,h+.092f),p(b,h+.092f),pitch);
        }
        for(float side:{-1.f,1.f}){
            for(float at:{.145f,.316f}){
                const float lo=side*at-.023f,hi=side*at+.023f;
                AddQuad(m,p(j,lo,.009f),p(j+1.f,lo,.009f),p(j+1.f,hi,.009f),p(j,hi,.009f),iron);
                AddQuad(m,p(j,hi,.009f),p(j+1.f,hi,.009f),p(j+1.f,hi,-.006f),p(j,hi,-.006f),T(stud,.65f));
                if(i%3==0)AddBox(m,p(j+.5f,side*at,.009f),{.008f,.008f,.008f},stud,1,false,false,false);
            }
            const float y=side*.368f;
            const auto u=p(j,y),v=p(j+1,y),r=p(j,y,-.022f),s=p(j+1,y,-.022f);
            if(side>0.f)AddQuad(m,u,v,s,r,edge);else AddQuad(m,r,s,v,u,edge);
            const Pos center{0,y,0};
            AddTriangle(m,center,side>0?r:s,side>0?s:r,T(oak,.721f));
        }
    }
    return CreateRenderMesh(std::move(m));
}
// Tapered sections can run along an arbitrary axis. Follow a single strip
// of grain from collar to collar and let the split ends keep unique lengths.
inline void Round(CpuMesh& m,Pos a,Pos b,float r0,float r1,Pos color,unsigned count=14,
                  float splinter=0.f){
    auto length=XMLoadFloat3(&b)-XMLoadFloat3(&a);
    const auto axis=XMVector3Normalize(length);
    const auto u=XMVector3Normalize(XMVector3Cross(axis,
        std::abs(XMVectorGetZ(axis))>.81f?XMVectorSet(0,1,0,0):XMVectorSet(0,0,1,0)));
    const auto v=XMVector3Cross(axis,u);
    auto tip=[&](unsigned i,int end){
        const float phase=XM_2PI*float(i%count)/count;
        const auto normal=u*std::cos(phase)+v*std::sin(phase);
        const float j=end?splinter*(.021f+Random(212+i%count)*(i%count%3==1?.43f:1.f)):0.f;
        return Basis(XMLoadFloat3(&a)+length*float(end)+normal*(end?r1:r0)+axis*j);
    };
    for(unsigned i=0;i<count;++i){
        const auto A=tip(i,0),B=tip(i+1,0),C=tip(i+1,1),E=tip(i,1);
        AddQuad(m,A,E,C,B,T(color,.763f+.33f*Random(i+99)));
        AddTriangle(m,a,A,B,T(color,.73f));
        AddTriangle(m,b,C,E,splinter?T(edge,1.147f):color);
    }
}
inline RenderMesh Shroud(){
    CpuMesh m;
    Round(m,{0,0,0},{0,-1.852f,0},.135f,.152f,oak,31,.584f);
    Round(m,{0,0,0},{0,1.982f,0},.135f,.092f,oak,29,.396f);
    for(float y:{-1.48f,-1.056f,.289f,.865f,1.657f}){
        const float r=.15f-.018f*y;
        Round(m,{0,y-.057f,0},{0,y+.057f,0},r,r,iron,22);
        Round(m,{0,y-.053f,0},{0,y-.045f,0},r+.003f,r+.003f,stud,22);
    }
    const Pos joint{0,.589f,.147f};
    Round(m,joint,{-1.37f,.515f,.165f},.081f,.054f,edge,14,.352f);
    Round(m,joint,{1.839f,.69f,.119f},.081f,.045f,edge,14,.116f);
    for(int i=0;i<6;++i){
        const float x=.196f+.029f*i;
        for(float k:{1.f,-1.f}){
            const Pos root{k*x,.588f+.055f*k*x,.147f};
            Round(m,root,D(root,{.026f*k,.003f,0}),.087f,.087f,T(rope,.67f+.3f*(i%2)),16);
        }
        const float y=.38f+.028f*i;
        Round(m,{0,y,0},{0,y+.025f,0},.144f,.144f,rope);
    }
    // A torn corner of canvas. Loops of parted rigging give the fracture
    // a readable silhouette against the surface light.
    auto sail=[](int j,float v){
        const float u=j/26.f,x=.244f+1.473f*u;
        const float cut=(.146f+.824f*(1.f-u))*(.726f+.433f*Random(43+j));
        return Pos{x-.145f*v+.068f*v*std::sin(14.f*u),.595f+.053f*x-v*cut,
            .172f+.261f*v*(1.f-u)+(.025f+.064f*v)*std::sin(36.f*u-2.19f*v)};
    };
    for(int i=0;i<26;++i)for(int k=0;k<5;++k){
        const float v=.2f*k;
        const auto a=sail(i,v),b=sail(i+1,v),c=sail(i+1,v+.2f),d=sail(i,v+.2f);
        const Pos cloth=T(k==0?Pos{.154f,.176f,.205f}:Pos{.653f,.553f,.389f},.791f+.177f*Random(i+32));
        AddQuad(m,a,b,c,d,cloth);AddQuad(m,a,d,c,b,cloth);
    }
    for(int k:{-1,1}){
        Pos last{0,1.717f,0};
        for(int j=1;j<=18;++j){
            const float u=float(j)/18.f;
            const Pos point{k*(k<0?1.16f:1.62f)*u,1.72f-1.13f*u-.074f*std::sin(u*XM_PI),.145f*u};
            Round(m,last,point,.012f,.012f,rope,5);
            last=point;
        }
        for(int j=1;j<=26;++j){
            const float u=float(j)/26.f;
            const Pos point{k*(k<0?1.16f:1.62f)+.417f*u*std::sin(7.3f*u+.489f*k),.59f-1.62f*u,
                          .145f+.477f*u*u+.186f*u*std::cos(11.f*u)};
            Round(m,last,point,.011f,.011f,rope,5);
            last=point;
        }
    }
    return CreateRenderMesh(std::move(m));
}
inline void Prepare(){chest=Case();cask=Barrel();rig=Shroud();}

// Independent water entry times, terminal velocities and drag. Positions
// are fixed in the wreck frame. Never rotate the set with Bell's close-up.
inline void Sink(float t){
    struct Drift{
        RenderMesh* mesh;
        Pos offset,attitude,spin;
        float birth,rate,size;
    };
    const Drift cargo[]={
        {&rig, {3.15f,.26f,-3.16f},{.48f,-.53f,.794f},{.099f,.077f,-.083f},.911f,.941f,1.07f},
        {&chest,{-3.22f,-.127f,-1.57f},{-.68f,-.46f,.32f},{-.365f,.211f,.231f},.981f,1.188f,1.f},
        {&cask,{-1.43f,-.19f,-3.76f},{-.04f,.12f,.68f},{.117f,.183f,.396f},.56f,.739f,.92f},
        {&chest,{.134f,-.029f,-4.21f},{-.818f,.612f,.71f},{.128f,.46f,-.159f},1.183f,.626f,.726f},
        {&cask,{3.33f,-.061f,-.62f},{.365f,.368f,1.1f},{-.371f,.06f,-.22f},1.061f,1.638f,.891f}
    };
    for(auto& m:inverse)m=XMFLOAT4X4{};
    if(t<.53f || t>30.f)return;
    for(int i=0;i<int(std::size(cargo));++i){
        const auto& piece=cargo[i];
        const float age=t-piece.birth;
        if(age<0.f)continue;
        const float brake=1.f-std::exp(-2.6f*age);
        const float down=age*piece.rate+brake*(.72f+.057f*i);
        if(down>15.5f)continue;
        const float sway=age*.621f+2.41f*i;
        const Pos p=Flotsam(piece.offset.x+.276f*std::sin(sway)+.135f*age,
            piece.offset.y-down+.095f*std::cos(sway*1.3f),
            piece.offset.z-(.091f+.037f*i)*age+.34f*std::sin(.736f*sway));
        // Angular momentum decays much faster than linear descent.
        const Pos ang=D(piece.attitude,piece.spin,brake*1.93f+.252f*age);
        const auto matrix=XMMatrixScaling(piece.size,piece.size,piece.size)*
            XMMatrixRotationRollPitchYaw(ang.x,ang.y,ang.z)*XMMatrixRotationY(story.castYaw)
            *XMMatrixTranslation(p.x,p.y,p.z);
        if(i>0)XMStoreFloat4x4(&inverse[i-1],XMMatrixInverse(nullptr,matrix));
        Object obj;obj.mesh=*piece.mesh;obj.position=p;
        obj.graphicsGroup=PirateGraphics::RenderGroup::Actors;
        obj.scale={piece.size,piece.size,piece.size};
        SetObjectWorldOverride(obj,matrix);
        obj.excludeFromWaterReflection=true;obj.directionalShadowDisabled=true;
        g_dynamicObjects.push_back(std::move(obj));
    }
}
}

#pragma once
// In GullhookArt. The rigid rig authored its prop socket for a block hand.
// Follow the skinned palm instead, retaining the action's orientation and the
// third-person visual scale. No changes to the pose, contact or hit sampling.
// Negative values are display-only families, never inventory indices.
constexpr int PropShort=-2,PropLong=-3;
inline bool CarriesProp(Id id,int item){
    return id<=Raider && (item==1 || item==10 || item==PropShort || item==PropLong);
}
inline Grip CarryFingers(Id id,Grip g,int item=1){
    if(id==Rex || id==Raider){
        g.center=id==Rex?.248f:.249f;
        g.midZ=id==Rex?.090f:.094f;
    }
    g.right=id==Lola?.71f:.88f;
    if(item==PropShort || item==PropLong){
        g.right=id==Lola?.92f:.87f;
        if(item==PropLong)g.left=id==Lola?.94f:.86f;
    }
    return g;
}
inline XMVECTOR Palm(Id id,const CubeRigModelPose& pose){
    const auto& wrist=pose.nodes[static_cast<size_t>(CubeRigNodeId::RightWrist)];
    constexpr XMFLOAT3 anchors[]={{-.012f,-.086f,.055f},{-.005f,-.090f,.030f},
        {-.003f,-.079f,.019f},{-.020f,-.090f,.040f},{-.005f,-.090f,.040f}};
    return XMVector3TransformCoord(XMLoadFloat3(&anchors[id]),wrist);
}
inline XMMATRIX CarriedProp(Id id,int item,const CubeRigModelPose& pose){
    const auto& socket=pose.nodes[static_cast<size_t>(CubeRigNodeId::WeaponGrip)];
    XMMATRIX mount=socket;
    mount.r[3]=Palm(id,pose);
    if(item==PropShort || item==PropLong){
        // These meshes were authored along +X while the legacy socket
        // followed +Y. Use a common palm frame in the editor and world.
        // Blend in a little forearm follow without inheriting wrist roll.
        auto forward=XMVector3Normalize(pose.nodes[14].r[3]-pose.nodes[13].r[3]);
        forward=XMVector3Normalize(XMVectorLerp(XMVectorSet(0,0,1,0),forward,item==PropLong?.26f:.46f));
        const auto side=XMVector3Normalize(XMVector3Cross(forward,XMVectorSet(0,1,0,0)));
        const auto up=XMVector3Cross(side,forward);
        mount=XMMATRIX(forward,up,side,mount.r[3]);
        // Mesh-space pivot at the actual solid, not the bounding-box
        // centre. These two art assets have different local origins.
        constexpr XMFLOAT3 right[]={{-.024f,-.094f,.049f},{-.027f,-.095f,.034f},
            {-.002f,-.093f,-.001f},{-.046f,-.094f,.040f},{-.020f,-.093f,.049f}};
        mount.r[3]=XMVector3TransformCoord(XMLoadFloat3(&right[id]),pose.nodes[14]);
        if(item==PropShort)
            return XMMatrixTranslation(.630f,.085f,0)*XMMatrixScaling(.35f,.35f,.35f)*mount;
        return XMMatrixTranslation(.350f,.020f,.005f)*XMMatrixScaling(.44f,.44f,.44f)*mount;
    }
    // Local centres from the authored PMESH vertices. The grip centres are
    // above mesh-space zero and must be subtracted *before* scaling.
    const auto pivot=item==10?XMMatrixTranslation(0,-.189f,0):XMMatrixTranslation(-.001f,-.2255f,-.0565f);
    constexpr float size=1.18f*2.f/3.f;
    return pivot*XMMatrixScaling(size,size,size)*mount;
}

// Resolve the support arm after all posture layers. The pole stays below
// the shoulder, with a soft reach limit to avoid locking the elbow.
inline void FramePropArms(CubeRigPose& p,Id role,int prop){
    if(role>Raider || p.nativeFrames || (prop!=PropShort && prop!=PropLong))return;
    using B=CubeRigNodeId;
    const bool both=prop==PropLong;
    const auto turn=[&](B node,float x,float y,float z){
        auto& r=p.rotations[size_t(node)];
        XMStoreFloat4(&r,XMQuaternionNormalize(XMQuaternionMultiply(
            XMLoadFloat4(&r),XMQuaternionRotationRollPitchYaw(x,y,z))));
    };
    turn(B::RightClavicle,.026f,-.06f,.022f);
    turn(B::RightShoulder,both?1.04f:.218f,both?-.19f:-.028f,both?.135f:.035f);
    turn(B::RightElbow,both?-1.54f:-.31f,.025f,-.045f);
    turn(B::RightWrist,both?.55f:.087f,-.024f,.024f);
    if(!both)return;
    const auto pose=EvaluateCubeRigModelPose(p);
    auto mount=CarriedProp(role,prop,pose);
    const auto aim=XMVector3TransformCoord(XMVectorSet(.10f,.006f,-.005f,1),mount);
    const auto palm=XMMatrixRotationRollPitchYaw(-1.17f,.41f,-.29f);
    // The skinned hand centres differ even after retargeting the arms.
    constexpr XMFLOAT3 left[]={{.024f,-.094f,.049f},{.027f,-.095f,.034f},
        {.002f,-.093f,-.001f},{.046f,-.094f,.040f},{.020f,-.093f,.049f}};
    const auto goal=aim-XMVector3TransformNormal(XMLoadFloat3(&left[role]),palm);
    const auto reach=goal-pose.nodes[7].r[3];
    const auto axis=XMVector3Normalize(reach);
    const auto pole=XMVectorSet(-.45f,-1.f,-.04f,0);
    const auto outward=XMVector3Normalize(pole-axis*XMVector3Dot(axis,pole));
    const float a=XMVectorGetX(XMVector3Length(XMLoadFloat3(&p.positions[8])));
    const float b=XMVectorGetX(XMVector3Length(XMLoadFloat3(&p.positions[9])));
    const float d=std::clamp(XMVectorGetX(XMVector3Length(reach)),.12f,a+b-.005f);
    const float along=.5f*(d+(a*a-b*b)/d);
    const auto elbow=axis*along+outward*std::sqrt(std::max(0.f,a*a-along*along));
    const auto frame=[&](int n,XMVECTOR goalVec){
        auto bind=XMVector3Normalize(XMLoadFloat3(&p.positions[n]));
        const auto unit=XMVector3Normalize(goalVec);
        const auto q=XMVectorSetW(XMVector3Cross(bind,unit),1.f+XMVectorGetX(XMVector3Dot(bind,unit)));
        return XMMatrixRotationQuaternion(XMQuaternionNormalize(q));
    };
    const auto upper=frame(8,elbow),lower=frame(9,axis*d-elbow);
    const auto local=[&](int n,const XMMATRIX& world,XMMATRIX parent){
        parent.r[3]=XMVectorSet(0,0,0,1);
        XMStoreFloat4(&p.rotations[n],XMQuaternionNormalize(XMQuaternionRotationMatrix(world*XMMatrixTranspose(parent))));
    };
    local(7,upper,pose.nodes[6]);local(8,lower,upper);local(9,palm,lower);
}

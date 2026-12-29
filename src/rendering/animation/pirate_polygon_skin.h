#pragma once
#include "pirate_polygon_hand_profile.h"
#include <cfloat>

// CPU reference shared by simulation-side pose/socket queries and rendering.
// Included after CubeRig and the Vertex/AuthoredNormalTangent stream layouts.
// This module never advances gameplay, emits damage, uploads or draws.
// The immutable PSKIN001 layout is shared with prospective native owners.
// Mutable pose/evaluation and the original reader below remain unchanged.
#include "resources/characters/pirate_polygon_skin_asset_cpu.h"

struct PolygonSkinPose
{
    std::vector<Vertex> vertices;
    std::vector<AuthoredNormalTangent> basis;
    std::vector<XMMATRIX> globals, skin;
    XMMATRIX rightGrip = XMMatrixIdentity();
    XMFLOAT3 boundsLow{}, boundsHigh{};
    float fistBlend = 0, handPoseTime = 0;
    bool handPoseInitialized = false;
};

void InitializePolygonNativeFrames(PolygonSkinAsset& asset)
{
    const auto bindPosition=[&](const std::string& name) {
        for (const auto& bone:asset.bones) if (bone.name==name)
            return XMMatrixInverse(nullptr,XMLoadFloat4x4(&bone.inverseBind)).r[3];
        throw std::runtime_error("Native anatomical landmark missing: "+name);
    };
    const XMVECTOR up=XMVector3Normalize(bindPosition("Neck")-bindPosition("Hips"));
    const XMVECTOR right=XMVector3Normalize(bindPosition("Shoulder_R")-bindPosition("Shoulder_L"));
    const XMVECTOR forward=XMVector3Normalize(XMVector3Cross(right,up));
    for (size_t i=0;i<asset.bones.size();++i)
    {
        auto& b=asset.bones[i];
        const XMMATRIX bind=XMMatrixInverse(nullptr,XMLoadFloat4x4(&b.inverseBind));
        XMStoreFloat4(&b.bindModelRotation,XMQuaternionNormalize(XMQuaternionRotationMatrix(bind)));
        int child=-1;
        switch (static_cast<CubeRigNodeId>(b.cube))
        {
        case CubeRigNodeId::LeftClavicle: child=int(CubeRigNodeId::LeftShoulder); break;
        case CubeRigNodeId::RightClavicle: child=int(CubeRigNodeId::RightShoulder); break;
        case CubeRigNodeId::LeftShoulder: child=int(CubeRigNodeId::LeftElbow); break;
        case CubeRigNodeId::RightShoulder: child=int(CubeRigNodeId::RightElbow); break;
        case CubeRigNodeId::LeftElbow: child=int(CubeRigNodeId::LeftWrist); break;
        case CubeRigNodeId::RightElbow: child=int(CubeRigNodeId::RightWrist); break;
        case CubeRigNodeId::LeftHip: child=int(CubeRigNodeId::LeftKnee); break;
        case CubeRigNodeId::RightHip: child=int(CubeRigNodeId::RightKnee); break;
        case CubeRigNodeId::LeftKnee: child=int(CubeRigNodeId::LeftAnkle); break;
        case CubeRigNodeId::RightKnee: child=int(CubeRigNodeId::RightAnkle); break;
        case CubeRigNodeId::LeftAnkle: child=int(CubeRigNodeId::LeftFootSocket); break;
        case CubeRigNodeId::RightAnkle: child=int(CubeRigNodeId::RightFootSocket); break;
        default: break;
        }
        if (child>=0)
        {
            for (const auto& end:asset.bones) if (end.cube==child && end.parent==int(i))
            { b.aimCubeChild=child; b.aimLocalAxis=end.position; break; }
            if (b.aimCubeChild<0) throw std::runtime_error("Native retarget segment is not a direct child");
        }
        if (b.cube==int(CubeRigNodeId::LeftWrist) || b.cube==int(CubeRigNodeId::RightWrist))
        {
            const bool isRightWrist = b.cube == int(CubeRigNodeId::RightWrist);
            const std::string suffix = isRightWrist ? ".001" : "";
            XMVECTOR center = XMVectorZero();
            int roots = 0;
            for (const auto& end : asset.bones)
            {
                if (end.parent == int(i) &&
                    (end.name == "IndexFinger_01" + suffix || end.name == "Finger_01" + suffix))
                {
                    center += XMLoadFloat3(&end.position);
                    ++roots;
                }
            }
            if (roots != 2) throw std::runtime_error("Native palm roots missing");
            XMStoreFloat3(&b.aimLocalAxis, center * .5f);
            if (isRightWrist)
            {
                // Knuckle roots are the far edge of the palm; the grip sits
                // halfway from the wrist pivot, in the hand's own bind space.
                XMStoreFloat3(&asset.rightPalmHandLocal, center * .25f);
            }
            b.aimCubeChild = int(isRightWrist ? CubeRigNodeId::RightHandSocket : CubeRigNodeId::LeftHandSocket);
        }
        if (b.aimCubeChild>=0)
        {
            XMVECTOR second=forward;
            const bool leftArm=b.cube>=int(CubeRigNodeId::LeftShoulder) && b.cube<=int(CubeRigNodeId::LeftWrist);
            const bool rightArm=b.cube>=int(CubeRigNodeId::RightShoulder) && b.cube<=int(CubeRigNodeId::RightWrist);
            if (leftArm || rightArm)
            {
                const std::string suffix=rightArm?".001":"";
                second=bindPosition("IndexFinger_01"+suffix)-bindPosition("Finger_01"+suffix);
            }
            else if (b.cube==int(CubeRigNodeId::LeftAnkle) || b.cube==int(CubeRigNodeId::RightAnkle)) second=up;
            const XMVECTOR aim=XMVector3TransformNormal(XMLoadFloat3(&b.aimLocalAxis),bind);
            const XMMATRIX frame=CubeRigAnatomicalFrame(aim,second);
            const XMMATRIX calibration=bind*XMMatrixTranspose(frame)*CubeRigCanonicalFrame(b.aimCubeChild);
            XMStoreFloat4(&b.nativeCalibrated,XMQuaternionNormalize(XMQuaternionRotationMatrix(calibration)));
        }

    }
}

void InitializePolygonHandPoses(PolygonSkinAsset& asset)
{
    const auto find = [&](const std::string& name) -> const PolygonSkinBone&
    {
        for (const auto& bone : asset.bones) if (bone.name == name) return bone;
        throw std::runtime_error("Polygon finger joint missing: " + name);
    };
    const auto position = [](const PolygonSkinBone& bone)
    { return XMMatrixInverse(nullptr, XMLoadFloat4x4(&bone.inverseBind)).r[3]; };
    for (bool right : {false,true})
    {
        const std::string suffix = right ? ".001" : "";
        const XMVECTOR wrist = position(find(right ? "Hand_R" : "Hand_L"));
        const XMVECTOR index = position(find("IndexFinger_01" + suffix));
        const XMVECTOR fingers = position(find("Finger_01" + suffix));
        const XMVECTOR forward = XMVector3Normalize((index+fingers)*.5f-wrist);
        const XMVECTOR across = XMVector3Normalize(index-fingers);
        const XMVECTOR inward = XMVector3Normalize(XMVector3Cross(forward,across))*(right?1.0f:-1.0f);
        const XMVECTOR fingerAxis = XMVector3Normalize(XMVector3Cross(forward,inward));
        for (const auto& profile : kPolygonFingerCurls)
        {
            for (auto& bone : asset.bones) if (bone.name == profile.name + suffix)
            {
                if (bone.parent < 0 || static_cast<size_t>(bone.parent) >= asset.bones.size())
                    throw std::runtime_error("Polygon finger has no valid parent");
                XMVECTOR axis = fingerAxis;
                if (std::strcmp(profile.name,"Thumb_01")==0)
                {
                    const XMVECTOR thumb = position(bone);
                    const XMVECTOR direction = position(find("Thumb_02"+suffix))-thumb;
                    const XMVECTOR target = (index+fingers)*.5f+inward*.015f-thumb;
                    axis = XMVector3Normalize(XMVector3Cross(direction,target));
                }
                const auto& parent = asset.bones[static_cast<size_t>(bone.parent)];
                XMStoreFloat3(&bone.curlAxisParent, XMVector3Normalize(
                    XMVector3TransformNormal(axis, XMLoadFloat4x4(&parent.inverseBind))));
                bone.relaxedCurl = profile.relaxed; bone.fistCurl = profile.fist;
                if (std::strcmp(profile.name,"Thumb_02")==0)
                {
                    bone.thumbHand=static_cast<int>(&find(right?"Hand_R":"Hand_L")-asset.bones.data());
                    bone.thumbEnd=find("Thumb_03"+suffix).position;
                    XMStoreFloat3(&bone.thumbContactBind,wrist+forward*.075f+inward*.05f+across*.01f);
                }
            }
        }
    }
}

// The caller retains ownership and lifetime of the immutable loaded asset.
template<class Reader>
PolygonSkinAsset ReadPolygonSkinAsset(Reader& reader)
{
    char magic[8]; reader.bytes(magic, 8);
    if (std::memcmp(magic,"PSKIN001",8)) throw std::runtime_error("Unsupported polygon skin format");
    const uint32_t vc=reader.count(65535), ic=reader.count(196605), bc=reader.count(256);
    if (!vc || !ic || ic%3 || !bc) throw std::runtime_error("Invalid polygon mesh counts");
    PolygonSkinAsset asset;
    asset.bones.resize(bc);
    for (uint32_t i=0;i<bc;++i)
    {
        auto& b=asset.bones[i];
        const auto length=reader.template scalar<uint16_t>();
        b.parent=reader.template scalar<int16_t>(); b.cube=reader.template scalar<int16_t>();
        const auto reserved=reader.template scalar<uint16_t>();
        if (!length || length>128 || b.parent < -1 || b.parent>=int(i) ||
            (i==0 ? b.parent!=-1 : b.parent<0) || b.cube < -1 || b.cube>=int(kCubeRigNodeCount) || reserved)
            throw std::runtime_error("Invalid polygon skeleton hierarchy");
        b.name.resize(length); reader.bytes(b.name.data(),length);
        std::array<float,27> f; reader.bytes(f.data(),sizeof(f));
        for (float v:f) if (!std::isfinite(v)) throw std::runtime_error("Nonfinite polygon bind pose");
        std::memcpy(&b.position,f.data(),12); std::memcpy(&b.rotation,f.data()+3,16);
        std::memcpy(&b.inverseBind,f.data()+7,64); std::memcpy(&b.calibrated,f.data()+23,16);
        for (const XMFLOAT4* q:{&b.rotation,&b.calibrated})
            if (std::abs(XMVectorGetX(XMQuaternionLengthSq(XMLoadFloat4(q)))-1.0f)>.001f)
                throw std::runtime_error("Invalid polygon rotation");
        if (b.name=="Hand_R") asset.hand=int(i);
    }
    asset.bind.resize(vc); reader.bytes(asset.bind.data(),sizeof(PolygonSkinVertex)*vc);
    for (const auto& v:asset.bind)
    {
        std::array<float,12> fields;
        std::memcpy(fields.data(),&v.position,sizeof(fields));
        for (float value:fields) if (!std::isfinite(value)) throw std::runtime_error("Nonfinite polygon vertex");
        if (XMVectorGetX(XMVector3LengthSq(XMLoadFloat3(&v.normal)))<.5f ||
            XMVectorGetX(XMVector3LengthSq(XMLoadFloat4(&v.tangent)))<.5f)
            throw std::runtime_error("Invalid polygon surface basis");
        float total=0;
        for (size_t j=0;j<8;++j)
        {
            if (v.bones[j]>=bc || !std::isfinite(v.weights[j]) || v.weights[j]<0 || v.weights[j]>1)
                throw std::runtime_error("Invalid polygon skin influence");
            total+=v.weights[j];
        }
        if (std::abs(total-1.0f)>.001f) throw std::runtime_error("Polygon weights are not normalized");
    }
    asset.indices.resize(ic);reader.bytes(asset.indices.data(),ic*sizeof(uint16_t));reader.finish();
    for (auto i:asset.indices) if (i>=vc) throw std::runtime_error("Polygon index outside mesh");
    if (asset.hand<0) throw std::runtime_error("Polygon hand socket missing");
    InitializePolygonNativeFrames(asset);
    InitializePolygonHandPoses(asset);
    return asset;
}

void EvaluatePolygonSkinPose(const PolygonSkinAsset& asset, PolygonSkinPose& pose,
    const CubeRigModelPose& cube, float simulationTime,
    bool groundBody, float soleAllowance, bool fistPose)
{
    const bool nativeFrames=cube.nativeFrames;
    pose.vertices.resize(asset.bind.size());
    pose.basis.resize(asset.bind.size());
    pose.globals.resize(asset.bones.size());
    pose.skin.resize(asset.bones.size());
    const float targetFist=fistPose?1.0f:0.0f;
    const float handDt=std::clamp(simulationTime-pose.handPoseTime,0.0f,.05f);
    if (!pose.handPoseInitialized || simulationTime < pose.handPoseTime) pose.fistBlend=targetFist;
    else pose.fistBlend+=std::clamp(targetFist-pose.fistBlend,-handDt/.08f,handDt/.08f);
    pose.handPoseTime=simulationTime;pose.handPoseInitialized=true;
    for (size_t i=0;i<asset.bones.size();++i)
    {
        const auto& b=asset.bones[i];
        XMMATRIX parent=b.parent>=0?pose.globals[b.parent]:XMMatrixIdentity();
        if (b.cube<0)
        {
            const float curl=b.relaxedCurl+(b.fistCurl-b.relaxedCurl)*pose.fistBlend;
            const XMMATRIX fingerRotation=curl!=0.0f
                ? XMMatrixRotationAxis(XMLoadFloat3(&b.curlAxisParent),curl) : XMMatrixIdentity();
            const XMMATRIX restRotation=XMMatrixRotationQuaternion(XMLoadFloat4(&b.rotation));
            XMMATRIX localRotation=restRotation*fingerRotation;
            if (b.thumbHand>=0)
            {
                // Fold the thumb across the outside of the closed fingers.
                // Aim its final joint without stretching it or moving the wrist.
                const XMVECTOR target=XMVector3TransformCoord(XMLoadFloat3(&b.thumbContactBind),pose.skin[b.thumbHand]);
                const XMVECTOR desired=XMVector3Normalize(XMVector3TransformCoord(target,XMMatrixInverse(nullptr,parent))-
                    XMLoadFloat3(&b.position));
                const XMVECTOR current=XMVector3Normalize(XMVector3TransformNormal(XMLoadFloat3(&b.thumbEnd),restRotation));
                const XMVECTOR axis=XMVector3Cross(current,desired);
                const float angle=std::acos(std::clamp(XMVectorGetX(XMVector3Dot(current,desired)),-1.0f,1.0f));
                const XMMATRIX aimed=XMVectorGetX(XMVector3LengthSq(axis))>1e-8f
                    ? restRotation*XMMatrixRotationAxis(axis,angle) : restRotation;
                const XMMATRIX relaxed=restRotation*XMMatrixRotationAxis(XMLoadFloat3(&b.curlAxisParent),b.relaxedCurl);
                localRotation=XMMatrixRotationQuaternion(XMQuaternionSlerp(
                    XMQuaternionRotationMatrix(relaxed),XMQuaternionRotationMatrix(aimed),pose.fistBlend));
            }
            pose.globals[i]=localRotation*
                XMMatrixTranslation(b.position.x,b.position.y,b.position.z)*parent;
        }
        else
        {
            const XMMATRIX cubeRotation=XMMatrixRotationQuaternion(XMQuaternionRotationMatrix(cube.nodes[b.cube]));
            if (!nativeFrames)
                pose.globals[i]=XMMatrixRotationQuaternion(XMLoadFloat4(&b.calibrated))*cubeRotation;
            else if (b.aimCubeChild>=0)
                pose.globals[i]=XMMatrixRotationQuaternion(XMLoadFloat4(&b.nativeCalibrated))*cubeRotation;
            else if (b.cube==int(CubeRigNodeId::LeftFootSocket) || b.cube==int(CubeRigNodeId::RightFootSocket))
                pose.globals[i]=XMMatrixRotationQuaternion(XMLoadFloat4(&b.rotation))*parent;
            else
                // Torso/head CubeRig rotations are model-space bind deltas.
                // Spine_02 keeps its native local transform in the branch above;
                // Spine_03 receives the complete captured chest delta exactly once.
                pose.globals[i]=XMMatrixRotationQuaternion(XMLoadFloat4(&b.bindModelRotation))*cubeRotation;
            XMVECTOR position=XMVector3TransformCoord(XMLoadFloat3(&b.position),parent);
            if (b.cube==int(CubeRigNodeId::Hips))
            {
                const float height=XMVectorGetY(XMMatrixInverse(nullptr,XMLoadFloat4x4(&b.inverseBind)).r[3]);
                position+=XMVectorSetW(cube.nodes[b.cube].r[3]-XMVectorSet(0,1,0,1),0)*height;
            }
            pose.globals[i].r[3]=XMVectorSetW(position,1);
        }
        pose.skin[i]=XMLoadFloat4x4(&b.inverseBind)*pose.globals[i];
    }
    XMFLOAT3 low{FLT_MAX,FLT_MAX,FLT_MAX},high{-FLT_MAX,-FLT_MAX,-FLT_MAX};
    for (size_t i=0;i<asset.bind.size();++i)
    {
        const auto& source=asset.bind[i];
        XMVECTOR pos=XMVectorZero(),normal=XMVectorZero(),tangent=XMVectorZero();
        for (size_t j=0;j<8;++j) if (source.weights[j]>0)
        {
            const auto& matrix=pose.skin[source.bones[j]];const float weight=source.weights[j];
            pos+=XMVector3TransformCoord(XMLoadFloat3(&source.position),matrix)*weight;
            normal+=XMVector3TransformNormal(XMLoadFloat3(&source.normal),matrix)*weight;
            tangent+=XMVector3TransformNormal(XMLoadFloat4(&source.tangent),matrix)*weight;
        }
        if (XMVectorGetX(XMVector3LengthSq(normal))<1e-10f)
        {
            const size_t strongest=static_cast<size_t>(std::max_element(source.weights.begin(),source.weights.end())-source.weights.begin());
            normal=XMVector3TransformNormal(XMLoadFloat3(&source.normal),pose.skin[source.bones[strongest]]);
        }
        normal=XMVector3Normalize(normal);
        tangent-=normal*XMVector3Dot(tangent,normal);
        if (XMVectorGetX(XMVector3LengthSq(tangent))<1e-10f)
            tangent=XMVector3Cross(normal,std::abs(XMVectorGetY(normal))<.9f?XMVectorSet(0,1,0,0):XMVectorSet(1,0,0,0));
        tangent=XMVector3Normalize(tangent-normal*XMVector3Dot(tangent,normal));
        auto& v=pose.vertices[i];XMStoreFloat3(&v.position,pos);v.color={1,1,1,1};v.uv=source.uv;v.flags={0,0};
        XMStoreFloat3(&pose.basis[i].normal,normal);
        XMStoreFloat4(&pose.basis[i].tangent,XMVectorSetW(tangent,source.tangent.w));
        low={std::min(low.x,v.position.x),std::min(low.y,v.position.y),std::min(low.z,v.position.z)};
        high={std::max(high.x,v.position.x),std::max(high.y,v.position.y),std::max(high.z,v.position.z)};
    }
    // The two body prototypes have different bind proportions from CubeRig.
    // For grounded poses anchor the lowest sole to the actor's support plane;
    // airborne, roll and ladder animation keep their authored vertical motion.
    const float groundOffset=groundBody?soleAllowance-low.y:0.0f;
    if (groundOffset!=0.0f)
    {
        for (auto& vertex:pose.vertices) vertex.position.y+=groundOffset;
        low.y+=groundOffset;high.y+=groundOffset;
    }
    {
        if (nativeFrames)
        {
            // Transfer the source grip relative to its canonical wrist onto
            // the reconstructed native hand frame, including its actual pivot.
            const XMMATRIX calibration=XMMatrixRotationQuaternion(XMLoadFloat4(&asset.bones[asset.hand].nativeCalibrated));
            pose.rightGrip=cube.nodes[static_cast<size_t>(CubeRigNodeId::WeaponGrip)]*
                XMMatrixInverse(nullptr,cube.nodes[static_cast<size_t>(CubeRigNodeId::RightWrist)])*
                XMMatrixTranspose(calibration)*pose.globals[asset.hand];
        }
        else
        {
            pose.rightGrip=cube.nodes[static_cast<size_t>(CubeRigNodeId::WeaponGrip)];
            pose.rightGrip.r[3]+=XMVectorSetW(pose.globals[asset.hand].r[3]-cube.nodes[static_cast<size_t>(CubeRigNodeId::RightWrist)].r[3],0);
        }
        if (nativeFrames)
            // PMESH weapons are authored with their grip/trigger at origin.
            // The socket translation must follow the posed native palm,
            // while the existing calibrated rotation keeps its source roll.
            pose.rightGrip.r[3]=XMVectorSetW(XMVector3TransformCoord(
                XMLoadFloat3(&asset.rightPalmHandLocal),pose.globals[asset.hand]),1);
        pose.rightGrip.r[3]+=XMVectorSet(0,groundOffset,0,0);
    }

    pose.boundsLow = low;
    pose.boundsHigh = high;
}

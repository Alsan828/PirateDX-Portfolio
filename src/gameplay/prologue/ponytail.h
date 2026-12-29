#pragma once
// A's tie is rigidly attached to the head. Filter only rotation, pivoting
// about the animated tie so that ship motion never pushes hair off the head.
struct Ponytail {
    int stage=-1;
    float last=-1.f;
    XMFLOAT4 trailing{0,0,0,1};
    static float Weight(const Record& record){
        const auto& p=record.xyz;
        if(record.joint!=5 || p.x<=.106f || p.z>=-.072f || p.y>=1.86f)return 0.f;
        return FaceChart::Ramp(p.x,.106f,.186f)*(1.f-FaceChart::Ramp(p.z,-.122f,-.072f))
            *(1.f-FaceChart::Ramp(p.y,1.59f,1.86f));
    }
    void Follow(Surface& surface,const std::vector<Record>& bind,const Rigid& head,int scene,float time){
        const float dt=time-last;
        const auto current=head.real;
        auto lag=XMLoadFloat4(&trailing);
        // Reset on jumps and re-entry. Multiple draws of the same instant
        // use one simulation sample, independently of the view count.
        if(scene!=stage || dt<0 || dt>.3f)lag=current;
        else if(dt>0.f)lag=XMQuaternionSlerp(lag,current,1.f-std::exp(-dt/.115f));
        stage=scene;last=time;
        if(XMVectorGetX(XMVector4Dot(current,lag))<0)lag=XMVectorNegate(lag);
        XMStoreFloat4(&trailing,lag);
        const auto delta=XMQuaternionMultiply(XMQuaternionConjugate(current),lag);
        const float sine=XMVectorGetX(XMVector3Length(delta));
        if(sine<.00001f)return;
        const float limit=std::min(.88f,.052f/sine);
        const auto pivot=head.Point(XMVectorSet(.092f,1.857f,-.130f,0.f));
        const auto identity=XMQuaternionIdentity();
        for(size_t i=0;i<surface.records.size();++i){
            const float w=Weight(bind[surface.records[i]]);
            if(w<=0.f)continue;
            const auto q=XMQuaternionNormalize(XMVectorLerp(identity,delta,w*limit));
            const auto offset=XMLoadFloat3(&surface.points[i])-pivot;
            XMStoreFloat3(&surface.points[i],pivot+XMVector3Rotate(offset,q));
            surface.rotations[i]=XMQuaternionMultiply(surface.rotations[i],q);
        }
    }
};

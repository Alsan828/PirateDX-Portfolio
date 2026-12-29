#pragma once
namespace Studio {
#include "studio_compute.h"
inline void Samples(const Library& m,const Pose& p,const AtlasGpu& gpu,Constants& cb){
    for(size_t i=0;i<m.joints.size();++i){
        const auto& joint=p.bone[i];
        auto pose=XMMatrixRotationQuaternion(joint.q);
        const auto centre=XMLoadFloat3(&m.joints[i].centre);
        pose.r[3]=XMVectorSetW(joint.p-XMVector3TransformNormal(centre,pose),1.f);
        cb.bone[i]=pose;
    }
    for(size_t i=0;i<m.keys.size();++i)cb.amount[i]=p.value[i];
    std::memcpy(cb.tables,gpu.tables,sizeof(cb.tables));
}
inline void Deform(Library& m,const Constants& cb){
    const auto* skin=cb.bone;
    m.rest.resize(m.points.size());m.world.resize(m.points.size());m.blended.resize(m.points.size());
    for(size_t i=0;i<m.points.size();++i)m.rest[i]=m.points[i].xyz;
    for(size_t j=0;j<m.keys.size();++j){
        const float amount=cb.amount[j];
        if(amount==0.f)continue;
        for(const auto& v:m.keys[j].deltas){
            auto& point=m.rest[v.index];
            XMStoreFloat3(&point,XMLoadFloat3(&point)+XMLoadFloat3(&v.d)*amount);
        }
    }
    for(size_t i=0;i<m.points.size();++i){
        const auto& v=m.points[i];
        const auto& w=v.weights;
        const auto* ids=v.joints;
        auto& matrix=m.blended[i];
        if(w.y<=0.f)matrix=skin[ids[0]];
        else{
            matrix=skin[ids[0]]*w.x+skin[ids[1]]*w.y;
            if(w.z>0.f)matrix+=skin[ids[2]]*w.z;
            if(w.w>0.f)matrix+=skin[ids[3]]*w.w;
        }
        XMStoreFloat3(&m.world[i],XMVector3TransformCoord(XMLoadFloat3(&m.rest[i]),matrix));
    }
}

inline void Generate(Id id,const Range& batch,const Library& m,Vertex* v,AuthoredNormalTangent* b,AuthoredNormalTangent* edge){
    const float code=2.f+float(id)*4096.f;
    for(uint32_t j=batch.start;j<batch.start+batch.count;++j){
        const auto& chart=m.splits[m.order[j]];
        const size_t i=chart.group;
        const auto& tr=m.blended[i];
        const auto n=XMVector3Normalize(XMVector3TransformNormal(XMLoadFloat3(&chart.normal),tr));
        auto t=XMVector3TransformNormal(XMLoadFloat4(&chart.tangent),tr);
        t=XMVector3Normalize(t-n*XMVector3Dot(t,n));
        // Exactly representable in a 32 bit float. Keep older GHS3 charts unoccluded.
        const auto shade=float(chart.obscurance&255u)*(1.f/65536.f);
        const auto sky=code+float(chart.obscurance>>8);
        *v++=Vertex{m.world[i],{19.75f+shade,16.f+chart.line,sky,1.f},chart.uv,
            {-float(chart.portrait)/255.f,-20.f-float(chart.region)/255.f}};
        XMStoreFloat3(&b->normal,n);
        XMStoreFloat4(&b->tangent,XMVectorSetW(t,chart.tangent.w));
        ++b;
        if(edge){
            const auto out=XMLoadFloat3(&m.points[i].outward);
            XMStoreFloat3(&edge->normal,XMVector3Normalize(XMVector3TransformNormal(out,tr)));
            edge->tangent={1,0,0,1};++edge;
        }
    }
}
inline bool UploadSkin(Id id,const Range& batch,const Library& m,Frame& f){
    auto* ctx=g_renderer.context.Get();
    ID3D11Buffer* buffers[]={f.mesh.vertexBuffer.Get(),f.surface->normalTangentBuffer.Get(),
        f.contour?f.contour->normalTangentBuffer.Get():nullptr};
    D3D11_MAPPED_SUBRESOURCE dst[3]{};
    const unsigned n=f.contour?3:2;
    for(unsigned j=0;j<n;++j){
        if(FAILED(ctx->Map(buffers[j],0,D3D11_MAP_WRITE_DISCARD,0,&dst[j]))){
            while(j)ctx->Unmap(buffers[--j],0);
            return false;
        }
    }
    Generate(id,batch,m,static_cast<Vertex*>(dst[0].pData),static_cast<AuthoredNormalTangent*>(dst[1].pData),
        static_cast<AuthoredNormalTangent*>(dst[2].pData));
    for(unsigned j=0;j<n;++j)ctx->Unmap(buffers[j],0);
    return true;
}
inline float CompareStream(ID3D11Buffer* target,const void* ref,UINT stride,UINT axis,UINT axes){
    auto* ctx=g_renderer.context.Get();
    D3D11_BUFFER_DESC d{};target->GetDesc(&d);
    d.Usage=D3D11_USAGE_STAGING;d.BindFlags=d.MiscFlags=0;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Buffer> copy;
    ThrowIfFailed(device->CreateBuffer(&d,nullptr,&copy),"Comparison buffer");
    ctx->CopyResource(copy.Get(),target);
    D3D11_MAPPED_SUBRESOURCE data{};
    ThrowIfFailed(ctx->Map(copy.Get(),0,D3D11_MAP_READ,0,&data),"Comparison staging");
    const float* a=static_cast<const float*>(data.pData);const float* b=static_cast<const float*>(ref);
    float e=0.f;
    for(UINT p=axis;p<d.ByteWidth/4;p+=stride)for(UINT j=p;j<p+axes;++j){
        const float v=std::abs(a[j]-b[j]);
        e=std::isfinite(v)?std::max(e,v):1.e6f;
    }
    ctx->Unmap(copy.Get(),0);return e;
}
inline void VerifyDraw(Id id,const Range& r,const Library& m,const Frame& f){
    std::vector<Vertex> vertex(r.count);
    std::vector<AuthoredNormalTangent> normal(r.count),outline(r.count);
    Generate(id,r,m,vertex.data(),normal.data(),outline.data());
    const float pos=CompareStream(f.mesh.vertexBuffer.Get(),vertex.data(),11,0,3);
    const float other=CompareStream(f.mesh.vertexBuffer.Get(),vertex.data(),11,3,8);
    const float norm=CompareStream(f.surface->normalTangentBuffer.Get(),normal.data(),7,0,7);
    const float line=f.contour?CompareStream(f.contour->normalTangentBuffer.Get(),outline.data(),7,0,7):0.f;
    const bool good=pos<.00002f&&other<.00002f&&norm<.002f&&line<.002f;
    char msg[192]{};
    std::snprintf(msg,sizeof msg,"%s lod=%u n=%u diffMM=%.7f attributes=%.7f basis=%.8f contour=%.8f",
        names[id],r.level,r.count,pos*1000.f,other,norm,line);
    WriteRuntimeDiagnostic(good?"studio_checked":"studio_mismatch",msg);
    if(!good)throw std::runtime_error(msg);
}
inline unsigned Lens(Id id,Library& m,const Pose& pose,const XMMATRIX& actor,AtlasGpu& gpu,size_t serial){
    if(m.levels==1)return 0;
    // Estimate standing height on screen with the distance to the middle of the chest.
    // Use two boundaries per transition so a breathing cycle cannot toggle the mesh.
    const auto axis=XMVector3TransformCoord(pose.bone[m.Joint("spine_02")].p,actor);
    // The rescue, ride and takeoff are shot from the free camera. During
    // these cuts the gameplay camera is still parked at the wheel.
    const auto& live=PirateGraphics::flyCamera;
    const bool tracking=live.enabled && live.initialized;
    const auto eye=tracking?XMVectorSet(live.pose.position[0],live.pose.position[1],live.pose.position[2],1.f)
                           :XMLoadFloat3(&g_game.camera.position);
    const float distance=XMVectorGetX(XMVector3Length(axis-eye));
    const float unit=XMVectorGetX(XMVector3Length(actor.r[1]));
    const float fov=tracking?live.pose.fov:(PiratePrologue::story.shotFov>0.f?PiratePrologue::story.shotFov:54.f);
    const float projected=.912f*unit/(std::max(.001f,distance)*std::tan(XMConvertToRadians(std::clamp(fov,15.f,110.f)*.5f)));
    if(gpu.previous.size()<=serial)gpu.previous.resize(serial+1,3u);
    const auto before=gpu.previous[serial];
    const float close=before==0?.59f:.704f,medium=before==2?.255f:.207f;
    unsigned level=projected>=close?0u:(projected>=medium?1u:2u);
    static const int fixed=[](){
        wchar_t key[4]{};auto n=GetEnvironmentVariableW(L"PIRATEDX_STUDIO_LEVEL",key,4);
        return n==1 && key[0]>=L'0' && key[0]<=L'2'?int(key[0]-L'0'):-1;
    }();
    if(fixed>=0)level=unsigned(fixed);
    if(level!=before && PiratePrologue::Review()){
        char msg[192]{};
        std::snprintf(msg,sizeof msg,"%s slot=%zu stage=%d t=%.4f height=%.5f metres=%.4f level=%u",
            names[id],serial,PiratePrologue::Stage(),PiratePrologue::Total(),projected,distance,level);
        WriteRuntimeDiagnostic("studio_lens",msg);
    }
    gpu.previous[serial]=level;
    return level;
}
inline bool Submit(Id id,Library& m,const Pose& p,const XMMATRIX& actor,std::vector<Object>& output){
    auto& model=Get(id);
    if(!model.surface || model.stamp!=m.stamp){
        if(m.valid)WriteRuntimeDiagnostic("studio_fallback","Unpaired PD12 and GHS3");
        m.valid=false;return false;
    }
    auto& gpu=atlases[id];
    PrepareAtlas(m,gpu);
    const size_t serial=m.cursor++;
    const auto level=Lens(id,m,p,actor,gpu,serial);
    ++cost.lens[level];
    const int chapter=PiratePrologue::Stage();
    const float lift=chapter==7?1.f:chapter==8?1.f-Clamp01((PiratePrologue::Elapsed()-6.f)/5.f):0.f;
    Constants cb{};Samples(m,p,gpu,cb);
    bool cpu=false;
    const size_t begin=output.size();
    for(size_t k=0;k<m.ranges.size();++k){
        const auto& batch=m.ranges[k];
        if(batch.level!=level)continue;
        cost.triangles+=batch.indices/3;
        auto& slot=Slot(gpu,m,model,k,serial);
        auto& frame=slot.hold;
        frame.surface->modelIndirectGain=model.surface->modelIndirectGain+lift*3.1f;
        frame.surface->emission={.054f*lift,.063f*lift,.074f*lift,0};
        if(slot.stream[0]){
            DispatchSkin(batch,gpu,slot,id,cb);
            if(CheckSkin()&&!gpu.pools[k].checked){
                if(!cpu){Deform(m,cb);cpu=true;}
                VerifyDraw(id,batch,m,frame);
                gpu.pools[k].checked=true;
            }
        }else{
            if(!cpu){Deform(m,cb);cpu=true;}
            if(!UploadSkin(id,batch,m,frame)){output.resize(begin);return false;}
        }
        Object obj;obj.mesh=frame.mesh;SetObjectWorldOverride(obj,actor);
        output.push_back(obj);
        if(frame.contour){
            obj.mesh.authoredSurface=frame.contour;
            obj.excludeFromWaterReflection=true;obj.directionalShadowDisabled=true;
            output.push_back(std::move(obj));
        }
    }
    return output.size()>begin;
}
} // Studio

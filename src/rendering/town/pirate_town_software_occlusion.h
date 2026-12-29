#pragma once
#include "pirate_town_software_occlusion_grid.h"

namespace TownSoftwareOcclusion
{
struct Counts { uint64_t sources=0,triangles=0,tested=0,rejected=0,indices=0;double buildMs=0,testMs=0; };
inline Counts counts;
inline const bool validateRequested=TownEnvironmentFlag(L"PIRATEDX_TOWN_SOFTWARE_OCCLUSION_VALIDATE",false);
inline ComPtr<ID3D11Query> validationQuery;
inline bool validationPending=false,validationFailed=false;
inline uint64_t validationFrame=0,validationObjects=0,validationLastIssue=0;
inline XMFLOAT3 validationEye{};
inline void ValidationRecord(const char* status,uint64_t samples)
{
    static std::ofstream out(TownPerformanceDirectory()/"software_occlusion_validation.jsonl");
    out<<"{\"status\":\""<<status<<"\",\"frame\":"<<validationFrame<<",\"objects\":"<<validationObjects
        <<",\"samples\":"<<samples<<",\"eye\":["<<validationEye.x<<','<<validationEye.y<<','<<validationEye.z<<"]}\n";out.flush();
}
inline void PollValidation()
{
    if(!validationPending)return;
    UINT64 samples=0;
    const HRESULT result=g_renderer.context->GetData(validationQuery.Get(),&samples,sizeof(samples),D3D11_ASYNC_GETDATA_DONOTFLUSH);
    if(result==S_FALSE)return;
    validationPending=false;
    validationFailed=FAILED(result)||samples>0;
    ValidationRecord(FAILED(result)?"query_error":samples?"visible_samples_failure":"zero_samples",samples);
}
class Run
{
    std::unique_ptr<TownOcclusionGrid::Grid> grid;
    const std::vector<Object>& objects;
    const RenderFrustum& frustum;
    XMMATRIX view,projection;
    std::vector<size_t> one;
    std::vector<Object> hiddenObjects;
    bool enabled=false;
public:
    Run(const std::vector<Object>& source,const XMMATRIX& v,const XMMATRIX& p,
        const RenderFrustum& frustum,bool allowed):objects(source),frustum(frustum),view(v),projection(p)
    {
        if(!allowed) return;
        counts={};
        PollValidation();
        // This first candidate is main opaque only. Keep original indices on
        // every occluder; do not combine with simplified geometry yet.
        if(!g_townSoftwareOcclusionEnabled||validationFailed||TownModelLod::requested||
            g_renderWaterClip.x!=0.f||g_authoredMaterial.reflectionPass||
            !TownGwalkStaticVertex::FiniteMatrix(view)||!TownGwalkStaticVertex::FiniteMatrix(projection)) return;
        ComPtr<ID3D11RasterizerState> raster;
        g_renderer.context->RSGetState(&raster);
        if(!raster) return;
        D3D11_RASTERIZER_DESC desc{};raster->GetDesc(&desc);
        if(desc.FillMode!=D3D11_FILL_SOLID||desc.CullMode!=D3D11_CULL_NONE||
            desc.ScissorEnable||!desc.DepthClipEnable||desc.DepthBias||desc.SlopeScaledDepthBias!=0.f) return;
        const auto start=TownPerfClock::now();
        grid=std::make_unique<TownOcclusionGrid::Grid>();one.push_back(0);
        std::vector<TownOcclusionGrid::Triangle> triangles;
        for(const auto& object:objects)
        {
            const auto& retained=object.mesh.townOccluder;
            if(!retained||retained->sourceVertices.Get()!=object.mesh.vertexBuffer.Get()||
                retained->sourceIndices.Get()!=object.mesh.indexBuffer.Get()||
                !CanUseTownEarlyDepth(object)||!TownGwalkStaticVertex::TightCullEligible(object)||
                !IsObjectVisibleInFrustum(object,frustum)) continue;
            ++counts.sources;
            const auto world=ObjectWorld(object);
            for(const auto& triangle:retained->triangles)
            {
                TownOcclusionGrid::Triangle screen{};
                const XMFLOAT3 points[]={triangle.a,triangle.b,triangle.c};bool valid=true;
                for(size_t i=0;i<3;++i)
                {
                    const auto pos=XMVector3TransformCoord(XMLoadFloat3(&points[i]),world);
                    // All points in this convex ball remain within the 70-unit
                    // flat radius and before both screen/horizon arc fades.
                    // Thus the actual static VS is exactly world/view/project
                    // here. Far or near-plane-crossing occluders are ignored.
                    const float distance=XMVectorGetX(XMVector3Length(XMVectorSubtract(pos,XMLoadFloat3(&g_renderCameraPosition))));
                    XMFLOAT4 projected{};XMStoreFloat4(&projected,XMVector4Transform(
                        XMVector4Transform(XMVectorSetW(pos,1),view),projection));
                    if(!std::isfinite(distance)||distance>=60.f||!std::isfinite(projected.w)||projected.w<=1.f)
                    {valid=false;break;}
                    screen.p[i]={projected.x/projected.w,projected.y/projected.w,projected.z/projected.w};
                }
                if(!valid) continue;
                screen.area=std::abs(TownOcclusionGrid::Grid::Edge(screen.p[0],screen.p[1],screen.p[2].x,screen.p[2].y));
                if(std::isfinite(screen.area)&&screen.area>.001)triangles.push_back(screen);
            }
        }
        const size_t count=std::min<size_t>(512,triangles.size());
        std::partial_sort(triangles.begin(),triangles.begin()+count,triangles.end(),
            [](const auto& a,const auto& b){return a.area>b.area;});
        for(size_t i=0;i<count;++i)grid->Rasterize(triangles[i],4.0/std::max(g_sceneRenderWidth,1u),4.0/std::max(g_sceneRenderHeight,1u));
        counts.triangles=count;enabled=count>0;
        counts.buildMs=std::chrono::duration<double,std::milli>(TownPerfClock::now()-start).count();
    }
    bool Hidden(size_t index)
    {
        if(!enabled||!CanUseTownEarlyDepth(objects[index])||!IsObjectVisibleInFrustum(objects[index],frustum))return false;
        const auto start=TownPerfClock::now();++counts.tested;one[0]=index;
        TownBuildingPredication::Rect rect{};
        const bool hidden=TownBuildingPredication::Bounds(objects,one,0,1,view,projection,rect)&&
            grid->Occluded(rect.xy.x,rect.xy.y,rect.xy.z,rect.xy.w,rect.z.x);
        if(hidden)
        {
            ++counts.rejected;counts.indices+=objects[index].mesh.indexCount;
            if(validateRequested&&!validationPending&&TownDepthPrepass::record.frame>=validationLastIssue+60)
            {
                auto object=objects[index];object.distantAtmosphereClass=index==0?.48f:.90f;
                hiddenObjects.push_back(std::move(object));
            }
        }
        counts.testMs+=std::chrono::duration<double,std::milli>(TownPerfClock::now()-start).count();
        return hidden;
    }
    void Validate(TownAuthoredDrawScope& materialRun)
    {
        if(hiddenObjects.empty()||validationPending||validationFailed)return;
        validationFrame=TownDepthPrepass::record.frame;validationLastIssue=validationFrame;
        validationObjects=hiddenObjects.size();validationEye=g_renderCameraPosition;
        if(!validationQuery)
        {
            const D3D11_QUERY_DESC desc{D3D11_QUERY_OCCLUSION,0};
            if(FAILED(g_renderer.device->CreateQuery(&desc,&validationQuery)))
            {validationFailed=true;ValidationRecord("query_create_failed",0);return;}
        }
        TownDepthPrepass::Run probe;
        for(const auto& object:hiddenObjects)
        {
            materialRun.BeforeObject(true);
            if(!probe.Append(object,view,projection))
            {validationFailed=true;ValidationRecord("prepare_failed",0);return;}
        }
        if(!probe.ProbeHidden(validationQuery.Get()))
        {validationFailed=true;ValidationRecord("probe_failed",0);return;}
        validationPending=true;
    }
};
inline void WriteCsvHeader(std::ostream& out)
{
    out<<",town_software_occlusion_requested,town_software_occlusion_sources,town_software_occlusion_triangles"
        ",town_software_occlusion_tested,town_software_occlusion_rejected,town_software_occlusion_indices"
        ",town_software_occlusion_build_ms,town_software_occlusion_test_ms,town_software_occlusion_validation_exclude_from_fps";
}
inline void WriteCsv(std::ostream& out)
{
    out<<','<<g_townSoftwareOcclusionEnabled<<','<<counts.sources<<','<<counts.triangles<<','<<counts.tested
        <<','<<counts.rejected<<','<<counts.indices<<','<<counts.buildMs<<','<<counts.testMs<<','<<validateRequested;
}
}

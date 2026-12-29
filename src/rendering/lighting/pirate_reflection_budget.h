#pragma once
#include "rendering/scene/pirate_world_curvature_shader.h"
#include <string>

ComPtr<ID3DBlob> CompileShader(const char* source,const char* entry,const char* target);
namespace ReflectionBudget
{
inline const char* shader=R"RPROXY(
cbuffer ProxyFrame : register(b0) { float4x4 viewProjection; float4x4 world; float4 sun; float4 sky; float4 eyeDistance; };
struct Input { float3 position:POSITION; float3 normal:NORMAL; float3 color:COLOR; };
struct Output { float4 position:SV_POSITION; float3 color:COLOR; float clip:SV_ClipDistance0; float distance:TEXCOORD0; };
Output VSReflectionProxy(Input i) {
 Output o; float4 p=mul(float4(i.position,1),world);
 o.position=mul(float4(WorldCurvatureRenderPoint(p.xyz),1),viewProjection);
 float3 n=normalize(mul(float4(i.normal,0),world).xyz);
 o.color=i.color*(sun.w+saturate(dot(n,sun.xyz))*.55);o.clip=p.y+.04;
 o.distance=length(p.xz-eyeDistance.xz);return o;
}
float4 PSReflectionProxy(Output i):SV_TARGET {
 float fade=smoothstep(eyeDistance.w*.7,eyeDistance.w,i.distance);
 return float4(lerp(i.color,sky.rgb,fade),1);
}
)RPROXY";
inline ComPtr<ID3D11VertexShader> vs;
inline ComPtr<ID3D11PixelShader> ps;
inline ComPtr<ID3D11InputLayout> layout;
inline ComPtr<ID3D11Buffer> constants;
struct Constants { XMMATRIX viewProjection,world;XMFLOAT4 sun,sky,eyeDistance; };
inline bool active=false, updated=false, historyValid=false;
inline uint64_t frame=0,lastUpdate=0,draws=0,triangles=0,culled=0,fallbacks=0,reused=0;
inline XMFLOAT4X4 storedViewProjection{},storedView{},storedProjection{};
inline XMFLOAT3 storedEye{};
inline uint32_t storedSeed=0,storedWeather=0;
inline ID3D11Texture2D* storedTarget=nullptr;
inline float maxDistance=220.f;
inline const bool verifyPixels=TownEnvironmentFlag(L"PIRATEDX_REFLECTION_VERIFY_PIXELS",false);
inline ComPtr<ID3D11Query> pixelQuery,pipelineQuery;
inline bool verifyPending=false,verifyDone=false;
inline void PollVerification()
{
    if(!verifyPending)return;
    UINT64 pixels=0;D3D11_QUERY_DATA_PIPELINE_STATISTICS stats{};
    auto* c=g_renderer.context.Get();
    if(c->GetData(pixelQuery.Get(),&pixels,sizeof(pixels),D3D11_ASYNC_GETDATA_DONOTFLUSH)!=S_OK ||
       c->GetData(pipelineQuery.Get(),&stats,sizeof(stats),D3D11_ASYNC_GETDATA_DONOTFLUSH)!=S_OK)return;
    std::ofstream out(TownPerformanceDirectory()/"reflection_proxy_gpu_proof.json");
    out<<"{\"diagnostic_only\":true,\"static_proxy_samples_passed_depth\":"<<pixels
       <<",\"input_triangles\":"<<stats.IAPrimitives<<",\"vertex_shader_invocations\":"<<stats.VSInvocations
       <<",\"pixel_shader_invocations\":"<<stats.PSInvocations<<"}";
    verifyPending=false;verifyDone=true;
}
inline const unsigned interval=[] {wchar_t b[16]{};GetEnvironmentVariableW(L"PIRATEDX_REFLECTION_INTERVAL",b,16);return static_cast<unsigned>(std::clamp(_wtoi(b),1,4));}();
inline bool Initialize()
{
    if(vs)return true;
    const std::string source=std::string(kWorldCurvatureShader)+shader;
    auto v=CompileShader(source.c_str(),"VSReflectionProxy","vs_5_0"),p=CompileShader(source.c_str(),"PSReflectionProxy","ps_5_0");
    ThrowIfFailed(g_renderer.device->CreateVertexShader(v->GetBufferPointer(),v->GetBufferSize(),nullptr,&vs),"Reflection proxy VS");
    ThrowIfFailed(g_renderer.device->CreatePixelShader(p->GetBufferPointer(),p->GetBufferSize(),nullptr,&ps),"Reflection proxy PS");
    const D3D11_INPUT_ELEMENT_DESC elements[]={{"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},
        {"NORMAL",0,DXGI_FORMAT_R32G32B32_FLOAT,0,12,D3D11_INPUT_PER_VERTEX_DATA,0},
        {"COLOR",0,DXGI_FORMAT_R32G32B32_FLOAT,0,24,D3D11_INPUT_PER_VERTEX_DATA,0}};
    ThrowIfFailed(g_renderer.device->CreateInputLayout(elements,3,v->GetBufferPointer(),v->GetBufferSize(),&layout),"Reflection proxy layout");
    D3D11_BUFFER_DESC d{};d.ByteWidth=sizeof(Constants);d.Usage=D3D11_USAGE_DEFAULT;d.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
    ThrowIfFailed(g_renderer.device->CreateBuffer(&d,nullptr,&constants),"Reflection proxy constants");return true;
}
inline bool BeginFrame(bool eligible,const XMFLOAT3& eye,const XMMATRIX& view,const XMMATRIX& projection,
    const XMMATRIX& reflectedVP,ID3D11Texture2D* target)
{
    ++frame;draws=triangles=culled=fallbacks=0;updated=false;PollVerification();
    active=requested && eligible && eye.y>.1f && g_game.scene==SceneKind::WorldMap;
    if(!active){historyValid=false;return true;}
    XMFLOAT4X4 v{},p{};XMStoreFloat4x4(&v,view);XMStoreFloat4x4(&p,projection);
    const float dx=eye.x-storedEye.x,dy=eye.y-storedEye.y,dz=eye.z-storedEye.z;
    // Fast motion, resize/FOV, world/weather changes always refresh. On reuse,
    // sample with the capture's VP, never project an old image with a new camera.
    // Even sub-threshold camera movement changes the main-camera world map.
    // Reusing a proxy image with the old map would shift its reflected coast.
    const bool curveChanged=PirateRender::curvedFrustumInputs.enabled &&
        (dx!=0.0f || dy!=0.0f || dz!=0.0f || std::memcmp(&v,&storedView,sizeof(v))!=0);
    const bool cut=curveChanged || !historyValid || target!=storedTarget || storedSeed!=g_game.worldSeed ||
        storedWeather!=g_game.weatherRevision || std::memcmp(&p,&storedProjection,sizeof(p)) ||
        dx*dx+dy*dy+dz*dz>.16f || std::abs(v._11-storedView._11)+std::abs(v._13-storedView._13)+std::abs(v._22-storedView._22)>.025f;
    if(!cut && frame-lastUpdate<interval){++reused;return false;}
    updated=true;historyValid=true;lastUpdate=frame;storedTarget=target;storedEye=eye;
    storedSeed=g_game.worldSeed;storedWeather=g_game.weatherRevision;storedView=v;storedProjection=p;
    XMStoreFloat4x4(&storedViewProjection,reflectedVP);return true;
}
inline void RestoreMesh()
{
    g_renderer.context->IASetInputLayout(g_renderer.inputLayout.Get());
    g_renderer.context->VSSetShader(g_renderer.meshVs.Get(),nullptr,0);g_renderer.context->PSSetShader(g_renderer.meshPs.Get(),nullptr,0);
    ID3D11Buffer* cb=g_renderer.constants.Get();g_renderer.context->VSSetConstantBuffers(0,1,&cb);g_renderer.context->PSSetConstantBuffers(0,1,&cb);
}
inline void DrawScene(const XMMATRIX& view,const XMMATRIX& projection,const XMFLOAT3& eye,const XMFLOAT3& skyColor)
{
    Initialize();const auto frustum=BuildRenderFrustum(view,projection);
    // The game clock and weather do not advance while recording this pass.
    // Resolve the proxy light once, only if a proxy survives culling.
    bool proxySunResolved=false;XMFLOAT4 proxySun{};
    std::ofstream audit; if(frame==120 && g_townPerfEnabled){audit.open(TownPerformanceDirectory()/"reflection_budget_draws.csv");audit<<"proxy,dynamic,triangles,radius,name\n";}
    struct Draw {std::shared_ptr<const Proxy> proxy;XMFLOAT4X4 world;};std::vector<Draw> seen;
    const auto drawObject=[&](const Object& object,bool dynamic) {
        if(object.collisionOnly || object.excludeFromWaterReflection || object.firstPersonViewmodel || object.renderAfterWeather ||
            object.softWaterParticle || object.waterSpray || object.stylizedEffectKind>.5f || object.alphaBlended || object.explosionTransparent)return;
        if(dynamic && object.mesh.authoredSurface && object.mesh.authoredSurface->sourceName.rfind("ladder_",0)==0)return;
        const auto& proxy=object.mesh.reflectionProxy;
        if(proxy)
        {
            const XMMATRIX world=ObjectWorld(object);XMFLOAT4X4 key{};XMStoreFloat4x4(&key,world);
            for(const auto& old:seen)if(old.proxy==proxy && !std::memcmp(&old.world,&key,sizeof(key)))return;
            seen.push_back({proxy,key});
            XMFLOAT3 center{};XMStoreFloat3(&center,XMVector3TransformCoord(XMLoadFloat3(&proxy->center),world));
            const float radius=proxy->radius*ObjectBoundsScale(object),dx=center.x-eye.x,dz=center.z-eye.z;
            const float distance=std::sqrt(dx*dx+dz*dz);
            if(distance-radius>maxDistance || !IsSphereVisibleInFrustum(frustum,center,radius) || radius*270.f/std::max(distance,1.f)<2.f){++culled;return;}
            Constants cb{};cb.world=XMMatrixTranspose(world);cb.viewProjection=XMMatrixTranspose(view*projection);
            if(!proxySunResolved) {
                const float gameClock=GameClockSeconds();
                const auto sunDir=WeatherSunWorldDirection(gameClock);
                const auto weather=WeatherStateAtTime(gameClock);
                proxySun={sunDir.x,sunDir.y,sunDir.z,.18f+.22f*weather.day};
                proxySunResolved=true;
            }
            cb.sun=proxySun;cb.sky={skyColor.x,skyColor.y,skyColor.z,1};
            cb.eyeDistance={eye.x,eye.y,eye.z,maxDistance};
            auto* c=g_renderer.context.Get();c->UpdateSubresource(constants.Get(),0,nullptr,&cb,0,0);
            ID3D11Buffer* constant=constants.Get();c->VSSetConstantBuffers(0,1,&constant);c->PSSetConstantBuffers(0,1,&constant);
            c->IASetInputLayout(layout.Get());c->VSSetShader(vs.Get(),nullptr,0);c->PSSetShader(ps.Get(),nullptr,0);
            ID3D11Buffer* vertex=proxy->vertices.Get();UINT stride=sizeof(ProxyVertex),offset=0;c->IASetVertexBuffers(0,1,&vertex,&stride,&offset);
            c->IASetIndexBuffer(proxy->indices.Get(),DXGI_FORMAT_R32_UINT,0);c->DrawIndexed(proxy->indexCount,0,0);
            ++draws;triangles+=proxy->indexCount/3;if(audit)audit<<"1,"<<dynamic<<','<<proxy->indexCount/3<<','<<radius<<",proxy\n";RestoreMesh();return;
        }
        XMFLOAT3 center{};float radius=0;if(!ObjectWorldBoundsSphere(object,center,radius))return;
        const float dx=center.x-eye.x,dz=center.z-eye.z,dist=std::sqrt(dx*dx+dz*dz);
        if(dist-radius>(dynamic?65.f:maxDistance)||radius<.4f||radius*270.f/std::max(dist,1.f)<3.f)return;
        if(object.mesh.authoredSurface && object.mesh.authoredSurface->thinGlass)return;
        if(!IsObjectVisibleInFrustum(object,frustum))return;
        // Missing/stale proxy retains its original rather than silently deleting a building.
        if(object.mesh.authoredSurface && object.mesh.authoredSurface->townBuilding)++fallbacks;
        DrawObject(object,view,projection);++draws;triangles+=object.mesh.indexCount/3;
        if(audit)audit<<"0,"<<dynamic<<','<<object.mesh.indexCount/3<<','<<radius<<','<<std::quoted(object.mesh.authoredSurface?object.mesh.authoredSurface->sourceName:"procedural")<<'\n';
    };
    const bool verify=verifyPixels && frame>=120 && !verifyDone && !verifyPending;
    if(verify){
        D3D11_QUERY_DESC d{D3D11_QUERY_OCCLUSION,0};
        ThrowIfFailed(g_renderer.device->CreateQuery(&d,&pixelQuery),"Reflection pixel proof query");
        d.Query=D3D11_QUERY_PIPELINE_STATISTICS;
        ThrowIfFailed(g_renderer.device->CreateQuery(&d,&pipelineQuery),"Reflection pipeline proof query");
        g_renderer.context->Begin(pixelQuery.Get());g_renderer.context->Begin(pipelineQuery.Get());
    }
    for(const auto& island:g_worldIslandInstances)if(island.streamed){
        for(const auto& object:island.objects)drawObject(object,false);
        for(const auto& object:island.interactionObjects)drawObject(object,true);
    }
    if(verify){g_renderer.context->End(pixelQuery.Get());g_renderer.context->End(pipelineQuery.Get());verifyPending=true;}
    for(const auto& object:g_dynamicObjects)if(ShouldDrawDynamicObjectInWaterReflection(object))drawObject(object,true);
    RestoreMesh();
}
inline void WriteHeader(std::ostream& out){out<<",reflection_budget_active,reflection_budget_updated,reflection_budget_interval,reflection_budget_draws,reflection_budget_triangles,reflection_budget_culled,reflection_budget_fallbacks,reflection_proxy_assets,reflection_proxy_failures";}
inline void WriteCsv(std::ostream& out){out<<','<<active<<','<<updated<<','<<interval<<','<<draws<<','<<triangles<<','<<culled<<','<<fallbacks<<','<<assetsLoaded<<','<<assetsFailed;}
}

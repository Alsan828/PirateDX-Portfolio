#pragma once
#include "pirate_ship_storm_rig_types.h"
#include "resources/ships/generated/pirate_ship_storm_rig.generated.h"
#include "gameplay/ships/pirate_ship_kind.h"
#include "resources/ships/generated/pirate_warship_rig.generated.h"
#include <array>
#include <cmath>
#include <cstring>
#include <limits>
#include <map>
#include <sstream>
#include <string>
#include <vector>

void WriteRuntimeDiagnostic(const char* event,const std::string& detail) noexcept;

namespace ShipStormRig
{
struct Surface
{
    ComPtr<ID3D11ShaderResourceView> vertices,ropes;
    XMFLOAT3 sailPlane{};
    std::uint32_t boundVertices=0,movableVertices=0,ropeCurves=0,referenceSegments=0;
    float cullingEnvelope=0;
    bool sail=false;
};
inline ComPtr<ID3D11Buffer> drawBuffer;
inline ID3D11Device* drawDevice=nullptr;
inline bool bound=false;

inline void Disable()
{
    if(!bound)return;
    ID3D11Buffer* none=nullptr;
    ID3D11ShaderResourceView* views[2]{};
    g_renderer.context->VSSetConstantBuffers(9,1,&none);
    g_renderer.context->VSSetShaderResources(30,2,views);
    bound=false;
}
struct History
{
    std::uint32_t key=0;
    bool used=false;
    float touched=0;
    DrawConstants value;
};
struct Runtime
{
    std::array<History,128> history{};
    float sourceTime=-1,animationTime=0;
    std::uint32_t seed=0;
    SceneKind scene{};
    GameFlow flow{};
    ShipHullKind ownHull{};
};
inline Runtime runtime;

inline void EnsureContext()
{
    const float now=g_game.timeSeconds;
    if(runtime.sourceTime>=0 && runtime.seed==g_game.worldSeed && now>=runtime.sourceTime &&
        runtime.scene==g_game.scene && runtime.flow==g_game.flow && runtime.ownHull==g_ownShipHullKind)return;
    runtime={};runtime.seed=g_game.worldSeed;runtime.sourceTime=now;runtime.animationTime=now;
    runtime.scene=g_game.scene;runtime.flow=g_game.flow;runtime.ownHull=g_ownShipHullKind;
    if(g_game.flow==GameFlow::MainMenu) {
        Disable();drawBuffer.Reset();drawDevice=nullptr;
    }
}
inline void BeginFrame()
{
    frameStatus={};EnsureContext();
    // Retire disappeared instances even when no replacement ship is resolved.
    // Mesh/SRV ownership remains with the existing authored-surface lifetime.
    for(auto& item:runtime.history)
        if(item.used && g_game.timeSeconds-item.touched>1.0f)item={};
}
inline void Bind(const RenderMesh& mesh,bool shadow=false,bool reflection=false)
{
    if(!mesh.authoredSurface || !mesh.authoredSurface->stormRig || mesh.stormRig.control.x<.5f) {
        Disable();return;
    }
    if(!drawBuffer || drawDevice!=g_renderer.device.Get()) {
        drawBuffer.Reset();drawDevice=g_renderer.device.Get();
        D3D11_BUFFER_DESC desc{};desc.ByteWidth=sizeof(DrawConstants);
        desc.Usage=D3D11_USAGE_DYNAMIC;desc.BindFlags=D3D11_BIND_CONSTANT_BUFFER;desc.CPUAccessFlags=D3D11_CPU_ACCESS_WRITE;
        ThrowIfFailed(g_renderer.device->CreateBuffer(&desc,nullptr,&drawBuffer),"Ship rig constants upload failed");
    }
    D3D11_MAPPED_SUBRESOURCE mapped{};
    ThrowIfFailed(g_renderer.context->Map(drawBuffer.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&mapped),"Ship rig constants update failed");
    auto state=mesh.stormRig;
    const auto& source=*mesh.authoredSurface->stormRig;
    if(source.sail) {
        const auto& n=source.sailPlane;
        const float facing=std::clamp(std::abs(n.x*state.wind.x+n.y*state.wind.y+n.z*state.wind.z),0.0f,1.0f);
        // Per-sail tension is a uniform visual input. Rope reef anchors keep
        // the ship's original mean fill, identical to its CPU matrix.
        state.response.x*=.20f+.80f*facing;
    }
    std::memcpy(mapped.pData,&state,sizeof(DrawConstants));g_renderer.context->Unmap(drawBuffer.Get(),0);
    auto* buffer=drawBuffer.Get();g_renderer.context->VSSetConstantBuffers(9,1,&buffer);
    ID3D11ShaderResourceView* views[]={source.ropes.Get(),source.vertices.Get()};
    g_renderer.context->VSSetShaderResources(30,2,views);
    bound=true;
    const size_t pass=shadow?2:reflection?1:0;
    ++frameStatus.submitted[pass][source.sail?0:1];
    auto& geometry=frameStatus.geometry[pass];
    geometry.vertices+=source.boundVertices;geometry.movableVertices+=source.movableVertices;
    geometry.ropeCurves+=source.ropeCurves;geometry.referenceSegments+=source.referenceSegments;
    auto& envelope=source.sail?geometry.sailEnvelope:geometry.ropeEnvelope;
    envelope=std::max(envelope,source.cullingEnvelope);
    const bool own=state.control.w<1.0f;
    if(own && pass==0){frameStatus.ownShip=state;frameStatus.hasOwnShip=true;}
    if(pass==0) {
        static std::uint32_t loggedSeed=0;
        static std::array<std::array<bool,3>,4> logged{};
        if(loggedSeed!=g_game.worldSeed){loggedSeed=g_game.worldSeed;logged={};}
        const size_t kind=(own?0:2)+(source.sail?0:1);
        const size_t band=state.response.y>.45f?2:state.wind.w>.25f?1:0;
        if(!logged[kind][band]) {
            logged[kind][band]=true;
            std::ostringstream detail;
            detail<<"revision=2 part="<<mesh.authoredSurface->sourceName<<" own="<<own
                <<" time="<<state.weather.z<<" wind="<<state.wind.w<<" storm="<<state.response.y
                <<" gust="<<state.weather.x<<" turbulence="<<state.weather.y<<" open="<<state.weather.w
                <<" sailEnabled="<<state.control.y<<" ropeEnabled="<<state.control.z
                <<" cbBytes="<<sizeof(DrawConstants)<<" vertices="<<mesh.vertexCount;
            WriteRuntimeDiagnostic("ship_rig_submit",detail.str());
        }
    }
}
template<class T>
inline ComPtr<ID3D11ShaderResourceView> Upload(const std::vector<T>& values)
{
    if(values.empty())return {};
    D3D11_BUFFER_DESC desc{};desc.ByteWidth=static_cast<UINT>(values.size()*sizeof(T));
    desc.Usage=D3D11_USAGE_IMMUTABLE;desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;
    desc.MiscFlags=D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;desc.StructureByteStride=sizeof(T);
    D3D11_SUBRESOURCE_DATA initial{};initial.pSysMem=values.data();ComPtr<ID3D11Buffer> buffer;
    ThrowIfFailed(g_renderer.device->CreateBuffer(&desc,&initial,&buffer),"Ship rig binding upload failed");
    D3D11_SHADER_RESOURCE_VIEW_DESC srv{};srv.Format=DXGI_FORMAT_UNKNOWN;srv.ViewDimension=D3D11_SRV_DIMENSION_BUFFER;
    srv.Buffer.NumElements=static_cast<UINT>(values.size());ComPtr<ID3D11ShaderResourceView> view;
    ThrowIfFailed(g_renderer.device->CreateShaderResourceView(buffer.Get(),&srv,&view),"Ship rig binding view failed");return view;
}
inline XMFLOAT3 Sub(const XMFLOAT3& a,const XMFLOAT3& b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline float Dot(const XMFLOAT3& a,const XMFLOAT3& b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline XMFLOAT3 Scale(const XMFLOAT3& a,float s){return {a.x*s,a.y*s,a.z*s};}

inline void Prepare(RenderMesh& mesh,const std::vector<Vertex>& vertices,
    const std::vector<AuthoredNormalTangent>& basis,ShipHullKind hull)
{
    using namespace pirate::ship_storm_rig;
    // The old proxy contains the complete static rig, so remove it from ALL
    // parts of these two ships, not only the newly movable batch.
    mesh.reflectionProxy.reset();
    const bool warship=hull==ShipHullKind::Warship;
    const auto* sails=warship?kWarshipSails:kAdventurerSails;
    const size_t sailCount=warship?std::size(kWarshipSails):std::size(kAdventurerSails);
    const auto* ropes=warship?kWarshipRopes:kAdventurerRopes;
    const size_t ropeCount=warship?std::size(kWarshipRopes):std::size(kAdventurerRopes);
    const auto* points=warship?kWarshipPoints:kAdventurerPoints;
    const auto& name=mesh.authoredSurface->sourceName;
    std::vector<VertexBinding> bindings;std::vector<RopeBinding> ropeBindings;
    std::uint32_t rigCurves=0,referenceSegments=0;
    float envelope=0;
    const Sail* sail=nullptr;
    for(size_t i=0;i<sailCount;++i)if(sails[i].partName==name){sail=&sails[i];break;}
    if(sail) {
        if(basis.size()!=vertices.size())throw std::runtime_error("Ship sail basis count mismatch");
        const XMFLOAT3 gu{sail->gradU.x,sail->gradU.y,sail->gradU.z},gv{sail->gradV.x,sail->gradV.y,sail->gradV.z};
        XMFLOAT3 plane{gu.y*gv.z-gu.z*gv.y,gu.z*gv.x-gu.x*gv.z,gu.x*gv.y-gu.y*gv.x};
        const float planeLength=std::sqrt(Dot(plane,plane));
        if(planeLength<1.e-8f)throw std::runtime_error("Ship sail rest frame is degenerate");
        plane=Scale(plane,1/planeLength);
        // Solidify rim triangles have separately repaired planar texture UVs.
        // Some rim UVs are normalized and their normal faces the sail plane
        // MORE strongly than the cloth. Only indexed unit-cell triangles on
        // the audited cloth grid may supply deformation UVs. Render UVs and
        // their authored tangents remain untouched.
        struct Seam {XMFLOAT2 uv{};bool canonical=false;XMFLOAT3 gradU{},gradV{};float weight=0;};
        struct GridCoord {int u=0,v=0;bool valid=false;};
        std::map<std::array<float,3>,size_t> seamLookup;
        std::vector<Seam> seams;std::vector<size_t> seamIndex(vertices.size());
        std::vector<GridCoord> grid(vertices.size());
        std::vector<std::array<std::uint32_t,3>> clothTriangles;
        if(sail->kind==1)for(size_t i=0;i<vertices.size();++i) {
            const auto& p=vertices[i].position;
            const std::array<float,3> key{p.x,p.y,p.z};
            const auto [found,inserted]=seamLookup.emplace(key,seams.size());
            if(inserted)seams.emplace_back();
            seamIndex[i]=found->second;
            const auto uv=vertices[i].uv;
            if(uv.x<-.00001f||uv.x>1.00001f||uv.y<-.00001f||uv.y>1.00001f)continue;
            const float u=uv.x*sail->gridU,v=uv.y*sail->gridV;
            const int iu=static_cast<int>(std::lround(u)),iv=static_cast<int>(std::lround(v));
            if(std::abs(u-iu)<=.00002f&&std::abs(v-iv)<=.00002f)
                grid[i]={iu,iv,true};
        }
        if(sail->kind==1) {
            const auto& indices=mesh.authoredSurface->rigPreparationIndices;
            if(!sail->gridU||!sail->gridV||!indices||indices->size()%3)
                throw std::runtime_error("Ship sail cloth chart requires actual preparation indices and audited grid");
            for(size_t i=0;i<indices->size();i+=3) {
                const std::array<std::uint32_t,3> tri{(*indices)[i],(*indices)[i+1],(*indices)[i+2]};
                for(auto j:tri)if(j>=vertices.size())throw std::runtime_error("Ship sail binding index mismatch");
                const auto a=grid[tri[0]],b=grid[tri[1]],c=grid[tri[2]];
                if(!a.valid||!b.valid||!c.valid)continue;
                if(std::max({a.u,b.u,c.u})-std::min({a.u,b.u,c.u})!=1||
                   std::max({a.v,b.v,c.v})-std::min({a.v,b.v,c.v})!=1||
                   std::abs((b.u-a.u)*(c.v-a.v)-(b.v-a.v)*(c.u-a.u))!=1)continue;
                clothTriangles.push_back(tri);
                for(auto j:tri) {
                    const auto uv=vertices[j].uv;auto& seam=seams[seamIndex[j]];
                    if(seam.canonical&&(std::abs(seam.uv.x-uv.x)>.00001f||std::abs(seam.uv.y-uv.y)>.00001f))
                        throw std::runtime_error("Ship sail has conflicting cloth charts at one rest position");
                    seam.uv={std::clamp(uv.x,0.0f,1.0f),std::clamp(uv.y,0.0f,1.0f)};seam.canonical=true;
                }
            }
            if(clothTriangles.size()!=size_t(4)*sail->gridU*sail->gridV)
                throw std::runtime_error("Ship sail cloth triangle census changed; source asset requires rebinding");
        }
        for(const auto& seam:seams)if(!seam.canonical)
            throw std::runtime_error("Ship sail position has no canonical cloth UV; source asset requires rebinding");
        bindings.resize(vertices.size());
        for(size_t i=0;i<vertices.size();++i) {
            const auto& vertex=vertices[i];auto& b=bindings[i];
            const XMFLOAT3 p{vertex.position.x-sail->origin.x,vertex.position.y-sail->origin.y,vertex.position.z-sail->origin.z};
            const XMFLOAT2 canonical=sail->kind==1?seams[seamIndex[i]].uv:XMFLOAT2{};
            const float u=sail->kind==1?canonical.x:Dot(p,gu);
            const float v=sail->kind==1?(sail->uvFlipV?1-canonical.y:canonical.y):Dot(p,gv);
            b.coord={u,v,static_cast<float>(sail->kind),sail->phase};
            b.gradU={gu.x,gu.y,gu.z,sail->width};b.gradV={gv.x,gv.y,gv.z,sail->height};
            // One pressure direction for all seams and both cloth skins;
            // gradients below describe scalar u/v derivatives only.
            b.extra={static_cast<float>(sail->pinnedEdge),plane.x,plane.y,plane.z};
        }
        // Only those actual cloth triangles contribute derivatives: repaired
        // rim charts cannot inject thickness-scale gradients. Welded positions
        // share the same average despite distinct render attributes.
        if(sail->kind==1) {
            for(const auto& tri:clothTriangles) {
                const auto a=tri[0],b=tri[1],c=tri[2];
                const auto e1=Sub(vertices[b].position,vertices[a].position),e2=Sub(vertices[c].position,vertices[a].position);
                const float aa=Dot(e1,e1),ab=Dot(e1,e2),bb=Dot(e2,e2),det=aa*bb-ab*ab;
                if(det<1.e-12f)continue;
                const float du1=bindings[b].coord.x-bindings[a].coord.x,du2=bindings[c].coord.x-bindings[a].coord.x;
                const float dv1=bindings[b].coord.y-bindings[a].coord.y,dv2=bindings[c].coord.y-bindings[a].coord.y;
                if(std::abs(du1*dv2-du2*dv1)<1.e-8f)continue;
                const float w=std::sqrt(det);
                const float ux=(bb*du1-ab*du2)/det,uy=(aa*du2-ab*du1)/det;
                const float vx=(bb*dv1-ab*dv2)/det,vy=(aa*dv2-ab*dv1)/det;
                const XMFLOAT3 u{(ux*e1.x+uy*e2.x)*w,(ux*e1.y+uy*e2.y)*w,(ux*e1.z+uy*e2.z)*w};
                const XMFLOAT3 v{(vx*e1.x+vy*e2.x)*w,(vx*e1.y+vy*e2.y)*w,(vx*e1.z+vy*e2.z)*w};
                for(auto j:{a,b,c}) {
                    auto& seam=seams[seamIndex[j]];
                    seam.gradU.x+=u.x;seam.gradU.y+=u.y;seam.gradU.z+=u.z;
                    seam.gradV.x+=v.x;seam.gradV.y+=v.y;seam.gradV.z+=v.z;seam.weight+=w;
                }
            }
            for(size_t i=0;i<bindings.size();++i) {
                const auto& seam=seams[seamIndex[i]];
                if(seam.weight<=0)throw std::runtime_error("Ship sail cloth position has no nondegenerate derivative");
                const auto u=Scale(seam.gradU,1/seam.weight),v=Scale(seam.gradV,1/seam.weight);
                bindings[i].gradU={u.x,u.y,u.z,sail->width};bindings[i].gradV={v.x,v.y,v.z,sail->height};
            }
        }
        envelope=.18f*std::max(sail->width,sail->height);++loadedSails;
    } else if(name.rfind("storm_rigging_",0)==0) {
        bindings.resize(vertices.size());ropeBindings.resize(ropeCount);
        for(size_t r=0;r<ropeCount;++r) {
            const auto& rope=ropes[r];auto& gpu=ropeBindings[r];
            for(const auto parent:{rope.anchorParentA,rope.anchorParentB})
                if(parent>=0 && (static_cast<size_t>(parent)>=ropeCount ||
                    ropes[parent].anchorParentA>=0 || ropes[parent].anchorParentB>=0 ||
                    ropes[parent].anchorSailA>=0 || ropes[parent].anchorSailB>=0))
                    throw std::runtime_error("Ship rig parent must be a fixed-end root rope");
            const auto& a=points[rope.pointOffset];const auto& b=points[rope.pointOffset+rope.pointCount-1];
            gpu.endpointA={a.x,a.y,a.z,static_cast<float>(rope.anchorParentA)};
            gpu.endpointB={b.x,b.y,b.z,static_cast<float>(rope.anchorParentB)};
            const bool loose=rope.kind==RopeKind::Slack;
            gpu.shape={rope.restLength,loose?1.0f:0.0f,rope.phase,loose?1.0f:0.0f};
            gpu.anchors={rope.parentTA,rope.parentTB,0,0};
            const auto sailPivot=[&](int index,const Point& anchor) {
                if(index<0)return XMFLOAT4{};
                if(static_cast<size_t>(index)>=sailCount)throw std::runtime_error("Ship rig sail anchor mismatch");
                const auto& c=sails[index].corners;const auto& p=sails[index];
                // Quad top-center/triangle head is the exact existing reef pivot.
                XMFLOAT3 pivot{c[0].x,c[0].y,c[0].z};
                if(p.kind==1)pivot={(c[0].x+c[1].x)*.5f,(c[0].y+c[1].y)*.5f,(c[0].z+c[1].z)*.5f};
                if(warship)for(const auto& s:pirate::warship_rig::kSails)
                    if(p.partName.rfind(s.prefix,0)==0){pivot={s.pivot.x,s.pivot.y,s.pivot.z};break;}
                if(!warship)pivot={0,9.17f,.40f};
                envelope=std::max(envelope,rope.restLength*.30f+std::hypot(.955f*(anchor.y-pivot.y),.82f*(anchor.z-pivot.z)));
                return XMFLOAT4{pivot.x,pivot.y,pivot.z,1};
            };
            gpu.sailPivotA=sailPivot(rope.anchorSailA,a);gpu.sailPivotB=sailPivot(rope.anchorSailB,b);
            envelope=std::max(envelope,.30f*rope.restLength);
            if(rope.partName!=name)continue;
            if(size_t(rope.firstVertex)+rope.vertexCount>vertices.size())throw std::runtime_error("Ship rope vertex range mismatch");
            for(size_t i=rope.firstVertex;i<size_t(rope.firstVertex)+rope.vertexCount;++i) {
                float nearest=std::numeric_limits<float>::max(),t=0;XMFLOAT3 gradient{};
                for(size_t j=0;j+1<rope.pointCount;++j) {
                    const auto& p=points[rope.pointOffset+j];const auto& q=points[rope.pointOffset+j+1];
                    const XMFLOAT3 e{q.x-p.x,q.y-p.y,q.z-p.z},d{vertices[i].position.x-p.x,vertices[i].position.y-p.y,vertices[i].position.z-p.z};
                    const float lenSq=Dot(e,e);if(lenSq<1.e-10f)continue;
                    const float h=std::clamp(Dot(d,e)/lenSq,0.0f,1.0f);const auto error=Sub(d,Scale(e,h));
                    const float distance=Dot(error,error);
                    if(distance<nearest){nearest=distance;t=p.t+(q.t-p.t)*h;gradient=Scale(e,(q.t-p.t)/lenSq);}
                }
                bindings[i].coord={t,0,3,static_cast<float>(r)};
                bindings[i].gradU={gradient.x,gradient.y,gradient.z,rope.restLength};
            }
            ++loadedRopes;
            ++rigCurves;referenceSegments+=rope.pointCount-1;
        }
        for(const auto& b:bindings)if(b.coord.z!=3)throw std::runtime_error("Ship rig has unbound rope vertices");
    }
    if(bindings.empty())return;
    auto payload=std::make_shared<Surface>();payload->vertices=Upload(bindings);payload->ropes=Upload(ropeBindings);
    payload->boundVertices=static_cast<std::uint32_t>(bindings.size());payload->cullingEnvelope=envelope;
    payload->ropeCurves=rigCurves;payload->referenceSegments=referenceSegments;
    // Structural weights only: no per-frame CPU deformation or GPU readback.
    // These are bound render vertices, including skin/seam copies, not unique
    // fixed points or evidence of instantaneous nonzero displacement.
    for(const auto& b:bindings) {
        bool movable=false;
        const float u=Clamp01(b.coord.x),v=Clamp01(b.coord.y);
        if(b.coord.z<2.5f) {
            float belly=0,edge=0;
            if(b.coord.z<1.5f) {
                const float across=4*u*(1-u),vertical=4*v*(1-v),top=v*v*(3-2*v);
                belly=across*vertical;edge=across*v*v+.55f*(1-across)*vertical*top;
            } else {
                const float third=std::max(1-u-v,0.0f),a=b.extra.x<.5f?u:b.extra.x<1.5f?v:third;
                belly=27*u*v*third;edge=4*a*(1-a);
            }
            movable=std::max(belly,edge)>1.e-6f;
        } else {
            const auto& rope=ropeBindings[static_cast<size_t>(b.coord.w)];
            const float sine=std::sin(u*3.14159265f);
            const auto movingAnchor=[&](const XMFLOAT4& end,const XMFLOAT4& pivot,float parentT) {
                const float s=std::sin(Clamp01(parentT)*3.14159265f);
                const bool parent=end.w>=0 && s*s>1.e-6f;
                const bool reef=pivot.w>.5f && (std::abs(end.y-pivot.y)>1.e-6f || std::abs(end.z-pivot.z)>1.e-6f);
                return parent||reef;
            };
            movable=sine*sine>1.e-6f ||
                (1-u>1.e-6f && movingAnchor(rope.endpointA,rope.sailPivotA,rope.anchors.x)) ||
                (u>1.e-6f && movingAnchor(rope.endpointB,rope.sailPivotB,rope.anchors.y));
        }
        if(movable)++payload->movableVertices;
    }
    if(sail) {
        const auto& u=sail->gradU;const auto& v=sail->gradV;
        payload->sailPlane={u.y*v.z-u.z*v.y,u.z*v.x-u.x*v.z,u.x*v.y-u.y*v.x};
        payload->sailPlane=Scale(payload->sailPlane,1/std::sqrt(Dot(payload->sailPlane,payload->sailPlane)));
        payload->sail=true;
    }
    auto surface=std::make_shared<AuthoredMeshSurface>(*mesh.authoredSurface);surface->stormRig=std::move(payload);
    surface->rigPreparationIndices.reset();
    surface->localBoundsMinimum.x-=envelope;surface->localBoundsMinimum.y-=envelope;surface->localBoundsMinimum.z-=envelope;
    surface->localBoundsMaximum.x+=envelope;surface->localBoundsMaximum.y+=envelope;surface->localBoundsMaximum.z+=envelope;
    mesh.authoredSurface=std::move(surface);mesh.localBoundsRadius+=envelope;
    mesh.localBoundsMinY-=envelope;mesh.localBoundsMaxY+=envelope;loadedVertices+=static_cast<std::uint32_t>(bindings.size());
}

inline DrawConstants Resolve(const XMFLOAT3& position,const XMFLOAT3& worldVelocity,
    const XMMATRIX& hullWorld,float open,float fill,float phase)
{
    EnsureContext();
    const float now=g_game.timeSeconds;
    auto& history=runtime.history;auto& sourceTime=runtime.sourceTime;auto& animationTime=runtime.animationTime;
    if(now!=sourceTime) {if(!controls.freeze)animationTime+=std::max(0.0f,now-sourceTime);sourceTime=now;}
    std::uint32_t key=0;std::memcpy(&key,&phase,sizeof(key));key^=g_game.worldSeed;
    auto* selected=&history[0];
    for(auto& item:history) {
        if(item.used && item.key==key){selected=&item;break;}
        if(!item.used || item.touched<selected->touched)selected=&item;
    }
    const bool fresh=!selected->used || selected->key!=key || now-selected->touched>1.0f;
    const float delta=fresh?0:std::clamp(now-selected->touched,0.0f,.2f);
    DrawConstants result=selected->value;
    if(!controls.freeze || fresh) {
        const auto field=SampleWeatherFieldCpu({position.x,position.z});
        const auto cloud=ResolveCloudState(field);const auto rain=ResolveRainState(field,cloud);
        const float local=g_game.debugWeatherManual?Clamp01(g_game.debugWeatherWind):
            Clamp01(.14f+field.instability*.78f+field.convection*.18f+rain.precipitation*.08f);
        // Visual conversion only: windStrength is 0..1, worldVelocity is
        // world units/sec. Both terms share those units before subtraction.
        // The visible wind field uses this same maximum. Averaging the
        // authoritative wind down toward a local target hid storm motion.
        const float strength=Clamp01(std::max(local,g_game.windStrength));
        const float speed=strength*18.0f*(1+g_game.windGust*.25f);
        const XMFLOAT3 apparent{g_game.windDirection.x*speed-worldVelocity.x,0,g_game.windDirection.y*speed-worldVelocity.z};
        XMFLOAT3 localWind{};XMStoreFloat3(&localWind,XMVector3TransformNormal(XMLoadFloat3(&apparent),XMMatrixInverse(nullptr,hullWorld)));
        const float magnitude=std::sqrt(Dot(apparent,apparent));
        const float norm=std::sqrt(Dot(localWind,localWind));if(norm>1.e-5f)localWind=Scale(localWind,1/norm);
        const XMFLOAT4 target{localWind.x,localWind.y,localWind.z,Clamp01(magnitude/22.0f)};
        const float rate=3.2f*std::clamp(controls.responseSpeed,.25f,3.0f);
        const float blend=fresh?1.0f:1-std::exp(-delta*rate);
        const float decay=fresh?1.0f:1-std::exp(-delta*rate*std::clamp(controls.settlingDamping,.25f,3.0f));
        auto mix=[blend](float old,float value){return old+(value-old)*blend;};
        // Damping controls the wind-load envelope's decay, without changing
        // wave frequencies or introducing an unbounded spring simulation.
        // Both controls at 1 preserve revision 2's accepted response exactly.
        auto mixLoad=[blend,decay](float old,float value){return old+(value-old)*(value<old?decay:blend);};
        result.wind={mix(result.wind.x,target.x),mix(result.wind.y,target.y),mix(result.wind.z,target.z),0};
        const float energy=mixLoad(result.response.z,target.w);
        const float stormRaw=g_game.debugWeatherManual?Clamp01(g_game.debugWeatherStorm):
            Clamp01(field.convection*field.instability);
        const float strongWind=Clamp01((strength-.35f)/.50f);
        const float agitation=std::max(stormRaw,std::max(strongWind,
            std::max(g_game.windTurbulence*.85f,g_game.windGust*.85f)));
        const float stormInput=Clamp01((agitation-.15f)/.70f);
        const float stormTarget=stormInput*stormInput*(3-2*stormInput);
        const float storm=mixLoad(result.response.y,stormTarget);
        const float directionWeight=std::min(1.0f,std::sqrt(result.wind.x*result.wind.x+result.wind.y*result.wind.y+result.wind.z*result.wind.z));
        // As opposing directions interpolate through zero, fade pressure to
        // zero too. Normalizing that vector in the VS cannot flip a loaded sail.
        result.wind.w=std::max(energy,storm*.85f)*directionWeight;
        result.weather={mixLoad(result.weather.x,g_game.windGust),mixLoad(result.weather.y,g_game.windTurbulence),animationTime,Clamp01(open)};
        result.response={Clamp01(fill),storm,energy,0};
    }
    result.weather.w=Clamp01(open);result.response.x=Clamp01(fill);
    result.control={controls.enabled?1.0f:0.0f,controls.sails?1.0f:0.0f,controls.ropes?1.0f:0.0f,phase};
    result.tuning={controls.belly,controls.edges,controls.tight,controls.loose};result.diagnostic.x=controls.showBindings?1.0f:0.0f;
    selected->used=true;selected->key=key;selected->touched=now;selected->value=result;
    return result;
}
}

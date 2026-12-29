#pragma once
#include <algorithm>
#include <array>
#include <climits>
#include <cmath>
#include <cstdint>
#include <limits>
#include <sstream>
#include <vector>

// An additional far annulus, not a rescale/replacement of the authored inner sea.
// Included after Renderer, Object, mesh source and frustum helpers are available.
namespace WorldSeaHorizon
{
// The formal grid follows camera XZ. Each immutable index range keeps the
// original triangle order and both diagonals, including a displacement margin.
// A vertical curtain encloses rays at ANY height, including wake and storm peaks.
struct ViewSlice { XMFLOAT2 axis; UINT first=0,count=0; };
inline std::array<ViewSlice,16> viewSlices{};
inline ComPtr<ID3D11Buffer> viewIndices;
inline bool triedViewIndices=false;
inline constexpr float sliceSide=.34202015f, sliceForward=.93969262f; // inward normals of a +/-70 degree wedge
inline constexpr float slicePadding=24.f;

inline void PrepareViewSlices()
{
    triedViewIndices=true;
    const auto grid=PirateRender::BuildWorldSeaMeshSource<kWorldSeaMeshCells>(kWorldSeaMeshHalfSize);
    std::vector<uint16_t> indices;
    std::vector<uint8_t> outside(grid.vertices.size());
    for(size_t i=0;i<viewSlices.size();++i) {
        const float yaw=DirectX::XM_2PI*float(i)/float(viewSlices.size());
        auto& slice=viewSlices[i];
        slice.axis={std::sin(yaw),std::cos(yaw)};
        slice.first=static_cast<UINT>(indices.size());
        for(size_t j=0;j<outside.size();++j) {
            const auto& p=grid.vertices[j].position;
            const float along=(p.x*slice.axis.x+p.z*slice.axis.y)*sliceForward;
            const float across=(p.x*slice.axis.y-p.z*slice.axis.x)*sliceSide;
            outside[j]=uint8_t((along+across < -slicePadding ? 1 : 0) |
                               (along-across < -slicePadding ? 2 : 0));
        }
        for(size_t j=0;j<grid.indices.size();j+=3) {
            auto tri=grid.indices.data()+j;
            if(!(outside[tri[0]] & outside[tri[1]] & outside[tri[2]]))
                indices.insert(indices.end(),tri,tri+3);
        }
        slice.count=static_cast<UINT>(indices.size())-slice.first;
    }
    D3D11_BUFFER_DESC desc{};desc.Usage=D3D11_USAGE_IMMUTABLE;desc.BindFlags=D3D11_BIND_INDEX_BUFFER;
    desc.ByteWidth=static_cast<UINT>(indices.size()*sizeof(uint16_t));
    D3D11_SUBRESOURCE_DATA data{};data.pSysMem=indices.data();
    g_renderer.device->CreateBuffer(&desc,&data,viewIndices.GetAddressOf());
}

// Preserve triangle order and the original edge factors. Only the index stream
// is short-lived. Reuse the canonical maker so camera motion never changes
// the wind-sea sampling lattice, even on a long telephoto pan.
inline ComPtr<ID3D11Buffer> nearIndices;
inline const ViewSlice* NarrowView(const WaterConstantBuffer& water,float gerstner)
{
    static const bool disabled=GetEnvironmentVariableW(L"PIRATEDX_SEALIGHT_NO_CURTAIN",nullptr,0)>0 ||
        GetEnvironmentVariableW(L"PIRATEDX_R25_NO_CURTAIN",nullptr,0)>0;
    if(disabled || !(static_cast<unsigned>(water.underwaterParams.x)&65536u))return nullptr;
    const auto& c=WorldCurvature::current;
    const float heading=std::sqrt(c.forward.x*c.forward.x+c.forward.z*c.forward.z);
    if(!(heading>.27f && c.up.w>.62f && c.right.w>.42f))return nullptr;
    const XMFLOAT2 f{c.forward.x/heading,c.forward.z/heading};
    float right=0,left=0;
    for(int iy:{-1,1})for(int ix:{-1,1}) {
        const float dx=c.forward.x+ix*1.01f*c.right.x/c.right.w+iy*1.01f*c.up.x/c.up.w;
        const float dz=c.forward.z+ix*1.01f*c.right.z/c.right.w+iy*1.01f*c.up.z/c.up.w;
        const float forward=dx*f.x+dz*f.y;
        if(!(forward>.14f))return nullptr;
        const float slope=(dx*f.y-dz*f.x)/forward;
        right=std::max(right,slope);
        left=std::max(left,-slope);
    }
    // A positive combination of the four corner rays spans the frustum.
    // Each half-plane is vertical, so the height of even an active wake
    // can never invalidate the test. Curvature moves XZ only via its final
    // view-up arc. Bound the shift BEFORE interpolation at the eye plane.
    const auto plane=[&](float tangent,float side) {
        const float s=1.f/std::sqrt(1.f+tangent*tangent);
        const float x=(f.x*tangent+f.y*side)*s,z=(f.y*tangent-f.x*side)*s;
        const float arc=(std::abs(c.up.x*x)+std::abs(c.up.z*z))*.073f/c.up.w;
        return XMFLOAT3{x,z,arc};
    };
    const auto a=plane(right,-1),b=plane(left,1);
    // The two bounded orbits contribute <= .32/sqrt(5) and
    // 1.48*1.32/sqrt(5.7) m. Allow a further 2 m plus transform precision.
    const float support=gerstner+3.15f;
    if(!(support<24.f))return nullptr;
    static const auto grid=PirateRender::BuildWorldSeaMeshSource<kWorldSeaMeshCells>(kWorldSeaMeshHalfSize);
    static std::vector<uint8_t> outside(grid.vertices.size());
    static ViewSlice run{};
    if(!nearIndices) {
        D3D11_BUFFER_DESC desc{};
        desc.Usage=D3D11_USAGE_DYNAMIC;
        desc.CPUAccessFlags=D3D11_CPU_ACCESS_WRITE;
        desc.BindFlags=D3D11_BIND_INDEX_BUFFER;
        desc.ByteWidth=UINT(grid.indices.size()*sizeof(uint16_t));
        if(FAILED(g_renderer.device->CreateBuffer(&desc,nullptr,&nearIndices)))return nullptr;
    }
    for(size_t i=0;i<grid.vertices.size();++i) {
        const auto& p=grid.vertices[i].position;
        // |p| and therefore this support function are convex over each
        // triangle. The max of signed distance + support is at a corner.
        const float depth=1.5f*(std::sqrt(p.x*p.x+p.z*p.z)+support)+192.f;
        outside[i]=uint8_t((a.x*p.x+a.y*p.z+a.z*depth < -support ? 1 : 0) |
                           (b.x*p.x+b.y*p.z+b.z*depth < -support ? 2 : 0));
    }
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if(FAILED(g_renderer.context->Map(nearIndices.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&mapped)))return nullptr;
    auto* target=static_cast<uint16_t*>(mapped.pData);
    UINT n=0;
    for(size_t i=0;i<grid.indices.size();i+=3) {
        const auto* tri=grid.indices.data()+i;
        if(!(outside[tri[0]] & outside[tri[1]] & outside[tri[2]])) {
            target[n]=tri[0];target[n+1]=tri[1];target[n+2]=tri[2];n+=3;
        }
    }
    g_renderer.context->Unmap(nearIndices.Get(),0);
    static const bool record=GetEnvironmentVariableW(L"PIRATEDX_SEALIGHT_COUNTERS",nullptr,0)>0 ||
        GetEnvironmentVariableW(L"PIRATEDX_R25_COUNTERS",nullptr,0)>0;
    static UINT sample=0;
    if(record && (sample++%120u)==0) {
        char line[180];
        std::snprintf(line,sizeof(line),"hs=%.0f left=%.3f right=%.3f padding=%.3f patches=%u",
            water.waterProfileParams.w,left,right,support,n/3);
        WriteRuntimeDiagnostic("sea_azimuth",line);
    }
    run.count=n;
    return n ? &run : nullptr;
}

inline const ViewSlice* CameraViewSlice(const WaterConstantBuffer& water,ID3D11Buffer*& indices)
{
    const auto& c=WorldCurvature::current;
    if(!c.eye.w || !XMVector3Equal(XMLoadFloat4(&c.eye),XMLoadFloat4(&water.cameraPositionTime)) ||
       !XMVector3Equal(water.view.r[0],XMLoadFloat4(&c.right)) ||
       !XMVector3Equal(water.view.r[1],XMLoadFloat4(&c.up)) ||
       !XMVector3Equal(water.view.r[2],XMLoadFloat4(&c.forward)) ||
       !XMVector4Equal(water.projection.r[0],XMVectorSet(c.right.w,0,0,0)) ||
       !XMVector4Equal(water.projection.r[1],XMVectorSet(0,c.up.w,0,0)) ||
       !XMVector4Equal(water.projection.r[3],g_XMIdentityR2) ||
       !XMVector4Equal(water.view.r[3],g_XMIdentityR3) ||
       !(c.right.w>0.f && c.up.w>0.f) || water.waveTuneBands.w>.5f || water.waveTunePreviousBands.w>.5f)
        return nullptr;
    const auto viewEye=XMVector3TransformCoord(XMLoadFloat4(&c.eye),XMMatrixTranspose(water.view));
    if(!(XMVectorGetX(XMVector3LengthSq(viewEye))<.0625f))return nullptr;
    const auto world=XMMatrixTranspose(water.world);
    if(!XMVector3Equal(world.r[0],g_XMIdentityR0) || !XMVector3Equal(world.r[1],g_XMIdentityR1) ||
       !XMVector3Equal(world.r[2],g_XMIdentityR2) || XMVectorGetX(world.r[3])!=c.eye.x ||
       XMVectorGetZ(world.r[3])!=c.eye.z) return nullptr;
    float amplitude=0.f;
    for(size_t i=0;i<std::size(water.gerstnerWaveData0);++i) {
        if(!(water.gerstnerWaveData1[i].y>=0.f))return nullptr;
        amplitude+=std::abs(water.gerstnerWaveData0[i].w);
    }
    const float environment=std::max(std::abs(water.waveTuneSeed.z),std::abs(water.waveTunePreviousSeed.z));
    // Untuned Gerstner gain <=1.40, steepness <=.92 and depth factors <=1.
    // Keep a further factor of two and reserve two metres for numerical rounding.
    const float margin=3.f*amplitude*environment*std::max(.36f,std::abs(water.waterObjectParams.x))+
        .0001f*(std::abs(c.eye.x)+std::abs(c.eye.y)+std::abs(c.eye.z));
    if(!(margin < slicePadding-3.15f))return nullptr;
    if(!std::isfinite(c.forward.x) || !std::isfinite(c.forward.z))return nullptr;
    if(auto result=NarrowView(water,margin)) {
        indices=nearIndices.Get();
        return result;
    }
    if(!triedViewIndices)PrepareViewSlices();
    if(!viewIndices)return nullptr;
    const int index=int(std::lround(std::atan2(c.forward.x,c.forward.z)*16.f/DirectX::XM_2PI));
    const auto& slice=viewSlices[(index+16)%16];
    // Curvature subtracts a nonnegative multiple of camera up from each
    // vertex. Keep both rejected half-spaces convex after this shift, even
    // for a tessellated triangle crossing the eye plane with a tall wake.
    const float upAlong=(c.up.x*slice.axis.x+c.up.z*slice.axis.y)*sliceForward;
    const float upAcross=(c.up.x*slice.axis.y-c.up.z*slice.axis.x)*sliceSide;
    if(!(upAlong>=std::abs(upAcross)))return nullptr;
    // Positive cone of the four corner rays contains the entire perspective
    // frustum. The curved projection moves clip Y by at most .072 of W.
    for(int y:{-1,1})for(int x:{-1,1}) {
        const float dx=c.forward.x+x*c.right.x/c.right.w+y*1.075f*c.up.x/c.up.w;
        const float dz=c.forward.z+x*c.right.z/c.right.w+y*1.075f*c.up.z/c.up.w;
        const float along=(dx*slice.axis.x+dz*slice.axis.y)*sliceForward;
        if(!(along>std::abs(dx*slice.axis.y-dz*slice.axis.x)*sliceSide+.002f))return nullptr;
    }
    indices=viewIndices.Get();
    return &slice;
}

inline bool IsInnerSea(const Object& object)
{
    return g_worldSeaMesh.vertexBuffer && g_worldSeaMesh.indexBuffer &&
        object.mesh.vertexBuffer.Get()==g_worldSeaMesh.vertexBuffer.Get() &&
        object.mesh.indexBuffer.Get()==g_worldSeaMesh.indexBuffer.Get();
}
inline void Clear()
{
    viewIndices.Reset();nearIndices.Reset();triedViewIndices=false;
    g_renderer.worldSeaHorizonVertices.Reset();g_renderer.worldSeaHorizonIndices.Reset();
    g_renderer.worldSeaHorizonIndexCount=0;
    g_renderer.worldSeaHorizonRadius=g_renderer.worldSeaHorizonRequestedRadius=0;
}
inline bool ExtendProjection(const XMFLOAT3& eye,XMMATRIX& projection)
{
    g_renderer.worldSeaHorizonRequestedRadius=0;
    if(g_game.scene!=SceneKind::WorldMap || !PirateGraphics::showcase.water ||
       !std::isfinite(eye.y))return false;
    const Object* sea=nullptr;
    for(const auto& object:g_waterObjects)if(IsInnerSea(object)){sea=&object;break;}
    if(!sea || sea->scale.x!=1 || sea->scale.y!=1 || sea->scale.z!=1 ||
       sea->rotation.x!=0 || sea->rotation.y!=0 || sea->rotation.z!=0)return false;
    // The existing edge has local Y=-.08, plus its .27 m base drop. The
    // camera-centred radial bend is -(r-70)^2/(2*16000). Its tangent radius
    // satisfies r^2=2*16000*height+70^2; the extra cross-view bend is downward.
    const double height=double(eye.y)-double(sea->position.y)+.08+.27;
    if(!std::isfinite(height))return false;
    const double tangent=std::sqrt(32000.0*(std::max(height,0.0)+32.0)+70.0*70.0);
    const double cover=tangent*1.20+256.0; // Wave-height and polygon/tangent safety margin.
    // A 760 m main-camera far plane can cut the existing 2.8 km sea even
    // before an extra annulus is needed. Cover the authored disc at ordinary
    // height too, then grow only the outer mesh when the horizon requires it.
    // Island streaming and the original inner mesh density are independent.
    const double radius=cover<=kWorldSeaMeshHalfSize ? double(kWorldSeaMeshHalfSize) :
        std::ceil(cover/1024.0)*1024.0;
    const double drop=std::pow(std::max(radius-70.0,0.0),2.0)/32000.0+
        radius*radius/14000.0;
    XMFLOAT4X4 p{};XMStoreFloat4x4(&p,projection);
    if(!std::isfinite(p._33)||!std::isfinite(p._43)||p._33<=1||p._43>=0||
       !std::isfinite(p._22)||std::abs(p._22)<.0001f)return false;
    // Cover even the lower cross-view cap; the original shared projection is
    // used by culling, reflections, depth reconstruction and cloud composition.
    // The main-camera up correction preserves its view Z, but can change the
    // reflected view Z. Enclose its full displacement for both camera passes.
    const double screenEnvelope=1.0+.072/std::abs(double(p._22));
    const double requiredFar=std::ceil((std::hypot(radius,std::abs(height)+drop+32.0)*
        screenEnvelope+512.0)/1024.0)*1024.0;
    if(!std::isfinite(requiredFar)||requiredFar>double(std::numeric_limits<float>::max())*.25)
        throw std::runtime_error("World sea horizon projection is out of range.");
    const float nearClip=-p._43/p._33,oldFar=-p._43/(p._33-1.0f);
    // Zero still means no additional draw: a cached high-altitude annulus
    // must not be submitted after the camera returns to the original disc.
    g_renderer.worldSeaHorizonRequestedRadius=radius>kWorldSeaMeshHalfSize ?
        static_cast<float>(radius) : 0.0f;
    if(requiredFar<=oldFar)return false;
    const float farClip=static_cast<float>(requiredFar);
    // Keep FOV/aspect/near unchanged. CSM keeps its existing 96 m cap.
    p._33=farClip/(farClip-nearClip);p._43=-nearClip*p._33;
    projection=XMLoadFloat4x4(&p);
    return true;
}
inline bool Visible(const Object& water,const RenderFrustum& frustum)
{
    // The inner disc's bounds cannot reject its additional visible horizon.
    // HS frustum tests still reject individual patches in both meshes.
    return (g_renderer.worldSeaHorizonRequestedRadius>0 && IsInnerSea(water)) ||
        IsObjectVisibleInFrustum(water,frustum,8.0f);
}
inline void EnsureResources()
{
    const float radius=g_renderer.worldSeaHorizonRequestedRadius;
    constexpr size_t cells=kWorldSeaMeshCells,perimeter=4*cells;
    if(radius<=kWorldSeaMeshHalfSize) {
        g_renderer.worldSeaHorizonIndexCount=0;
        return;
    }
    if(g_renderer.worldSeaHorizonVertices && g_renderer.worldSeaHorizonIndices &&
       g_renderer.worldSeaHorizonRadius>=radius) {
        // Rings are uniformly spaced over the *allocated* extent and indexed
        // inside out. Include the first ring reaching this frame's horizon.
        const double allocatedSpan=double(g_renderer.worldSeaHorizonRadius)-kWorldSeaMeshHalfSize;
        const double allocatedRings=std::ceil(allocatedSpan/128.0);
        const double requestedSpan=double(radius)-kWorldSeaMeshHalfSize;
        const auto drawRings=static_cast<size_t>(std::ceil(allocatedRings*requestedSpan/allocatedSpan));
        g_renderer.worldSeaHorizonIndexCount=static_cast<UINT>(drawRings*perimeter*6);
        return;
    }
    const double ringsNeeded=std::ceil((double(radius)-kWorldSeaMeshHalfSize)/128.0);
    const double verticesNeeded=(ringsNeeded+1)*perimeter;
    const double indicesNeeded=ringsNeeded*perimeter*6;
    if(ringsNeeded<1 || verticesNeeded>double(UINT_MAX)/sizeof(Vertex) ||
       indicesNeeded>double(UINT_MAX)/sizeof(uint32_t))
        throw std::runtime_error("World sea horizon buffer size is out of range.");
    const size_t rings=static_cast<size_t>(ringsNeeded);
    // Only the inner disc's outer ring is shared with the horizon extension.
    // Emit its vertices with the same function and winding as the formal mesh.
    std::vector<Vertex> boundary; boundary.reserve(perimeter);
    const auto append = [&](int x, int z) {
        boundary.push_back(PirateRender::WorldSeaGridVertex<kWorldSeaMeshCells>(kWorldSeaMeshHalfSize, x, z));
    };
    for (int x=0; x<=kWorldSeaMeshCells; ++x) append(x,0);
    for (int z=1; z<=kWorldSeaMeshCells; ++z) append(kWorldSeaMeshCells,z);
    for (int x=kWorldSeaMeshCells-1; x>=0; --x) append(x,kWorldSeaMeshCells);
    for (int z=kWorldSeaMeshCells-1; z>0; --z) append(0,z);
    if(boundary.size()!=perimeter)throw std::logic_error("World sea horizon perimeter mismatch.");
    std::vector<Vertex> vertices;vertices.reserve((rings+1)*perimeter);
    std::vector<uint32_t> indices;indices.reserve(rings*perimeter*6);
    for(size_t ring=0;ring<=rings;++ring){
        const float scale=ring==0?1.0f:
            (kWorldSeaMeshHalfSize+(radius-kWorldSeaMeshHalfSize)*float(ring)/float(rings))/kWorldSeaMeshHalfSize;
        for(const auto& original:boundary){
            Vertex vertex=original;
            if(ring!=0){vertex.position.x*=scale;vertex.position.z*=scale;}
            vertices.push_back(vertex);
        }
    }
    for(size_t ring=0;ring<rings;++ring)for(size_t edge=0;edge<perimeter;++edge){
        const size_t next=(edge+1)%perimeter;
        const uint32_t a=static_cast<uint32_t>(ring*perimeter+edge);
        const uint32_t b=static_cast<uint32_t>((ring+1)*perimeter+edge);
        const uint32_t c=static_cast<uint32_t>((ring+1)*perimeter+next);
        const uint32_t d=static_cast<uint32_t>(ring*perimeter+next);
        indices.insert(indices.end(),{a,b,c,a,c,d});
    }
    D3D11_BUFFER_DESC desc{};desc.Usage=D3D11_USAGE_IMMUTABLE;
    desc.BindFlags=D3D11_BIND_VERTEX_BUFFER;desc.ByteWidth=static_cast<UINT>(vertices.size()*sizeof(Vertex));
    D3D11_SUBRESOURCE_DATA data{};data.pSysMem=vertices.data();
    ComPtr<ID3D11Buffer> vb,ib;
    ThrowIfFailed(g_renderer.device->CreateBuffer(&desc,&data,&vb),"World sea horizon vertex allocation failed.");
    desc.BindFlags=D3D11_BIND_INDEX_BUFFER;desc.ByteWidth=static_cast<UINT>(indices.size()*sizeof(uint32_t));
    data.pSysMem=indices.data();
    ThrowIfFailed(g_renderer.device->CreateBuffer(&desc,&data,&ib),"World sea horizon index allocation failed.");
    // Publish the complete pair together. Cache only grows, in 1024 m bands;
    // an unchanged or falling camera never reallocates the mesh each frame.
    g_renderer.worldSeaHorizonVertices=std::move(vb);g_renderer.worldSeaHorizonIndices=std::move(ib);
    g_renderer.worldSeaHorizonIndexCount=static_cast<UINT>(indices.size());
    g_renderer.worldSeaHorizonRadius=radius;
    std::ostringstream message;message<<"radius="<<radius<<" rings="<<rings
        <<" perimeter="<<perimeter<<" indices="<<indices.size()<<" inner_radius="<<kWorldSeaMeshHalfSize;
    WriteRuntimeDiagnostic("world_sea_horizon_resources",message.str());
}
} // namespace WorldSeaHorizon

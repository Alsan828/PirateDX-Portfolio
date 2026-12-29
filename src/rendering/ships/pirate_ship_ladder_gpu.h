#pragma once

ComPtr<ID3DBlob> CompileShader(const char*,const char*,const char*);
bool BeginOceanGpuPass(OceanGpuPass);
void EndOceanGpuPass(OceanGpuPass,bool);
namespace ShipLadderGpu
{
inline const bool requested=TownEnvironmentFlag(L"PIRATEDX_SHIP_LADDER_GPU",false);
inline const bool validate=TownEnvironmentFlag(L"PIRATEDX_SHIP_LADDER_GPU_VALIDATE",false);
inline ComPtr<ID3D11ComputeShader> shader;
inline ComPtr<ID3D11Buffer> constants;
inline double totalCpuMs=0,poseCpuMs=0,dispatchCpuMs=0;
inline uint64_t verticesUpdated=0,dispatches=0,validatedVertices=0,validationFailures=0,updates=0;
inline float maxPositionError=0,maxBasisError=0,maxWetError=0;
inline const char* source=R"LADDERCS(
ByteAddressBuffer inputData : register(t0);
RWByteAddressBuffer positions : register(u0);
RWByteAddressBuffer bases : register(u1);
cbuffer Pose : register(b0) {
 float4 parameters;
 float4 frames[1648];
 float4 moisture[26];
};
struct Frame { float3 center,right,up,forward; };
Frame fetch(uint index) {
 Frame f; f.center=frames[index*4].xyz; f.right=frames[index*4+1].xyz;
 f.up=frames[index*4+2].xyz; f.forward=frames[index*4+3].xyz; return f;
}
float3 mix3(float3 a,float3 b,float t) {return a*(1-t)+b*t;}
Frame mixFrame(Frame a,Frame b,float t) {
 Frame f; f.center=mix3(a.center,b.center,t);f.right=mix3(a.right,b.right,t);
 f.up=mix3(a.up,b.up,t);f.forward=mix3(a.forward,b.forward,t);return f;
}
float3 rotate(Frame f,float3 v) {return (f.right*v.x+f.up*v.y)+f.forward*v.z;}
[numthreads(64,1,1)]
void CSLadder(uint3 tid:SV_DispatchThreadID) {
 uint bytes;inputData.GetDimensions(bytes);uint i=tid.x;if(i>=bytes/112)return;
 uint p=i*112,b=p+44;float3 offset=asfloat(inputData.Load3(b));
 float3 n=asfloat(inputData.Load3(b+12));float4 t=asfloat(inputData.Load4(b+24));
 float fraction=asfloat(inputData.Load(b+40));uint sample=inputData.Load(b+44);
 int node=asint(inputData.Load(b+48));uint side=asint(inputData.Load(b+52))<0?0:1;
 uint wetNode=inputData.Load(b+56);float wetFraction=asfloat(inputData.Load(b+60));
 float across=asfloat(inputData.Load(b+64));Frame f;float3 dy;
 if(node>=0){f=fetch(side*206+node);dy=f.up;}
 else {
  Frame a=fetch(side*206+13+sample),c=fetch(side*206+14+sample);
  f=mixFrame(a,c,fraction);
  dy=((c.center+rotate(c,offset))-(a.center+rotate(a,offset)))*parameters.x;
 }
 float3 position=f.center+rotate(f,offset);
 float3 normal=normalize((cross(dy,f.forward)*n.x+cross(f.forward,f.right)*n.y)+cross(f.right,dy)*n.z);
 float3 tangent=(f.right*t.x+dy*t.y)+f.forward*t.z;
 tangent=normalize(tangent-normal*dot(normal,tangent));
 float2 wa=moisture[side*13+wetNode].xy,wb=moisture[side*13+wetNode+1].xy;
 float2 w=wa+(wb-wa)*wetFraction;float wet=saturate(w.x+(w.y-w.x)*across);
 uint v=i*44;positions.Store3(v,asuint(position));
 positions.Store4(v+12,inputData.Load4(p+12));positions.Store2(v+28,inputData.Load2(p+28));
 positions.Store(v+36,inputData.Load(p+36));positions.Store(v+40,asuint(wet));
 bases.Store3(i*28,asuint(normal));bases.Store4(i*28+12,asuint(float4(tangent,t.w)));
}
)LADDERCS";

struct PoseConstants { XMFLOAT4 parameters;std::array<XMFLOAT4,1648> frames;std::array<XMFLOAT4,26> moisture; };
static_assert(sizeof(Vertex)==44&&sizeof(ShipLadderBinding)==68&&sizeof(AuthoredNormalTangent)==28,"Ladder raw layout");
static_assert(offsetof(ShipLadderBinding,basis)==12&&offsetof(ShipLadderBinding,fraction)==40&&offsetof(ShipLadderBinding,ropeAcross)==64,"Ladder binding offsets");
inline void Prepare(ShipSoftLadderMesh& ladder)
{
 if(!requested)return;
 if(!shader){auto code=CompileShader(source,"CSLadder","cs_5_0");
  ThrowIfFailed(g_renderer.device->CreateComputeShader(code->GetBufferPointer(),code->GetBufferSize(),nullptr,&shader),"Ladder CS creation failed");
  D3D11_BUFFER_DESC d{};d.ByteWidth=sizeof(PoseConstants);d.Usage=D3D11_USAGE_DEFAULT;d.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
  ThrowIfFailed(g_renderer.device->CreateBuffer(&d,nullptr,&constants),"Ladder pose CB failed");}
 std::vector<unsigned char> input(ladder.bindings.size()*112);
 for(size_t i=0;i<ladder.bindings.size();++i){std::memcpy(input.data()+i*112,&ladder.restVertices[i],44);std::memcpy(input.data()+i*112+44,&ladder.bindings[i],68);}
 D3D11_BUFFER_DESC d{};d.ByteWidth=static_cast<UINT>(input.size());d.Usage=D3D11_USAGE_IMMUTABLE;d.BindFlags=D3D11_BIND_SHADER_RESOURCE;d.MiscFlags=D3D11_RESOURCE_MISC_BUFFER_ALLOW_RAW_VIEWS;
 D3D11_SUBRESOURCE_DATA initial{};initial.pSysMem=input.data();ComPtr<ID3D11Buffer> buffer;
 ThrowIfFailed(g_renderer.device->CreateBuffer(&d,&initial,&buffer),"Ladder input failed");
 D3D11_SHADER_RESOURCE_VIEW_DESC srv{};srv.Format=DXGI_FORMAT_R32_TYPELESS;srv.ViewDimension=D3D11_SRV_DIMENSION_BUFFEREX;srv.BufferEx.NumElements=d.ByteWidth/4;srv.BufferEx.Flags=D3D11_BUFFEREX_SRV_FLAG_RAW;
 ThrowIfFailed(g_renderer.device->CreateShaderResourceView(buffer.Get(),&srv,&ladder.gpuInput),"Ladder input SRV failed");
 const auto output=[&](const void* data,UINT bytes,ComPtr<ID3D11Buffer>& result,ComPtr<ID3D11UnorderedAccessView>& uav){
  D3D11_BUFFER_DESC desc{};desc.ByteWidth=bytes;desc.Usage=D3D11_USAGE_DEFAULT;desc.BindFlags=D3D11_BIND_VERTEX_BUFFER|D3D11_BIND_UNORDERED_ACCESS;desc.MiscFlags=D3D11_RESOURCE_MISC_BUFFER_ALLOW_RAW_VIEWS;
  D3D11_SUBRESOURCE_DATA init{};init.pSysMem=data;ThrowIfFailed(g_renderer.device->CreateBuffer(&desc,&init,result.ReleaseAndGetAddressOf()),"Ladder output failed");
  D3D11_UNORDERED_ACCESS_VIEW_DESC view{};view.Format=DXGI_FORMAT_R32_TYPELESS;view.ViewDimension=D3D11_UAV_DIMENSION_BUFFER;view.Buffer.NumElements=bytes/4;view.Buffer.Flags=D3D11_BUFFER_UAV_FLAG_RAW;
  ThrowIfFailed(g_renderer.device->CreateUnorderedAccessView(result.Get(),&view,&uav),"Ladder output UAV failed");};
 auto surface=std::make_shared<AuthoredMeshSurface>(*ladder.mesh.authoredSurface);
 output(ladder.restVertices.data(),static_cast<UINT>(ladder.restVertices.size()*44),ladder.mesh.vertexBuffer,ladder.gpuPositions);
 output(ladder.restBasis.data(),static_cast<UINT>(ladder.restBasis.size()*28),surface->normalTangentBuffer,ladder.gpuBasis);
 ladder.mesh.authoredSurface=std::move(surface);
}
inline void Dispatch(const std::array<const ShipLadderPose*,2>& poses)
{
 const auto start=TownPerfClock::now();PoseConstants cb{};
 cb.parameters.x=(kShipLadderSamples-1)/(ShipLadderReferenceY(12)-ShipLadderReferenceY(0));
 for(size_t side=0;side<2;++side){
  const auto pack=[&](const ShipLadderFrame& f,size_t index){
   const XMFLOAT3 v[]={f.center,f.right,f.up,f.forward};for(size_t j=0;j<4;++j)cb.frames[index*4+j]={v[j].x,v[j].y,v[j].z,0};};
  for(size_t i=0;i<13;++i){pack(poses[side]->nodes[i],side*206+i);const auto w=g_shipAsset.ladderWetness[side][i];cb.moisture[side*13+i]={w.x,w.y,0,0};}
  for(size_t i=0;i<193;++i)pack(poses[side]->samples[i],side*206+13+i);
 }
 // Previous frame may still have a ladder VB in IA. Release the read bindings
 // before writing the same buffers; the next draw establishes its own IA state.
 ID3D11Buffer* nullVb[2]{};UINT zeros[2]{};g_renderer.context->IASetVertexBuffers(0,2,nullVb,zeros,zeros);
 g_renderer.context->UpdateSubresource(constants.Get(),0,nullptr,&cb,0,0);
 ID3D11Buffer* cbp=constants.Get();g_renderer.context->CSSetConstantBuffers(0,1,&cbp);g_renderer.context->CSSetShader(shader.Get(),nullptr,0);
 const bool timing=BeginOceanGpuPass(OceanGpuPass::LadderDeform);
 for(auto& ladder:g_shipAsset.ladders){ID3D11ShaderResourceView* input=ladder.gpuInput.Get();ID3D11UnorderedAccessView* outputs[]={ladder.gpuPositions.Get(),ladder.gpuBasis.Get()};
  g_renderer.context->CSSetShaderResources(0,1,&input);g_renderer.context->CSSetUnorderedAccessViews(0,2,outputs,nullptr);
  g_renderer.context->Dispatch(static_cast<UINT>((ladder.bindings.size()+63)/64),1,1);++dispatches;verticesUpdated+=ladder.bindings.size();}
 ID3D11UnorderedAccessView* nullUav[2]{};ID3D11ShaderResourceView* nullSrv=nullptr;ID3D11Buffer* nullCb=nullptr;
 g_renderer.context->CSSetUnorderedAccessViews(0,2,nullUav,nullptr);g_renderer.context->CSSetShaderResources(0,1,&nullSrv);g_renderer.context->CSSetConstantBuffers(0,1,&nullCb);g_renderer.context->CSSetShader(nullptr,nullptr,0);
 if(timing)EndOceanGpuPass(OceanGpuPass::LadderDeform,true);
 dispatchCpuMs=std::chrono::duration<double,std::milli>(TownPerfClock::now()-start).count();
}
template<class T> inline std::vector<T> Readback(ID3D11Buffer* buffer)
{
 D3D11_BUFFER_DESC d{};buffer->GetDesc(&d);d.Usage=D3D11_USAGE_STAGING;d.BindFlags=0;d.MiscFlags=0;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
 ComPtr<ID3D11Buffer> staging;ThrowIfFailed(g_renderer.device->CreateBuffer(&d,nullptr,&staging),"Ladder validation staging failed");
 g_renderer.context->CopyResource(staging.Get(),buffer);D3D11_MAPPED_SUBRESOURCE m{};
 ThrowIfFailed(g_renderer.context->Map(staging.Get(),0,D3D11_MAP_READ,0,&m),"Ladder validation map failed");std::vector<T> result(d.ByteWidth/sizeof(T));std::memcpy(result.data(),m.pData,d.ByteWidth);g_renderer.context->Unmap(staging.Get(),0);return result;
}
inline void Verify(const ShipSoftLadderMesh& ladder,const std::vector<Vertex>& expected,const std::vector<AuthoredNormalTangent>& expectedBasis)
{
 const auto actual=Readback<Vertex>(ladder.mesh.vertexBuffer.Get());const auto basis=Readback<AuthoredNormalTangent>(ladder.mesh.authoredSurface->normalTangentBuffer.Get());
 for(size_t i=0;i<expected.size();++i){
  const auto error=[](const float* a,const float* b,size_t n){float e=0;for(size_t j=0;j<n;++j){if(!std::isfinite(a[j])||!std::isfinite(b[j]))return FLT_MAX;e=std::max(e,std::abs(a[j]-b[j]));}return e;};
  const float pe=error(&actual[i].position.x,&expected[i].position.x,3),be=error(&basis[i].normal.x,&expectedBasis[i].normal.x,7),we=std::abs(actual[i].flags.y-expected[i].flags.y);
  maxPositionError=std::max(maxPositionError,pe);maxBasisError=std::max(maxBasisError,be);maxWetError=std::max(maxWetError,we);
  if(pe>1.e-4f||be>2.e-4f||!std::isfinite(we)||we>1.e-6f||std::memcmp(&actual[i].color,&expected[i].color,28)!=0)++validationFailures;
  ++validatedVertices;
 }
}
}

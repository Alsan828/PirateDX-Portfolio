#pragma once
#include "pirate_town_pixel_cost_contract.h"
#include <sstream>
#include <iomanip>
#include <cwchar>

// Included after the normal material runtime, before compact vertex uploads.
// No alternate shader or global material diagnostic is selected by this probe.
inline std::string TownLightGridSha256(const std::vector<uint8_t>& bytes);
namespace TownPixelCostProbe
{
inline const std::wstring selection=[] {
    wchar_t text[64]{};const auto n=GetEnvironmentVariableW(L"PIRATEDX_TOWN_PIXEL_COST_PROBE",text,64);
    return n>=64 ? std::wstring(L"invalid") : std::wstring(text);
}();
// Explicit "off" is the instrumented A process; an absent variable is normal gameplay.
inline const bool requested=!selection.empty();
inline const unsigned mask=selection==L"main"?1u:selection==L"reflection"?2u:selection==L"both"?3u:0u;
inline std::string RuntimeEvidence(unsigned pass);
inline bool ready=false,failed=false;
inline const char* reason="off";
inline void Fail(const char* cause){if(!failed){reason=cause;failed=true;}ready=false;}
inline uint64_t cloneCreates=0;
inline std::map<uint64_t,D3D11_QUERY_DATA_TIMESTAMP_DISJOINT> resolvedFrameFrequency;
inline void FrameFrequency(uint64_t frame,const D3D11_QUERY_DATA_TIMESTAMP_DISJOINT& frequency)
{
    if(!requested)return;
    resolvedFrameFrequency[frame]=frequency;
    while(resolvedFrameFrequency.size()>256)resolvedFrameFrequency.erase(resolvedFrameFrequency.begin());
}
inline void ValidateProcess()
{
    if(!requested)return;
    if(selection!=L"off" && selection!=L"main" && selection!=L"reflection" && selection!=L"both")
        throw std::runtime_error("Pixel cost probe: expected off|main|reflection|both");
    for(const auto* flag:{L"PIRATEDX_TOWN_TARGET_PIPELINE_STATISTICS",L"PIRATEDX_FRAME_TARGET_HARBOR_ABOARD",
        L"PIRATEDX_FRAME_TARGET_ABOARD_CAMERA",L"PIRATEDX_TOWN_ABOARD_FIXED_ENVIRONMENT",L"PIRATEDX_TOWN_PERF"})
        if(!TownEnvironmentFlag(flag,false))throw std::runtime_error("Pixel cost probe: missing fixed temporary hardware-diagnostic flag");
    for(const auto* flag:{L"PIRATEDX_FRAME_TARGET_CAPTURE",L"PIRATEDX_STARTUP_MENU",L"PIRATEDX_TOWN_PIPELINE_STATISTICS",
        L"PIRATEDX_TOWN_FORMAL_PERFORMANCE_VALIDATE",L"PIRATEDX_TOWN_SHADOW_RECEIVER_VIEW",
        L"PIRATEDX_TOWN_CLOUD_VALIDATE",L"PIRATEDX_TOWN_CLOUD_CLASSIFY",L"PIRATEDX_TOWN_FOG_ABBA",
        L"PIRATEDX_TOWN_WATER_OCCLUSION_QUERY",L"PIRATEDX_TOWN_WATER_PREDICATION",
        L"PIRATEDX_TOWN_REFLECTION_DEFER_CAPTURE",L"PIRATEDX_TOWN_SHADOW_POSITION_CAPTURE"})
        if(TownEnvironmentFlag(flag,false))throw std::runtime_error("Pixel cost probe: conflicting diagnostic or normal/FPS entry");
    for(const auto* flag:{L"PIRATEDX_STARTUP_MENU",L"PIRATEDX_FRAME_TARGET_CAPTURE",L"PIRATEDX_DIRECT_ENTRY_TOWN"})
    {
        wchar_t value[8]{};
        if(GetEnvironmentVariableW(flag,value,8)!=1 || value[0]!=L'0')
            throw std::runtime_error("Pixel probe requires explicit no-menu no-save hardware-only harbor entry");
    }
    if(!g_townMaterialCacheEnabled)throw std::runtime_error("Pixel cost probe requires immutable material cache");
    reason="waiting_for_fixed_aboard_scope";
}
inline std::string Hash(const void* bytes,size_t size)
{
    const auto* begin=static_cast<const uint8_t*>(bytes);
    const auto hash=TownLightGridSha256(std::vector<uint8_t>(begin,begin+size));
    if(hash.size()!=64){Fail("sha256_failed");}
    return hash;
}
inline void Quote(std::ostream& out,const std::string& s)
{
    out<<'"';for(unsigned char c:s){if(c=='"'||c=='\\')out<<'\\'<<char(c);
        else if(c<32)out<<"\\u00"<<"0123456789abcdef"[c>>4]<<"0123456789abcdef"[c&15];else out<<char(c);}out<<'"';
}
struct Resource
{
    ComPtr<ID3D11DeviceChild> pin;
    std::string digest;
};
inline std::map<ID3D11DeviceChild*,Resource> resources;
inline void Upload(ID3D11Buffer* buffer,const void* bytes,size_t size)
{
    if(!requested||!buffer)return;
    D3D11_BUFFER_DESC desc{};buffer->GetDesc(&desc);
    if(desc.Usage!=D3D11_USAGE_IMMUTABLE||desc.ByteWidth!=size){Fail("unproven_upload");return;}
    Resource r;r.pin=buffer;r.digest=Hash(bytes,size)+":"+Hash(&desc,sizeof(desc));resources.emplace(buffer,std::move(r));
}
inline void Texture(ID3D11ShaderResourceView* view,const std::filesystem::path& path,unsigned kind)
{
    if(!requested||!view||resources.count(view))return;
    std::ifstream input(path,std::ios::binary);std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(input)),{});
    if(!input||bytes.empty()){Fail("texture_source_unreadable");return;}
    D3D11_SHADER_RESOURCE_VIEW_DESC desc{};view->GetDesc(&desc);
    Resource r;r.pin=view;r.digest=Hash(bytes.data(),bytes.size())+":"+std::to_string(kind)+":"+Hash(&desc,sizeof(desc));
    resources.emplace(view,std::move(r));
}
struct Material
{
    ComPtr<ID3D11Buffer> baseline,probe;
    TownPixelCostContract::Bytes bytes{},probeBytes{};
    std::string baselineSha,probeSha,canonicalSha;
    std::vector<size_t> differences;
};
inline std::map<ID3D11Buffer*,Material> materials;
inline std::map<ID3D11Buffer*,ID3D11Buffer*> originals;
inline void Remember(ID3D11Buffer* buffer,const AuthoredMaterialConstants& cb)
{
    if(!requested||!buffer||cb.emission.w!=-7.f||materials.count(buffer))return;
    Material m;m.baseline=buffer;std::memcpy(m.bytes.data(),&cb,sizeof(cb));
    if(!TownPixelCostContract::MakeProbe(m.bytes,m.probeBytes,m.differences)){Fail("material_byte_contract_failed");return;}
    m.baselineSha=Hash(m.bytes.data(),m.bytes.size());m.probeSha=Hash(m.probeBytes.data(),m.probeBytes.size());
    auto canonical=m.probeBytes;const float w=-7.f;std::memcpy(canonical.data()+108,&w,4);
    m.canonicalSha=Hash(canonical.data(),canonical.size());
    if(m.canonicalSha!=m.baselineSha){Fail("material_canonical_mismatch");return;}
    materials.emplace(buffer,std::move(m));
}
inline unsigned PsKind(ID3D11PixelShader* ps)
{
    if(!ps)return 0;
    if(ps==g_authoredMaterial.townOpaquePs.Get())return 1;
    if(ps==g_authoredMaterial.townSharedSurfacePs.Get())return 2;
    if(ps==g_authoredMaterial.townReceiverOpaquePs.Get())return 3;
    if(ps==g_authoredMaterial.townReceiverSharedSurfacePs.Get())return 4;
    return 0;
}
inline unsigned VsKind(ID3D11VertexShader* vs)
{
    if(!vs)return 0;
    return vs==g_authoredMaterial.townCompactVs.Get()?2u:vs==g_authoredMaterial.townStaticVs.Get()?1u:0u;
}
inline bool Eligible(const AuthoredMeshSurface& s,ID3D11PixelShader* ps,ID3D11VertexShader* vs,bool shadow)
{
    return ready&&!failed&&!shadow&&g_townMaterialDiagnostic==0&&s.townBuilding&&s.townStaticZeroFlags&&s.physicalLighting&&
        s.baseAlpha==1.f&&s.surface.w==0.f&&!s.thinGlass&&!s.shipBreachCutout&&!s.shipTimberWeathering&&!s.shipRopeWeathering&&
        PsKind(ps)!=0&&VsKind(vs)!=0;
}
inline ID3D11Buffer* Override(ID3D11Buffer* baseline,const AuthoredMeshSurface& s,
    ID3D11PixelShader* ps,ID3D11VertexShader* vs,bool shadow)
{
    if(!requested||!Eligible(s,ps,vs,shadow))return baseline;
    const auto found=materials.find(baseline);
    if(found==materials.end()){Fail("missing_immutable_material_proof");return baseline;}
    // Allocate both A and D during warmup, preserving a bijection of cache identities.
    auto& m=found->second;
    if(!m.probe)
    {
        D3D11_BUFFER_DESC desc{};desc.Usage=D3D11_USAGE_IMMUTABLE;desc.BindFlags=D3D11_BIND_CONSTANT_BUFFER;desc.ByteWidth=sizeof(AuthoredMaterialConstants);
        D3D11_SUBRESOURCE_DATA data{};data.pSysMem=m.probeBytes.data();
        if(FAILED(g_renderer.device->CreateBuffer(&desc,&data,&m.probe))){Fail("probe_cb_creation_failed");return baseline;}
        originals.emplace(m.probe.Get(),baseline);++cloneCreates;
    }
    return (mask&(g_authoredMaterial.reflectionPass?2u:1u))?m.probe.Get():baseline;
}
inline void Reset()
{
    if(!requested)return;
    materials.clear();originals.clear();resources.clear();cloneCreates=0;
}
struct Sample
{
    uint64_t draws=0,indices=0,eligible=0,eligibleIndices=0,covered=0,coveredIndices=0,unknown=0;
    uint64_t direct=0,packet=0,statics=0,compact=0,receiver=0;
    std::array<uint64_t,5> ps{};
    uint64_t creates=0,updates=0,clones=0,materialTransitions=0;
    std::string sequenceSha,sceneSha;
    std::vector<uint8_t> sceneInputs;
    std::map<std::string,uint64_t> unknownReasons;
    std::vector<std::string> unknownExamples;
};
struct DrawKey
{
    const AuthoredMeshSurface* source=nullptr;
    ID3D11Buffer* material=nullptr;
    ID3D11VertexShader* vs=nullptr;ID3D11PixelShader* ps=nullptr;
    std::array<ID3D11Buffer*,4> geometry{}; // vertex, basis, index, compact color
    std::array<ID3D11ShaderResourceView*,3> textures{};
    XMFLOAT4X4 world{};
    UINT count=0;DXGI_FORMAT format=DXGI_FORMAT_UNKNOWN;bool packet=false;
    bool Same(const DrawKey& b)const
    {
        return source==b.source&&material==b.material&&vs==b.vs&&ps==b.ps&&geometry==b.geometry&&textures==b.textures&&
            count==b.count&&format==b.format&&packet==b.packet&&std::memcmp(&world,&b.world,sizeof(world))==0;
    }
};
struct Audit
{
    bool done=false;uint64_t sourceFrame=0;Sample sample;std::vector<DrawKey> sequence;
};
inline std::array<Audit,2> audits;
inline bool auditing=false;inline unsigned currentPass=0;inline size_t cursor=0;
inline bool AuditReady(){return audits[0].done&&audits[1].done;}
inline Sample* collecting=nullptr;
inline const AuthoredMeshSurface* currentSource=nullptr;
inline ConstantBuffer directSceneInput{};
inline bool directSceneInputValid=false;
inline void ObserveSceneInput(const ConstantBuffer& cb,bool townBuilding)
{
    directSceneInputValid=requested&&collecting&&townBuilding;
    if(directSceneInputValid)directSceneInput=cb;
}
inline void Unknown(Sample& s,const char* cause)
{
    ++s.unknown;++s.unknownReasons[cause];
    if(s.unknownExamples.size()<32)
        s.unknownExamples.push_back(std::string(cause)+" | "+(currentSource?currentSource->sourceName:"none")+
            " | draw "+std::to_string(s.draws)+" | pass "+std::to_string(currentPass));
}
inline void DrawLightingEvidence(std::ostream& out,Sample& sample);
inline std::ostringstream sequence;
inline ID3D11Buffer* lastMaterial=nullptr;
inline void AppendBytes(const void* data,size_t size){sequence.write(static_cast<const char*>(data),size);}
inline std::string Identity(ID3D11DeviceChild* resource)
{
    if(!resource)return "null";
    const auto found=resources.find(resource);
    if(found!=resources.end())return found->second.digest;
    if(collecting)Unknown(*collecting,"unregistered_resource");
    return "unregistered";
}
inline void StartSample(Sample& s,unsigned pass,bool fullAudit=false)
{
    if(!requested)return;
    s={};s.creates=g_townPerf.materialCreates;s.updates=g_townPerf.materialUpdates;s.clones=cloneCreates;
    collecting=&s;auditing=fullAudit;currentPass=pass;cursor=0;
    if(fullAudit){sequence.str("");sequence.clear();audits[pass].sequence.clear();}
    else s.sceneInputs.reserve(audits[pass].sequence.size()*sizeof(ConstantBuffer));
    lastMaterial=nullptr;
}
inline void EndSample(Sample& s)
{
    if(!requested)return;
    collecting=nullptr;
    s.creates=g_townPerf.materialCreates-s.creates;s.updates=g_townPerf.materialUpdates-s.updates;s.clones=cloneCreates-s.clones;
    if(auditing)
    {
        const auto bytes=sequence.str();s.sequenceSha=Hash(bytes.data(),bytes.size());
        audits[currentPass].done=true;
    }
    else
    {
        if(cursor!=audits[currentPass].sequence.size())Unknown(s,"draw_count_changed");
        s.sequenceSha=audits[currentPass].sample.sequenceSha;
    }
    if(!s.sceneInputs.empty())s.sceneSha=Hash(s.sceneInputs.data(),s.sceneInputs.size());
    auditing=false;
}
// Full actual binding audit precedes warmup; samples check expected source state.
// No GPU copy/query/wait, no hashing or traversal in ordinary gameplay.
inline void Draw(const AuthoredMeshSurface& source,UINT count,bool packet,const ConstantBuffer& scene,
    ID3D11Buffer* material,ID3D11PixelShader* ps,ID3D11VertexShader* vs,
    const std::array<ID3D11Buffer*,4>& geometry,DXGI_FORMAT format,bool sceneVerified=true)
{
    if(!requested||!collecting||!source.townBuilding)return;
    currentSource=&source;
    auto& s=*collecting;++s.draws;s.indices+=count;
    if(!sceneVerified)Unknown(s,"scene_cpu_payload_not_retained");
    const auto* sceneBytes=reinterpret_cast<const uint8_t*>(&scene);
    s.sceneInputs.insert(s.sceneInputs.end(),sceneBytes,sceneBytes+sizeof(scene));
    const bool eligible=Eligible(source,ps,vs,false);
    if(eligible){++s.eligible;s.eligibleIndices+=count;}
    auto original=originals.find(material);const bool covered=original!=originals.end();
    if(covered){++s.covered;s.coveredIndices+=count;material=original->second;}
    if(material!=lastMaterial)++s.materialTransitions;lastMaterial=material;
    if(packet)++s.packet;else ++s.direct;
    const auto vk=VsKind(vs),pk=PsKind(ps);s.statics+=vk==1;s.compact+=vk==2;s.receiver+=pk>=3;++s.ps[pk];
    DrawKey key;key.source=&source;key.material=material;key.vs=vs;key.ps=ps;key.geometry=geometry;
    for(size_t i=0;i<3;++i)key.textures[i]=ResolveAuthoredTextureDX11(source,static_cast<std::uint32_t>(i));
    XMStoreFloat4x4(&key.world,scene.world);key.count=count;key.format=format;key.packet=packet;
    auto& audit=audits[currentPass];
    if(!auditing)
    {
        if(!audit.done||cursor>=audit.sequence.size()||!key.Same(audit.sequence[cursor]))Unknown(s,"expected_draw_key_changed");
        ++cursor;return; // Measured samples: no driver Get, serialization or hash.
    }
    audit.sequence.push_back(key);
    const auto m=materials.find(material);
    if(m==materials.end()){Unknown(s,"unregistered_material");sequence<<"unknown-material;";}else sequence<<m->second.canonicalSha<<';';
    sequence<<source.sourceName<<';';AppendBytes(&scene.world,sizeof(scene.world));sequence<<count<<';'<<packet<<';'<<vk<<';'<<pk<<';';
    auto* c=g_renderer.context.Get();
    ComPtr<ID3D11VertexShader> actualVs;ComPtr<ID3D11PixelShader> actualPs;
    c->VSGetShader(&actualVs,nullptr,nullptr);c->PSGetShader(&actualPs,nullptr,nullptr);
    if(actualVs.Get()!=vs||actualPs.Get()!=ps)Unknown(s,"actual_shader_mismatch");
    ComPtr<ID3D11InputLayout> layout;c->IAGetInputLayout(&layout);
    if(layout.Get()!=(vk==2?g_authoredMaterial.townCompactLayout.Get():g_authoredMaterial.layout.Get()))Unknown(s,"actual_layout_mismatch");
    ID3D11Buffer* buffers[2]{};UINT strides[2]{},offsets[2]{};
    c->IAGetVertexBuffers(0,2,buffers,strides,offsets);
    for(unsigned i=0;i<2;++i){if(buffers[i]!=geometry[i])Unknown(s,i?"actual_basis_mismatch":"actual_vertices_mismatch");sequence<<Identity(buffers[i])<<':'<<strides[i]<<':'<<offsets[i]<<';';if(buffers[i])buffers[i]->Release();}
    ComPtr<ID3D11Buffer> index;DXGI_FORMAT actualFormat{};UINT offset=0;c->IAGetIndexBuffer(&index,&actualFormat,&offset);
    if(index.Get()!=geometry[2]||actualFormat!=format)Unknown(s,"actual_index_mismatch");
    D3D11_PRIMITIVE_TOPOLOGY topology{};c->IAGetPrimitiveTopology(&topology);
    sequence<<Identity(index.Get())<<':'<<actualFormat<<':'<<offset<<':'<<topology<<';';
    ComPtr<ID3D11Buffer> color;c->VSGetConstantBuffers(13,1,&color);if(color.Get()!=geometry[3])Unknown(s,"actual_compact_color_mismatch");sequence<<Identity(color.Get())<<';';
    ComPtr<ID3D11Buffer> boundMaterial;c->PSGetConstantBuffers(4,1,&boundMaterial);
    if(boundMaterial.Get()!=(covered?materials.at(material).probe.Get():material))Unknown(s,"actual_pixel_material_mismatch");
    ComPtr<ID3D11Buffer> vertexMaterial;c->VSGetConstantBuffers(4,1,&vertexMaterial);
    if(vertexMaterial.Get()!=boundMaterial.Get())Unknown(s,"actual_vertex_material_mismatch");
    ID3D11ShaderResourceView* views[3]{};c->PSGetShaderResources(10,3,views);
    for(unsigned i=0;i<3;++i){if(views[i]!=ResolveAuthoredTextureDX11(source,i))Unknown(s,"actual_texture_mismatch");sequence<<Identity(views[i])<<';';if(views[i])views[i]->Release();}
    ComPtr<ID3D11DepthStencilState> depth;UINT stencil=0;c->OMGetDepthStencilState(&depth,&stencil);
    D3D11_DEPTH_STENCIL_DESC dd{};if(depth)depth->GetDesc(&dd);sequence<<bool(depth)<<':'<<stencil<<';';AppendBytes(&dd,sizeof(dd));
    ComPtr<ID3D11RasterizerState> raster;c->RSGetState(&raster);D3D11_RASTERIZER_DESC rd{};if(raster)raster->GetDesc(&rd);
    sequence<<bool(raster)<<';';AppendBytes(&rd,sizeof(rd));
    ComPtr<ID3D11BlendState> blend;FLOAT factors[4]{};UINT sampleMask=0;c->OMGetBlendState(&blend,factors,&sampleMask);
    D3D11_BLEND_DESC bd{};if(blend)blend->GetDesc(&bd);sequence<<bool(blend)<<':'<<sampleMask<<';';AppendBytes(&bd,sizeof(bd));AppendBytes(factors,sizeof(factors));
    for(unsigned slot=0;slot<4;++slot){ComPtr<ID3D11SamplerState> sampler;c->PSGetSamplers(slot,1,&sampler);
        D3D11_SAMPLER_DESC sd{};if(sampler)sampler->GetDesc(&sd);sequence<<bool(sampler)<<';';AppendBytes(&sd,sizeof(sd));}
    DrawLightingEvidence(sequence,s);
    sequence<<'\n';
}
inline void WriteSample(std::ostream& out,const Sample& s)
{
    out<<"{\"draws\":"<<s.draws<<",\"indices\":"<<s.indices<<",\"triangles\":"<<s.indices/3
       <<",\"eligible\":"<<s.eligible<<",\"eligible_indices\":"<<s.eligibleIndices<<",\"covered\":"<<s.covered
       <<",\"covered_indices\":"<<s.coveredIndices<<",\"coverage\":"<<(s.eligible?double(s.covered)/s.eligible:0)
       <<",\"direct\":"<<s.direct<<",\"packet\":"<<s.packet<<",\"static\":"<<s.statics<<",\"compact\":"<<s.compact
       <<",\"receiver\":"<<s.receiver<<",\"unknown_proofs\":"<<s.unknown<<",\"material_creates\":"<<s.creates
       <<",\"material_updates\":"<<s.updates<<",\"probe_creates\":"<<s.clones<<",\"material_transitions\":"<<s.materialTransitions
       <<",\"expected_draw_sequence_sha256\":";Quote(out,s.sequenceSha);
    out<<",\"scene_input_stride\":"<<sizeof(ConstantBuffer)<<",\"scene_input_bytes\":"<<s.sceneInputs.size()<<",\"scene_input_raw_sha256\":";Quote(out,s.sceneSha);
    out<<",\"scene_input_normalization\":\"none\",\"ps_variants\":[";
    for(size_t i=0;i<s.ps.size();++i){if(i)out<<',';out<<s.ps[i];}
    out<<"],\"unknown_reasons\":{";bool comma=false;
    for(const auto& item:s.unknownReasons){if(comma)out<<',';comma=true;Quote(out,item.first);out<<':'<<item.second;}
    out<<"},\"unknown_examples\":[";for(size_t i=0;i<s.unknownExamples.size();++i){if(i)out<<',';Quote(out,s.unknownExamples[i]);}out<<"]}";
}
inline void WriteMaterials(const std::filesystem::path& dir)
{
    if(!requested)return;
    std::ofstream out(dir/"pixel_cost_materials.json",std::ios::trunc);
    out<<"{\"diagnostic_process\":true,\"fps_acceptance_allowed\":false,\"cb_bytes\":3248,\"changed_field_range\":[108,112],\"mask\":"<<mask
       <<",\"failed\":"<<(failed?"true":"false")<<",\"reason\":";Quote(out,reason);out<<",\"materials\":[";
    bool comma=false;for(const auto& item:materials){const auto& m=item.second;if(!m.probe)continue;if(comma)out<<',';comma=true;
        out<<"{\"baseline_sha256\":";Quote(out,m.baselineSha);out<<",\"probe_sha256\":";Quote(out,m.probeSha);
        out<<",\"canonical_sha256\":";Quote(out,m.canonicalSha);out<<",\"baseline_w\":-7,\"probe_w\":3,\"different_offsets\":[";
        for(size_t i=0;i<m.differences.size();++i){if(i)out<<',';out<<m.differences[i];}out<<"]}";}
    out<<"]}";out.close();if(!out){Fail("material_report_write_failed");}
}
inline void WriteSceneInputs(const std::filesystem::path& path,const Sample& s)
{
    std::ofstream out(path,std::ios::binary|std::ios::trunc);
    out.write(reinterpret_cast<const char*>(s.sceneInputs.data()),static_cast<std::streamsize>(s.sceneInputs.size()));
    out.close();if(!out){Fail("scene_input_evidence_write_failed");}
}
inline void WriteAudit(const std::filesystem::path& dir)
{
    if(!requested)return;
    std::ofstream out(dir/"pixel_cost_state_audit.json",std::ios::trunc);
    out<<"{\"excluded_from_timing\":true,\"complete\":"<<(AuditReady()?"true":"false")<<",\"passes\":[";
    for(unsigned pass=0;pass<2;++pass){if(pass)out<<',';out<<"{\"pass_id\":"<<pass<<",\"render_source_frame\":"<<audits[pass].sourceFrame<<",\"proof\":";WriteSample(out,audits[pass].sample);out<<'}';
        if(audits[pass].done)WriteSceneInputs(dir/("pixel_audit_b0_"+std::to_string(pass)+".bin"),audits[pass].sample);}
    out<<"]}";out.close();if(!out){Fail("state_audit_write_failed");}
}
static_assert(sizeof(AuthoredMaterialConstants)==TownPixelCostContract::kBytes);
static_assert(offsetof(AuthoredMaterialConstants,emission)+offsetof(XMFLOAT4,w)==TownPixelCostContract::kOffset);
}

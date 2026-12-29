#pragma once

// Included after pirate_authored_material.h. Only the worker's owned CPU job
// crosses threads; DX11 objects, registries and scene state stay on the main
// thread. Optional load observations use a bounded, mutex-protected CPU ledger.
// One service serializes all building decodes.
#include <atomic>
#include <condition_variable>
#include <exception>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <thread>
#include "rendering/mesh/pirate_render_authored_scene_source.h"

namespace PirateAuthoredStreaming
{
using Stamp = pirate::town::TextureSourceResolver::Stamp;
inline bool SameStamp(const Stamp& a,const Stamp& b) noexcept
{ return a.exists==b.exists && a.size==b.size && a.time==b.time; }

struct Inputs
{
    std::filesystem::path path,lodDirectory,proxyPath;
    std::string proxyFailure;
    uint64_t signature=0,openingSignature=0;
    Stamp sourceStamp;
    pirate::town::TownBatchParameters batch;
    bool batchEnabled=false,lod=false,hlod=false,farLevel=false,proxy=false;
    bool physicalLighting=true,reuseIndices=false;
    pirate::town::TextureSourceResolver resolver;
    std::set<std::string> knownTextures;
    explicit Inputs(pirate::town::TextureSourceResolver value):resolver(std::move(value)){}
};

struct LevelCpu
{
    pirate::town::Asset asset;
    pirate::town::AuthoredModelProductionCpu77i production;
    std::vector<pirate::town::PreparedTextureImage> textures;
    std::vector<std::array<size_t,3>> materialTextures;
    std::vector<TownModelLod::Part> lodParts;
    std::filesystem::path candidatePath;
    Stamp candidateStamp;
};
struct ProxyCpu
{
    std::vector<ReflectionBudget::ProxyVertex> vertices;
    std::vector<uint32_t> indices;
    XMFLOAT3 center{};
    float radius=0;
};
struct Prepared
{
    LevelCpu nearLevel;
    std::optional<LevelCpu> medium,farLevel;
    std::optional<ProxyCpu> proxy;
    TownHlod::Model::MediumSourceIdentity mediumIdentity;
    TownHlodSourcePolicy::OriginalGroupBounds bounds{};
    float mediumError=0,farError=0;
    std::string mediumFailure,farFailure,proxyFailure;
    bool lodVerified=false;
};
struct Job
{
    Inputs inputs;
    std::atomic<bool> cancelled{false},ready{false};
    std::unique_ptr<Prepared> result;
    std::string failure;
    explicit Job(Inputs value):inputs(std::move(value)){}
};
struct Cancelled {};
inline void CheckCancelled(const Job& job)
{ if(job.cancelled.load(std::memory_order_relaxed))throw Cancelled{}; }

inline std::vector<TownModelLod::Part> ReadLod(const Inputs& input,
    const pirate::town::Asset& asset,bool& verified)
{
    if(!input.lod || input.lodDirectory.empty())return {};
    try
    {
        pirate::town::Reader r(input.lodDirectory/(input.path.stem().wstring()+L".tlod"));
        char magic[8];r.bytes(magic,8);
        if(std::memcmp(magic,"TLODIX01",8) ||
            r.scalar<uint32_t>()!=static_cast<uint32_t>(input.batch.profile) ||
            r.scalar<uint32_t>()!=asset.meshes.size())return {};
        std::vector<TownModelLod::Part> parts(asset.meshes.size());
        for(size_t i=0;i<parts.size();++i)
        {
            const auto& m=asset.meshes[i];auto& p=parts[i];
            if(r.scalar<uint32_t>()!=m.material || r.scalar<uint32_t>()!=m.vertices.size() ||
                r.scalar<uint32_t>()!=m.indices.size())return {};
            if(r.scalar<uint64_t>()!=TownVertexIndexReuse::Fingerprint(m.vertices.data(),m.vertices.size()*sizeof(pirate::town::Vertex)) ||
                r.scalar<uint64_t>()!=TownVertexIndexReuse::Fingerprint(m.indices.data(),m.indices.size()*sizeof(uint32_t)))return {};
            const auto n=r.count(static_cast<uint32_t>(m.indices.size()));p.error=r.scalar<float>();
            if(!n || n%3 || !std::isfinite(p.error) || p.error<0)return {};
            p.indices.resize(n);r.bytes(p.indices.data(),n*sizeof(uint32_t));
            for(auto index:p.indices)if(index>=m.vertices.size())return {};
        }
        r.finish();verified=true;return parts;
    }
    catch(const std::exception&){return {};}
}

inline ProxyCpu ReadProxy(const Inputs& input)
{
    pirate::town::Reader r(input.proxyPath);r.header("RPROXY01");
    const auto checksum=r.scalar<uint32_t>(),sourceSize=r.scalar<uint32_t>();
    pirate::town::Reader original(input.path);
    if(original.sourceBytes().size()!=sourceSize || pirate::town::HlodFnv32(original.sourceBytes())!=checksum)
        throw std::runtime_error("Stale reflection proxy source");
    const auto nv=r.count(1000000),ni=r.count(3000000);const float error=r.scalar<float>();
    if(!nv || !ni || ni%3 || !std::isfinite(error) || error<0)throw std::runtime_error("Invalid proxy");
    ProxyCpu proxy;proxy.vertices.resize(nv);proxy.indices.resize(ni);
    r.bytes(proxy.vertices.data(),proxy.vertices.size()*sizeof(ReflectionBudget::ProxyVertex));
    r.bytes(proxy.indices.data(),proxy.indices.size()*sizeof(uint32_t));r.finish();
    XMFLOAT3 lo=proxy.vertices[0].position,hi=lo;
    for(const auto& v:proxy.vertices)
    {
        for(float x:{v.position.x,v.position.y,v.position.z,v.normal.x,v.normal.y,v.normal.z,v.color.x,v.color.y,v.color.z})
            if(!std::isfinite(x))throw std::runtime_error("Nonfinite proxy vertex");
        lo={std::min(lo.x,v.position.x),std::min(lo.y,v.position.y),std::min(lo.z,v.position.z)};
        hi={std::max(hi.x,v.position.x),std::max(hi.y,v.position.y),std::max(hi.z,v.position.z)};
    }
    for(auto i:proxy.indices)if(i>=nv)throw std::runtime_error("Proxy index out of range");
    proxy.center={(lo.x+hi.x)*.5f,(lo.y+hi.y)*.5f,(lo.z+hi.z)*.5f};
    proxy.radius=std::sqrt((hi.x-lo.x)*(hi.x-lo.x)+(hi.y-lo.y)*(hi.y-lo.y)+(hi.z-lo.z)*(hi.z-lo.z))*.5f;
    return proxy;
}

inline void PrepareTextures(Job& job,LevelCpu& level,std::set<std::string>& preparedKeys)
{
    constexpr auto absent=std::numeric_limits<size_t>::max();
    level.materialTextures.resize(level.asset.materials.size(),{absent,absent,absent});
    std::map<std::string,size_t> local;
    for(size_t material=0;material<level.asset.materials.size();++material)
        for(uint32_t kind=0;kind<3;++kind)
        {
            CheckCancelled(job);
            const auto& filename=level.asset.materials[material].textures[kind];
            if(filename.empty())continue;
            const auto localKey=std::to_string(kind)+":"+filename;
            const auto found=local.find(localKey);
            if(found!=local.end()){level.materialTextures[material][kind]=found->second;continue;}
            pirate::town::PreparedTextureImage texture;
            texture.source=std::filesystem::absolute(level.asset.directory/std::filesystem::u8path(filename)).lexically_normal();
            texture.kind=kind;
            texture.sourceStamp=pirate::town::TextureSourceResolver::stamp(texture.source);
            texture.selected=job.inputs.resolver.resolve(texture.source,kind);
            texture.selectedStamp=pirate::town::TextureSourceResolver::stamp(texture.selected);
            const auto key=pirate::town::PreparedTextureCacheKey(texture.selected,kind,texture.selectedStamp);
            if(TownLoadObservation::enabled.load(std::memory_order_relaxed)){
                TownLoadObservation::Scope observation(preparedKeys.count(key)?"worker_prepared_hit":"worker_prepared_miss",texture.selected,kind);observation.Finish();
            }
            if(!preparedKeys.count(key))
            {
                texture.image=pirate::town::ReadTexturePtex(texture.selected,kind,&texture.identity);
                preparedKeys.insert(key);
            }
            if(!SameStamp(texture.sourceStamp,pirate::town::TextureSourceResolver::stamp(texture.source)) ||
                !SameStamp(texture.selectedStamp,pirate::town::TextureSourceResolver::stamp(texture.selected)))
                throw std::runtime_error("Town texture changed during CPU preparation");
            level.materialTextures[material][kind]=level.textures.size();
            local.emplace(localKey,level.textures.size());level.textures.push_back(std::move(texture));
        }
}

inline std::unique_ptr<Prepared> Prepare(Job& job)
{
    CheckCancelled(job);
    auto result=std::make_unique<Prepared>();auto& input=job.inputs;
    if(!SameStamp(input.sourceStamp,pirate::town::TextureSourceResolver::stamp(input.path)) ||
        PirateRender::AuthoredSceneSourceSignature(input.path)!=input.signature)
        throw std::runtime_error("Goldenwake building/collision revision mismatch: "+input.path.u8string());
    CheckCancelled(job);
    result->nearLevel.asset=pirate::town::LoadAsset(input.path);
    result->nearLevel.production.originalParts=result->nearLevel.asset.meshes.size();
    if(input.proxy)
    {
        if(!input.proxyFailure.empty())result->proxyFailure=input.proxyFailure;
        else try{result->proxy=ReadProxy(input);}catch(const std::exception& e){result->proxyFailure=e.what();}
    }
    CheckCancelled(job);
    if(input.batchEnabled)result->nearLevel.production.batch=pirate::town::BatchStaticTownMeshesOriginalCpu77i(
        result->nearLevel.asset,input.batch,input.openingSignature);
    auto preparedKeys=input.knownTextures;
    PrepareTextures(job,result->nearLevel,preparedKeys);
    result->nearLevel.lodParts=ReadLod(input,result->nearLevel.asset,result->lodVerified);
    if(input.hlod)
    {
        try
        {
            CheckCancelled(job);LevelCpu medium;
            medium.asset=PirateRender::ReadOriginalTownHlodAssetCpu77l(input.path,
                result->mediumError,false,&result->mediumIdentity);
            result->bounds=TownHlodSourcePolicy::BuildOriginalGroupBounds(result->nearLevel.asset);
            medium.production.preparedHlod=true;medium.production.originalParts=medium.asset.meshes.size();
            medium.candidatePath=result->mediumIdentity.candidatePath;
            if(!medium.candidatePath.empty())medium.candidateStamp=pirate::town::TextureSourceResolver::stamp(medium.candidatePath);
            PrepareTextures(job,medium,preparedKeys);result->medium=std::move(medium);
            if(input.farLevel)
            {
                try
                {
                    CheckCancelled(job);LevelCpu farLevel;TownHlod::Model::MediumSourceIdentity identity;
                    farLevel.asset=PirateRender::ReadOriginalTownHlodAssetCpu77l(input.path,result->farError,true,&identity);
                    farLevel.candidatePath=identity.candidatePath;
                    if(!farLevel.candidatePath.empty())farLevel.candidateStamp=pirate::town::TextureSourceResolver::stamp(farLevel.candidatePath);
                    farLevel.production.preparedHlod=true;farLevel.production.originalParts=farLevel.asset.meshes.size();
                    PrepareTextures(job,farLevel,preparedKeys);result->farLevel=std::move(farLevel);
                }
                catch(const std::exception& e){result->farFailure=e.what();}
            }
        }
        catch(const std::exception& e){result->mediumFailure=e.what();}
    }
    CheckCancelled(job);
    if(!SameStamp(input.sourceStamp,pirate::town::TextureSourceResolver::stamp(input.path)))
        throw std::runtime_error("Goldenwake model changed during CPU preparation");
    return result;
}

class CpuService
{
    std::mutex mutex_;
    std::condition_variable wake_;
    std::shared_ptr<Job> queued_,active_;
    bool stopping_=false;
    std::thread worker_;
    void Run() noexcept
    {
        const bool background=SetThreadPriority(GetCurrentThread(),THREAD_MODE_BACKGROUND_BEGIN)!=FALSE;
        if(!background)SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_LOWEST);
        for(;;)
        {
            std::shared_ptr<Job> job;
            {
                std::unique_lock<std::mutex> lock(mutex_);
                wake_.wait(lock,[&]{return stopping_ || bool(queued_);});
                if(stopping_)break;
                job=std::move(queued_);active_=job;
            }
            try{job->result=Prepare(*job);}
            catch(const Cancelled&){}
            catch(const std::exception& e){job->failure=e.what();}
            catch(...){job->failure="Unknown town CPU preparation failure";}
            job->ready.store(true,std::memory_order_release);
            {std::lock_guard<std::mutex> lock(mutex_);active_.reset();}
        }
        if(background)SetThreadPriority(GetCurrentThread(),THREAD_MODE_BACKGROUND_END);
    }
public:
    CpuService():worker_([this]{Run();}){}
    ~CpuService(){Shutdown();}
    bool Submit(const std::shared_ptr<Job>& job)
    {
        {std::lock_guard<std::mutex> lock(mutex_);
            if(stopping_ || queued_)return false;queued_=job;}
        wake_.notify_one();return true;
    }
    void Shutdown() noexcept
    {
        {std::lock_guard<std::mutex> lock(mutex_);stopping_=true;
            if(active_)active_->cancelled.store(true,std::memory_order_relaxed);
            if(queued_)queued_->cancelled.store(true,std::memory_order_relaxed);queued_.reset();}
        wake_.notify_one();if(worker_.joinable())worker_.join();
    }
};
inline std::unique_ptr<CpuService>& ServiceStorage()
{ static std::unique_ptr<CpuService> service; return service; }
inline CpuService& Service()
{ auto& service=ServiceStorage(); if(!service)service=std::make_unique<CpuService>(); return *service; }
inline void DrainForShutdown() noexcept
{ if(ServiceStorage())ServiceStorage()->Shutdown(); }

class Building
{
public:
    enum class Status { Waiting,Progress,Complete,Failed,Cancelled };
private:
    std::shared_ptr<Job> job_;
    std::shared_ptr<pirate::town::TextureLibrary> textureLibrary_;
    ComPtr<ID3D11Device> device_;
    std::unique_ptr<Prepared> prepared_;
    struct LevelGpu
    {
        LevelCpu cpu;
        std::shared_ptr<const PirateRender::AuthoredAssetSourceCpu77b> original;
        std::unique_ptr<PirateRender::AuthoredStaticModelPacketView> packets;
        std::vector<PirateRender::WorldTextureRef> textureRefs;
        std::vector<std::array<PirateRender::WorldTextureRef,3>> materials;
        std::vector<RenderMesh> meshes;
        std::vector<TownHlod::Model::MediumMeshPacketIdentity> mediumPackets;
        AuthoredMeshPartUploadDx11 upload;
        size_t texture=0,part=0;
        const pirate::town::Asset& Asset()const{return original?original->asset:cpu.asset;}
    };
    std::array<std::unique_ptr<LevelGpu>,3> levels_;
    std::shared_ptr<ReflectionBudget::Proxy> proxy_;
    std::shared_ptr<TownHlod::Model> hlod_;
    std::shared_ptr<PirateRender::OriginalTownHlodSourceFamilyCpu77l> hlodSource_;
    int level_=0,proxyStage_=0;
    DWORD ownerThread_=0;
    bool submitted_=false,complete_=false,cancelled_=false,failed_=false;
    std::string error_;

    void InitializeLevel(LevelCpu cpu,int index)
    {
        auto level=std::make_unique<LevelGpu>();level->cpu=std::move(cpu);
        const auto& input=job_->inputs;
        level->original=PirateRender::RetainAuthoredAssetSourceCpu77b(level->cpu.asset,input.path,
            index?PirateRender::AuthoredAssetInputStageCpu77b::OriginalHlodUploadInput:
                PirateRender::AuthoredAssetInputStageCpu77b::OriginalStaticUploadInput,
            input.signature,&level->cpu.production);
        level->packets=std::make_unique<PirateRender::AuthoredStaticModelPacketView>(level->Asset(),level->original);
        level->textureRefs.resize(level->cpu.textures.size());
        level->materials.resize(level->Asset().materials.size());
        level->meshes.reserve(level->Asset().meshes.size());
        auto& upload=level->upload;upload.path=&input.path;upload.asset=&level->Asset();
        upload.packets=level->packets.get();upload.textures=&level->materials;upload.lodParts=&level->cpu.lodParts;
        upload.reflectionProxy=index?nullptr:proxy_;
        upload.physicalLighting=input.physicalLighting;upload.staticTownBuilding=true;
        upload.verifiedHomeportSource=true;upload.reuseAuthoredIndices=input.reuseIndices;
        upload.verifiedTownSourceSignature=input.signature;
        // Used only as the original prepared-HLOD branch marker by the common sink.
        upload.preparedHlod=index?&level->cpu.asset:nullptr;
        levels_[index]=std::move(level);
    }
    void RecordOptionalFailure(const char* kind,const std::string& error)
    {
        OutputDebugStringA(error.c_str());WriteRuntimeDiagnostic(kind,job_->inputs.path.u8string()+": "+error);
    }
    void Finish()
    {
        const auto& input=job_->inputs;
        if(!SameStamp(input.sourceStamp,pirate::town::TextureSourceResolver::stamp(input.path)))
            throw std::runtime_error("Goldenwake model changed before incremental publication");
        for(const auto& level:levels_)if(level && !level->cpu.candidatePath.empty() &&
            !SameStamp(level->cpu.candidateStamp,pirate::town::TextureSourceResolver::stamp(level->cpu.candidatePath)))
            throw std::runtime_error("Goldenwake HLOD changed before incremental publication");
        if(hlod_ && levels_[1])
        {
            hlod_->meshes=std::move(levels_[1]->meshes);
            hlod_->mediumMeshPackets=std::move(levels_[1]->mediumPackets);
            if(hlod_->mediumSource.VerifiedSource(input.signature))
            {
                if(hlod_->mediumMeshPackets.size()!=hlod_->meshes.size())
                    throw std::runtime_error("Incremental HLOD lost verified medium packet order");
                hlod_->verifiedOriginalSourceSignature=input.signature;
            }
            const bool farSucceeded=levels_[2]!=nullptr;
            if(farSucceeded){hlod_->farMeshes=std::move(levels_[2]->meshes);++TownHlod::farLoaded;}
            const auto& asset=levels_[0]->Asset();
            for(size_t i=0;i<asset.meshes.size();++i)
                if(!TownHlodSourcePolicy::KeepIndependent(asset.meshes[i],asset.materials[asset.meshes[i].material]))
                {
                    levels_[0]->meshes[i].townHlod=hlod_;
                    if(hlodSource_)hlodSource_->replaceableOrdinals.push_back(i);
                }
            if(hlodSource_ && levels_[1]->original)
                try
                {
                    hlodSource_->medium=levels_[1]->original;
                    if(farSucceeded)hlodSource_->farInput=levels_[2]->original;
                    hlodSource_->mediumIdentity=hlod_->mediumSource;
                    hlodSource_->bounds={hlod_->center,hlod_->radius};
                    hlodSource_->error=hlod_->error;hlodSource_->farError=hlod_->farError;
                    hlodSource_->farRequested=input.farLevel;hlodSource_->farSinkSucceeded=farSucceeded;
                    hlodSource_->completion=PirateRender::OriginalTownHlodSourceCompletionCpu77l::OriginalDx11Model;
                    hlod_->originalCpuSource77l=PirateRender::FinishOriginalTownHlodSourceCpu77l(std::move(hlodSource_));
                }
                catch(const std::bad_alloc&){hlodSource_.reset();}
            ++TownHlod::loaded;
            WriteRuntimeDiagnostic("town_hlod_loaded",input.path.u8string()+" medium="+
                std::to_string(hlod_->meshes.size())+" far="+std::to_string(hlod_->farMeshes.size()));
        }
        complete_=true;
    }
public:
    Building()=default;
    Building(const Building&)=delete;Building& operator=(const Building&)=delete;
    ~Building(){Cancel();}
    bool Begin(const std::filesystem::path& path,uint64_t verifiedSignature,
        std::shared_ptr<pirate::town::TextureLibrary> sharedTextures,bool physicalLighting=true)
    {
        if(job_ || !g_renderer.device || !sharedTextures || !verifiedSignature ||
            !sharedTextures->belongsToDevice(g_renderer.device.Get()))return false;
        Inputs input(sharedTextures->sourceResolverSnapshot());
        input.path=std::filesystem::absolute(path).lexically_normal();input.signature=verifiedSignature;
        input.sourceStamp=pirate::town::TextureSourceResolver::stamp(input.path);
        input.batch=pirate::town::GetTownBatchParameters();input.batchEnabled=g_townBatchEnabled;
        input.openingSignature=TownStaticOpeningBatchSignature(verifiedSignature);
        input.lod=TownModelLod::requested;input.hlod=TownHlod::requested;input.farLevel=TownHlod::farRequested;
        input.proxy=ReflectionBudget::requested;input.physicalLighting=physicalLighting;
        input.reuseIndices=TownAuthoredIndexReuseEnabledCpu();input.knownTextures=sharedTextures->preparedCacheKeys();
        if(input.lod)
        {
            wchar_t directory[4096]{};const DWORD n=GetEnvironmentVariableW(L"PIRATEDX_TOWN_MODEL_LOD_DIR",directory,4096);
            if(n && n<4096)input.lodDirectory=directory;
        }
        if(input.proxy)
        {
            wchar_t directory[4096]{};const DWORD n=GetEnvironmentVariableW(L"PIRATEDX_REFLECTION_PROXY_DIR",directory,4096);
            if(n>=4096)input.proxyFailure="Reflection proxy directory too long";
            else input.proxyPath=n?std::filesystem::path(directory)/(input.path.stem().wstring()+L".rproxy"):
                std::filesystem::u8path(ResolveCubeRigAssetPath(("assets/models/town_kit/render_optimized/reflection/"+
                    input.path.stem().string()+".rproxy").c_str()));
        }
        ownerThread_=GetCurrentThreadId();device_=g_renderer.device;
        textureLibrary_=std::move(sharedTextures);job_=std::make_shared<Job>(std::move(input));
        submitted_=Service().Submit(job_);return true;
    }
    bool Complete()const noexcept{return complete_;}
    const std::string& Error()const noexcept{return error_;}
    void Cancel()noexcept
    {
        if(complete_)return;
        cancelled_=true;if(job_)job_->cancelled.store(true,std::memory_order_relaxed);
    }
    Status Tick()
    {
        if(cancelled_)return Status::Cancelled;if(failed_)return Status::Failed;if(complete_)return Status::Complete;
        if(!job_)return Status::Waiting;
        try
        {
            if(GetCurrentThreadId()!=ownerThread_)throw std::runtime_error("Town incremental upload left its device owner thread");
            if(g_renderer.device.Get()!=device_.Get())throw std::runtime_error("Town incremental upload device changed");
            if(!submitted_){submitted_=Service().Submit(job_);return Status::Waiting;}
            if(!prepared_)
            {
                if(!job_->ready.load(std::memory_order_acquire))return Status::Waiting;
                if(!job_->failure.empty())throw std::runtime_error(job_->failure);
                if(!job_->result)throw std::runtime_error("Town CPU preparation was cancelled");
                prepared_=std::move(job_->result);
                if(job_->inputs.lod){++TownModelLod::assetsRequested;if(prepared_->lodVerified)++TownModelLod::assetsVerified;}
                if(!prepared_->proxyFailure.empty()){++ReflectionBudget::assetsFailed;OutputDebugStringA(prepared_->proxyFailure.c_str());}
                if(!prepared_->mediumFailure.empty()){++TownHlod::failed;RecordOptionalFailure("town_hlod_fallback",prepared_->mediumFailure);}
                if(!prepared_->farFailure.empty()){++TownHlod::farFailed;RecordOptionalFailure("town_hlod_far_fallback",prepared_->farFailure);}
                return Status::Progress;
            }
            if(prepared_->proxy && proxyStage_<2)
            {
                try
                {
                    auto& cpu=*prepared_->proxy;
                    if(!proxy_){proxy_=std::make_shared<ReflectionBudget::Proxy>();proxy_->center=cpu.center;proxy_->radius=cpu.radius;}
                    D3D11_BUFFER_DESC desc{};desc.Usage=D3D11_USAGE_IMMUTABLE;D3D11_SUBRESOURCE_DATA data{};
                    if(!proxyStage_)
                    {
                        desc.BindFlags=D3D11_BIND_VERTEX_BUFFER;desc.ByteWidth=static_cast<UINT>(cpu.vertices.size()*sizeof(ReflectionBudget::ProxyVertex));
                        data.pSysMem=cpu.vertices.data();ThrowIfFailed(device_->CreateBuffer(&desc,&data,&proxy_->vertices),"Reflection proxy VB");
                    }
                    else
                    {
                        desc.BindFlags=D3D11_BIND_INDEX_BUFFER;desc.ByteWidth=static_cast<UINT>(cpu.indices.size()*sizeof(uint32_t));
                        data.pSysMem=cpu.indices.data();ThrowIfFailed(device_->CreateBuffer(&desc,&data,&proxy_->indices),"Reflection proxy IB");
                        proxy_->indexCount=static_cast<UINT>(cpu.indices.size());++ReflectionBudget::assetsLoaded;
                    }
                    ++proxyStage_;
                }
                catch(const std::exception& e){++ReflectionBudget::assetsFailed;OutputDebugStringA(e.what());proxy_.reset();proxyStage_=2;}
                return Status::Progress;
            }
            if(!levels_[0]){InitializeLevel(std::move(prepared_->nearLevel),0);return Status::Progress;}
            auto& level=*levels_[level_];
            try
            {
                if(level.texture<level.cpu.textures.size())
                {
                    level.textureRefs[level.texture]=textureLibrary_->loadPrepared(level.cpu.textures[level.texture]);
                    ++level.texture;return Status::Progress;
                }
                if(level.part<level.packets->PartCount())
                {
                    if(!level.part)
                        for(size_t m=0;m<level.materials.size();++m)for(size_t k=0;k<3;++k)
                        {
                            const auto index=level.cpu.materialTextures[m][k];
                            if(index!=std::numeric_limits<size_t>::max())level.materials[m][k]=level.textureRefs[index];
                        }
                    TownHlod::Model::MediumMeshPacketIdentity identity;
                    const bool capture=level_==1 && hlod_->mediumSource.VerifiedSource(job_->inputs.signature);
                    level.meshes.push_back(UploadAuthoredMeshPartDx11(level.upload,level.part,capture?&identity:nullptr));
                    if(capture)level.mediumPackets.push_back(std::move(identity));++level.part;return Status::Progress;
                }
            }
            catch(const std::exception& e)
            {
                if(!level_)throw;
                if(level_==1){++TownHlod::failed;RecordOptionalFailure("town_hlod_fallback",e.what());levels_[1].reset();hlod_.reset();}
                else{++TownHlod::farFailed;RecordOptionalFailure("town_hlod_far_fallback",e.what());levels_[2].reset();}
                Finish();return Status::Complete;
            }
            if(level_==0 && prepared_->medium)
            {
                try
                {
                    hlod_=std::make_shared<TownHlod::Model>();hlod_->center=prepared_->bounds.center;hlod_->radius=prepared_->bounds.radius;
                    hlod_->error=prepared_->mediumError;hlod_->farError=prepared_->farError;hlod_->mediumSource=prepared_->mediumIdentity;
                    hlodSource_=PirateRender::BeginOriginalTownHlodSourceCpu77l(levels_[0]->original);
                    InitializeLevel(std::move(*prepared_->medium),1);level_=1;return Status::Progress;
                }
                catch(const std::exception& e)
                {
                    ++TownHlod::failed;RecordOptionalFailure("town_hlod_fallback",e.what());
                    levels_[1].reset();hlod_.reset();hlodSource_.reset();Finish();return Status::Complete;
                }
            }
            if(level_==1 && prepared_->farLevel)
            {
                try{InitializeLevel(std::move(*prepared_->farLevel),2);level_=2;return Status::Progress;}
                catch(const std::exception& e)
                {
                    ++TownHlod::farFailed;RecordOptionalFailure("town_hlod_far_fallback",e.what());
                    levels_[2].reset();Finish();return Status::Complete;
                }
            }
            Finish();return Status::Complete;
        }
        catch(const std::exception& e){error_=e.what();failed_=true;return Status::Failed;}
    }
    std::vector<RenderMesh> TakeCompleted()
    {
        if(!complete_ || !levels_[0])throw std::logic_error("Incremental town model is not complete");
        return std::move(levels_[0]->meshes);
    }
};
} // namespace PirateAuthoredStreaming

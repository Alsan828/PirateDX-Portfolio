#pragma once
// Original HLOD branch and source identity from the DX11 asset reader.
#include "rendering/mesh/pirate_render_authored_asset_source_cpu77b.h"
#include "resources/town/pirate_town_hlod_source.h"
#include "rendering/town/geometry/pirate_town_hlod_source_policy.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <memory>
#include <vector>
#include <new>
#include <cstdint>
#include <utility>
#include <exception>

namespace PirateRender
{
struct OriginalTownHlodPolicyCpu77l { bool requested=false,farRequested=false; };
// Defined at the ORIGINAL process-life flag owners, with no second environment read.
OriginalTownHlodPolicyCpu77l CaptureOriginalTownHlodPolicyCpu77l() noexcept;
std::filesystem::path ResolveOriginalTownHlodAssetPathCpu77l(const char* path);
enum class TownHlodSourceEvidenceKind : unsigned char { None, DirectHlodReader, FrozenVerifiedNearReader };
struct OriginalTownHlodSourceIdentityCpu77l
{
    std::filesystem::path candidatePath;
    uint32_t originalBytes = 0, originalFnv32 = 0;
    uint32_t candidateBytes = 0, candidateFnv32 = 0;
    float maxGeometricError = 0.0f;
    bool verifiedByDx11Reader = false;
    TownHlodSourceEvidenceKind evidenceKind=TownHlodSourceEvidenceKind::None;
    std::filesystem::path frozenSourcePath;
    uint64_t frozenSourceSignature=0;
    bool VerifiedSource(uint64_t expectedNearSignature)const noexcept{
        if(evidenceKind==TownHlodSourceEvidenceKind::DirectHlodReader)
            return verifiedByDx11Reader&&frozenSourcePath.empty()&&!frozenSourceSignature;
        return evidenceKind==TownHlodSourceEvidenceKind::FrozenVerifiedNearReader&&
            !verifiedByDx11Reader&&!frozenSourcePath.empty()&&expectedNearSignature&&
            frozenSourceSignature==expectedNearSignature&&originalBytes&&originalFnv32&&candidateBytes&&candidateFnv32;
    }
};

inline pirate::town::Asset ReadOriginalTownHlodAssetCpu77l(const std::filesystem::path& source,float& error,
    bool distantLevel=false, OriginalTownHlodSourceIdentityCpu77l* sourceIdentity=nullptr,
    const pirate::town::FrozenNearSourceEvidence* frozenSource=nullptr,uint64_t expectedSourceSignature=0)
{
    wchar_t directory[4096]{};const auto n=GetEnvironmentVariableW(distantLevel?L"PIRATEDX_TOWN_HLOD_FAR_DIR":L"PIRATEDX_TOWN_HLOD_DIR",directory,4096);
    if(n>=4096)throw std::runtime_error("Town HLOD directory too long");
    const std::string relative="assets/models/town_kit/render_optimized/"+
        std::string(distantLevel?"hlod_far/":"hlod_medium/")+source.stem().string()+".ptown";
    auto base=n?std::filesystem::path(directory)/source.stem():
        ResolveOriginalTownHlodAssetPathCpu77l(relative.c_str());
    if(!n)base.replace_extension();
    const auto candidatePath = std::filesystem::path(base.wstring()+L".ptown");
    const auto metadataPath = std::filesystem::path(base.wstring()+L".thlod");
    const auto readIdentity = [&]() {
        pirate::town::Reader meta(metadataPath,32);
        meta.header("THLOD001");
        OriginalTownHlodSourceIdentityCpu77l value;
        value.originalFnv32=meta.scalar<uint32_t>();
        value.originalBytes=meta.scalar<uint32_t>();
        value.candidateFnv32=meta.scalar<uint32_t>();
        value.candidateBytes=meta.scalar<uint32_t>();
        value.maxGeometricError=meta.scalar<float>();
        meta.finish();
        value.candidatePath=std::filesystem::absolute(candidatePath).lexically_normal();
        return value;
    };
    OriginalTownHlodSourceIdentityCpu77l before;
    bool capturedBefore=false;
    if (sourceIdentity)
        try { before=readIdentity();capturedBefore=true; }
        catch (const std::exception&) { }
    auto asset = pirate::town::ReadHlodSource(source,candidatePath,
        metadataPath,error,frozenSource,expectedSourceSignature);
    if (sourceIdentity)
    {
        *sourceIdentity = {};
        // ReadHlodSource checked candidate bytes and either direct original
        // bytes or sealed near evidence against THLOD. Keep that distinction.
        // Bracketing metadata must agree; otherwise withhold source identity.
        try
        {
            auto after=readIdentity();
            if (capturedBefore && before.originalBytes == after.originalBytes &&
                before.originalFnv32 == after.originalFnv32 &&
                before.candidateBytes == after.candidateBytes &&
                before.candidateFnv32 == after.candidateFnv32 &&
                before.maxGeometricError == after.maxGeometricError &&
                before.candidatePath == after.candidatePath &&
                after.originalBytes && after.candidateBytes &&
                after.originalFnv32 && after.candidateFnv32 &&
                after.maxGeometricError==error)
            {
                after.verifiedByDx11Reader=frozenSource==nullptr;
                after.evidenceKind=frozenSource?TownHlodSourceEvidenceKind::FrozenVerifiedNearReader:
                    TownHlodSourceEvidenceKind::DirectHlodReader;
                if(frozenSource){after.frozenSourcePath=frozenSource->Path();after.frozenSourceSignature=frozenSource->Signature();}
                *sourceIdentity=std::move(after);
            }
        }
        catch (const std::exception&) { *sourceIdentity = {}; }
    }
    return asset;
}

enum class OriginalTownHlodSourceCompletionCpu77l : unsigned char { CpuOnly, OriginalDx11Model };
struct OriginalTownHlodSourceFamilyCpu77l
{
    std::shared_ptr<const AuthoredAssetSourceCpu77b> nearInput,medium,farInput;
    OriginalTownHlodSourceIdentityCpu77l mediumIdentity;
    TownHlodSourcePolicy::OriginalGroupBounds bounds;
    float error=0,farError=0;
    bool farRequested=false,farSinkSucceeded=false;
    // Exact SAME original !KeepIndependent assignment loop, full post-part ordinals.
    std::vector<std::size_t> replaceableOrdinals;
    OriginalTownHlodSourceCompletionCpu77l completion=OriginalTownHlodSourceCompletionCpu77l::CpuOnly;
    std::shared_ptr<AuthoredAssetRetentionBudgetCpu77b> budget;
    std::uint64_t retainedBytes=0;
    ~OriginalTownHlodSourceFamilyCpu77l(){if(budget)budget->Release(retainedBytes);}
};
inline std::shared_ptr<OriginalTownHlodSourceFamilyCpu77l> BeginOriginalTownHlodSourceCpu77l(
    std::shared_ptr<const AuthoredAssetSourceCpu77b> nearInput) noexcept
{
    if(!nearInput || nearInput->stage!=AuthoredAssetInputStageCpu77b::OriginalStaticUploadInput)return {};
    const auto budget=AuthoredAssetBudgetCpu77b();if(!budget)return {};
    const auto bytes=sizeof(OriginalTownHlodSourceFamilyCpu77l)+64+
        std::uint64_t(nearInput->asset.meshes.size())*sizeof(std::size_t);
    if(!budget->TryAcquire(bytes))return {};
    std::shared_ptr<OriginalTownHlodSourceFamilyCpu77l> source;
    try
    {
        source=std::make_shared<OriginalTownHlodSourceFamilyCpu77l>();
        source->budget=budget;source->retainedBytes=bytes;source->nearInput=std::move(nearInput);
        source->replaceableOrdinals.reserve(source->nearInput->asset.meshes.size());
        const auto actual=std::uint64_t(source->replaceableOrdinals.capacity())*sizeof(std::size_t);
        const auto reserved=bytes-sizeof(OriginalTownHlodSourceFamilyCpu77l)-64;
        if(actual>reserved){if(!budget->TryAcquire(actual-reserved))return {};source->retainedBytes+=actual-reserved;}
        return source;
    }
    catch(const std::bad_alloc&){if(!source)budget->Release(bytes);return {};}
}

inline std::shared_ptr<const OriginalTownHlodSourceFamilyCpu77l> FinishOriginalTownHlodSourceCpu77l(
    std::shared_ptr<OriginalTownHlodSourceFamilyCpu77l> source) noexcept
{
    if(!source || !source->medium || (source->farSinkSucceeded && !source->farInput))return {};
    // Both evidence kinds retain candidate identity. Frozen near evidence also
    // owns its source path; charge both actual path capacities, never Reader bytes.
    const auto pathBytes=(std::uint64_t(source->mediumIdentity.candidatePath.native().capacity()+1)+
        (source->mediumIdentity.frozenSourcePath.empty()?0:std::uint64_t(source->mediumIdentity.frozenSourcePath.native().capacity()+1)))*
        sizeof(std::filesystem::path::value_type);
    if(!source->budget->TryAcquire(pathBytes))return {};
    source->retainedBytes+=pathBytes;
    return source;
}

// Host sink executes at each EXACT original branch point. CPU-only success is
// distinct from default uploaded Model success. No alternate selector or replay.
template<class Asset,class Create,class Read,class SetBounds,class Upload,class Verify,
    class FarRequested,class FarLoaded,class FarFailed,class Assign,class Loaded,class Failed>
inline void ProduceOriginalTownHlodSourceBranchCpu77l(
    bool requested,bool staticTownBuilding,bool hasPrepareMesh,bool hasPreparedHlod,
    const Asset& nearInput,std::size_t partCount,Create create,Read read,SetBounds setBounds,
    Upload upload,Verify verify,FarRequested farRequested,FarLoaded farLoaded,
    FarFailed farFailed,Assign assign,Loaded loaded,Failed failed)
{
    if(requested && staticTownBuilding && !hasPrepareMesh && !hasPreparedHlod)
    {
        try
        {
            auto model=create();
            auto candidate=read(model,false);
            const auto groupBounds=TownHlodSourcePolicy::BuildOriginalGroupBounds(nearInput);
            setBounds(model,groupBounds);
            upload(model,candidate,false);
            verify(model);
            if(farRequested())
            {
                try
                {
                    auto farAsset=read(model,true);
                    upload(model,farAsset,true);
                    farLoaded();
                }
                catch(const std::exception& e){farFailed(e);}
            }
            for(std::size_t i=0;i<partCount;++i)
                if(!TownHlodSourcePolicy::KeepIndependent(nearInput.meshes[i],nearInput.materials[nearInput.meshes[i].material]))
                    assign(i,model);
            loaded(model);
        }
        catch(const std::exception& e){failed(e);}
    }
}

inline std::shared_ptr<const OriginalTownHlodSourceFamilyCpu77l>
ProduceOriginalTownHlodColdSourceCpu77l(const std::filesystem::path& path,
    std::shared_ptr<const AuthoredAssetSourceCpu77b> nearInput)
{
    if(!nearInput)return {};
    const auto policy=CaptureOriginalTownHlodPolicyCpu77l();
    std::shared_ptr<OriginalTownHlodSourceFamilyCpu77l> draft;
    std::shared_ptr<const OriginalTownHlodSourceFamilyCpu77l> result;
    ProduceOriginalTownHlodSourceBranchCpu77l(policy.requested,true,false,false,
        nearInput->asset,nearInput->asset.meshes.size(),
        [&]{draft=BeginOriginalTownHlodSourceCpu77l(nearInput);if(!draft)throw std::bad_alloc();return draft;},
        [&](const auto& model,bool farInput){return ReadOriginalTownHlodAssetCpu77l(path,
            farInput?model->farError:model->error,farInput,farInput?nullptr:&model->mediumIdentity);},
        [](const auto& model,const auto& bounds){model->bounds=bounds;},
        [&](const auto& model,pirate::town::Asset& candidate,bool farInput){
            pirate::town::AuthoredModelProductionCpu77i production;
            production.preparedHlod=true;production.originalParts=candidate.meshes.size();
            auto retained=RetainAuthoredAssetSourceCpu77b(candidate,path,
                AuthoredAssetInputStageCpu77b::OriginalHlodUploadInput,
                nearInput->originalSourceSignature,&production);
            if(!retained)throw std::bad_alloc(); // CPU parent Absent, never an uploaded Model.
            if(farInput)model->farInput=std::move(retained);else model->medium=std::move(retained);
        },
        [](const auto&){},
        [&]{draft->farRequested=policy.farRequested;return policy.farRequested;},
        [&]{draft->farSinkSucceeded=true;},[](const std::exception&){}, // Original farInput fallback keeps successful medium CPU input.
        [](std::size_t part,const auto& model){model->replaceableOrdinals.push_back(part);},
        [&](const auto& model){result=FinishOriginalTownHlodSourceCpu77l(model);},
        [](const std::exception&){}); // Optional complete CPU source remains Absent on failure.
    return result;
}
} // namespace PirateRender

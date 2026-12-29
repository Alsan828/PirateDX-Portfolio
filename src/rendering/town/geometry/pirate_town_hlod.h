#pragma once
#include "pirate_town_hlod_merge.h"
#include "pirate_town_hlod_policy.h"
#include "rendering/town/lighting/pirate_town_hlod_shadow_policy.h"
#include "rendering/town/lighting/pirate_town_shadow_selection_policy_cpu.h"
#include "pirate_town_hlod_selection_cpu.h"
#include "rendering/town/pirate_render_town_selected_family_cpu77c.h"
static_assert(TownHlodShadowPolicy::kOriginalErrorMapSize==kShadowMapSize);
namespace TownHlod
{
struct Counts { uint64_t groups=0,selected=0,farSelected=0,culled=0,originalDraws=0,draws=0,triangles=0,reused=0;double cpuMs=0; };
inline Counts counts;
inline Counts shadowCounts;
inline const bool shadowRequested=TownEnvironmentFlag(L"PIRATEDX_TOWN_SHADOW_HLOD",false);
inline const bool shadowClipRequested=TownEnvironmentFlag(L"PIRATEDX_TOWN_SHADOW_GROUP_CLIP",false);
inline uint64_t shadowDraws=0,shadowTriangles=0,shadowClipCulled=0;
inline bool shadowForceOriginal=false;
inline const bool shadowVerify=TownEnvironmentFlag(L"PIRATEDX_TOWN_SHADOW_GROUP_VERIFY",false);
inline TownHlodShadowPolicy::Matrix4x4 ShadowPolicyMatrix(const XMFLOAT4X4& source)
{
    TownHlodShadowPolicy::Matrix4x4 result{};
    for(unsigned row=0;row<4;++row)
        for(unsigned col=0;col<4;++col)
            result.m[row][col]=source.m[row][col];
    return result;
}
inline bool OutsideShadowXY(const Object& bounds)
{
    XMFLOAT3 center{};float radius=0;XMFLOAT4X4 m;XMStoreFloat4x4(&m,g_renderLightViewProjection);
    if(!ObjectWorldBoundsSphere(bounds,center,radius))return false;
    return TownHlodShadowPolicy::OutsideShadowXY(
        {center.x,center.y,center.z},radius,ShadowPolicyMatrix(m),ShadowCSM::kSize);
}
// Shadow selections may contain copies of original Objects or a medium mesh
// substituted for a whole group. Keep the source order beside the selection:
// a copied Object is not sufficient to recover its original ordinal.
inline constexpr size_t kNoSelectedMediumPart=std::numeric_limits<size_t>::max();
struct SelectedObjectSource
{
    size_t sourceObjectOrdinal=0;
    size_t representativeOrdinal=0;
    int replacementLevel=0; // 0: original, 1: medium, 2: far.
    size_t mediumPartOrdinal=kNoSelectedMediumPart;
};
struct Group { Object representative;std::vector<size_t> members;size_t representativeOrdinal=0; };
using SelectedFamilyCpu77c=PirateRender::OriginalTownSelectedFamilyCpu77c<Object>;
struct MainSelectionOutput77c
{
    std::shared_ptr<const SelectedFamilyCpu77c> selected;
    std::shared_ptr<const CompletedCpuFamily72> completed;
    uint64_t geometryGeneration=0,assetLifecycleEpoch=0;
    uint64_t revision=0,pendingRevision=0,readyRevision=0,failedRevision=0;
    int islandIndex=-1;
    XMFLOAT3 camera{};
    RenderFrustum frustum{};
    float focal=0;
    const std::vector<Object>& Objects() const
    {
        if(completed)return completed->objects;
        if(selected)return selected->objects;
        throw std::logic_error("No owned original main selection output");
    }
};
struct Cache
{
    uint64_t generation=~uint64_t(0);const Object* data=nullptr;size_t size=0;
    std::vector<Group> groups;std::vector<size_t> independent;std::vector<Object> selected;
    std::vector<SelectedObjectSource> directSources,selectedSources;
    std::vector<unsigned char> sourceBytes;std::vector<int> choices;Counts savedCounts;
    std::shared_ptr<SelectedFamilyCpu77c> selectedOwner77c;
    MergeCache merged;
};
inline std::map<int,Cache> caches;
inline std::map<int,Cache> shadowCaches;
inline void BuildSelectedSources(const Cache& cache,std::vector<SelectedObjectSource>& sources)
{
    sources.clear();sources.reserve(cache.selected.size());
    TownHlodSelectionCpu::VisitSelectedSources(cache.independent,cache.groups,cache.choices,
        [&](size_t group,int level){const auto& model=*cache.groups[group].representative.mesh.townHlod;
            return (level==2 ? model.farMeshes : model.meshes).size();},
        [&](const TownHlodSelectionCpu::SelectedSource& source){sources.push_back({source.sourceObjectOrdinal,
            source.representativeOrdinal,source.replacementLevel,source.mediumPartOrdinal});});
    if(sources.size()!=cache.selected.size())throw std::runtime_error("Town HLOD source order differs from selected objects");
}
// shadowSources is an optional borrowed view of the exact returned shadow
// order. It remains valid until the next Select call that changes this island's
// shadow cache. Main-color selections may merge Objects, so this output is
// intentionally available only when shadow=true.
inline const std::vector<Object>& Select(const WorldIslandInstance& instance,const RenderFrustum& frustum,
    bool reflection,bool shadow=false,const std::vector<SelectedObjectSource>** shadowSources=nullptr,
    MainSelectionOutput77c* mainOutput77c=nullptr)
{
    if(mainOutput77c)*mainOutput77c={}; // Direct original/shadow branches stay absent.
    if(shadowSources)
    {
        *shadowSources=nullptr;
        if(!shadow)throw std::invalid_argument("Town HLOD source order requires a shadow selection");
    }
    const auto& objects=instance.objects;
    if(PirateGraphics::showcase.HasObjectFilter()||(!shadow&&(PirateGraphics::showcase.wireframe||
        !PirateGraphics::showcase.cullBackFaces||PirateGraphics::showcase.meshView!=0))||
        TownShadowSelectionPolicyCpu::UsesOriginalObjects(requested,reflection,shadow,
        shadowForceOriginal,shadowRequested,shadowClipRequested,instance.assetsBuilt,
        TownGameplayRenderSession(),g_renderWaterClip.x))
    {
        if(shadowSources)
        {
            auto& direct=shadowCaches[instance.islandIndex].directSources;
            if(direct.size()!=objects.size())
            {
                direct.resize(objects.size());
                for(size_t i=0;i<objects.size();++i)direct[i]={i,i,0,kNoSelectedMediumPart};
            }
            *shadowSources=&direct;
        }
        return objects;
    }
    const auto start = TownPerfClock::now();
    auto& cache = (shadow ? shadowCaches : caches)[instance.islandIndex];
    auto& selectionCounts = shadow ? shadowCounts : TownHlod::counts;
    bool valid=cache.data==objects.data()&&cache.size==objects.size()&&cache.generation==g_goldenwakeRawHeightGeneration;
    const size_t bytes=objects.size()*sizeof(Object);
    // Compare the live object representation against bytes retained from this
    // exact vector, not against a copy-constructed Object. Every transform,
    // resource pointer and render flag change invalidates the selected list.
    valid=valid&&cache.sourceBytes.size()==bytes&&
        (bytes==0||std::memcmp(cache.sourceBytes.data(),objects.data(),bytes)==0);
    if(!valid)
    {
        cache={};cache.data=objects.data();cache.size=objects.size();cache.generation=g_goldenwakeRawHeightGeneration;
        auto grouped=TownHlodSelectionCpu::BuildGroups(objects.size(),[&](size_t i){const auto& object=objects[i];
            return !object.mesh.townHlod||object.collisionOnly||object.windResponsive||object.foliageSurface||object.useWorldOverride;},
            [&](size_t i,size_t representative){return objects[representative].mesh.townHlod==objects[i].mesh.townHlod &&
                TownOrderSameTransform(objects[i],objects[representative]);});
        cache.independent=std::move(grouped.independent);
        for(auto& group:grouped.groups)cache.groups.push_back({objects[group.representativeOrdinal],
            std::move(group.members),group.representativeOrdinal});
        cache.selected.reserve(objects.size());
        cache.sourceBytes.resize(bytes);if(bytes)std::memcpy(cache.sourceBytes.data(),objects.data(),bytes);
    }
    std::vector<int> choices;choices.reserve(cache.groups.size());
    const float focal=static_cast<float>(g_sceneRenderHeight)*.5f/std::tan(XMConvertToRadians(g_game.gameplayCameraFovDegrees)*.5f);
    for(const auto& group:cache.groups)
    {
        const auto& model=*group.representative.mesh.townHlod;
        Object bounds=group.representative;bounds.mesh.localBoundsCenter=model.center;bounds.mesh.localBoundsRadius=model.radius;
        bounds.mesh.localBoundsMinY=model.center.y-model.radius;bounds.mesh.localBoundsMaxY=model.center.y+model.radius;
        if(shadow&&shadowClipRequested&&OutsideShadowXY(bounds)){++shadowClipCulled;choices.push_back(-1);continue;}
        if(!IsObjectVisibleInFrustum(bounds,frustum,shadow?10.f:0.f)){choices.push_back(-1);continue;}
        XMFLOAT3 center{};float radius=0;int level=0;
        if(ObjectWorldBoundsSphere(bounds,center,radius))
        {
            const auto lod=TownHlodPolicy::BuildMainColorLodInputs(
                center,radius,ObjectBoundsScale(bounds),g_renderCameraPosition,focal);
            const float distance=lod.distance;
            const float pixelsPerSourceUnit=lod.pixelsPerSourceUnit;
            if(shadow)
            {
                XMFLOAT4X4 light;XMStoreFloat4x4(&light,g_renderLightViewProjection);
                level=TownHlodShadowPolicy::SelectLevel(
                    distance,model.error,ObjectBoundsScale(bounds),ShadowPolicyMatrix(light),TownHlodShadowPolicy::kOriginalErrorMapSize,shadowRequested);
            }
            else level=TownHlodPolicy::SelectMainColorLevel(
                distance,pixelsPerSourceUnit,model.error,model.farError,!model.farMeshes.empty());
        }
        choices.push_back(level);
    }
    const bool changed=!valid||choices!=cache.choices;
    if (!changed) ++selectionCounts.reused;
    else
    {
        // Reuse the original vector storage only when no real borrower exists.
        if(cache.selectedOwner77c && cache.selectedOwner77c.use_count()==1)
            cache.selected=std::move(cache.selectedOwner77c->objects);
        cache.choices=std::move(choices);cache.selectedOwner77c.reset();cache.selected.clear();cache.selectedSources.clear();cache.savedCounts={};
        TownHlodSelectionCpu::VisitIndependentThenGroups(cache.independent,cache.groups,
        [&](auto i){cache.selected.push_back(objects[i]);},
        [&](size_t g) {
            const auto& group=cache.groups[g];const int level=cache.choices[g];auto& saved=cache.savedCounts;
            ++saved.groups;saved.originalDraws+=group.members.size();
            if(level<0){++saved.culled;return;}
            if(level>0)
            {
                ++saved.selected;if(level==2)++saved.farSelected;
                const auto& model=*group.representative.mesh.townHlod;
                for(const auto& mesh:level==2?model.farMeshes:model.meshes)
                {
                    Object object=group.representative;object.mesh=mesh;cache.selected.push_back(std::move(object));
                    ++saved.draws;saved.triangles+=mesh.indexCount/3;
                }
            }
            else for(auto i:group.members){cache.selected.push_back(objects[i]);++saved.draws;saved.triangles+=objects[i].mesh.indexCount/3;}
        });
        if(!shadow)
            cache.selectedOwner77c=PirateRender::RetainOriginalTownSelectedFamilyCpu77c(
                cache.selected,cache.choices,cache.generation,instance.assetLifecycleEpoch,
                instance.islandIndex,objects.size());
    }
    const auto& saved=cache.savedCounts;
    selectionCounts.groups += saved.groups;
    selectionCounts.selected += saved.selected;
    selectionCounts.farSelected += saved.farSelected;
    selectionCounts.culled += saved.culled;
    selectionCounts.originalDraws += saved.originalDraws;
    selectionCounts.draws += saved.draws;
    selectionCounts.triangles += saved.triangles;
    const auto& selected77c=cache.selectedOwner77c?cache.selectedOwner77c->objects:cache.selected;
    std::shared_ptr<const CompletedCpuFamily72> completed77c;
    // The list changes as whole buildings arrive. Postpone this optional
    // draw-merging job so invalidating a partial list cannot join its future
    // on the render thread. The same selected geometry is drawn meanwhile.
    const auto& result=shadow?cache.selected:
        IsWorldIslandModelStreamingPending(instance.islandIndex)?selected77c:
        MergeSelected(cache.merged,selected77c,changed,mainOutput77c?&completed77c:nullptr);
    if(shadowSources)
    {
        if(cache.selectedSources.size()!=cache.selected.size())BuildSelectedSources(cache,cache.selectedSources);
        *shadowSources=&cache.selectedSources;
    }
    if(mainOutput77c && !shadow && (cache.selectedOwner77c || completed77c))
    {
        mainOutput77c->selected=cache.selectedOwner77c;mainOutput77c->completed=std::move(completed77c);
        mainOutput77c->geometryGeneration=cache.generation;mainOutput77c->assetLifecycleEpoch=instance.assetLifecycleEpoch;
        mainOutput77c->islandIndex=instance.islandIndex;mainOutput77c->camera=g_renderCameraPosition;
        mainOutput77c->frustum=frustum;mainOutput77c->focal=focal;
        mainOutput77c->revision=cache.merged.revision;mainOutput77c->pendingRevision=cache.merged.pendingRevision;
        mainOutput77c->readyRevision=cache.merged.readyRevision;mainOutput77c->failedRevision=cache.merged.failedRevision;
    }
    selectionCounts.cpuMs += std::chrono::duration<double, std::milli>(TownPerfClock::now() - start).count();
    return result;
}
inline void WriteHeader(std::ostream& out)
{
    out<<",hlod_requested,hlod_assets,hlod_failures,hlod_groups,hlod_selected,hlod_frustum_culled,hlod_original_draws,hlod_draws,hlod_triangles,hlod_selection_cpu_ms,hlod_far_requested,hlod_far_assets,hlod_far_failures,hlod_far_selected,hlod_list_reused";
    out<<",hlod_merge_requested,hlod_merge_active,hlod_merge_pending,hlod_merge_inputs,hlod_merge_draws,hlod_merge_triangles,hlod_merge_failures,hlod_merge_build_ms";
    out<<",hlod_merge_compact_draws,hlod_merge_proven_vertices";
}
inline void Write(std::ostream& out)
{
    out<<','<<requested<<','<<loaded<<','<<failed<<','<<counts.groups<<','<<counts.selected<<','<<counts.culled
       <<','<<counts.originalDraws<<','<<counts.draws<<','<<counts.triangles<<','<<counts.cpuMs<<','<<farRequested<<','<<farLoaded<<','<<farFailed<<','<<counts.farSelected<<','<<counts.reused;
    out<<','<<mergeRequested<<','<<mergeActive<<','<<mergePending<<','<<mergeInputDraws<<','<<mergeDraws<<','<<mergeTriangles<<','<<mergeFailures<<','<<mergeBuildMs;
    out<<','<<mergeCompactDraws<<','<<mergeProvenVertices;
}
}

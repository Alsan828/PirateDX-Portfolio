#pragma once

// Reuse a depth prepass's actual passing samples, in current draw order.
// A group that wrote no depth cannot own any later EQUAL+stencil color sample.
// Keep the queries alive until their color consumers' EVENT completes; history
// is diagnostic only and never decides a current-frame draw.
namespace TownDepthColorCull
{
inline const bool requested=TownEnvironmentFlag(L"PIRATEDX_TOWN_DEPTH_COLOR_CULL",false);
inline const bool reflectionRequested=TownEnvironmentFlag(L"PIRATEDX_TOWN_REFLECTION_DEPTH_COLOR_CULL",false);
inline bool Enabled(bool reflection){return reflection?reflectionRequested:requested;}
inline const size_t maxGroupDraws=[] {
    wchar_t value[8]{};
    const DWORD size=GetEnvironmentVariableW(L"PIRATEDX_TOWN_DEPTH_COLOR_GROUP_DRAWS",value,8);
    if(size==2 && value[0]==L'1' && value[1]==L'6')return size_t{16};
    if(size==2 && value[0]==L'3' && value[1]==L'2')return size_t{32};
    if(size==2 && value[0]==L'6' && value[1]==L'4')return size_t{64};
    return size_t{0};
}();
inline constexpr size_t kSlots=8,kMaxGroups=128;
struct Slot
{
    std::vector<ComPtr<ID3D11Predicate>> predicates;
    ComPtr<ID3D11Query> done;
    std::vector<size_t> drawCounts;
    bool pending=false;
    bool reflection=false;
};
inline std::array<Slot,kSlots> slots;
inline ID3D11Device* device=nullptr;
inline uint64_t issuedGroups=0,completedGroups=0,zeroGroups=0,zeroDraws=0,busy=0,errors=0;
inline uint64_t reflectionIssuedGroups=0,reflectionCompletedGroups=0,reflectionZeroGroups=0,reflectionZeroDraws=0;
inline bool failed=false;
inline int Acquire(const std::vector<size_t>& draws, bool reflection=false)
{
    if(!Enabled(reflection)||draws.empty()||draws.size()>kMaxGroups)return -1;
    if(device!=g_renderer.device.Get()){slots={};device=g_renderer.device.Get();failed=false;}
    if(failed)return -1;
    auto* c=g_renderer.context.Get();
    for(size_t i=0;i<slots.size();++i)
    {
        auto& slot=slots[i];
        if(slot.pending)
        {
            BOOL done=FALSE;
            const HRESULT result=c->GetData(slot.done.Get(),&done,sizeof(done),D3D11_ASYNC_GETDATA_DONOTFLUSH);
            if(FAILED(result)){++errors;failed=true;return -1;}
            if(result!=S_OK||!done)continue;
            for(size_t group=0;group<slot.drawCounts.size();++group)
            {
                BOOL visible=TRUE;
                const HRESULT read=c->GetData(slot.predicates[group].Get(),&visible,sizeof(visible),D3D11_ASYNC_GETDATA_DONOTFLUSH);
                if(read==S_OK)
                {
                    ++completedGroups;
                    if(slot.reflection)++reflectionCompletedGroups;
                    if(!visible)
                    {
                        ++zeroGroups;zeroDraws+=slot.drawCounts[group];
                        if(slot.reflection){++reflectionZeroGroups;reflectionZeroDraws+=slot.drawCounts[group];}
                    }
                }
                else if(FAILED(read)){++errors;failed=true;return -1;}
            }
            slot.pending=false;
        }
        const D3D11_QUERY_DESC predicateDesc{D3D11_QUERY_OCCLUSION_PREDICATE,0};
        const D3D11_QUERY_DESC eventDesc{D3D11_QUERY_EVENT,0};
        if(!slot.done&&FAILED(g_renderer.device->CreateQuery(&eventDesc,&slot.done)))
        {++errors;failed=true;return -1;}
        while(slot.predicates.size()<draws.size())
        {
            ComPtr<ID3D11Predicate> predicate;
            if(FAILED(g_renderer.device->CreatePredicate(&predicateDesc,&predicate)))
            {++errors;failed=true;return -1;}
            slot.predicates.push_back(std::move(predicate));
        }
        slot.drawCounts=draws;
        slot.reflection=reflection;
        return static_cast<int>(i);
    }
    ++busy;return -1;
}
inline void Seal(int slot)
{
    if(slot<0)return;
    auto& data=slots[static_cast<size_t>(slot)];
    g_renderer.context->End(data.done.Get());data.pending=true;issuedGroups+=data.drawCounts.size();
    if(data.reflection)reflectionIssuedGroups+=data.drawCounts.size();
}
inline void WriteCsvHeader(std::ostream& out)
{
    out<<",town_depth_color_cull_requested,town_depth_color_cull_groups_total,town_depth_color_cull_completed_total,town_depth_color_cull_zero_groups_total,town_depth_color_cull_zero_color_draws_total,town_depth_color_cull_busy_total,town_depth_color_cull_errors_total,town_depth_color_cull_max_group_draws";
    out<<",town_reflection_depth_color_cull_requested,town_reflection_depth_color_groups_total,town_reflection_depth_color_completed_total,town_reflection_depth_color_zero_groups_total,town_reflection_depth_color_zero_draws_total";
}
inline void WriteCsv(std::ostream& out)
{
    out<<','<<requested<<','<<issuedGroups<<','<<completedGroups<<','<<zeroGroups<<','<<zeroDraws<<','<<busy<<','<<errors<<','<<maxGroupDraws;
    out<<','<<reflectionRequested<<','<<reflectionIssuedGroups<<','<<reflectionCompletedGroups<<','<<reflectionZeroGroups<<','<<reflectionZeroDraws;
}
}

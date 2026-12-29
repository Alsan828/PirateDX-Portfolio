#pragma once
#include "pirate_render_gameplay_hud_hierarchy_cpu.h"
#include "rendering/scene/pirate_render_scene_human_original_cpu.h"
#include <array>
#include <cstring>
#include <iterator>

namespace PirateRender
{
// The literal original DrawHud final block, shared by DX11 and native.
// The native adapter only observes this invocation; it does not advance time,
// enter a scene, run UpdateArrivalTransition or admit any input/transaction.
template<class State,class Draw>
inline void ProduceOriginalArrivalTransitionFade85sCpu(const State& state,Draw& draw)
{
    if (state.arrivalTransitionActive)
    {
        const float alpha = state.arrivalTransitionTimer / std::max(state.arrivalTransitionDuration * 0.5f, 0.001f);
        const float fadeAlpha = alpha < 1.0f ? alpha : std::max(0.0f, 2.0f - alpha);
        const float blendFactor[4]{draw.Clamp01(fadeAlpha), draw.Clamp01(fadeAlpha), draw.Clamp01(fadeAlpha), draw.Clamp01(fadeAlpha)};
        draw.SetConstantFade(blendFactor);
        draw.DrawFadeQuad(0.0f, 0.0f, 1.0f, 1.0f);
        draw.RestoreOpaqueBlend();
    }
}

struct OriginalArrivalFadeSource85sCpu final
{
    OriginalHudHierarchyFrameCpu hierarchy;
    std::uintptr_t actualFrameOwner=0,windowOwner=0,gameOwner=0;
    std::uint32_t threadId=0;
    std::uint64_t serial=0,generation=0,signature=0;
    bool active=false,sceneSwitched=false;
    float timer=0,duration=0;
    bool navalWheelOpen=false,lateNarrative=false,lateShop=false,lateLoot=false,lateSave=false;
    bool drawAdmitted=false;
    unsigned producerInvocations=0,setInvocations=0,quadInvocations=0,restoreInvocations=0;
    std::array<float,4> blendFactor{};
    float originalTop=0;
    DirectX::XMFLOAT4X4 originalWorld{};
    std::shared_ptr<const SceneHumanPartGeometryCpu> geometry;
    bool TailReached() const {
        return hierarchy.PassiveReached()&&!navalWheelOpen&&!lateNarrative&&!lateShop&&!lateLoot&&!lateSave;
    }
};
inline std::uint64_t OriginalArrivalFadeSignature85sCpu(const OriginalArrivalFadeSource85sCpu& s)
{
    const auto hierarchy=OriginalHudHierarchySignatureCpu(s.hierarchy);
    const bool calls=s.TailReached()&&s.active;
    const float top=s.hierarchy.debugHudScrollActive?-s.hierarchy.debugPanelScroll:0.0f;
    const bool visible=calls&&(!s.hierarchy.debugHudScrollActive||(top+1.0f>=0.126f&&top<=0.902f));
    if(!s.actualFrameOwner||!s.windowOwner||!s.gameOwner||!s.threadId||!s.serial||!s.generation||
        !std::isfinite(s.timer)||!std::isfinite(s.duration)||
        s.producerInvocations!=(s.TailReached()?1u:0u)||s.setInvocations!=(calls?1u:0u)||
        s.quadInvocations!=(calls?1u:0u)||s.restoreInvocations!=(calls?1u:0u)||
        s.drawAdmitted!=visible||bool(s.geometry)!=visible||s.originalTop!=(calls?top:0.0f))
        throw std::runtime_error("Arrival85s lost the actual complete late HUD branch/once source.");
    const float alpha=s.timer/std::max(s.duration*0.5f,0.001f);
    const float triangular=alpha<1.0f?alpha:std::max(0.0f,2.0f-alpha);
    const float factor=std::clamp(triangular,0.0f,1.0f);
    for(float value:s.blendFactor)
        if(!std::isfinite(value)||value!=(calls?factor:0.0f))
            throw std::runtime_error("Arrival85s changed the original triangular constant blend.");
    std::uint64_t hash=14695981039346656037ull;
    const auto value=[&](const auto& v){SceneHumanHashBytesCpu(hash,&v,sizeof(v));};
    value(hierarchy);value(s.actualFrameOwner);value(s.windowOwner);value(s.gameOwner);value(s.threadId);
    value(s.serial);value(s.generation);value(s.active);value(s.sceneSwitched);value(s.timer);value(s.duration);
    value(s.navalWheelOpen);value(s.lateNarrative);value(s.lateShop);value(s.lateLoot);value(s.lateSave);
    value(s.drawAdmitted);value(s.producerInvocations);value(s.setInvocations);value(s.quadInvocations);value(s.restoreInvocations);
    for(float v:s.blendFactor)value(v);value(s.originalTop);
    if(visible) {
        const auto& g=*s.geometry;
        const std::array<DirectX::XMFLOAT3,4> positions{{{-.5f,-.5f,0},{.5f,-.5f,0},{.5f,.5f,0},{-.5f,.5f,0}}};
        const std::array<std::uint16_t,6> indices{{0,1,2,0,2,3}};
        if(g.vertices.size()!=4||g.indices.size()!=6||!g.contentHash||
            std::memcmp(g.indices.data(),indices.data(),sizeof(indices)))
            throw std::runtime_error("Arrival85s truncated the original four-vertex/R16 fade mesh.");
        for(std::size_t i=0;i<4;++i) {
            const auto& v=g.vertices[i];
            if(std::memcmp(&v.position,&positions[i],sizeof(v.position))||v.color.x!=0||v.color.y!=0||v.color.z!=0||
                v.color.w!=1||v.uv.x!=0||v.uv.y!=0||v.flags.x!=0||v.flags.y!=0)
                throw std::runtime_error("Arrival85s replaced the original black/alpha-one mesh bytes.");
        }
        DirectX::XMFLOAT4X4 world{};
        DirectX::XMStoreFloat4x4(&world,DirectX::XMMatrixTranspose(OriginalObjectWorldCpu41(
            {0.0f,1.0f-top*2.0f-1.0f,0.0f},{0,0,0},{2,2,1},false,{})));
        if(std::memcmp(&s.originalWorld,&world,sizeof(world)))
            throw std::runtime_error("Arrival85s replaced the original complete ObjectWorld/DebugHud top.");
        value(s.originalWorld);value(g.contentHash);
        SceneHumanHashBytesCpu(hash,g.vertices.data(),g.vertices.size()*sizeof(MeshVertex));
        SceneHumanHashBytesCpu(hash,g.indices.data(),g.indices.size()*sizeof(std::uint16_t));
    } else {
        const DirectX::XMFLOAT4X4 empty{};
        if(std::memcmp(&s.originalWorld,&empty,sizeof(empty)))
            throw std::runtime_error("Hidden arrival85s acquired an invented draw matrix.");
    }
    return hash?hash:1;
}
}

// Game-TU observers; no DX11 device/context, simulation or input authority.
PirateRender::OriginalArrivalFadeSource85sCpu CaptureNativeOriginalArrivalFade85sCpu(
    std::uint32_t width,std::uint32_t height,std::uintptr_t hwnd,std::uintptr_t actualFrameOwner,
    std::uint64_t serial,std::uint64_t generation);
void RequireNativeOriginalArrivalFadeCurrent85sCpu(const PirateRender::OriginalArrivalFadeSource85sCpu& source);

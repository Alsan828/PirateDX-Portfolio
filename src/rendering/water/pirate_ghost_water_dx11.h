#pragma once
#include "pirate_ghost_water_events.h"
#include "pirate_water_style_tuning.h"

namespace WaterStyleFrame
{
using WaterStyleEvents::kGpuPerKind;
using WaterStyleEvents::kInkStampsPerKind;
// Pixel-only b9. Preserve the sea geometry ABI and the caller's binding.
struct Constants
{
    XMFLOAT4 controls{}; // master, wake strength, decay seconds, event count
    XMFLOAT4 wakeColor{}, cannonColor{}, exitColor{}; // w: exit star intensity, spacing, size
    XMFLOAT4 locations[kGpuPerKind*2]{}; // world xz, radius, elapsed seconds
    XMFLOAT4 energies[kGpuPerKind*2]{};  // gain, kind, emergence veil, minimum star pixels
    XMFLOAT4 inkMaterial{}, inkDetail{};
    XMFLOAT4 inkStampControls{}; // x: count
    XMFLOAT4 inkStampLocations[kInkStampsPerKind*2]{}; // world xz, radius, elapsed seconds
    XMFLOAT4 inkStampShapes[kInkStampsPerKind*2]{}; // direction xz, half length, strength
};
static_assert(sizeof(Constants)==16*(55+2*kInkStampsPerKind*2));
inline ComPtr<ID3D11Buffer> constants;
inline void PackInkStamps(Constants& cb,const XMFLOAT3& eye,const WaterStyleTuning::InkWashSettings& wash)
{
    size_t count=0;
    for(size_t kind=0;kind<WaterStyleEvents::inkStamps.size();++kind)
    {
        const float gain=kind?wash.wake*wash.trailInk:wash.dropletInk;
        const float width=kind?wash.trailWidth:wash.dropletSize;
        if(gain<=0)continue;
        struct Candidate {const WaterStyleEvents::InkStamp* stamp=nullptr;float score=0;};
        std::array<Candidate,kInkStampsPerKind> selected{};
        for(const auto& stamp:WaterStyleEvents::inkStamps[kind])
        {
            const float age=g_game.timeSeconds-stamp.born;
            if(stamp.radius<=0 || age<0 || age>=wash.decay)continue;
            const float dx=eye.x-stamp.position.x,dz=eye.z-stamp.position.y;
            Candidate candidate{&stamp,stamp.strength*(1-age/wash.decay)/(16+dx*dx+dz*dz)};
            for(auto& slot:selected)
                if(candidate.score>slot.score)std::swap(candidate,slot);
        }
        for(const auto& candidate:selected)
        {
            if(!candidate.stamp)break;
            const auto& stamp=*candidate.stamp;
            cb.inkStampLocations[count]={stamp.position.x,stamp.position.y,stamp.radius*width,g_game.timeSeconds-stamp.born};
            cb.inkStampShapes[count]={stamp.direction.x,stamp.direction.y,stamp.halfLength,stamp.strength*gain};
            ++count;
        }
    }
    cb.inkStampControls.x=static_cast<float>(count);
}
inline Constants Build(const XMFLOAT3& eye)
{
    Constants cb{};
    const bool active=WaterStyleEvents::Synchronize();
    const int look=g_game.debugWaterRenderLook;
    const auto& style=WaterStyleTuning::ForLook(look);
    const bool ink=WaterStyleTuning::IsInkWash(look);
    if(!active && !ink)return cb;
    const auto& wash=style.inkWash;
    const float decay=ink?wash.decay:style.ghostDecay;
    const float spread=ink?wash.spread:style.ghostSpread;
    cb.controls=ink?XMFLOAT4{wash.strength,wash.wake,decay,0}:
        XMFLOAT4{style.ghostIntensity,style.ghostWake,decay,0};
    cb.inkMaterial={wash.paperShare,wash.density,wash.scale,wash.wetEdge};
    cb.inkDetail={wash.dryBrush,wash.fibre,wash.reflection,wash.detail};
    cb.wakeColor={style.ghostWakeColor.x,style.ghostWakeColor.y,style.ghostWakeColor.z,style.ghostStarIntensity};
    cb.cannonColor={style.ghostImpactColor.x,style.ghostImpactColor.y,style.ghostImpactColor.z,style.ghostStarSpacing};
    cb.exitColor={style.ghostExitColor.x,style.ghostExitColor.y,style.ghostExitColor.z,style.ghostStarSize};
    if(!active || (ink && wash.strength<=0))return cb;
    const auto& events=WaterStyleEvents::events;
    size_t count=0;
    for(size_t kind=0;kind<events.size();++kind) {
        struct Candidate {const WaterStyleEvents::Event* event=nullptr;float score=0;};
        std::array<Candidate,kGpuPerKind> selected{};
        const float gain=ink?(kind?wash.exit:wash.impact):(kind?style.ghostExit:style.ghostImpact);
        if(gain<=0)continue;
        for(const auto& event:events[kind]) {
            const float age=g_game.timeSeconds-event.born;
            if(event.radius<=0 || age<0 || age>=decay)continue;
            const float dx=eye.x-event.position.x,dz=eye.z-event.position.y;
            const float radius=event.radius*spread;
            const float score=event.strength*(1-age/decay)*radius*radius/(64+dx*dx+dz*dz);
            Candidate candidate{&event,score};
            for(auto& slot:selected)if(candidate.score>slot.score)std::swap(candidate,slot);
        }
        for(const auto& candidate:selected) {
            if(!candidate.event)break;
            const auto& event=*candidate.event;
            cb.locations[count]={event.position.x,event.position.y,event.radius*spread,
                g_game.timeSeconds-event.born};
            cb.energies[count]={gain*event.strength,static_cast<float>(kind),style.ghostExitVeil,style.ghostStarMinPixels};
            ++count;
        }
    }
    cb.controls.w=static_cast<float>(count);
    if(ink)PackInkStamps(cb,eye,wash);
    return cb;
}
struct Binding
{
    ComPtr<ID3D11Buffer> previous;
    explicit Binding(const XMFLOAT3& eye)
    {
        auto* context=g_renderer.context.Get();
        context->PSGetConstantBuffers(9,1,&previous);
        if(constants) {
            ComPtr<ID3D11Device> device;constants->GetDevice(&device);
            if(device.Get()!=g_renderer.device.Get())constants.Reset();
        }
        if(!constants) {
            D3D11_BUFFER_DESC desc{};desc.ByteWidth=sizeof(Constants);
            desc.Usage=D3D11_USAGE_DEFAULT;desc.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
            const Constants zero{};D3D11_SUBRESOURCE_DATA initial{};initial.pSysMem=&zero;
            ThrowIfFailed(g_renderer.device->CreateBuffer(&desc,&initial,&constants),"Ghost water constants");
        }
        if(WaterStyleEvents::UsesEvents(g_game.debugWaterRenderLook)) {
            const auto cb=Build(eye);
            context->UpdateSubresource(constants.Get(),0,nullptr,&cb,0,0);
        } else WaterStyleEvents::Synchronize();
        // All styles share one PS, whose reflected interface includes b9 even
        // when its uniform style branch skips emission. Always bind valid data.
        ID3D11Buffer* buffer=constants.Get();context->PSSetConstantBuffers(9,1,&buffer);
    }
    ~Binding() {ID3D11Buffer* buffer=previous.Get();g_renderer.context->PSSetConstantBuffers(9,1,&buffer);}
    Binding(const Binding&)=delete;
    Binding& operator=(const Binding&)=delete;
};
}

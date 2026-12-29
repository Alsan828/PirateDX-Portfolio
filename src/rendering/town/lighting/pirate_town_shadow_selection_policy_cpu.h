#pragma once

// Effective source decisions shared by the original town selector and native
// Render. These predicates do not select replacement meshes, classify Object
// XY eligibility, or certify any GPU shadow resource.
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace TownShadowSelectionPolicyCpu
{
inline bool UsesOriginalObjects(bool requested,bool reflection,bool shadow,
    bool forceOriginal,bool shadowRequested,bool shadowClipRequested,
    bool assetsBuilt,bool gameplayRenderSession,float waterClipX) noexcept
{
    return !requested || reflection ||
        (shadow && (forceOriginal || (!shadowRequested && !shadowClipRequested))) ||
        !assetsBuilt || !gameplayRenderSession || waterClipX!=0.f;
}
inline bool XyFrameEnabled(bool requested,bool runtimeOn,bool captureRequested,bool scope) noexcept
{
    return requested && runtimeOn && !captureRequested && scope;
}
struct FrameInputs
{
    bool captured=false;
    bool hlodRequested=false,shadowHlodRequested=false,shadowGroupClipRequested=false;
    bool shadowForceOriginal=false,gameplayRenderSession=false;
    float waterClipX=0;
    bool xyRequested=false,xyRuntimeOn=false,xyCaptureRequested=false,xyScope=false;
    bool positionCaptureRequested=false;
    int activeIslandIndex=-1;
};
inline bool Unobserved(const FrameInputs& source) noexcept
{
    return !source.captured && !source.hlodRequested && !source.shadowHlodRequested &&
        !source.shadowGroupClipRequested && !source.shadowForceOriginal && !source.gameplayRenderSession &&
        source.waterClipX==0 && !source.xyRequested && !source.xyRuntimeOn && !source.xyCaptureRequested &&
        !source.xyScope && !source.positionCaptureRequested && source.activeIslandIndex==-1;
}
inline std::uint64_t Signature(const FrameInputs& source,std::size_t islandCount) noexcept
{
    if(!source.captured || !std::isfinite(source.waterClipX) || source.activeIslandIndex < -1 ||
        (source.activeIslandIndex>=0 && std::size_t(source.activeIslandIndex)>=islandCount))return 0;
    std::uint64_t hash=14695981039346656037ull;
    const auto add=[&](const auto value) {
        const auto* bytes=reinterpret_cast<const unsigned char*>(&value);
        for(std::size_t i=0;i<sizeof(value);++i){hash^=bytes[i];hash*=1099511628211ull;}
    };
    add(source.captured);add(source.hlodRequested);add(source.shadowHlodRequested);
    add(source.shadowGroupClipRequested);add(source.shadowForceOriginal);add(source.gameplayRenderSession);
    add(source.waterClipX);add(source.xyRequested);add(source.xyRuntimeOn);add(source.xyCaptureRequested);
    add(source.xyScope);add(source.positionCaptureRequested);add(source.activeIslandIndex);
    return hash ? hash : 1;
}
} // namespace TownShadowSelectionPolicyCpu

#pragma once
#include <stdexcept>
#include <string>

namespace CloudEdgeDenoiseRecipe {
struct Edit { const char* before; const char* after; };

// Reuse the 3x3 history neighborhood. Sample farther along a supported rim
// only when the neighboring depths belong to a single cloud surface.
inline constexpr Edit edits[] = {
    {R"EDGEOLD(    FilterCurrentTowerOptics(pixel,result);
    if (temporalParams0.y<.5f || result.metadata.w<0) return result;)EDGEOLD",
     R"EDGENEW(    FilterCurrentTowerOptics(pixel,result);
    if(result.metadata.w>1.5f) return result;
    bool filterRim=cloudVolumeReconstructionParams.x>=2.f && cloudVariant.x<-.5f &&
        cloudHighDistanceControls.w>0.f && !LegacyCloudMode() &&
        cloudBrushDomain.w<.5f && cloudDiagnosticParams.x<.5f &&
        max(atmosphereCutMeta.x,atmosphereCutMeta.y)<.5f &&
        max(beamCloudEndIntensity.w,beamCloudPreviousEndIntensity.w)<=0.f;
    if(result.metadata.w<0.f || (temporalParams0.y<.5f && !filterRim)) return result;)EDGENEW"},
    {R"EDGEOLD(    float4 lo=result.optics,hi=result.optics;)EDGEOLD",
     R"EDGENEW(    float4 lo=result.optics,hi=result.optics;
    float4 rimOptics=0.f;
    float2 rimMoments=0.f,rimDirection=0.f;
    float rimNear=1e10f,rimFar=0.f,rimMass=0.f,rimHistory=0.f;
    uint rimSupport=0u;)EDGENEW"},
    {R"EDGEOLD(        if(meta.w<0) continue;)EDGEOLD",
     R"EDGENEW(        if(meta.w<0.f) {filterRim=false;continue;}
        // Reject only this footprint, including light gathered by the
        // current optics filter. Do not dim the first flash or trail its tail.
        if(meta.w>1.5f) {result.metadata.w=2.f;return result;})EDGENEW"},
    {R"EDGEOLD(        lo=min(lo,value);hi=max(hi,value);)EDGEOLD",
     R"EDGENEW(        lo=min(lo,value);hi=max(hi,value);
        if(filterRim) {
            // Empty sky has (S,T)=(0,1). A partially participating cloud
            // or an opaque-depth boundary must use its original resolve.
            if(meta.w!=0.f && min(meta.z,meta.w)<.999f) filterRim=false;
            float weight=(dx==0 ? 1.f : .5f)*(dy==0 ? 1.f : .5f);
            rimOptics+=weight*value;
            rimMoments+=weight*meta.xy;
            if(meta.x>.004f) {
                float cloudDepth=meta.y/meta.x;
                rimNear=min(rimNear,cloudDepth);
                rimFar=max(rimFar,cloudDepth);
                if(dx!=0 || dy!=0) {
                    rimSupport|=1u<<((dy+1)*3+dx+1);
                    rimDirection+=weight*meta.x*float2(dx,dy);
                    rimMass+=weight*meta.x;
                }
            }
        })EDGENEW"},
    {R"EDGEOLD(    if(guideScore<=0 || distance<=0) return result;)EDGEOLD",
     R"EDGENEW(    if(filterRim && rimFar>0.f) {
        // A clear center may be a thin opening. Admit current-frame coverage
        // only if three neighbors see cloud and at least two flank the center.
        bool flanked=((rimSupport&257u)==257u || (rimSupport&130u)==130u ||
                      (rimSupport&68u)==68u || (rimSupport&40u)==40u);
        bool supported=result.metadata.x>0.f || (flanked && countbits(rimSupport)>=3u);
        if(supported) {
            float depthSpread=(rimFar-rimNear)/max(rimNear,64.f);
            float opacitySpread=hi.a-lo.a;
            // The immediate shoulder can also contain alternating missed/hit
            // ray segments. Uniform opaque cores receive zero weight.
            float rim=smoothstep(.10f,.59f,hi.a)*smoothstep(.002f,.055f,opacitySpread);
            float oneSided=length(rimDirection)/max(rimMass,.0001f);
            float layerMatch=1.f-smoothstep(.14f,.43f,depthSpread);
            float weight=.97f*rim*layerMatch*(1.f-.55f*smoothstep(.34f,.80f,oneSided));
            // At overlapping cloud edges the nearest and farthest taps may
            // alternate between two layers. Do not borrow a previous depth or
            // relax disocclusion. Estimate current coverage in scattering space.
            float4 centerError=abs(result.optics-rimOptics*.25f);
            float excess=max(centerError.a,dot(centerError.rgb,float3(.2126f,.7152f,.0722f)));
            float layered=(1.f-layerMatch)*smoothstep(.035f,.19f,excess);
            float neighborhood=smoothstep(.028f,.22f,opacitySpread)*
                (1.f-smoothstep(.46f,.88f,oneSided));
            if(flanked && countbits(rimSupport)>=3u)
                weight=max(weight,.90f*layered*neighborhood);
            // Normalized 3x3 binomial weights sum to four. Share scattering,
            // transmittance and the depth moment with exactly the same weight.
            result.optics=lerp(result.optics,rimOptics*.25f,weight);
            result.metadata.xy=lerp(result.metadata.xy,rimMoments*.25f,weight);
            rimHistory=rim*layerMatch;
            float directionLength=length(rimDirection);
            [branch] if(weight>.01f && directionLength>.003f && countbits(rimSupport)>=3u &&
                all(pixel>=2) && all(pixel<int2(width,height)-2)) {
                // Only extend along the contour. Two valid cloud-bearing taps
                // at matching depths are required before either can contribute.
                float2 tangent=float2(-rimDirection.y,rimDirection.x)/directionLength;
                int2 shift=int2(round(2.f*tangent));
                int3 left=int3(pixel-shift,0),right=int3(pixel+shift,0);
                float4 a=cloudVolumeMetadataTexture.Load(left),b=cloudVolumeMetadataTexture.Load(right);
                if(max(a.w,b.w)<1.5f && min(a.x,b.x)>.004f && min(min(a.z,a.w),min(b.z,b.w))>=.999f) {
                    float2 pairDepth=float2(a.y/a.x,b.y/b.x);
                    float reference=rimMoments.y/max(rimMoments.x,.00001f);
                    float difference=max(abs(pairDepth.x-reference),abs(pairDepth.y-reference));
                    float match=1.f-smoothstep(.07f,.24f,difference/max(reference,64.f));
                    float opacityMatch=1.f-smoothstep(.12f,.39f,abs(a.x-b.x));
                    float2 pairMoment=.5f*(a.xy+b.xy);
                    // Preserve the position of a genuine thin hole or crest:
                    // only continue the opacity range already present nearby.
                    if(match*opacityMatch>.005f && pairMoment.x>=1.f-hi.a-.018f &&
                        pairMoment.x<=1.f-lo.a+.018f) {
                        float4 pair=.5f*(cloudVolumeOpticsTexture.Load(left)+cloudVolumeOpticsTexture.Load(right));
                        float exchange=.52f*weight*match*opacityMatch;
                        result.optics=lerp(result.optics,pair,exchange);
                        result.metadata.xy=lerp(result.metadata.xy,pairMoment,exchange);
                    }
                }
            }
            if(weight>0.f && result.metadata.x>.00001f) result.metadata.zw=float2(1,1);
            if(result.metadata.x>=.001f) {
                distance=result.metadata.y/result.metadata.x;
                guideScore=100.f;
            }
        }
    }
    if(temporalParams0.y<.5f || guideScore<=0 || distance<=0) return result;)EDGENEW"},
    {R"EDGEOLD(    result.optics=lerp(result.optics,oldColor,historyWeight);)EDGEOLD",
     R"EDGENEW(    if(rimHistory>0.f && min(result.metadata.x,oldMeta.x)>.004f) {
        // Reprojection, cut/disocclusion rejection and the current 3x3 color
        // bounds have already been applied. Fast pans and changing boundaries
        // should still respond to this frame immediately.
        float depthError=abs(oldDistance-expectedPreviousDistance)/max(64.f,expectedPreviousDistance);
        float confidence=rimHistory*(1.f-smoothstep(.035f,.105f,depthError))*
            (1.f-smoothstep(.07f,.25f,alphaChange))*
            (1.f-smoothstep(3.f,9.f,length(coordinate-float2(pixel))));
        historyWeight=lerp(historyWeight,max(historyWeight,.92f),confidence);
    }
    // A single grazing ray can miss or saturate on alternating phases.
    // Use the existing neighborhood to distinguish partial coverage from
    // actual disocclusion. Depth rejection and the color clamp run first.
    if(filterRim && rimFar>0.f && countbits(rimSupport)>=2u) {
        float support=saturate(.25f*rimMoments.x);
        float rimRange=smoothstep(.045f,.28f,hi.a-lo.a);
        float depthTrust=1.f-smoothstep(.09f,.29f,(rimFar-rimNear)/max(64.f,rimNear));
        float2 drift=coordinate-float2(pixel)+cloudSubpixelJitter.zw-cloudSubpixelJitter.xy;
        float motionTrust=1.f-smoothstep(1.4f,4.f,length(drift));
        float confidence=rimRange*depthTrust*motionTrust*
            smoothstep(.008f,.075f,support)*(1.f-smoothstep(.79f,.95f,support));
        float residual=abs(oldMeta.x-support);
        float agreement=1.f-smoothstep(.17f,.48f,residual);
        float newWeight=.90f*min(1.f,temporalParams0.z/.86f);
        historyWeight=lerp(historyWeight,max(historyWeight,newWeight),confidence*agreement);
    }
    // Stabilize one-frame opacity outliers at supported, moving
    // silhouettes. Never borrow outside the validated 3x3 depth layer.
    if(filterRim && rimFar>0.f && countbits(rimSupport)>=3u) {
        float mass=rimMoments.x*.25f;
        float range=hi.a-lo.a;
        float continuity=1.f-smoothstep(.055f,.18f,(rimFar-rimNear)/max(64.f,rimNear));
        float motion=length(coordinate-float2(pixel)+cloudSubpixelJitter.zw-cloudSubpixelJitter.xy);
        float reliable=continuity*(1.f-smoothstep(1.6f,4.f,motion))*
            smoothstep(.075f,.36f,range)*(1.f-smoothstep(.15f,.4f,abs(oldMeta.x-mass)));
        float4 meanOptics=rimOptics*.25f;
        float isolated=smoothstep(.045f,.22f,abs(result.optics.a-meanOptics.a));
        result.optics=lerp(result.optics,meanOptics,.56f*isolated*reliable);
        historyWeight=lerp(historyWeight,max(historyWeight,min(.945f,temporalParams0.z*1.1f)),reliable);
    }
    // For a mixed rim, once the original depth, flash and occlusion
    // tests have passed, use a bounded history fraction for the residual.
    if(filterRim && rimFar>0.f && countbits(rimSupport)>=3u && min(oldMeta.x,result.metadata.x)>.012f) {
        float error=abs(oldDistance-expectedPreviousDistance)/max(64.f,expectedPreviousDistance);
        float motion=length(coordinate-float2(pixel)+cloudSubpixelJitter.zw-cloudSubpixelJitter.xy);
        float trust=(1.f-smoothstep(.045f,.115f,error))*(1.f-smoothstep(1.2f,3.f,motion));
        float support=smoothstep(.04f,.22f,hi.a-lo.a)*(1.f-smoothstep(.14f,.42f,alphaChange));
        float limit=.90f*saturate(temporalParams0.z/.86f);
        historyWeight=lerp(historyWeight,max(historyWeight,limit),trust*support);
    }
    result.optics=lerp(result.optics,oldColor,historyWeight);)EDGENEW"},
    {R"EDGEOLD(        if(meta.w<0) return result;)EDGEOLD",
     R"EDGENEW(        if(meta.w<0 || meta.w>1.5f) return result;)EDGENEW"}
};

inline std::string Source(std::string source)
{
    for (const auto& edit : edits) {
        const std::string before(edit.before);
        const auto at=source.find(before);
        if (at==std::string::npos || source.find(before,at+before.size())!=std::string::npos)
            throw std::runtime_error("Cloud edge denoise shader recipe mismatch");
        source.replace(at,before.size(),edit.after);
    }
    return source;
}
}

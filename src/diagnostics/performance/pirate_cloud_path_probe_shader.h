#pragma once
#include <string>
#include <stdexcept>
namespace CloudPathProbe {
inline const char* prefix=R"PROBEPREFIX(
static uint probeReason=0,probeCutBits=0,probePhase=0,probeOther=0;
static uint4 probeView=uint4(0,0,0,0),probeSun=uint4(0,0,0,0);
static float2 probeGuide=float2(0,0);
static float probeNativeBlend=0;
void ProbeDensityCall(){if(probePhase==1)++probeView.x;else if(probePhase==2)++probeSun.x;else if(probePhase!=3)++probeOther;}
void ProbeDensityDetail(){if(probePhase==1)++probeView.y;else if(probePhase==2)++probeSun.y;}
void ProbeDensityBody(float body,float density){
    if(probePhase==1){probeView.z+=(body==0);probeView.w+=(density==0);}
    else if(probePhase==2){probeSun.z+=(body==0);probeSun.w+=(density==0);}
}
)PROBEPREFIX";
inline const char* suffix=R"PROBESUFFIX(
struct CloudProbeOutput {
    float4 color:SV_TARGET0;
    float4 path:SV_TARGET1;
    uint4 counters:SV_TARGET2;
};
CloudProbeOutput EvaluateCloudProbe(VSOut input,uint mode){
    CloudProbeOutput output;float2 unusedGuide;
    output.color=EvaluateAtmosphereColor(input,unusedGuide,mode);
    uint flags=(probeCutBits<<8)|(probeOther>0?1024u:0u)|(LegacyCloudMode()?2048u:0u);
    if(any(probeView>65535u)||any(probeSun>65535u))flags|=4096u;
    output.path=float4(float(probeReason|flags),probeGuide,probeNativeBlend);
    output.counters=uint4(probeView.x|(probeView.y<<16),probeView.z|(probeView.w<<16),
        probeSun.x|(probeSun.y<<16),probeSun.z|(probeSun.w<<16));
    // First six pixels' w channels are declared camera probes, not blend.
    // Footprint=0, explicit LOD=(0,0), no contribution to native counters.
    if(input.position.y<1 && input.position.x<6){
        uint slot=(uint)input.position.x;float2 bounds=CloudVolumeBounds();
        float h;float4 structure,relief;float altitudeOffset,fineWeight;
        probePhase=3;
        float raw=SampleUnifiedCloudDensity(cameraPositionTime.xyz,0,float2(0,0),1,false,
            h,structure,relief,altitudeOffset,fineWeight);
        float residual=atmosphereCutMeta.x>.5f?AtmosphereCutDensity(CloudCurvatureEffectPoint(cameraPositionTime.xyz)):1.0f;
        output.path.w=slot==0?raw:slot==1?raw*residual:slot==2?h:slot==3?bounds.x:slot==4?bounds.y:residual;
    }
    return output;
}
CloudProbeOutput PSCloudPathProbeNative(VSOut input){return EvaluateCloudProbe(input,0u);}
CloudProbeOutput PSCloudPathProbeVolume(VSOut input){return EvaluateCloudProbe(input,2u);}
CloudProbeOutput PSCloudPathProbeShared(VSOut input){return EvaluateCloudProbe(input,3u);}
)PROBESUFFIX";
inline std::string BuildShaderSource(std::string source){
    struct Patch {const char* before;const char* after;};
    const Patch patches[]={
#define CLOUD_PROBE_PATCH(a,b) {a,b},
#include "pirate_cloud_path_probe_patches.inl"
#undef CLOUD_PROBE_PATCH
    };
    for(const auto& patch:patches){
        const auto first=source.find(patch.before);
        if(first==std::string::npos||source.find(patch.before,first+1)!=std::string::npos)
            throw std::runtime_error("Cloud probe source anchor mismatch");
        source.replace(first,std::char_traits<char>::length(patch.before),patch.after);
    }
    return std::string(prefix)+source+suffix;
}
}

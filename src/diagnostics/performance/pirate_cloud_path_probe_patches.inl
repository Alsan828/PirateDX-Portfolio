CLOUD_PROBE_PATCH(R"FIND(    bool useVolume = hardwareDepth == 1.0f;)FIND",R"REPLACE(    bool useVolume = hardwareDepth == 1.0f;
    if(!useVolume)probeReason=4;)REPLACE")
CLOUD_PROBE_PATCH(R"FIND(        useVolume = cutClear && beamClear;)FIND",R"REPLACE(        useVolume = cutClear && beamClear;
        probeCutBits=(!cutClear?1u:0u)|(!beamClear?2u:0u);
        if(!cutClear)probeReason=5;else if(!beamClear)probeReason=6;)REPLACE")
CLOUD_PROBE_PATCH(R"FIND(        [branch] if (stableBlocksValid && all(base >= 0) && all(base + int2(1, 1) < int2(width, height))))FIND",R"REPLACE(        probeReason=stableBlocksValid?8u:7u;
        [branch] if (stableBlocksValid && all(base >= 0) && all(base + int2(1, 1) < int2(width, height))))REPLACE")
CLOUD_PROBE_PATCH(R"FIND(            [branch] if (c00.metadata.w >= 0.0f && c10.metadata.w >= 0.0f &&)FIND",R"REPLACE(            probeReason=9;
            [branch] if (c00.metadata.w >= 0.0f && c10.metadata.w >= 0.0f &&)REPLACE")
CLOUD_PROBE_PATCH(R"FIND(                resolved = true;)FIND",R"REPLACE(                probeReason=nativeBlend>0?11u:10u;probeNativeBlend=nativeBlend;
                resolved = true;)REPLACE")
CLOUD_PROBE_PATCH(R"FIND(    // TownTest measurement only: retain sky/high clouds, lights, veil and fog.)FIND",R"REPLACE(    probeReason=1;
    // TownTest measurement only: retain sky/high clouds, lights, veil and fog.)REPLACE")
CLOUD_PROBE_PATCH(R"FIND(        bool reconstructed = false;
        float nativeBlend = 0.0f;)FIND",R"REPLACE(        bool reconstructed = false;
        float nativeBlend = 0.0f;
        probeReason=orderedClouds?2u:cloudLayerMode==0u?3u:0u;)REPLACE")
CLOUD_PROBE_PATCH(R"FIND(    if(middleClouds.metadata.x>0.0f)
    {)FIND",R"REPLACE(    probeGuide=cloudGuide; // Unified/ordered content; y is opacity-weighted ray distance.
    if(middleClouds.metadata.x>0.0f)
    {)REPLACE")
CLOUD_PROBE_PATCH(R"FIND(float SampleUnifiedCloudDensity(float3 p,float footprint,float2 lodOverride,float fineOverride,bool allowLayoutSkip,
    out float height,out float4 structure,out float4 reliefSample,out float altitudeOffset,out float fineWeight)
{)FIND",R"REPLACE(float SampleUnifiedCloudDensity(float3 p,float footprint,float2 lodOverride,float fineOverride,bool allowLayoutSkip,
    out float height,out float4 structure,out float4 reliefSample,out float altitudeOffset,out float fineWeight)
{
    ProbeDensityCall();)REPLACE")
CLOUD_PROBE_PATCH(R"FIND(    float4 detailA=cloudPlaneNoise.SampleLevel(cloudNoiseSampler,)FIND",R"REPLACE(    ProbeDensityDetail();
    float4 detailA=cloudPlaneNoise.SampleLevel(cloudNoiseSampler,)REPLACE")
CLOUD_PROBE_PATCH(R"FIND(    reliefSample=float4(body*geometry.x*.12f,lod,detailLod,(1-height)*geometry.x*wet);)FIND",R"REPLACE(    reliefSample=float4(body*geometry.x*.12f,lod,detailLod,(1-height)*geometry.x*wet);
    ProbeDensityBody(body,max(density,0.0f));)REPLACE")
CLOUD_PROBE_PATCH(R"FIND(        float density = 0.0f;
        [branch] if (!cutPretested || cutResidual!=0.0f)
            density = SampleVolumeDensity(samplePosition,
                (end-start)*.35f,queryLod,i==0 ? viewFineWeight : -1.0f,
                allowLayoutSkip,h,structure,relief,altitudeOffset,fineWeight);)FIND",R"REPLACE(        probePhase=2;
        float density = 0.0f;
        [branch] if (!cutPretested || cutResidual!=0.0f)
            density = SampleVolumeDensity(samplePosition,
                (end-start)*.35f,queryLod,i==0 ? viewFineWeight : -1.0f,
                allowLayoutSkip,h,structure,relief,altitudeOffset,fineWeight);
        probePhase=0;)REPLACE")
CLOUD_PROBE_PATCH(R"FIND(        float density = SampleVolumeDensity(p,footprint,float2(-1,-1),-1.0f,
            allowLayoutSkip,h,structure,viewRelief,altitudeOffset,viewFineWeight);)FIND",R"REPLACE(        probePhase=1;
        float density = SampleVolumeDensity(p,footprint,float2(-1,-1),-1.0f,
            allowLayoutSkip,h,structure,viewRelief,altitudeOffset,viewFineWeight);
        probePhase=0;)REPLACE")

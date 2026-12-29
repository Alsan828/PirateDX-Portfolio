#pragma once
inline constexpr const char* kCloudVolumeBeamLightShader=R"CVBEAMLIGHT(
cbuffer BeamCloudLightConstants : register(b1)
{
    float4 beamCloudStartRadius;
    float4 beamCloudEndIntensity;
    float4 beamCloudColorCone;
    float4 beamCloudPreviousStartRadius;
    float4 beamCloudPreviousEndIntensity;
    float4 beamCloudPreviousEyeCone;
};

// Finite cylindrical support: no hemispheres past the committed hit or mouth.
// Single-return, loop-free helpers avoid FXC's nested early-return expansion.
float3 CloudBeamLocalRadiance(float3 worldPosition)
{
    float3 radiance=0.0f;
    [branch] if(beamCloudEndIntensity.w>0.0f && beamCloudStartRadius.w>0.0f)
    {
        float3 segment=beamCloudEndIntensity.xyz-beamCloudStartRadius.xyz;
        float length2=dot(segment,segment);
        float safeLength2=max(length2,.0001f);
        float fraction=dot(worldPosition-beamCloudStartRadius.xyz,segment)/safeLength2;
        float3 radial=worldPosition-beamCloudStartRadius.xyz-segment*fraction;
        float radius=max(beamCloudStartRadius.w,.001f);
        float edge=saturate(1.0f-dot(radial,radial)/(radius*radius));
        float feather=min(.2f,radius*.35f*rsqrt(safeLength2));
        float caps=smoothstep(0.0f,feather,fraction)*
            (1.0f-smoothstep(1.0f-feather,1.0f,fraction));
        float valid=length2>=.0001f && fraction>0.0f && fraction<1.0f ? 1.0f : 0.0f;
        radiance=clamp(beamCloudColorCone.rgb,0.0f,1.0f)*
            min(beamCloudEndIntensity.w,2.0f)*edge*edge*caps*valid;
    }
    return radiance;
}

bool CloudBeamCylinderRay(float3 origin,float3 direction,float limit,
    float4 startRadius,float4 endIntensity,float cone)
{
    bool intersects=false;
    [branch] if(endIntensity.w>0.0f && startRadius.w>0.0f && limit>0.0f)
    {
        float3 segment=endIntensity.xyz-startRadius.xyz;
        float length2=dot(segment,segment);
        float segmentLength=sqrt(max(length2,.0001f));
        float3 axis=segment/segmentLength;
        float3 offset=origin-startRadius.xyz;
        float along=dot(offset,axis),slope=dot(direction,axis);
        float reach=min(limit,max(length(startRadius.xyz-origin),length(endIntensity.xyz-origin)));
        // Cover bilinear filtering, subpixel jitter and both rendered cones.
        float padding=2.0f+max(cone,0.0f)*reach;
        float radius=startRadius.w+padding;
        float nearT=0.0f,farT=limit;
        bool valid=length2>=.0001f;
        if(abs(slope)>.000001f)
        {
            float a=(-padding-along)/slope,b=(segmentLength+padding-along)/slope;
            nearT=max(nearT,min(a,b));farT=min(farT,max(a,b));
        }
        else valid=valid && along>=-padding && along<=segmentLength+padding;
        float3 radial=offset-axis*along;
        float3 radialRay=direction-axis*slope;
        float a=dot(radialRay,radialRay),b=dot(radial,radialRay);
        float c=dot(radial,radial)-radius*radius;
        if(a>.000001f)
        {
            float discriminant=b*b-a*c;
            float root=sqrt(max(discriminant,0.0f));
            nearT=max(nearT,(-b-root)/a);farT=min(farT,(-b+root)/a);
            valid=valid && discriminant>=0.0f;
        }
        else valid=valid && c<=0.0f;
        intersects=valid && farT>=nearT;
    }
    return intersects;
}
bool CloudBeamHistoryRay(float3 origin,float3 direction,float limit)
{
    float cone=max(beamCloudColorCone.w,beamCloudPreviousEyeCone.w);
    bool current=CloudBeamCylinderRay(origin,direction,limit,
        beamCloudStartRadius,beamCloudEndIntensity,cone);
    bool previous=CloudBeamCylinderRay(origin,direction,limit,
        beamCloudPreviousStartRadius,beamCloudPreviousEndIntensity,cone);
    return current || previous;
}
)CVBEAMLIGHT";

#pragma once

// One display-space map for the sea, world meshes and atmosphere. Gameplay,
// density, weather, shadows and collision continue to use physical coordinates.
inline constexpr const char* kWorldCurvatureShader = R"WCURVE(
cbuffer WorldCurvatureFrame : register(b8)
{
    float4 curvatureEyeEnabled;
    float4 curvatureRightProjectionX;
    float4 curvatureUpProjectionY;
    float4 curvatureForwardCoverage;
    float4 curvaturePreviousEyeEnabled;
    float4 curvaturePreviousRightProjectionX;
    float4 curvaturePreviousUpProjectionY;
    float4 curvaturePreviousForwardCoverage;
    matrix curvaturePreviousViewProjection;
};
bool WorldCurvatureEnabled() { return curvatureEyeEnabled.w > .5f; }
float2 WorldCurvatureWeatherUv(float2 unwrappedUv)
{
    // Continue the fixed edge climate outside the authored 128x128 weather
    // domain. Never wrap a second copy into the newly visible distant sky.
    return WorldCurvatureEnabled() ? clamp(unwrappedUv,.5f/128.0f,1.0f-.5f/128.0f) : frac(unwrappedUv);
}
void WorldCurvatureRenderBounds(inout float3 lo,inout float3 hi)
{
    if(!WorldCurvatureEnabled()) return;
    float2 extentXZ=max(abs(lo.xz-curvatureEyeEnabled.xz),abs(hi.xz-curvatureEyeEnabled.xz));
    float radial=max(length(extentXZ)-70.0f,0.0f);
    lo.y-=radial*radial/32000.0f;
    float3 center=(lo+hi)*.5f,extent=(hi-lo)*.5f;
    float2 horizontalRight=normalize(curvatureRightProjectionX.xz+float2(.0000001f,0));
    float maxX=abs(dot(center.xz-curvatureEyeEnabled.xz,horizontalRight))+
        dot(extent.xz,abs(horizontalRight));
    lo.y-=maxX*maxX/14000.0f;
    center=(lo+hi)*.5f;extent=(hi-lo)*.5f;
    float maxZ=abs(dot(center-curvatureEyeEnabled.xyz,curvatureForwardCoverage.xyz))+
        dot(extent,abs(curvatureForwardCoverage.xyz));
    float3 padding=abs(curvatureUpProjectionY.xyz)*(.072f*maxZ/max(curvatureUpProjectionY.w,.0001f))+.01f;
    lo-=padding;hi+=padding;
}
float WorldCurvatureRadialDrop(float3 p, float3 eye)
{
    float distance = max(length(p.xz-eye.xz)-70.0f,0.0f);
    return distance*distance/32000.0f;
}
float3 WorldCurvatureMap(float3 p, float4 eye, float4 right, float4 up, float4 forward)
{
    if(eye.w < .5f) return p;
    float2 horizontal=p.xz-eye.xz;
    float horizontalDistance=length(horizontal);
    float2 horizontalRight=normalize(right.xz+float2(.0000001f,0));
    float crossX=dot(horizontal,horizontalRight);
    p.y -= WorldCurvatureRadialDrop(p,eye.xyz);
    p.y -= crossX*crossX/14000.0f*smoothstep(170.0f,430.0f,horizontalDistance);
    float3 relative = p-eye.xyz;
    float z = dot(relative,forward.xyz);
    float ndcX = dot(relative,right.xyz)*right.w/max(abs(z),.0001f);
    float screenArc = min(ndcX*ndcX,1.44f)*.050f*smoothstep(120.0f,300.0f,z);
    // Express the old clip-Y correction in world space. This gives reflected
    // views, depth reconstruction and particles the same main-camera mapping.
    p -= up.xyz*(screenArc*z/max(up.w,.0001f));
    return p;
}
float3 WorldCurvatureRenderPoint(float3 physicalWorld)
{
    return WorldCurvatureMap(physicalWorld,curvatureEyeEnabled,
        curvatureRightProjectionX,curvatureUpProjectionY,curvatureForwardCoverage);
}
float3 WorldCurvaturePhysicalPoint(float3 renderedWorld)
{
    if(!WorldCurvatureEnabled()) return renderedWorld;
    float3 relative=renderedWorld-curvatureEyeEnabled.xyz;
    float x=dot(relative,curvatureRightProjectionX.xyz);
    float z=dot(relative,curvatureForwardCoverage.xyz);
    // The screen map changes only view Y; invert it exactly from unchanged
    // view X/Z. Both world-Y drops then depend only on the recovered XZ.
    // There is no camera-pitch-dependent fixed point or folded height map.
    float ndcX=x*curvatureRightProjectionX.w/max(abs(z),.0001f);
    float screenArc=min(ndcX*ndcX,1.44f)*.050f*smoothstep(120.0f,300.0f,z);
    float3 physical=renderedWorld+curvatureUpProjectionY.xyz*
        (screenArc*z/max(curvatureUpProjectionY.w,.0001f));
    float2 horizontal=physical.xz-curvatureEyeEnabled.xz;
    float2 horizontalRight=normalize(curvatureRightProjectionX.xz+float2(.0000001f,0));
    float crossX=dot(horizontal,horizontalRight);
    float crossDrop=crossX*crossX/14000.0f*smoothstep(170.0f,430.0f,length(horizontal));
    physical.y+=crossDrop;
    physical.y+=WorldCurvatureRadialDrop(physical,curvatureEyeEnabled.xyz);
    return physical;
}
float3 WorldCurvaturePreviousRenderPoint(float3 physicalWorld)
{
    return WorldCurvatureMap(physicalWorld,curvaturePreviousEyeEnabled,
        curvaturePreviousRightProjectionX,curvaturePreviousUpProjectionY,curvaturePreviousForwardCoverage);
}
float4 WorldCurvaturePreviousClip(float3 physicalWorld)
{
    return mul(float4(WorldCurvaturePreviousRenderPoint(physicalWorld),1),curvaturePreviousViewProjection);
}
)WCURVE";

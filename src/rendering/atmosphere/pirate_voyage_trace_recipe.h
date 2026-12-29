#pragma once

// Only the optional R8 trace uses this recipe. The build tool reads these
// same before/after pairs when generating its source-based DXBC cache key.
namespace VoyageTowerTraceRecipe {
inline constexpr bool needsMetricMaterial=true;
struct Edit { const char* before; const char* after; };
inline constexpr std::array<Edit,31> edits{{
{R"TRACEOLD(    matrix curvaturePreviousViewProjection;
};
bool WorldCurvatureEnabled() { return curvatureEyeEnabled.w > .5f; }
float2 WorldCurvatureWeatherUv(float2 unwrappedUv)
{
)TRACEOLD",R"TRACENEW(    matrix curvaturePreviousViewProjection;
};
bool WorldCurvatureEnabled() { return true; }
float2 WorldCurvatureWeatherUv(float2 unwrappedUv)
{
)TRACENEW"},
{R"TRACEOLD(    if(WorldCurvatureEnabled())
    {
        if(CloudPhysicalUnitsPerMetre()>0.0f)
            physicalWorld.y=CloudPlanetRenderHeight(physicalWorld.y,physicalWorld.xz-curvatureEyeEnabled.xz,CloudPlanetRadius());
        else physicalWorld.y-=WorldCurvatureRadialDrop(physicalWorld,curvatureEyeEnabled.xyz);
)TRACEOLD",R"TRACENEW(    if(WorldCurvatureEnabled())
    {
        if(true)
            physicalWorld.y=CloudPlanetRenderHeight(physicalWorld.y,physicalWorld.xz-curvatureEyeEnabled.xz,CloudPlanetRadius());
        else physicalWorld.y-=WorldCurvatureRadialDrop(physicalWorld,curvatureEyeEnabled.xyz);
)TRACENEW"},
{R"TRACEOLD(    if(WorldCurvatureEnabled())
    {
        if(CloudPhysicalUnitsPerMetre()>0.0f)
            renderedWorld.y=CloudPlanetPhysicalHeight(renderedWorld.y,renderedWorld.xz-curvatureEyeEnabled.xz,CloudPlanetRadius());
        else renderedWorld.y+=WorldCurvatureRadialDrop(renderedWorld,curvatureEyeEnabled.xyz);
)TRACEOLD",R"TRACENEW(    if(WorldCurvatureEnabled())
    {
        if(true)
            renderedWorld.y=CloudPlanetPhysicalHeight(renderedWorld.y,renderedWorld.xz-curvatureEyeEnabled.xz,CloudPlanetRadius());
        else renderedWorld.y+=WorldCurvatureRadialDrop(renderedWorld,curvatureEyeEnabled.xyz);
)TRACENEW"},
{R"TRACEOLD(    if(curvaturePreviousEyeEnabled.w>.5f)
    {
        if(CloudPhysicalUnitsPerMetre()>0.0f)
            physicalWorld.y=CloudPlanetRenderHeight(physicalWorld.y,physicalWorld.xz-curvaturePreviousEyeEnabled.xz,CloudPlanetRadius());
        else physicalWorld.y-=WorldCurvatureRadialDrop(physicalWorld,curvaturePreviousEyeEnabled.xyz);
)TRACEOLD",R"TRACENEW(    if(curvaturePreviousEyeEnabled.w>.5f)
    {
        if(true)
            physicalWorld.y=CloudPlanetRenderHeight(physicalWorld.y,physicalWorld.xz-curvaturePreviousEyeEnabled.xz,CloudPlanetRadius());
        else physicalWorld.y-=WorldCurvatureRadialDrop(physicalWorld,curvaturePreviousEyeEnabled.xyz);
)TRACENEW"},
{R"TRACEOLD(    if(!WorldCurvatureEnabled()) return height;
    float2 offset=origin.xz-curvatureEyeEnabled.xz;
    if(CloudPhysicalUnitsPerMetre()>0.0f)
    {
        float radius=CloudPlanetRadius();
)TRACEOLD",R"TRACENEW(    if(!WorldCurvatureEnabled()) return height;
    float2 offset=origin.xz-curvatureEyeEnabled.xz;
    if(true)
    {
        float radius=CloudPlanetRadius();
)TRACENEW"},
{R"TRACEOLD(        return float2(max(min(hit.x,hit.y),0.0f),min(max(hit.x,hit.y),limit));
    }
    if(CloudPhysicalUnitsPerMetre()>0.0f)
    {
        float2 outer,inner;
)TRACEOLD",R"TRACENEW(        return float2(max(min(hit.x,hit.y),0.0f),min(max(hit.x,hit.y),limit));
    }
    if(true)
    {
        float2 outer,inner;
)TRACENEW"},
{R"TRACEOLD({
    if(limit<=0.0f) return -1.0f;
    if(!WorldCurvatureEnabled() || CloudPhysicalUnitsPerMetre()>0.0f)
        return CloudMetricShellDistanceInOrder(origin,ray,altitude,limit,farthest);
    // A sub-metre shell makes a tangent intersection well-defined. Search in
)TRACEOLD",R"TRACENEW({
    if(limit<=0.0f) return -1.0f;
    if(!WorldCurvatureEnabled() || true)
        return CloudMetricShellDistanceInOrder(origin,ray,altitude,limit,farthest);
    // A sub-metre shell makes a tangent intersection well-defined. Search in
)TRACENEW"},
{R"TRACEOLD(    // The extended view crosses the edge of the weather simulation. Continue
    // the outermost climate while the procedural cloud layout carries on in world space.
    float2 fieldUv=CloudPhysicalUnitsPerMetre()>0.0f
        ? clamp(regionUv,.5f/128.0f,1.0f-.5f/128.0f) : WorldCurvatureWeatherUv(regionUv);
    float4 weather = saturate(weatherFieldTexture.SampleLevel(weatherFieldSampler, fieldUv, 0.0f));
)TRACEOLD",R"TRACENEW(    // The extended view crosses the edge of the weather simulation. Continue
    // the outermost climate while the procedural cloud layout carries on in world space.
    float2 fieldUv=true
        ? clamp(regionUv,.5f/128.0f,1.0f-.5f/128.0f) : WorldCurvatureWeatherUv(regionUv);
    float4 weather = saturate(weatherFieldTexture.SampleLevel(weatherFieldSampler, fieldUv, 0.0f));
)TRACENEW"},
{R"TRACEOLD({
    float selected=clamp(cloudLodDistanceControls.x,800.0f,3000.0f);
    if(cloudHighDistanceControls.w>0.0f) return selected*(6.0f*cloudHighDistanceControls.w);
    if(!WorldCurvatureEnabled()) return selected;
    float radius=max(curvatureForwardCoverage.w,2800.0f);
)TRACEOLD",R"TRACENEW({
    float selected=clamp(cloudLodDistanceControls.x,800.0f,3000.0f);
    if(true) return selected*(6.0f*cloudHighDistanceControls.w);
    if(!WorldCurvatureEnabled()) return selected;
    float radius=max(curvatureForwardCoverage.w,2800.0f);
)TRACENEW"},
{R"TRACEOLD(    bool fogBudget=((uint)sunsetQualityParams.z&64u)!=0u && atmosphereSkyParams3.x>.07f &&
        cloudDiagnosticParams.x<.5f && cloudRegimeDebugParams.x<.5f;
    bool metricBudget=cloudDistanceLodControls.z>.5f && cloudHighDistanceControls.w>0.f &&
        cloudBrushDomain.w<.5f && cloudDiagnosticParams.x<.5f && cloudRegimeDebugParams.x<.5f;
    bool supportBudget=fogBudget || metricBudget;
)TRACEOLD",R"TRACENEW(    bool fogBudget=((uint)sunsetQualityParams.z&64u)!=0u && atmosphereSkyParams3.x>.07f &&
        cloudDiagnosticParams.x<.5f && cloudRegimeDebugParams.x<.5f;
    bool metricBudget=cloudDistanceLodControls.z>.5f && true &&
        cloudBrushDomain.w<.5f && cloudDiagnosticParams.x<.5f && cloudRegimeDebugParams.x<.5f;
    bool supportBudget=fogBudget || metricBudget;
)TRACENEW"},
{R"TRACEOLD(    // Paint keeps its authored band and ink. At high humidity retain the
    // existing continuous deck between the embedded natural towers.
    bool budgetTower=towers && cloudDistanceLodControls.z>.5f && cloudHighDistanceControls.w>0.0f &&
        cloudDiagnosticParams.x<.5f && cloudRegimeDebugParams.x<.5f && cloudRegimeDebugParams.y>=0.0f;
    float towerDensity=0.0f;
)TRACEOLD",R"TRACENEW(    // Paint keeps its authored band and ink. At high humidity retain the
    // existing continuous deck between the embedded natural towers.
    bool budgetTower=towers && cloudDistanceLodControls.z>.5f && true &&
        cloudDiagnosticParams.x<.5f && cloudRegimeDebugParams.x<.5f && cloudRegimeDebugParams.y>=0.0f;
    float towerDensity=0.0f;
)TRACENEW"},
{R"TRACEOLD(    else caps=quality==2 ? int3(48,24,16) : (quality==1 ? int3(32,16,12) : int3(20,12,8));
    int3 count=min(max(int3(ceil(lengths/spacing)),4),caps);
    if(WorldCurvatureEnabled() && cloudHighDistanceControls.w<=0.0f)
    {
        float originalFarLength=max(3000.0f-CloudDistanceLodSplits().y,0.0f);
)TRACEOLD",R"TRACENEW(    else caps=quality==2 ? int3(48,24,16) : (quality==1 ? int3(32,16,12) : int3(20,12,8));
    int3 count=min(max(int3(ceil(lengths/spacing)),4),caps);
    if(WorldCurvatureEnabled() && false)
    {
        float originalFarLength=max(3000.0f-CloudDistanceLodSplits().y,0.0f);
)TRACENEW"},
{R"TRACEOLD(        maxDistance = min(maxDistance,length(ViewPositionFromHardwareDepth(hardwareDepth,uv)));
    float2 bounds = CloudVolumeBounds();
    bool curvedView = WorldCurvatureEnabled() && (!seaProbe || cloudHighDistanceControls.w>0.0f);
    // The hardware depth and distance moments belong to the rendered ray.
    // Only its sampling points are mapped back to the physical cloud field.
)TRACEOLD",R"TRACENEW(        maxDistance = min(maxDistance,length(ViewPositionFromHardwareDepth(hardwareDepth,uv)));
    float2 bounds = CloudVolumeBounds();
    bool curvedView = WorldCurvatureEnabled() && (!seaProbe || true);
    // The hardware depth and distance moments belong to the rendered ray.
    // Only its sampling points are mapped back to the physical cloud field.
)TRACENEW"},
{R"TRACEOLD(            CloudViewStepBudget((int)ceil(emptyLength.z/spacing.z)));
    }
    float wetPhaseWeight=cloudHighDistanceControls.w>0.0f && cloudVariant.x<-.5f
        ? smoothstep(.12f,.78f,atmosphereSkyParams3.y) : 0.0f;
    [branch] if(wetPhaseWeight>0.0f) {
)TRACEOLD",R"TRACENEW(            CloudViewStepBudget((int)ceil(emptyLength.z/spacing.z)));
    }
    float wetPhaseWeight=true && cloudVariant.x<-.5f
        ? smoothstep(.12f,.78f,atmosphereSkyParams3.y) : 0.0f;
    [branch] if(wetPhaseWeight>0.0f) {
)TRACENEW"},
{R"TRACEOLD(    // apart. A ray through the side of a distant lobe hits a succession of
    // separated shells even though the intervening volume is continuous.
    bool refineTowerRange = cloudDistanceLodControls.z>.5f && cloudHighDistanceControls.w>0.f &&
        cloudVariant.x<-.5f && !seaProbe && !includeMiddle && cloudBrushDomain.w<.5f &&
        cloudDiagnosticParams.x<.5f && cloudRegimeDebugParams.x<.5f && firstLength.z>0.f;
)TRACEOLD",R"TRACENEW(    // apart. A ray through the side of a distant lobe hits a succession of
    // separated shells even though the intervening volume is continuous.
    bool refineTowerRange = cloudDistanceLodControls.z>.5f && true &&
        cloudVariant.x<-.5f && !seaProbe && !includeMiddle && cloudBrushDomain.w<.5f &&
        cloudDiagnosticParams.x<.5f && cloudRegimeDebugParams.x<.5f && firstLength.z>0.f;
)TRACENEW"},
{R"TRACEOLD(    // Each block randomly permutes its quarters. Opposite ranks are exactly
    // complementary, including when the current temporal phase changes.
    [branch] if(cloudDistanceLodControls.z>.5f && cloudHighDistanceControls.w>0.0f &&
        cloudVariant.x<-.5f && !seaProbe && !includeMiddle && wetPhaseWeight<1.0f &&
        !(cloudBrushDomain.w>.5f && cloudBrushBounds.z>.5f) && cloudDiagnosticParams.x<.5f) {
)TRACEOLD",R"TRACENEW(    // Each block randomly permutes its quarters. Opposite ranks are exactly
    // complementary, including when the current temporal phase changes.
    [branch] if(cloudDistanceLodControls.z>.5f && true &&
        cloudVariant.x<-.5f && !seaProbe && !includeMiddle && wetPhaseWeight<1.0f &&
        !(cloudBrushDomain.w>.5f && cloudBrushBounds.z>.5f) && cloudDiagnosticParams.x<.5f) {
)TRACENEW"},
{R"TRACEOLD(        float segmentT = exp(-segmentTau);
        float3 ambient=0.0f,directLighting=0.0f,multipleLighting=0.0f;
        bool budgetLighting=cloudDistanceLodControls.z>.5f && cloudHighDistanceControls.w>0.0f &&
            cloudVariant.x<-.5f && diagnosticView==0 && cloudRegimeDebugParams.x<.5f && cloudRegimeDebugParams.y>=0.0f;
        [branch] if(!(towerLight && budgetLighting)) {
)TRACEOLD",R"TRACENEW(        float segmentT = exp(-segmentTau);
        float3 ambient=0.0f,directLighting=0.0f,multipleLighting=0.0f;
        bool budgetLighting=cloudDistanceLodControls.z>.5f && true &&
            cloudVariant.x<-.5f && diagnosticView==0 && cloudRegimeDebugParams.x<.5f && cloudRegimeDebugParams.y>=0.0f;
        [branch] if(!(towerLight && budgetLighting)) {
)TRACENEW"},
{R"TRACEOLD(float2 MiddleCloudBounds()
{
    float selected=cloudHighDistanceControls.w>0.0f
        ? 3000.0f*cloudHighDistanceControls.w+(cloudMiddleLayer.y-240.0f) : cloudMiddleLayer.y;
    float bottom=max(selected,CloudVolumeBounds().y+24.0f);
)TRACEOLD",R"TRACENEW(float2 MiddleCloudBounds()
{
    float selected=true
        ? 3000.0f*cloudHighDistanceControls.w+(cloudMiddleLayer.y-240.0f) : cloudMiddleLayer.y;
    float bottom=max(selected,CloudVolumeBounds().y+24.0f);
)TRACENEW"},
{R"TRACEOLD({
    float wet=smoothstep(.12f,.78f,atmosphereSkyParams3.y);
    [branch] if(cloudDistanceLodControls.z<=.5f || cloudHighDistanceControls.w<=0.f ||
        cloudVariant.x>=-.5f || cloudVolumeReconstructionParams.x<1.5f || wet>=1.f ||
        current.metadata.w<.999f || current.metadata.z<.999f || current.metadata.x<=.035f ||
)TRACEOLD",R"TRACENEW({
    float wet=smoothstep(.12f,.78f,atmosphereSkyParams3.y);
    [branch] if(cloudDistanceLodControls.z<=.5f || false ||
        cloudVariant.x>=-.5f || cloudVolumeReconstructionParams.x<1.5f || wet>=1.f ||
        current.metadata.w<.999f || current.metadata.z<.999f || current.metadata.x<=.035f ||
)TRACENEW"},
{R"TRACEOLD(float CirrocumulusProbeAltitude()
{
    if(CloudPhysicalUnitsPerMetre()>0.0f) return HighCloudShellAltitudes().y;
    return UnifiedCloudHighAltitude(lerp(470.0f,610.0f,saturate(atmosphereSkyParams2.y)))+38.0f;
}
)TRACEOLD",R"TRACENEW(float CirrocumulusProbeAltitude()
{
    if(true) return HighCloudShellAltitudes().y;
    return UnifiedCloudHighAltitude(lerp(470.0f,610.0f,saturate(atmosphereSkyParams2.y)))+38.0f;
}
)TRACENEW"},
{R"TRACEOLD(    float height=altitude-cameraPositionTime.y;
    float2 range=HighCloudRayRange();
    float distance=CloudPhysicalUnitsPerMetre()>0.0f
        ? CloudMetricShellDistanceInOrder(cameraPositionTime.xyz,ray,altitude,range.y,false)
        : height/uv.y;
)TRACEOLD",R"TRACENEW(    float height=altitude-cameraPositionTime.y;
    float2 range=HighCloudRayRange();
    float distance=true
        ? CloudMetricShellDistanceInOrder(cameraPositionTime.xyz,ray,altitude,range.y,false)
        : height/uv.y;
)TRACENEW"},
{R"TRACEOLD(bool CloudVisibilityBudgetEnabled()
{
    return cloudDistanceLodControls.z>.5f && CloudPhysicalUnitsPerMetre()>0.0f &&
        cloudVariant.x<-.5f && cloudDiagnosticParams.x<.5f && cloudRegimeDebugParams.x<.5f;
}
)TRACEOLD",R"TRACENEW(bool CloudVisibilityBudgetEnabled()
{
    return cloudDistanceLodControls.z>.5f && true &&
        cloudVariant.x<-.5f && cloudDiagnosticParams.x<.5f && cloudRegimeDebugParams.x<.5f;
}
)TRACENEW"},
{R"TRACEOLD(            float2 mapPoint=TowerSunMapCenter(sun,base)+(input.uv-.5f)*3072.0f;
            float distance=(altitude-base)/max(sun.y,.045f);
            if(CloudPhysicalUnitsPerMetre()>0.0f && sun.y>0.0f)
                distance=CloudMetricShellDistanceInOrder(CloudCurvatureRenderPoint(float3(mapPoint.x,base,mapPoint.y)),
                    sun,altitude,range.y,false);
            if (distance>0.0f && distance<range.y && (CloudPhysicalUnitsPerMetre()<=0.0f || sun.y>0.0f)) {
                float3 icePoint=float3(mapPoint.x,base,mapPoint.y)+sun*distance;
                // Filter over a map texel and the projected diameter of the solar disc.
)TRACEOLD",R"TRACENEW(            float2 mapPoint=TowerSunMapCenter(sun,base)+(input.uv-.5f)*3072.0f;
            float distance=(altitude-base)/max(sun.y,.045f);
            if(true && sun.y>0.0f)
                distance=CloudMetricShellDistanceInOrder(CloudCurvatureRenderPoint(float3(mapPoint.x,base,mapPoint.y)),
                    sun,altitude,range.y,false);
            if (distance>0.0f && distance<range.y && (false || sun.y>0.0f)) {
                float3 icePoint=float3(mapPoint.x,base,mapPoint.y)+sun*distance;
                // Filter over a map texel and the projected diameter of the solar disc.
)TRACENEW"},
{R"TRACEOLD(    // Radial altitude on the metric shell is at least tangent-plane height.
    // Even a descending ray can therefore miss every rain-shaft sample.
    [branch] if(((uint)sunsetQualityParams.z&64u)!=0u && CloudPhysicalUnitsPerMetre()>0.f &&
        min(origin.y+nearDistance*ray.y,origin.y+endDistance*ray.y)>maxTop+1.f) return color;
    float2 wind=normalize(lowCloudWindParams.zw+float2(.0001f,0.0f));
)TRACEOLD",R"TRACENEW(    // Radial altitude on the metric shell is at least tangent-plane height.
    // Even a descending ray can therefore miss every rain-shaft sample.
    [branch] if(((uint)sunsetQualityParams.z&64u)!=0u && true &&
        min(origin.y+nearDistance*ray.y,origin.y+endDistance*ray.y)>maxTop+1.f) return color;
    float2 wind=normalize(lowCloudWindParams.zw+float2(.0001f,0.0f));
)TRACENEW"},
{R"TRACEOLD(        float distance=(lo+hi)*.5f;
        float3 renderedPoint=origin+distance*ray;
        float3 p=CloudPhysicalUnitsPerMetre()>0.0f ? CloudCurvaturePhysicalPoint(renderedPoint) : WorldCurvaturePhysicalPoint(renderedPoint);
        if(p.y<-.5f || p.y>maxTop) continue;
        ResolvedCloudField weather=ResolveAuthoritativeCloudField(p.xz);
)TRACEOLD",R"TRACENEW(        float distance=(lo+hi)*.5f;
        float3 renderedPoint=origin+distance*ray;
        float3 p=true ? CloudCurvaturePhysicalPoint(renderedPoint) : WorldCurvaturePhysicalPoint(renderedPoint);
        if(p.y<-.5f || p.y>maxTop) continue;
        ResolvedCloudField weather=ResolveAuthoritativeCloudField(p.xz);
)TRACENEW"},
{R"TRACEOLD(    float refreshedWeight=0.f;
    float3 refreshedColor=sceneColor;
    [branch] if((((uint)sunsetQualityParams.z & 64u)!=0u) && CloudPhysicalUnitsPerMetre()>0.f &&
        weatherActive>.001f && cloudRegimeDebugParams.x==0.f && cloudDiagnosticParams.x<.5f)
    {
)TRACEOLD",R"TRACENEW(    float refreshedWeight=0.f;
    float3 refreshedColor=sceneColor;
    [branch] if((((uint)sunsetQualityParams.z & 64u)!=0u) && true &&
        weatherActive>.001f && cloudRegimeDebugParams.x==0.f && cloudDiagnosticParams.x<.5f)
    {
)TRACENEW"},
{R"TRACEOLD(        float layerDepth = max(volumetricCloudParams1.y,2.0f)*2.4f;
        float3 marineMidpoint = origin+rayDir*((160.0f+marineRayLength)*.5f);
        float marineMidHeight = CloudPhysicalUnitsPerMetre()>0.0f
            ? CloudCurvaturePhysicalPoint(marineMidpoint).y : WorldCurvaturePhysicalPoint(marineMidpoint).y;
        // A broad distant visibility veil, separate from shallow local sea fog.
)TRACEOLD",R"TRACENEW(        float layerDepth = max(volumetricCloudParams1.y,2.0f)*2.4f;
        float3 marineMidpoint = origin+rayDir*((160.0f+marineRayLength)*.5f);
        float marineMidHeight = true
            ? CloudCurvaturePhysicalPoint(marineMidpoint).y : WorldCurvaturePhysicalPoint(marineMidpoint).y;
        // A broad distant visibility veil, separate from shallow local sea fog.
)TRACENEW"},
{R"TRACEOLD(    if(distance<0.0f) return -1.0f;
    if(!WorldCurvatureEnabled()) {
        if(CloudPhysicalUnitsPerMetre()>0.0f) return ((ray.y<0.0f)==foreground) ? distance : -1.0f;
        return foreground ? -1.0f : distance;
    }
)TRACEOLD",R"TRACENEW(    if(distance<0.0f) return -1.0f;
    if(!WorldCurvatureEnabled()) {
        if(true) return ((ray.y<0.0f)==foreground) ? distance : -1.0f;
        return foreground ? -1.0f : distance;
    }
)TRACENEW"},
{R"TRACEOLD(    int isolatedRegime = (int)(cloudRegimeDebugParams.x + 0.5f);
    bool layeredCirrus = ((int)(cloudDiagnosticParams.w+.5f)&131072)!=0;
    bool metricDescent=CloudPhysicalUnitsPerMetre()>0.0f && foreground && rayDir.y<-.012f;
    bool flatIceDescent=CloudPhysicalUnitsPerMetre()<=0.0f && !WorldCurvatureEnabled() && foreground && rayDir.y<-.012f &&
        layeredCirrus && cloudHighDistanceControls.z>.5f;
    if (cloudRegimeDebugParams.z < 0.5f ||
)TRACEOLD",R"TRACENEW(    int isolatedRegime = (int)(cloudRegimeDebugParams.x + 0.5f);
    bool layeredCirrus = ((int)(cloudDiagnosticParams.w+.5f)&131072)!=0;
    bool metricDescent=true && foreground && rayDir.y<-.012f;
    bool flatIceDescent=false && !WorldCurvatureEnabled() && foreground && rayDir.y<-.012f &&
        layeredCirrus && cloudHighDistanceControls.z>.5f;
    if (cloudRegimeDebugParams.z < 0.5f ||
)TRACENEW"},
{R"TRACEOLD(        ? max(authoredMaximum,coverageDistance*(authoredMaximum/5000.0f)) : authoredMaximum;
    float highFadeStart = clamp(cloudHighDistanceControls.y,0.0f,authoredMaximum-100.0f)*highMaximum/authoredMaximum;
    if(CloudPhysicalUnitsPerMetre()>0.0f) {
        float2 range=HighCloudRayRange();
        highFadeStart=range.x;
)TRACEOLD",R"TRACENEW(        ? max(authoredMaximum,coverageDistance*(authoredMaximum/5000.0f)) : authoredMaximum;
    float highFadeStart = clamp(cloudHighDistanceControls.y,0.0f,authoredMaximum-100.0f)*highMaximum/authoredMaximum;
    if(true) {
        float2 range=HighCloudRayRange();
        highFadeStart=range.x;
)TRACENEW"},
{R"TRACEOLD(    float sceneContrast = lerp(1.04f, 0.90f, fogMood + pressureMood * 0.22f);
    float contrastPivot = 0.5f;
    bool voyageWeather = CloudPhysicalUnitsPerMetre()>0.f && cloudVariant.x<-.5f &&
        cloudBrushDomain.w<.5f && cloudRegimeDebugParams.x<.5f && cloudRegimeDebugParams.y>=0.f;
    [branch] if (voyageWeather)
)TRACEOLD",R"TRACENEW(    float sceneContrast = lerp(1.04f, 0.90f, fogMood + pressureMood * 0.22f);
    float contrastPivot = 0.5f;
    bool voyageWeather = true && cloudVariant.x<-.5f &&
        cloudBrushDomain.w<.5f && cloudRegimeDebugParams.x<.5f && cloudRegimeDebugParams.y>=0.f;
    [branch] if (voyageWeather)
)TRACENEW"},
}};
inline std::string Source(std::string source)
{
    for(const auto& edit:edits) {
        const size_t at=source.find(edit.before);
        if(at==std::string::npos || source.find(edit.before,at+1)!=std::string::npos)return {};
        source.replace(at,std::strlen(edit.before),edit.after);
    }
    return source;
}
}

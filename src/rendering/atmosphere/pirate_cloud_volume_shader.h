#pragma once
// Legacy recipe restored from 014effb5^; current recipe remains selectable.
inline constexpr const char* kCloudVolumeDensityShader = R"CVOLUME(
cbuffer CloudMaterialConstants : register(b2)
{
    float4 cloudMaterialShape0;
    float4 cloudMaterialShape1;
    float4 cloudMaterialLighting;
    float4 cloudMaterialTint;
    float4 cloudMaterialStormTint;
    float4 cloudMaterialLightning; // xy: lightning light; z: medium cloud groups trial
    float4 cloudUnifiedGeometry;
    float4 cloudUnifiedHumidity;
    float4 cloudUnifiedShape;
    float4 cloudLegacyShape0;
    float4 cloudLegacyShape1;
    float4 cloudLegacyLighting;
    float4 cloudLegacyTint;
    float4 cloudLegacyStormTint;
    float4 cloudLegacyLightning;
    float4 cloudMiddleLayer; // independent enabled, base, depth, amount
    float4 cloudMiddleShape; // type (0 weather, 1 Ac, 2 As), density, group size, reserved
    float4 cloudMiddleLighting0; // enabled, enhancement, self-shadow, multiple scattering
    float4 cloudMiddleLighting1; // sky fill, local relief, forward phase weight, near sampling
    float4 cloudMiddleLighting2; // scattering order weight, order decay, forward g, backward g
    float4 cloudMiddleDetail0; // enabled, blend, primary lobe width, vertical separation
    float4 cloudMiddleDetail1; // broad amplitude, edge breakup, detail size, erosion
    float4 cloudVariant; // mode; unified height erosion, thin wisps, bottom occlusion
};
bool LegacyCloudMode() { return cloudVariant.x>.5f; }
cbuffer CloudLightingConstants : register(b9)
{
    float4 cloudLightDirection;
    float4 cloudLightColorIntensity;
    float4 cloudAmbientBottom; // w: cloud-only sunset palette strength
    float4 cloudAmbientTop; // w: regional altitude variation enabled
};
// Continuous weather-driven cloud layer. Distances use PirateDX world units.
float2 CloudVolumeBounds();
float CloudVolumeMaxDistance()
{
    float selected=clamp(cloudLodDistanceControls.x,800.0f,3000.0f);
    if(cloudHighDistanceControls.w>0.0f) return selected*(6.0f*cloudHighDistanceControls.w);
    if(!WorldCurvatureEnabled()) return selected;
    float radius=max(curvatureForwardCoverage.w,2800.0f);
    float2 bounds=CloudVolumeBounds();
    if(LegacyCloudMode() && cloudMiddleLayer.x>.5f)
        bounds.y=max(bounds.y,max(cloudMiddleLayer.y,bounds.y+24.0f)+max(cloudMiddleLayer.z,0.0f));
    float vertical=max(abs(cameraPositionTime.y-bounds.x),abs(cameraPositionTime.y-bounds.y));
    float bend=pow(max(radius-70.0f,0.0f),2.0f)/32000.0f+radius*radius/14000.0f;
    float rayReach=length(float2(radius,vertical+bend));
    rayReach*=1.0f+.072f/max(curvatureUpProjectionY.w,.1f);
    // Keep the panel's chosen fraction of the authored range. A higher camera
    // extends support instead of clipping it back to the old 3 km sphere.
    return max(3000.0f,rayReach)*(selected/3000.0f);
}
float CloudVolumeFadeStart()
{
    float selected=clamp(cloudLodDistanceControls.x,800.0f,3000.0f);
    float fraction=clamp(cloudLodDistanceControls.y,0.0f,selected-100.0f)/selected;
    return fraction*CloudVolumeMaxDistance();
}
float2 CloudDistanceLodSplits()
{
    float farSplit=clamp(cloudLodDistanceControls.z,200.0f,CloudVolumeMaxDistance());
    return float2(clamp(cloudDistanceLodControls.x,100.0f,farSplit-100.0f),farSplit);
}
float2 CloudDistanceLodBlend(float distance)
{
    float2 splits=CloudDistanceLodSplits();
    float width=clamp(cloudDistanceLodControls.y,20.0f,min(200.0f,min(splits.x,splits.y-splits.x)));
    return smoothstep(splits-width*.5f,splits+width*.5f,distance.xx);
}
float CloudNoiseLod(float authored)
{
    float bias=clamp(cloudLodDistanceControls.w,-1.0f,2.0f);
    // A resolved view LOD already includes this bias when reused by sunlight.
    return bias==0.0f ? authored : max(authored+bias,0.0f);
}
float CloudCoverageResponse(float coverage)
{
    // Delay the sparse half without introducing another clear interval:
    // input 30% maps to the old 20% response, while 0 and 50% stay fixed.
    // Above 50% the accepted cloudy/storm range remains unchanged.
    coverage = saturate(coverage);
    float sparseResponse = coverage*(1.0f/6.0f + coverage*(5.0f/3.0f));
    return coverage < .50f ? sparseResponse : coverage;
}

float CloudCoveragePresence(float coverage)
{
    return smoothstep(0.0f,0.50f,CloudCoverageResponse(coverage));
}

float2 CloudLayerBounds()
{
    if(!LegacyCloudMode())return float2(volumetricCloudParams1.x,volumetricCloudParams1.x+cloudUnifiedGeometry.x);
    return float2(volumetricCloudParams1.x,
        volumetricCloudParams1.x + max(volumetricCloudParams1.y, 2.0f) * 2.4f);
}

bool StormStructureEnabled()
{
    int flags = (int)(cloudDiagnosticParams.w+.5f);
    int morphology = (int)(cloudRegimeDebugParams.x+.5f);
    return (flags&262144)!=0 && (flags&1024)!=0 && (morphology==0 || morphology==3);
}

bool CloudBankAltitudeEnabled()
{
    int flags = (int)(cloudDiagnosticParams.w+.5f);
    int morphology = (int)(cloudRegimeDebugParams.x+.5f);
    return (flags&2097152)!=0 && (flags&1024)!=0 && morphology!=4 && cloudAmbientTop.w>=.5f;
}

bool StormGrowthEnabled()
{
    // Keep storm lighting/sample budgets while comparing ordinary-depth clouds.
    // View, shadow and emission density queries share this same growth switch.
    return StormStructureEnabled() && (((int)(cloudDiagnosticParams.w+.5f)&4194304)==0);
}

bool CloudBankHeightSpreadEnabled()
{
    return CloudBankAltitudeEnabled() && (((int)(cloudDiagnosticParams.w+.5f)&524288)!=0);
}

float2 CloudVolumeBounds()
{
    if(!LegacyCloudMode())
    {
        float2 bounds=CloudLayerBounds();
        if(cloudVariant.x<-.5f)bounds.y+=1.04f*(bounds.y-bounds.x);
        [branch] if(cloudBrushDomain.w>.5f&&cloudBrushBounds.z>.5f)
            bounds=float2(min(bounds.x,cloudBrushBounds.x),max(bounds.y,cloudBrushBounds.y));
        return bounds;
    }
    float2 bounds = CloudLayerBounds();
    float span = bounds.y-bounds.x;
    // Conservative support only. Actual columns remain weather/noise driven;
    // an enabled trial must not stretch every ordinary cloud into this slab.
    if (StormGrowthEnabled()) bounds.y += span*1.55f;
    if (CloudBankAltitudeEnabled()) bounds.y += span*(CloudBankHeightSpreadEnabled() ? .42f : .30f);
    return bounds;
}

float CloudRainCanopyWeight(ResolvedCloudField weather)
{
    int morphology = (int)(cloudRegimeDebugParams.x+.5f);
    if (((int)(cloudDiagnosticParams.w+.5f)&1024)==0 ||
        (morphology!=0 && morphology!=2)) return 0.0f;
    // The same authoritative field places the whole rain canopy. Dry storm
    // wind alone must not invent a wet deck or change gameplay precipitation.
    // Coverage grows/erodes the layout; it must not rescale its coordinates.
    return smoothstep(.64f,.94f,weather.moisture);
}

float2 CloudColumnBounds(float2 advectedXZ, float3 regime, float canopy,
    out float broadLobe, out float altitudeOffset)
{
    float2 support = CloudLayerBounds();
    float2 column = support;
    broadLobe = .5f;
    altitudeOffset = 0.0f;
    [branch] if (cloudAmbientTop.w >= .5f)
    {
        // A fixed horizontal slice gives continuous, height-independent columns.
        // Both view and light rays use the same mip; no distance-dependent bases.
        // Four broad cells span ~320 units normally, ~800 in a wet canopy.
        // Blend fixed world fields, not their coordinates: x / R(moisture(x))
        // folds and compresses noise along weather-cell contours. Exact dry
        // and fully wet endpoints retain one fetch and their accepted shape.
        float regionalSpan = canopy>=1.0f ? 3200.0f : 1280.0f;
        float4 field = cloudBaseNoise.SampleLevel(cloudNoiseSampler,
            float3(advectedXZ.x/regionalSpan, .37f, advectedXZ.y/regionalSpan), 1.0f);
        [branch] if (canopy>0.0f && canopy<1.0f)
        {
            float4 wetField = cloudBaseNoise.SampleLevel(cloudNoiseSampler,
                float3(advectedXZ.x/3200.0f, .37f, advectedXZ.y/3200.0f), 1.0f);
            field = lerp(field,wetField,canopy);
        }
        float baseVariation = smoothstep(.15f, .75f, field.g);
        float topVariation = smoothstep(.20f, .80f, field.b);
        broadLobe = smoothstep(.22f,.72f,field.r);
        float span = support.y-support.x;
        [branch] if (CloudBankAltitudeEnabled())
        {
            // Reuse the coarse fixed-mip bank field, independent of coverage,
            // camera and view/light LOD. Wet/forced-storm banks keep a low canopy.
            float liftRange = lerp(.30f,.14f,saturate(max(canopy,regime.z)));
            altitudeOffset = span*liftRange*baseVariation;
            [branch] if (CloudBankHeightSpreadEnabled())
            {
                // Independent coarse bank elevations, not a taller cloud body.
                // Fixed scale/slice/LOD avoids locking every crown to its own
                // density core. Low regions keep the accepted baseline height.
                // Only the shared local-Y translation changes: depth, boundary
                // detail, light and emission coordinates remain consistent.
                float4 altitudeField = cloudBaseNoise.SampleLevel(cloudNoiseSampler,
                    float3(advectedXZ.x/4096.0f+.31f,.61f,advectedXZ.y/4096.0f+.73f),1.0f);
                float raisedBank = smoothstep(.35f,.78f,altitudeField.g);
                altitudeOffset += span*.12f*raisedBank;
            }
        }
        float variation = lerp(1.0f, .40f, saturate(regime.y));
        float bottom = support.x + min(40.0f,span*.24f)*baseVariation*variation;
        float top = support.y - span*.25f*(1.0f-topVariation)*variation;
        [branch] if (((int)(cloudDiagnosticParams.w+.5f)&1024)!=0)
        {
            // Different horizontal bands place low and raised cloud banks.
            // G/R still describe the broad mass/layout; B (8 cells) lifts
            // whole columns and A (16 cells) varies their crowns independently.
            // Unlike the old 40-unit cap, this uses the available layer depth;
            // a wet deck no longer suppresses almost all altitude variation.
            float elevation = smoothstep(.18f,.68f,field.b);
            float crown = smoothstep(.14f,.68f,field.a);
            float baseFraction = lerp(.015f,lerp(.34f,.27f,canopy),elevation);
            float topFraction = lerp(lerp(.78f,.84f,canopy),
                lerp(.96f,.98f,canopy),crown);
            bottom = support.x+span*baseFraction;
            top = support.x+span*topFraction;
        }
        // All variants stay inside support; the candidate depth is >= .44*span
        // (>= .57 in a full wet canopy). Share these bounds with light rays.
        column = float2(bottom,top);
    }
    return column;
}


float UnifiedCloudHighAltitude(float originalAltitude)
{
    return max(originalAltitude,CloudVolumeBounds().y+40.0f);
}
)CVOLUME"
R"CVOLUME(float SampleTowerCumulus(float2 uv,float height,float depth,ResolvedCloudField weather,
    float wet,float footprint,float2 lodOverride,float distanceWeight,float2 cameraOffset,
    out float4 structure,out float4 reliefSample)
{
    structure=0;reliefSample=0;
    float2 wind=LowCloudWindDirection();
    if(height<.09f)return 0.0f;
    float4 group=CloudGroupDomain(uv.x/.68f,uv.y/.68f,weather.coverage,wind.x,wind.y);
    float groupGrowth=0.f;
    bool fogBudget=((uint)sunsetQualityParams.z&64u)!=0u && atmosphereSkyParams3.x>.07f &&
        cloudDiagnosticParams.x<.5f && cloudRegimeDebugParams.x<.5f;
    bool metricBudget=cloudDistanceLodControls.z>.5f && cloudHighDistanceControls.w>0.f &&
        cloudBrushDomain.w<.5f && cloudDiagnosticParams.x<.5f && cloudRegimeDebugParams.x<.5f;
    bool supportBudget=fogBudget || metricBudget;
    [branch] if(group.w>0.f || !supportBudget) {
        groupGrowth=saturate(TowerCumulusDevelopment(weather.moisture,weather.convection,weather.instability,group.z)+TowerThermalChange(group.z,cameraPositionTime.w*cloudMaterialShape0.z));
        group.w*=CloudGroupVisibility(height,groupGrowth,group.z);
        if(abs(group.y)>.35f+.024f*cloudMaterialShape0.w || height<.105f+.053f*group.z-.080f*cloudMaterialShape0.w)group.w=0.0f;
        [branch] if(supportBudget && group.w>0.f) {
            // The last nonzero shell is at lobe radius sqrt(1.47).
            // Above h=.76 only the cap can reach a sample, even with
            // full local growth. Expand its three axes by all UNORM warp
            // and the complete possible height-dependent horizontal lean.
            float breakup=abs(cloudMaterialShape0.w);
            float growthHeight=1.13f+.59f*groupGrowth+.21f*group.z;
            float lowH=(height-.081f*breakup-.105f-.053f*group.z)/growthHeight;
            // A constituent lobe can contribute only inside its radius
            // scaled by sqrt(1.47). Enclose the shelf, western tower and
            // eastern tail separately, including every material displacement.
            [branch] if(metricBudget && lowH<=.76f) {
                float hPad=.081f*breakup/growthHeight;
                float hMid=clamp(lowH+hPad,0.f,1.04f);
                float lean=.036f+.04f*groupGrowth;
                float x=group.x-lean*hMid*hMid;
                float xPad=.028f*breakup+2.08f*lean*hPad+.0002f;
                float zPad=.024f*breakup+.0002f;
                bool shelf=lowH<=.337f && abs(group.y)<=.347f+zPad;
                bool western=x>=-.395f-xPad && x<=.153f+xPad &&
                    group.y>=-.234f-zPad && group.y<=.305f+zPad;
                bool eastern=lowH<=.653f+.10f*groupGrowth && x>=-.060f-xPad && x<=.428f+xPad &&
                    group.y>=-.169f-zPad && group.y<=.218f+zPad;
                if(!(shelf || western || eastern))group.w=0.f;
            }
            if(lowH>.76f && (lowH>.56f+.10f*group.z+.29f*1.215f ||
                group.x<-.153f-.157f*1.215f-.028f*breakup ||
                group.x>-.153f+.157f*1.215f+.028f*breakup+.083f ||
                group.y<-.032f-.129f*1.215f-.024f*breakup ||
                group.y>-.032f+.129f*1.215f+.024f*breakup+.066f))group.w=0.f;
        }
    }
    float4 cell=0.0f;
    [branch] if(height<1.0f)cell=TowerCumulusDomain(uv.x/.68f,uv.y/.68f,weather.coverage,wind.x,wind.y);
    bool local=cell.w>0.0f && abs(cell.x)<=.48f && abs(cell.y)<=.48f;
    [branch] if(supportBudget && !local && group.w<=0.f)return 0.f;
    float development=saturate(TowerCumulusDevelopment(weather.moisture,weather.convection,weather.instability,cell.z)+TowerThermalChange(cell.z,cameraPositionTime.w*cloudMaterialShape0.z));
    float plumes=metricBudget ? smoothstep(129600.f,705600.f,dot(cameraOffset,cameraOffset))*
            (1.f-smoothstep(.13f,.67f,atmosphereSkyParams3.y))*saturate(cloudMaterialShape0.w) : 0.f;
    local=local && TowerMayContain(cell.y,height,development,cell.z,cloudMaterialShape0.w,plumes);
    if(!local && group.w<=0.0f)return 0.0f;
    float relief=0.0f,erosion=0.0f,groupRelief=0.0f;float3 warp=0.0f,groupWarp=0.0f;
    float lod=0.0f,detailLod=0.0f;
    // The raw-body diagnostic isolates the macro silhouette and the C++ proxy
    // samples these two projections at mip zero for near-contact queries.
    [branch] if((((int)(cloudDiagnosticParams.w+.5f))&512)==0)
    {
        float phase=cameraPositionTime.w*cloudMaterialShape0.z;
        float detailSize=cloudMaterialShape1.w;
        float coarseFootprint=footprint*256.0f*2.4f/cloudUnifiedGeometry.y;
        lod=lodOverride.x>=0.0f?lodOverride.x:CloudNoiseLod(log2(max(1.0f,coarseFootprint)));
        detailLod=lodOverride.y>=0.0f?lodOverride.y:CloudNoiseLod(log2(max(1.0f,
            footprint*256.0f*7.0f/(cloudUnifiedGeometry.y*detailSize))));
        float y=height*depth/cloudUnifiedGeometry.y;
        float4 broad=cloudHeightNoise.SampleLevel(cloudNoiseSampler,
            uv*1.7f+y*float2(.73f,-1.31f),lod);
        float4 curl=cloudHeightNoise.SampleLevel(cloudNoiseSampler,
            float2(uv.y*2.6f+uv.x*.51f-y*1.77f,uv.x*-2.4f+y*1.58f)+float2(.39f,.72f),lod);
        float4 fine=cloudPlaneNoise.SampleLevel(cloudNoiseSampler,
            (uv*4.6f+y*float2(-2.2f,3.1f))/detailSize+phase*float2(.0013f,-.0017f),detailLod);
        float upper=smoothstep(.12f,.48f,(height-(.095f+.052f*cell.z))/lerp(.30f,.79f,development));
        float3 displacement=float3((broad.x-.5f)*.073f+(curl.y-.5f)*.052f,
            (broad.w-.5f)*.061f+(curl.x-.5f)*.046f,(broad.y-.5f)*.098f+(curl.z-.5f)*.061f)*cloudMaterialShape0.w;
        warp=displacement*upper;
        float groupUpper=smoothstep(.11f,.44f,height);
        groupWarp=displacement*groupUpper;
        groupRelief=((broad.z-.5f)*.67f+(curl.w-.5f)*.73f*groupUpper)*cloudMaterialShape0.w;
        relief=((broad.z-.5f)*.67f+(curl.w-.5f)*.73f*upper)*cloudMaterialShape0.w;
        erosion=max(.55f+cloudMaterialShape1.x-fine.w,0.0f)*.49f*cloudMaterialShape1.y;
    }
    float body=0.0f;
    [branch] if(local)body=LocalCloudPlumes(cell.x+warp.x,cell.y+warp.y,height+warp.z,
        development,cell.z,relief,erosion,plumes)*cell.w;
    [branch] if(group.w>0.0f)
    {
        float regional=CloudGroupPlumes(group.x+.43f*groupWarp.x,group.y+.43f*groupWarp.y,
            height+groupWarp.z,groupGrowth,group.z,groupRelief,erosion,plumes)*group.w;
        if(regional>body){body=regional;cell.z=group.z;development=groupGrowth;}
    }
    structure=float4(float3(cell.z,development,saturate(height))*body,body);
    // Negative canopy distance identifies a natural tower. Painted bands and
    // the continuous wet layer have nonnegative distances, including zero.
    reliefSample=float4(body*depth*.12f,lod,detailLod,-1.0f);
    return body*lerp(.55f,.95f,weather.moisture)*volumetricCloudParams0.z*
        cloudMaterialShape1.z*distanceWeight;
}
)CVOLUME"
R"CVOLUME(float SampleUnifiedCloudBandDensity(float3 p,float footprint,float2 lodOverride,
    float2 bounds,float painted,float2 layoutPhase,float distanceWeight,float4 ink,
    out float height,out float4 structure,out float4 reliefSample)
{
    height=(p.y-bounds.x)/(bounds.y-bounds.x);structure=0;reliefSample=0;
    bool towers=cloudVariant.x<-.5f && painted==0.0f;
    if(height<=0||height>=(towers?2.04f:1.0f))return 0;
    ResolvedCloudField weather=ResolveAuthoritativeCloudField(p.xz);
    if(painted>0.0f){weather.coverage=painted;weather.cloudMass=painted;}
    float coverage=CloudCoverageResponse(weather.coverage*.90f);
    float presence=smoothstep(0.0f,.50f,coverage);
    if(presence<=0 || weather.cloudMass<.001f) return 0;
    float wet=smoothstep(cloudUnifiedHumidity.x,cloudUnifiedHumidity.y,weather.moisture);
    float2 uv=(p.xz-lowCloudWindParams.xy*56.0f)/cloudUnifiedGeometry.y+layoutPhase;
    // Paint keeps its authored band and ink. At high humidity retain the
    // existing continuous deck between the embedded natural towers.
    bool budgetTower=towers && cloudDistanceLodControls.z>.5f && cloudHighDistanceControls.w>0.0f &&
        cloudDiagnosticParams.x<.5f && cloudRegimeDebugParams.x<.5f && cloudRegimeDebugParams.y>=0.0f;
    float towerDensity=0.0f;
    float4 towerStructure=0.0f,towerRelief=0.0f;
    [branch] if(towers)
    {
        towerDensity=SampleTowerCumulus(uv,height,bounds.y-bounds.x,weather,wet,footprint,
            lodOverride,distanceWeight,p.xz-cameraPositionTime.xz,towerStructure,towerRelief);
        if(wet<=0.0f||height>=1.0f){height=saturate(height);structure=towerStructure;reliefSample=towerRelief;return towerDensity;}
        [branch] if(budgetTower) {
            // Both maps are UNORM. Bound TowerMoistShelf over every possible
            // map value, then pad the two endpoints against float rounding.
            float energy=smoothstep(.22f,.90f,.76f*weather.convection+.24f*weather.instability);
            float bottom=wet*(.034f+.016f*(1.0f-energy));
            float top=wet*(.114f+.016f*(1.0f-energy))+lerp(1.0f,.945f-.39f*energy,wet);
            if(height<bottom-.0001f || height>top+.0001f) {
                // UnifiedCloudShape is zero outside its normalized height.
                // With zero tower density the first shadow node reads zero
                // relief.x as in the original; view rays discard that node.
                if(towerDensity>0.0f){structure=towerStructure;reliefSample=towerRelief;}
                return towerDensity;
            }
        }
    }
    float frequency=1.0f,stretch=1.0f;
    float2 wind=LowCloudWindDirection();
    [branch] if(ink.x+ink.y+ink.z+ink.w>0.0f)
    {
        frequency=CloudInkValue(ink,1.0f,.85f,1.40f,.95f,.72f);
        stretch=CloudInkValue(ink,1.0f,1.0f,1.20f,5.0f,1.0f);
        float2 axes=float2(dot(uv,wind)/stretch,dot(uv,float2(-wind.y,wind.x))*sqrt(stretch))*frequency;
        uv=wind*axes.x+float2(-wind.y,wind.x)*axes.y;
    }
    // Fixed world coordinates for view and light. Only the footprint changes mip.
    float lod=lodOverride.x>=0 ? lodOverride.x : CloudNoiseLod(max(0.0f,log2(max(footprint*256.0f*frequency*sqrt(stretch)/cloudUnifiedGeometry.y,1.0f))));
    float4 plane=cloudPlaneNoise.SampleLevel(cloudNoiseSampler,uv,lod);
    float4 elevation=cloudHeightNoise.SampleLevel(cloudNoiseSampler,uv,lod);
    // Painted coverage must establish support even in a natural noise gap.
    plane.xy=max(plane.xy,painted);
    float4 resolvedShelf=0;
    [branch] if(budgetTower) {
        resolvedShelf=TowerMoistShelf(height,weather.coverage,wet,weather.convection,weather.instability,plane,elevation);
        bool outside=resolvedShelf.x<=0.0f || resolvedShelf.x>=1.0f;
        // In [0,1] each shape profile's saturated density and envelope
        // are at most one. With no brush ink or negative density scale, the
        // remaining nonnegative factors give an upper bound on the wet sheet.
        float shelfMaximum=max(1.0f,cloudUnifiedShape.x)*lerp(1.0f,.62f,wet)*presence*saturate(weather.cloudMass)*
            max(volumetricCloudParams0.z,0.0f)*cloudMaterialShape1.z*distanceWeight*wet*resolvedShelf.y;
        bool towerDominates=cloudVariant.z>=0.0f && cloudVariant.z<=1.0f && cloudMaterialShape1.z>=0.0f &&
            towerDensity>shelfMaximum*1.0001f+.000001f;
        // A zero coverage multiplier erases the entire continuous layer.
        // Keep the original nearest shadow node's relief even if its mass
        // is zero: CloudLightOpticalDepth uses it for the lighting slope.
        bool unusedEmptyRelief=lodOverride.x<0.f && atmosphereSkyParams3.x>.07f &&
            ((uint)sunsetQualityParams.z&64u)!=0u && cloudBrushDomain.w<.5f;
        if(outside || towerDominates || (resolvedShelf.y==0.0f && (towerDensity>0.0f || unusedEmptyRelief))) {
            if(towerDensity>0.0f){structure=towerStructure;reliefSample=towerRelief;}
            return towerDensity;
        }
    }
    // Reuse the two existing detail reads. Anisotropic wind-space projections
    // and different drift velocities form/dissolve strands inside the shell;
    // the broad cloud body and weather coverage keep their original advection.
    float detailSize=clamp(cloudMaterialShape1.w,.25f,4.0f);
    detailSize*=CloudInkValue(ink,1.0f,.90f,.60f,.50f,1.20f);
    float2 detailUv=float2(dot(uv,wind),dot(uv,float2(-wind.y,wind.x)))/detailSize;
    float vertical=(p.y-bounds.x)/(cloudUnifiedGeometry.y*detailSize);
    float phase=cameraPositionTime.w*clamp(cloudMaterialShape0.z,0.0f,3.0f);
    // Six bounds the two projection Jacobians. Size affects footprint as well
    // as UVs; nearest sunlight reuses the view's already resolved detail mip.
    float detailLod=lodOverride.y>=0 ? lodOverride.y : CloudNoiseLod(max(0.0f,
        log2(max(footprint*1536.0f*frequency*sqrt(stretch)/(cloudUnifiedGeometry.y*detailSize),1.0f))));
    float4 detailA=cloudPlaneNoise.SampleLevel(cloudNoiseSampler,
        detailUv*float2(1.25f,4.5f)+vertical*float2(1.7f,-2.1f)+float2(.17f,.43f)+
        phase*float2(.0035f,-.0021f),detailLod);
    float4 detailB=cloudPlaneNoise.SampleLevel(cloudNoiseSampler,
        detailUv*float2(2.0f,3.5f)+vertical*float2(-2.3f,1.3f)+float2(.61f,.11f)+
        phase*float2(-.0027f,.0039f),detailLod);
    float4 detail=saturate((detailA+detailB-1.0f)*.8f+.5f);
    float4 geometry=cloudUnifiedGeometry;geometry.x=bounds.y-bounds.x;
    float bandHeight=height,shelfWeight=1.0f;
    [branch] if(towers)
    {
        if(!budgetTower)
            resolvedShelf=TowerMoistShelf(height,weather.coverage,wet,weather.convection,weather.instability,plane,elevation);
        bandHeight=resolvedShelf.x;shelfWeight=resolvedShelf.y;
    }
    float body=CloudInkShape(bandHeight,coverage,weather.moisture,plane,elevation,detail,
        geometry,cloudUnifiedHumidity,cloudUnifiedShape,cloudMaterialShape0,cloudMaterialShape1,cloudVariant,ink);
    float opticalDensity=max(volumetricCloudParams0.z,painted*.65f);
    float density=body*presence*saturate(weather.cloudMass)*opticalDensity*cloudMaterialShape1.z*distanceWeight*
        CloudInkValue(ink,1.0f,1.0f,.60f,.38f,1.25f);
    structure=float4(float3(plane.x,wet,height)*body,body);
    if((int)(cloudDiagnosticParams.x+.5f)==8)structure=float4(float3(plane.z,plane.w,body)*body,body);
    reliefSample=float4(body*geometry.x*.12f,lod,detailLod,(1-height)*geometry.x*wet);
    [branch] if(towers)
    {
        density*=wet*shelfWeight;
        if(towerDensity>density){structure=towerStructure;reliefSample=towerRelief;return towerDensity;}
    }
    return max(density,0.0f);
}
float SampleUnifiedCloudDensity(float3 p,float footprint,float2 lodOverride,float fineOverride,bool allowLayoutSkip,
    out float height,out float4 structure,out float4 reliefSample,out float altitudeOffset,out float fineWeight)
{
    height=0;structure=0;reliefSample=0;altitudeOffset=0;fineWeight=1;
    if(volumetricCloudParams0.x<.0001f||cloudRegimeDebugParams.x==4.0f)return 0;
    float2 totalBounds=CloudVolumeBounds();
    if(p.y<=totalBounds.x||p.y>=totalBounds.y)return 0;
    float distance=length(p-cameraPositionTime.xyz),maxDistance=CloudVolumeMaxDistance();
    if(distance>=maxDistance)return 0;
    float distanceWeight=1.0f-smoothstep(CloudVolumeFadeStart(),maxDistance,distance);
    float2 naturalBounds=CloudLayerBounds();
    float naturalDensity=SampleUnifiedCloudBandDensity(p,footprint,lodOverride,naturalBounds,0.0f,0.0f,
        distanceWeight,0.0f,height,structure,reliefSample);
    [branch] if(cloudBrushDomain.w<.5f)return naturalDensity;
    float erase=1.0f,paintDensity=0.0f,paintHeight=0.0f;
    float4 paintStructure=0.0f,paintRelief=0.0f;
    // A texture array keeps independent height bands separate. Do not unroll
    // their density/light queries into eight copies of the noise program.
    [loop] for(int layer=0;layer<8;++layer)
    {
        float4 band=cloudBrushLayers[layer];
        if(band.w<.5f)continue;
        float h=(p.y-band.x)/band.y;
        if(h<=0.0f||h>=1.0f)continue;
        float brush=CloudBrushLayerAt(p.xz,layer);
        float feather=smoothstep(0.0f,.12f,h)*(1.0f-smoothstep(.88f,1.0f,h));
        erase=min(erase,1.0f+min(brush,0.0f)*feather);
        if(brush<=0.0f)continue;
        float localHeight;float4 localStructure,localRelief;
        float density=SampleUnifiedCloudBandDensity(p,footprint,lodOverride,float2(band.x,band.x+band.y),brush,
            float2(.37f,.61f)*float(layer+1),distanceWeight,CloudBrushInkAt(p.xz,layer),localHeight,localStructure,localRelief);
        paintDensity+=density;paintHeight+=localHeight*density;
        paintStructure+=localStructure*density;paintRelief+=localRelief*density;
    }
    naturalDensity*=erase;
    if(paintDensity>naturalDensity)
    {
        height=paintHeight/paintDensity;structure=paintStructure/paintDensity;
        reliefSample=paintRelief/paintDensity; // Authored bands already use physical world height.
    }
    return max(naturalDensity,paintDensity);
}
float SampleLegacyCloudDensity(float3 p, float footprint, float2 lodOverride, float fineOverride, bool allowLayoutSkip,
    out float height, out float4 structure, out float4 reliefSample, out float altitudeOffset, out float fineWeight)
{
)CVOLUME"
R"CVOLUME(    float2 bounds = CloudVolumeBounds();
    height = (p.y - bounds.x) / (bounds.y - bounds.x);
    structure = 0.0f;
    reliefSample = 0.0f;
    altitudeOffset = 0.0f;
    fineWeight = 0.0f;
    if (height <= 0.0f || height >= 1.0f || volumetricCloudParams0.x < 0.0001f)
        return 0.0f;
    // Reject support known to be zero before weather reads, without adding a
    // square root to weather-empty samples. The extra metre on the squared
    // sphere keeps float dot/length rounding safely outside the chosen fade.
    float3 cameraOffset = p-cameraPositionTime.xyz;
    float maxDistance=CloudVolumeMaxDistance();
    float conservativeRadius=maxDistance+1.0f;
    if (any(abs(cameraOffset)>=maxDistance) ||
        dot(cameraOffset,cameraOffset)>=conservativeRadius*conservativeRadius) return 0.0f;
    ResolvedCloudField weather = ResolveAuthoritativeCloudField(p.xz);
    // A small coverage-only reduction across the low family. Keep the shared
    // weather, cloud mass, column heights and high cirrus response unchanged.
    float coverageResponse = CloudCoverageResponse(weather.coverage*.90f);
    float coveragePresence = smoothstep(0.0f,0.50f,coverageResponse);
    bool developedShape = ((int)(cloudDiagnosticParams.w+.5f)&1024)!=0;
    if (coveragePresence <= 0.0f) return 0.0f;
    int regime = (int)(cloudRegimeDebugParams.x + 0.5f);
    if (regime == 4) return 0.0f;
    if (regime == 1 || regime == 5) weather.regime = float3(1,0,0);
    if (regime == 2) weather.regime = float3(0,1,0);
    if (regime == 3) weather.regime = float3(0,0,1);
    if (weather.coverage < 0.001f || weather.cloudMass < 0.001f) return 0.0f;
    float canopy = CloudRainCanopyWeight(weather);

    // Only wet rain/storm regions extend beyond the ordinary cloud range.
    // Use the same continuous field for view and shadow queries, not billboards
    // or a second set of cloud identities. Fade density before Beer integration.
    float cameraDistance = length(cameraOffset);
    float2 distanceLod=CloudDistanceLodBlend(cameraDistance);
    float distanceBias=.75f*distanceLod.x+1.25f*distanceLod.y;
    fineWeight=fineOverride>=0.0f ? fineOverride : (1.0f-.5f*distanceLod.x)*(1.0f-distanceLod.y);
    bool continuousDistance = ((int)(cloudDiagnosticParams.w+.5f)&4096)!=0;
    // Continuous mode bypasses legacy density-family and wet-weather admission
    // transitions. The shared distance-tier detail filtering still applies.
    float distantBlend = continuousDistance ? 0.0f : smoothstep(1100.0f,1700.0f,cameraDistance);
    float weatherBank = max(smoothstep(.48f,.82f,weather.moisture),
        smoothstep(.16f,.50f,weather.convection));
    if (!developedShape) weatherBank *= smoothstep(.38f,.72f,weather.coverage);
    float fadeStart=CloudVolumeFadeStart();
    float distanceWeight = lerp(1.0f,weatherBank,smoothstep(1100.0f,1400.0f,cameraDistance)) *
        (1.0f-smoothstep(fadeStart,maxDistance,cameraDistance));
    if (continuousDistance) distanceWeight = 1.0f-smoothstep(fadeStart,maxDistance,cameraDistance);
    if (distanceWeight <= .0001f) return 0.0f;

    float2 advectedXZ = p.xz-lowCloudWindParams.xy*56.0f;
    float broadLobe;
    float2 column = CloudColumnBounds(advectedXZ,weather.regime,canopy,broadLobe,altitudeOffset);
    // Translate the existing vertical profile AND its noise coordinates.
    // This local copy leaves world distance, view depth and history untouched;
    // column depth, erosion and cloud formation retain the accepted formulas.
    p.y -= altitudeOffset;
    float ordinaryDepth = column.y-column.x;
    float stormGrowth = 0.0f;
    [branch] if (StormGrowthEnabled())
    {
        // A continuous wet/unstable weather mask selects the system. A world
        // noise slice varies the tops within it; no camera-centred sphere,
        // cylinder, billboard, or separate CPU weather identity is introduced.
        float energy = weather.convection*.62f+weather.instability*.38f;
        stormGrowth = smoothstep(.58f,.88f,weather.moisture)*
            smoothstep(.22f,.64f,energy)*smoothstep(.40f,.78f,weather.coverage);
        [branch] if (stormGrowth>.0001f)
        {
            float4 towers = cloudBaseNoise.SampleLevel(cloudNoiseSampler,
                float3(advectedXZ.x/1800.0f,.63f,advectedXZ.y/1800.0f),1.0f);
            float topVariation = smoothstep(.18f,.78f,towers.b*.65f+towers.a*.35f);
            // Wet, fully developed storms must not turn 112/225-unit noise
            // into a 1.20-span peak-to-valley range. Keep the sustained body,
            // but let broader 450/225-unit cells place a gentler crown.
            // Moisture is explicit so forced-storm inspection is also covered.
            float wetCrown = smoothstep(.64f,.94f,weather.moisture)*stormGrowth;
            float broadTopVariation = smoothstep(.18f,.78f,towers.g*.75f+towers.b*.25f);
            topVariation = lerp(topVariation,broadTopVariation,wetCrown);
            float crownRange = lerp(1.20f,.60f,wetCrown);
            float span = CloudLayerBounds().y-CloudLayerBounds().x;
            column.y += span*stormGrowth*(.35f+crownRange*topVariation);
        }
    }
    float columnDepth = column.y-column.x;
    height = (p.y-column.x)/columnDepth;
    if (height <= 0.0f || height >= 1.0f) return 0.0f;
    // Trace-only trial: allowLayoutSkip is a literal false in every native
    // entry, so FXC removes this entire gate from full-resolution rendering.
    // The developed regional layout caps interior both before and
    // after the lobe displacement. Only boundary alpha can expand it again.
    // Its UNORM sample and filtered .075/.070 amplitudes give this upper
    // bound; retain the full curl support plus a conservative float margin.
    // Out-of-domain inputs and all diagnostic views keep the original path.
    [branch] if (allowLayoutSkip && (((int)(cloudDiagnosticParams.w+.5f)&16)!=0) && developedShape &&
        cloudDiagnosticParams.x==0.0f && cloudRegimeDebugParams.x==0.0f &&
        cloudAmbientTop.w>=.5f && columnDepth>=1.0f && columnDepth<=8192.0f &&
        height>0.0f && height<1.0f &&
        all(float4(coverageResponse,broadLobe,canopy,cloudMaterialShape0.w)>=0.0f) &&
        all(float4(coverageResponse,broadLobe,canopy,cloudMaterialShape0.w)<=float4(1,1,1,2)))
    {
        float emptyLayoutDepth = .08f*coverageResponse+(broadLobe-(1.0f-coverageResponse))*.35f;
        float maximumBoundaryExpansion = .075f*max(1.0f,cloudMaterialShape0.w)+.0001f;
        // Zero-density view queries discard relief; sunlight reads only x,
        // which was also zero on the original non-positive-interior path.
        // Keep height/altitudeOffset above and initialized structure/relief.x.
        if (emptyLayoutDepth < -maximumBoundaryExpansion) return 0.0f;
    }

    // Move/stretch the existing density together with its height profile.
    // This prevents raising the base from simply slicing through old clouds.
    float2 ordinaryBounds = CloudLayerBounds();
    float verticalScale = (ordinaryBounds.y-ordinaryBounds.x)/columnDepth;
    footprint *= stormGrowth>0.0f ? max(verticalScale,1.0f) : verticalScale;
    float3 q = float3(advectedXZ.x,p.y,advectedXZ.y);
    if (cloudAmbientTop.w >= .5f)
        q.y = lerp(ordinaryBounds.x+height*(ordinaryBounds.y-ordinaryBounds.x),p.y,stormGrowth);
    q.xz += LowCloudWindDirection() * (p.y-column.x) * weather.regime.z * 0.22f;
    // One tile spans 640 units; its four broad cells span ~160 units each.
    float baseLod = max(0.0f, log2(max(footprint * (64.0f/640.0f), 1.0f)));
    if (lodOverride.x >= 0.0f) baseLod = lodOverride.x;
    else baseLod = CloudNoiseLod(baseLod+distanceBias);
    baseLod = max(baseLod,distantBlend);
    // Broad wet-weather masses span ~576 units instead of ~160; vertical
    // development and the independent 24/12-unit boundary bands keep detail.
    // Scale about advected world coordinates, never about the moving camera.
    // Smaller upright cells below, spreading anvil-like shoulders aloft. Keep
    // the optional legacy growth response at both fixed canopy endpoints.
    float stormScale = lerp(1.8f,3.8f,smoothstep(.60f,.90f,height));
    float dryScale = lerp(1.0f,stormScale,stormGrowth);
    float wetScale = lerp(3.6f,stormScale,stormGrowth);
    float horizontalScale = canopy>=1.0f ? wetScale : dryScale;
    // Two fixed world fields avoid folding the layout at weather boundaries.
    // The trial broadens only the main shape in ordinary cloudy regions.
    // Column heights, optical density and independent fine bands stay separate.
    float mediumWeight = 0.0f;
    [branch] if (developedShape && cloudMaterialLightning.z>.5f && regime==0 &&
        canopy==0.0f && stormGrowth==0.0f)
    {
        float rainOrFog = max(atmosphereSkyParams3.x,max(atmosphereSkyParams3.y,
            ResolveRainField(weather).precipitation));
        float pressure = max(weather.convection,saturate(volumetricCloudParams0.w));
        mediumWeight = smoothstep(.28f,.42f,weather.coverage)*
            (1.0f-smoothstep(.68f,.80f,weather.coverage))*
            (1.0f-smoothstep(.42f,.56f,weather.moisture))*
            (1.0f-smoothstep(0.0f,.20f,pressure))*
            (1.0f-smoothstep(0.0f,.08f,rainOrFog));
    }
    // Full endpoints replace the existing fetch; only transition regions need
    // both fields. Preserve the old LOD because the vertical frequency is fixed.
    float primaryScale = mediumWeight>=1.0f ? 1.4f : horizontalScale;
    float3 shapeUv = float3(q.x/primaryScale,q.y,q.z/primaryScale)/640.0f;
    float4 shape = cloudBaseNoise.SampleLevel(cloudNoiseSampler, shapeUv, baseLod);
    [branch] if (mediumWeight>0.0f && mediumWeight<1.0f)
    {
        float3 mediumUv = float3(q.x/1.4f,q.y,q.z/1.4f)/640.0f;
        float4 mediumShape = cloudBaseNoise.SampleLevel(cloudNoiseSampler,mediumUv,baseLod);
        shape = lerp(shape,mediumShape,mediumWeight);
    }
    [branch] if (canopy>0.0f && canopy<1.0f && stormGrowth<1.0f)
    {
        // The same LOD in view and light queries preserves their agreement.
        // Do not rescale noise coordinates by the varying canopy weight.
        float3 wetUv = float3(q.x/wetScale,q.y,q.z/wetScale)/640.0f;
        float4 wetShape = cloudBaseNoise.SampleLevel(cloudNoiseSampler,wetUv,baseLod);
        shape = lerp(shape,wetShape,canopy);
    }
    float lowFbm = dot(shape.gba, float3(.625f,.25f,.125f));
    float base = saturate((shape.r - (1.0f-lowFbm)*.32f) / .68f);
    // Signed, nested bands shape the actual volume before coverage/profile.
    // Existing channels span ~160/80/40 units. Fade each signed band by
    // sample footprint, not world distance; no residual mip-mean bias.
    float middle = (shape.b-shape.g)*(1.0f-smoothstep(1.0f,3.0f,baseLod));
    float small = (shape.a-shape.b)*(1.0f-smoothstep(0.0f,2.0f,baseLod));
    base = saturate(base + middle*.24f + small*.08f);
    [branch] if (cloudMaterialShape0.x != 0.0f || cloudMaterialShape0.y != 1.0f)
    {
        // Bias moves the spatial isosurface; contrast expands around its
        // midpoint. Neutral controls retain the accepted expression above.
        base = saturate((base-cloudMaterialShape0.x-.5f)*cloudMaterialShape0.y+.5f);
    }
    float h = height;
    // Coverage controls both optical density and occupied sky area. Apply the
    // same delayed response before extracting the density isosurface.
    float shapeCoverage = coverageResponse * (developedShape ? 1.0f : coveragePresence);
    float threshold = 1.0f - saturate(
        shapeCoverage * .86f + weather.regime.y*.12f*(developedShape ? shapeCoverage : coveragePresence));
    // A noise-displaced layer boundary, followed by a bounded interior
    // density ramp. This is an implicit volume, NOT a safe sphere-trace SDF.
    // Cloud types retain different layer depth and vertical development.
    float middleHeight = dot(weather.regime,float3(.38f,.23f,.50f));
    float halfDepth = dot(weather.regime,float3(.09f,.055f,.14f));
    float displacement = dot(weather.regime,float3(.75f,.35f,.90f));
    float upperSide = smoothstep(middleHeight-.06f,middleHeight+.06f,h);
    float boundaryNoise = (.5f-base)*displacement*lerp(.55f,1.0f,upperSide);
    float weatherOffset = (threshold-.5f)*.32f;
    float interior = halfDepth-abs(h-middleHeight)-boundaryNoise-weatherOffset;
    float canopyDepth = 0.0f;
    float organizationDepth = 1.0f;
    [branch] if (developedShape)
    {
        // Separate the condensation base, cloud-type crown and lateral mass.
        // Regional columns supply height differences between banks; rounded
        // underside lobes break up each bank's own base at the middle scale.
        // Convection grows upward and narrows aloft; dry decks stay shallower.
        // These are implicit boundary depths, never safe sphere-trace steps.
        float bottomHeight = dot(weather.regime,float3(.16f,.15f,.14f));
        float topHeight = dot(weather.regime,float3(.61f,.36f,.72f));
        float bottomDisplacement = dot(weather.regime,float3(.14f,.11f,.17f));
        float topDisplacement = dot(weather.regime,float3(.32f,.13f,.31f));
        // A connected deep canopy with large hanging lobes. The independent
        // horizontal slice displaces the underside in coherent ~800-unit
        // regions; the 3D body adds smaller folds within those main masses.
        // Keep every boundary inside the existing conservative support slab.
        bottomHeight = lerp(bottomHeight,.17f+(1.0f-broadLobe)*.13f,canopy);
        topHeight = lerp(topHeight,.70f+broadLobe*.08f,canopy);
        bottomDisplacement = lerp(bottomDisplacement,.28f,canopy);
        topDisplacement = lerp(topDisplacement,.14f,canopy);
        float baseScale = ordinaryDepth/columnDepth;
        bottomHeight *= baseScale;
        bottomDisplacement *= baseScale;
        // Recede only the storm crown's soft boundary. Keep the column and
        // noise coordinates intact so this trial does not rescale cloud detail.
)CVOLUME"
R"CVOLUME(        bool trimStormTop = ((int)(cloudDiagnosticParams.w+.5f)&1048576)!=0;
        topHeight = lerp(topHeight,trimStormTop ? .82f : .88f,stormGrowth);
        topDisplacement = lerp(topDisplacement,.24f,stormGrowth);
        float crownTaper = smoothstep(.40f,.90f,h)*weather.regime.z*.10f*(1.0f-canopy);
        float lateralDepth = .075f*coverageResponse+(base-threshold-crownTaper)*.65f;
        lateralDepth = lerp(lateralDepth,.12f*coverageResponse+(base-threshold)*.32f,canopy);
        // The existing G/B cellular bands describe rounded hanging volumes,
        // independently of the coverage threshold and the broad layout R.
        // Keep their signed detail filtered with the same query LOD as the body.
        float undersideLobe = smoothstep(.14f,.72f,dot(shape.gb,float2(.70f,.30f)));
        float bottomWarp = (undersideLobe-.5f)*bottomDisplacement+(base-.5f)*.04f;
        float bottomDepth = h-bottomHeight+bottomWarp-
            max(weatherOffset,0.0f)*.35f;
        float topDepth = topHeight-h+(base-.5f)*topDisplacement-weatherOffset*.50f;
        interior = min(lateralDepth,min(bottomDepth,topDepth));
        // Coverage moves a spatial isosurface across persistent large cells.
        // Different cells emerge at different amounts; surviving cores retain
        // their optical density instead of the whole sky becoming transparent.
        float layoutLobe = cloudAmbientTop.w>=.5f ? broadLobe : base;
        float layoutDepth = .08f*coverageResponse+(layoutLobe-(1.0f-coverageResponse))*.35f;
        organizationDepth = layoutDepth;
        interior = min(interior,layoutDepth);
        canopyDepth = canopy*max(topHeight-bottomHeight,0.0f)*columnDepth;
        upperSide = smoothstep(bottomHeight+.06f,bottomHeight+.24f,h);
    }
    float lobeStrength = cloudMaterialShape0.z*fineWeight;
    // Lobes and boundary curls can both extend an initially empty sample.
    // Retain the original support at neutral values and grow it for either
    // enlarged band before rejecting a possible positive combined result.
    float lobeSupport = .180f*max(1.0f,max(lobeStrength,cloudMaterialShape0.w));
    [branch] if (developedShape && ((int)(cloudDiagnosticParams.w+.5f)&65536)!=0 &&
        lobeStrength > 0.0f && interior > -lobeSupport)
    {
        // Independent 96/48-unit lobes add shoulders and cavities inside the
        // existing banks. Signed channel differences have no fixed positive
        // fill. Keep the old organization mask: this cannot join cloud banks
        // across an empty weather/layout seam or expand the global slab.
        float3 lobeQ = float3(q.x*.93f+q.z*.37f,q.y*.8f,q.z*.93f-q.x*.37f);
        float lobeLod = baseLod+.736966f; // log2(640/384); shared with the nearest light query
        [branch] if(lobeLod<3.5f)
        {
            float4 lobes = cloudBaseNoise.SampleLevel(cloudNoiseSampler,
                lobeQ/384.0f+float3(.31f,.17f,.73f),lobeLod);
            float broadBand = (lobes.g-lobes.b)*(1.0f-smoothstep(1.5f,3.5f,lobeLod));
            float middleBand = (lobes.b-lobes.a)*(1.0f-smoothstep(.5f,2.5f,lobeLod));
            float displacement = broadBand*.070f+middleBand*.035f;
            [branch] if (lobeStrength != 1.0f) displacement *= lobeStrength;
            interior = min(interior+displacement,organizationDepth);
        }
    }

    float supportFade = smoothstep(0.0f,.04f,h)*(1.0f-smoothstep(.94f,1.0f,h));
    float3 detailUv = q/96.0f;
    float detailLod = max(0.0f, log2(max(footprint * (32.0f/96.0f),1.0f)));
    [branch] if (cloudMaterialShape1.w != 1.0f)
    {
        // Uniform 3D size changes every frequency equally. The nearest light
        // query below overrides this natural LOD with the view's resolved LOD.
        float detailTile = 96.0f*cloudMaterialShape1.w;
        detailUv = q/detailTile;
        detailLod = max(0.0f,log2(max(footprint*(32.0f/detailTile),1.0f)));
    }
    if (lodOverride.y >= 0.0f) detailLod = lodOverride.y;
    else detailLod = CloudNoiseLod(detailLod+distanceBias);
    // V2 alpha holds signed 24/12-unit boundary bands. They shape the volume
    // before its density ramp, so both visible lobes and self-shadow change.
    // Filter unresolved bands instead of adding color noise after integration.
    float boundaryAmplitude = .075f*lerp(.40f,1.0f,upperSide)*
        (1.0f-smoothstep(.5f,2.0f,detailLod))*(1.0f-distantBlend);
    boundaryAmplitude = lerp(boundaryAmplitude,
        .070f*(1.0f-smoothstep(.5f,2.0f,detailLod))*(1.0f-distantBlend),canopy);
    if (developedShape) boundaryAmplitude *= smoothstep(0.0f,.18f,coverageResponse);
    [branch] if (cloudMaterialShape0.w != 1.0f) boundaryAmplitude *= cloudMaterialShape0.w;
    boundaryAmplitude *= fineWeight;
    float4 detail = float4(0,0,0,.5f);
    float erosionFilter = (continuousDistance ? 1.0f-smoothstep(.5f,2.5f,detailLod) : 1.0f)*fineWeight;
    // Alpha is UNORM [0,1]: displacement cannot exceed boundaryAmplitude.
    // Include the entire possible expansion; never cull by the old surface.
    [branch] if (fineWeight > 0.0f && distantBlend < 1.0f && interior > -boundaryAmplitude &&
        (!continuousDistance || boundaryAmplitude > 0.0f || erosionFilter > 0.0f))
        detail = cloudDetailNoise.SampleLevel(cloudNoiseSampler, detailUv, detailLod);
    interior += (detail.a*2.0f-1.0f)*boundaryAmplitude;
    // Positive boundary depth before the core clamp. This is a local shape
    // cue, not an SDF, and never changes optical density or skipping bounds.
    // w is a geometric canopy-thickness cue, not an integrated optical depth.
    reliefSample = float4(max(interior,0.0f)*columnDepth,baseLod,detailLod,canopyDepth);
    float body = saturate(interior/.12f)*supportFade;
    // The old zero-body path has no erosion, shaped density or structure.
    // Keep the already-written height/relief (including its LODs) unchanged.
    [branch] if (body == 0.0f) return 0.0f;
    float erosion = 0.0f;
    if (body > 0.0f && regime != 5 && ((int)(cloudDiagnosticParams.w+.5f)&512)==0)
    {
        // RGB shares the same fetch with boundary alpha; fine erosion still
        // fades inside dense cores and has its independent diagnostic toggle.
        float cellular = dot(detail.rgb,float3(.625f,.25f,.125f));
        [branch] if (cloudMaterialShape1.x != 0.0f)
            cellular = saturate(cellular-cloudMaterialShape1.x);
        erosion = (1.0f-cellular) * lerp(.20f,.09f,weather.moisture) *
            lerp(.35f,1.0f,smoothstep(.04f,.20f,h));
        // Keep secondary lobes opaque inside; high frequency erosion belongs
        // to their shell. The shared density also drives light-ray occlusion.
        erosion *= 1.0f-smoothstep(.20f,.65f,body);
        erosion *= 1.0f-distantBlend;
        // A fully filtered unsigned texture mean must not turn unresolved
        // erosion into a uniform density loss across the distant cloud body.
        erosion *= erosionFilter;
        if (developedShape) erosion *= 1.0f+.85f*(1.0f-coverageResponse);
        [branch] if (cloudMaterialShape1.y != 1.0f) erosion *= cloudMaterialShape1.y;
    }
    float shaped = saturate((body-erosion)/max(1.0f-erosion,.001f));
    structure = float4(body,shaped,saturate((body-shaped)*4.0f),1.0f)*body;
    if ((int)(cloudDiagnosticParams.x+.5f)==7)
        structure=float4(baseLod/6.0f,detailLod/5.0f,h,1.0f)*body;
    float coverageDensityScale = coverageResponse/max(weather.coverage,.0001f);
    float opticalMass = weather.cloudMass;
    float densityScale = saturate(volumetricCloudParams0.z)*coverageDensityScale;
    [branch] if (developedShape)
    {
        // Coverage has already been spent on occupied volume. Use the water
        // content per occupied region, not coverage again as a global fade.
        opticalMass = weather.cloudMass/max(weather.coverage,.001f);
        int quality = clamp(((int)(cloudDiagnosticParams.w+.5f)>>5)&3,0,2);
        densityScale = quality==2 ? 1.0f : (quality==1 ? .92f : .74f);
    }
    float density = shaped * opticalMass * densityScale * 1.65f * distanceWeight;
    [branch] if (cloudMaterialShape1.z != 1.0f) density *= cloudMaterialShape1.z;
    return density;
}
float SampleVolumeDensity(float3 p, float footprint, float2 lodOverride, float fineOverride, bool allowLayoutSkip,
    out float height, out float4 structure, out float4 reliefSample, out float altitudeOffset, out float fineWeight)
{
    [branch] if(!LegacyCloudMode())return SampleUnifiedCloudDensity(p,footprint,lodOverride,fineOverride,allowLayoutSkip,
        height,structure,reliefSample,altitudeOffset,fineWeight);
    return SampleLegacyCloudDensity(p,footprint,lodOverride,fineOverride,allowLayoutSkip,
        height,structure,reliefSample,altitudeOffset,fineWeight);
}


float VolumeExtinction()
{
    // View and sunlight must use the same extinction coefficient.
    return lerp(.075f,.12f,saturate(volumetricCloudParams1.w));
}

// Broad phase only: uncertain inputs retain every original density test.
// The finite geometry domain and 16-unit ray expansion are documented in the design.
uint CloudCutRayCandidatesWithOpenCore(float3 origin, float3 direction, float distanceLimit,
    out bool hasOpenCore)
{
    // The flag only enables a zero-contribution shortcut; uncertain rays keep
    // the original density-first order. It never changes the candidate mask.
    hasOpenCore = false;
    uint candidates = 0xffffffffu;
    float3 endpoint = origin + direction * distanceLimit;
    bool boundedRay = all(abs(origin) <= 65536.0f) &&
        all(abs(endpoint) <= 65536.0f) && all(abs(direction) <= 2.0f) &&
        distanceLimit >= 0.0f && distanceLimit <= 4096.0f;
    [branch] if (boundedRay)
    {
        float3 rayMin = min(origin, endpoint) - 16.0f;
        float3 rayMax = max(origin, endpoint) + 16.0f;
        int count = min(12, max(0, (int)(atmosphereCutMeta.x + .5f)));
        candidates = 0u;
        [loop] for (int i = 0; i < count; ++i)
        {
            float4 start = atmosphereCutStartRadius[i];
            float4 end = atmosphereCutEndStrength[i];
            bool keep = true;
            bool boundedCut = all(abs(start.xyz) <= 65536.0f) &&
                all(abs(end.xyz) <= 65536.0f) && start.w > .001f && start.w <= 4096.0f;
            [branch] if (boundedCut)
            {
                float3 cutMin = min(start.xyz, end.xyz) - start.w;
                float3 cutMax = max(start.xyz, end.xyz) + start.w;
                keep = !(any(rayMax < cutMin) || any(cutMax < rayMin));
            }
            if (keep)
            {
                candidates |= 1u << i;
                hasOpenCore = hasOpenCore || end.w >= 1.0f;
            }
        }
    }
    return candidates;
}

uint CloudCutRayCandidates(float3 origin, float3 direction, float distanceLimit)
{
    bool unusedOpenCore;
    return CloudCutRayCandidatesWithOpenCore(origin, direction, distanceLimit, unusedOpenCore);
}

float CloudLightOpticalDepth(float3 p, float3 lightDirection, int count, bool allowLayoutSkip,
    float4 viewRelief, float viewFineWeight, out int executed, out float nearDensity, out float localRelief)
{
    float2 bounds = CloudVolumeBounds();
    float lightLimit=1200.0f;
    if(!LegacyCloudMode()&&cloudBrushDomain.w>.5f&&cloudBrushBounds.z>.5f)
        lightLimit=max(lightLimit,bounds.y-bounds.x);
    float distance=lightLimit;
    if(abs(lightDirection.y)>.00001f)
        distance=min(distance,max(0.0f,((lightDirection.y>0?bounds.y:bounds.x)-p.y)/lightDirection.y));
    // Keep the original light spacing when independently painted bands extend
    // beyond the old 1200 m shadow ray. The F1 percentage still sets the base.
    if(distance>1200.0f)count=(int)ceil(float(count)*distance/1200.0f);
    float tau = 0;
    executed = 0;
    nearDensity = 0;
    localRelief = 0;
    // Reserve one existing sample for nearby lobes, even at a low sun angle.
    // The remaining intervals still cover the complete conservative light ray.
    float nearSpan = min(8.0f,distance/float(count*count));
    bool towerLight=viewRelief.w<0.0f && cloudVariant.x<-.5f;
    float logSpan=0.0f;
    [branch] if(towerLight) {
        nearSpan=min(8.0f,distance/float(count));
        logSpan=log2(max(distance,0.001f)/max(nearSpan,0.001f));
    }
    uint lightCutCandidates = 0xffffffffu;
    bool hasOpenCore = false;
    [branch] if (atmosphereCutMeta.x > .5f && !WorldCurvatureEnabled())
        lightCutCandidates = CloudCutRayCandidatesWithOpenCore(p, lightDirection, 1200.0f, hasOpenCore);
    // Bit 128 is the isolated cloud_sun_zero_work_v1 candidate. Keep all
    // diagnostic/material experiments and uncertain geometry density-first.
    bool pretestOpenCore = false;
    [branch] if ((((int)(cloudDiagnosticParams.w+.5f)&128)!=0) && hasOpenCore)
    {
        pretestOpenCore = cloudDiagnosticParams.x==0.0f && cloudRegimeDebugParams.x==0.0f &&
            count>=2 && count<=64 && distance>=0.0f && distance<=1200.0f &&
            all(abs(cameraPositionTime.xyz)<=65536.0f) &&
            all(cloudMaterialShape0==float4(0,1,1,1)) && all(cloudMaterialShape1==float4(0,1,1,1));
    }
    [loop] for (int i=0; i<count; ++i)
    {
        float u = max(float(i-1),0.0f)/float(count-1);
        float v = float(i)/float(count-1);
        float start = i==0 ? 0.0f : nearSpan+(distance-nearSpan)*u*u;
        float end = i==0 ? nearSpan : nearSpan+(distance-nearSpan)*v*v;
        // At grazing light a shoulder can leave the sun beam after 20-50 m
        // even though the available slab extends over a kilometre.
        [branch] if(towerLight && i>0) {
            start=nearSpan*exp2(u*logSpan);
            end=(i==count-1)?distance:nearSpan*exp2(v*logSpan);
        }
        float h; float4 structure; float4 relief = 0.0f; float altitudeOffset; float fineWeight;
        // The first query shares the view sample's resolved LODs and fine weight.
        // Remaining queries retain interval filtering for distant occlusion.
        float2 queryLod = i==0 ? viewRelief.yz : float2(-1,-1);
        float sampleDistance = (start+end)*.5f;
        float3 samplePosition = p+lightDirection*sampleDistance;
        uint sampleCandidates = sampleDistance >= -1.0f && sampleDistance <= 1201.0f
            ? lightCutCandidates : 0xffffffffu;
        float cutResidual = 1.0f;
        bool cutPretested = pretestOpenCore && i>0 && sampleCandidates!=0u &&
            all(abs(samplePosition)<=65536.0f) && start>=0.0f && end>=start && end<=1200.0f;
        [branch] if (cutPretested)
            cutResidual = AtmosphereCutDensityMasked(CloudCurvatureEffectPoint(samplePosition), sampleCandidates);
        // The density tail is nonnegative and finite in this domain: weather
        // and shaped density are saturated, divisors are bounded away from
        // zero, camera distance cannot overflow, and material density is 1.
)CVOLUME"
R"CVOLUME(        // i==0 always evaluates density/relief. No nodes or steps are removed.
        float density = 0.0f;
        [branch] if (!cutPretested || cutResidual!=0.0f)
            density = SampleVolumeDensity(samplePosition,
                (end-start)*.35f,queryLod,i==0 ? viewFineWeight : -1.0f,
                allowLayoutSkip,h,structure,relief,altitudeOffset,fineWeight);
        // Keep channel loops outside the density function's early-return
        // graph. This is the original world point, before cloud height shaping.
        [branch] if (atmosphereCutMeta.x > .5f && density > 0.0f)
        {
            [branch] if (sampleCandidates != 0u)
            {
                // Surviving nodes reuse the exact original cut result; all
                // other paths preserve the positive-density-first order.
                [branch] if (!cutPretested)
                    cutResidual = AtmosphereCutDensityMasked(CloudCurvatureEffectPoint(samplePosition), sampleCandidates);
                density *= cutResidual;
            }
        }
        if (i==0)
        {
            nearDensity = density;
            float separation = (start+end)*.5f;
            float slope = (viewRelief.x-relief.x)/max(separation,1.0f);
            localRelief = clamp(slope*1.8f,-1.0f,1.0f)*smoothstep(.5f,2.0f,separation);
        }
        tau += density * (end-start) * VolumeExtinction();
        ++executed;
    }
    return tau;
}

float CloudHG(float cosine, float g)
{
    // Keep the accepted three-lobe model and its scattering-order weights.
    // Only non-neutral material tuning changes each lobe's concentration.
    [branch] if (cloudMaterialLighting.w != 1.0f)
        g = clamp(g*cloudMaterialLighting.w,-.95f,.95f);
    float d = max(1.0f+g*g-2.0f*g*cosine,.001f);
    return (1.0f-g*g)/(12.5663706f*d*sqrt(d));
}

float CloudSegmentOpacity(float opticalDepth)
{
    // Stable Beer integral for optically thin segments. Used only by the
    // lighting candidate; the accepted view opacity remains unchanged.
    return opticalDepth < .01f ? opticalDepth*(1.0f-opticalDepth*.5f) :
        1.0f-exp(-opticalDepth);
}

)CVOLUME"
R"CVOLUME(
// Incident radiation at one natural-cloud sample. The direct source uses sun-ray
// optical depth, so a thin silhouette on the shaded side cannot acquire a rim.
void TowerIncidentLight(float h,float relief,float density,float nearDensity,float tau,
    float phase0,float phase1,float3 direct,float3 broadLight,float3 skyTop,float3 skyBottom,
    out float3 ambient,out float3 single,out float3 multiple)
{
    float lightT=exp(-tau);
    float topAccess=smoothstep(.13f,.78f,h);
    float bottomAccess=lerp(1.0f-cloudVariant.w,1.0f,topAccess);
    float bulk=saturate(density+nearDensity);
    float skylight=lerp(.76f,1.0f,topAccess)*lerp(1.0f,.86f,bulk);
    ambient=lerp(skyBottom,skyTop,.24f+.76f*topAccess)*bottomAccess*skylight;

    // Radiance units are expressed relative to the isotropic (1/4pi) phase.
    // Keep the authored forward phase; a broad droplet lobe gives the local
    // sun-facing shoulder a response at right angles to the line of sight.
    const float fourPi=12.5663706f;
    float broadPhase=.75f*phase0+.25f/fourPi;
    float reliefGain=clamp(1.0f+.42f*relief,.68f,1.35f);
    single=direct*(fourPi*broadPhase*lightT*reliefGain);
    // Two successive orders progressively lose direction and see a shorter
    // effective attenuation. Both go to zero deep inside an opaque core.
    float scatter=.46f*fourPi*phase1*exp(-tau*.49f)+.16f*exp(-tau*.20f);
    multiple=broadLight*scatter*(1.0f-.15f*max(-relief,0.0f));
}
)CVOLUME"
R"CVOLUME(

float3 SingleCloudDischargeEmissivity(float3 p, float footprint, float cloudMask, float4 discharge)
{
    float3 emissivity = float3(0,0,0);
    float flash = discharge.w;
    // The accepted occupancy mask makes emission exactly zero in this shell.
    // Reject it before discharge noise, without changing any nonzero emission,
    // density, view/light sample budget, or the channel's filtering footprint.
    [branch] if (flash > .0001f && cloudMask != 0.0f)
    {
        float layerDepth = CloudLayerBounds().y-CloudLayerBounds().x;
        float radius = max(110.0f,layerDepth*.95f);
        float verticalRadius = max(48.0f,layerDepth*.38f);
        float3 relative = p-discharge.xyz;
        float3 scaled = relative/float3(radius,verticalRadius,radius);
        float radial2 = dot(scaled,scaled);
        [branch] if (radial2 < 4.0f)
        {
            // An independently authored 3D discharge mask, never a camera-facing card.
            // Existing volume textures warp a trunk and two forks; fixed source-space
            // coordinates hold their identity through the event's successive pulses.
            float angle = frac(sin(dot(discharge.xz,
                float2(.0137f,.0191f)))*43758.5453f)*6.2831853f;
            float2 axis = float2(cos(angle),sin(angle));
            float along = dot(relative.xz,axis);
            float across = dot(relative.xz,float2(-axis.y,axis.x));
            float3 noiseUv = float3(along/(radius*2.0f)+.5f,
                discharge.x/701.0f,discharge.z/887.0f);
            float baseLod = max(0.0f,log2(max(footprint*64.0f/(radius*2.0f),1.0f)));
            float detailLod = max(0.0f,log2(max(footprint*32.0f/(radius*.65f),1.0f)));
            float4 broad = cloudBaseNoise.SampleLevel(cloudNoiseSampler,noiseUv,baseLod);
            float4 fine = cloudDetailNoise.SampleLevel(cloudNoiseSampler,
                noiseUv*3.1f+float3(.31f,.57f,.13f),detailLod);
            float2 bend = (broad.gb-.45f)*radius*.50f+
                (fine.rg-.45f)*radius*.16f;
            float2 crossSection = float2(relative.y,across)-bend;
            float trunkD2 = dot(crossSection,crossSection);
            float forkTravelA = max(along+radius*.12f,0.0f);
            float forkTravelB = max(-along-radius*.08f,0.0f);
            float2 forkA = crossSection-forkTravelA*float2(.26f,.58f);
            float2 forkB = crossSection-forkTravelB*float2(-.34f,-.49f);
            float channelD2 = min(trunkD2,min(dot(forkA,forkA),dot(forkB,forkB)));
            // Widen unresolved cores while preserving their cross-sectional energy.
            // The broad fill stays readable when the fine channel cannot be resolved.
            float coreSigma = max(2.5f,layerDepth*.018f);
            float coreVariance = coreSigma*coreSigma;
            float filteredVariance = coreVariance+footprint*footprint*.20f;
            float core = exp(-channelD2/(2.0f*filteredVariance))*
                (coreVariance/filteredVariance)*
                (1.0f-smoothstep(radius*.55f,radius*.82f,abs(along)));
            float fill = exp(-radial2*1.6f)*(1.0f-smoothstep(2.5f,4.0f,radial2))*
                lerp(.65f,1.15f,broad.r);
            // Independent emission gains leave support, filtering and event
            // frequency unchanged. Neutral controls retain the existing terms.
            [branch] if (cloudMaterialLightning.x != 1.0f) core *= cloudMaterialLightning.x;
            [branch] if (cloudMaterialLightning.y != 1.0f) fill *= cloudMaterialLightning.y;
            // Emission is radiance per world length, separate from incident sunlight.
            // Cloud occupancy masks it; the ordinary Beer integral supplies occlusion.
            emissivity = flash*cloudMask*(float3(.88f,.92f,1.0f)*core*.85f+
                float3(.50f,.62f,1.0f)*fill*.07f);
        }
    }
    return emissivity;
}

float3 StormCloudEmissivity(float3 p, float footprint, float density, float altitudeOffset)
{
    float3 emissivity = float3(0,0,0);
    float strongestPulse = max(lightningPositionIntensity.w,
        max(lightningAdditionalPositionIntensity[0].w,
        max(lightningAdditionalPositionIntensity[1].w,lightningAdditionalPositionIntensity[2].w)));
    float cloudMask = smoothstep(.015f,.25f,density);
    // Keep one initialized return path for FXC's nested raymarch control flow.
    [branch] if (strongestPulse > .0001f && cloudMask != 0.0f)
    {
        // Apply the same cloud-bank warp once to all independent discharges.
        // Each slot rejects zero pulses and points outside its support before noise.
        p.y -= altitudeOffset;
        emissivity = SingleCloudDischargeEmissivity(p,footprint,cloudMask,lightningPositionIntensity);
        [loop] for (int dischargeIndex=0; dischargeIndex<3; ++dischargeIndex)
        {
            [branch] if (lightningAdditionalPositionIntensity[dischargeIndex].w > .0001f)
                emissivity += SingleCloudDischargeEmissivity(p,footprint,cloudMask,
                    lightningAdditionalPositionIntensity[dischargeIndex]);
        }
    }
    return emissivity;
}


struct CloudOptics
{
    float4 scatteringTransmittance;
    float4 metadata; // opacity, opacity*distance, fade, participation (-1 invalid)
};
float2 CloudSlabInterval(float3 origin, float3 ray, float2 slab, float limit)
{
    if (abs(ray.y)<.00001f)
        // Half-open slabs give a shared horizontal boundary to one layer.
        return origin.y>=slab.x && origin.y<slab.y ? float2(0,limit) : float2(0,0);
    float2 hit = (slab-origin.y)/ray.y;
    return float2(max(min(hit.x,hit.y),0.0f),min(max(hit.x,hit.y),limit));
}
int CloudViewStepBudget(int authoredCount)
{
    float multiplier=clamp(renderStepControls.y,0.5f,2.0f);
    // Keep every accepted count exact at 100%, including empty intervals.
    if(authoredCount<=0 || multiplier==1.0f) return authoredCount;
    int percent=(int)floor(multiplier*100.0f+0.5f);
    // Extended horizon tiers add samples at the existing spacing. A fixed
    // old ceiling would silently spread the old samples over a longer ray.
    return max((authoredCount*percent+50)/100,1);
}
int CloudLightStepBudget(int authoredCount)
{
    float multiplier=clamp(renderStepControls.z,0.5f,2.0f);
    if(multiplier==1.0f) return authoredCount;
    // CloudLightOpticalDepth reserves a local node and divides by count-1.
    int percent=(int)floor(multiplier*100.0f+0.5f);
    return clamp((authoredCount*percent+50)/100,2,32);
}
float3 CloudTierStepSpacing(int quality)
{
    return quality==2 ? float3(4,24,80) : (quality==1 ? float3(6,36,120) : float3(10,60,180));
}
int3 CloudTierViewBudgets(float3 lengths, int quality, bool lobeDetail, bool middleLayer)
{
    float3 spacing=CloudTierStepSpacing(quality);
    int3 caps;
    if(middleLayer) caps=quality==2 ? int3(48,32,16) : (quality==1 ? int3(32,20,12) : int3(20,12,8));
    else if(lobeDetail) caps=quality==2 ? int3(64,32,24) : (quality==1 ? int3(40,24,16) : int3(24,16,12));
    else caps=quality==2 ? int3(48,24,16) : (quality==1 ? int3(32,16,12) : int3(20,12,8));
    int3 count=min(max(int3(ceil(lengths/spacing)),4),caps);
    if(WorldCurvatureEnabled() && cloudHighDistanceControls.w<=0.0f)
    {
        float originalFarLength=max(3000.0f-CloudDistanceLodSplits().y,0.0f);
        count.z+=(int)ceil(max(lengths.z-originalFarLength,0.0f)/spacing.z);
    }
    return int3(lengths.x>0.0f ? CloudViewStepBudget(count.x) : 0,
        lengths.y>0.0f ? CloudViewStepBudget(count.y) : 0,
        lengths.z>0.0f ? CloudViewStepBudget(count.z) : 0);
}
int3 CloudTierLightBudgets(int quality, bool storm)
{
    int3 count=storm ? (quality==2 ? int3(10,6,3) : (quality==1 ? int3(7,4,2) : int3(5,3,2))) :
        (quality==2 ? int3(6,4,3) : (quality==1 ? int3(4,3,2) : int3(3,2,2)));
    return int3(CloudLightStepBudget(count.x),CloudLightStepBudget(count.y),CloudLightStepBudget(count.z));
}
float CloudTierFilterStep(float distance, float3 steps, int quality)
{
    // Stable target footprints also cover empty and tiny newly visible tiers.
    // Only filtering uses these steps; Beer integration uses actual lengths/counts.
    float3 filtered=max(steps,CloudTierStepSpacing(quality)/clamp(renderStepControls.y,.5f,2.0f));
    float2 blend=CloudDistanceLodBlend(distance);
    return lerp(lerp(filtered.x,filtered.y,blend.x),filtered.z,blend.y);
}


// Shared by the independent middle volume and the curved ordered integral.
// These controls never enter the accepted low-cloud density or light path.
float MiddleCloudEnhancementStrength()
{
    return cloudMiddleLighting0.x>.5f ? saturate(cloudMiddleLighting0.y) : 0.0f;
}
float4 MiddleCloudPhases(float cosine,float enhancement)
{
    float4 phase=float4(.75f*CloudHG(cosine,.45f)+.25f*CloudHG(cosine,-.12f),0,0,0);
    [branch] if(enhancement>0.0f)
    {
        float2 g=cloudMiddleLighting2.zw;
        float forwardWeight=cloudMiddleLighting1.z;
        phase.y=lerp(CloudHG(cosine,g.y),CloudHG(cosine,g.x),forwardWeight);
        g*=cloudMiddleLighting2.y;
        phase.z=lerp(CloudHG(cosine,g.y),CloudHG(cosine,g.x),forwardWeight);
        g*=cloudMiddleLighting2.y;
        phase.w=lerp(CloudHG(cosine,g.y),CloudHG(cosine,g.x),forwardWeight);
    }
    return phase;
}
float3 MiddleCloudLegacyLighting(float h,float tau,float phase,float3 direct)
{
    float3 ambient=max(lerp(cloudAmbientBottom.rgb,cloudAmbientTop.rgb,.40f+.60f*h),0.0f);
    ambient*=.85f+.15f*exp(-tau*.25f);
    return ambient+direct*(phase*exp(-tau)*5.0f+
        (.5f/12.5663706f)*exp(-tau*.35f)*5.0f);
}
float3 MiddleCloudLighting(float density,float2 nearSample,float h,float tau,float stepSize,
    float4 phases,float3 direct,float enhancement)
{
    // Exact accepted expression at both off and zero-strength endpoints.
    [branch] if(enhancement<=0.0f)
        return MiddleCloudLegacyLighting(h,tau,phases.x,direct);
    float sunTau=tau*cloudMiddleLighting0.z;
    float relief=cloudMiddleLighting1.y;
    // nearSample.y measures how local the first existing light query is.
    // A distant node cannot masquerade as a nearby density gradient. With no
    // celestial light the caller supplies the view density and zero locality.
    float nearDensity=lerp(density,nearSample.x,saturate(nearSample.y));
    float contrast=(density-nearDensity)/max(density+nearDensity,.00001f);
    // This bounded rational response lies in [0.5,1.5] for relief in [0,1].
    // It is an artistic density cue, not a surface normal or extra shadow ray.
    float localDirect=1.0f+relief*contrast/(1.0f+abs(contrast));
    float skyAccess=exp(-max(density,nearDensity)*(1.0f-h));
    float3 ambient=max(lerp(cloudAmbientBottom.rgb,cloudAmbientTop.rgb,.40f+.60f*h),0.0f);
    ambient*=.85f+.15f*exp(-sunTau*.25f);
    ambient*=cloudMiddleLighting1.x*lerp(1.0f,skyAccess,relief);
    float3 enhanced=ambient;
    [branch] if(any(direct>0.0f))
    {
        float multiple=0.0f;
        [branch] if(cloudMiddleLighting0.w>0.0f && cloudMiddleLighting2.x>0.0f)
        {
            float segmentTau=density*.028f*stepSize;
            float baseOpacity=max(CloudSegmentOpacity(segmentTau),.000001f);
            float weight=1.0f,decay=1.0f;
            // Two additional orders, each integrated over this view segment.
            // Only the original extinction updates view opacity/transmittance.
            [unroll] for(int order=1;order<=2;++order)
            {
                weight*=cloudMiddleLighting2.x;
                decay*=cloudMiddleLighting2.y;
                float orderOpacity=CloudSegmentOpacity(segmentTau*decay);
                float integratedWeight=(weight/decay)*orderOpacity/baseOpacity;
                multiple+=phases[order+1]*exp(-sunTau*decay)*integratedWeight;
            }
        }
        enhanced+=direct*(phases.y*exp(-sunTau)*localDirect+
            multiple*cloudMiddleLighting0.w)*5.0f;
    }
)CVOLUME"
R"CVOLUME(    [branch] if(enhancement>=1.0f) return enhanced;
    // Both sources use the one current light integral. Blending never doubles
    // density queries; its nodes move continuously with the same strength.
    return lerp(MiddleCloudLegacyLighting(h,tau,phases.x,direct),enhanced,enhancement);
}

bool MiddleCloudEnabled();
float2 MiddleCloudBounds();
float SampleMiddleCloudDensity(float3 p,float footprint,float2 bounds);
float MiddleCloudLightOpticalDepth(float3 p,float3 light,float footprint,float2 bounds,int count,
    float enhancement,out float2 nearSample);
CloudOptics IntegrateCloudOpticsSampledInternal(float2 uv, float hardwareDepth, bool stableSamples, bool allowLayoutSkip,
    bool orderedLayers,
    out float4 costDiagnostic, out float4 opticalDiagnostic,
    out float3 structureDiagnostic, out float2 cloudGuide)
{
    CloudOptics optics;
    optics.scatteringTransmittance = float4(0,0,0,1);
    optics.metadata = 0;
    costDiagnostic = 0; opticalDiagnostic = float4(0,1,1,0);
    structureDiagnostic = 0; cloudGuide = 0;
    if (volumetricCloudParams0.x < .0001f) return optics;
    float3 origin = cameraPositionTime.xyz;
    bool seaProbe=cloudRegimeDebugParams.y==-21.0f;
    float3 ray;
    [branch] if(seaProbe) {
        // Equal solid angle per texel. The two horizontal guard columns carry
        // wrapped directions so linear filtering is continuous across north.
        float azimuth=(uv.x-.5f)*6.283185307f;
        float mu=saturate(uv.y);
        float horizontal=sqrt(max(0.0f,1.0f-mu*mu));
        ray=float3(sin(azimuth)*horizontal,mu,cos(azimuth)*horizontal);
    } else ray=WorldRayFromUv(uv);
    // Distant cloud weather extends the fixed world-map boundary; it does not
    // wrap a second copy of the original periodic weather field into the sky.
    float maxDistance = CloudVolumeMaxDistance();
    if (hardwareDepth < 1.0f)
        maxDistance = min(maxDistance,length(ViewPositionFromHardwareDepth(hardwareDepth,uv)));
    float2 bounds = CloudVolumeBounds();
    bool curvedView = WorldCurvatureEnabled() && (!seaProbe || cloudHighDistanceControls.w>0.0f);
    // The hardware depth and distance moments belong to the rendered ray.
    // Only its sampling points are mapped back to the physical cloud field.
    // A flat-slab intersection would reject the clouds below the old horizon.
    float2 viewInterval = curvedView
        ? WorldCurvatureCloudViewInterval(origin,ray,bounds,maxDistance)
        : CloudSlabInterval(origin,ray,bounds,maxDistance);
    float2 lowViewInterval=viewInterval;
    bool includeMiddle=orderedLayers && curvedView && MiddleCloudEnabled();
    float2 middleBounds=MiddleCloudBounds(),middleInterval=0.0f;
    if(includeMiddle)
    {
        middleBounds=MiddleCloudBounds();
        middleInterval=WorldCurvatureCloudViewInterval(origin,ray,middleBounds,maxDistance);
        if(middleInterval.y>middleInterval.x)
            viewInterval=viewInterval.y>viewInterval.x ?
                float2(min(viewInterval.x,middleInterval.x),max(viewInterval.y,middleInterval.y)) : middleInterval;
    }
    float entry = viewInterval.x, exitDistance = viewInterval.y;
    if (exitDistance <= entry) return optics;
    int quality = clamp(((int)(cloudDiagnosticParams.w+.5f)>>5)&3,0,2);
    bool lobeDetail = ((int)(cloudDiagnosticParams.w+.5f)&65536)!=0;
    bool continuousDistance = ((int)(cloudDiagnosticParams.w+.5f)&4096)!=0;
    bool stormStructure = StormStructureEnabled();
    bool layeredVolume = LegacyCloudMode() && (stormStructure || CloudBankAltitudeEnabled());
    float2 firstInterval=float2(entry,exitDistance),secondInterval=0.0f;
    // Nearly horizontal rays already use one slab; do not count their shared boundary twice.
    [branch] if(layeredVolume && !curvedView && abs(ray.y)>=.00001f)
    {
        firstInterval=CloudSlabInterval(origin,ray,CloudLayerBounds(),maxDistance);
        secondInterval=CloudSlabInterval(origin,ray,float2(CloudLayerBounds().y,bounds.y),maxDistance);
        // Each slab has near/middle/far tiers; visit the physically nearer slab first.
        if(ray.y<0.0f)
        {
            float2 swapInterval=firstInterval;firstInterval=secondInterval;secondInterval=swapInterval;
        }
    }
    float2 splits=CloudDistanceLodSplits();
    float3 tierStart=float3(0,splits),tierEnd=float3(splits,maxDistance);
    float3 firstStart=max(firstInterval.x,tierStart),secondStart=max(secondInterval.x,tierStart);
    float3 firstLength=max(min(firstInterval.y,tierEnd)-firstStart,0.0f);
    float3 secondLength=max(min(secondInterval.y,tierEnd)-secondStart,0.0f);
    int3 firstCounts=CloudTierViewBudgets(firstLength,quality,lobeDetail,false);
    int3 secondCounts=CloudTierViewBudgets(secondLength,quality,lobeDetail,false);
    [branch] if(curvedView && layeredVolume)
    {
        // Curvature can enter a height slab twice. Its conservative intervals
        // can overlap, so visit the complete support once while retaining the
        // two layers' sampling budgets. Never integrate overlapping slabs twice.
        float2 lowerInterval=WorldCurvatureCloudViewInterval(origin,ray,CloudLayerBounds(),maxDistance);
        float2 upperInterval=WorldCurvatureCloudViewInterval(origin,ray,
            float2(CloudLayerBounds().y,bounds.y),maxDistance);
        float3 lowerLength=max(min(lowerInterval.y,tierEnd)-max(lowerInterval.x,tierStart),0.0f);
        float3 upperLength=max(min(upperInterval.y,tierEnd)-max(upperInterval.x,tierStart),0.0f);
        firstCounts=CloudTierViewBudgets(lowerLength,quality,lobeDetail,false)+
            CloudTierViewBudgets(upperLength,quality,lobeDetail,false);
        // A conservative whole-volume interval may include an uncertainty
        // margin absent from either sub-slab. Preserve its nonempty tiers too.
        firstCounts=max(firstCounts,CloudTierViewBudgets(firstLength,quality,lobeDetail,false));
    }
    if(includeMiddle)
    {
        float3 middleLength=max(min(middleInterval.y,tierEnd)-max(middleInterval.x,tierStart),0.0f);
        float3 lowLength=max(min(lowViewInterval.y,tierEnd)-max(lowViewInterval.x,tierStart),0.0f);
        firstCounts+=CloudTierViewBudgets(middleLength,quality,false,true);
        // Empty separation is traversed once, and gets its own spacing budget;
        // it must not spread either original layer's nodes farther apart.
        float3 emptyLength=max(firstLength-lowLength-middleLength,0.0f);
        float3 spacing=CloudTierStepSpacing(quality);
        firstCounts+=int3(CloudViewStepBudget((int)ceil(emptyLength.x/spacing.x)),
            CloudViewStepBudget((int)ceil(emptyLength.y/spacing.y)),
            CloudViewStepBudget((int)ceil(emptyLength.z/spacing.z)));
    }
    float wetPhaseWeight=cloudHighDistanceControls.w>0.0f && cloudVariant.x<-.5f
        ? smoothstep(.12f,.78f,atmosphereSkyParams3.y) : 0.0f;
    [branch] if(wetPhaseWeight>0.0f) {
        // Resolve the dense underside before it becomes opaque. A long oblique
        // segment can cross the entire condensation edge between two samples.
        float2 lowBounds=CloudLayerBounds();
        float verticalStep=clamp((lowBounds.y-lowBounds.x)*.016f,5.0f,9.0f);
        float qualityScale=(quality==2 ? 1.0f : (quality==1 ? 1.35f : 1.8f))
            *sqrt(.5f/clamp(renderStepControls.y,.5f,2.0f));
        float3 spacing=min(float3(16,32,80),verticalStep/max(abs(ray.y),.015f))*qualityScale;
        int3 wetFirst=max(firstCounts,int3(ceil(firstLength/spacing)));
        int3 wetSecond=max(secondCounts,int3(ceil(secondLength/spacing)));
        firstCounts=int3(floor(lerp(float3(firstCounts),float3(wetFirst),wetPhaseWeight)+.5f));
        secondCounts=int3(floor(lerp(float3(secondCounts),float3(wetSecond),wetPhaseWeight)+.5f));
    }
    // The calibrated horizon can put the entire tower field in the far
    // tier. Its old fixed count can then sample several hundred world units
    // apart. A ray through the side of a distant lobe hits a succession of
    // separated shells even though the intervening volume is continuous.
    bool refineTowerRange = cloudDistanceLodControls.z>.5f && cloudHighDistanceControls.w>0.f &&
        cloudVariant.x<-.5f && !seaProbe && !includeMiddle && cloudBrushDomain.w<.5f &&
        cloudDiagnosticParams.x<.5f && cloudRegimeDebugParams.x<.5f && firstLength.z>0.f;
    [branch] if(refineTowerRange) {
        // Scale the spacing against both the horizontal tower cell and the
        // layer thickness. A steep ray needs finer samples in height.
        float layerDepth=cloudUnifiedGeometry.x;
        float horizontalStep=max(1.f,cloudUnifiedGeometry.y*(.68f*.125f));
        float verticalStep=max(1.f,layerDepth*.043f);
        float qualityScale=(quality==2 ? 1.f : (quality==1 ? 1.25f : 1.6f))*
            sqrt(.5f/clamp(renderStepControls.y,.5f,2.f));
        float farSpacing=qualityScale*min(horizontalStep,verticalStep/max(abs(ray.y),.015f));
        int refinedCount=min(48,(int)ceil(firstLength.z/farSpacing));
        firstCounts.z=max(firstCounts.z,refinedCount);
    }
    int firstCount=firstCounts.x+firstCounts.y+firstCounts.z;
    int3 tierCounts=firstCounts+secondCounts;
    int totalCount=tierCounts.x+tierCounts.y+tierCounts.z;
    int3 sunCounts=CloudTierLightBudgets(quality,stormStructure);
    int3 middleSunCounts=CloudTierLightBudgets(quality,false);
    // Every nonempty interval retains its full length after the percentage override.
    float3 firstStep=firstLength/max(float3(firstCounts),1.0f);
    float3 secondStep=secondLength/max(float3(secondCounts),1.0f);
    uint width,height;
    depthTexture.GetDimensions(width,height);
    float2 pixel = floor(uv*float2(width,height));
    // Interleaved gradient noise with a temporal Cranley-Patterson rotation.
    // RAW freezes this phase; this is not labelled as a blue-noise texture.
    float jitter = frac(52.9829189f*frac(dot(pixel,float2(.06711056f,.00583715f))) +
        (stableSamples ? 0.0f : temporalParams0.w));
    // Preserve the released per-ray near, middle and far sampling schedules.
    // Four adjacent rays take different quarters of that same distribution.
    // Each block randomly permutes its quarters. Opposite ranks are exactly
    // complementary, including when the current temporal phase changes.
    [branch] if(cloudDistanceLodControls.z>.5f && cloudHighDistanceControls.w>0.0f &&
        cloudVariant.x<-.5f && !seaProbe && !includeMiddle && wetPhaseWeight<1.0f &&
        !(cloudBrushDomain.w>.5f && cloudBrushBounds.z>.5f) && cloudDiagnosticParams.x<.5f) {
        uint2 sampleCell=(uint2)floor(pixel/(allowLayoutSkip?max(cloudVolumeReconstructionParams.x,1.f):1.f));
        uint seed=TowerLayoutHash(int(sampleCell.x>>1),int(sampleCell.y>>1));
        uint2 parity=sampleCell&1u;
        uint rank=(seed&1u)!=0u ? (parity.y | (parity.x<<1)) : (parity.x | (parity.y<<1));
        rank^=seed>>30;
        float within=frac((float((seed>>6)&65535u)+.5f)*(1.f/65536.f) +
            (stableSamples ? 0.f : temporalParams0.w));
        if(rank>=2u) within=1.f-within;
        jitter=(float(rank)+within)*.25f;
    }
    // A wet cloud edge makes the ordered full-resolution dither visible on the
    // half-resolution trace grid. Decorrelate the samples within each wet stratum.
    float wetPhase=0.0f;
    [branch] if(wetPhaseWeight>0.0f) {
        float2 cell=floor(pixel/max(cloudVolumeReconstructionParams.x,1.0f));
        wetPhase=float(TowerLayoutHash(cell.x,cell.y)>>8u)*(1.0f/16777216.0f);
        if(!stableSamples) wetPhase+=temporalParams0.w;
    }

    float3 lightDirection = normalize(cloudLightDirection.xyz+float3(.00001f,0,0));
    float cosine = dot(ray,lightDirection);
    // Redistribute, rather than add, single-scattering energy: a broad body
    // response plus a narrow forward lobe. All weights still sum to one.
    float phase0 = .62f*CloudHG(cosine,.65f)+.18f*CloudHG(cosine,.85f)+.2f*CloudHG(cosine,-.2f);
    float phase1 = .8f*CloudHG(cosine,.325f)+.2f*CloudHG(cosine,-.1f);
    bool developedLighting = ((int)(cloudDiagnosticParams.w+.5f)&2048)!=0;
    float phase2 = 1.0f/12.5663706f;
    [branch] if (developedLighting)
    {
        // Redistribute some narrow forward energy into the broad lobe. Keep
        // normalized phase weights while softening the very brightest rim.
        phase0 = .68f*CloudHG(cosine,.64f)+.12f*CloudHG(cosine,.83f)+.2f*CloudHG(cosine,-.2f);
        phase2 = .8f*CloudHG(cosine,.1625f)+.2f*CloudHG(cosine,-.05f);
)CVOLUME"
R"CVOLUME(    }
    float middleEnhancement=0.0f;
    float4 middlePhases=0.0f;
    [branch] if(includeMiddle)
    {
        middleEnhancement=MiddleCloudEnhancementStrength();
        middlePhases=MiddleCloudPhases(cosine,middleEnhancement);
    }
    float3 directColor = max(cloudLightColorIntensity.rgb*cloudLightColorIntensity.a,0.0f);
    float3 towerDirect=directColor,towerBounce=directColor;
    float3 towerSkyTop=cloudAmbientTop.rgb,towerSkyBottom=cloudAmbientBottom.rgb;
    [branch] if(cloudVariant.x<-.5f) {
        // The shared legacy palette already gives the sun a strongly orange
        // spectrum at dusk. Recover a broader illuminant on exposed droplets;
        // the cool hemisphere and warm beam then mix with actual optical depth.
        float dusk=saturate(cloudAmbientBottom.w);
        float3 beam=max(cloudLightColorIntensity.rgb,0.0f);
        towerDirect=lerp(beam,sqrt(beam),.82f*dusk)*cloudLightColorIntensity.a;
        towerBounce=lerp(towerDirect,directColor,.38f);
        const float3 luma=float3(.2126f,.7152f,.0722f);
        float3 diffuseTint=float3(.86f,.97f,1.10f);
        towerSkyTop=lerp(towerSkyTop,dot(towerSkyTop,luma)*diffuseTint,.38f*dusk);
        towerSkyBottom=lerp(towerSkyBottom,dot(towerSkyBottom,luma)*diffuseTint,.46f*dusk);
        // Blue open-sky irradiance still reaches the sides of a dark cloud
        // behind an orange sunset. The selected light/altitude shuts this
        // daylight source off at night; storm ceilings reduce its sky view.
        float daylight=(1.0f-saturate(cloudLightDirection.w))*smoothstep(.01f,.10f,lightDirection.y);
        float openSky=daylight*(1.0f-.68f*saturate(atmosphereSkyParams3.w));
        float3 openTop=lerp(float3(.28f,.51f,.91f),float3(.21f,.29f,.51f),dusk);
        float3 openBottom=lerp(float3(.225f,.45f,.88f),float3(.13f,.18f,.34f),dusk);
        towerSkyTop=lerp(towerSkyTop,openTop,.78f*openSky);
        towerSkyBottom=lerp(towerSkyBottom,openBottom,.85f*openSky);
        // Neutral droplets return the daylight illuminant. At low elevation
        // retain the warm spectrum and compensate the stronger camera-to-sun
        // fade used by the sky exposure; only the Beer-lit shoulder receives it.
        float3 neutral=dot(beam,luma)*paletteSunTint.rgb;
        // Preserve the spectrally filtered low sun at grazing angles. A
        // fourth root of the solar colour washed even an amber beam white.
        float3 goldenSun=lerp(beam,sqrt(beam),.36f);
        goldenSun*=dot(beam,luma)/max(dot(goldenSun,luma),.0001f);
        float3 sunBeam=lerp(lerp(beam,neutral,.70f),goldenSun,dusk);
        towerDirect=lerp(towerDirect,sunBeam*cloudLightColorIntensity.a*lerp(1.28f,4.1f,dusk),daylight);
        towerBounce=lerp(towerBounce,lerp(neutral,sqrt(beam),dusk)*cloudLightColorIntensity.a,daylight);
    }
    bool traceLight = any(directColor > 0.0f);
    // A steep sun ray is a local estimate of the cloud's overhead column.
    // Its visibility can distinguish sheltered folds under otherwise similar skylight.
    float highSunFill=refineTowerRange ? smoothstep(.35f,.78f,lightDirection.y)*smoothstep(.03f,.28f,fogSunDirection.y)*
        (1.0f-smoothstep(.08f,.65f,max(atmosphereSkyParams3.y,atmosphereSkyParams3.x))) : 0.0f;
    float3 color = 0; float transmittance = 1;
    float sumDistance = 0, sumSun = 0, sumDensity = 0, weight = 0;
    float4 structureSum = 0;
    int diagnosticView = (int)(cloudDiagnosticParams.x+.5f);
    float lightingDiagnosticSum = 0;
    int views = 0, lights = 0;
    uint viewCutCandidates = 0xffffffffu;
    bool hasOpenCore = false;
    [branch] if (atmosphereCutMeta.x > .5f && !curvedView)
        viewCutCandidates = CloudCutRayCandidatesWithOpenCore(origin, ray, CloudVolumeMaxDistance(), hasOpenCore);
    // A curved physical path need not touch its endpoint chord. Retain all
    // channel candidates in that case; the exact per-point cut remains active.
    // Structure/optical diagnostics retain the original uncut density reads.
    // Refilled cuts cannot remove a sample completely: keep their old order.
    bool pretestOpenCore = diagnosticView == 0 && hasOpenCore;
    [fastopt] for (int i=0; i<totalCount; ++i)
    {
        bool secondSlab=i>=firstCount;
        int localIndex=secondSlab ? i-firstCount : i;
        int3 counts=secondSlab ? secondCounts : firstCounts;
        int tier=localIndex<counts.x ? 0 : (localIndex<counts.x+counts.y ? 1 : 2);
        int previousCount=tier==0 ? 0 : (tier==1 ? counts.x : counts.x+counts.y);
        float3 starts=secondSlab ? secondStart : firstStart;
        float3 steps=secondSlab ? secondStep : firstStep;
        float stepSize = steps[tier];
        bool farSample=tier==2;
        float sampleJitter = farSample && continuousDistance ?
            .5f+.45f*(frac(jitter+float(i)*.618033989f)-.5f) : jitter;
        // The trace already distributes a complete cycle over adjacent rays.
        // Keep one evenly spaced far lattice along each ray. Rotating its
        // phase inside each stratum creates alternating gaps and clusters.
        if(refineTowerRange && farSample && continuousDistance) sampleJitter=jitter;
        if(wetPhaseWeight>0.0f) {
            float wetSample=.5f+.82f*(frac(wetPhase+float(i)*.618033989f)-.5f);
            sampleJitter=lerp(sampleJitter,wetSample,wetPhaseWeight);
        }
        float t = starts[tier]+(float(localIndex-previousCount)+sampleJitter)*stepSize;
        float3 p=origin+ray*t;
        if(curvedView) p=CloudCurvaturePhysicalPoint(p);
        uint sampleCandidates = t >= -1.0f && t <= CloudVolumeMaxDistance()+1.0f
            ? viewCutCandidates : 0xffffffffu;
        float cutResidual = 1.0f;
        bool cutPretested = pretestOpenCore && sampleCandidates != 0u;
        [branch] if (cutPretested)
        {
            cutResidual = AtmosphereCutDensityMasked(CloudCurvatureEffectPoint(p), sampleCandidates);
            // Use the original exact residual, including caps and irregular
            // edges. Only an entirely empty core skips weather/shape/noise.
            // No ray nodes are moved or removed, and views counts this node.
            [branch] if (cutResidual == 0.0f)
            {
                ++views;
                continue;
            }
        }
        if(includeMiddle && p.y>middleBounds.x && p.y<middleBounds.y)
        {
            float footprint=max(CloudTierFilterStep(t,steps,quality)*.35f,t*2.0f/max(float(height),1.0f));
            float density=SampleMiddleCloudDensity(p,footprint,middleBounds);
            if(density>0.0f && atmosphereCutMeta.x>.5f && sampleCandidates!=0u)
                density*=cutPretested ? cutResidual : AtmosphereCutDensityMasked(CloudCurvatureEffectPoint(p),sampleCandidates);
            ++views;
            if(density<=.0001f) continue;
            float tau=0.0f;
            float2 nearSample=float2(density,0);
            if(traceLight)
            {
                tau=MiddleCloudLightOpticalDepth(p,lightDirection,footprint,middleBounds,middleSunCounts[tier],
                    middleEnhancement,nearSample);
                lights+=middleSunCounts[tier];
            }
            float middleHeight=saturate((p.y-middleBounds.x)/(middleBounds.y-middleBounds.x));
            float3 lighting=MiddleCloudLighting(density,nearSample,middleHeight,tau,stepSize,
                middlePhases,directColor,middleEnhancement);
            if(beamCloudEndIntensity.w>0.0f) lighting+=CloudBeamLocalRadiance(CloudCurvatureEffectPoint(p));
            float segmentT=exp(-density*.028f*stepSize);
            float contribution=transmittance*(1.0f-segmentT);
            color+=lighting*contribution;
            sumDistance+=t*contribution;sumSun+=exp(-tau)*contribution;weight+=contribution;
            transmittance*=segmentT;
            if(transmittance<.01f) break;
            continue;
        }
        float h; float4 structure; float4 viewRelief; float altitudeOffset; float viewFineWeight;
        float footprint = max(CloudTierFilterStep(t,steps,quality)*.35f, t*2.0f/max(float(height),1.0f));
        float density = SampleVolumeDensity(p,footprint,float2(-1,-1),-1.0f,
            allowLayoutSkip,h,structure,viewRelief,altitudeOffset,viewFineWeight);
        // The light path applies the same residual at its own world sample.
        [branch] if (atmosphereCutMeta.x > .5f && density > 0.0f)
        {
            [branch] if (sampleCandidates != 0u)
            {
                // A surviving point reuses the exact pretest result; other
                // paths still evaluate the cut only after positive density.
                [branch] if (!cutPretested)
                    cutResidual = AtmosphereCutDensityMasked(CloudCurvatureEffectPoint(p), sampleCandidates);
                density *= cutResidual;
            }
        }
        ++views;
        if ((int)(cloudDiagnosticParams.x+.5f)==9)
            structure.xyz=float3(stepSize/32.0f,footprint/8.0f,h)*structure.w;
        structureSum += structure*stepSize;
        sumDensity += density*stepSize;
        if (density <= .0001f) continue;
        int executed = 0;
        // With no celestial light, every direct scattering term is exactly zero.
        float sunTau = 0.0f;
        float nearDensity = density;
        float localRelief = 0;
)CVOLUME"
R"CVOLUME(        bool towerLight=viewRelief.w<0.0f && cloudVariant.x<-.5f;
        int lightCount=sunCounts[tier];
        if(towerLight) lightCount=max(lightCount,CloudLightStepBudget(12));
        if (traceLight) sunTau = CloudLightOpticalDepth(p,lightDirection,lightCount,allowLayoutSkip,
            viewRelief,viewFineWeight,executed,nearDensity,localRelief);
        // Large filtered lobes retain a restrained light/shadow response at
        // distance. Fine relief still follows the footprint-selected mip.
        localRelief *= lobeDetail ? lerp(1.0f,.55f,smoothstep(1100.0f,1700.0f,t)) :
            1.0f-smoothstep(1100.0f,1700.0f,t);
        lights += executed;
        // Shadow tuning changes incident light only; the view ray still uses
        // the original density/extinction for opacity and cloud silhouettes.
        [branch] if (cloudMaterialLighting.x != 1.0f) sunTau *= cloudMaterialLighting.x;
        float sunlight = exp(-sunTau);
        float segmentTau = density*VolumeExtinction()*stepSize;
        float segmentT = exp(-segmentTau);
        float3 ambient=0.0f,directLighting=0.0f,multipleLighting=0.0f;
        bool budgetLighting=cloudDistanceLodControls.z>.5f && cloudHighDistanceControls.w>0.0f &&
            cloudVariant.x<-.5f && diagnosticView==0 && cloudRegimeDebugParams.x<.5f && cloudRegimeDebugParams.y>=0.0f;
        [branch] if(!(towerLight && budgetLighting)) {
        // Three scattering orders, with decreasing extinction and anisotropy.
        float singleScattering = phase0*sunlight;
        float multipleScattering = .5f*phase1*exp(-sunTau*.5f) +
            .25f*(1.0f/12.5663706f)*exp(-sunTau*.25f);
        [branch] if (developedLighting)
        {
            // Independent scattering/extinction reductions for orders 1/2.
            // Integrate each source over this segment before combining it.
            // Only base-order extinction updates view transmittance/opacity.
            // Thin segments approach the original .5/.25 scattering weights.
            // Let secondary light bridge the mid-depths; keep exponential
            // attenuation at every order so deeply shielded regions stay dark.
            float2 extinctionScale = float2(.48f,.2304f);
            float2 orderOpacity = float2(CloudSegmentOpacity(segmentTau*extinctionScale.x),
                CloudSegmentOpacity(segmentTau*extinctionScale.y));
            float2 orderWeight = (float2(.5f,.25f)/extinctionScale)*orderOpacity /
                max(CloudSegmentOpacity(segmentTau),.000001f);
            multipleScattering = orderWeight.x*phase1*exp(-sunTau*extinctionScale.x) +
                orderWeight.y*phase2*exp(-sunTau*extinctionScale.y);
        }
        ambient = max(lerp(cloudAmbientBottom.rgb,cloudAmbientTop.rgb,h),0.0f);
        // Bounded local fill occlusion, not a second shadow ray or a normal.
        // Reuse the existing nearest light sample; dense folds get less flat fill.
        ambient *= lerp(1.0f,.62f,saturate((density+nearDensity)*.9f));
        // Bounded artistic relief. Brightening remains inside direct light's
        // Beer shadow; concavities lose some fill without turning black.
        float cavity = max(-localRelief,0.0f);
        ambient *= 1.0f-.35f*cavity;
        [branch] if (developedLighting && !budgetLighting)
        {
            // Combine the two geometric depth cues before attenuation. Their
            // separate dark multipliers used to erase the intervening grays.
            // This bounded shape cue is not a second optical-depth integral.
            float localBurden = max(viewRelief.x,0.0f)*VolumeExtinction()*.34f;
            float canopyBurden = max(viewRelief.w,0.0f)*VolumeExtinction()*.025f;
            float skyAccess = exp(-sqrt(localBurden*localBurden+canopyBurden*canopyBurden));
            float heightAccess = smoothstep(.12f,.90f,h)*.30f;
            skyAccess += (1.0f-skyAccess)*heightAccess;
            ambient = max(lerp(cloudAmbientBottom.rgb,cloudAmbientTop.rgb,h),0.0f)*
                lerp(.56f,1.0f,saturate(skyAccess))*(.98f+.12f*localRelief);
        }
        [branch] if (!LegacyCloudMode())
        {
            // Height-dependent sky occlusion replaces stacked legacy darkening.
            // Direct and multiple scattering still use the true light-ray tau.
            // This bounded ambient approximation adds no texture/light samples.
            float heightAccess = smoothstep(.05f,.85f,h);
            float skyAccess = lerp(1.0f-cloudVariant.w,1.0f,heightAccess);
            float localAccess = lerp(1.0f,.85f,saturate((density+nearDensity)*.5f));
            ambient = max(lerp(cloudAmbientBottom.rgb,cloudAmbientTop.rgb,h),0.0f)*
                skyAccess*localAccess;
        }
        // Golden exposed lobes, red-orange deeper scattering, violet ambient
        // folds. All warm energy still follows direct light and cloud opacity.
        float fireWindow = saturate(cloudAmbientBottom.w);
        float3 singleTint = lerp(float3(1,1,1),float3(1.12f,1.35f,1.65f),fireWindow*sunlight);
        float3 multipleTint = lerp(float3(1,1,1),float3(1.0f,.62f,.72f),fireWindow);
        float directReliefGain = developedLighting ? .40f : .65f;
        float multipleCavityGain = developedLighting ? .18f : .35f;
        directLighting = directColor*singleTint*singleScattering*
            (6.0f*(1.0f+directReliefGain*localRelief));
        multipleLighting = directColor*multipleTint*multipleScattering*
            (6.0f*(1.0f-multipleCavityGain*cavity));
        }
        [branch] if(towerLight)
            TowerIncidentLight(h,localRelief,density,nearDensity,sunTau,phase0,phase1,
                towerDirect,towerBounce,towerSkyTop,towerSkyBottom,ambient,directLighting,multipleLighting);
        [branch] if(towerLight && farSample && highSunFill>0.0f) {
            float farWeight=smoothstep(.5f,1.0f,CloudDistanceLodBlend(t).y)*highSunFill;
            float exposed=saturate(localRelief*1.6f);
            float sheltered=saturate(-localRelief*1.8f);
            // The input is measured at the view point. Bulk occlusion saturates
            // before the core, while the gradient separates adjoining sunlit folds.
            float blocked=sunTau/(sunTau+2.5f);
            ambient*=1.0f-farWeight*blocked*(.18f+.25f*sheltered);
            directLighting*=1.0f+farWeight*(.22f*exposed-.15f*sheltered);
            multipleLighting*=1.0f-.16f*farWeight*blocked*sheltered;
        }
        [branch] if (cloudMaterialLighting.y != 1.0f) ambient *= cloudMaterialLighting.y;
        [branch] if (cloudMaterialLighting.z != 1.0f) multipleLighting *= cloudMaterialLighting.z;
        [branch] if (any(cloudMaterialTint.rgb != 1.0f) || any(cloudMaterialStormTint.rgb != 1.0f))
        {
            // Preserve the incident sun/moon/sunset palette. Only differing
            // material tints need another authoritative local weather lookup.
            float3 materialTint = cloudMaterialTint.rgb;
            [branch] if (any(cloudMaterialTint.rgb != cloudMaterialStormTint.rgb))
            {
                ResolvedCloudField tintWeather = ResolveAuthoritativeCloudField(p.xz);
                float stormTintWeight = saturate(tintWeather.convection*tintWeather.instability);
                materialTint = lerp(materialTint,cloudMaterialStormTint.rgb,stormTintWeight);
            }
            ambient *= materialTint;
            directLighting *= materialTint;
            multipleLighting *= materialTint;
        }
        float3 lighting = ambient+directLighting+multipleLighting;
        [branch] if(beamCloudEndIntensity.w>0.0f)
            lighting+=CloudBeamLocalRadiance(CloudCurvatureEffectPoint(p));
        float extinction = density*VolumeExtinction();
        float3 emissionSource = StormCloudEmissivity(p,footprint,density,altitudeOffset)/max(extinction,.00001f);
        float contribution = transmittance*(1.0f-segmentT);
        color += (lighting+emissionSource)*contribution;
        [branch] if (diagnosticView >= 10 && diagnosticView <= 15)
        {
            float3 component = diagnosticView==15 ? emissionSource : (diagnosticView==10 ? directLighting :
                (diagnosticView==13 ? ambient : (diagnosticView==14 ? multipleLighting : ambient+multipleLighting)));
            float value = dot(component,float3(.2126f,.7152f,.0722f));
            if (diagnosticView==12) value = .5f+.5f*localRelief;
            lightingDiagnosticSum += value*contribution;
        }
        sumDistance += t*contribution; sumSun += sunlight*contribution; weight += contribution;
        transmittance *= segmentT;
        if (transmittance < .01f) break;
    }
    // All tiers have already been composed front-to-back, including
    // distance fading in their density. Their shared centroid drives history.
    cloudGuide = float2(1.0f-transmittance, (1.0f-transmittance)*sumDistance/max(weight,.00001f));
)CVOLUME"
R"CVOLUME(    // The opacity-weighted cloud distance already used for fog and history
    // also estimates the intervening *clear* air. Work on associated radiance
    // so partial cloud coverage and the transmitted sky retain their weights.
    [branch] if (cloudVariant.x < -.5f && !(cloudBrushDomain.w > .5f && cloudBrushBounds.z > .5f) && weight > .00001f)
    {
        float clearAirPath = max(sumDistance / weight - 340.0f, 0.0f);
        float wet = saturate(max(atmosphereSkyParams3.x, atmosphereSkyParams3.y));
        float daylight = smoothstep(-.055f, .18f, fogSunDirection.y);
        float lowAir = exp2(-max(origin.y, 0.0f) / 1700.0f);
        // In this compressed world 3 km is already the open-sea horizon.
        // At 1/2/3 km and sea level the clear-air weights are .070/.166/.253.
        // Wet weather hands visibility to the regional rain and sea fog.
        float amount = (1.0f - exp2(-clearAirPath / 6330.0f)) *
            lowAir * daylight * (1.0f - wet) * (1.0f - wet);
        float3 airColor = lerp(max(atmosphereSkyParams1.rgb,0.0f),
            max(atmosphereSkyParams0.rgb,0.0f),saturate(.19f+max(ray.y,0.0f)*.52f));
        color = lerp(color,airColor * (1.0f-transmittance),amount);
    }
    optics.scatteringTransmittance = float4(color,transmittance);
    optics.metadata = float4(cloudGuide,1.0f,1.0f);
    float maxViews=max(float(totalCount),1.0f);
    int3 maximumSunCounts=sunCounts;
    if(cloudVariant.x<-.5f) maximumSunCounts=max(sunCounts,CloudLightStepBudget(12));
    float maxLights=max(float(tierCounts.x*maximumSunCounts.x+tierCounts.y*maximumSunCounts.y+tierCounts.z*maximumSunCounts.z),1.0f);
    costDiagnostic=float4(float(views)/maxViews,float(lights)/maxLights,
        float(views+lights)/(maxViews+maxLights),transmittance<.01f);
    opticalDiagnostic = float4(saturate(sumDensity*.02f),transmittance,sumSun/max(weight,.00001f),saturate(-log(max(transmittance,.00001f))*.2f));
    structureDiagnostic = structureSum.xyz/max(structureSum.w,.00001f);
    if (diagnosticView >= 10 && diagnosticView <= 15)
    {
        // Radiance components use the same exposure-free display curve.
        // LOCAL is a visible-opacity-weighted signed cue: midgray is neutral.
        float value = diagnosticView==12 ? lightingDiagnosticSum/max(weight,.00001f) : lightingDiagnosticSum;
        if (diagnosticView!=12) value = value/(1.0f+value);
        if (weight<=.00001f) value = 0;
        structureDiagnostic = value.xxx;
    }
    return optics;
}


CloudOptics IntegrateCloudOpticsSampled(float2 uv,float hardwareDepth,bool stableSamples,bool allowLayoutSkip,
    out float4 costDiagnostic,out float4 opticalDiagnostic,
    out float3 structureDiagnostic,out float2 cloudGuide)
{
    // The low-resolution cache remains low-only. A combined cache would leak
    // middle-cloud radiance into neighboring non-overlap reconstruction pixels.
    return IntegrateCloudOpticsSampledInternal(uv,hardwareDepth,stableSamples,allowLayoutSkip,false,
        costDiagnostic,opticalDiagnostic,structureDiagnostic,cloudGuide);
}
CloudOptics IntegrateCloudOpticsOrdered(float2 uv,float hardwareDepth,
    out float4 costDiagnostic,out float4 opticalDiagnostic,
    out float3 structureDiagnostic,out float2 cloudGuide)
{
    return IntegrateCloudOpticsSampledInternal(uv,hardwareDepth,true,false,true,
        costDiagnostic,opticalDiagnostic,structureDiagnostic,cloudGuide);
}
CloudOptics IntegrateCloudOptics(float2 uv, float hardwareDepth,
    out float4 costDiagnostic, out float4 opticalDiagnostic,
    out float3 structureDiagnostic, out float2 cloudGuide)
{
    return IntegrateCloudOpticsSampled(uv,hardwareDepth,false,false,
        costDiagnostic,opticalDiagnostic,structureDiagnostic,cloudGuide);
}

)CVOLUME";

#pragma once
#include "pirate_voyage_cloud_bank_shape_shader.h"
#include "pirate_voyage_octahedral_shader.h"
#include "pirate_voyage_rain_shaft_budget.h"

namespace VoyageCloudBankRecipe {
inline constexpr const char* marker="float SampleTowerCumulus(";
inline constexpr const char* bankSampling=R"VBANK(
// Hemispheric fill for marine cloud shadows. The solar beam keeps its own
// spectrum and optical depth, even on clouds opposite the sun.
float4 VoyageCloudSkyFill(float3 ray)
{
    float3 sun=normalize(fogSunDirection.xyz+float3(.0001f,.0001f,.0001f));
    float2 bearing=sun.xz*rsqrt(max(dot(sun.xz,sun.xz),.0001f));
    float sector=smoothstep(.10f,.96f,dot(ray.xz,bearing));
    float twilight=smoothstep(-.18f,-.055f,sun.y)*(1.f-smoothstep(.09f,.34f,sun.y));
    float daylight=smoothstep(.12f,.40f,sun.y)*saturate(atmosphereSkyParams0.a);
    float forward=smoothstep(-.18f,.93f,dot(ray,sun));
    float obscuration=max(max(atmosphereSkyParams3.x,atmosphereSkyParams3.y),
                          max(atmosphereSkyParams2.y,atmosphereSkyParams3.w));
    float clear=(1.f-smoothstep(.16f,.86f,obscuration))*(1.f-saturate(atmosphereSkyParams2.w));
    // The existing sunward cloud shadow already sees blue overhead skylight.
    // Admit warm horizon bounce without losing the separation below the rim.
    float duskWeight=(.94f-.46f*sector*sector)*twilight*clear;
    float dayWeight=.58f*daylight*clear;
    float3 duskTint=lerp(float3(.61f,.60f,1.68f),float3(1.35f,.96f,.87f),sector*sector);
    float3 dayTint=lerp(float3(.73f,.91f,1.28f),float3(1.07f,1.02f,.96f),forward*forward);
    return float4(duskTint*duskWeight+dayTint*dayWeight,duskWeight+dayWeight);
}

float3 VoyageCloudFillDelta(float3 light,float4 fill)
{
    return dot(light,float3(.2126f,.7152f,.0722f))*fill.rgb-light*fill.a;
}
)VBANK"
R"VBANK(
float VoyageHighAutoWeight()
{
    uint packed=(uint)max(cloudMaterialLightning.w-2.f,0.f);
    return float(packed&1023u)*(1.f/1023.f);
}

// The cirrus sheets live well outside the surface-weather domain. Give the
// upper air its own advected mesoscale field, then admit only a broad, weak
// surface anomaly inside the map. No edge row is extruded over the open sea.
ResolvedCloudField VoyageHighWeatherAt(float2 xz)
{
    float weight=VoyageHighAutoWeight();
    [branch] if(weight<=0.f)return ResolveAuthoritativeCloudField(xz);
    uint phase=(uint)(cloudMaterialLightning.w-2.f)>>10;
    float2 phaseOffset=(float2(phase&63u,phase>>6)-31.5f)*321.f;
    float2 advected=xz+phaseOffset-highCloudWindParams.xy*56.f;
    float2 p=float2(.80f*advected.x+.60f*advected.y,-.60f*advected.x+.80f*advected.y);
    float synoptic=Noise2D(p/float2(6900.f,4800.f),319.f);
    float humidityWave=Noise2D(p/float2(3200.f,2750.f)+float2(.63f*synoptic,-.41f*synoptic),733.f);
    float humidity=smoothstep(.16f,.84f,.64f*synoptic+.36f*humidityWave);
    float surface=0.f;
    float2 mapUv=xz*weatherFieldWorldParams.z+.5f;
    float edge=.5f-max(abs(mapUv.x-.5f),abs(mapUv.y-.5f));
    float influence=smoothstep(.06f,.20f,edge);
    [branch] if(influence>0.f) {
        // Four bilinear reads span about a kilometre on the voyage map; at
        // the innermost fade boundary every tap is still inside the domain.
        const float2 a=float2(.050f,.018f),b=float2(-.018f,.050f);
        float2 mean=(weatherFieldTexture.SampleLevel(weatherFieldSampler,mapUv+a,0.f).rg+
            weatherFieldTexture.SampleLevel(weatherFieldSampler,mapUv-a,0.f).rg+
            weatherFieldTexture.SampleLevel(weatherFieldSampler,mapUv+b,0.f).rg+
            weatherFieldTexture.SampleLevel(weatherFieldSampler,mapUv-b,0.f).rg)*.25f;
        surface=(dot(saturate(mean),float2(.35f,.65f))-.5f)*influence;
    }
    ResolvedCloudField high;
    // Thin, dry upper air should leave broad openings. The wettest upper
    // systems still support a resolved silver sheet and cellular ice.
    high.coverage=saturate(.05f+.68f*humidity*humidity*humidity+.09f*surface);
    high.moisture=.32f+.43f*humidity+.08f*surface;
    high.convection=.17f+.18f*humidityWave;
    high.instability=.28f+.29f*synoptic;
    high.cloudMass=high.coverage;
    high.regime=float3(.72f,.28f,0.f);
    [branch] if(weight<1.f) {
        ResolvedCloudField low=ResolveAuthoritativeCloudField(xz);
        high.coverage=lerp(low.coverage,high.coverage,weight);
        high.moisture=lerp(low.moisture,high.moisture,weight);
        high.convection=lerp(low.convection,high.convection,weight);
        high.instability=lerp(low.instability,high.instability,weight);
        high.cloudMass=lerp(low.cloudMass,high.cloudMass,weight);
        high.regime=lerp(low.regime,high.regime,weight);
    }
    return high;
}

struct VoyageCloudWeather {
    float rain;
    float rainOrFog;
    float pressure;
    float sunGain;
};

VoyageCloudWeather VoyageObserverWeather()
{
    VoyageCloudWeather result;
    result.rain=atmosphereSkyParams3.y;
    result.rainOrFog=max(result.rain,atmosphereSkyParams3.x);
    result.pressure=atmosphereSkyParams3.w;
    result.sunGain=1.f;
    return result;
}

// Density already reads the world weather. Carry its lighting terms out with
// the view sample; shadow-only callers need only the precipitation for shape.
VoyageCloudWeather VoyageWeatherAtCloud(ResolvedCloudField field)
{
    if(cloudMaterialLightning.w<.5f)return VoyageObserverWeather();
    ResolvedRainField rain=ResolveRainField(field);
    float fog=ResolveFogPotential(field);
    if(ManualRainFogControls().y<0.f)fog*=.55f+.45f*field.moisture;
    VoyageCloudWeather result;
    result.rain=rain.precipitation;
    result.rainOrFog=max(rain.precipitation,fog);
    result.pressure=saturate(.62f*field.cloudMass+.38f*rain.visibilityLoss);
    // The common celestial source includes a weather attenuation. Exchange its
    // weather factor at the cloud and leave solar elevation, palette and moon alone.
    float storm=saturate(.72f*field.convection+.28f*field.instability);
    float source=(1.f-.18f*storm)*(1.f-.15f*rain.precipitation);
    float observer=(1.f-.18f*saturate(atmosphereSkyParams2.y))*(1.f-.15f*saturate(atmosphereSkyParams3.y));
    result.sunGain=cloudLightDirection.w<.5f ? source/observer : 1.f;
    return result;
}

float SampleVoyageCloudBank(float2 uv,float h,float depth,float footprint,float2 lodOverride,
    float coverage,float wet,float convective,out float4 structure,out float4 relief)
{
    structure=0;relief=0;
    if(h<.0f || h>1.68f)return 0.f;
    float2 wind=LowCloudWindDirection();
    float4 coord=BankMapCoordinates(uv.x,uv.y,wind.x,wind.y);
    float lod=lodOverride.x>=0.f ? lodOverride.x : CloudNoiseLod(log2(max(1.f,footprint*192.f/cloudUnifiedGeometry.y)));
    float4 region=cloudHeightNoise.SampleLevel(cloudNoiseSampler,coord.xy,max(lod-1.f,0.f));
    float4 rolls=cloudHeightNoise.SampleLevel(cloudNoiseSampler,coord.zw,lod);
    float heavyPatch=BankHeavyPatch(wet,convective,region,rolls);
    float4 envelope=BankEnvelope(coverage,wet,convective,region,rolls,heavyPatch);
    float vertical=(h-envelope.x)/envelope.y;
    if(envelope.z<=0.f || vertical<-.16f || vertical>1.22f)return 0.f;
    float detailLod=lodOverride.y>=0.f ? lodOverride.y :
        CloudNoiseLod(log2(max(1.f,footprint*550.f/cloudUnifiedGeometry.y)));
    float y=h*depth/cloudUnifiedGeometry.y;
    float2 detailUv=float2(uv.x*1.83f+uv.y*.31f+y*.87f,uv.y*2.04f-uv.x*.23f-y*1.31f);
    float4 folds=cloudPlaneNoise.SampleLevel(cloudNoiseSampler,detailUv,detailLod);
    // Trace small undercut folds in the lower third. The rain source
    // follows the same two channels of the height map. A density probe
    // from the light and one from the camera use this same displacement.
    float flow=smoothstep(.38f,.94f,wet)*smoothstep(.39f,.85f,coverage);
    float skirt=flow*(1.f-smoothstep(.19f,.69f,vertical));
    float ingress=0.f,eddy=0.f,scud=0.f,windFace=0.f;
    float billow=0.f,turnLight=0.f;
    [branch] if(skirt>.001f) {
        // Shear condensate in the transport direction. Three points
        // along a short streamline stretch one eddy without rotating
        // world coordinates or changing the phase of the distant sky.
        float2 front=wind*(y*.56f+.011f*(folds.y-folds.z));
        float2 axis=uv+front+.018f*(folds.zw-.5f);
        float2 turn=float2(2.33f*wind.x+1.06f*wind.y,2.33f*wind.y-1.06f*wind.x);
        float3 seam=float3(2.33f*axis.x+1.06f*axis.y+.19f,y*2.57f+.273f,
                          2.33f*axis.y-1.06f*axis.x-.56f);
        float3 slip=float3(turn.x,-.34f,turn.y)*(.011f+.012f*rolls.y);
        float mip=max(0.f,lod-.12f);
        float4 middle=cloudBaseNoise.SampleLevel(cloudNoiseSampler,seam,mip);
        float4 lead=cloudBaseNoise.SampleLevel(cloudNoiseSampler,seam+slip,mip+.13f);
        float4 trail=cloudBaseNoise.SampleLevel(cloudNoiseSampler,seam-slip*1.36f,mip+.26f);
        float4 swirl=middle*.44f+lead*.31f+trail*.25f;
        // The two sides of a low roll see different amounts of clear
        // air. Read the curl and slope from the same advected volume
        // used to define its density, including for secondary rays.
        windFace=clamp(1.46f*(lead.y-trail.y)+.57f*(lead.w-trail.w),-.68f,.68f);
        float streak=1.03f*(middle.z-.477f)-.52f*(middle.w-.479f);
        float pocket=(lead.x+trail.x)*.5f-middle.x;
        scud=clamp(streak+.59f*windFace-.82f*pocket,-.54f,.54f);
        // Under the shelf, smaller wind-sheared rolls entrain clear air
        // into the same noisy boundary as the rain-bearing condensate.
        // Work in advected 3D cloud coordinates. A little differential
        // drift between scales keeps the smaller curls from being frozen.
        float2 fetch=axis+(.009f+1.9f/cloudUnifiedGeometry.y)*lowCloudWindParams.xy;
        float3 knot=float3(8.31f*fetch.x-5.32f*fetch.y,5.51f*y,
                           8.31f*fetch.y+5.32f*fetch.x);
        knot+=float3(.64f*scud+.16f*eddy,.32f*(swirl.y-.467f),.41f*windFace);
        float4 detail=cloudDetailNoise.SampleLevel(cloudNoiseSampler,
            knot*float3(1.61f,1.18f,1.40f)+.103f*swirl.zyw,max(0.f,detailLod-1.71f));
        float4 dry=detail-float4(.483f,.479f,.479f,.5f);
        float ridge=abs(dry.x+.31f*dry.y)-.13f;
        float skirtPass=1.f-smoothstep(2.09f,4.66f,detailLod);
        billow=skirtPass*clamp(.84f*dry.x-.63f*dry.y+.29f*dry.z+.72f*dry.w-.65f*ridge,-.52f,.52f);
        turnLight=skirtPass*clamp(.39f*dry.x+.64f*dry.y+.41f*dry.z-.71f*dry.w-.92f*ridge,-.52f,.52f);
        float humid=.67f*rolls.z+.33f*rolls.w;
        eddy=.53f*(swirl.z-.477f)+.31f*(swirl.w-.479f)+.15f*(folds.w-folds.y);
        ingress=clamp(.79f*(swirl.x-.734f)+.32f*(swirl.y-.467f)+.26f*(lead.z-trail.z)+
            .53f*eddy+.43f*(humid-.5f),-.44f,.44f);
    }
    // The sheet drains at the sides of a roll. A band remains at
    // the lowered wet core while the ventilated side opens in shreds.
    float lateral=.39f*(folds.w-.5f)-.56f*(folds.y-.5f)+.53f*eddy;
    float curl=clamp(.38f*(rolls.w-rolls.x)+.39f*(rolls.z-.5f)+lateral,-.61f,.61f);
    float steep=abs(ingress+.33f*eddy);
    float fringe=1.f-smoothstep(.03f,.38f,vertical);
    float lift=skirt*(ingress*.39f+.101f*(folds.x-.5f)+.126f*curl+.152f*fringe*scud);
    float mixing=skirt*(1.f-smoothstep(.016f,.26f,vertical));
    lift+=mixing*(.132f*billow+.036f*turnLight);
    float face=vertical+lift;
    float body=BankCondensate(h+lift*envelope.y,envelope,folds)*(1.f+.62f*heavyPatch);
    float interval=smoothstep(.17f,.73f,.60f*region.z+.24f*rolls.w+.16f*region.x);
    float drain=flow*(1.f-.72f*heavyPatch);
    float fold=saturate(.52f*folds.y+.48f*folds.z+.34f*(folds.w-folds.x));
    float vent=smoothstep(.28f,.81f,.44f*interval+.27f*rolls.y+.48f*fold-.72f*ingress);
    float edge=.052f+.217f*vent*vent+.061f*(folds.z-folds.y);
    float floorAir=1.f-smoothstep(edge-.088f,edge+.168f,face);
    float cleft=smoothstep(-.083f,.34f,-.81f*curl-.49f*ingress+.23f*steep);
    float throat=smoothstep(-.06f,.325f,-scud-.56f*ingress);
    float erode=drain*floorAir*(.08f+.38f*vent+.28f*cleft+.24f*throat);
    erode=saturate(erode-.46f*mixing*floorAir*billow);
    // Taper the displacement at the conservative clipping plane.
    // Preserve the filtered density when the pixels cover the eddies.
    body*=(1.f-erode)*(1.f+skirt*.61f*ingress)*
        lerp(1.f,smoothstep(-.159f,.012f,vertical),flow);
    structure=float4(float3(region.x,wet,saturate(vertical))*body,body);
    // The bank uses the same log-spaced near-sun nodes and angular phase as
    // the towers; the height used for skylight is its own local column height.
    relief=float4(body*depth*.13f,lod,detailLod,-1.f);
    return body;
}

float VoyageHorizonLimit()
{
    // Preserve the authored near trace budget. Only the sparse remote optical
    // hulls reach the geometrical horizon of the calibrated planet.
    return cloudHighDistanceControls.w*120000.f;
}

)VBANK"
R"VBANK(
// SeaLight R2. In cloud-local coordinates x follows the flow, y is across,
// and z is height. All views, probe rays and shadow rays sample one volume.
float SeaBankBillow(float3 c,float seed,float growth,float lod)
{
    float3 offset=frac(seed*float3(13.37f,5.19f,8.73f));
    float3 tc=c*float3(1.46f,1.51f,.82f)+offset;
    float4 edge=cloudBaseNoise.SampleLevel(cloudNoiseSampler,tc,lod);
    float4 small=cloudBaseNoise.SampleLevel(cloudNoiseSampler,tc*2.47f+float3(.73f,.24f,.37f),lod+1.3f);
    float h=c.z;
    float knee=smoothstep(.02f,.6f,h);
    // Condensation has a common floor. Above it local buoyancy splits the
    // rising heads, while wind shears the upper margins downwind.
    float3 d=c+float3(.114f*(edge.g-edge.b),.10f*(edge.r-edge.g),.13f*(edge.b-edge.r));
    float exposure=frac(73.f*seed+.157f);
    d.z/=lerp(.58f,1.06f,smoothstep(.16f,.9f,exposure+growth*.15f));
    d.x-=(.045f+.11f*growth)*knee*knee;
    float branchSeed=frac(17.31f*seed+.19f);
    float side=branchSeed<.5f?-1.f:1.f;
    float updraft=frac(7.16f*seed+.38f);
    float crown=.42f+.22f*updraft+.075f*growth;
    float headX=-.17f+.105f*branchSeed;
    float floorLobe=TowerCumulusLobe(d.x+.017f,d.y,d.z-.122f,
        .34f+.094f*exposure,.176f+.071f*updraft,.136f);
    float trunk=TowerCumulusLobe(d.x-headX,d.y-.025f*side,d.z-.31f,.201f,.182f,.298f);
    float top=TowerCumulusLobe(d.x-headX+.036f,d.y+.032f*side,d.z-crown,.139f,.133f,.235f);
    float arm=TowerCumulusLobe(d.x+.022f,d.y-.137f*side,d.z-.39f,.151f,.122f,.192f+.132f*branchSeed);
    float roll=TowerCumulusLobe(d.x-.155f,d.y+.064f*side,d.z-.249f,.193f,.141f,.206f);
    float puff=TowerCumulusLobe(d.x-.257f,d.y+.068f*side,d.z-(.33f+.18f*branchSeed),.102f,.107f,.153f);
    float lip=TowerCumulusLobe(d.x+.27f,d.y+.08f*side,d.z-(crown-.114f),.101f,.096f,.162f);
    float shell=max(max(max(trunk,top),max(arm,roll)),max(max(lip,puff),floorLobe*.69f));
    float erode=.63f*(edge.g-edge.a)+.48f*(small.r-small.b)+.22f*(small.g-small.a);
    float base=smoothstep(-.038f,.072f,h+.045f*(edge.g-edge.r));
    float boundary=max(abs(c.x)/.515f,abs(c.y)/.328f);
    return smoothstep(-.16f,.75f,shell+erode-.13f)*base*(1.f-smoothstep(.88f,1.f,boundary))*
           (1.f-smoothstep(.94f,1.03f,h));
}

float3 IntegrateSeaBank(float3 p,float3 delta,float3 solar,float3 metric,float seed,
                        float growth,float pixelSize,bool shadowRay)
{
    // Intersect a conservative local box before integrating the broken edge.
    float3 inv=(step(0.f,delta)*2.f-1.f)/max(abs(delta),.0000001f);
    float3 a=(float3(-.515f,-.328f,-.085f)-p)*inv;
    float3 b=(float3(.515f,.328f,1.03f)-p)*inv;
    float3 nearD=min(a,b),farD=max(a,b);
    float begin=max(0.f,max(nearD.x,max(nearD.y,nearD.z)));
    float finish=min(1.f,min(farD.x,min(farD.y,farD.z)));
    if(finish<=begin)return 0.f;
    float3 lightStep=solar*metric;
    lightStep*=.13f*rsqrt(max(dot(lightStep,lightStep),1.e-16f));
    float lod=clamp(log2(max(1.f,pixelSize*64.f)),0.f,3.6f);
    // Retain dense sampling in nearby cell crossings. Once the projected
    // footprint exceeds the crown detail, integrate the filtered hull.
    float projected=smoothstep(.023f,.092f,pixelSize);
    float count=shadowRay ? 9.f : floor(14.5f-5.f*projected);
    float width=(finish-begin)/count;
    float depth=0.f,lit=0.f,moment=0.f,visible=0.f;
    [loop] for(int j=0;j<int(count);++j) {
        float t=begin+(float(j)+.5f)*width;
        float3 x=p+delta*t;
        float density=SeaBankBillow(x,seed,growth,lod);
        if(density<=.00001f)continue;
        float weight=density*width;
        moment+=t*weight;
        [branch] if(!shadowRay) {
            float occlusion=SeaBankBillow(x+lightStep,seed,growth,lod+.3f);
            float broad=SeaBankBillow(x+lightStep*2.36f,seed,growth,lod+.8f);
            float direct=exp(-1.74f*occlusion-.97f*broad);
            float ambient=smoothstep(.02f,.68f,x.z);
            float front=weight*exp(-depth*length(delta)*8.f);
            lit+=front*(.14f+.35f*ambient+.54f*direct);
            visible+=front;
        }
        depth+=weight;
    }
    return float3(depth,saturate(lit/max(visible,1.e-8f)),moment/max(depth,1.e-8f));
}
)VBANK"
R"VBANK(
float4 VoyageHorizonOptics(float3 origin,float3 ray,float bridgeWeight,float limit,bool transmissionOnly,out float moment)
{
    moment=0.f;
    float4 result=float4(0,0,0,1);
    float nearEdge=CloudVolumeFadeStart(),nearEnd=CloudVolumeMaxDistance();
    if(limit<=nearEdge || cloudMiddleShape.w<.5f || cloudHighDistanceControls.w<=0.f)return result;
    float2 bounds=CloudLayerBounds();
    float depth=bounds.y-bounds.x;
    float2 support=float2(bounds.x,bounds.x+3.05f*depth);
    float2 interval=WorldCurvatureCloudViewInterval(origin,ray,support,limit);
    float start=max(nearEdge,interval.x),end=interval.y;
    if(end<=start)return result;
    // A downwards ray can encounter the far side of the cloud shell after
    // passing through the planet. Only the near side of the sea is visible.
    if(ray.y<0.f && origin.y>=0.f) {
        float2 sea;
        if(CloudPlanetShellRoots(origin,ray,0.f,sea) && sea.x>=0.f)end=min(end,sea.x);
    }
    if(end<=start)return result;
    float scale=cloudUnifiedGeometry.y;
    float cellSize=scale*2.60f;
    float2 wind=LowCloudWindDirection();
    float2 cloudOrigin=(origin.xz-lowCloudWindParams.xy*56.f)/scale;
    float2 gridOrigin=VoyageGroupAxes(cloudOrigin.x,cloudOrigin.y).xy;
    float2 gridRay=float2(.8f*ray.x+.6f*ray.z,-.6f*ray.x+.8f*ray.z)/cellSize;
    float2 gridPoint=gridOrigin+gridRay*start;
    float2 cell=floor(gridPoint+.5f),direction=sign(gridRay);
    float2 dt=1.f/max(abs(gridRay),1.e-10f);
    float2 boundary=start+abs(cell+.5f*direction-gridPoint)*dt;
    if(abs(gridRay.x)<1.e-10f)boundary.x=1.e30f;
    if(abs(gridRay.y)<1.e-10f)boundary.y=1.e30f;
    float3 sun=normalize(cloudLightDirection.xyz+float3(.00001f,0,0));
    float3 air=lerp(max(atmosphereSkyParams1.rgb,0.f),max(atmosphereSkyParams0.rgb,0.f),.10f);
    // The clear path between the observer and a remote bank scatters the
    // same sky radiance as the open gap beside it, including sunset azimuth.
    float3 skyAlongRay=EvaluateAtmosphericSkyCore(ray,atmosphereSkyParams0,atmosphereSkyParams1,
        atmosphereSkyParams2,atmosphereSkyParams3,nightSkyParams.w,fogSunDirection.xyz,
        fogSunColorIntensity.rgb,paletteHorizonTint.rgb,paletteSunsetTint.rgb,
        paletteNightTint.rgb,paletteSunTint.rgb);
    float daylight=smoothstep(-.045f,.15f,sun.y)*(1.f-saturate(cloudLightDirection.w));
    float lowSun=1.f-smoothstep(.16f,.40f,sun.y);
    float backlight=smoothstep(-.25f,.85f,dot(sun,ray));
    float clearDay=daylight*(1.f-smoothstep(.15f,.66f,max(atmosphereSkyParams3.x,atmosphereSkyParams3.y)));
    float4 skyFill=VoyageCloudSkyFill(ray);
    float3 diffuse=max(cloudAmbientBottom.rgb,.12f*air);
    float3 beam=max(cloudLightColorIntensity.rgb,0.f)*cloudLightColorIntensity.a;
    bool octahedral=(((uint)cloudVolumeReconstructionParams.w)&(1u<<22))!=0u;
    bool showOctahedral=(((uint)cloudVolumeReconstructionParams.w)&(1u<<23))!=0u &&
        !transmissionOnly && cloudRegimeDebugParams.y!=-21.f;
    float angularPixel=transmissionOnly ? .00465f : (cloudRegimeDebugParams.y==-21.f ?
        .06545f : 2.f/max(1.f,cloudVolumeReconstructionParams.z));
    float t=start;
    [loop] for(int i=0;i<96 && t<end && result.a>.025f;++i) {
        float next=min(end,min(boundary.x,boundary.y));
        float mid=(t+next)*.5f;
        float3 physical=CloudCurvaturePhysicalPoint(origin+ray*mid);
        ResolvedCloudField weather=ResolveAuthoritativeCloudField(physical.xz);
        float4 place=VoyageGroupPlacement(cell.x,cell.y,weather.coverage);
        float wet=smoothstep(cloudUnifiedHumidity.x,cloudUnifiedHumidity.y,weather.moisture);
        float convection=BankConvection(weather.convection,weather.instability);
        float deck=BankTransition(wet,convection)*wet*(1.f-convection);
        float3 startP=CloudCurvaturePhysicalPoint(origin+ray*t);
        float3 endP=CloudCurvaturePhysicalPoint(origin+ray*next);
        float h0=(startP.y-bounds.x)/depth,h1=(endP.y-bounds.x)/depth;
        float3 outflow=0.f;
        if(bridgeWeight>.0001f){
            outflow=VoyageStormChord(origin,ray,t,next,h0,h1,scale);
            if(bridgeWeight<1.f)outflow.x*=bridgeWeight;
        }
        [branch] if(next>t && (outflow.x>.0001f || ((place.w>.001f || deck>.015f) && weather.cloudMass>.001f))) {
            float3 lobe=0.f;
            float mass=0.f;
            float atlasShare=0.f;
            uint atlasFamily=VoyageOctFamily(place.z);
            float2 atlasLight=0.f;
            float towerShare=lerp(1.f,BankTowerShare(weather.coverage,wet,convection),BankTransition(wet,convection));
            [branch] if(place.w*towerShare>.001f) {
                float4 size=VoyageGroupScale(place.z,weather.convection,weather.instability);
                float2 a=gridOrigin+gridRay*t-cell-place.xy;
                float2 b=gridOrigin+gridRay*next-cell-place.xy;
                float2 xy=VoyageGroupCoordinates(a.x,a.y,place.z,wind.x,wind.y,size).xy;
                float2 xy1=VoyageGroupCoordinates(b.x,b.y,place.z,wind.x,wind.y,size).xy;
                float growth=saturate(TowerCumulusDevelopment(weather.moisture,weather.convection,weather.instability,place.z)
                    +TowerThermalChange(place.z,cameraPositionTime.w*cloudMaterialShape0.z));
                float heightScale=(1.13f+.59f*growth+.21f*place.z)*size.w;
                float base=size.z+(.105f+.053f*place.z)*size.w;
                float3 p=float3(xy,(h0-base)/heightScale),delta=float3(xy1-xy,(h1-h0)/heightScale);
                float3 endLocal=p+delta;
                float atlasWeight=0.f;
                float4 atlas=0.f;
                // Union of the R8 baker support and the original five lobes.
                [branch] if(octahedral && t>nearEdge && all(min(p,endLocal)<=float3(.50f,.31f,1.04f)) &&
                    all(max(p,endLocal)>=float3(-.54f,-.33f,-.095f))) {
                    float2 chord=VoyageOctFullChord(p.xzy,delta.xzy);
                    [branch] if(chord.x>0.f) {
                        atlasWeight=chord.x*smoothstep(nearEdge,nearEnd+.001f,t)*
                            VoyageOctEligibility(atlasFamily,cell,place,size,wind,gridOrigin,cellSize,origin.xz);
                        [branch] if(atlasWeight>0.f && chord.y>0.f) {
                            float3 inverseScale=1.f/float3(cellSize*size.xy,depth*heightScale);
                            float2 solarXY=VoyageGroupCoordinates(.8f*sun.x+.6f*sun.z,
                                -.6f*sun.x+.8f*sun.z,place.z,wind.x,wind.y,float4(1,1,0,1)).xy;
                            float3 localSun=normalize(float3(solarXY,sun.y)*inverseScale);
                            float footprint=mid*angularPixel*max(inverseScale.x,max(inverseScale.y,inverseScale.z));
                            float mip=clamp(log2(max(1.f,footprint*(128.f/1.64f))),0.f,7.f);
                            atlas=VoyageOctSample(p.xzy,delta.xzy,localSun.xzy,mip,atlasFamily,transmissionOnly);
                        }
                    }
                }
)VBANK"
R"VBANK(
                [branch] if(atlasWeight<1.f && all(min(p,endLocal)<=float3(.515f,.328f,1.03f)) &&
                    all(max(p,endLocal)>=float3(-.515f,-.328f,-.085f))) {
                    float2 solarXY=VoyageGroupCoordinates(.8f*sun.x+.6f*sun.z,
                        -.6f*sun.x+.8f*sun.z,place.z,wind.x,wind.y,float4(1,1,0,1)).xy;
                    float3 metric=1.f/float3(cellSize*size.xy,depth*heightScale);
                    float filterSize=mid*angularPixel*max(metric.x,max(metric.y,metric.z));
                    lobe=IntegrateSeaBank(p,delta,float3(solarXY,sun.y),metric,place.z,growth,filterSize,transmissionOnly);
                    float2 footprint=lerp(a,b,lobe.z)+place.xy;
                    float margin=1.f-smoothstep(.425f,.499f,max(abs(footprint.x),abs(footprint.y)));
                    mass=lobe.x*place.w*towerShare*margin;
                }
                if(atlasWeight>0.f) {
                    float2 footprint=lerp(a,b,atlas.z)+place.xy;
                    float margin=1.f-smoothstep(.425f,.499f,max(abs(footprint.x),abs(footprint.y)));
                    float bakedMass=atlas.x*place.w*towerShare*margin*atlasWeight;
                    mass=mass*(1.f-atlasWeight)+bakedMass;
                    atlasShare=bakedMass/max(mass,1.e-12f);
                    lobe.z=lerp(lobe.z,atlas.z,atlasShare);
                    atlasLight=atlas.yw;
                }
            }
            // With normalized noise, BankEnvelope ends below 1.91 layer depths.
            // The lowering term transfers height from the base to the thickness.
            if(deck>.015f && min(h0,h1)<1.92f && max(h0,h1)>-.056f) {
                // A continuous saturated sheet bridges the isolated heads. Its
                // column samples match the detailed bank's large-scale fields.
                float2 uv=(physical.xz-lowCloudWindParams.xy*56.f)/scale;
                float4 coord=BankMapCoordinates(uv.x,uv.y,wind.x,wind.y);
                float4 region=cloudHeightNoise.SampleLevel(cloudNoiseSampler,coord.xy,2.f);
                float4 rolls=cloudHeightNoise.SampleLevel(cloudNoiseSampler,coord.zw,2.f);
                float heavy=BankHeavyPatch(wet,convection,region,rolls);
                float4 envelope=BankEnvelope(weather.coverage,wet,convection,region,rolls,heavy);
                float low=min(h0,h1),high=max(h0,h1);
                float width=max(high-low,.0001f);
                float inside=high-low>.0001f ? saturate((min(high,envelope.x+envelope.y)-max(low,envelope.x))/width) :
                    smoothstep(envelope.x,envelope.x+.08f,h0)*(1.f-smoothstep(envelope.x+envelope.y-.08f,envelope.x+envelope.y,h0));
                // Integrate only the overlap with the eroded floor.
                // The remote column sees its area average, without
                // borrowing high-frequency detail from the view ray.
                float interval=smoothstep(.17f,.73f,.60f*region.z+.24f*rolls.w+.16f*region.x);
                float vent=smoothstep(.28f,.78f,.44f*interval+.27f*rolls.y+.24f);
                float drain=smoothstep(.49f,.93f,wet)*smoothstep(.37f,.88f,weather.coverage)*(1.f-.78f*heavy);
                float floorDepth=(.064f+.20f*vent*vent)*envelope.y;
                float lower=max(0.f,min(high,envelope.x+floorDepth)-max(low,envelope.x))/width;
                float local=(h0-envelope.x)/envelope.y;
                float flat=inside*(1.f-smoothstep(.026f+.20f*vent*vent-.093f,.026f+.20f*vent*vent+.168f,local));
                float floorPart=lerp(flat,lower,smoothstep(.001f,.038f,width));
                float sheet=max(0.f,inside-drain*(.26f+.69f*vent)*min(inside,floorPart))*envelope.z*deck;
                if(sheet>mass){mass=sheet;lobe.y=.25f+.36f*region.w;lobe.z=.5f;atlasShare=0.f;}
            }
            if(outflow.x>mass){mass=outflow.x;lobe.yz=outflow.yz;atlasShare=0.f;}
            float distance=lerp(t,next,lobe.z);
            float fade=smoothstep(nearEdge,nearEnd,distance)*(1.f-smoothstep(VoyageHorizonLimit()*.77f,VoyageHorizonLimit(),distance));
            float tau=(next-t)*mass*fade*lerp(.028f,.043f,weather.cloudMass)*volumetricCloudParams0.z*cloudMaterialShape1.z;
            if(tau>.00001f) {
                float opacity=1.f-exp(-min(18.f,tau));
                float sunward=smoothstep(.32f,.93f,lobe.y);
                VoyageCloudWeather cloudWeather=VoyageWeatherAtCloud(weather);
                float skyGain=(1.f-.18f*cloudWeather.pressure)/(1.f-.18f*atmosphereSkyParams3.w);
                float3 shade=(diffuse*(.55f+.40f*lobe.y)+cloudAmbientTop.rgb*(.09f+.22f*lobe.y))*lerp(1.f,skyGain,daylight);
                float3 facing=beam*(.035f+1.62f*sunward)*(1.f-.58f*deck)*cloudWeather.sunGain;
                if(atlasShare>0.f) {
                    float3 ambient=diffuse*(.55f+.40f*atlasLight.y)+cloudAmbientTop.rgb*(.09f+.22f*atlasLight.y);
                    shade=lerp(shade,ambient*lerp(1.f,skyGain,daylight),atlasShare);
                    facing=lerp(facing,beam*(.035f+1.62f*atlasLight.x)*(1.f-.58f*deck)*cloudWeather.sunGain,atlasShare);
                }
                // The composite already applies the intervening marine fog.
                // This dry molecular tint only desaturates the distant body.
                float airWeight=(.05f+.38f*(1.f-exp(-distance/22400.f)))*(.24f+.76f*daylight);
                shade+=VoyageCloudFillDelta(shade,skyFill);
                float3 light=lerp(shade+facing,air,airWeight);
                float clearPath=clearDay*(1.f-smoothstep(.55f,.85f,weather.moisture));
                float extinction=(1.f-exp(-distance/14300.f))*(.64f+lowSun*(.08f+.12f*backlight));
                light=lerp(light,skyAlongRay,clearPath*extinction);
                if(showOctahedral) {
                    float3 familyColor=atlasFamily==0u ? float3(4,.3f,.05f) :
                        (atlasFamily==1u ? float3(.08f,4,.12f) : float3(.8f,.1f,4));
                    light=lerp(light,familyColor,atlasShare);
                }
                float contribution=result.a*opacity;
                result.rgb+=contribution*light;
                result.a*=1.f-opacity;
                moment+=contribution*distance;
            }
        }
        float crossing=min(boundary.x,boundary.y);
        if(boundary.x<=crossing){cell.x+=direction.x;boundary.x+=dt.x;}
        if(boundary.y<=crossing){cell.y+=direction.y;boundary.y+=dt.y;}
        t=next;
    }
    return result;
}

)VBANK";
struct Edit { const char* before; const char* after; };
inline constexpr std::array<Edit,111> edits{{
// Share the angular sky fill across the volume, the thin upper layers and
// the sea probe. All adjustments operate on radiance before composition.
{R"BANKOLD(    float3 towerDirect=directColor,towerBounce=directColor;)BANKOLD",R"BANKNEW(    float4 skyFill=VoyageCloudSkyFill(ray);
    float3 towerDirect=directColor,towerBounce=directColor;)BANKNEW"},
{R"BANKOLD(        float3 lighting = ambient+directLighting+multipleLighting;)BANKOLD",R"BANKNEW(        [branch] if(skyFill.a>0.f) {
            ambient+=VoyageCloudFillDelta(ambient,skyFill);
            multipleLighting+=.62f*VoyageCloudFillDelta(multipleLighting,skyFill);
        }
        float3 lighting = ambient+directLighting+multipleLighting;)BANKNEW"},
{R"BANKOLD(                middlePhases,directColor,middleEnhancement);)BANKOLD",R"BANKNEW(                middlePhases,directColor,middleEnhancement);
            lighting+=lerp(.28f,.85f,tau/(1.f+tau))*VoyageCloudFillDelta(lighting,skyFill);)BANKNEW"},
{R"BANKOLD(    float4 phases=MiddleCloudPhases(cosine,enhancement);)BANKOLD",R"BANKNEW(    float4 phases=MiddleCloudPhases(cosine,enhancement);
    float4 skyFill=VoyageCloudSkyFill(ray);)BANKNEW"},
{R"BANKOLD(        float3 lighting=MiddleCloudLighting(density,nearSample,h,tau,stepSize,phases,direct,enhancement);)BANKOLD",R"BANKNEW(        float3 lighting=MiddleCloudLighting(density,nearSample,h,tau,stepSize,phases,direct,enhancement);
        lighting+=lerp(.28f,.85f,tau/(1.f+tau))*VoyageCloudFillDelta(lighting,skyFill);)BANKNEW"},
{R"BANKOLD(    iceColor=lerp(iceColor,dot(iceColor,float3(.2126f,.7152f,.0722f))*float3(.61f,.64f,.69f),paletteNightTint.w);)BANKOLD",R"BANKNEW(    iceColor+=.54f*VoyageCloudFillDelta(iceColor,VoyageCloudSkyFill(ray));
    iceColor=lerp(iceColor,dot(iceColor,float3(.2126f,.7152f,.0722f))*float3(.61f,.64f,.69f),paletteNightTint.w);)BANKNEW"},
{R"BANKOLD(    highColor += fogSunColorIntensity.rgb * forwardScatter)BANKOLD",R"BANKNEW(    highColor+=.64f*VoyageCloudFillDelta(highColor,VoyageCloudSkyFill(rayDir));
    highColor += fogSunColorIntensity.rgb * forwardScatter)BANKNEW"},
// At flight altitude both the sea and the clouds in front of it can lie
// beyond 10,000 view units. Preserve their ordering in the homogeneous divide.
{R"BANKOLD(return viewPosition.xyz / max(viewPosition.w, 0.0001f);)BANKOLD",R"BANKNEW(return viewPosition.xyz / max(viewPosition.w, 1.0e-9f);)BANKNEW"},
{R"BANKOLD(    float storm=saturate(atmosphereSkyParams2.y);
    float metres=CloudPhysicalUnitsPerMetre();)BANKOLD",R"BANKNEW(    float storm=lerp(saturate(atmosphereSkyParams2.y),.45f,VoyageHighAutoWeight());
    float metres=CloudPhysicalUnitsPerMetre();)BANKNEW"},
{R"BANKOLD(    ResolvedCloudField weather = ResolveAuthoritativeCloudField(worldXZ);
    // The same local zero-coverage clearing)BANKOLD",R"BANKNEW(    ResolvedCloudField weather = VoyageHighWeatherAt(worldXZ);
    // The same local zero-coverage clearing)BANKNEW"},
{R"BANKOLD(            upperContext=PrepareCirrusLayer(upperPoint.xz,upperFootprint,coverageResponse,1.0f,highWind);)BANKOLD",R"BANKNEW(            ResolvedCloudField upperWeather=weather;
            bool independentUpper=VoyageHighAutoWeight()>0.f;
            if(independentUpper || (cloudHighDistanceControls.z>.5f && upperFootprint<680.f))
                upperWeather=VoyageHighWeatherAt(upperPoint.xz);
            float upperCoverage=lerp(coverageResponse,CloudCoverageResponse(upperWeather.coverage),VoyageHighAutoWeight());
            upperContext=PrepareCirrusLayer(upperPoint.xz,upperFootprint,upperCoverage,1.0f,highWind);)BANKNEW"},
{R"BANKOLD(                ResolvedCloudField upperWeather=ResolveAuthoritativeCloudField(upperPoint.xz);
                ice=CirrocumulusOpticsFromLayout)BANKOLD",R"BANKNEW(                ice=CirrocumulusOpticsFromLayout)BANKNEW"},
{R"BANKOLD(        ResolveAuthoritativeCloudField(icePoint.xz),fade);)BANKOLD",R"BANKNEW(        VoyageHighWeatherAt(icePoint.xz),fade);)BANKNEW"},
{R"BANKOLD(SampleCirrocumulusOptics(icePoint,sun,footprint,ResolveAuthoritativeCloudField(icePoint.xz),fade).a)BANKOLD",R"BANKNEW(SampleCirrocumulusOptics(icePoint,sun,footprint,VoyageHighWeatherAt(icePoint.xz),fade).a)BANKNEW"},
{R"BANKOLD(        (1.0f-.78f*smoothstep(.42f,.94f,atmosphereSkyParams2.y));)BANKOLD",R"BANKNEW(        (1.0f-.78f*lerp(smoothstep(.42f,.94f,atmosphereSkyParams2.y),0.f,VoyageHighAutoWeight()));)BANKNEW"},
{R"BANKOLD(    return UnifiedCloudHighAltitude(lerp(470.0f,610.0f,saturate(atmosphereSkyParams2.y)))+38.0f;)BANKOLD",R"BANKNEW(    if(VoyageHighAutoWeight()>0.f)return HighCloudShellAltitudes().y;
    return UnifiedCloudHighAltitude(lerp(470.0f,610.0f,saturate(atmosphereSkyParams2.y)))+38.0f;)BANKNEW"},
{R"BANKOLD(float3 ApplyHighClouds(float3 skyColor, float3 rayDir, float solidDistance, bool foreground, out float2 guide)
{)BANKOLD",R"BANKNEW(ResolvedHighCloudField VoyageUpperFilamentProperties(ResolvedCloudField weather,bool developed)
{
    ResolvedHighCloudField high=ResolveHighCloudField(weather);
    float presence=CloudCoveragePresence(weather.coverage);
    if(developed) {
        high.amount=smoothstep(.08f,.70f,weather.moisture*.50f+weather.instability*.34f+(1.f-weather.convection)*.16f);
        high.veil=high.amount*saturate(weather.moisture*.80f+.20f);
        high.filament=high.amount*(1.f-high.veil*.38f)*(.58f+weather.instability*.42f);
        high.sunsetResponse=high.amount*saturate(.56f+weather.instability*.24f+weather.moisture*.20f);
    } else high.amount*=presence*CloudCoverageResponse(weather.coverage)/max(weather.coverage,.0001f);
    if(high.amount<=.006f || presence<=0.f)high.amount=0.f;
    return high;
}
float VoyageFilamentMass(ResolvedHighCloudField high,ResolvedCloudField weather)
{
    float dry=lerp(1.f,.72f,weather.regime.x*(1.f-smoothstep(.42f,.68f,weather.moisture)));
    return high.amount*(.18f+high.filament*.22f+high.veil*.12f)*dry;
}
float3 ApplyHighClouds(float3 skyColor, float3 rayDir, float solidDistance, bool foreground, out float2 guide)
{)BANKNEW"},
{R"BANKOLD(    if (coveragePresence <= 0.0f && !hasIceShell) return skyColor;)BANKOLD",R"BANKNEW(    float separateFilaments=layeredCirrus && upperFade>0.f && !flatIceDescent ? VoyageHighAutoWeight() : 0.f;
    if (coveragePresence <= 0.0f && !hasIceShell && separateFilaments<=0.f) return skyColor;)BANKNEW"},
{R"BANKOLD(        if(!hasIceShell) return skyColor;
        high.amount=0.0f;)BANKOLD",R"BANKNEW(        if(!hasIceShell && separateFilaments<=0.f) return skyColor;
        high.amount=0.0f;)BANKNEW"},
{R"BANKOLD(    float4 ice = float4(0,0,0,1);
    [branch] if (layeredCirrus))BANKOLD",R"BANKNEW(    float4 ice = float4(0,0,0,1);
    ResolvedHighCloudField upperProperties=high;
    float2 layerMass=0.f,layerFibers=0.f;
    float upperRayFactor=0.f,filamentDistance=shellDistance;
    [branch] if (layeredCirrus))BANKNEW"},
{R"BANKOLD(            float upperCoverage=lerp(coverageResponse,CloudCoverageResponse(upperWeather.coverage),VoyageHighAutoWeight());)BANKOLD",R"BANKNEW(            if(separateFilaments>0.f) {
                upperProperties=VoyageUpperFilamentProperties(upperWeather,developedShape);
                float upperHorizon=smoothstep(.018f,.105f,(WorldCurvatureEnabled()||metricDescent)?upperSlope:rayDir.y);
                upperRayFactor=VoyageFilamentMass(upperProperties,upperWeather)*upperHorizon;
            }
            float upperCoverage=lerp(coverageResponse,CloudCoverageResponse(upperWeather.coverage),VoyageHighAutoWeight());)BANKNEW"},
{R"BANKOLD(            upper=EvaluateCirrusLayer(upperContext,high.veil,1.0f)*upperFade;)BANKOLD",R"BANKNEW(            upper=EvaluateCirrusLayer(upperContext,separateFilaments>0.f?
                lerp(high.veil,upperProperties.veil,separateFilaments):high.veil,1.0f)*upperFade;)BANKNEW"},
{R"BANKOLD(        opticalShape=lower.x*.70f+upper.x*.45f;fibers=max(lower.y,upper.y*.65f);)BANKOLD",R"BANKNEW(        opticalShape=lower.x*.70f+upper.x*.45f;fibers=max(lower.y,upper.y*.65f);
        if(separateFilaments>0.f) {
            layerMass=float2(lower.x*.70f*VoyageFilamentMass(high,weather),upper.x*.45f*upperRayFactor);
            layerFibers=float2(lower.y,upper.y*.65f);
        })BANKNEW"},
{R"BANKOLD(    if(layeredCirrus) opacity = 1.0f-exp(-opacity*1.7f);)BANKOLD",R"BANKNEW(    if(separateFilaments>0.f) {
        // Each sheet keeps its own scattering, horizon and entrance distance
        // as the other sheet fades away or is clipped by a foreground object.
        float lowerMass=layerMass.x*horizonFade;
        float total=lowerMass+layerMass.y;
        float share=total>0.f ? layerMass.y/total : 0.f;
        opacity=lerp(opacity,saturate(total*isolatedBoost*max(cloudRegimeDebugParams.w,0.f)),separateFilaments);
        high.sunsetResponse=lerp(high.sunsetResponse,upperProperties.sunsetResponse,separateFilaments*share);
        high.filament=lerp(high.filament,upperProperties.filament,separateFilaments*share);
        fibers=lerp(fibers,lerp(layerFibers.x,layerFibers.y,share),separateFilaments);
        filamentDistance=lerp(shellDistance,lerp(shellDistance,upperDistance,share),separateFilaments);
    }
    if(layeredCirrus) opacity = 1.0f-exp(-opacity*1.7f);)BANKNEW"},
{R"BANKOLD(    guide=float2(extinction,extinction*shellDistance);)BANKOLD",R"BANKNEW(    guide=float2(extinction,extinction*filamentDistance);)BANKNEW"},
{R"BANKOLD(if(regional>body){body=regional;cell.z=group.z;development=groupGrowth;})BANKOLD",R"BANKNEW(if(regional>body){body=regional;cell.z=group.z;development=groupGrowth;relief=groupRelief;})BANKNEW"},
{R"BANKOLD(    structure=float4(float3(cell.z,development,saturate(height))*body,body);)BANKOLD",R"BANKNEW(    structure=float4(float3(cell.z,development,saturate(height))*body,body);
    // The production shading path uses the sampled broad folds as a sky-view
    // cue. Inspection views keep the original cloud family, growth and height.
    if(cloudMiddleShape.w>.5f && cloudDiagnosticParams.x<.5f)
        structure.x=-(1.f+saturate(.50f+1.35f*relief-.34f*erosion))*body;)BANKNEW"},
{R"BANKOLD(    [branch] if(cloudBrushDomain.w<.5f)return naturalDensity;)BANKOLD",R"BANKNEW(    [branch] if(cloudBrushDomain.w<.5f) {
        if(cloudMiddleShape.w>.5f && cloudVariant.x<-.5f)
            VoyageStormDensity(p,footprint,lodOverride,naturalBounds,distanceWeight,naturalDensity,height,structure,reliefSample);
        return naturalDensity;
    })BANKNEW"},
{R"BANKOLD(    [branch] if(highCloudsVisible)
        sceneColor = ApplyHighClouds(sceneColor,skyRay,solidDistance,false,highBackgroundGuide);)BANKOLD",R"BANKNEW(    [branch] if(highCloudsVisible && !TryVoyageIce(input.position.xy,solidDistance,opticalSeaDistance,hardwareDepth,sceneColor,highBackgroundGuide))
        sceneColor = ApplyHighClouds(sceneColor,skyRay,solidDistance,false,highBackgroundGuide);)BANKNEW"},
{R"BANKOLD(    int firstCount=firstCounts.x+firstCounts.y+firstCounts.z;)BANKOLD",R"BANKNEW(    // Each sea probe texel spans 3.75 degrees and is filtered once again
    // by the water normal. In a rain front, long view rays would otherwise
    // sample the deck hundreds of times for this single reflection texel.
    if(seaProbe && atmosphereSkyParams3.y>.15f) {
        float rain=smoothstep(.15f,.55f,atmosphereSkyParams3.y);
        int3 limits=int3(lerp(float3(56,68,92),float3(30,28,38),rain));
        firstCounts=min(firstCounts,limits);
        secondCounts=min(secondCounts,limits);
    }
    int firstCount=firstCounts.x+firstCounts.y+firstCounts.z;)BANKNEW"},
{R"BANKOLD(    int steps=clamp((int)ceil(span/38.0f),16,80);)BANKOLD",R"BANKNEW(    // Shadows are filtered over the footprint of the receiver. Deep rain
    // covers most of the direct sun; keep full extent, fewer shadow nodes.
    float rain=smoothstep(.16f,.58f,atmosphereSkyParams3.y);
    float spacing=lerp(38.f,72.f,rain);
    int steps=clamp((int)ceil(span/spacing),16,(int)lerp(80.f,46.f,rain));)BANKNEW"},
{R"BANKOLD(float weatherActive,float maxMarchDistance,float fogSky,int quality)
{
    float distance=visibleDistance;)BANKOLD",R"BANKNEW(float weatherActive,float maxMarchDistance,float fogSky,int quality,out float totalTransmission)
{
    totalTransmission=1.f;
    float distance=visibleDistance;)BANKNEW"},
{R"BANKOLD(    return max(sceneColor*transmittance+scattering,0.f);)BANKOLD",R"BANKNEW(    totalTransmission=transmittance;
    return max(sceneColor*transmittance+scattering,0.f);)BANKNEW"},
{R"BANKOLD(float3 RaymarchFog(float3 sceneColor, float2 uv, float2 cloudGuide,float opticalSeaDistance)
{)BANKOLD",R"BANKNEW(float3 VoyageFogWithTransmission(float3 sceneColor,float2 uv,float2 cloudGuide,float opticalSeaDistance,out float totalTransmission)
{
    totalTransmission=1.f;
    float refreshedTransmission=1.f;)BANKNEW"},
{R"BANKOLD(                weatherActive,maxMarchDistance,fogSky,quality);
            if(refreshedWeight>=1.f) return refreshedColor;)BANKOLD",R"BANKNEW(                weatherActive,maxMarchDistance,fogSky,quality,refreshedTransmission);
            if(refreshedWeight>=1.f){totalTransmission=refreshedTransmission;return refreshedColor;})BANKNEW"},
{R"BANKOLD(        if(legacyDetail<=0.f) return lerp(legacyProxy,refreshedColor,refreshedWeight);)BANKOLD",R"BANKNEW(        if(legacyDetail<=0.f){totalTransmission=lerp(.5f,refreshedTransmission,refreshedWeight);return lerp(legacyProxy,refreshedColor,refreshedWeight);})BANKNEW"},
{R"BANKOLD(        foggedColor = foggedColor*marineTransmittance+marineScatter*(1.0f-marineTransmittance);)BANKOLD",R"BANKNEW(        foggedColor = foggedColor*marineTransmittance+marineScatter*(1.0f-marineTransmittance);
        transmittance*=marineTransmittance;)BANKNEW"},
{R"BANKOLD(    if(legacyDetail<1.f)foggedColor=lerp(legacyProxy,foggedColor,legacyDetail);)BANKOLD",R"BANKNEW(    totalTransmission=lerp(lerp(.5f,transmittance,legacyDetail),refreshedTransmission,refreshedWeight);
    if(legacyDetail<1.f)foggedColor=lerp(legacyProxy,foggedColor,legacyDetail);)BANKNEW"},
{R"BANKOLD(bool TryCloudVolume(float3 sceneColor, float2 nativePosition, float hardwareDepth, bool completeRay,)BANKOLD",R"BANKNEW(// These textures contain this frame's linear weather transfer. Native scene
// radiance and low-cloud shapes stay at their original resolution and order.
Texture2D<float4> voyageWeatherTransfer : register(t90);
Texture2D<float4> voyageWeatherGuide : register(t91);
Texture2D<float4> voyageIceTransfer : register(t92);
float3 ApplyHighClouds(float3 color,float3 ray,float distance,bool foreground,out float2 guide);
float3 VoyageFogWithTransmission(float3 sceneColor,float2 uv,float2 cloudGuide,float seaDepth,out float transmission);
float4 VoyageRainShaftTransfer(float3 ray,float distance,float2 cloudGuide);
float MetricSeaFootprint(float2 uv,float3 ray,float depth,out float range,out float cosine,out float detail);
bool VoyageWeatherBufferActive(){
    return ((uint)(cloudVolumeReconstructionParams.w+.5f)&(1u<<21))!=0u &&
        max(atmosphereCutMeta.x,atmosphereCutMeta.y)<.5f &&
        max(beamCloudEndIntensity.w,beamCloudPreviousEndIntensity.w)<=0.f;
}

bool VoyageNearAirLight(float3 ray,float distance)
{
    // The local medium must be integrated at native resolution on any
    // ray that could sample a source. Test an infinite vertical cylinder
    // for each ellipsoid. The radial and cross-track curvature terms
    // change only height. The inverse screen correction can move XZ.
    [branch] if(localFogControl.x>=.5f) {
        int count=clamp((int)(localFogControl.x+.5f),0,8);
        float2 dir=ray.xz;
        float speed=length(dir);
        float z0=0.f,drift=0.f,slope=0.f;
        [branch] if(WorldCurvatureEnabled()) {
            z0=max(0.f,dot(cameraPositionTime.xyz-curvatureEyeEnabled.xyz,curvatureForwardCoverage.xyz));
            drift=max(0.f,dot(ray,curvatureForwardCoverage.xyz));
            slope=.07201f*length(curvatureUpProjectionY.xz)/max(.0001f,curvatureUpProjectionY.w);
        }
        // With no finite bound on the time to leave a cylinder, use the
        // original integration. This includes looking straight down.
        float speedFloor=speed-slope*drift;
        if(speedFloor<.002f)return true;
        float2 axis=dir/speed;
        float pad=.08f+.000002f*dot(abs(cameraPositionTime.xz),float2(1,1));
        [loop] for(int i=0;i<count;++i) {
            float2 toSource=localFogPositionRadius[i].xz-cameraPositionTime.xz;
            float radius=max(localFogPositionRadius[i].w,.05f)*max(localFogShapeParams[i].x,.10f)+pad;
            // A hit implies speed*t <= d + r + slope*(z0 + drift*t).
            float last=(length(toSource)+radius+slope*z0)/speedFloor;
            float z=z0+drift*last;
            radius+=z>=119.f ? slope*z : 0.f;
            float2 gap=toSource-axis*max(0.f,dot(toSource,axis));
            if(dot(gap,gap)<=radius*radius)return true;
        }
    }
    if(localLightParams.x<=0.f || localLightColorIntensity.a<=0.f)return false;
    float3 delta=localLightPositionRadius.xyz-cameraPositionTime.xyz;
    float3 shortest=delta-ray*clamp(dot(delta,ray),0.f,distance);
    return dot(shortest,shortest)<localLightPositionRadius.w*localLightPositionRadius.w;
}
struct VoyageWeatherOutputs {
    float4 weather:SV_TARGET0;
    float4 weatherGuide:SV_TARGET1;
    float4 ice:SV_TARGET2;
};
VoyageWeatherOutputs PSVoyageMarineTransfer(VSOut input)
{
    // Read the current low-cloud guide before temporal filtering. The sky
    // and rain projection have their own fixed sample centre this frame.
    float4 cloudMetadata=cloudVolumeMetadataTexture.Load(int3(input.position.xy,0));
    VoyageWeatherOutputs output;
    output.weather=float4(0,0,0,1); output.weatherGuide=float4(-2,0,0,0); output.ice=0;
    [branch] if(!VoyageWeatherBufferActive() || cloudRegimeDebugParams.y<0.f)return output;
    uint w,h;depthTexture.GetDimensions(w,h);
    float divisor=cloudVolumeReconstructionParams.x;
    // The weather field uses fixed pixel centres, independently of cloud
    // history jitter. Rain animation and wind still advance every frame.
    float2 uv=min((floor(input.position.xy)+.5f)*divisor,float2(w,h)-.5f)/float2(w,h);
    int3 pixel=int3(uv*float2(w,h),0);
    float depth=depthTexture.Load(pixel).r;
    bool sky=depth==1.f;
    if(!sky && stylizedDepthTexture.Load(pixel).r<=depth)return output;
    float3 ray=WorldRayFromUv(uv);
    float distance=sky?1.e20f:length(ViewPositionFromHardwareDepth(depth,uv));
    if(!sky && distance<8.f)return output;
    float seaDistance=0.f;
    if(((uint)sunsetQualityParams.z&32u)!=0u) {
        float range,cosine,detail;
        float blend=MetricSeaFootprint(uv,ray,depth,range,cosine,detail);
        if(blend>0.f) {
            seaDistance=sky?range:lerp(distance,range,blend);
            // The full-size pass resolves partial sky coverage.
            distance=seaDistance;
        }
    }
    if(VoyageNearAirLight(ray,distance))return output;
    float2 guide=cloudMetadata.w>=0.f?cloudMetadata.xy:0.f;
    if(!sky && distance>cloudVolumeReconstructionParams.x && cloudMetadata.w<0.f) {
        uint range=ClassifySolidLowCloudRay(ray,distance,CloudCurvaturePhysicalPoint(cameraPositionTime.xyz).y,4.f/h);
        if(range!=CloudRayClear)return output;
    }
    float2 highGuide=0.f;
    if(sky || distance>HighCloudShellAltitudes().x-cameraPositionTime.y) {
        float3 highColor=ApplyHighClouds(float3(0,0,0),ray,distance,false,highGuide);
        output.ice=float4(highColor,highGuide.x);
        guide+=max(1.f-guide.x,0.f)*highGuide;
    }
    // Dark receiver gives air scattering and the same integration returns
    // the transmitted fraction. Composite the shaft behind that medium.
    float4 rain=VoyageRainShaftTransfer(ray,distance,guide);
    float trans;
    float3 scatter=VoyageFogWithTransmission(rain.rgb,uv,guide,seaDistance,trans);
    output.weather=float4(scatter,saturate(trans*rain.a));
    output.weatherGuide=float4(sky && seaDistance<=0.f ? -1.f : log2(1.f+distance),saturate(guide.x),highGuide.y/256.f,0.f);
    return output;
}

// Above-deck ice sits roughly eight kilometres away. Its resolved
// scattering can be reconstructed independently of the underlying sun and sky.
bool TryVoyageIce(float2 nativePos,float distance,float seaDistance,float hardwareDepth,inout float3 color,out float2 guide)
{
    guide=0.f;
    if(!VoyageWeatherBufferActive() || hardwareDepth!=1.f || seaDistance>0.f)return false;
    float2 uv=nativePos/(cloudVolumeReconstructionParams.x*cloudVolumeReconstructionParams.yz);
    if(!all(voyageWeatherGuide.GatherRed(sceneSampler,uv)==-1.f))return false;
    float4 ice=voyageIceTransfer.SampleLevel(sceneSampler,uv,0);
    color=max(color*(1.f-ice.a)+ice.rgb,0.f);
    guide=float2(ice.a,voyageWeatherGuide.SampleLevel(sceneSampler,uv,0).z*256.f);
    return true;
}
bool TryVoyageWeather(float2 nativePos,float3 ray,float hardwareDepth,float solidDistance,float seaDistance,float2 guide,inout float3 color)
{
    if(!VoyageWeatherBufferActive() || VoyageNearAirLight(ray,solidDistance))return false;
    if(hardwareDepth<1.f && (solidDistance<8.f || stylizedDepthTexture.Load(int3(nativePos,0)).r<=hardwareDepth))
        return false;
    float2 uv=nativePos/(cloudVolumeReconstructionParams.x*cloudVolumeReconstructionParams.yz);
    bool sky=hardwareDepth==1.f && seaDistance<=0.f;
    float4 ranges=voyageWeatherGuide.GatherRed(sceneSampler,uv);
    if(sky) {
        if(!all(ranges==-1.f))return false;
    } else {
        // Logarithmic depth prevents a mast, coastline or the sky from
        // bleeding into near water. Smooth open waves retain native radiance.
        float reference=log2(1.f+solidDistance);
        if(any(ranges<0.f) || any(abs(ranges-reference)>.11f))return false;
    }
    float4 op=voyageWeatherGuide.GatherGreen(sceneSampler,uv);
    // A cloud edge can sharply shorten the air column in front of it.
    if(any(abs(op-saturate(guide.x))>.18f))return false;
    float4 transfer=voyageWeatherTransfer.SampleLevel(sceneSampler,uv,0);
    color=color*transfer.a+transfer.rgb;
    return true;
}
bool TryCloudVolume(float3 sceneColor, float2 nativePosition, float hardwareDepth, bool completeRay,)BANKNEW"},
{R"BANKOLD(        color = ApplyRegionalRainShafts(color,skyRay,solidDistance,cloudGuide);
        color = RaymarchFog(color, input.uv, cloudGuide,opticalSeaDistance);)BANKOLD",R"BANKNEW(        [branch] if(!TryVoyageWeather(input.position.xy,skyRay,hardwareDepth,solidDistance,opticalSeaDistance,cloudGuide,color)) {
            color=ApplyRegionalRainShafts(color,skyRay,solidDistance,cloudGuide);
            float transmission;
            color=VoyageFogWithTransmission(color,input.uv,cloudGuide,opticalSeaDistance,transmission);
        })BANKNEW"},
{R"BANKOLD(if(cloudVariant.x<-.5f)bounds.y+=1.04f*(bounds.y-bounds.x);)BANKOLD",R"BANKNEW(if(cloudVariant.x<-.5f) {
            bool compact=MarineWeatherIsUniform() && (marineUniformField.x<=.26f ||
                (marineUniformField.y>=cloudUnifiedHumidity.y && max(marineUniformField.z,marineUniformField.w)<=.23f));
            bounds.y+=(compact?1.04f:2.05f)*(bounds.y-bounds.x);
        })BANKNEW"},
{R"BANKOLD(if(height<=0||height>=(towers?2.04f:1.0f))return 0;)BANKOLD",R"BANKNEW(if(height<=0||height>=(towers?3.05f:1.0f))return 0;)BANKNEW"},
{R"BANKOLD(if(height<.09f)return 0.0f;
    float4 group=CloudGroupDomain(uv.x/.68f,uv.y/.68f,weather.coverage,wind.x,wind.y);)BANKOLD",R"BANKNEW(if(height<.045f)return 0.0f;
    VoyageTowerCluster cluster=VoyageTowerArrangement(uv.x,uv.y,weather.coverage,wind.x,wind.y,
        weather.moisture,weather.convection,weather.instability,height);
    float4 group=cluster.group;
    float groupHeight=cluster.height;)BANKNEW"},
{R"BANKOLD(group.w*=CloudGroupVisibility(height,groupGrowth,group.z);)BANKOLD",R"BANKNEW(group.w*=CloudGroupVisibility(groupHeight,groupGrowth,group.z);)BANKNEW"},
{R"BANKOLD(|| height<.105f+.053f*group.z-.080f*cloudMaterialShape0.w)BANKOLD",R"BANKNEW(|| groupHeight<.105f+.053f*group.z-.080f*cloudMaterialShape0.w)BANKNEW"},
{R"BANKOLD(float lowH=(height-.081f*breakup-.105f-.053f*group.z)/growthHeight;)BANKOLD",R"BANKNEW(float lowH=(groupHeight-.081f*breakup-.105f-.053f*group.z)/growthHeight;)BANKNEW"},
{R"BANKOLD(if(height<1.0f)cell=TowerCumulusDomain)BANKOLD",R"BANKNEW(if(height>=.09f && height<1.0f)cell=TowerCumulusDomain)BANKNEW"},
{R"BANKOLD(float groupUpper=smoothstep(.11f,.44f,height);)BANKOLD",R"BANKNEW(float groupUpper=smoothstep(.11f,.44f,groupHeight);)BANKNEW"},
{R"BANKOLD(height+groupWarp.z,groupGrowth,group.z,groupRelief,erosion,plumes)*group.w;)BANKOLD",R"BANKNEW(groupHeight+groupWarp.z,groupGrowth,group.z,groupRelief,erosion,plumes)*group.w;)BANKNEW"},
{R"BANKOLD(float limit=CloudVolumeMaxDistance();
    float extent=min(solidDistance,limit);)BANKOLD",R"BANKNEW(float limit=VoyageHorizonLimit();
    float extent=min(solidDistance,limit);)BANKNEW"},
{R"BANKOLD(CloudOptics IntegrateCloudOpticsSampledInternal(float2 uv, float hardwareDepth, bool stableSamples, bool allowLayoutSkip,)BANKOLD",R"BANKNEW(CloudOptics IntegrateNearVoyageCloudOptics(float2 uv, float hardwareDepth, bool stableSamples, bool allowLayoutSkip,)BANKNEW"},
{R"BANKOLD(CloudOptics IntegrateCloudOpticsSampled(float2 uv,float hardwareDepth,bool stableSamples,bool allowLayoutSkip,)BANKOLD",R"BANKNEW(CloudOptics IntegrateCloudOpticsSampledInternal(float2 uv, float hardwareDepth, bool stableSamples, bool allowLayoutSkip,
    bool orderedLayers, out float4 cost, out float4 optical, out float3 structure, out float2 guide)
{
    CloudOptics result=IntegrateNearVoyageCloudOptics(uv,hardwareDepth,stableSamples,allowLayoutSkip,
        orderedLayers,cost,optical,structure,guide);
    if(result.scatteringTransmittance.a<=.035f || volumetricCloudParams0.x<.0001f)return result;
    bool probe=cloudRegimeDebugParams.y==-21.f;
    float3 ray=WorldRayFromUv(uv);
    if(probe) {
        float angle=(uv.x-.5f)*6.283185307f;
        float horizontal=sqrt(saturate(1.f-uv.y*uv.y));
        ray=float3(sin(angle)*horizontal,uv.y,cos(angle)*horizontal);
    }
    float limit=VoyageHorizonLimit();
    if(hardwareDepth<1.f)limit=min(limit,length(ViewPositionFromHardwareDepth(hardwareDepth,uv)));
    float remoteMoment;
    float4 remote=VoyageHorizonOptics(cameraPositionTime.xyz,ray,probe ? 1.f : VoyageStormLowViewWeight(cameraPositionTime.xyz,ray.y),limit,false,remoteMoment);
    if(remote.a<1.f) {
        float foreground=result.scatteringTransmittance.a;
        result.scatteringTransmittance.rgb+=foreground*remote.rgb;
        result.scatteringTransmittance.a=foreground*remote.a;
        guide=float2(1.f-result.scatteringTransmittance.a,guide.y+foreground*remoteMoment);
        result.metadata=float4(guide,1.f,1.f);
        optical.y=result.scatteringTransmittance.a;
    }
    return result;
}

CloudOptics IntegrateCloudOpticsSampled(float2 uv,float hardwareDepth,bool stableSamples,bool allowLayoutSkip,)BANKNEW"},
{R"BANKOLD(return exp(-min(12.0f,tau*cloudMaterialLighting.x));)BANKOLD",R"BANKNEW(float localTransmission=exp(-min(12.0f,tau*cloudMaterialLighting.x));
    if(localTransmission>.02f && toSun.y<.22f) {
        float moment;
        localTransmission*=VoyageHorizonOptics(CloudCurvatureRenderPoint(root),toSun,1.f,VoyageHorizonLimit(),true,moment).a;
    }
    return localTransmission;)BANKNEW"},
{R"BANKOLD(    float threshold = lerp(.96f,.30f,coverage);)BANKOLD",R"BANKNEW(    // Keep the wind-stretched cirrus in broad systems with clear gaps.
    float threshold = lerp(.96f,.30f,coverage)+.15f*smoothstep(.24f,.78f,coverage);)BANKNEW"},
{R"BANKOLD(    float edge=lerp(.73f,.44f,coverage);)BANKOLD",R"BANKNEW(    // Low-cloud cover alone is insufficient to fill the upper ice sheet.
    float edge=lerp(.73f,.44f,coverage)+.14f*smoothstep(.24f,.78f,coverage);)BANKNEW"},
{R"BANKOLD(    return patch*cellDepth;)BANKOLD",R"BANKNEW(    // Reduce the contrast of small flakes within a continuous bank.
    // The same optical depth drives the sky, sun transmission and sea probe.
    float crowded=smoothstep(.24f,.78f,coverage);
    return patch*lerp(cellDepth,meanCell,.36f*crowded)*(1.f-.30f*crowded);)BANKNEW"},
{R"BANKOLD(    float4 towerStructure=0.0f,towerRelief=0.0f;)BANKOLD",R"BANKNEW(    float bankMix=0.f;
    float4 towerStructure=0.0f,towerRelief=0.0f;)BANKNEW"},
{R"BANKOLD(        density*=wet*shelfWeight;)BANKOLD",R"BANKNEW(        density*=wet*shelfWeight*(1.f-bankMix);)BANKNEW"},
{R"BANKOLD(relief=float4(body*depth*.13f,lod,detailLod,-1.f);)BANKOLD",R"BANKNEW(relief=float4(body*depth*.13f,lod,detailLod,-2.f);)BANKNEW"},
{R"BANKOLD(if(towerLight) lightCount=max(lightCount,CloudLightStepBudget(12));)BANKOLD",R"BANKNEW(if(viewRelief.w < -1.5f)
            lightCount=CloudLightStepBudget(tier==0 ? 8 : 7);
        else if(towerLight) {
            float originalShoulder=saturate((-1.f-viewRelief.w)*2.666667f);
            int farCount=(int)floor(lerp(tier==1 ? 9.f : 8.f,12.f,originalShoulder)+.5f);
            // Keep the resolved shoulder and landed cloud's self-shadow nearby.
            // In the outer R8 range a projected shadow occupies a much smaller
            // angle. Retain the existing nearest node and integrate the same
            // full interval with fewer distant light samples.
            float farShadow=smoothstep(1850.f,4100.f,t)*float(tier==2);
            farCount=(int)floor(lerp(float(farCount),max(4.f,float(farCount)*.58f),farShadow)+.5f);
            lightCount=tier==0 ? max(lightCount,CloudLightStepBudget(12)) : CloudLightStepBudget(farCount);
            if(seaProbe && atmosphereSkyParams3.y>.15f)
                lightCount=min(lightCount,CloudLightStepBudget(tier==0?7:5));
        })BANKNEW"},
{R"BANKOLD(tau += density * (end-start) * VolumeExtinction();
        ++executed;)BANKOLD",R"BANKNEW(tau += density * (end-start) * VolumeExtinction();
        ++executed;
        // At optical depth 22 even the broadest retained order contributes
        // below 0.002 of the incident irradiance. Stop only the bank sun ray.
        if(viewRelief.w < -.5f && tau>22.f && cloudMaterialLighting.x>=1.f)break;)BANKNEW"},
{R"BANKOLD(        int3 wetFirst=max(firstCounts,int3(ceil(firstLength/spacing)));)BANKOLD",R"BANKNEW(        // Only a uniform, saturated, weakly convective precipitation sheet
        // has the broad condensation transition of this material. Spatial
        // fronts, flight inside the layer and the independent sea probe keep
        // their original step spacing; wet jitter and base budgets are intact.
        [branch] if(cloudMiddleShape.w>.5f && !seaProbe && !includeMiddle &&
            origin.y<lowBounds.x && (ManualRainFogControls().x>=0.f || cloudMaterialLightning.w<.5f)) {
            ResolvedCloudField rainDeck=ResolveAuthoritativeCloudField(origin.xz);
            float stable=(1.f-BankConvection(rainDeck.convection,rainDeck.instability))*
                smoothstep(.71f,.84f,rainDeck.coverage)*smoothstep(.84f,.94f,rainDeck.moisture);
            float below=smoothstep(.035f,.27f,(lowBounds.x-origin.y)/max(1.f,lowBounds.y-lowBounds.x));
            float response=stable*below*smoothstep(.28f,.62f,atmosphereSkyParams3.y);
            float grazing=smoothstep(.035f,.19f,abs(ray.y));
            spacing*=lerp(float3(1,1,1),float3(2.18f,2.10f,lerp(1.56f,1.98f,grazing)),response);
        }
        int3 wetFirst=max(firstCounts,int3(ceil(firstLength/spacing)));)BANKNEW"},
{R"BANKOLD(structure=float4(float3(region.x,wet,saturate(vertical))*body,body);)BANKOLD",R"BANKNEW(// Hanging rolls see more of the bright marine horizon than
    // the hollows between them. The regional base already came from the same
    // density sample, so this sky-view approximation needs no extra tap.
    float regionalBase=.24f+.27f*(region.z-.5f);
    float ordinaryBase=regionalBase+.24f*(rolls.x-.5f)+.08f*(rolls.w-.5f);
    float core=smoothstep(.24f,.83f,heavyPatch);
    float shoulder=smoothstep(.04f,.37f,heavyPatch)*(1.f-core);
    float hanging=saturate(.5f+(regionalBase-ordinaryBase)*4.35f+.28f*shoulder-.61f*core);
    float foldsOpen=saturate(.5f+1.35f*(folds.x-.5f)+.49f*(folds.w-.5f)+.19f*shoulder-.36f*core);
    // A hanging lobe sees more of the sea horizon. Its recess receives
    // less lateral fill. Keep the variation in world space at every LOD.
    float tilt=skirt*fringe*(.59f*windFace+.73f*scud);
    // Both the main and reflection views use the disturbed interface.
    // Broken edges receive diffuse horizon light even under a dark core.
    tilt+=mixing*(1.55f*turnLight+.59f*billow);
    hanging=saturate(hanging+skirt*(.36f*ingress-.39f*eddy-.071f+.34f*curl)+tilt);
    foldsOpen=saturate(foldsOpen+skirt*(.21f*ingress+.82f*eddy+.71f*lateral+.32f*(cleft-.5f))+.57f*tilt);
    structure=float4(float3(hanging,foldsOpen,saturate(vertical))*body,body);)BANKNEW"},
{R"BANKOLD(if(towerLight && farSample && highSunFill>0.0f) {)BANKOLD",R"BANKNEW(if(viewRelief.w < -1.5f) {
            float under=(1.f-smoothstep(.04f,.66f,h))*(1.f-exp(-sunTau*.32f));
            float2 folds=structure.xy/max(structure.w,.00001f);
            float exposure=saturate(dot(folds,float2(.66f,.34f))+.09f*localRelief);
            float daylight=(1.f-saturate(cloudLightDirection.w))*smoothstep(.025f,.22f,lightDirection.y);
            float3 luma=float3(.2126f,.7152f,.0722f);
            // A grey marine horizon and ocean return some of the surrounding
            // daylight into the underside. Deep folds see less of that source.
            float skyIrradiance=max(dot(ambient,luma),dot(towerSkyTop,luma)*.52f);
            float shower=smoothstep(.14f,.77f,cloudWeather.rain)*
                        (.34f+.66f*smoothstep(-.026f,.155f,lightDirection.y));
            float openRim=smoothstep(-.082f,.139f,lightDirection.y);
            daylight=max(daylight,shower*(.24f+.69f*openRim));
            // The sea horizon still returns diffuse light at dusk,
            // when the direct beam and its optical depth can vanish.
            float baseSky=(1.f-smoothstep(.09f,.53f,h))*shower;
            under+=max(0.f,.72f*baseSky-under);
            float facing=lerp(exposure,smoothstep(.021f,.897f,exposure),shower*.56f);
            float level=lerp(lerp(.68f,1.76f,exposure),lerp(.46f,1.59f,facing),shower);
            float3 silver=skyIrradiance*level*float3(.99f,1.005f,1.04f);
            ambient=lerp(ambient,silver,under*daylight*.91f);
            multipleLighting*=1.f-(.11f+.19f*shower)*under*(1.f-facing);
        }
        [branch] if(towerLight && farSample && highSunFill>0.0f) {)BANKNEW"},
{R"BANKOLD(        towerDensity=SampleTowerCumulus(uv,height,bounds.y-bounds.x,weather,wet,footprint,
            lodOverride,distanceWeight,p.xz-cameraPositionTime.xz,towerStructure,towerRelief);
)BANKOLD",R"BANKNEW(        bool marineBank=cloudMiddleShape.w>.5f && wet>0.f;
        float convective=marineBank ? BankConvection(weather.convection,weather.instability) : 0.f;
        bankMix=marineBank ? BankTransition(wet,convective) : 0.f;
        float towerShare=bankMix>0.f ? lerp(1.f,BankTowerShare(weather.coverage,wet,convective),bankMix) : 1.f;
        [branch] if(towerShare>.0001f)
            towerDensity=SampleTowerCumulus(uv,height,bounds.y-bounds.x,weather,wet,footprint,
                lodOverride,distanceWeight,p.xz-cameraPositionTime.xz,towerStructure,towerRelief)*towerShare;
        if(marineBank && towerDensity>0.f) {
            // Reserve the original shadow-node count for separately readable
            // cumulus crowns before the mature grey sheet takes over.
            float originalShoulder=smoothstep(.015f,.075f,wet)*(1.f-bankMix)*(1.f-convective)*
                smoothstep(.53f,.78f,weather.coverage);
            towerRelief.w-=.375f*originalShoulder;
        }
        [branch] if(bankMix>0.f) {
            float4 bankStructure,bankRelief;
            float bank=SampleVoyageCloudBank(uv,height,bounds.y-bounds.x,footprint,lodOverride,
                weather.coverage,wet,convective,bankStructure,bankRelief);
            float density=bank*BankMass(weather.coverage,weather.cloudMass,wet,convective)*
                volumetricCloudParams0.z*cloudMaterialShape1.z*distanceWeight*bankMix;
            if(density>towerDensity) {
                towerDensity=density;towerStructure=bankStructure;towerRelief=bankRelief;
            }
        }
        // Natural R8 has one humidity-driven condensate layer. The legacy
        // uniform sheet still belongs to materials without the regional banks.
        if(marineBank) {
            height=towerRelief.w < -1.5f && towerStructure.w>0.f ?
                saturate(towerStructure.z/towerStructure.w) : saturate(height);
            structure=towerStructure;reliefSample=towerRelief;
            return towerDensity;
        }
)BANKNEW"},
{R"BANKOLD(    bool traceLight = any(directColor > 0.0f);)BANKOLD",R"BANKNEW(    [branch] if(cloudMiddleShape.w>.5f) {
        // Sunset light competes with blue hemispheric fill. Only genuinely
        // sun-facing or transmitting water receives the warm beam.
        float lowSun=saturate(cloudAmbientBottom.w)*(1.f-saturate(cloudLightDirection.w))*
            smoothstep(-.015f,.075f,lightDirection.y)*(1.f-smoothstep(.22f,.45f,lightDirection.y));
        lowSun*=smoothstep(.18f,.43f,atmosphereSkyParams2.x);
        float3 luminance=float3(.2126f,.7152f,.0722f);
        float3 skylight=float3(.84f,.87f,1.18f);
        towerSkyBottom=lerp(towerSkyBottom,dot(towerSkyBottom,luminance)*skylight,lowSun*.58f);
        towerSkyTop=lerp(towerSkyTop,dot(towerSkyTop,luminance)*float3(.94f,.95f,1.10f),lowSun*.32f);
        towerDirect*=lerp(float3(1,1,1),float3(1.12f,.89f,.73f),lowSun);
        towerBounce*=lerp(float3(1,1,1),float3(1.10f,.80f,.84f),lowSun);
    }
    bool traceLight = any(directColor > 0.0f);)BANKNEW"},
{R"BANKOLD(    float wet,float footprint,float2 lodOverride,float distanceWeight,float2 cameraOffset,)BANKOLD",R"BANKNEW(    float wet,float footprint,float2 lodOverride,float distanceWeight,float2 cameraOffset,float localRain,)BANKNEW"},
{R"BANKOLD(1.f-smoothstep(.13f,.67f,atmosphereSkyParams3.y))BANKOLD",R"BANKNEW(1.f-smoothstep(.13f,.67f,localRain))BANKNEW"},
{R"BANKOLD(lodOverride,distanceWeight,p.xz-cameraPositionTime.xz,towerStructure,towerRelief)*towerShare;)BANKOLD",R"BANKNEW(lodOverride,distanceWeight,p.xz-cameraPositionTime.xz,cloudWeather.rain,towerStructure,towerRelief)*towerShare;)BANKNEW"},
{R"BANKOLD(    out float height,out float4 structure,out float4 reliefSample)
{
    height=(p.y-bounds.x)/(bounds.y-bounds.x);)BANKOLD",R"BANKNEW(    out float height,out float4 structure,out float4 reliefSample,out VoyageCloudWeather cloudWeather)
{
    cloudWeather=VoyageObserverWeather();
    height=(p.y-bounds.x)/(bounds.y-bounds.x);)BANKNEW"},
{R"BANKOLD(    float wet=smoothstep(cloudUnifiedHumidity.x,cloudUnifiedHumidity.y,weather.moisture);
    float2 uv=(p.xz-lowCloudWindParams.xy*56.0f))BANKOLD",R"BANKNEW(    cloudWeather=VoyageWeatherAtCloud(weather);
    float wet=smoothstep(cloudUnifiedHumidity.x,cloudUnifiedHumidity.y,weather.moisture);
    float2 uv=(p.xz-lowCloudWindParams.xy*56.0f))BANKNEW"},
{R"BANKOLD(    out float height,out float4 structure,out float4 reliefSample,out float altitudeOffset,out float fineWeight)
{
    height=0;structure=0;reliefSample=0;)BANKOLD",R"BANKNEW(    out float height,out float4 structure,out float4 reliefSample,out float altitudeOffset,out float fineWeight,
    out VoyageCloudWeather cloudWeather)
{
    cloudWeather=VoyageObserverWeather();
    height=0;structure=0;reliefSample=0;)BANKNEW"},
{R"BANKOLD(        distanceWeight,0.0f,height,structure,reliefSample);)BANKOLD",R"BANKNEW(        distanceWeight,0.0f,height,structure,reliefSample,cloudWeather);)BANKNEW"},
{R"BANKOLD(        float localHeight;float4 localStructure,localRelief;)BANKOLD",R"BANKNEW(        float localHeight;float4 localStructure,localRelief; VoyageCloudWeather brushWeather;)BANKNEW"},
{R"BANKOLD(CloudBrushInkAt(p.xz,layer),localHeight,localStructure,localRelief);)BANKOLD",R"BANKNEW(CloudBrushInkAt(p.xz,layer),localHeight,localStructure,localRelief,brushWeather);)BANKNEW"},
{R"BANKOLD(float SampleVolumeDensity(float3 p, float footprint, float2 lodOverride, float fineOverride, bool allowLayoutSkip,
    out float height, out float4 structure, out float4 reliefSample, out float altitudeOffset, out float fineWeight)
{
    [branch] if(!LegacyCloudMode())return SampleUnifiedCloudDensity(p,footprint,lodOverride,fineOverride,allowLayoutSkip,
        height,structure,reliefSample,altitudeOffset,fineWeight);
    return SampleLegacyCloudDensity(p,footprint,lodOverride,fineOverride,allowLayoutSkip,
        height,structure,reliefSample,altitudeOffset,fineWeight);
})BANKOLD",R"BANKNEW(float SampleVolumeWithWeather(float3 p, float footprint, float2 lodOverride, float fineOverride, bool allowLayoutSkip,
    out float height, out float4 structure, out float4 reliefSample, out float altitudeOffset, out float fineWeight,
    out VoyageCloudWeather cloudWeather)
{
    cloudWeather=VoyageObserverWeather();
    [branch] if(!LegacyCloudMode())return SampleUnifiedCloudDensity(p,footprint,lodOverride,fineOverride,allowLayoutSkip,
        height,structure,reliefSample,altitudeOffset,fineWeight,cloudWeather);
    return SampleLegacyCloudDensity(p,footprint,lodOverride,fineOverride,allowLayoutSkip,
        height,structure,reliefSample,altitudeOffset,fineWeight);
}
float SampleVolumeDensity(float3 p, float footprint, float2 lodOverride, float fineOverride, bool allowLayoutSkip,
    out float height, out float4 structure, out float4 reliefSample, out float altitudeOffset, out float fineWeight)
{
    VoyageCloudWeather unusedWeather;
    return SampleVolumeWithWeather(p,footprint,lodOverride,fineOverride,allowLayoutSkip,
        height,structure,reliefSample,altitudeOffset,fineWeight,unusedWeather);
})BANKNEW"},
{R"BANKOLD(float density = SampleVolumeDensity(p,footprint,float2(-1,-1),-1.0f,
            allowLayoutSkip,h,structure,viewRelief,altitudeOffset,viewFineWeight);)BANKOLD",R"BANKNEW(VoyageCloudWeather cloudWeather;
        float density = SampleVolumeWithWeather(p,footprint,float2(-1,-1),-1.0f,
            allowLayoutSkip,h,structure,viewRelief,altitudeOffset,viewFineWeight,cloudWeather);)BANKNEW"},
{R"BANKOLD(float3 towerSkyTop=cloudAmbientTop.rgb,towerSkyBottom=cloudAmbientBottom.rgb;)BANKOLD",R"BANKNEW(float3 towerSkyTop=cloudAmbientTop.rgb,towerSkyBottom=cloudAmbientBottom.rgb;
    float3 topPressureSlope=0.f,bottomPressureSlope=0.f;)BANKNEW"},
{R"BANKOLD(        towerSkyTop=lerp(towerSkyTop,openTop,.78f*openSky);)BANKOLD",R"BANKNEW(        // Open-sky lighting is affine in weather pressure. Precompute its
        // slope once per ray, then evaluate it at each cloud's own pressure.
        topPressureSlope=(towerSkyTop-openTop)*(.78f*.68f*daylight);
        bottomPressureSlope=(towerSkyBottom-openBottom)*(.85f*.68f*daylight);
        towerSkyTop=lerp(towerSkyTop,openTop,.78f*openSky);)BANKNEW"},
{R"BANKOLD(        towerSkyBottom=lerp(towerSkyBottom,dot(towerSkyBottom,luminance)*skylight,lowSun*.58f);)BANKOLD",R"BANKNEW(        bottomPressureSlope=lerp(bottomPressureSlope,dot(bottomPressureSlope,luminance)*skylight,lowSun*.58f);
        topPressureSlope=lerp(topPressureSlope,dot(topPressureSlope,luminance)*float3(.94f,.95f,1.10f),lowSun*.32f);
        towerSkyBottom=lerp(towerSkyBottom,dot(towerSkyBottom,luminance)*skylight,lowSun*.58f);)BANKNEW"},
{R"BANKOLD(        [branch] if(towerLight)
            TowerIncidentLight(h,localRelief,density,nearDensity,sunTau,phase0,phase1,
                towerDirect,towerBounce,towerSkyTop,towerSkyBottom,ambient,directLighting,multipleLighting);)BANKOLD",R"BANKNEW(        float pressureDelta=cloudWeather.pressure-atmosphereSkyParams3.w;
        float3 localSkyTop=towerSkyTop+pressureDelta*topPressureSlope;
        [branch] if(towerLight)
            TowerIncidentLight(h,localRelief,density,nearDensity,sunTau,phase0,phase1,
                towerDirect*cloudWeather.sunGain,towerBounce*cloudWeather.sunGain,
                localSkyTop,towerSkyBottom+pressureDelta*bottomPressureSlope,ambient,directLighting,multipleLighting);
        if(towerLight && structure.x<0.f) {
            // A broad base in solar shadow still receives diffuse light from
            // the bright marine horizon. Its folds see different solid angles
            // of sky, including in places where the solar ray is opaque.
            float daylight=(1.f-saturate(cloudLightDirection.w))*smoothstep(.12f,.40f,lightDirection.y);
            float shade=daylight*(1.f-smoothstep(.16f,.62f,h))*
                (1.f-smoothstep(.012f,.30f,sunlight));
            float folds=saturate(-structure.x/max(structure.w,.00001f)-1.f+.10f*localRelief);
            const float3 luma=float3(.2126f,.7152f,.0722f);
            float skylight=max(dot(ambient,luma),dot(localSkyTop,luma)*.42f);
            float3 diffuse=skylight*lerp(.68f,1.52f,folds)*float3(.93f,1.f,1.08f);
            ambient=lerp(ambient,diffuse,shade*.85f);
        })BANKNEW"},
{R"BANKOLD(dot(towerSkyTop,luma)*.52f)BANKOLD",R"BANKNEW(dot(localSkyTop,luma)*.52f)BANKNEW"},
{R"BANKOLD(smoothstep(.03f,.28f,fogSunDirection.y)*
        (1.0f-smoothstep(.08f,.65f,max(atmosphereSkyParams3.y,atmosphereSkyParams3.x))) : 0.0f;)BANKOLD",R"BANKNEW(smoothstep(.03f,.28f,fogSunDirection.y) : 0.0f;)BANKNEW"},
{R"BANKOLD(float farWeight=smoothstep(.5f,1.0f,CloudDistanceLodBlend(t).y)*highSunFill;)BANKOLD",R"BANKNEW(float farWeight=smoothstep(.5f,1.0f,CloudDistanceLodBlend(t).y)*highSunFill*
                (1.f-smoothstep(.08f,.65f,cloudWeather.rainOrFog));)BANKNEW"},
{R"BANKOLD(float SampleUnifiedCloudDensity(float3 p,)BANKOLD",R"BANKNEW(float SampleUnifiedCloudDensity(float bridgeWeight,float3 p,)BANKNEW"},
{R"BANKOLD(if(cloudMiddleShape.w>.5f && cloudVariant.x<-.5f)
            VoyageStormDensity(p,)BANKOLD",R"BANKNEW(if(bridgeWeight>.0001f && cloudMiddleShape.w>.5f && cloudVariant.x<-.5f)
            VoyageStormDensity(bridgeWeight,p,)BANKNEW"},
{R"BANKOLD(float SampleVolumeWithWeather(float3 p,)BANKOLD",R"BANKNEW(float SampleVolumeWithWeather(float bridgeWeight,float3 p,)BANKNEW"},
{R"BANKOLD(return SampleUnifiedCloudDensity(p,footprint,)BANKOLD",R"BANKNEW(return SampleUnifiedCloudDensity(bridgeWeight,p,footprint,)BANKNEW"},
{R"BANKOLD(float SampleVolumeDensity(float3 p,)BANKOLD",R"BANKNEW(float SampleVolumeDensity(float bridgeWeight,float3 p,)BANKNEW"},
{R"BANKOLD(return SampleVolumeWithWeather(p,footprint,)BANKOLD",R"BANKNEW(return SampleVolumeWithWeather(bridgeWeight,p,footprint,)BANKNEW"},
{R"BANKOLD(float CloudLightOpticalDepth(float3 p,)BANKOLD",R"BANKNEW(float CloudLightOpticalDepth(float bridgeWeight,float3 p,)BANKNEW"},
{R"BANKOLD(density = SampleVolumeDensity(samplePosition,)BANKOLD",R"BANKNEW(density = SampleVolumeDensity(bridgeWeight,samplePosition,)BANKNEW"},
{R"BANKOLD(    } else ray=WorldRayFromUv(uv);
    // Distant cloud weather)BANKOLD",R"BANKNEW(    } else ray=WorldRayFromUv(uv);
    float bridgeWeight=seaProbe ? 1.f : VoyageStormLowViewWeight(origin,ray.y);
    // Distant cloud weather)BANKNEW"},
{R"BANKOLD(float density = SampleVolumeWithWeather(p,)BANKOLD",R"BANKNEW(float density = SampleVolumeWithWeather(bridgeWeight,p,)BANKNEW"},
{R"BANKOLD(if (traceLight) sunTau = CloudLightOpticalDepth(p,)BANKOLD",R"BANKNEW(if (traceLight) sunTau = CloudLightOpticalDepth(bridgeWeight,p,)BANKNEW"},
{R"BANKOLD(float density=SampleVolumeDensity(p,footprint,float2(-1,-1),-1.0f,false,h,)BANKOLD",R"BANKNEW(float density=SampleVolumeDensity(1.f,p,footprint,float2(-1,-1),-1.0f,false,h,)BANKNEW"}
,
{R"BANKOLD(    float relief=0.0f,erosion=0.0f,groupRelief=0.0f;float3 warp=0.0f,groupWarp=0.0f;)BANKOLD",R"BANKNEW(    float baseDryness=0.f,baseStrength=0.f;
    float relief=0.0f,erosion=0.0f,groupRelief=0.0f;float3 warp=0.0f,groupWarp=0.0f;)BANKNEW"},
{R"BANKOLD(        float upper=smoothstep(.12f,.48f,(height-(.095f+.052f*cell.z))/lerp(.30f,.79f,development));)BANKOLD",R"BANKNEW(        baseDryness=VoyageTowerBaseDryness(broad,curl,fine);
        baseStrength=VoyageTowerBaseStrength(wet,weather.convection,weather.instability,cloudMaterialShape0.w);
        float upper=smoothstep(.12f,.48f,(height-(.095f+.052f*cell.z))/lerp(.30f,.79f,development));)BANKNEW"},
{R"BANKOLD(        development,cell.z,relief,erosion,plumes)*cell.w;)BANKOLD",R"BANKNEW(        development,cell.z,relief,erosion,plumes)*cell.w;
    float baseH=VoyageLocalBaseHeight(cell.x+warp.x,cell.y+warp.y,height+warp.z,development,cell.z);
    body*=VoyageTowerBaseCondensate(baseH,baseDryness,baseStrength);)BANKNEW"},
{R"BANKOLD(        if(regional>body){body=regional;cell.z=group.z;development=groupGrowth;relief=groupRelief;})BANKOLD",R"BANKNEW(        float groupBaseH=VoyageGroupBaseHeight(groupHeight+groupWarp.z,groupGrowth,group.z);
        regional*=VoyageTowerBaseCondensate(groupBaseH,baseDryness,baseStrength);
        if(regional>body){body=regional;cell.z=group.z;development=groupGrowth;relief=groupRelief;baseH=groupBaseH;})BANKNEW"},
{R"BANKOLD(structure.x=-(1.f+saturate(.50f+1.35f*relief-.34f*erosion))*body;)BANKOLD",R"BANKNEW(structure.x=-(1.f+saturate(.50f+1.35f*relief-.34f*erosion+
            (.50f-baseDryness)*.75f*baseStrength*(1.f-smoothstep(.11f,.33f,baseH))))*body;)BANKNEW"}
,
{R"BANKOLD(    float baseDryness=0.f,baseStrength=0.f;)BANKOLD",R"BANKNEW(    float baseDryness=0.f,baseStrength=0.f,sideFold=.5f;)BANKNEW"},
{R"BANKOLD(        baseDryness=VoyageTowerBaseDryness(broad,curl,fine);)BANKOLD",R"BANKNEW(        baseDryness=VoyageTowerBaseDryness(broad,curl,fine);
        // A second orientation of the same filtered lobes describes the cloud
        // surface facing the lateral sky rather than its condensation floor.
        sideFold=saturate(.50f+1.14f*(curl.y-.47f)+.83f*(broad.x-.51f));)BANKNEW"},
{R"BANKOLD(    if(cloudMiddleShape.w>.5f && cloudDiagnosticParams.x<.5f)
        structure.x=-(1.f+saturate(.50f+1.35f*relief-.34f*erosion+
            (.50f-baseDryness)*.75f*baseStrength*(1.f-smoothstep(.11f,.33f,baseH))))*body;)BANKOLD",R"BANKNEW(    if(cloudMiddleShape.w>.5f && cloudDiagnosticParams.x<.5f) {
        structure.x=-(1.f+saturate(.50f+1.35f*relief-.34f*erosion+
            (.50f-baseDryness)*.75f*baseStrength*(1.f-smoothstep(.11f,.33f,baseH))))*body;
        structure.yz=float2(saturate(baseH),sideFold)*body;
    })BANKNEW"},
{R"BANKOLD(            ambient=lerp(ambient,diffuse,shade*.85f);)BANKOLD",R"BANKNEW(            ambient=lerp(ambient,diffuse,shade*.85f);
            // A neighbouring cloud can intercept the whole sun ray while a
            // lateral shoulder still sees the diffuse marine horizon. Use the
            // winning lobe's height, independent of its altitude in the layer.
            float2 shoulder=structure.yz/max(structure.w,.00001f);
            float cheeks=(.45f+.55f*smoothstep(.01f,.15f,shoulder.x))*
                (1.f-smoothstep(.40f,.75f,shoulder.x));
            float highDay=daylight*smoothstep(.30f,.62f,lightDirection.y);
            float screened=highDay*cheeks*(1.f-smoothstep(.012f,.17f,sunlight))*
                (1.f-smoothstep(.20f,.54f,cloudWeather.rainOrFog));
            float slope=clamp((density-nearDensity)/(.20f+density),-1.f,1.f);
            float opening=smoothstep(.21f,.79f,.63f*shoulder.y+.37f*folds+.14f*slope);
            float skyLum=dot(max(localSkyTop,0.f),luma);
            float horizonLum=min(skyLum*1.25f,dot(max(atmosphereSkyParams1.rgb,0.f),luma));
            float incident=lerp(skyLum,horizonLum,.35f);
            float oldLum=dot(ambient,luma);
            float target=lerp(oldLum*.91f,max(oldLum,.96f*incident),opening);
            float gain=clamp(target/max(.001f,oldLum),.91f,1.82f);
            ambient*=lerp(1.f,gain,screened);)BANKNEW"},
{R"BANKOLD(float coverage=smoothstep(.01f,.065f,edge);)BANKOLD",R"BANKNEW(// The projected sun field also borders clear offshore water at altitude.
    // Reuse its distance-based continuation instead of revealing the square map.
    marine=max(marine,nearWater*smoothstep(160.f,480.f,cameraPositionTime.y-p.y));
    float coverage=smoothstep(.01f,.065f,edge);)BANKNEW"},
{R"BANKOLD(transmission=towerSurfaceSunMap.SampleLevel(sceneSampler,mapUv,0);)BANKOLD",R"BANKNEW(transmission=towerSurfaceSunMap.SampleLevel(sceneSampler,clamp(mapUv,.5f/96.f,1.f-.5f/96.f),0);)BANKNEW"},
{R"BANKOLD(    sea=lerp(sea,saturate(fogColor.rgb),fogMix);)BANKOLD",R"BANKNEW(    // Keep the metric water reflective through the mesh handoff. Directional
    // atmospheric extinction below already accounts for the entire sea path.
    // MetricSeaFootprint hands the water to the analytic sea between
    // 65 and 230 metres. A second altitude in world units suppressed
    // the resolved wave spectrum for hundreds of metres after handoff.
    float eyeMetres=cameraPositionTime.y/max(.0001f,CloudPhysicalUnitsPerMetre());
    // This factor gates the availability of the offshore transform.
    // The area covered by its radiance is faded separately at the hit.
    // Do not attenuate the same normal distribution twice at mid-height.
    float momentWind=smoothstep(.36f,.84f,weatherWindParams.z);
    float aerial=smoothstep(65.f,lerp(97.f,114.f,momentWind),eyeMetres);
    float3 sun=normalize(fogSunDirection.xyz+float3(0.f,.00001f,0.f));
    float2 waterXZ=cameraPositionTime.xz+range*ray.xz;
    float resolved=1.f-smoothstep(3500.f,9800.f,range);
    float2 slope=0.f;
    float whiteFraction=0.f;
    float2 filmSlope=0.f,sunAxis=float2(1.f,0.f);
    float2 skyFilm=0.f;
    float focusing=0.f;
    float facetWidth=4.f;
    [branch] if(aerial>0.f && resolved>0.f) {
        // The metric sea continues past the mesh. Use broad patches of
        // water slope for the sky reflection and solar lobe on that surface.
        // Two globally coherent wave trains made a visible crossing lattice.
        float2 water=waterXZ-cameraPositionTime.w*float2(8.f,3.f);
        float2 patch=float2(dot(water,float2(.8f,.6f))/12288.f,
                            dot(water,float2(-.6f,.8f))/10240.f);
        uint width,height; sceneTexture.GetDimensions(width,height);
        // A grazing pixel covers a longer strip of water. Average the
        // existing 256-square noise field over this projected footprint.
        float span=2.f*range/max(float(height)*surfaceCosine,1.f);
        float mip=log2(max(2.f,span*(256.f/10240.f)));
        float2 field=cloudPlaneNoise.SampleLevel(cloudNoiseSampler,patch,mip).zw;
        slope=(field-float2(.5002f,.5125f))*float2(.100f,.129f);
    }
    // Use the broad slope for grazing sky reflection even away from the sun.
    // Back-facing facets disappear behind the upwind face. Bound their
    // reflected sky footprint as it shrinks towards the horizon.
    float skyOffset=dot(slope,ray.xz)*resolved;
    float widthLimit=max(.016f,.69f*surfaceCosine);
    float occluded=skyOffset*rsqrt(1.f+(skyOffset*skyOffset)/(widthLimit*widthLimit));
    float roughening=.48f+.52f*smoothstep(.08f,.40f,surfaceCosine);
    float perturbed=saturate(grazing+occluded*roughening);
    float rim=perturbed*perturbed;
    sea+=(reflection-body)*(.9796f*(rim*rim*perturbed-squared*squared*grazing))*aerial;
    float3 halfVector=normalize(sun-ray+float3(0.f,.00001f,0.f));
    float shine=pow(saturate(dot(normalize(float3(slope.x*resolved,1.f,slope.y*resolved)),halfVector)),128.f);
    // Isolate the collimated part of the water radiance. The cloud
    // transmission applies to this path only. In particular, the
    // grazing sky reflection survives the shadow of an opaque tower.
    float skyReturn=fresnel+.9796f*(rim*rim*perturbed-squared*squared*grazing)*aerial;
    // Evaluate the two unpolarised dielectric terms on the resolved
    // face. Keep the existing masking function for grazing footprints
    // containing many hidden slopes. Account for both parts exactly
    // once, before the shadowed direct beam and the cloud reflection.
    // The near vertical view sees a narrow image of the sky in
    // each resolved ripple. Evaluate Fresnel and sample the cloud field
    // on that same normal. Keep the solar half-vector and its angular
    // variance separate so the short wave never contributes twice.
    float2 mirrorSlope=slope*resolved+skyFilm;
    float faceCos=saturate((surfaceCosine-dot(mirrorSlope,ray.xz))*rsqrt(1.f+dot(mirrorSlope,mirrorSlope)));
    float index2=1.336f*1.336f;
    float transmitted=sqrt(index2-1.f+faceCos*faceCos);
    float rs=(faceCos-transmitted)/(faceCos+transmitted);
    float rp=(faceCos*index2-transmitted)/(faceCos*index2+transmitted);
    float interfaceReturn=.5f*(rs*rs+rp*rp);
    float useFacet=smoothstep(.11f,.41f,surfaceCosine)*smoothstep(.06f,.32f,faceCos);
    float changeOfSky=(interfaceReturn-skyReturn)*useFacet*resolved*aerial;
    skyReturn+=changeOfSky;
    sea+=(reflection-body)*changeOfSky;
    // Project the reflected wave ray back into the same cloud field
    // seen from the deck. The mip footprint grows with unresolved
    // roughness and at the longitude singularity. A missing probe is
    // an exact fallback to the existing atmospheric receiver.
    [branch] if(offshoreDome.w>.5f && aerial>.0001f && resolved>.0001f) {
        float3 n=normalize(float3(mirrorSlope.x,1.f,mirrorSlope.y));
        float3 r=reflect(ray,n);
        float above=smoothstep(.009f,.108f,r.y);
        float2 delta=waterXZ-offshoreDome.xz;
        float baseHeight=max(46.f,offshoreDome.y);
        float t=clamp(baseHeight/max(.045f,r.y),45.f,3800.f);
        float3 hit=float3(delta.x,0.f,delta.y)+r*t;
        float3 d=hit*rsqrt(max(.001f,dot(hit,hit)));
        float meridian=max(.068f,length(d.xz));
        float longitudinal=.5f+atan2(d.x,d.z+1.e-7f)*.159154943f;
        float wind=saturate(weatherWindParams.z);
        float blur=.033f+.052f*wind+.068f*(1.f-smoothstep(.03f,.36f,surfaceCosine));
        blur+=.101f*smoothstep(260.f,2120.f,range);
        float lobes=blur*max(15.279f/meridian,48.f*meridian);
        float level=clamp(log2(max(1.f,lobes)),0.f,4.f);
        // Azimuth wraps. Clamp the elevation inside both mip footprints,
        // continuously, to avoid sampling zenith through the horizon.
        float edge=exp2(level)/48.f;
        float2 projected=float2(longitudinal,clamp(d.y,edge,1.f-edge));
        float4 cloud=offshoreClouds.SampleLevel(offshoreSampler,projected,level);
        float3 clear=lerp(air,zenith,saturate(.08f+.92f*r.y))*.86f;
        float3 radiance=max(0.f,cloud.rgb)+clear*saturate(cloud.a);
        float3 contrast=clamp(radiance-reflection,-.81f*reflection,1.86f*reflection+.036f);
        float coverage=above*smoothstep(.009f,.065f,d.y)*aerial*resolved;
        float distant=length(delta)/baseHeight;
        coverage*=1.f-smoothstep(2.15f,11.7f,distant);
        float3 change=contrast*coverage*(.85f-.22f*saturate(wet));
        reflection+=change;
        sea+=change*skyReturn;
    }
    float3 bodyReturn=max(0.f,sea-reflection*skyReturn);
    float3 sunlight=max(0.f,cloudLightColorIntensity.rgb*cloudLightColorIntensity.a)*saturate(sun.y);
    float3 skylight=max(cloudAmbientTop.rgb,.024f);
    float3 weights=float3(.2126f,.7152f,.0722f);
    float beamY=dot(sunlight,weights);
    float sunRatio=min(.78f,beamY/(beamY+2.25f*dot(skylight,weights)));
    float3 specular=aerial*fogSunColorIntensity.rgb*saturate(fogSunColorIntensity.w)*shine*
        smoothstep(.01f,.13f,sun.y)*(.08f+.23f*fresnel);
    // Resolve solar radiance from the distribution of slopes around the
    // same visible normal used by the cloud reflection. The angular width
    // includes the unresolved film and increases with the projected ray.
    float sunCover=aerial*resolved*smoothstep(.063f,.238f,sun.y)*
        smoothstep(.032f,.18f,surfaceCosine)*(1.f-smoothstep(.27f,.68f,wet));
    [branch] if(sunCover>.0001f && halfVector.y>.54f && fogSunColorIntensity.w>0.f) {
        // Short capillary waves broaden the image of the solar disc.
        // On resolved ripples retain their direction. At a distance use
        // a mixture of sheltered and wind-exposed facets, both normalised
        // over slope space, to carry the same return into the shoulders.
        float2 mean=slope*resolved+1.21f*filmSlope;
        float2 delta=halfVector.xz/halfVector.y-mean;
        float2 offset=float2(dot(delta,sunAxis),dot(delta,float2(-sunAxis.y,sunAxis.x)));
        float wind=saturate(weatherWindParams.z);
        float sx=.021f+.014f*wind+.024f*smoothstep(.047f,.64f,facetWidth);
        float unresolved=smoothstep(.41f,3.1f,facetWidth);
        float2 sigma=sqrt(sx*sx*float2(1.f,.622f)+unresolved*float2(.0053f,.0021f));
        float breeze=smoothstep(.18f,.89f,wind);
        float film=saturate(length(filmSlope)*9.f);
        float shoulder=.14f+.19f*breeze+.041f*film;
        float2 center=sigma*(.881f+.059f*unresolved);
        float2 gust=sqrt(sigma*sigma+float2(.0114f,.0075f)*(.23f+.77f*breeze));
        float2 t=offset/center;
        float2 u=offset/gust;
        float core=.159154943f*exp2(-.72134752f*dot(t,t))/(center.x*center.y);
        float flank=.159154943f*exp2(-.72134752f*dot(u,u))/(gust.x*gust.y);
        float density=lerp(core,flank,shoulder);
        float halfY2=halfVector.y*halfVector.y;
        float f=1.f-saturate(-dot(halfVector,ray));
        float fr=.0204f+.9796f*f*f*f*f*f;
        float3 facetNormal=normalize(float3(mean.x,1.f,mean.y));
        float nv=saturate(-dot(facetNormal,ray));
        float nl=saturate(dot(facetNormal,sun));
        float shelter=smoothstep(.019f,.19f,nv)*smoothstep(.015f,.18f,nl);
        float direct=fr*density*shelter/(4.f*max(.138f,nv)*halfY2*halfY2);
        // Bound exposed glints before the half precision target. Preserve
        // a wide return from the unresolved tail of the spectrum.
        float glint=direct/(1.f+.069f*direct);
        float3 radiance=fogSunColorIntensity.rgb*saturate(fogSunColorIntensity.w);
        float reach=smoothstep(.54f,.76f,halfVector.y)*sunCover;
        specular+=reach*(radiance*(.94f*glint)-.84f*specular);
    }
    // A sun fleck has one path. The returning water light has a
    // distribution of path directions, especially below a steep view
    // of a clear sea. Match the fraction of that light which the local
    // sun map can remove to the water column under the near surface.
    // Keep the rest under hemispheric illumination. The extra fill
    // lives only inside a shadow and never lifts an unobscured sun.
    float penetration=smoothstep(.31f,.86f,surfaceCosine)*
        smoothstep(.04f,.41f,sun.y)*(1.f-smoothstep(.08f,.67f,wet));
    float3 collimated=1.f-penetration*float3(.251f,.443f,.394f);
    float3 directWater=bodyReturn*(sunRatio*collimated)+specular;
    sea+=specular;
    sea=lerp(sea,saturate(fogColor.rgb),fogMix*(1.f-.48f*aerial));)BANKNEW"},
{R"BANKOLD(    float seaRange=0.f,seaCosine=0.f,seaBlend=0.f,opticalSeaDistance=0.f,seaDetail=0.f;)BANKOLD",R"BANKNEW(    if(hardwareDepth<1.f) {
        uint width,height;depthTexture.GetDimensions(width,height);
        int2 dims=int2(width,height);
        int2 center=clamp(int2(input.uv*dims),int2(0,0),dims-1);
        [branch] if(stylizedDepthTexture.Load(int3(center,0)).r>hardwareDepth){
            // Integrate the footprint in linear scene colour before cloud shadows and fog.
            // Native depths exclude the ship, spray geometry and the sky at the horizon.
            float3 sum=sceneColor*4.f;
            float total=4.f;
            // The band-limited wind sea already has a projected footprint.
            // At sea level the 3x3 gather used to span several neighbouring
            // facets even at arm's length. Clip across unrelated wave faces
            // and retain its full support in the unresolved distance.
            float deck=1.f-smoothstep(29.f,107.f,cameraPositionTime.y);
            float resolved=deck*(1.f-smoothstep(42.f,165.f,solidDistance));
            float invZ=rcp(max(.0000005f,1.f-hardwareDepth));
            [unroll] for(int tap=0;tap<8;++tap){
                int2 delta=int2(tap<3?tap-1:(tap<5?(tap-3)*2-1:tap-6),tap<3?-1:(tap<5?0:1));
                int3 at=int3(clamp(center+delta,int2(0,0),dims-1),0);
                float d=depthTexture.Load(at).r;
                float w=(1+(delta.x==0 || delta.y==0))*(d<1.f && stylizedDepthTexture.Load(at).r>d);
                float separation=abs(d-hardwareDepth)*invZ;
                w*=1.f-resolved*smoothstep(.036f,.228f,separation);
                sum+=sceneTexture.Load(at).rgb*w;
                total+=w;
            }
            float grazing=1.f-saturate(abs(skyRay.y));
            float filtered=.67f+.30f*grazing;
            sceneColor=lerp(sceneColor,sum/total,lerp(filtered,.272f+.209f*grazing,resolved));
        }
    }
    float seaRange=0.f,seaCosine=0.f,seaBlend=0.f,opticalSeaDistance=0.f,seaDetail=0.f;)BANKNEW"},
{R"BANKOLD(float3 directShare=min(direct/(direct+fill),.90f);)BANKOLD",R"BANKNEW(float3 directShare=min(direct/(direct+fill),.90f);
    // Water has already resolved direct sunlight and reflected sky separately.
    // The diffuse-solid RGB estimate would remove red first under a warm sun,
    // colouring everything under the cloud, including neutral reflected light.
    uint waterWidth,waterHeight;depthTexture.GetDimensions(waterWidth,waterHeight);
    int3 waterAt=int3(clamp(int2(uv*float2(waterWidth,waterHeight)),int2(0,0),int2(waterWidth-1,waterHeight-1)),0);
    float waterDepth=depthTexture.Load(waterAt).r;
    if(waterDepth>=1.f || stylizedDepthTexture.Load(waterAt).r>waterDepth) {
        float3 view=normalize(cameraPositionTime.xyz-p+float3(0.f,.001f,0.f));
        float lobe=pow(saturate(dot(view,reflect(-toSun,float3(0,1,0)))),32.f);
        float support=1.f-smoothstep(.16f,.49f,length(mapUv-.5f));
        float directLuma=dot(directShare,float3(.2126f,.7152f,.0722f));
        float share=waterDepth>=1.f ? (.15f+.48f*lobe)*exp(-length(cameraPositionTime.xyz-p)/13500.f) : .12f;
        // Preserve the estimated shadowed luminance with a neutral attenuation.
        // A constant low cap would brighten broken clouds into a second sun path.
        float weightedShare=dot(max(radiance,0.f)*directShare,float3(.2126f,.7152f,.0722f))/max(brightness,.0001f);
        directShare=waterDepth>=1.f ? min(directLuma,share)*support : saturate(weightedShare);
    })BANKNEW"},
{R"BANKOLD(    float fogMood = saturate(volumeFogParams.z * 0.78f + fogShadowParams.x * 0.18f);)BANKOLD",R"BANKNEW(    // Distant illuminated cloud rims scatter into the marine aerosol.
    // The low-resolution HDR cloud image contains only premultiplied cloud
    // radiance. Ships, the solar disc and water glitter cannot seed a ray.
    float3 solar=normalize(fogSunDirection.xyz+float3(0.f,.0001f,0.f));
    float align=saturate(dot(skyRay,solar));
    float lowSun=smoothstep(.005f,.085f,solar.y)*(1.f-smoothstep(.30f,.52f,solar.y));
    float beneath=smoothstep(-.035f,.085f,solar.y-skyRay.y);
    float airPath=min(solidDistance,8000.f);
    airPath=lerp(airPath,min(airPath,cloudGuide.y/max(.0001f,cloudGuide.x)),saturate(cloudGuide.x));
    float marineLight=lowSun*beneath*smoothstep(60.f,1300.f,airPath)*
        (1.f-smoothstep(.20f,.78f,atmosphereSkyParams3.y));
    float2 altitude=CloudLayerBounds();
    marineLight*=1.f-smoothstep(altitude.x,altitude.y,cameraPositionTime.y);
    bool shaftsEnabled=volumetricLightParams.x>.5f && ((uint)sunsetQualityParams.z&1048576u)==0u;
    float strength=marineLight*smoothstep(.76f,.985f,align);
    [branch] if(strength>.002f && shaftsEnabled) {
        float z=dot(solar,curvatureForwardCoverage.xyz);
        float2 solarUv=.5f+.5f*float2(dot(solar,curvatureRightProjectionX.xyz)*curvatureRightProjectionX.w,
            -dot(solar,curvatureUpProjectionY.xyz)*curvatureUpProjectionY.w)/max(.02f,z);
        // Resolve the bright openings in angular sectors about the sun. Two
        // neighbouring sectors interpolate across each penumbra. Sampling the
        // same angular profile down a shaft avoids magnifying cloud-edge grain.
        float2 angle=(input.uv-solarUv)/float2(curvatureRightProjectionX.w,curvatureUpProjectionY.w);
        float slope=clamp(angle.x/max(angle.y,.012f),-3.f,3.f);
        float sector=slope*5.f;
        float left=floor(sector)*.2f;
        float blend=smoothstep(0.f,1.f,frac(sector));
        float2 opening=0.f;
        [unroll] for(int j=0;j<5;++j) {
            float h=.009f+.018f*j;
            float2 tap=solarUv+h*float2(left*curvatureRightProjectionX.w,curvatureUpProjectionY.w);
            float2 right=tap+float2(.2f*h*curvatureRightProjectionX.w,0.f);
            float4 a=cloudVolumeOpticsTexture.SampleLevel(sceneSampler,saturate(tap),0);
            float4 b=cloudVolumeOpticsTexture.SampleLevel(sceneSampler,saturate(right),0);
            float3 weights=float3(.36f,.52f,.12f);
            float2 rim=smoothstep(.52f,2.65f,float2(dot(a.rgb,weights),dot(b.rgb,weights)));
            float2 margin=min(min(tap,1.f-tap),min(right,1.f-right));
            opening+=rim*smoothstep(0.f,.035f,min(margin.x,margin.y));
        }
        float aperture=lerp(opening.x,opening.y,blend)*.2f;
        float below=smoothstep(.015f,.085f,angle.y)*(1.f-smoothstep(.24f,.53f,angle.y));
        float side=1.f-smoothstep(1.4f,2.8f,abs(slope));
        float distantAir=1.f-exp(-airPath*.00058f);
        float3 tint=lerp(float3(1.f,.38f,.12f),float3(1.f,.78f,.46f),smoothstep(.10f,.41f,solar.y));
        color+=tint*.68f*aperture*strength*distantAir*below*side;
    }
    // Low banks to either side of the sun can also light the air below them.
    // Limit this lookup to the distant horizon and to the sun-facing half of it.
    float horizonAir=smoothstep(-.23f,-.065f,skyRay.y)*(1.f-smoothstep(.004f,.079f,skyRay.y));
    // The separation is horizontal: looking farther down the main beam
    // must not admit a second layer of light from the lateral bank.
    float facing=dot(skyRay.xz,solar.xz)*rsqrt(max(.0001f,dot(skyRay.xz,skyRay.xz)*dot(solar.xz,solar.xz)));
    float bankWeather=smoothstep(.32f,.72f,atmosphereSkyParams2.x);
    float flank=marineLight*horizonAir*bankWeather*smoothstep(.30f,.68f,facing)*(1.f-smoothstep(.933f,.980f,facing));
    [branch] if(flank>.003f && shaftsEnabled) {
        // Trace slightly back toward the light as the sight line descends.
        // Interpolate bearings fixed in the world to soften each light shaft.
        float drop=max(.073f-skyRay.y,0.f);
        float2 bearing=skyRay.xz+solar.xz*(1.65f*drop);
        const float bearingStep=.0327249235f; // 192 bearings around the horizon
        float sector=atan2(bearing.y,bearing.x)/bearingStep;
        float sn,cs;
        sincos(floor(sector)*bearingStep,sn,cs);
        float2 axis=float2(cs,sn);
        float2 nextAxis=axis*.999464587f+float2(-sn,cs)*.032719083f;
        float2 openings=0.f;
        [unroll] for(int k=0;k<2;++k) {
            float2 az=k==0?axis:nextAxis;
            float brightest=0.f, sum=0.f, opacity=0.f;
            [unroll] for(int j=0;j<4;++j) {
                float3 sourceRay=float3(az.x,.042f+.025f*j,az.y);
                float forward=dot(sourceRay,curvatureForwardCoverage.xyz);
                float2 uv=.5f+.5f*float2(dot(sourceRay,curvatureRightProjectionX.xyz)*curvatureRightProjectionX.w,
                    -dot(sourceRay,curvatureUpProjectionY.xyz)*curvatureUpProjectionY.w)/max(.025f,forward);
                float2 margin=min(uv,1.f-uv);
                float4 cloud=cloudVolumeOpticsTexture.SampleLevel(sceneSampler,saturate(uv),0);
                float valid=smoothstep(0.f,.032f,min(margin.x,margin.y))*step(.025f,forward);
                float rim=smoothstep(.38f,1.48f,dot(cloud.rgb,float3(.36f,.52f,.12f)))*valid;
                brightest=max(brightest,rim);
                sum+=rim;
                opacity+=saturate(1.f-cloud.a)*valid;
            }
            // An isolated bright edge is not enough. The existing taps must
            // also see an optically thick bank through most of the elevation band.
            openings[k]=(.58f*brightest+.105f*sum)*smoothstep(.64f,.91f,opacity*.25f);
        }
        float opening=lerp(openings.x,openings.y,smoothstep(0.f,1.f,frac(sector)));
        float3 hazeLight=lerp(float3(1.f,.55f,.28f),float3(1.f,.83f,.68f),smoothstep(.09f,.40f,solar.y));
        color+=hazeLight*(.27f*smoothstep(.035f,.59f,opening)*flank*(1.f-exp(-airPath*.00048f)));
    }
    float fogMood = saturate(volumeFogParams.z * 0.78f + fogShadowParams.x * 0.18f);)BANKNEW"}
}};
inline std::string Source(std::string source)
{
    const size_t start=source.find(marker);
    if(start==std::string::npos || source.find(marker,start+1)!=std::string::npos)return {};
    source.insert(start,std::string(kVoyageCloudBankShape)+kVoyageOctahedralCloudShader+bankSampling);
    for(const auto& edit:edits) {
        const size_t at=source.find(edit.before);
        if(at==std::string::npos || source.find(edit.before,at+1)!=std::string::npos)return {};
        source.replace(at,std::strlen(edit.before),edit.after);
    }
    if(!VoyageRainShaftBudget::Apply(source))return {};
    return source;
}
}

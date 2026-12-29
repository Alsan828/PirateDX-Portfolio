#pragma once
#include <string>

// Shared with the offline shader compiler. Only the normal R8 voyage opts in.
namespace VoyageCloudSamplingRecipe {
struct Edit { const char* before; const char* after; };
inline constexpr Edit edits[] = {
    // Keep the shared swell function numerically identical to the one
    // used by the CPU query generator in pirate_ui_render.h.
    {R"NOISEOLD(float3 MetricSeaRadiance(float3 ray,float range,float surfaceCosine,float lowReceiver,out float3 air))NOISEOLD",
     R"NOISENEW(float4 MetricStormPacket(float along, float across, float travel, float seed)
{
    // Two crossing seas exchange weight over much longer group scales.
    // The attached, steeper components travel with independent deep-water
    // frequencies sqrt(length(k)) in carrier units. Their phase is continuous
    // through the zero of either group. Keep the same formula for buoyancy.
    float group = 0.18f*along + 0.43f*across - 0.27f*travel + 0.41f*seed;
    float beat = 0.617f*along - 0.584f*across - 0.318f*travel + 2.17f + 0.779f*seed;
    float spur = 2.39f*along + 1.43f*across - 1.66887361f*travel + 1.29f + 0.33f*seed;
    float shear = 2.887f*along - 2.703f*across - 1.98868490f*travel - 1.01f + 0.55f*seed;
    float c = sin(spur), d = sin(shear);
    float train = sin(group), crossSet = sin(beat);
    float carrier = along - travel + 0.65f + seed + 0.875f*train + 0.238f*crossSet
                  + 0.102f*c + 0.048f*d;
    float primary = carrier - 0.187f*sin(carrier);
    float crossing = 1.25f*along - 0.9375f*across - 1.25f*travel + 2.37f - 0.73f*seed
                   + 0.144f*d - 0.201f*crossSet + 0.076f*train;
    float a = sin(primary), b = sin(crossing);
    float exchange = 0.106f*cos(beat) + 0.061f*train;
    // Short cross seas are most exposed on the shoulders. This term
    // vanishes at the dominant peak. With |exchange| <= .167 the upper
    // bound grows monotonically with |a|, reaching 1 at |a|=|b|=1.
    float shoulder = 1.0f-a*a;
    float crossChop = 0.102f*c + 0.068f*d;
    float height = (0.593f+exchange)*a + (0.237f-exchange)*b + 0.054f*a*b
                 + 0.065f*(2.0f*a*a-1.0f) + 0.020f*(2.0f*b*b-1.0f)
                 + 0.031f*c + shoulder*crossChop;
    float da = (0.593f+exchange+0.054f*b+0.26f*a-2.0f*a*crossChop)
             * cos(primary)*(1.0f-0.187f*cos(carrier));
    float db = (0.237f-exchange+0.054f*a+0.080f*b)*cos(crossing);
    float bend = (0.875f*da + 0.076f*db + 0.061f*(a-b))*cos(group);
    float crossingSlope = (0.238f*da-0.201f*db)*cos(beat)-0.106f*(a-b)*crossSet;
    float branch = (0.102f*da+0.031f+0.102f*shoulder)*cos(spur);
    float drift = (0.048f*da+0.144f*db+0.068f*shoulder)*cos(shear);
    float alongSlope = da + 1.25f*db + 0.18f*bend + 0.617f*crossingSlope + 2.39f*branch + 2.887f*drift;
    float acrossSlope = -0.9375f*db + 0.43f*bend - 0.584f*crossingSlope + 1.43f*branch - 2.703f*drift;
    float breaking = smoothstep(0.43f,0.91f,a+0.12f*c)*smoothstep(0.19f,0.85f,b+0.29f*d+0.09f*c);
    return float4(height,alongSlope,acrossSlope,breaking);
}

float MetricSwellGroup(float2 wavePoint,float time)
{
    // Reproduce the standard wave groups in the carrier's frame. The
    // ocean uses clockwise transverse coordinates here and reverses
    // that convention in the actual packet and its spatial derivatives.
    float along=wavePoint.x,across=-wavePoint.y;
    float wind=saturate(weatherWindParams.z);
    float storm=saturate(voyageSwell.z*.324f);
    float rain=saturate(atmosphereSkyParams3.y);
    float directionality=saturate(.24f+.56f*wind+.24f*storm-.06f*rain);
    float groupWarp =
        sin(across * 0.0085f + time * 0.012f) * 1.35f +
        sin(across * 0.0190f - along * 0.0035f - time * 0.019f + 2.10f) * 0.62f;
    float groupPrimary = sin(along * 0.0105f - time * 0.042f + groupWarp);
    float groupSecondary = sin(along * 0.0062f + across * 0.0125f - time * 0.020f + 1.70f - groupWarp * 0.46f);
    float groupCross = sin(across * 0.0160f + along * 0.0038f + time * 0.014f + 4.20f);
    float broadPrimaryWeight = lerp(0.40f, 0.60f, directionality);
    float broadSecondaryWeight = lerp(0.34f, 0.29f, directionality);
    float broadCrossWeight = 1.0f - broadPrimaryWeight - broadSecondaryWeight;
    float groupRaw =
        groupPrimary * broadPrimaryWeight +
        groupSecondary * broadSecondaryWeight +
        groupCross * broadCrossWeight;
    float broadGroup = smoothstep(0.f,1.f,(groupRaw + 0.62f) / 1.24f);

    // A smaller wave-set layer breaks up the broad envelope locally so the
    // transition between energetic and calm water remains organic.
    float localPrimary = sin(along * 0.036f - time * 0.148f);
    float localCross = sin(along * 0.015f + across * 0.024f - time * 0.048f + 1.30f);
    float localBroken = sin(across * 0.057f + along * 0.010f + time * 0.034f + 2.70f);
    float localPrimaryWeight = lerp(0.42f, 0.58f, directionality);
    float localCrossWeight = lerp(0.34f, 0.30f, directionality);
    float localBrokenWeight = 1.0f - localPrimaryWeight - localCrossWeight;
    float localRaw =
        localPrimary * localPrimaryWeight +
        localCross * localCrossWeight +
        localBroken * localBrokenWeight;
    float localSet = smoothstep(0.f,1.f,(localRaw + 0.54f) / 1.18f);

    float combined = saturate(broadGroup * 0.74f + localSet * 0.26f);
    float contrast = 0.82f + wind * 0.12f + storm * 0.18f;
    combined=saturate(.5f+(combined-.5f)*contrast);
    float seaScale=.72f+.18f*wind+.10f*storm;
    return .82f+.30f*saturate(combined*seaScale);
}

float3 MetricSeaRadiance(float3 ray,float range,float surfaceCosine,float lowReceiver,out float3 air,out float3 sunPath))NOISENEW"},
    {R"NOISEOLD(    float lowReceiver=0.f,skyFootprint=0.f;)NOISEOLD", R"NOISENEW(    float lowReceiver=0.f,skyFootprint=0.f;
    float rainHorizon=0.f,nightHorizon=0.f;
    float3 aerialBeamRGB=0.f;
    float solarNight=1.f-smoothstep(-.105f,.047f,fogSunDirection.y);
    float upperHorizon=0.f;
    float longSlope=0.f,longBreak=0.f;)NOISENEW"},
    {R"NOISEOLD(        float3 remote=MetricSeaRadiance(skyRay,seaRange,seaCosine,skyFootprint,directionalHorizon);)NOISEOLD", R"NOISENEW(        // Deck-level rain. Reconstruct the angular extent of the waves
        // between the end of the water mesh and the geometric tangent.
        float damp=smoothstep(.13f,.76f,max(atmosphereSkyParams3.x,atmosphereSkyParams3.y));
        float deck=smoothstep(1.4f,5.5f,observerMetres)*(1.f-smoothstep(46.f,149.f,observerMetres));
        float sunlit=smoothstep(-.044f,.16f,fogSunDirection.y);
        float wetSight=damp*deck*sunlit*(1.f-smoothstep(.055f,.20f,seaCosine));
        rainHorizon=wetSight*(skyPixel>.5f ? 1.f : seaBlend);
        // A dark, clear sky is also attenuated by the horizon air
        // column. Wet/dry daytime paths both fade as the sun sets.
        // Restrict this to the analytic sea, never land or a near crest.
        float nightDeck=smoothstep(1.4f,5.5f,observerMetres)*
            (1.f-smoothstep(72.f,240.f,observerMetres));
        nightHorizon=nightDeck*solarNight*(skyPixel>.5f ? 1.f : seaBlend)*
            (1.f-smoothstep(.046f,.095f,seaCosine));
        // Aerial observers can see tens of kilometres of marine air
        // between the last distinct waves and the spherical tangent.
        // Include the same atmospheric path when leaving the deck.
        upperHorizon=smoothstep(65.f,182.f,observerMetres)*
            (1.f-smoothstep(.035f,.099f,seaCosine))*(skyPixel>.5f ? 1.f : seaBlend);
        float3 remote=MetricSeaRadiance(skyRay,seaRange,seaCosine,max(skyFootprint,max(wetSight,nightHorizon)),directionalHorizon,aerialBeamRGB);
        float clearSight=skyFootprint*deck*max(sunlit,.72f*solarNight);
        [branch] if(wetSight+clearSight>.0001f) {
            // The radial differential diverges as the ray approaches
            // tangency. Integrate each band over its projected footprint.
            // Use the direction of the actual swell, not live wind.
            // Turning a texture anchored at (0,0) with the wind would
            // make its velocity grow with distance from the origin.
            float2 axis=dot(cloudInterleaveParams.zw,cloudInterleaveParams.zw)>.99f ? cloudInterleaveParams.zw : float2(.6593847f,.7518057f);
            float2 side=float2(-axis.y,axis.x);
            float2 world=cameraPositionTime.xz+skyRay.xz*seaRange;
            float2 st=float2(dot(world,axis),dot(world,side));
            float2 walk=float2(dot(skyRay.xz,axis),dot(skyRay.xz,side));
            uint screenX,screenY;depthTexture.GetDimensions(screenX,screenY);
            float pixel=1.36f*seaRange/float(screenY);
            float stretch=pixel/max(.0001f,seaCosine);
            float response=0.f;
            float drift=cameraPositionTime.w;
            [unroll] for(int octave=0;octave<4;++octave) {
                float size=octave==0 ? 28.f : (octave==1 ? 11.7f : (octave==2 ? 4.15f : 71.f));
                float2 front=octave==0 ? float2(.912f,-.410f) :
                    (octave==1 ? float2(.987f,.161f) :
                    (octave==2 ? float2(.744f,.668f) : float2(.992f,-.126f)));
                float2 across=float2(-front.y,front.x);
                float2 coord=float2(dot(st,front),dot(st,across));
                coord.x-=drift*sqrt(4.53319119f*size*.64f);
                float aspect=octave==2 ? .48f:.37f;
                float along=dot(walk,front);
                float scale=max(pixel,stretch*length(float2(along,aspect*dot(walk,across))))/size;
                float lod=log2(max(1.f,1.22f*scale));
                float2 noise=cloudPlaneNoise.SampleLevel(cloudNoiseSampler,
                    coord*float2(1.f,aspect)/(size*256.f),lod).zw-float2(.5002f,.5125f);
                float signedFace=noise.x*along+noise.y*aspect*dot(walk,across);
                float projection=1.f-smoothstep(.60f,2.35f,scale);
                float band=octave==3 ? .27f : (.72f-.084f*float(octave));
                response+=projection*(.62f*noise.y+.92f*signedFace)*band;
            }
            float swellEnergy=.28f+.72f*smoothstep(.17f,.96f,weatherWindParams.z);
            response*=swellEnergy;
            longSlope=clearSight*clamp(response,-.47f,.47f);
            longBreak=clearSight*smoothstep(.19f,.58f,response)*swellEnergy;
            // A dark lee face and a narrow bright cap fade together
            // under the rain. Use the local sky for their illuminant.
            float3 light=max(directionalHorizon,0.f);
            float cap=smoothstep(.22f,.54f,response);
            float3 foam=max(.94f*light,remote);
            float3 residual=clamp(response,-.47f,.47f)*(.55f*remote+.25f*light);
            residual+=.38f*cap*foam;
            float metres=seaRange/CloudPhysicalUnitsPerMetre();
            float scattered=1.f-exp(-max(0.f,metres-180.f)/1560.f);
            remote=lerp(remote,lerp(max(0.f,remote+residual),light,scattered),wetSight);
        })NOISENEW"},
    {R"NOISEOLD(        // A fractionally covered sky ray is a mixture, not a nearby wall.
        // Shrinking its sea coverage must continuously restore sky reach.
        if(skyPixel>.5f && lowReceiver>0.f){
            solidDistance/=max(1.f-lowReceiver*(1.f-seaBlend),.00001f);
            opticalSeaDistance=solidDistance;
        })NOISEOLD", R"NOISENEW(        // Keep the physical sea hit. The uncovered part of this ray
        // traverses a different atmospheric column below.)NOISENEW"},
    {R"NOISEOLD(    float hardwareDepth = depthTexture.Sample(depthSampler, uv).r;
    float weatherActive = saturate(volumeFogParams.x) * saturate(volumeFogParams.z);)NOISEOLD", R"NOISENEW(    // A negative endpoint asks for the atmosphere at the geometric
    // tangent, independent of the depth of the decorative ocean mesh.
    // This helper runs on divergent sky and water rays. The depth
    // attachment has one level. Never derive its LOD across that edge.
    float hardwareDepth = opticalSeaDistance<0.f?1.f:depthTexture.SampleLevel(depthSampler, uv,0.f).r;
    float weatherActive = saturate(volumeFogParams.x) * saturate(volumeFogParams.z);)NOISENEW"},
    {R"NOISEOLD(    // TownTest measurement only. Keep clouds, distant veil and grading intact.)NOISEOLD", R"NOISENEW(    float3 skyColumn=0.f;
    float toTangent=0.f;
    [branch] if((skyFootprint+rainHorizon+nightHorizon+upperHorizon)>0.f && seaBlend>0.f && seaRange>120.f) {
        float h=max(0.f,cameraPositionTime.y);
        float planet=CloudPlanetRadius();
        float dip=sqrt(h*(2.f*planet+h))/(h+planet);
        float separation=max(0.f,-skyRay.y-dip);
        float day=smoothstep(-.105f,.047f,fogSunDirection.y);
        float twilight=1.f-smoothstep(.06f,.26f,fogSunDirection.y);
        float haze=lerp(.0078f,.0175f,twilight);
        // Radiance through the last few arcminutes approaches that of
        // the air at the tangent. Keep real nearby water and land out.
        // At grazing angles a long path in the rain passes behind
        // the last resolved crests. Tie the width of this transition
        // to sight distance through the shower. Keep both rays in the
        // same column and preserve the foreground range test below.
        float rainSpan=clamp((h/CloudPhysicalUnitsPerMetre())/428.f,.018f,.034f);
        float wetArc=rainHorizon*(1.f-smoothstep(.00016f,rainSpan,separation));
        // In weak light the grazing reflection sees the same low
        // sky as the tangent, with horizon contrast attenuated over
        // the last hundreds of metres. Follow its angular footprint.
        float moonArc=nightHorizon*(1.f-smoothstep(.005f,.052f,separation));
        float clearArc=skyFootprint*day*(1.f-smoothstep(.00018f,haze,separation));
        // The last water ray in a distant pixel occupies only part
        // of its projected footprint. Blend along the angular distance,
        // narrowing the interval as the camera rises out of the haze.
        float span=lerp(.028f,.009f,smoothstep(230.f,1460.f,h));
        float highArc=upperHorizon*(1.f-smoothstep(.00022f,span,separation));
        toTangent=saturate(wetArc+max(clearArc+moonArc,highArc))
            *smoothstep(157.f,438.f,seaRange/CloudPhysicalUnitsPerMetre())
            *(1.f-smoothstep(.033f,.33f,cloudGuide.x));
    }
    // TownTest measurement only. Keep clouds, distant veil and grading intact.)NOISENEW"},
    {R"NOISEOLD(        [branch] if(!TryVoyageWeather(input.position.xy,skyRay,hardwareDepth,solidDistance,opticalSeaDistance,cloudGuide,color)) {
            color=ApplyRegionalRainShafts(color,skyRay,solidDistance,cloudGuide);
            float transmission;
            color=VoyageFogWithTransmission(color,input.uv,cloudGuide,opticalSeaDistance,transmission);
        })NOISEOLD", R"NOISENEW(        bool splitPath=toTangent>.0001f;
        bool reconstructed=false;
        if(!splitPath)reconstructed=TryVoyageWeather(input.position.xy,skyRay,hardwareDepth,solidDistance,opticalSeaDistance,cloudGuide,color);
        [branch] if(!reconstructed) {
            // Reproject the astronomical horizon using this pixel's
            // azimuth. Neither colour nor depth is borrowed from a neighbour.
            float radius=CloudPlanetRadius();
            float eye=max(cameraPositionTime.y,0.f);
            float dip=sqrt(eye*(2.f*radius+eye))/(radius+eye);
            float shore=max(upperHorizon,solarNight);
            float rise=.00037f-shore*dip;
            float3 reference=float3(skyRay.x,rise*lerp(1.f,length(skyRay.xz),shore),skyRay.z);
            float z=max(.012f,dot(reference,curvatureForwardCoverage.xyz));
            float2 at=.5f+.5f*float2(dot(reference,curvatureRightProjectionX.xyz)*curvatureRightProjectionX.w,
                                     -dot(reference,curvatureUpProjectionY.xyz)*curvatureUpProjectionY.w)/z;
            [loop] for(uint path=0;path<(splitPath?2u:1u);++path){
                float3 medium=color;
                float2 uv=input.uv;
                float2 guide=cloudGuide;
                float3 ray=skyRay;
                float lengthOfRay=solidDistance;
                float hit=opticalSeaDistance;
                if(path>0u) {
                    uv=at;
                    ray=normalize(reference);
                    guide=0.f;
                    hit=-1.f;
                    lengthOfRay=1.e20f;
                    medium=ApplyDistantWeatherVeil(max(directionalHorizon,0.f),uv,1.f);
                }
                medium=ApplyRegionalRainShafts(medium,ray,lengthOfRay,guide);
                float transmission;
                medium=VoyageFogWithTransmission(medium,uv,guide,hit,transmission);
                if(path==0u)color=medium;
                else skyColumn=medium;
            }
        })NOISENEW"},
    {R"NOISEOLD(        float clearDay = day*(1.f-fog)*(1.f-rain)*(1.f-dusk);)NOISEOLD",
     R"NOISENEW(        float clearDay = day*(1.f-fog)*(1.f-rain)*(1.f-dusk);
        // In a downpour the scene-wide half-white contrast pivot added an
        // extra pale veil even across a one-metre path. Local spray and the
        // rain column have already scattered light along the ray. Let the
        // path to the actual surface control the remaining overcast grade.
        float closeDay=day*smoothstep(.23f,.76f,rain)*(1.f-night)*(1.f-dusk);
        closeDay*=1.f-smoothstep(36.f,174.f,max(cameraPositionTime.y,0.f));
        float foreground=closeDay*(1.f-smoothstep(7.f,126.f,solidDistance));
        foreground*=saturate((1.f-sceneContrast)*21.f)*(1.f-saturate(atmosphereSkyParams2.w));
        contrastPivot=lerp(contrastPivot,.214f,foreground);
        sceneContrast=lerp(sceneContrast,1.f,foreground*.56f);)NOISENEW"},
    {R"NOISEOLD(float LocalFogCellDensity(float3 p, float active))NOISEOLD",
     R"NOISENEW(// Vertical water path and incident diffuse light below a travelling
// rain band. Sample by the horizontal origin of the falling column,
// including its wind shear. No dependence on projection, frame or UV.
float2 MaritimeRainColumn(float3 p,float2 downwind)
{
    // Source, fall and evaporation share the travel of the low cloud
    // field. Resolve a broad shield and isolated, slanting showers.
    // Follow the falling air mass without rotating the world with wind.
    float speed=saturate(weatherWindParams.z);
    float h=clamp(p.y,-11.f,320.f);
    float2 origin=p.xz-lowCloudWindParams.xy*56.f;
    float2 across=float2(-downwind.y,downwind.x);
    // Drops travel furthest downwind at the bottom of the layer.
    // A changing tilt through the lowest deck keeps the foot diffuse.
    float2 feed=origin+downwind*(h*(.138f+.54f*speed)-.00059f*h*h);
    float2 map=feed/max(1.f,cloudUnifiedGeometry.y);
    float2 cellUv=float2(.64f*map.x+.12f*map.y+.17f,.72f*map.y-.19f*map.x+.42f);
    float4 rolls=cloudHeightNoise.SampleLevel(cloudNoiseSampler,cellUv,.55f);
    float mass=smoothstep(.29f,.76f,.67f*rolls.z+.33f*rolls.w);
    float roof=saturate(.5f+.91f*(.5f-rolls.x)+.63f*(rolls.y-.5f)+.16f*(mass-.5f));
    // Resolve eddies across the shaft. The incoming air folds it at
    // the cloud base and opens dry gaps as the drops approach the sea.
    float2 chart=float2(.908f*feed.x+.418f*feed.y,.908f*feed.y-.418f*feed.x);
    float4 w=cloudBaseNoise.SampleLevel(cloudNoiseSampler,
        float3(chart.x/687.f+.364f,h/391.f+.259f,chart.y/748.f-.156f),.32f);
    float2 gust=float2(w.y-.4673f,w.z-.4768f);
    // Outflow below a rain cell is stronger at its wet edge. Bend
    // neighbouring shafts together, preserving their common fall line
    // aloft. The shear weakens again in the mixed layer at sea level.
    float edgeJet=saturate(.23f+.53f*mass+.44f*roof-.28f*(rolls.w-.5f));
    float sweep=clamp(.59f*(rolls.y-.5f)+1.07f*(rolls.w-.5f)+
                      .69f*(w.w-.4794f)+.35f*gust.y,-.65f,.65f);
    float bend=h*(1.f-.81f*smoothstep(74.f,314.f,h));
    feed+=bend*((.41f*sweep+.19f*gust.x)*across+(.31f*(edgeJet-.67f)+.23f*gust.y)*downwind);
    float fall=smoothstep(-8.f,136.f,h);
    float twist=dot(gust,float2(.78f,-.52f))+.86f*(w.w-.4794f);
    float2 band=feed+(21.f+.16f*h)*twist*downwind+
        across*((17.f+.127f*h)*(w.z-w.y)+8.4f*(roof-.5f));
    float2 local=float2(band.x*.537f-band.y*.844f,band.y*.537f+band.x*.844f);
    float4 mixed=cloudBaseNoise.SampleLevel(cloudNoiseSampler,
        float3(local.x/311.f-.23f,h/553.f+.473f,local.y/426.f+.042f),.57f);
    // Variable capture area across a rain cell. The footprint of a
    // feeder descends with the shear above. Local mixing breaks it
    // apart at the base where it entrains unsaturated marine air.
    float2 drift=(mixed.zy-.47f)*(14.6f-7.9f*fall);
    float2 strand=float2(band.x*.822f+.57f*band.y,.822f*band.y-.57f*band.x);
    float2 streamer=cloudPlaneNoise.SampleLevel(cloudNoiseSampler,
        (strand+drift+float2(twist*9.f-.028f*h,gust.y*11.f+.051f*h))/float2(418.f,595.f),1.49f).zw
        -float2(.5002f,.5125f);
    float front=.84f*(w.x-.734f)+.29f*gust.x+.35f*(roof-.5f)+.24f*(mass-.5f);
    float broken=.42f*(mixed.x-.734f)+.26f*(mixed.y-.467f)+.17f*(mixed.w-.48f);
    float foot=dot(streamer,float2(.37f,-.31f));
    float rainCore=front+broken*.69f;
    // Split fine streaks from the broad column. They only contribute
    // where the air is saturated. Keep the sunlit gaps transparent.
    float2 shear=band+float2(.4f,-.7f)*(8.f*twist+7.6f*sweep)+4.73f*(mixed.wx-.55f);
    float2 curtains=float2(.916f*shear.x-.401f*shear.y,.401f*shear.x+.916f*shear.y);
    float2 grain=cloudPlaneNoise.SampleLevel(cloudNoiseSampler,
        (curtains+drift*.57f+float2(.018f,-.033f)*h)/float2(203.f,127.f),.86f).zw
        -float2(.5002f,.5125f);
    float thin=dot(grain,float2(.43f,-.34f));
    float run=smoothstep(-.089f,.147f,rainCore+.31f*foot);
    float fringe=thin*(.31f+.64f*run)*(.56f+.44f*edgeJet);
    rainCore+=.72f*fringe+.17f*(edgeJet-.57f);
    float shaft=smoothstep(-.247f,.282f,rainCore+foot*.81f);
    float opening=smoothstep(.065f,.32f,-rainCore-.36f*foot);
    float veil=.74f*shaft+.26f*saturate(.5f+2.25f*broken+2.2f*foot);
    float density=(.42f+1.33f*veil)*(1.f-.36f*opening*(1.f-.38f*fall));
    // Less light through the saturated core. Leaves a sunward
    // shoulder and visible sea through the evaporating gaps.
    float irradiance=1.185f-.404f*veil-.225f*front-.16f*broken-.24f*foot
        +.096f*opening-.087f*fall*(.68f+.32f*mass)-.36f*fringe;
    return float2(density,clamp(irradiance,.638f,1.32f));
}

float LocalFogCellDensity(float3 p, float active))NOISENEW"},
    {R"NOISEOLD(    float2 extinction=density*float2(4.8f,.17f);)NOISEOLD",
     R"NOISENEW(    float2 extinction=density*float2(4.8f,.17f);
    // Breaking water now contributes its own measured 3D optical depth.
    // Separate that short-path medium from the weather bank above it.
    // Keep authored night, dry air and the local light medium independent.
    float nearAir=smoothstep(.04f,.51f,atmosphereSkyParams3.y)*
        (1.f-smoothstep(48.f,175.f,max(cameraPositionTime.y,0.f)))*
        smoothstep(-.045f,.127f,fogSunDirection.y);
    float2 lowerRain=1.f,upperRain=1.f;
    // A high camera can see the entire rain column below. Distance
    // through it, rather than the height of the eye alone, determines
    // the weight of the rain field. Keep the near-ship relief separate.
    float lifted=smoothstep(48.f,175.f,max(cameraPositionTime.y,0.f));
    float underBase=1.f-smoothstep(202.f,341.f,min(origin.y,origin.y+ray.y*distance));
    float elevated=lifted*underBase*smoothstep(.04f,.51f,atmosphereSkyParams3.y);
    float lightLevel=.38f+.62f*smoothstep(-.045f,.127f,fogSunDirection.y);
    float rainView=(nearAir+.94f*elevated*lightLevel)*(1.f-smoothstep(.28f,.63f,ray.y));
    [branch] if(rainView>.001f && distance>24.f) {
        float2 transport=normalize(weatherWindParams.xy+float2(.0001f,0.f));
        // Look into the lower part of the column when descending. Clip
        // both quadrature points to the segment in front of the receiver.
        float down=lifted*smoothstep(.02f,.38f,-ray.y);
        float travel=min(782.f,distance);
        float a=lerp(min(84.f,.72f*distance),.31f*travel,down);
        float b=lerp(min(236.f,.86f*distance),.792f*travel,down);
        float2 lo=MaritimeRainColumn(origin+ray*a,transport);
        float2 hi=MaritimeRainColumn(origin+ray*b,transport);
        lowerRain=lerp(1.f,lo,rainView*.62f);
        upperRain=lerp(1.f,.46f*lo+.54f*hi,rainView*.91f);
    })NOISENEW"},
    {R"NOISEOLD(        float2 tau=ds*extinction*column*float2(cover,1.f)*nearFade;)NOISEOLD",
     R"NOISENEW(        float2 tau=ds*extinction*column*float2(cover,1.f)*nearFade;
        tau*=1.f-.80f*nearAir*(1.f-smoothstep(48.f,189.f,sampleT));
        float2 throughRain=lerp(lowerRain,upperRain,smoothstep(86.f,261.f,sampleT));
        throughRain=lerp(1.f,throughRain,smoothstep(24.f,102.f,sampleT));
        tau*=throughRain.x;)NOISENEW"},
    {R"NOISEOLD(float3 lit=(bankSource*tau.x+upperSource*tau.y+localSource*smokeTau)/opticalDepth;)NOISEOLD",
     R"NOISENEW(// Transport scattered daylight and the surface beam independently.
        float dayScatter=lerp(1.f,throughRain.y,.81f);
        float3 lit=((bankSource*tau.x+upperSource*tau.y)*dayScatter+localSource*smokeTau)/opticalDepth;)NOISENEW"},
    {R"NOISEOLD(    float extinctionBase = fogPhysicalParams.x * (58.0f + active * 42.0f);)NOISEOLD",
     R"NOISENEW(    float extinctionBase = fogPhysicalParams.x * (58.0f + active * 42.0f);
    // The weather ray is evaluated both natively at boundaries and for the
    // lower-frequency transfer buffer. Apply the same coefficient inside
    // both integrals, before any dynamic emitter or Beer attenuation.
    float marineDeck=(1.f-smoothstep(46.f,183.f,max(cameraPositionTime.y,0.f)))*
        smoothstep(-.045f,.127f,fogSunDirection.y);
    float seaRain=smoothstep(.04f,.51f,rainAmount);
    float foregroundLoss=marineDeck*lerp(.34f,.87f,seaRain)*
        (1.f-smoothstep(.12f,.59f,atmosphereSkyParams3.x)*(1.f-seaRain));
    float lifted=smoothstep(46.f,183.f,max(cameraPositionTime.y,0.f));
    float underBase=1.f-smoothstep(202.f,341.f,min(origin.y,origin.y+rayDir.y*sceneDepth));
    float elevated=lifted*underBase*(.38f+.62f*smoothstep(-.045f,.127f,fogSunDirection.y));
    float curtain=(marineDeck+.94f*elevated)*seaRain*(1.f-smoothstep(.21f,.57f,rayDir.y));
    float2 closeRain=1.f,farRain=1.f;
    [branch] if(curtain>.001f && sceneDepth>22.f) {
        float2 wind=normalize(weatherWindParams.xy+.0001f);
        // Integrate a finite segment of the rain shaft. A solid in
        // front of the next sample can never receive its dark pocket.
        float down=lifted*smoothstep(.02f,.38f,-rayDir.y);
        float4 deck=min(float4(65.f,143.f,253.f,376.f),sceneDepth*float4(.58f,.71f,.81f,.91f));
        float4 flight=min(782.f,sceneDepth)*float4(.18f,.39f,.669f,.876f);
        float4 reach=lerp(deck,flight,down);
        float2 nearby=MaritimeRainColumn(origin+rayDir*reach.x,wind);
        float2 bridge=MaritimeRainColumn(origin+rayDir*reach.y,wind);
        float2 distant=MaritimeRainColumn(origin+rayDir*reach.z,wind);
        float2 outer=MaritimeRainColumn(origin+rayDir*reach.w,wind);
        closeRain=.56f*nearby+.44f*bridge;
        // Integrate a farther rain cell at shallow angles. Two
        // altitudes share its weather but see different depths in it.
        float beyond=lerp(min(643.f,.964f*sceneDepth),.948f*min(854.f,sceneDepth),down);
        float2 flank=MaritimeRainColumn(origin+rayDir*beyond,wind);
        farRain=.17f*bridge+.31f*distant+.27f*outer+.25f*flank;
        closeRain=lerp(1.f,closeRain,curtain);
        farRain=lerp(1.f,farRain,curtain);
    })NOISENEW"},
    {R"NOISEOLD(        // Remove only maritime atmosphere. Gameplay smoke is added afterwards.)NOISEOLD",
     R"NOISENEW(        density*=1.f-foregroundLoss*(1.f-smoothstep(53.f,202.f,t));
        float2 layer=lerp(closeRain,farRain,smoothstep(67.f,230.f,t));
        layer=lerp(1.f,layer,smoothstep(22.f,102.f,t));
        density*=layer.x;
        // Remove only maritime atmosphere. Gameplay smoke is added afterwards.)NOISENEW"},
    {R"NOISEOLD(        float3 litScatter = scatterColor * (0.62f + diffuseShadow * 0.10f);)NOISEOLD",
     R"NOISENEW(        float3 litScatter = scatterColor * (0.62f + diffuseShadow * 0.10f)*layer.y;)NOISENEW"},
    {R"NOISEOLD(        float tailOpticalDepth = tailDensity * extinctionBase * analyticTailLength * 0.42f;)NOISEOLD",
     R"NOISENEW(        float tailOpticalDepth = tailDensity * extinctionBase * analyticTailLength * 0.42f*farRain.x;)NOISENEW"},
    {R"NOISEOLD(        float3 tailScatter = scatterColor * (0.62f + tailDiffuseShadow * 0.10f);)NOISEOLD",
     R"NOISENEW(        float3 tailScatter = scatterColor * (0.62f + tailDiffuseShadow * 0.10f)*farRain.y;)NOISENEW"},
    {R"NOISEOLD(        float marineTransmittance = exp(-marineOpticalDepth);
        float3 marineScatter = scatterColor*.708f;)NOISEOLD",
     R"NOISENEW(        float marineTransmittance = exp(-marineOpticalDepth*farRain.x);
        float3 marineScatter = scatterColor*(.708f*farRain.y);)NOISENEW"},
    {R"NOISEOLD(    int firstCount=firstCounts.x+firstCounts.y+firstCounts.z;)NOISEOLD",
     R"NOISENEW(    // More integration points through the condensation boundary
    // for a low maritime observer. Leave flight, probes and special effects
    // on their calibrated schedules. Never coarsen an existing interval.
    bool fromDeck=!seaProbe && !includeMiddle && cloudBrushDomain.w<.5f &&
        cloudDiagnosticParams.x<.5f && cloudRegimeDebugParams.x<.5f &&
        max(atmosphereCutMeta.x,atmosphereCutMeta.y)<.5f &&
        max(beamCloudEndIntensity.w,beamCloudPreviousEndIntensity.w)<=0.f &&
        quality>=1;
    // In flight a grazing ray can spend a considerable distance
    // inside the bank. A single sample must not span a whole lit lobe.
    // Increase the quadrature before the history resolve, and preserve
    // the original probes, special passes and the dense rain schedule.
    float highView=smoothstep(55.f,190.f,cameraPositionTime.y);
    float wing=fromDeck && cloudDistanceLodControls.z>.5f && cloudHighDistanceControls.w>0.f &&
        cloudVariant.x<-.5f ? highView*(1.f-smoothstep(.09f,.81f,wetPhaseWeight)) : 0.f;
    [branch] if(wing>.001f) {
        float pitch=abs(ray.y);
        float reach=1.f-smoothstep(.19f,.57f,pitch);
        float3 increment=wing*float3(.36f,.62f,.65f+.64f*reach);
        int3 limits=int3(38,46,94);
        firstCounts+=min(limits,int3(floor(float3(firstCounts)*increment+.5f)));
        secondCounts+=min(limits,int3(floor(float3(secondCounts)*increment+.5f)));
    }
    float marineSampling=fromDeck && cameraPositionTime.y<CloudVolumeBounds().x ?
        1.f-smoothstep(55.f,190.f,cameraPositionTime.y) : 0.f;
    if(marineSampling>.001f) {
        float spread=marineSampling*lerp(.90f,.42f,wetPhaseWeight);
        // Slant paths along the base of a cloud cut through separated
        // banks. Increase the far tier as well as the first two.
        float3 scale=spread*float3(.66f,.82f,1.12f);
        firstCounts+=min(int3(42,48,54),int3(floor(float3(firstCounts)*scale+.5f)));
        secondCounts+=min(int3(42,48,54),int3(floor(float3(secondCounts)*scale+.5f)));
    }
    int firstCount=firstCounts.x+firstCounts.y+firstCounts.z;)NOISENEW"},
    {R"NOISEOLD(        float t = starts[tier]+(float(localIndex-previousCount)+sampleJitter)*stepSize;)NOISEOLD",
     R"NOISENEW(        // Preserve the complementary spatial strata for a dry
        // tower. Pulling every ray toward the centre of its step leaves
        // horizontal gaps in the integrated opacity at a grazing angle.
        float damp=lerp(.076f,.61f,smoothstep(.04f,.68f,wetPhaseWeight));
        sampleJitter=lerp(sampleJitter,.5f,marineSampling*damp);
        float t = starts[tier]+(float(localIndex-previousCount)+sampleJitter)*stepSize;)NOISENEW"},
    {R"NOISEOLD(    float contourStart=.08f, contourEnd=.20f;)NOISEOLD",
     R"NOISENEW(    // At flight altitude the sea continuation can have clear-sky depth.
                    // One full-size low-step ray here can replace the entire filtered rim.
                    if(!filteredComplete && completeRay && hardwareDepth==1.f &&
                        cloudVolumeReconstructionParams.x==2.f && temporalParams0.x>.5f &&
                        renderStepControls.y<=1.f && CloudVisibilityBudgetEnabled() &&
                        cameraPositionTime.y<6000.f*CloudPhysicalUnitsPerMetre() && cloudBrushDomain.w<.5f &&
                        max(atmosphereCutMeta.x,atmosphereCutMeta.y)<.5f &&
                        max(beamCloudEndIntensity.w,beamCloudPreviousEndIntensity.w)<=0.f) {
                        float4 opacity=float4(c00.metadata.x,c10.metadata.x,c01.metadata.x,c11.metadata.x);
                        float4 depthMoment=float4(c00.metadata.y,c10.metadata.y,c01.metadata.y,c11.metadata.y);
                        float4 fade=float4(c00.metadata.z,c10.metadata.z,c01.metadata.z,c11.metadata.z);
                        float4 flags=float4(c00.metadata.w,c10.metadata.w,c01.metadata.w,c11.metadata.w);
                        float4 support=step(.012f,opacity);
                        float4 depths=depthMoment/max(opacity,.00001f);
                        float4 nearDepth=lerp(1.e9f,depths,support);
                        float4 farDepth=depths*support;
                        float nearest=min(min(nearDepth.x,nearDepth.y),min(nearDepth.z,nearDepth.w));
                        float farthest=max(max(farDepth.x,farDepth.y),max(farDepth.z,farDepth.w));
                        // Four valid full integrals, including true empty rays. Reject multiple
                        // layers, fractional participation and isolated hits on thin geometry.
                        filteredComplete=all((flags==0.f) | ((flags>=.999f) & (fade>=.999f))) &&
                            dot(support,float4(1,1,1,1))>=2.f && farthest-nearest<max(32.f,.17f*nearest);
                    }
                    float contourStart=.08f, contourEnd=.20f;)NOISENEW"},
    {R"NOISEOLD(        rank^=seed>>30;)NOISEOLD",
     R"NOISENEW(        rank^=seed>>30;
        // Reprojected rays visit all four quarters over four frames.
        // Frozen frames and native-resolution rays retain their spatial pattern.
        if(allowLayoutSkip && !stableSamples && temporalParams0.x>.5f) {
            uint frame=(uint)round(temporalParams0.w*1.61803399f);
            rank^=((frame&1u)<<1) | ((frame>>1)&1u);
        })NOISENEW"},
    {R"NOISEOLD(        float2 cell=floor(pixel/max(cloudVolumeReconstructionParams.x,1.0f));
        wetPhase=float(TowerLayoutHash(cell.x,cell.y)>>8u)*(1.0f/16777216.0f);)NOISEOLD",
     R"NOISENEW(        if(!seaProbe && cloudDiagnosticParams.x<.5f) {
            // Sample neighboring rays a quarter-period apart in each wet stratum.
            // A block shares its rotation, so even a moving thin edge cannot
            // put all four rays on the same side of a density transition.
            uint2 cell=(uint2)floor(pixel/(allowLayoutSkip?max(cloudVolumeReconstructionParams.x,1.f):1.f));
            uint seed=TowerLayoutHash(int(cell.x>>1),int(cell.y>>1));
            uint2 parity=cell&1u;
            uint rank=(seed&1u)!=0u ? (parity.y | (parity.x<<1)) : (parity.x | (parity.y<<1));
            rank^=seed>>30;
            float within=(float((seed>>6)&65535u)+.5f)*(1.f/65536.f);
            wetPhase=(float(rank)+within)*.25f;
        } else {
            float2 cell=floor(pixel/max(cloudVolumeReconstructionParams.x,1.0f));
            wetPhase=float(TowerLayoutHash(cell.x,cell.y)>>8u)*(1.0f/16777216.0f);
        })NOISENEW"},
    {R"NOISEOLD(bool TryCloudVolume(float3 sceneColor, float2 nativePosition, float hardwareDepth, bool completeRay,)NOISEOLD",
     R"NOISENEW(// A partly occupied trace footprint can expose individual march phases against
// the open sky. Optics are premultiplied scatter and transmission, so they can
// be integrated together without including the sky or the sunlight behind it.
float VoyageRimWeight(float4 opacity) {
    float low=min(min(opacity.x,opacity.y),min(opacity.z,opacity.w));
    float high=max(max(opacity.x,opacity.y),max(opacity.z,opacity.w));
    return (1.f-smoothstep(.13f,.36f,low))*smoothstep(.035f,.28f,high-low);
}
bool VoyageResolveLitRim(float2 uv,float2 p,float2 dims,float weight,
    inout float4 optics,inout float2 guide) {
    if(weight<=0.f || any(p<2.f) || any(p>=dims-2.f))return false;
    const float2 taps[4]={float2(.54f,1.28f),float2(-1.28f,.54f),
        float2(-.54f,-1.28f),float2(1.28f,-.54f)};
    float4 integrated=0.f;
    float2 moments=0.f;
    [unroll] for(int i=0;i<4;++i){
        float2 tap=uv+taps[i]/dims;
        if(any(cloudVolumeMetadataTexture.GatherAlpha(sceneSampler,tap)<0.f))return false;
        integrated+=cloudVolumeOpticsTexture.SampleLevel(sceneSampler,tap,0);
        moments+=cloudVolumeMetadataTexture.SampleLevel(sceneSampler,tap,0).xy;
    }
    optics=lerp(optics,integrated*.25f,.78f*weight);
    guide=lerp(guide,moments*.25f,.78f*weight);
    return true;
}
bool TryCloudVolume(float3 sceneColor, float2 nativePosition, float hardwareDepth, bool completeRay,)NOISENEW"},
    {R"NOISEOLD(            [branch] if(all(flags>=0.f) && all((flags==0.f) | (fade>=1.f)) &&
                spread<=.08f+.58f*diffuse) {
                float4 optics=cloudVolumeOpticsTexture.SampleLevel(sceneSampler,uv,0);
                color=sceneColor*optics.a+optics.rgb;
                guide=cloudVolumeMetadataTexture.SampleLevel(sceneSampler,uv,0).xy;
                return true;
            })NOISEOLD",
     R"NOISENEW(            [branch] if(all(flags>=0.f) && all((flags==0.f) | (fade>=1.f))) {
                float rim=cloudAmbientBottom.w<=.08f && atmosphereSkyParams3.y<.10f ? VoyageRimWeight(op) : 0.f;
                bool diffuseEdge=spread<=.08f+.58f*diffuse;
                [branch] if(diffuseEdge || rim>0.f) {
                    float4 optics=cloudVolumeOpticsTexture.SampleLevel(sceneSampler,uv,0);
                    guide=cloudVolumeMetadataTexture.SampleLevel(sceneSampler,uv,0).xy;
                    bool rimResolved=false;
                    [branch] if(rim>0.f) rimResolved=VoyageResolveLitRim(uv,p,dims,rim,optics,guide);
                    if(diffuseEdge || rimResolved) {
                        color=sceneColor*optics.a+optics.rgb;
                        return true;
                    }
                }
            })NOISENEW"},
    {R"NOISEOLD(            // Empty rays carry S=0,T=1; participating tower rays carry the
            // complete integral. Both have the same linear S+T*background form.
            float4 optics=cloudVolumeOpticsTexture.SampleLevel(sceneSampler,uv,0);
            color=sceneColor*optics.a+optics.rgb;
            guide=cloudVolumeMetadataTexture.SampleLevel(sceneSampler,uv,0).xy;)NOISEOLD",
     R"NOISENEW(            float4 optics=cloudVolumeOpticsTexture.SampleLevel(sceneSampler,uv,0);
            guide=cloudVolumeMetadataTexture.SampleLevel(sceneSampler,uv,0).xy;
            // The 1/3 trace undersamples a feathered edge at low sun. Integrate
            // its scattering and transmittance over a small disc in trace pixels.
            // Keep hard geometry, native-depth boundaries and solid cores.
            if(hardwareDepth==1.f && cameraPositionTime.y<CloudVolumeBounds().x &&
                atmosphereSkyParams3.y<.10f && cloudAmbientBottom.w>.08f) {
                float4 op=cloudVolumeMetadataTexture.GatherRed(sceneSampler,uv);
                float highest=max(max(op.x,op.y),max(op.z,op.w));
                float lowest=min(min(op.x,op.y),min(op.z,op.w));
                float edge=smoothstep(.018f,.21f,highest-lowest);
                [branch] if(edge>0.f && all(p>2.f) && all(p<dims-3.f)) {
                    float4 sum=0.f;
                    float2 moment=0.f;
                    float count=0.f;
                    const float2 ring[4]={float2(.55f,1.45f),float2(-1.45f,.55f),
                        float2(-.55f,-1.45f),float2(1.45f,-.55f)};
                    [unroll] for(int t=0;t<4;++t) {
                        float2 sampleUv=uv+ring[t]/dims;
                        if(all(cloudVolumeMetadataTexture.GatherAlpha(sceneSampler,sampleUv)>=0.f)) {
                            sum+=cloudVolumeOpticsTexture.SampleLevel(sceneSampler,sampleUv,0);
                            moment+=cloudVolumeMetadataTexture.SampleLevel(sceneSampler,sampleUv,0).xy;
                            count+=1.f;
                        }
                    }
                    if(count==4.f) {
                        optics=lerp(optics,sum*.25f,edge*.87f);
                        guide=lerp(guide,moment*.25f,edge*.87f);
                    }
                }
            }
            else if(hardwareDepth==1.f && cameraPositionTime.y<CloudVolumeBounds().x &&
                atmosphereSkyParams3.y<.10f && cloudAmbientBottom.w<=.08f) {
                float4 opacity=cloudVolumeMetadataTexture.GatherRed(sceneSampler,uv);
                float rim=VoyageRimWeight(opacity);
                [branch] if(rim>0.f) VoyageResolveLitRim(uv,p,dims,rim,optics,guide);
            }
            color=sceneColor*optics.a+optics.rgb;)NOISENEW"},
    // 1/3 interleaved rebuild. b10 grows to 48 bytes. Other programs keep
    // reading only its first 16. t96/t97 hold the rebuilt scene-pixel optics,
    // t98/t99 the low-resolution temporal result used as the fallback estimate.
    {R"NOISEOLD(    float4 cloudSubpixelJitter; // current.xy, previous.zw; offsets in cloud-target texels
};)NOISEOLD",
     R"NOISENEW(    float4 cloudSubpixelJitter; // current.xy, previous.zw; offsets in cloud-target texels
    float4 cloudInterleaveParams; // xy: interleave and history flags, zw: ocean carrier
    float4 voyageSwell; // wavelength, speed, amplitude, steepness in sea world units
};
Texture2DArray<float4> offshoreWaves : register(t102);
SamplerState offshoreSampler : register(s13);
Texture2D<float4> offshoreClouds : register(t103);
Texture2DArray<float4> offshoreFilm : register(t104);
Texture2D<float4> offshoreCells : register(t105);
cbuffer OffshoreLighting : register(b13) {float4 offshoreDome;};
Texture2D<float4> cloudInterleaveOptics : register(t96);
Texture2D<float4> cloudInterleaveMetadata : register(t97);
Texture2D<float4> cloudResolvedOptics : register(t98);
Texture2D<float4> cloudResolvedMetadata : register(t99);)NOISENEW"},
    {R"NOISEOLD(CloudOpticsOutput PSCloudVolumeTemporal(VSOut input))NOISEOLD",
     R"NOISENEW(// Bilinear history is required; a complete 4x4 footprint upgrades it to
// Catmull-Rom so repeated reprojection while the ship rolls stays sharp.
bool CloudInterleaveHistory(float2 coordinate,int2 size,out float4 optics,out float2 guide)
{
    optics=0.f;guide=0.f;
    int2 base=int2(floor(coordinate));
    float2 f=coordinate-float2(base);
    bool valid=all(base>=0) && all(base+1<size);
    [branch] if(valid) {
        [unroll] for(int y=0;y<2;++y)[unroll] for(int x=0;x<2;++x) {
            int3 at=int3(base+int2(x,y),0);
            float4 m=volumeHistoryMetadata.Load(at);
            valid=valid && m.w>=0.f && m.w<1.5f;
            float w=(x?f.x:1.f-f.x)*(y?f.y:1.f-f.y);
            optics+=volumeHistoryOptics.Load(at)*w;guide+=m.xy*w;
        }
    }
    [branch] if(valid && all(base>=1) && all(base+2<size)) {
        float2 w0=f*(-.5f+f*(1.f-.5f*f)),w1=1.f+f*f*(-2.5f+1.5f*f);
        float2 w2=f*(.5f+f*(2.f-1.5f*f)),w3=f*f*(-.5f+.5f*f);
        float4 wx=float4(w0.x,w1.x,w2.x,w3.x),wy=float4(w0.y,w1.y,w2.y,w3.y);
        float4 sharp=0.f;
        bool complete=true;
        [unroll] for(int j=0;j<4;++j)[unroll] for(int i=0;i<4;++i) {
            int3 at=int3(base+int2(i-1,j-1),0);
            float flag=volumeHistoryMetadata.Load(at).w;
            complete=complete && flag>=0.f && flag<1.5f;
            sharp+=volumeHistoryOptics.Load(at)*(wx[i]*wy[j]);
        }
        if(complete)optics=sharp;
    }
    return valid;
}
// The 1/3 trace integrates one native ray per 3x3 block at a phase that visits
// all nine pixels over nine frames. Store that exact ray at its own scene pixel
// and carry the other eight from reprojected scene-resolution history, bounded
// by this frame's neighbouring rays. An invalid output (w<0) leaves the pixel on
// the original 1/3 reconstruction in the composite.
CloudOpticsOutput PSCloudVolumeInterleave(VSOut input)
{
    CloudOpticsOutput result;
    result.optics=float4(0.f,0.f,0.f,1.f);
    result.metadata=float4(0.f,0.f,0.f,-1.f);
    int2 pixel=int2(input.position.xy);
    uint nativeWidth,nativeHeight;depthTexture.GetDimensions(nativeWidth,nativeHeight);
    uint width,height;cloudVolumeOpticsTexture.GetDimensions(width,height);
    if(cloudInterleaveParams.x<.5f || cloudVolumeReconstructionParams.x!=3.f ||
        any(pixel>=int2(nativeWidth,nativeHeight)) ||
        ((int)(cloudDiagnosticParams.w+.5f)&32768)==0 || temporalParams0.x<.5f ||
        max(atmosphereCutMeta.x,atmosphereCutMeta.y)>.5f ||
        max(beamCloudEndIntensity.w,beamCloudPreviousEndIntensity.w)>0.f)return result;
    int2 dims=int2(width,height);
    int2 block=min(int2(uint2(pixel)/3u),dims-1);
    float4 metadata=cloudVolumeMetadataTexture.Load(int3(block,0));
    if(metadata.w<0.f)return result;
    bool transientFlash=metadata.w>1.5f;
    float4 current=cloudVolumeOpticsTexture.Load(int3(block,0));
    float4 lo=current,hi=current;
    float distance=metadata.x>=.001f ? metadata.y/metadata.x : 0.f;
    float guideScore=metadata.x>=.001f ? 100.f : 0.f;
    [unroll] for(int dy=-1;dy<=1;++dy)[unroll] for(int dx=-1;dx<=1;++dx) {
        int2 at=clamp(block+int2(dx,dy),int2(0,0),dims-1);
        float4 m=cloudVolumeMetadataTexture.Load(int3(at,0));
        if(m.w<0.f)continue;
        transientFlash=transientFlash || m.w>1.5f;
        float4 v=cloudVolumeOpticsTexture.Load(int3(at,0));
        lo=min(lo,v);hi=max(hi,v);
        float score=m.x/(1.f+float(dx*dx+dy*dy));
        if(score>guideScore && m.x>=.001f){guideScore=score;distance=m.y/m.x;}
    }
    // The filtered 1/3 estimate the composite used before this pass.
    float2 p=(float2(pixel)+.5f)/3.f-.5f-CloudCurrentSubpixelJitter();
    float2 uv=(p+.5f)/float2(dims);
    float4 estimate=current;
    [branch] if(all(cloudResolvedMetadata.GatherAlpha(sceneSampler,uv)>=0.f))
        estimate=cloudResolvedOptics.SampleLevel(sceneSampler,uv,0);
    float4 value=estimate;
    [branch] if(!transientFlash && guideScore>0.f && distance>0.f) {
        int2 phase=int2(1,1)+int2(round(CloudCurrentSubpixelJitter()*3.f));
        bool fresh=all(pixel-block*3==phase);
        float4 history=0.f;float2 historyGuide=0.f;
        bool haveHistory=false;
        // Very near volume centroids are unreliable guides while the eye moves.
        bool eyeMoved=any(curvatureEyeEnabled.xz!=curvaturePreviousEyeEnabled.xz);
        [branch] if(cloudInterleaveParams.y>.5f && !(eyeMoved && distance<4.f)) {
            float2 nativeUv=(float2(pixel)+.5f)/float2(nativeWidth,nativeHeight);
            float3 ray=WorldRayFromUv(nativeUv);
            float3 world=CloudCurvaturePhysicalPoint(cameraPositionTime.xyz+ray*distance);
            world=CloudBrushPreviousPoint(world,(lowCloudWindParams.xy-previousCloudAdvectionParams.xy)*56.0f);
            float4 previous=CloudCurvaturePreviousClip(world);
            [branch] if(previous.w>.0001f) {
                float2 previousUv=previous.xy/previous.w*float2(.5f,-.5f)+.5f;
                haveHistory=CloudInterleaveHistory(previousUv*float2(nativeWidth,nativeHeight)-.5f,
                    int2(nativeWidth,nativeHeight),history,historyGuide);
                [branch] if(haveHistory && historyGuide.x>.015f) {
                    float expected=length(CloudCurvaturePreviousRenderPoint(world)-curvaturePreviousEyeEnabled.xyz);
                    float old=historyGuide.y/max(historyGuide.x,.00001f);
                    haveHistory=abs(old-expected)<=max(16.f,expected*.12f);
                }
            }
        }
        float4 bounded=haveHistory ? clamp(history,lo,hi) : estimate;
        // Without history a lone fresh ray would print a 3x3 dot grid over the
        // filtered estimate; it joins only once it has history to blend with.
        value=fresh && haveHistory ? lerp(bounded,current,.45f) : bounded;
    }
    float opacity=saturate(1.f-value.a);
    float own=metadata.x>=.001f ? metadata.y/metadata.x : distance;
    result.optics=value;
    result.metadata=float4(opacity,opacity*own,1.f,transientFlash ? 2.f : 1.f);
    return result;
}
CloudOpticsOutput PSCloudVolumeTemporal(VSOut input))NOISENEW"},
    {R"NOISEOLD(    [branch] if(completeRay && cloudVolumeReconstructionParams.x==3.0f && CloudVisibilityBudgetEnabled() &&)NOISEOLD",
     R"NOISENEW(    // A rebuilt scene pixel replaces the 1/3 bilinear reconstruction below.
    [branch] if(cloudInterleaveParams.x>.5f && completeRay && cloudVolumeReconstructionParams.x==3.0f &&
        CloudVisibilityBudgetEnabled() && max(atmosphereCutMeta.x,atmosphereCutMeta.y)<.5f &&
        max(beamCloudEndIntensity.w,beamCloudPreviousEndIntensity.w)<=0.f && all(sceneColor>=0.f)) {
        uint rebuiltWidth,rebuiltHeight;cloudInterleaveMetadata.GetDimensions(rebuiltWidth,rebuiltHeight);
        int3 at=int3(int2(nativePosition),0);
        [branch] if(all(at.xy<int2(rebuiltWidth,rebuiltHeight))) {
            float4 rebuilt=cloudInterleaveMetadata.Load(at);
            [branch] if(rebuilt.w>=0.f) {
                float4 optics=cloudInterleaveOptics.Load(at);
                color=sceneColor*optics.a+optics.rgb;
                guide=rebuilt.xy;
                return true;
            }
        }
    }
    [branch] if(completeRay && cloudVolumeReconstructionParams.x==3.0f && CloudVisibilityBudgetEnabled() &&)NOISENEW"},
    {R"NOISEOLD(float3 ApplyTowerSurfaceSunReceiver(float3 radiance,float2 uv,float3 viewPosition,float3 p);)NOISEOLD", R"NOISENEW(Texture2D<float> voyageFarSunMap : register(t100);
float2 VoyageFarMapCenter(float3 sun,float base)
{
    float2 centre=cameraPositionTime.xz+sun.xz*(base/max(sun.y,.045f));
    return floor(centre/256.f+.5f)*256.f;
}
// Low-frequency column opacity for the distant ocean. Project to the body
// of the low cloud layer, then follow the same wet-bank layout and advection
// as the visible sky. This path has no density march or shadow atlas edge.
float VoyageFarSeaTransmission(float2 basePoint,float3 sun,float footprint)
{
    float2 bounds=CloudLayerBounds();
    float2 xz=basePoint+sun.xz*(.43f*(bounds.y-bounds.x)/max(sun.y,.09f));
    ResolvedCloudField weather=ResolveAuthoritativeCloudField(xz);
    // On the horizon a clamped climate texel extrudes a single front
    // for kilometres. Relax toward a regional, world-fixed mean before
    // leaving the atlas. The measured maps and the cloud volume stay intact.
    float extent=max(weatherFieldWorldParams.x,1.f);
    float offshore=smoothstep(.71f,1.17f,length(xz)/extent);
    [branch] if(offshore>0.f && !MarineWeatherIsUniform()) {
        float2 a=float2(.42f,.18f)*extent,b=float2(-a.y,a.x);
        float4 mean=.25f*(weatherFieldTexture.SampleLevel(weatherFieldSampler,.5f+a*weatherFieldWorldParams.z,0)+
            weatherFieldTexture.SampleLevel(weatherFieldSampler,.5f-a*weatherFieldWorldParams.z,0)+
            weatherFieldTexture.SampleLevel(weatherFieldSampler,.5f+b*weatherFieldWorldParams.z,0)+
            weatherFieldTexture.SampleLevel(weatherFieldSampler,.5f-b*weatherFieldWorldParams.z,0));
        float mass=saturate(mean.r*(weatherResolveParams0.x+mean.g*weatherResolveParams0.y));
        weather.coverage=lerp(weather.coverage,mean.r,offshore);
        weather.moisture=lerp(weather.moisture,mean.g,offshore);
        weather.convection=lerp(weather.convection,mean.b,offshore);
        weather.instability=lerp(weather.instability,mean.a,offshore);
        weather.cloudMass=lerp(weather.cloudMass,mass,offshore);
    }
    float scale=max(cloudUnifiedGeometry.y,1.f);
    float2 uv=(xz-lowCloudWindParams.xy*56.f)/scale;
    float2 wind=LowCloudWindDirection();
    float4 coords=BankMapCoordinates(uv.x,uv.y,wind.x,wind.y);
    float lod=clamp(log2(max(1.f,footprint*192.f/scale)),1.f,7.f);
    float4 region=cloudHeightNoise.SampleLevel(cloudNoiseSampler,coords.xy,max(1.f,lod-1.f));
    float4 rolls=cloudHeightNoise.SampleLevel(cloudNoiseSampler,coords.zw,lod);
    float wet=smoothstep(cloudUnifiedHumidity.x,cloudUnifiedHumidity.y,weather.moisture);
    float convection=BankConvection(weather.convection,weather.instability);
    float heavy=BankHeavyPatch(wet,convection,region,rolls);
    float4 bank=BankEnvelope(weather.coverage,wet,convection,region,rolls,heavy);
    float sheet=bank.z*bank.y*BankTransition(wet,convection);
    // Beyond the two measured maps use area coverage of the tower layer.
    // A single isolated tower lookup imprints its staggered cell margins
    // on the grazing sea. Keep the same advection and band-limited weather.
    float spread=clamp(.28f+.39f*(region.x-.5f)+.25f*(rolls.y-.5f),.07f,.58f);
    float integrated=weather.coverage*lerp(spread,.28f,smoothstep(.05f,.22f,footprint/scale));
    float column=max(integrated,sheet)*weather.cloudMass*max(0.f,volumetricCloudParams0.z);
    return exp(-3.4f*column*max(cloudMaterialLighting.x,0.f)/max(.44f,sun.y));
}
float3 ApplyTowerSurfaceSunReceiver(float3 radiance,float2 uv,float3 viewPosition,float3 p,float seaBlend);)NOISENEW"},
    {R"NOISEOLD(return ApplyTowerSurfaceSunReceiver(radiance,uv,viewPosition,p);
}
float3 ApplyMetricTowerSurfaceSun)NOISEOLD", R"NOISENEW(return ApplyTowerSurfaceSunReceiver(radiance,uv,viewPosition,p,0.f);
}
float3 ApplyMetricTowerSurfaceSun)NOISENEW"},
    {R"NOISEOLD(return ApplyTowerSurfaceSunReceiver(radiance,uv,viewPosition,p);
}
float3 ApplyTowerSurfaceSunReceiver(float3 radiance,float2 uv,float3 viewPosition,float3 p))NOISEOLD", R"NOISENEW(float3 shaded=ApplyTowerSurfaceSunReceiver(radiance,uv,viewPosition,p,seaBlend);
    return lerp(radiance,shaded,depth<1.f ? 1.f : seaBlend);
}
float3 ApplyTowerSurfaceSunReceiver(float3 radiance,float2 uv,float3 viewPosition,float3 p,float seaBlend))NOISENEW"},
    {R"NOISEOLD(    uint waterWidth,waterHeight;depthTexture.GetDimensions(waterWidth,waterHeight);
    int3 waterAt=int3(clamp(int2(uv*float2(waterWidth,waterHeight)),int2(0,0),int2(waterWidth-1,waterHeight-1)),0);
    float waterDepth=depthTexture.Load(waterAt).r;
    if(waterDepth>=1.f || stylizedDepthTexture.Load(waterAt).r>waterDepth) {
)NOISEOLD", R"NOISENEW(    if(ocean) {
)NOISENEW"},
    {R"NOISEOLD(    float valid=receiverGate*coverage;)NOISEOLD", R"NOISENEW(    uint waterWidth,waterHeight;depthTexture.GetDimensions(waterWidth,waterHeight);
    int3 waterAt=int3(clamp(int2(uv*float2(waterWidth,waterHeight)),int2(0,0),int2(waterWidth-1,waterHeight-1)),0);
    float waterDepth=depthTexture.Load(waterAt).r;
    bool ocean=waterDepth>=1.f || stylizedDepthTexture.Load(waterAt).r>waterDepth;
    float valid=receiverGate*(ocean ? 1.f : coverage);)NOISENEW"},
    {R"NOISEOLD(    float transmission;
    [branch] if(mistPath>.001f)
        transmission=TowerSeaFogTransmission(clamp(mapUv,.5f/96.f,1.f-.5f/96.f),radius*smoothstep(0.0f,.50f,mistPath));
    else
        transmission=towerSurfaceSunMap.SampleLevel(sceneSampler,clamp(mapUv,.5f/96.f,1.f-.5f/96.f),0);
)NOISEOLD", R"NOISENEW(    // Use radial overlap completely inside the measured map, including at its corners.
    float distanceXZ=length(p.xz-cameraPositionTime.xz);
    float farMix=ocean ? smoothstep(860.f,1440.f,distanceXZ) : 0.f;
    // At raised receivers the sun projection can leave the map before the radial handoff.
    if(ocean)farMix=max(farMix,1.f-smoothstep(.012f,.14f,edge));
    float farT=1.f,transmission=1.f;
    [branch] if(farMix>0.f)
        farT=VoyageFarSeaTransmission(projected,toSun,pixelRadius*32.f);
    [branch] if(farMix<1.f) {
        float2 measured=clamp(mapUv,.5f/96.f,1.f-.5f/96.f);
        if(mistPath>.001f)
            transmission=TowerSeaFogTransmission(measured,radius*smoothstep(0.f,.50f,mistPath));
        else transmission=towerSurfaceSunMap.SampleLevel(sceneSampler,measured,0);
    }
    transmission=lerp(transmission,farT,farMix);
)NOISENEW"},
    {R"NOISEOLD(        float support=1.f-smoothstep(.16f,.49f,length(mapUv-.5f));
        float directLuma=dot(directShare,float3(.2126f,.7152f,.0722f));
        float share=waterDepth>=1.f ? (.15f+.48f*lobe)*exp(-length(cameraPositionTime.xyz-p)/13500.f) : .12f;
)NOISEOLD", R"NOISENEW(        float directLuma=dot(directShare,float3(.2126f,.7152f,.0722f));
        float travel=length(cameraPositionTime.xyz-p);
        float remoteShare=min(directLuma,.32f+.46f*lobe)*(.40f+.60f*exp(-travel/13500.f));
        // The spherical water receiver reports its own solar radiance.
        // Fade out the fallback estimate over the same altitude interval.
        float altitude=cameraPositionTime.y/max(.0001f,CloudPhysicalUnitsPerMetre());
        remoteShare*=1.f-smoothstep(65.f,114.f,altitude);
)NOISENEW"},
    {R"NOISEOLD(directShare=waterDepth>=1.f ? min(directLuma,share)*support : saturate(weightedShare);)NOISEOLD", R"NOISENEW(directShare=lerp(saturate(weightedShare),remoteShare,seaBlend);)NOISENEW"},
    {R"NOISEOLD(        float3 viewRay=-toEye*rsqrt(max(dot(toEye,toEye),.001f));)NOISEOLD", R"NOISENEW(        if(ocean) {
            mistValid=lerp(mistValid,receiverGate,farMix);
            mistT=lerp(mistT,farT,farMix);
        }
        float3 viewRay=-toEye*rsqrt(max(dot(toEye,toEye),.001f));)NOISENEW"},
    {R"NOISEOLD(float distance=length(p-cameraPositionTime.xyz),maxDistance=CloudVolumeMaxDistance();)NOISEOLD", R"NOISENEW(// A sun-map sample represents a cloud column, even when the near
    // view marcher has handed that column to the distant cloud renderer.
    float distance=cloudRegimeDebugParams.y==-13.f ? 0.f : length(p-cameraPositionTime.xyz);
    float maxDistance=CloudVolumeMaxDistance();)NOISENEW"},
    {R"NOISEOLD([branch] if(cloudRegimeDebugParams.y==-11.0f) {)NOISEOLD", R"NOISENEW([branch] if(cloudRegimeDebugParams.y==-11.0f || cloudRegimeDebugParams.y==-13.f) {)NOISENEW"},
    {R"NOISEOLD(float2 worldXZ=TowerSunMapCenter(toSun,bounds.x)+(uv-.5f)*3072.0f;)NOISEOLD", R"NOISENEW(bool coarse=cloudRegimeDebugParams.y==-13.f;
    float2 worldXZ=coarse ? VoyageFarMapCenter(toSun,bounds.x)+(uv-.5f)*16384.f :
        TowerSunMapCenter(toSun,bounds.x)+(uv-.5f)*3072.f;)NOISENEW"},
    {R"NOISEOLD(int steps=clamp((int)ceil(span/spacing),16,(int)lerp(80.f,46.f,rain));)NOISEOLD", R"NOISENEW(int steps=coarse ? clamp((int)ceil(span/135.f),8,16) : clamp((int)ceil(span/spacing),16,(int)lerp(80.f,46.f,rain));)NOISENEW"},
    {R"NOISEOLD(float footprint=max(8.0f,.24f*ds);)NOISEOLD", R"NOISENEW(float footprint=max(coarse ? 92.f : 8.f,.24f*ds);)NOISENEW"},
    {R"NOISEOLD(float2 mapPoint=TowerSunMapCenter(sun,base)+(input.uv-.5f)*3072.0f;)NOISEOLD", R"NOISENEW(float2 mapPoint=cloudRegimeDebugParams.y==-13.f ? VoyageFarMapCenter(sun,base)+(input.uv-.5f)*16384.f : TowerSunMapCenter(sun,base)+(input.uv-.5f)*3072.0f;)NOISENEW"},
    {R"NOISEOLD(float footprint=max(32.0f,.0093f*distance/max(sun.y,.045f));)NOISEOLD", R"NOISENEW(float footprint=max(cloudRegimeDebugParams.y==-13.f ? 256.f : 32.f,.0093f*distance/max(sun.y,.045f));)NOISENEW"},
    {R"NOISEOLD(farT=VoyageFarSeaTransmission(projected,toSun,pixelRadius*32.f);)NOISEOLD", R"NOISENEW({
        float2 farUv=.5f+(projected-VoyageFarMapCenter(toSun,base))/16384.f;
        float2 border=.5f-abs(farUv-.5f);
        uint width,height;voyageFarSunMap.GetDimensions(width,height);
        float measured=width!=0 ? smoothstep(.016f,.13f,min(border.x,border.y)) : 0.f;
        if(measured>0.f)farT=voyageFarSunMap.SampleLevel(sceneSampler,farUv,0);
        [branch] if(measured<1.f)
            farT=lerp(VoyageFarSeaTransmission(projected,toSun,pixelRadius*32.f),farT,measured);
    })NOISENEW"},
    {R"NOISEOLD(    // Weather pressure removes saturation and contrast before the volume cloud)NOISEOLD", R"NOISENEW(    // SeaLight: daylight clear-air optical columns. Keep authored night,
    // lightning and low-sun afterglow outside the daylight interval.
    float solarGate = smoothstep(.015f,.31f,sunDir.y)*daylight*(1.f-lightning);
    float mu = clamp(dot(rayDir,sunDir),-1.f,1.f);
    float hazeLoad = saturate(.55f*fogAmount+.30f*pressure+.15f*rain);
    float3 betaR = float3(.047f,.109f,.263f);
    float betaM = .042f+.16f*hazeLoad;
    float3 beta = betaR + betaM + float3(.014f,.032f,.002f);
    float path = rsqrt(up*up+.00135f);
    float sunPath = rsqrt(saturate(sunDir.y)*saturate(sunDir.y)+.002f);
    float3 viewT=exp(-beta*path);
    float3 beamT=exp(-beta*sunPath*.62f);
    float rayPhase=.75f*(1.f+mu*mu);
    float g=.76f;
    float d=max(.045f,1.f+g*g-2.f*g*mu);
    float aerosolPhase=(1.f-g*g)*rsqrt(d*d*d);
    float3 single=(betaR*rayPhase+betaM*.72f*aerosolPhase)/beta;
    float3 inscatter=(1.f-viewT)*(single*beamT+.23f*float3(.78f,.88f,1.f));
    float energy=.53f+.55f*sqrt(saturate(sunDir.y));
    float3 air=inscatter*energy+baseSky*.13f;
    // Local horizon contrast decays with aerosol load. Avoid turning
    // thin cirrus or an overcast sky into a second bright solar disc.
    float clearWeight=solarGate*(1.f-smoothstep(.14f,.92f,obscuration));
    // Feather to the existing geometric horizon endpoint at tangent rays.
    // Aerosol-rich grazing rays converge to the weather horizon. Keep
    // the transition broad enough not to draw a separate stripe at sea.
    float openSky=smoothstep(.001f,.165f,up);
    float3 bluePath=air*lerp(float3(1,1,1),float3(.78f,.905f,1.025f),
        smoothstep(.05f,.48f,up)*(1.f-hazeLoad)*saturate(1.16f-mu));
    sky=lerp(sky,bluePath,.78f*clearWeight*openSky);
    // Weather pressure removes saturation and contrast before the volume cloud)NOISENEW"},
    {R"NOISEOLD(Texture2D<float> voyageFarSunMap : register(t100);)NOISEOLD", R"NOISENEW(Texture2D<float4> seaSolarFlux : register(t101);
Texture2D<float> voyageFarSunMap : register(t100);)NOISENEW"},
    {R"NOISEOLD(directShare=lerp(saturate(weightedShare),remoteShare,seaBlend);)NOISEOLD", R"NOISENEW(directShare=lerp(saturate(weightedShare),remoteShare,seaBlend);
        // RT1 is the isolated direct lobe in the native sea, before cloud
        // attenuation. Alpha stores the fallback transmittance plus one.
        // Replace that contribution only, without tinting reflected clouds.
        // In the aerial resolve RT1 can be absent. Treat only the
        // refracted, beam-lit share and solar lobe as direct. At grazing
        // angles the reflected sky dominates, even in a deep shadow.
        float mu=saturate(abs(view.y));
        float skyFraction=.0204f+.9796f*pow(1.f-mu,5.f);
        float beamY=dot(direct,float3(.2126f,.7152f,.0722f));
        float skyY=dot(fill,float3(.2126f,.7152f,.0722f));
        float bodyBeam=beamY/(beamY+2.25f*skyY);
        float solarPath=lobe*smoothstep(.07f,.66f,brightness);
        float share=lerp(bodyBeam*(1.f-skyFraction),.95f,solarPath);
        float separation=smoothstep(.05f,.24f,toSun.y)*(1.f-seaBlend);
        directShare=lerp(directShare,min(share,weightedShare),separation);
        float4 flux=seaSolarFlux.Load(waterAt);
        [branch] if(flux.a>=1.f && waterDepth<1.f) {
            // Alpha 1..2 is the native deck beam, 3..4 the layered
            // aerial beam. Continue the estimated receiver only while
            // the material is transitioning to separate contributions.
            bool aerialBeam=flux.a>2.5f;
            float fallback=saturate(flux.a-(aerialBeam?3.f:1.f));
            float change=(transmission-fallback)*valid*(1.f-seaBlend);
            radiance=max(0.f,radiance+flux.rgb*change);
            float separated=aerialBeam ? smoothstep(96.f,148.f,cameraPositionTime.y) : 1.f;
            directShare=lerp(directShare,remoteShare*seaBlend,separated);
        })NOISENEW"},
    {R"NOISEOLD(    nativeBlend = 0.0f;)NOISEOLD", R"NOISENEW(    nativeBlend = 0.0f;
    // Filter the cloud integral, never the receiver. A valid empty ray is
    // (0,0,0,1). Reject partial footprints, painted weather and active cuts.
    // A single unaccumulated native replacement here would reintroduce grain.
    [branch] if(completeRay && hardwareDepth==1.f && (cloudVolumeReconstructionParams.x==2.f ||
        (cloudVolumeReconstructionParams.x==3.f && cloudInterleaveParams.x<.5f)) &&
        CloudVisibilityBudgetEnabled() && cloudBrushDomain.w<.5f && cloudDiagnosticParams.x<.5f &&
        max(atmosphereCutMeta.x,atmosphereCutMeta.y)<.5f && all(sceneColor>=0.f) &&
        max(beamCloudEndIntensity.w,beamCloudPreviousEndIntensity.w)<=0.f) {
        float2 size=cloudVolumeReconstructionParams.yz;
        float2 p=nativePosition/cloudVolumeReconstructionParams.x-.5f-CloudCurrentSubpixelJitter();
        float2 uv=(p+.5f)/size;
        float4 valid=cloudVolumeMetadataTexture.GatherAlpha(sceneSampler,uv);
        float4 fade=cloudVolumeMetadataTexture.GatherBlue(sceneSampler,uv);
        [branch] if(all(p>=3.f) && all(p<size-4.f) &&
            all((valid==0.f) | ((valid>=.999f) & (fade>=.999f)))) {
            float4 centre=cloudVolumeOpticsTexture.SampleLevel(sceneSampler,uv,0);
            float2 moments=cloudVolumeMetadataTexture.SampleLevel(sceneSampler,uv,0).xy;
            // Pair opposite taps. A coherent gradient means a silhouette,
            // so reduce the support across it, retaining tangential support.
            const float2 offsets[6]={float2(.95f,.95f),float2(.95f,-.95f),
                float2(1.32f,0),float2(0,1.32f),float2(3.28f,.37f),float2(-.37f,3.28f)};
            float4 sum=centre;
            float2 total=moments;
            float norm=1.f;
            float4 surround=0.f;
            float2 surroundGuide=0.f;
            float outerNorm=0.f;
            [unroll] for(int j=0;j<6;++j) {
                float2 d=offsets[j]/size;
                float4 a=cloudVolumeOpticsTexture.SampleLevel(sceneSampler,uv+d,0);
                float4 b=cloudVolumeOpticsTexture.SampleLevel(sceneSampler,uv-d,0);
                float4 ma=cloudVolumeMetadataTexture.SampleLevel(sceneSampler,uv+d,0);
                float4 mb=cloudVolumeMetadataTexture.SampleLevel(sceneSampler,uv-d,0);
                float4 flags=min(cloudVolumeMetadataTexture.GatherAlpha(sceneSampler,uv+d),
                                 cloudVolumeMetadataTexture.GatherAlpha(sceneSampler,uv-d));
                float slope=max(abs(a.w-b.w),abs(a.g-b.g)*.52f);
                float w=(j<2?.55f:(j<4?.87f:1.f))*(1.f-.79f*smoothstep(.25f,.78f,slope));
                if(any(flags<0.f) || abs(ma.w-ma.z)+abs(mb.w-mb.z)>.001f)w=0.f;
                if(j>=4) {
                    surround+=w*(a+b);
                    surroundGuide+=w*(ma.xy+mb.xy);
                    outerNorm+=2.f*w;
                    continue;
                }
                sum+=w*(a+b);
                total+=w*(ma.xy+mb.xy);
                norm+=2.f*w;
            }
            // Restore only medium-scale contrast. One bounded coefficient for
            // scattering, transmission and moments keeps the guides in sync.
            float4 baseOptics=sum/norm;
            guide=total/norm;
            float4 residual=baseOptics-surround/max(outerNorm,.001f);
            float gain=.12f*smoothstep(2.f,3.5f,outerNorm)*
                smoothstep(.04f,.24f,guide.x)*(1.f-smoothstep(.10f,.32f,abs(residual.a)));
            float4 restored=baseOptics+gain*residual;
            float2 adjusted=guide+gain*(guide-surroundGuide/max(outerNorm,.001f));
            if(all(restored>=0.f) && restored.a<=1.f && all(adjusted>=0.f) && adjusted.x<=1.f) {
                baseOptics=restored;
                guide=adjusted;
            }
            color=sceneColor*baseOptics.a+baseOptics.rgb;
            return true;
        }
    })NOISENEW"},
    {R"NOISEOLD(                float4 optics=cloudInterleaveOptics.Load(at);)NOISEOLD", R"NOISENEW(                float4 optics=cloudInterleaveOptics.Load(at);
                // Do not feed this reconstruction back into the nine-phase
                // history. A fresh phase should not stand out as a dot grid.
                [branch] if(hardwareDepth==1.f && cloudBrushDomain.w<.5f &&
                    all(at.xy>=2) && all(at.xy<int2(rebuiltWidth,rebuiltHeight)-2)) {
                    float2 dim=float2(rebuiltWidth,rebuiltHeight);
                    float2 mid=(float2(at.xy)+.5f)/dim;
                    float4 accum=optics;
                    float2 moment=rebuilt.xy;
                    float weight=1.f;
                    const float2 margin[8]={float2(1.27f,0),float2(-1.27f,0),float2(0,1.27f),float2(0,-1.27f),
                        float2(.94f,.94f),float2(-.94f,.94f),float2(.94f,-.94f),float2(-.94f,-.94f)};
                    [unroll] for(int k=0;k<8;++k) {
                        float2 tap=mid+margin[k]/dim;
                        float4 value=cloudInterleaveOptics.SampleLevel(sceneSampler,tap,0);
                        float4 support=cloudInterleaveMetadata.GatherAlpha(sceneSampler,tap);
                        float w=all(support>=0.f)?(k<4?.82f:.53f)*(1.f-.79f*smoothstep(.23f,.70f,abs(value.a-optics.a))):0.f;
                        accum+=w*value;
                        moment+=w*cloudInterleaveMetadata.SampleLevel(sceneSampler,tap,0).xy;
                        weight+=w;
                    }
                    optics=accum/weight;
                    rebuilt.xy=moment/weight;
                })NOISENEW"},
    {R"NOISEOLD(        jitter=(float(rank)+within)*.25f;)NOISEOLD", R"NOISENEW(        jitter=(float(rank)+within)*.25f;
        // A silhouette can switch from a complete miss to a thick hit when
        // its first sample jumps three quarters of a step. Keep the four
        // complementary strata in each spatial quad, rotating only inside
        // each quarter. The projected pixel phases still cover the full grid.
        if(allowLayoutSkip && !stableSamples && temporalParams0.x>.5f &&
           (cloudVolumeReconstructionParams.x==2.f || cloudVolumeReconstructionParams.x==3.f)) {
            uint axis=(seed&1u)!=0u ? (parity.y | (parity.x<<1)) : (parity.x | (parity.y<<1));
            uint lane=axis^(seed>>30);
            // Keep the paired rays complementary. A continuous triangle
            // traverses each stratum without a sawtooth jump at wraparound.
            float basePhase=(float((seed>>6)&65535u)+.5f)*(1.f/65536.f);
            float frameId=round(temporalParams0.w*1.61803399f);
            float phase=.14f+.72f*abs(frac(basePhase+frameId*(1.f/16.f))*2.f-1.f);
            jitter=(float(lane)+(lane>=2u ? 1.f-phase : phase))*.25f;
        })NOISENEW"},
    {R"NOISEOLD(        value=fresh && haveHistory ? lerp(bounded,current,.45f) : bounded;)NOISEOLD", R"NOISENEW(        // One pixel in nine receives a new raw integral. A disagreement
        // with the resolved footprint is unreliable at mixed coverage.
        // Ease the handoff on the other eight phases too, without feeding
        // the final display filter back into the reconstruction.
        float coverageRange=hi.a-lo.a;
        float contour=smoothstep(.045f,.32f,coverageRange)*smoothstep(.15f,.60f,hi.a);
        float disagreement=smoothstep(.045f,.32f,abs(current.a-estimate.a));
        // At a sunlit edge even two opaque rays can yield very different
        // scattering. Estimate the contrast of the nine adjacent ray
        // integrals relative to the resolved footprint. If their opacity
        // agrees and only their radiance oscillates, the raw subpixel
        // update cannot be trusted as a new silhouette.
        const float3 response=float3(.2126f,.7152f,.0722f);
        float level=dot(estimate.rgb,response);
        float span=dot(hi.rgb-lo.rgb,response);
        float relative=span/(.088f+level+.29f*coverageRange);
        float noisy=smoothstep(.45f,1.81f,relative);
        float allowance=.064f+.29f*level+.17f*abs(current.a-estimate.a);
        float outlier=dot(current.rgb-estimate.rgb,response)/allowance;
        float trust=rsqrt(1.f+outlier*outlier);
        float transfer=(1.f-.70f*contour*disagreement)*lerp(1.f,trust,noisy);
        float4 update=lerp(estimate,current,transfer);
        // Every phase returns to the motion-compensated estimate at the
        // same rate. Apply one coefficient to both light and opacity.
        // Reprojection failure and transient discharges bypass this path.
        float recovery=.05f*contour+noisy*(.073f-.043f*contour);
        float4 prior=lerp(bounded,estimate,recovery);
        value=fresh && haveHistory ? lerp(prior,update,.45f-.25f*contour) : prior;)NOISENEW"},
    {R"NOISEOLD(    float lowRim=(1.f-altitude)*smoothstep(12.f,25.f,metres)*smoothstep(0.f,.011f,surfaceCosine);)NOISEOLD", R"NOISENEW(    // The angular dip comes from the tangent to the same sphere used
    // for range. Cover the final pixel by angular distance, not by the
    // extent of the decorative mesh, even for a low deck camera.
    float dip=sqrt(c)/shell;
    float tangentCoverage=smoothstep(0.f,.0023f,-ray.y-dip);
    float lowRim=(1.f-altitude)*smoothstep(1.4f,6.f,metres)*tangentCoverage;)NOISENEW"},
    {R"NOISEOLD(        float waterRadius=range*length(ray.xz);)NOISEOLD", R"NOISENEW(        // The analytic intersection lies on a smooth planet. A grazing
        // ray to a raised, nearby crest can meet that sphere kilometres
        // behind the real water. Use the actual resolved surface distance
        // for handoff, so an intervening crest is never painted flat.
        float projectedRadius=range*length(ray.xz);
        float deck=1.f-smoothstep(65.f,215.f,metres);
        float resolvedRadius=length(ViewPositionFromHardwareDepth(hardwareDepth,uv))*length(ray.xz);
        float nearWater=deck*(1.f-smoothstep(114.f,286.f,resolvedRadius));
        lowRim*=1.f-nearWater;
        altitude*=1.f-nearWater;
        float waterRadius=lerp(projectedRadius,resolvedRadius,deck);)NOISENEW"},
    {R"NOISEOLD(        lowReceiver=smoothstep(12.f,24.f,observerMetres)*(1.f-smoothstep(45.f,65.f,observerMetres))*)NOISEOLD", R"NOISENEW(        lowReceiver=smoothstep(1.4f,6.f,observerMetres)*(1.f-smoothstep(65.f,210.f,observerMetres))*)NOISENEW"},
    {R"NOISEOLD(        skyFootprint=lowReceiver*(1.f-smoothstep(.003f,.064f,seaCosine))*)NOISEOLD", R"NOISENEW(        skyFootprint=lowReceiver*(1.f-smoothstep(.018f,.095f,seaCosine))*)NOISENEW"},
    {R"NOISEOLD(    if(skyFootprint>0.f)
        color=lerp(color,directionalHorizon,skyFootprint*saturate(1.f-cloudGuide.x));)NOISEOLD", R"NOISENEW(    [branch] if(skyFootprint>0.f) {
        // The horizon is a rough reflection of an angular patch of sky.
        // Short sea paths see blue upper sky. At long range, in-scattering
        // tends to the directional atmospheric radiance at grazing incidence.
        float3 source=max(directionalHorizon,0.f);
        // Preserve the attenuated sky above the apparent horizon at
        // night. Atmospheric scattering varies with direction. Sample
        // the solar opposite side through the same air as the moon.
        float moonReceiver=((uint)sunsetQualityParams.z&4u)==0u ? solarNight*smoothstep(.0f,.80f,toTangent) : 0.f;
        source=lerp(source,max(0.f,skyColumn),moonReceiver);
        float3 lightDir=normalize(fogSunDirection.xyz+float3(0,.0001f,0));
        float day=smoothstep(.035f,.36f,lightDir.y)*(1.f-saturate(atmosphereSkyParams2.z));
        float3 up=max(atmosphereSkyParams0.rgb,0.f);
        float sunward=smoothstep(.55f,.995f,dot(skyRay,lightDir));
        float rough=saturate(.28f+seaCosine*3.6f-.18f*sunward);
        float3 reflected=lerp(source,up*float3(.62f,.84f,1.f),rough*day);
        float3 volume=source*lerp(float3(.11f,.15f,.19f),float3(.035f,.17f,.29f),day);
        float aerosol=saturate(max(atmosphereSkyParams3.x,atmosphereSkyParams3.y)+.32f*atmosphereSkyParams3.w);
        float sigma=lerp(1.f/28000.f,1.f/4600.f,aerosol);
        float visibility=exp(-sigma*seaRange/CloudPhysicalUnitsPerMetre());
        // Wind roughness survives the handoff to unresolved water. Project
        // the radial pixel footprint onto two world-locked slope bands. Their
        // means are measured from channels Z/W of the periodic plane map.
        float2 hit=cameraPositionTime.xz+seaRange*skyRay.xz;
        float2 radial=normalize(skyRay.xz+float2(.00001f,0));
        uint viewWidth,viewHeight;depthTexture.GetDimensions(viewWidth,viewHeight);
        float span=1.35f*seaRange/max(.001f,seaCosine*float(viewHeight));
        float2 swell=hit-cameraPositionTime.w*float2(2.21f,.88f);
        float2 wind=hit-cameraPositionTime.w*float2(.88f,-.22f);
        float2 noiseMean=float2(.5002f,.5125f);
        float2 slopeA=cloudPlaneNoise.SampleLevel(cloudNoiseSampler,swell/226.f,
            max(0.f,log2(max(1.f,span*1.13f)))).zw-noiseMean;
        float2 crossUV=float2(dot(wind,float2(.60f,.80f)),dot(wind,float2(-.80f,.60f)));
        float2 slopeB=cloudPlaneNoise.SampleLevel(cloudNoiseSampler,crossUV/63.f,
            max(0.f,log2(max(1.f,span*2.12f)))).zw-noiseMean;
        float2 tilt=slopeA*.075f+float2(.6f*slopeB.x-.8f*slopeB.y,.8f*slopeB.x+.6f*slopeB.y)*.093f;
        float support=smoothstep(.004f,.032f,seaCosine)*(1.f-smoothstep(15.f,72.f,span));
        // Resolve the longer faces before the directional reflectance.
        // Their crests occlude a fraction of the low-angle sky lobe.
        float incidence=saturate(.953f-seaCosine-dot(tilt,radial)*support+.174f*longSlope);
        float fresnelRough=.0204f+.9796f*pow(incidence,5.f);
        // Integrate a broad lobe over the actual premultiplied cloud
        // field. Project a fan of reflected directions, not scene pixels.
        // Off-screen rays revert to analytic sky, without edge clamping,
        // and no hull or wave radiance can feed this reflection.
        float reflectionStrength=smoothstep(.003f,.033f,seaCosine)*
            (1.f-smoothstep(.16f,.66f,aerosol))*(1.f-saturate(atmosphereSkyParams2.z));
        [branch] if(cloudLayerMode!=0u && ((uint)sunsetQualityParams.z&16u)==0u &&
            reflectionStrength>.001f && cloudVolumeReconstructionParams.x>=1.f &&
            cloudBrushDomain.w<.5f && max(atmosphereCutMeta.x,atmosphereCutMeta.y)<.5f) {
            float3 deltaSky=0.f;
            float rocking=dot(tilt,radial)*support;
            float2 lateral=float2(-radial.y,radial.x);
            float waveYaw=dot(tilt,lateral)*support;
            const float2 fan[6]={float2(-.027f,.018f),float2(.025f,.041f),
                float2(-.008f,.069f),float2(.044f,.103f),float2(-.037f,.151f),float2(.010f,.218f)};
            [unroll] for(int tap=0;tap<6;++tap) {
                float2 az=radial+lateral*(fan[tap].x+waveYaw*.53f);
                float up=max(.003f,seaCosine+fan[tap].y+rocking*1.56f);
                float3 direction=float3(az.x,up,az.y);
                float z=dot(direction,curvatureForwardCoverage.xyz);
                float2 uv=.5f+.5f*float2(dot(direction,curvatureRightProjectionX.xyz)*curvatureRightProjectionX.w,
                    -dot(direction,curvatureUpProjectionY.xyz)*curvatureUpProjectionY.w)/max(.02f,z);
                float2 inset=min(uv,1.f-uv);
                float valid=smoothstep(0.f,.075f,min(inset.x,inset.y))*smoothstep(.04f,.18f,z);
                uv-=CloudCurrentSubpixelJitter()/cloudVolumeReconstructionParams.yz;
                float4 clouds=cloudVolumeOpticsTexture.SampleLevel(sceneSampler,saturate(uv),0);
                float4 flags=cloudVolumeMetadataTexture.GatherAlpha(sceneSampler,saturate(uv));
                float w=all(flags>=0.f)?valid:0.f;
                float3 difference=clouds.rgb-(1.f-clouds.a)*reflected;
                deltaSky+=clamp(difference,-.72f*reflected,reflected*1.65f+.025f)*w;
            }
            reflected+=deltaSky*(reflectionStrength*.63f/6.f);
        }
        // Partition the smooth water return into diffuse and reflected
        // parts. The cloud shadow modulates the sunlit fraction only.
        float solarShare=.25f*smoothstep(.01f,.18f,lightDir.y)+.52f*day;
        float ambientY=dot(max(cloudAmbientTop.rgb,0.f),float3(.2126f,.7152f,.0722f));
        float beamY=dot(max(0.f,cloudLightColorIntensity.rgb*cloudLightColorIntensity.a*lightDir.y),float3(.2126f,.7152f,.0722f));
        solarShare=lerp(solarShare,min(solarShare,beamY/(beamY+2.25f*ambientY+.001f)),day);
        volume*=1.f-solarShare*farSeaShadow;
        float3 distant=lerp(volume,reflected,fresnelRough);
        // Sparse whitecaps share the cloud shadow of their surrounding
        // water. Visibility and the tangent transfer attenuate them too.
        float3 comb=max(.99f*source,1.23f*reflected)*(1.f-.56f*solarShare*farSeaShadow);
        distant=lerp(distant,max(distant,comb),.49f*longBreak);
        // The low sun broadens into a reflected path. Retain attenuation by
        // the direct-light source as well as the directional sky colour.
        float2 sunPlane=lightDir.xz*rsqrt(max(.001f,dot(lightDir.xz,lightDir.xz)));
        float azimuth=1.f-dot(radial,sunPlane);
        float glint=exp(-max(0.f,azimuth)*94.f-24.f*abs(lightDir.y-seaCosine));
        glint*=smoothstep(.005f,.069f,lightDir.y)*(1.f-smoothstep(.20f,.47f,lightDir.y));
        distant+=glint*(1.f-farSeaShadow)*source*(.30f+support*max(0.f,9.f*dot(tilt,radial)))*
            saturate(fogSunColorIntensity.w)*(1.f-aerosol);
        // Near tangent rays see a long strip of water through the
        // boundary layer. Blend into the directional horizon, including
        // its solar colour, without brightening zenith or storm views.
        float marineAir=day*(1.f-aerosol)*exp2(-max(0.f,cameraPositionTime.y)/410.f);
        float grazingPath=1.f-smoothstep(.001f,.042f,seaCosine);
        float nearHorizon=smoothstep(180.f,2250.f,seaRange/CloudPhysicalUnitsPerMetre());
        visibility*=1.f-marineAir*nearHorizon*grazingPath*(.44f+.25f*sunward);
        // Long, gradually bluer view paths lose contrast before the last
        // few arcminutes converge to the existing directional horizon.
        float slant=marineAir*nearHorizon*(1.f-grazingPath)*(.35f+.65f*(1.f-sunward));
        distant=lerp(distant,source*float3(.84f,.966f,1.045f),slant*.25f);
        float3 water=lerp(source,distant,visibility);
        float coverage=skyFootprint*(skyPixel>.5f?seaBlend:1.f)*saturate(1.f-cloudGuide.x);
        // Near sunset the atmospheric solution already includes the
        // long solar path. Keep it across both sides of the last water ray.
        float twilight=smoothstep(-.13f,.012f,lightDir.y)*(1.f-smoothstep(.11f,.31f,lightDir.y));
        coverage*=1.f-.56f*twilight*(1.f-smoothstep(.005f,.064f,seaCosine));
        // Only the daylight receiver bypasses the local fog. Retain
        // the native long wave contrast on the way into the column.
        coverage*=1.f-.86f*solarNight*(1.f-moonReceiver);
        color=lerp(color,max(0.f,water+nativeRipples*seaBlend*.76f),coverage);
        if(((uint)sunsetQualityParams.z&4u)==0u && toTangent>.0001f) {
            float twilightArc=smoothstep(-.13f,.038f,lightDir.y)*(1.f-smoothstep(.13f,.35f,lightDir.y));
            float3 limit=lerp(skyColumn,source,.035f*twilightArc*seaBlend);
            color=lerp(color,max(0.f,limit),toTangent);
        }
    }
    if((rainHorizon>0.f || ((nightHorizon+upperHorizon)>0.f && skyFootprint<=0.f)) && ((uint)sunsetQualityParams.z&4u)==0u && toTangent>.0001f) {
        color=lerp(color,max(0.f,skyColumn),toTangent);
    })NOISENEW"},
    {R"NOISEOLD(    sky=lerp(sky,bluePath,.78f*clearWeight*openSky);)NOISEOLD", R"NOISENEW(    sky=lerp(sky,bluePath,.78f*clearWeight*openSky);
    // Keep the directional colour in both the real sky and its distant
    // reflection. Shift the zenith progressively, leaving dusk and storms.
    float angle=smoothstep(.04f,.62f,up);
    float pole=1.f-.80f*smoothstep(.36f,.99f,mu);
    float marine=clearWeight*(1.f-.65f*hazeLoad);
    sky*=1.f+marine*angle*pole*float3(-.40f,-.19f,.045f);
    // Separate the cool overhead diffuse field from the forward aerosol
    // lobe. Both the observer and reflected rays use this angular response.
    float crossAir=saturate(1.f-mu*mu);
    float openColumn=marine*smoothstep(.035f,.45f,up)*(.33f+.67f*crossAir);
    sky*=exp2(openColumn*float3(-.70f,-.22f,.108f));
    float brightAir=exp(-up*12.f)*marine;
    // Forward-biased aerosol scattering shares the sky evaluation
    // with reflected rays. The broad lobe avoids a hard solar halo.
    float forwardSea=rcp(1.f+6.2f*(1.f-clamp(mu,-1.f,1.f)));
    float horizonAir=marine*exp(-up*6.f)*smoothstep(.10f,.50f,sunDir.y);
    sky+=horizonAir*(.036f+.32f*forwardSea)*float3(1.00f,1.01f,1.04f);
    sky+=brightAir*(.045f+.084f*smoothstep(.15f,1.f,mu))*float3(1.f,1.02f,.98f);
    // Finite forward lobe in the longer, low-sun marine aerosol column.
    // Match the existing twilight palette and never brighten the night sky.
    float seaDusk=smoothstep(-.024f,.10f,sunDir.y)*(1.f-smoothstep(.22f,.60f,sunDir.y));
    float scatterPath=seaDusk*scatterVisibility*(1.f-lightning)*exp(-up*3.1f);
    float forwardAir=.018f/max(.018f,1.018f-mu);
    sky+=scatterTint*(forwardAir*.57f+.11f*smoothstep(.51f,.99f,mu))*scatterPath;)NOISENEW"},
    {R"NOISEOLD(        float3 lighting = ambient+directLighting+multipleLighting;)NOISEOLD", R"NOISENEW(        // Resolve the solar and diffuse contributions separately. Canopy
        // depth is already integrated along the light ray. Its penumbra
        // carries softer blue light while exposed tops stay nearly neutral.
        float sunAltitude=smoothstep(.09f,.48f,lightDirection.y);
        float fair=sunAltitude*(1.f-saturate(cloudLightDirection.w))*
            (1.f-smoothstep(.06f,.57f,cloudWeather.rainOrFog));
        float coverTau=1.f-saturate(sunlight);
        float cavityShade=coverTau*(1.f-.45f*smoothstep(.12f,.88f,h));
        // The optical depth toward the sun and the escape path to the
        // top control different terms. Retain the blue sky contribution
        // down to the condensation floor while attenuating the direct beam.
        float roof=1.f-smoothstep(.18f,.94f,h);
        float shelter=roof*coverTau;
        float mass=fair*shelter*(.38f+.62f*coverTau);
        ambient*=1.f-fair*cavityShade*float3(.27f,.19f,.095f);
        ambient*=1.f-mass*float3(.30f,.24f,.19f);
        float veil=fair*(1.f-coverTau)*smoothstep(.08f,.66f,h);
        ambient*=lerp(float3(1.f,1.f,1.f),float3(1.09f,1.04f,.98f),veil);
        multipleLighting*=1.f-.21f*mass;
        multipleLighting*=1.f-.17f*fair*cavityShade;
        directLighting*=1.f+fair*(.12f+.15f*saturate(localRelief));
        float3 lighting = ambient+directLighting+multipleLighting;)NOISENEW"},
    {R"NOISEOLD(        detailWeight=1.f-smoothstep(.72f,.98f,relativeRadius);)NOISEOLD", R"NOISENEW(        // Aerial grazing rays can see the rim of the native water grid.
        // Do not transport its high-pass contrast into the planet surface.
        float highEye=smoothstep(65.f,230.f,metres);
        float keepGrid=1.f-smoothstep(lerp(.95f,.66f,highEye),lerp(1.38f,.98f,highEye),relativeRadius);
        // Once the short geometry fits into the projected footprint,
        // use the same wave field at nadir as at the periphery. Retain
        // the local high-frequency return around a hull and its wake.
        float rayDepth=max(.08f,dot(ray,curvatureForwardCoverage.xyz))*range;
        float transverse=(2.f*rayDepth)/max(float(height)*curvatureUpProjectionY.w,1.f);
        float remote=smoothstep(209.f,635.f,metres)*smoothstep(.113f,.39f,transverse);
        float keepWake=1.f-smoothstep(36.f,112.f,resolvedRadius);
        // Retain vessel material and its wake near the ship, but prefer
        // the complete six-band spectrum as soon as it is resolved.
        // The native view attenuates its short normals before the long
        // fetch owns the pixel. Use the measured height for that overlap
        // and the beam width for filtering. A narrower lens must not
        // restore the low-detail part of the older material.
        float span=smoothstep(.019f,.142f,transverse);
        float handoff=smoothstep(94.f,249.f,metres)*(.69f+.31f*span);
        float localRadius=1.f-smoothstep(18.f,88.f,resolvedRadius);
        float interval=1.f-smoothstep(178.f,323.f,metres);
        float closeHull=lerp(.32f*keepWake,localRadius,interval);
        remote=max(remote,handoff);
        altitude=lerp(altitude,highEye,remote*(1.f-.47f*closeHull));
        // Preserve spray and craft wakes through their fine-scale
        // residual, while the open water is shaded from its true slopes.
        // Above the mast, weak wind can leave the local whitewater
        // solver asleep. A sheltered patch still carries gravity waves.
        // Increase the projected contribution before its previous height
        // range. Leave the unresolved horizon and actual occluders alone.
        float breeze=smoothstep(.36f,.84f,weatherWindParams.z);
        float localCoverage=altitude+lowRim;
        // In a light wind the short native normal field loses contrast
        // near the vertical before any whitewater appears. Match the
        // projected spectrum there first and retain resolved hull wash.
        float highIncidence=smoothstep(.49f,.84f,surfaceCosine)*(1.f-breeze);
        float early=smoothstep(65.f,lerp(101.f,128.f,breeze)-8.f*highIncidence,metres);
        float join=min(1.f,lerp(.855f,.37f,breeze)+.18f*span);
        float section=smoothstep(.083f,.28f,surfaceCosine);
        float release=smoothstep(158.f,263.f,metres);
        float assist=early*section*lerp(join,1.f,release);
        altitude+=max(0.f,1.f-localCoverage)*assist;
        // Always retain the wake's small-scale structure as the mean
        // shading of its underlying water moves to the common spectrum.
        float support=max(remote,assist);
        detailWeight=keepGrid*lerp(1.f,lerp(.29f,.985f,keepWake),support);)NOISENEW"},
    {R"NOISEOLD(    float3 directionalHorizon=0.f;)NOISEOLD", R"NOISENEW(    float3 directionalHorizon=0.f, nativeRipples=0.f;)NOISENEW"},
    {R"NOISEOLD(            remote+=seaDetail*MetricSeaWaveResidual(input.uv,sceneColor);)NOISEOLD", R"NOISENEW(        {
            nativeRipples=seaDetail*MetricSeaWaveResidual(input.uv,sceneColor);
            // Native crests can exceed the luminance of the underlying
            // ocean by an order of magnitude. The four sparse neighbours
            // may see foam even when the centre sees a dark wave face.
            // Limit a loss by the water actually available at this ray.
            // Preserve small gradients, hue and all positive contributions.
            float3 shadow=max(-nativeRipples,0.f);
            float3 budget=.164f*max(remote,0.f)+.00034f;
            nativeRipples=max(nativeRipples,0.f)-shadow*budget/(budget+shadow);
            remote+=nativeRipples;
        })NOISENEW"},
    {R"NOISEOLD(        float clearAirPath = max(sumDistance / weight - 340.0f, 0.0f);)NOISEOLD", R"NOISENEW(        // Opacity-weighted lighting over the visible column. A single
        // raymarch hit cannot independently expose a bright cloud rim.
        float sunAccess=saturate(sumSun/weight);
        float daySun=smoothstep(.025f,.34f,lightDirection.y)*(1.f-saturate(cloudLightDirection.w));
        float wetAir=saturate(max(atmosphereSkyParams3.x,atmosphereSkyParams3.y));
        float drySun=daySun*(1.f-smoothstep(.06f,.65f,wetAir));
        float shell=smoothstep(.12f,.72f,weight);
        float core=shell*(1.f-smoothstep(.025f,.44f,sunAccess));
        float crown=smoothstep(.12f,.82f,sunAccess)*smoothstep(.055f,.64f,weight);
        float silver=saturate(dot(lightDirection,ray));
        float rimHalo=pow(silver,12.f)*sunAccess*4.f*weight*(1.f-saturate(weight));
        float softSun=smoothstep(-.025f,.13f,lightDirection.y)*(1.f-saturate(cloudLightDirection.w));
        // Reduce skylight in the occluded core. Retain broad, nearly neutral
        // secondary scattering where the column opens towards the sun.
        color*=1.f+drySun*(crown*float3(.15f,.135f,.105f)-core*float3(.19f,.14f,.083f));
        // Bright liquid-water tops return diffuse daylight. Use the
        // optical column, not a screen-space edge or a threshold on density.
        float pathOpen=smoothstep(.05f,.80f,sunAccess);
        float visibleShell=saturate(weight)*(2.f-saturate(weight));
        float deepColumn=visibleShell*(1.f-pathOpen);
        float thickness=deepColumn*(.40f+.60f*shell);
        float3 crownFill=lerp(float3(.88f,.93f,1.f),float3(1.f,.974f,.925f),silver);
        color*=1.f-drySun*thickness*float3(.16f,.125f,.078f);
        float exposed=visibleShell*pathOpen*drySun;
        float rolloff=rcp(1.f+dot(color,float3(.31f,.66f,.13f)));
        color+=crownFill*(.16f*exposed*rolloff);
        float forwardDisk=rcp(1.f+23.f*(1.f-silver));
        color+=softSun*(1.f-wetAir)*rimHalo*(.20f+.34f*forwardDisk)*color;
        float clearAirPath = max(sumDistance / weight - 340.0f, 0.0f);)NOISENEW"},
    {R"NOISEOLD(float clearAirPath = max(sumDistance / weight - 340.0f, 0.0f);)NOISEOLD", R"NOISENEW(float clearAirPath = max(sumDistance / weight - 340.0f, 0.0f);
        // A shorter haze column overhead reveals cloud relief. The longer
        // slant path at the horizon restores the marine veil.
        clearAirPath*=1.f+drySun*(.19f-.55f*smoothstep(.045f,.49f,ray.y));)NOISENEW"},
    {R"NOISEOLD(float3 ApplyTowerSurfaceSunReceiver(float3 radiance,float2 uv,float3 viewPosition,float3 p,float seaBlend);)NOISEOLD", R"NOISENEW(float3 ApplyTowerSurfaceSunReceiver(float3 radiance,float2 uv,float3 viewPosition,float3 p,float seaBlend,out float sunOcclusion);)NOISENEW"},
    {R"NOISEOLD(    return ApplyTowerSurfaceSunReceiver(radiance,uv,viewPosition,p,0.f);)NOISEOLD", R"NOISENEW(    float unusedShadow;
    return ApplyTowerSurfaceSunReceiver(radiance,uv,viewPosition,p,0.f,unusedShadow);)NOISENEW"},
    {R"NOISEOLD(    float seaRange,float seaBlend,float opticalSeaDistance)
{)NOISEOLD", R"NOISENEW(    float seaRange,float seaBlend,float opticalSeaDistance,out float sunOcclusion)
{
    sunOcclusion=0.f;)NOISENEW"},
    {R"NOISEOLD(float3 shaded=ApplyTowerSurfaceSunReceiver(radiance,uv,viewPosition,p,seaBlend);)NOISEOLD", R"NOISENEW(float3 shaded=ApplyTowerSurfaceSunReceiver(radiance,uv,viewPosition,p,seaBlend,sunOcclusion);)NOISENEW"},
    {R"NOISEOLD(float3 ApplyTowerSurfaceSunReceiver(float3 radiance,float2 uv,float3 viewPosition,float3 p,float seaBlend)
{)NOISEOLD", R"NOISENEW(float3 ApplyTowerSurfaceSunReceiver(float3 radiance,float2 uv,float3 viewPosition,float3 p,float seaBlend,out float sunOcclusion)
{
    sunOcclusion=0.f;)NOISENEW"},
    {R"NOISEOLD(    float surfaceShadow=valid*(1.0f-transmission);)NOISEOLD", R"NOISENEW(    float surfaceShadow=valid*(1.0f-transmission);
    if(ocean && !showMap) sunOcclusion=saturate(surfaceShadow);
    // World-space capillary roughness varies in patches. The filtered
    // footprint prevents the two scales from aliasing in the aerial view.
    [branch] if(ocean && !showMap && seaBlend<.999f && toSun.y>.024f) {
        float3 span=p-cameraPositionTime.xyz;
        float travel=length(span);
        float incidence=saturate(abs(span.y)/max(travel,.01f));
        float fade=smoothstep(7.f,62.f,travel)*(1.f-smoothstep(650.f,4200.f,travel));
        float clear=(1.f-smoothstep(.035f,.57f,max(atmosphereSkyParams3.x,atmosphereSkyParams3.y)));
        float2 uvWind=(p.xz-lowCloudWindParams.xy*14.f);
        float2 along=LowCloudWindDirection();
        float2 axis=float2(dot(uvWind,along),dot(uvWind,float2(-along.y,along.x)));
        float patchLod=max(0.f,log2(max(1.f,travel*.46f/max(2.f,incidence*float(waterHeight)))));
        float2 swellTex=cloudPlaneNoise.SampleLevel(cloudNoiseSampler,axis/float2(1680.f,840.f),patchLod).zw;
        float2 curl=cloudPlaneNoise.SampleLevel(cloudNoiseSampler,
            axis/float2(488.f,249.f)+.14f*swellTex.yx,patchLod+1.32f).zw;
        float field=dot(swellTex-float2(.5002f,.5125f),float2(1.35f,-.85f))+
            dot(curl-float2(.5002f,.5125f),float2(.59f,.32f));
        float gust=clamp(field*1.62f,-1.f,1.f);
        float weight=fade*clear*(1.f-seaBlend)*smoothstep(.025f,.19f,toSun.y);
        float reflectedSky=1.f-smoothstep(.24f,.82f,incidence);
        // Wind changes the width of the reflected lobe even under a cloud.
        // Keep the ambient return independent of direct-beam visibility.
        float sunOpen=saturate(1.f-surfaceShadow);
        float exposure=.145f*sunOpen+gust*(.16f+.135f*reflectedSky);
        exposure=clamp(exposure,-.31f,.40f);
        // At higher incidence the path into dark ocean water grows relative
        // to the reflected sky. Protect whitewater and the solar glints.
        float bodyShare=smoothstep(.018f,.54f,incidence);
        float deepResponse=clear*smoothstep(.13f,.51f,toSun.y)*(1.f-seaBlend)
            *smoothstep(2.5f,11.f,travel)*(1.f-smoothstep(320.f,1250.f,travel));
        float intact=1.f-smoothstep(.22f,.72f,brightness);
        float chroma=saturate((radiance.b-radiance.r)/max(.025f,brightness)*2.5f);
        float attenuation=deepResponse*intact*chroma*(.36f+.64f*bodyShare);
        radiance*=exp2(attenuation*float3(-.45f,-.076f,.034f));
        radiance.g+=attenuation*bodyShare*(1.f-surfaceShadow)*.008f;
        // Suppress the modulation in the brightest foam and specular cores.
        radiance*=1.f+weight*(1.f-smoothstep(.36f,1.15f,brightness))*exposure*float3(.88f,1.04f,1.f);
    })NOISENEW"},
    {R"NOISEOLD(    [branch] if(cloudRegimeDebugParams.y>=11.0f)
        sceneColor=ApplyMetricTowerSurfaceSun(sceneColor,input.uv,hardwareDepth,skyRay,seaRange,seaBlend,opticalSeaDistance);)NOISEOLD", R"NOISENEW(    float farSeaShadow=0.f;
    [branch] if(cloudRegimeDebugParams.y>=11.0f)
        sceneColor=ApplyMetricTowerSurfaceSun(sceneColor,input.uv,hardwareDepth,skyRay,seaRange,seaBlend,opticalSeaDistance,farSeaShadow);
    // The light field is projected on the water, below the air column.
    // Do not stamp its shadow into reflected sky or in-scattered light.
    sceneColor=max(0.f,sceneColor-aerialBeamRGB*seaBlend*farSeaShadow);)NOISENEW"},
    {R"NOISEOLD(    float sumDistance = 0, sumSun = 0, sumDensity = 0, weight = 0;)NOISEOLD", R"NOISENEW(    float sumDistance = 0, sumSun = 0, sumDensity = 0, weight = 0;
    float dischargeEnergy=0.f;)NOISENEW"},
    {R"NOISEOLD(        color += (lighting+emissionSource)*contribution;)NOISEOLD", R"NOISENEW(        color += (lighting+emissionSource)*contribution;
        // Only the ray's visible lightning radiance invalidates its history.
        dischargeEnergy+=dot(emissionSource,float3(.2126f,.7152f,.0722f))*contribution;)NOISENEW"},
    {R"NOISEOLD(    optics.metadata = float4(cloudGuide,1.0f,1.0f);)NOISEOLD", R"NOISENEW(    // Participation 2 is valid for display but transient for reprojection.
    optics.metadata = float4(cloudGuide,1.f,dischargeEnergy>.0001f ? 2.f : 1.f);)NOISENEW"},
    {R"NOISEOLD(        result.metadata=float4(guide,1.f,1.f);)NOISEOLD", R"NOISENEW(        result.metadata=float4(guide,1.f,max(result.metadata.w,1.f));)NOISENEW"},
    {R"NOISEOLD(    float crown=.42f+.22f*updraft+.075f*growth;
    float headX=-.17f+.105f*branchSeed;)NOISEOLD", R"NOISENEW(    // Persistent variations at the scale of whole thermals. Keep all
    // supports inside the existing conservative bank box for views and sun.
    float lift=smoothstep(.14f,.90f,updraft*.78f+growth*.36f);
    float twin=smoothstep(.28f,.86f,frac(seed*39.67f+.35f));
    float dry=1.f-smoothstep(.21f,.72f,growth);
    float crown=.315f+.38f*lift+.048f*exposure;
    float headX=lerp(-.194f,-.013f,branchSeed)-.037f*twin;
    float width=lerp(.69f,1.13f,exposure);
    d.y+=side*(branchSeed-.32f)*.083f*knee;
    d.x+=.062f*(.52f-exposure)*knee;
    d.z+=knee*(edge.g-edge.a)*(.075f+.084f*dry);)NOISENEW"},
    {R"NOISEOLD(    float trunk=TowerCumulusLobe(d.x-headX,d.y-.025f*side,d.z-.31f,.201f,.182f,.298f);)NOISEOLD", R"NOISENEW(    float trunk=TowerCumulusLobe(d.x-headX,d.y-.025f*side,d.z-(.14f+.31f*crown),
        .186f*width,.155f+.025f*updraft,.14f+.29f*crown);)NOISENEW"},
    {R"NOISEOLD(    float top=TowerCumulusLobe(d.x-headX+.036f,d.y+.032f*side,d.z-crown,.139f,.133f,.235f);)NOISEOLD", R"NOISENEW(    float top=TowerCumulusLobe(d.x-headX+.028f,d.y+.032f*side,d.z-crown,
        .139f*width,.102f+.038f*exposure,.142f+.096f*lift);)NOISENEW"},
    {R"NOISEOLD(    float arm=TowerCumulusLobe(d.x+.022f,d.y-.137f*side,d.z-.39f,.151f,.122f,.192f+.132f*branchSeed);)NOISEOLD", R"NOISENEW(    float arm=TowerCumulusLobe(d.x+.022f,d.y-.137f*side,d.z-(.20f+.29f*twin),
        .105f+.057f*branchSeed,.104f,.134f+.151f*twin);)NOISENEW"},
    {R"NOISEOLD(    float puff=TowerCumulusLobe(d.x-.257f,d.y+.068f*side,d.z-(.33f+.18f*branchSeed),.102f,.107f,.153f);)NOISEOLD", R"NOISENEW(    float puff=TowerCumulusLobe(d.x-(.209f+.05f*exposure),d.y+.068f*side,
        d.z-(.24f+.28f*twin),.083f+.04f*twin,.106f,.121f+.098f*twin);)NOISENEW"},
    {R"NOISEOLD(    float lip=TowerCumulusLobe(d.x+.27f,d.y+.08f*side,d.z-(crown-.114f),.101f,.096f,.162f);)NOISEOLD", R"NOISENEW(    float lip=TowerCumulusLobe(d.x-headX+.133f,d.y+.08f*side,d.z-(crown-.114f),.107f,.096f,.147f);)NOISENEW"},
    {R"NOISEOLD(    float erode=.63f*(edge.g-edge.a)+.48f*(small.r-small.b)+.22f*(small.g-small.a);)NOISEOLD", R"NOISENEW(    float erode=.72f*(edge.g-edge.a)+.54f*(small.r-small.b)+.28f*(small.g-small.a);
    // Break the long uniform shelf more aggressively under dry convection.
    erode-=dry*.15f*(1.f-knee)+.10f*(1.f-twin)*smoothstep(.09f,.28f,d.x);)NOISENEW"},
    {R"NOISEOLD(    structure=float4(float3(cell.z,development,saturate(height))*body,body);)NOISEOLD", R"NOISENEW(    // Erode the existing support instead of moving the proxy. Vary the
    // entrainment strength with each tower and its resolved, advected folds.
    float dryFold=(1.f-smoothstep(.52f,.90f,wet))*saturate(cloudMaterialShape0.w);
    float thermal=smoothstep(.08f,.58f,baseH);
    float pocket=saturate(.46f-sideFold*.44f-relief*1.35f+erosion*.42f);
    float split=smoothstep(.26f,.76f,pocket)*(.54f+.46f*frac(cell.z*23.71f));
    float erosionBand=1.f-smoothstep(.24f,.93f,body);
    body*=1.f-dryFold*split*(.48f+.50f*thermal)*erosionBand;
    structure=float4(float3(cell.z,development,saturate(height))*body,body);)NOISENEW"},
    {R"NOISEOLD(                light=lerp(light,skyAlongRay,clearPath*extinction);)NOISEOLD", R"NOISENEW(                float sunPath=daylight*lowSun*smoothstep(.68f,.999f,dot(sun,ray));
                float veil=sunPath*(1.f-exp(-distance/11800.f))*.43f*(1.f-.62f*deck);
                float nearHorizon=1.f-smoothstep(.025f,.18f,abs(ray.y));
                float salt=clearPath*(.15f+.33f*nearHorizon)*(1.f-exp(-distance/10100.f));
                float tint=saturate(clearPath*extinction+veil*(1.f-wet));
                light=lerp(light,skyAlongRay,tint+(1.f-tint)*salt);)NOISENEW"},
    {R"NOISEOLD(    float cap=CloudPlumeSummit(x+.153f,z+.032f-.063f*h,h-.56f-.10f*seed,.157f,.129f,.29f,strength,turn);)NOISEOLD", R"NOISENEW(    float buoyancy=frac(seed*31.79f+.18f);
    float separation=frac(seed*12.39f+.39f);
    float trim=.85f*strength*(1.f-.78f*development);
    float topScale=1.f-.48f*trim*(1.f-buoyancy);
    float cap=CloudPlumeSummit(x+.153f,z+.032f-.063f*h,h-.56f-.10f*seed,
        .157f*(1.f-.32f*trim*separation),.129f,.29f*topScale,strength,turn);
    // A dormant thermal collapses into the larger bank below it.
    cap-=trim*(1.f-smoothstep(.06f,.40f,buoyancy))*1.28f;)NOISENEW"},
    {R"NOISEOLD(    float body=max(max(shelf,max(trunk,cap)),max(max(back,roll),max(tail,outer)));)NOISEOLD", R"NOISENEW(    float leanSide=smoothstep(.22f,.90f,separation);
    float flank=trim*leanSide;
    back-=.94f*flank;
    roll-=.88f*trim*(1.f-leanSide);
    outer-=trim*(1.f-buoyancy)*1.28f;
    tail-=.36f*flank;
    float body=max(max(shelf,max(trunk,cap)),max(max(back,roll),max(tail,outer)));)NOISENEW"},
    {R"NOISEOLD(    return (coarse*3.45f+fine*1.90f)*lerp(.17f,1.0f,smoothstep(.02f,.47f,h));)NOISEOLD", R"NOISENEW(    // Make broad lobes carry the shape. Recessions deepen just below
    // the cap, leaving a soft, common condensation floor.
    float opening=smoothstep(.03f,.36f,h);
    float fold=coarse*4.02f+fine*1.68f;
    return (fold-.035f)*lerp(.26f,1.0f,opening);)NOISENEW"},
    {R"NOISEOLD(        float shoulder=CloudPlumeCrown(x+.103f,z-.050f,h-.268f,.091f,.083f,.166f,strength,turn);)NOISEOLD", R"NOISENEW(        float shoulder=CloudPlumeCrown(x+.103f,z-.050f,h-.268f,.091f,.083f,.166f,strength,turn);
        shoulder-=strength*(1.f-draft)*.87f;)NOISENEW"},
    {R"NOISEOLD(        float fold=TowerCumulusLobe(x+.027f,z+.104f,h-.22f,.103f,.084f,.167f);)NOISEOLD", R"NOISENEW(        head-=.83f*strength*smoothstep(.25f,.95f,baseVariation);
        float fold=TowerCumulusLobe(x+.027f,z+.104f,h-.22f,.103f,.084f,.167f);)NOISENEW"},
    {R"NOISEOLD(    interior=max(interior,max(shoulder,max(turret,max(roll,max(peel,forward)))));)NOISEOLD", R"NOISENEW(    float decay=.85f*strength*(1.f-smoothstep(.68f,.94f,development));
    turret-=decay*.92f*(1.f-draft);
    peel-=decay*baseVariation;
    forward-=decay*(1.f-baseVariation);
    interior=max(interior,max(shoulder,max(turret,max(roll,max(peel,forward)))));)NOISENEW"},
    {R"NOISEOLD(        color = lerp(color,airColor * (1.0f-transmittance),amount);)NOISEOLD", R"NOISENEW(        // Loss of detail and solar airlight along each cloud's own
        // camera path. Avoid a uniform overlay in front of the near water.
        float alignment=saturate(dot(lightDirection,ray));
        float aureole=.028f/max(.028f,1.028f-alignment);
        float toward=softSun*aureole*(1.f-smoothstep(.12f,.52f,lightDirection.y));
        float column=lowAir*(1.f-wet)*(1.f-exp(-clearAirPath/5100.f));
        float twilight=toward*column;
        float3 scatterSun=max(fogSunColorIntensity.rgb,0.f);
        float sourcePeak=max(.22f,max(scatterSun.x,max(scatterSun.y,scatterSun.z)));
        float3 sunsetAir=lerp(airColor,scatterSun/sourcePeak,.71f);
        // Keep nearby clouds crisp. Distant layers are seen through
        // increasingly horizontal paths of humid marine air.
        // Directly compare optical paths, not screen height. At a common
        // elevation, separated banks must not share one veil. In clear air
        // progressively blue the far shadows and keep sunlit tops distinct.
        float seaLayer=lowAir*(1.f-smoothstep(.015f,.275f,ray.y));
        float beyond=smoothstep(850.f,5400.f,clearAirPath);
        float veiling=seaLayer*beyond*drySun;
        airColor=lerp(airColor,lerp(airColor,scatterSun/sourcePeak,.25f+.27f*alignment),veiling);
        float heightShare=1.f-smoothstep(.09f,.50f,ray.y);
        float farAir=lowAir*drySun*(.25f+.75f*heightShare);
        float opticalDepth=max(0.f,clearAirPath-1150.f)*.000089f;
        float horizonT=exp2(-opticalDepth*(.82f+.60f*alignment));
        float skyReturn=farAir*(1.f-horizonT);
        float3 airHue=lerp(float3(.72f,.91f,1.13f),float3(1.035f,1.015f,.97f),alignment*alignment);
        airColor*=lerp(float3(1,1,1),airHue,skyReturn);
        amount=1.f-(1.f-amount)*(1.f-.20f*veiling)*(1.f-.76f*skyReturn);
        // Broad underside light is supplied by the marine environment.
        // Work in premultiplied radiance so an empty ray stays empty.
        float lowerFill=drySun*(1.f-pathOpen)*shell*(1.f-horizonT*.42f);
        color+=float3(.031f,.050f,.058f)*lowerFill*(1.f-transmittance);
        color=lerp(color,airColor*(1.f-transmittance),amount);
        color=lerp(color,sunsetAir*(1.f-transmittance),.47f*twilight);)NOISENEW"},
    {R"NOISEOLD(float SeaBankBillow(float3 c,float seed,float growth,float lod))NOISEOLD", R"NOISENEW(// R14. The same advected coordinates feed the near density,
// the distant optical path and their transmission queries.
float VoyageDistrict(float2 pos)
{
    // Reuse the layout interpolation with the rotated wind grid.
    return TowerLayoutRegion((pos.x-.37f)/.226f,(pos.y+.21f)/.22f);
}
float VoyageThermalCeiling(float seed,float development,float wet)
{
    // A decaying thermal spreads out earlier than its growing neighbour.
    // The depth scale is shared by sky radiance and solar transmission.
    float active=frac(seed*39.17f+.357f);
    float rest=frac(seed*61.0625f+.691f);
    float head=smoothstep(.15f,.84f,.69f*active+.39f*rest+.27f*development);
    float dry=(1.f-smoothstep(.37f,.81f,wet))*saturate(cloudMaterialShape0.w);
    return 1.f-dry*(1.f-head)*(.72f-.20f*development);
}
float VoyageCloudSupply(float2 uv,float2 wind,float wet,float coverage)
{
    float2 axis=float2(dot(uv,wind),dot(uv,float2(-wind.y,wind.x)));
    float2 plane=axis*float2(.31f,.54f)+float2(19.75f,-8.15f);
    float broad=VoyageDistrict(plane);
    float2 tilted=float2(.78f*plane.x+.62f*plane.y,.78f*plane.y-.62f*plane.x);
    float curl=VoyageDistrict(tilted*2.21f+float2(8.3f,-4.6f)+.76f*broad);
    // Let wind organise neighbouring thermals into unequal trains.
    // Bend the narrow crosswind filaments in the advected frame. Evaluate
    // exactly the same field on the camera, reflection and sunlight paths.
    float2 ribbons=axis*float2(.62f,1.51f);
    ribbons+=float2(-.81f*broad+.47f*curl,.89f*curl+.30f*broad);
    float edge=VoyageDistrict(ribbons+float2(-2.36f,3.67f));
    float plume=VoyageDistrict(float2(1.49f*tilted.x-.35f*ribbons.y,
                1.58f*ribbons.y+.61f*edge)+float2(14.12f,17.97f));
    // A marine inversion breaks a row of similar clouds into a growing
    // upwind edge and a thin, decaying wake. Vary the length of the clear
    // slots with the same advected, continuous humidity as the sunlight.
    float inlet=VoyageDistrict(float2(ribbons.x*.371f-.35f*edge,
                   1.37f*ribbons.y+.51f*plume-.76f*curl)+float2(32.69f,-18.11f));
    float channel=smoothstep(.29f,.64f,.51f*inlet+.32f*curl+.17f*broad);
    float moisture=.46f*broad+.20f*curl+.20f*edge+.09f*inlet+.05f*plume;
    float threshold=.536f-.243f*(coverage-.50f)+.106f*(.55f-channel);
    float opening=smoothstep(threshold-.115f,threshold+.083f,moisture);
    float age=smoothstep(.24f,.72f,.47f*plume+.32f*edge+.21f*inlet);
    float streamer=smoothstep(.39f,.71f,.74f*edge+.34f*inlet);
    opening*=.43f+.41f*channel+.16f*age;
    opening=max(opening,streamer*(.31f+.42f*channel)*smoothstep(.13f,.55f,broad));
    float strength=(1.f-smoothstep(.40f,.86f,wet))*
        (1.f-smoothstep(.79f,.98f,coverage))*saturate(cloudMaterialShape0.w);
    return lerp(1.f,opening,strength);
}

float SeaBankBillow(float3 c,float seed,float growth,float lod))NOISENEW"},
    {R"NOISEOLD(                float heightScale=(1.13f+.59f*growth+.21f*place.z)*size.w;)NOISEOLD", R"NOISENEW(                float heightScale=(1.13f+.59f*growth+.21f*place.z)*size.w;
                heightScale*=VoyageThermalCeiling(place.z,growth,wet);)NOISENEW"},
    {R"NOISEOLD(    structure=float4(float3(cell.z,development,saturate(height))*body,body);)NOISEOLD", R"NOISENEW(    [branch] if(body>0.f && wet<.86f && weather.coverage<.98f) {
        float supply=VoyageCloudSupply(uv,wind,wet,weather.coverage);
        float shoulder=saturate(.55f+.44f*sideFold-.36f*thermal);
        float tendril=(.34f+.66f*sideFold)*(.7f+.3f*frac(cell.z*31.77f));
        float retreat=(1.f-supply)*(.69f+.44f*thermal+.29f*(1.f-shoulder));
        retreat+=dryFold*(1.f-tendril)*(.051f+.139f*thermal)*(.21f+.79f*split);
        float residual=max(0.f,body-retreat)/max(.18f,1.f-.68f*retreat);
        // Use the same ceiling as the distant column. Dissolve the
        // upper half gently, inside the conservative near-field proxy.
        float ceiling=VoyageThermalCeiling(cell.z,development,wet);
        float edge=saturate(.32f+.73f*sideFold+.46f*relief-.57f*erosion);
        float lift=.173f*(edge-.5f)+.216f*relief;
        float localDraft=frac(83.f*cell.z+.31f);
        float squeeze=smoothstep(.12f,.86f,frac(27.f*cell.z+.73f));
        // Separate the rising and falling halves with shear. Vary the
        // entrainment floor along the advected folds, preserving both the
        // sky and shadow bounds of each original parcel of vapour.
        float feeder=.56f*shoulder+.21f*edge+.23f*localDraft;
        float heightLimit=ceiling+lift-.225f*(1.f-supply)*squeeze;
        float fade=smoothstep(heightLimit-.19f,heightLimit+.117f,baseH);
        float old=1.f-smoothstep(.42f,.84f,ceiling);
        float torn=1.f-smoothstep(.096f,.27f,baseH);
        float humidity=saturate(.42f+.37f*baseDryness+.17f*split+.43f*erosion);
        float carve=smoothstep(.38f,.78f,humidity-.23f*edge);
        float ragged=saturate(.47f*carve+.44f*(1.f-feeder)+.29f*split-.37f*relief);
        float baseCut=.012f+.06f*squeeze+.066f*(1.f-supply)+.193f*ragged;
        float fringe=1.f-smoothstep(baseCut-.084f,baseCut+.132f,baseH);
        float fadeFloor=(.11f+.17f*old)*torn*carve+(.21f+.61f*ragged)*fringe;
        float filteredDry=dryFold*(1.f-smoothstep(.82f,.97f,weather.coverage));
        float abrasion=filteredDry*(.83f*fade+fadeFloor+
                        .37f*old*thermal*carve+.22f*split*shoulder);
        body=max(0.f,min(body,residual)-abrasion)*supply;
        float worn=smoothstep(.20f,.61f,baseH)*smoothstep(.33f,.68f,ragged);
        body*=1.f-filteredDry*saturate(.49f*fade+.48f*fringe+.31f*split+.21f*worn);
        body*=1.f-.19f*filteredDry*(1.f-squeeze)*torn;
    }
    structure=float4(float3(cell.z,development,saturate(height))*body,body);)NOISENEW"},
    {R"NOISEOLD(            // With normalized noise, BankEnvelope ends below 1.91 layer depths.)NOISEOLD", R"NOISENEW(            [branch] if(mass>0.f && wet<.86f && weather.coverage<.98f) {
                float2 sampleUv=cloudOrigin+ray.xz*(lerp(t,next,lobe.z)/scale);
                float supply=VoyageCloudSupply(sampleUv,wind,wet,weather.coverage);
                // An almost empty bank gets optically thin before the
                // neighbouring tower vanishes. Keep the old wet support.
                mass*=supply*supply*(.66f+.34f*supply);
            }
            // With normalized noise, BankEnvelope ends below 1.91 layer depths.)NOISENEW"},
    {R"NOISEOLD(    float shell=max(max(max(trunk,top),max(arm,roll)),max(max(lip,puff),floorLobe*.69f));)NOISEOLD", R"NOISENEW(    float collapse=(1.f-lift)*dry;
    // Shear the dormant side and break the close parallel outline of
    // the trailing rolls, all within the original lobe bounds.
    float tail=smoothstep(.17f,.87f,frac(48.9f*seed+.67f));
    float worn=.68f*dry*(1.f-.63f*lift);
    roll-=worn*(.29f+.84f*tail);
    trunk-=worn*(.71f-.61f*tail);
    float edgeMix=.41f*edge.b+.24f*small.g+.35f*edge.r;
    float hollow=smoothstep(.29f,.72f,.53f*edgeMix+.34f*tail+.13f*exposure);
    float low=1.f-smoothstep(.02f,.25f,h);
    float retire=low*hollow*(.72f+.46f*twin);
    floorLobe-=dry*(.13f+.81f*retire);
    trunk-=dry*retire*.55f;
    roll-=dry*retire*.68f;
    puff-=dry*retire*.46f;
    top-=collapse*(.46f+.42f*branchSeed);
    arm-=dry*(1.f-twin)*.62f;
    puff-=dry*(.22f+.61f*exposure);
    lip-=collapse*.70f;
    floorLobe-=dry*(.23f+.42f*abs(edge.b-edge.g));
    float shell=max(max(max(trunk,top),max(arm,roll)),max(max(lip,puff),floorLobe*.69f));)NOISENEW"},
    {R"NOISEOLD(        slope=(field-float2(.5002f,.5125f))*float2(.100f,.129f);)NOISEOLD", R"NOISENEW(        slope=(field-float2(.5002f,.5125f))*float2(.100f,.129f);
        // The film at the exact horizon is unresolved. Elsewhere sample
        // the projected water footprint with the same transform kernel
        // that evolves the short gravity waves underneath the vessel.
        float2 axis=dot(cloudInterleaveParams.zw,cloudInterleaveParams.zw)>.99f ? cloudInterleaveParams.zw : float2(.6593847f,.7518057f);
        float daylight=smoothstep(-.045f,.18f,sun.y);
        float openness=smoothstep(.022f,.142f,surfaceCosine);
        float wind=saturate(weatherWindParams.z);
        float developing=smoothstep(.12f,.92f,wind);
        float projectedPixel=(2.f*max(.08f*range,viewZ))/max(float(height)*curvatureUpProjectionY.w,1.f);
        float inverseCos=1.f/max(.003f,surfaceCosine);
        float2 intercept=waterXZ;
        // The water mesh and the distant receiver see the same wave.
        // First intersect the mean shell, then offset the hit along the
        // ray. Bound the correction on the back of a rolling crest.
        float2 mainSlope=0.f;
        float mainHeight=0.f,mainCap=0.f,mainWeight=0.f;
        [branch] if(voyageSwell.z>.001f) {
            float2 forward=normalize(axis+float2(.001f,0.f));
            float2 side=float2(-forward.y,forward.x);
            float2 sight=float2(dot(ray.xz,forward),dot(ray.xz,side));
            float2 wavePoint=float2(dot(waterXZ,forward),dot(waterXZ,side));
            float waveLength=max(12.f,voyageSwell.x);
            float k=6.28318531f/waveLength;
            float travel=cameraPositionTime.w*voyageSwell.y*k;
            float spanWave=projectedPixel*sqrt(1.f+dot(sight,sight)*inverseCos*inverseCos);
            float bandwidth=spanWave/waveLength;
            float weight=exp(-2.8f*bandwidth*bandwidth)*(1.f-smoothstep(.16f,.54f,bandwidth));
            float4 first=MetricStormPacket(wavePoint.x*k,wavePoint.y*k,travel,0.f);
            float amplitude=voyageSwell.z*MetricSwellGroup(wavePoint,cameraPositionTime.w);
            float driftRay=amplitude*first.x*surfaceCosine/
                (.036f+surfaceCosine*surfaceCosine);
            wavePoint-=sight*driftRay*weight;
            intercept-=ray.xz*driftRay*weight;
            float4 hit=MetricStormPacket(wavePoint.x*k,wavePoint.y*k,travel,0.f);
            float steepness=amplitude*k*voyageSwell.w;
            mainSlope=-(forward*hit.y+side*hit.z)*(steepness*weight);
            mainWeight=weight*smoothstep(.012f,.196f,steepness);
            mainHeight=hit.x*mainWeight;
            mainCap=hit.w*mainWeight*weight;
        }
        // Radial and tangential gradients are different on the curved
        // surface. Filter across the long footprint without smearing the
        // shorter, usually much better resolved, cross-sight dimension.
        // Differentiate the ray/plane intercept along the actual camera
        // axes. This also works at the nadir and survives roll and zoom.
        float3 filmX=curvatureRightProjectionX.xyz;
        float3 filmY=curvatureUpProjectionY.xyz;
        float2 tangent=ray.xz*inverseCos;
        float2 du=projectedPixel*(filmX.xz+filmX.y*tangent);
        float2 dv=projectedPixel*(filmY.xz+filmY.y*tangent);
        // Long faces carry shorter packets. Their displacement bends
        // each smaller domain gently to hide the otherwise repeating grid.
        float2 fetch=field-float2(.5002f,.5125f);
        float2 site=intercept+43.f*fetch;
        const float deepPeriod=2117.50f,runPeriod=697.25f,chopPeriod=223.625f;
        float4 deepWave=offshoreWaves.SampleGrad(offshoreSampler,
            float3(site/deepPeriod+.5f/256.f,2.f),du/deepPeriod,dv/deepPeriod);
        // The shorter waves ride the displaced long face. Intersect
        // the ray with its height before looking up the shorter band.
        // Bound parallax as the footprint lengthens toward the tangent.
        float waveDepth=surfaceCosine/(.048f+surfaceCosine*surfaceCosine);
        float drive=.33f+.67f*developing;
        float2 broadSite=intercept+21.f*fetch+17.f*deepWave.xy+.36f*mainHeight*axis-
            ray.xz*(waveDepth*drive*deepWave.z*(.84f-.26f*mainWeight));
        float4 running=offshoreWaves.SampleGrad(offshoreSampler,
            float3(broadSite/runPeriod+.5f/256.f,0.f),du/runPeriod,dv/runPeriod);
        float2 shortSite=broadSite+3.61f*running.xy+5.7f*deepWave.xy-
            ray.xz*(waveDepth*drive*running.z*.85f);
        float4 chop=offshoreWaves.SampleGrad(offshoreSampler,
            float3(shortSite/chopPeriod+.5f/256.f,1.f),du/chopPeriod,dv/chopPeriod);
        // The compression fields and face slopes are in exact quadrature.
        // A packet spills on the steep forward side of a compressed head,
        // and goes dark again as the following trough opens.
        float load=.72f*deepWave.w/.347f+.81f*running.w/.741f+.61f*chop.w*1.42f;
        float advance=-dot(axis,running.xy+.76f*chop.xy+.44f*deepWave.xy);
        float pressure=.073f*mainHeight+.049f*mainCap+load+.24f*advance;
        float peak=smoothstep(.095f,.319f,pressure);
        float gain=.37f+.63f*developing;
        float cover=.13f+.59f*developing;
        float active=smoothstep(.09f,.91f,wind)*(.31f+.49f*developing);
        float exposure=saturate(1.f+.78f*load+.19f*mainHeight);
        // Short faces modulate the width of an active front. Keep an
        // averaged contribution once those openings are unresolved.
        float loading=smoothstep(-.12f,.179f,-dot(chop.xy,axis)+.49f*chop.w);
        float crestArea=(.28f+1.29f*loading)*(.65f+.45f*exposure);
        // The same short wind sea continues beyond the hull. The broad
        // orbital displacement carries its crests. Widen the footprint
        // on deformed faces and return to the unresolved mean at distance.
        float shortSpan=sqrt(.5f*(dot(du,du)+dot(dv,dv)));
        float resolveFilm=1.f-smoothstep(.54f,2.13f,shortSpan);
        sunAxis=axis;
        facetWidth=shortSpan;
        float2 shortSlope=0.f;
        float breakers=1.f;
        float4 priorChop=0.f;
        float crossWash=.5f;
        [branch] if(resolveFilm>.0001f) {
            float warp=1.14f+.54f*smoothstep(.04f,.22f,abs(load));
            float2 ride=shortSite+1.61f*chop.xy-
                ray.xz*(waveDepth*drive*chop.z*.74f);
            float4 comb=offshoreFilm.SampleGrad(offshoreSampler,
                float3(ride/181.25f+.5f/256.f,2.f),du*(warp/181.25f),dv*(warp/181.25f));
            float2 filmSite=ride+.91f*comb.xy+.48f*chop.xy;
            float4 film=offshoreFilm.SampleGrad(offshoreSampler,
                float3(filmSite/57.f+.5f/256.f,0.f),du*(warp/57.f),dv*(warp/57.f));
            float2 opening=comb.xy+.73f*film.xy;
            float shortAdvance=-dot(axis,opening);
            float contraction=1.63f*comb.w+.65f*film.w+.23f*shortAdvance;
            // A tightly packed front throws water. The trailing lip
            // follows it by roughly one quarter of a short-wave cycle.
            float front=smoothstep(.016f,.195f,contraction+.143f*load);
            float remnant=smoothstep(-.066f,.14f,shortAdvance-.22f*contraction);
            float turbulence=.86f*front+.36f*remnant+.18f*loading;
            float freshet=lerp(1.f,.23f+1.56f*turbulence,
                1.f-smoothstep(.28f,1.52f,shortSpan));
            breakers=lerp(1.f,freshet,resolveFilm);
            [branch] if(active>.007f) {
                float4 combPast=offshoreFilm.SampleGrad(offshoreSampler,
                    float3(ride/181.25f+.5f/256.f,4.f),du*(warp/181.25f),dv*(warp/181.25f));
                float4 filmPast=offshoreFilm.SampleGrad(offshoreSampler,
                    float3(filmSite/57.f+.5f/256.f,3.f),du*(warp/57.f),dv*(warp/57.f));
                float4 recent=.49f*combPast+.27f*filmPast;
                priorChop=resolveFilm*recent;
                float streak=smoothstep(-.103f,.132f,shortAdvance-.22f*contraction+.28f*recent.y);
                crossWash=lerp(.5f,streak,resolveFilm);
            }
            float strength=(1.f-smoothstep(.063f,.48f,shortSpan))*smoothstep(.02f,.22f,sun.y);
            [branch] if(strength>.0001f) {
                float2 capillary=filmSite+.71f*film.xy+.48f*comb.xy;
                float4 ripple=offshoreFilm.SampleGrad(offshoreSampler,
                    float3(capillary/8.625f+.5f/256.f,1.f),du*(1.39f/8.625f),dv*(1.39f/8.625f));
                filmSlope=-ripple.xy*(.72f*strength*gain);
                float steepReturn=smoothstep(.36f,.79f,surfaceCosine)*
                    (1.f-smoothstep(.073f,.46f,wet))*(1.f-smoothstep(.57f,.97f,wind));
                skyFilm=filmSlope*(steepReturn*resolved);
                // Curvature is the filtered Laplacian of the height
                // band. Under a nearly normal view it bunches the
                // incoming light below ridges. Bound the contrast as
                // individual caustics fall below the projected pixel.
                float lens=clamp(ripple.w*2.84f,-.29f,.39f);
                focusing=steepReturn*strength*lens*(.53f+.62f*gain);
            }
            shortSlope=.42f*comb.xy+.48f*film.xy;
            shortSlope*=resolveFilm*(.84f+.27f*exposure);
        }
        float support=smoothstep(.28f,2.04f,projectedPixel*sqrt(inverseCos));
        // Wind still breaks the surface in darkness. Diffuse sky light,
        // not a disabled wave field, sets the contrast of the moonlit caps.
        float capExposure=lerp(.31f,1.f,daylight);
        whiteFraction=saturate(peak*active*cover*exposure*openness*capExposure*resolved*aerial*
                       lerp(crestArea,1.f,support)*breakers);
        // Past aeration travels more slowly than a phase crest. Each
        // interval is a sample of the same dispersive ocean at its own
        // time, carried here by the drift. The event threshold must be
        // applied separately at each time, before integrating coverage.
        float remember=1.f-smoothstep(2.4f,6.7f,shortSpan);
        remember*=smoothstep(.007f,.074f,active)*smoothstep(.02f,.43f,openness);
        [branch] if(remember>.0001f) {
            float4 deepPrior=offshoreWaves.SampleGrad(offshoreSampler,
                float3(site/deepPeriod+.5f/256.f,4.f),du/deepPeriod,dv/deepPeriod);
            float4 runPrior=offshoreWaves.SampleGrad(offshoreSampler,
                float3(broadSite/runPeriod+.5f/256.f,3.f),du/runPeriod,dv/runPeriod);
            float4 force=.72f*deepPrior+.81f*runPrior+priorChop;
            float4 event=smoothstep(.102f,.312f,force);
            float living=max(event.x,.74f*event.y);
            float cells=dot(event,float4(.13f,.29f,.35f,.23f));
            float released=smoothstep(.005f,.201f,force.x-pressure);
            float lace=(.11f+.52f*crossWash+.48f*living)*cells*(.62f+.46f*released);
            float aged=active*cover*openness*capExposure*resolved*aerial*
                (.31f*living*(.37f+.8f*crossWash)+.49f*lace);
            float tip=.77f*whiteFraction;
            whiteFraction=lerp(whiteFraction,tip+(1.f-tip)*saturate(aged),remember);
        }
        // Offshore the edge of the long crest can also overturn. The
        // pressure of short waves travelling up that face determines
        // where it breaks. In the trough these waves are sheltered.
        float raised=smoothstep(-.32f,.75f,mainHeight+.39f*load);
        float breakingSea=smoothstep(.76f,2.65f,voyageSwell.z)*openness;
        float downpour=smoothstep(.046f,.70f,atmosphereSkyParams3.y);
        float rolled=breakingSea*mainWeight*aerial*resolved;
        float lip=mainCap*(.42f+.86f*raised);
        float windward=dot(mainSlope,axis)+advance*.53f;
        float spilling=smoothstep(-.071f,.19f,windward+load*.59f);
        float caught=smoothstep(-.04f,.21f,load+.28f*advance+.039f*raised);
        float edge=saturate(rolled*lip*(.31f+.56f*spilling)*(.12f+.74f*caught)*
             lerp(.55f,1.16f,crossWash)*lerp(.65f,1.f,daylight));
        float crestBias=(.62f+.73f*raised+.28f*lip)*(.82f+.32f*spilling);
        whiteFraction=saturate(whiteFraction*lerp(1.f,crestBias,rolled));
        whiteFraction+=(1.f-whiteFraction)*edge;
        float2 orbital=deepWave.xy*(.86f-.31f*mainWeight)+
            running.xy*(.91f+.16f*mainHeight)+chop.xy*(.78f+.18f*exposure);
        // The cross sea loses its longer carrier when its shadowed
        // face points away from the sun. Retain the full geometric
        // slope of that carrier in rough water on both sides.
        float2 resolvedSlope=(.61f+.29f*breakingSea)*mainSlope-gain*(orbital+shortSlope);
        // A steep downward view loses the directional sky reflection.
        // Preserve the wider distribution of short wave normals in the
        // sheltered sea. Their footprint is already filtered above.
        float steepView=smoothstep(.24f,.77f,surfaceCosine);
        float lee=steepView*(1.f-smoothstep(.41f,.86f,wind));
        resolvedSlope-=gain*lee*(.41f*shortSlope+.23f*chop.xy);
        float facet=1.f-smoothstep(.31f,.85f,length(resolvedSlope));
        slope*=.57f;
        slope+=resolvedSlope*openness*lerp(.62f,1.f,facet);
        float face=dot(resolvedSlope,sun.xz);
        float facing=clamp(1.71f*face+.54f*dot(resolvedSlope,ray.xz),-.36f,.40f);
        // At night use the hemispheric sky and viewer-facing relief.
        // No below-horizon direct beam is allowed to light a wave.
        float relief=lerp(clamp(.90f*dot(resolvedSlope,ray.xz),-.15f,.16f),facing,daylight);
        // Compressed faces return blue-green water light from a shorter
        // optical path. Receding troughs receive a smaller return. Use
        // actual convergence at the hit and let cap coverage replace it.
        float compression=clamp(1.14f*load+.38f*advance+.064f*mainHeight,-.23f,.29f);
        float fold=clamp(.32f*mainCap+.47f*length(chop.xy)+.21f*length(shortSlope),0.f,.18f);
        float flank=smoothstep(-.092f,.183f,compression+.41f*fold);
        float sunFacing=smoothstep(-.125f,.143f,face);
        float lift=clamp(.92f*compression+.57f*fold,-.12f,.33f);
        float3 returnColor=body*float3(.39f,1.12f,.64f);
        float3 volume=returnColor*(lift*(.46f+.73f*steepView)+.096f*flank*sunFacing);
        // When the view approaches the normal, most of the observed
        // light has travelled through water. On a gentle sea a larger
        // part of that downwelling light penetrates below the surface.
        // Use the small, independently travelling slopes to vary the
        // irradiance, without shifting either the sky or the solar lobe.
        float steep=smoothstep(.51f,.91f,surfaceCosine)*lee;
        float openWeather=(1.f-smoothstep(.025f,.46f,wet))*daylight;
        float throughWater=steep*openWeather;
        float fineLight=clamp(1.93f*dot(filmSlope,sun.xz)-1.25f*dot(shortSlope,sun.xz),-.18f,.23f);
        float foldLight=clamp(1.21f*face+.29f*compression,-.175f,.235f);
        float3 incoming=float3(.47f,1.19f,.78f)*(.186f+fineLight+foldLight);
        incoming+=float3(.41f,1.13f,.92f)*focusing;
        float3 waterRelief=body*(relief*(1.f+.49f*lee)+incoming*throughWater)+volume*(.17f+.83f*daylight);
        // The thin upper section scatters skylight into the viewer's
        // direction. A leeward trough sees less of the sky dome. The
        // same section and surface velocity feed the breaking fraction.
        float back=smoothstep(-.132f,.174f,dot(mainSlope-.47f*orbital,ray.xz));
        float facingSea=smoothstep(-.124f,.127f,dot(resolvedSlope,sun.xz));
        float ridgeLight=raised*raised*(.28f+.52f*back+.33f*facingSea);
        float pocket=(1.f-raised)*(.34f+.58f*(1.f-back));
        float bubble=smoothstep(.006f,.246f,load+.31f*advance)*(.27f+.61f*raised+.36f*lip);
        float3 upLight=max(zenith,.56f*max(fogColor.rgb,0.f));
        float3 diffuse=upLight*float3(.048f,.201f,.154f)*(.82f*ridgeLight+.53f*bubble);
        float3 scatter=(diffuse-.56f*body*pocket)*breakingSea*daylight;
        waterRelief+=scatter*lerp(.32f,1.f,downpour)*mainWeight;
        sea+=waterRelief*(1.f-fresnel)*openness*resolved*aerial;)NOISENEW"},
    {R"NOISEOLD(        float2 orbital=deepWave.xy*(.86f-.31f*mainWeight)+)NOISEOLD", R"NOISENEW(        // Advect the surface of a spill with the same current as the
        // previous pressure samples. The material rides the longer waves.
        // Direction is the world's fixed carrier, independent of live gusts.
        // Evaluate only in resolved patches and return to mean coverage
        // as the along-ray footprint grows beyond individual openings.
        float cellWindow=remember*(1.f-smoothstep(.46f,2.58f,shortSpan));
        float airWindow=cellWindow*smoothstep(.0009f,.019f,whiteFraction);
        [branch] if(airWindow>.0001f) {
            uint nx,ny;
            offshoreCells.GetDimensions(nx,ny);
            [branch] if(nx>0u) {
                float2 held=intercept+6.53f*deepWave.xy+3.21f*running.xy+.83f*chop.xy;
                held-=ray.xz*waveDepth*drive*(deepWave.z*(.84f-.26f*mainWeight)+
                         .81f*running.z+.61f*chop.z);
                held-=axis*(.441f*cameraPositionTime.w);
                float2 crossDir=float2(-axis.y,axis.x);
                float2x2 torn=float2x2(.0137f*axis+.0052f*crossDir,
                                       .0217f*crossDir-.0037f*axis);
                float2x2 creel=float2x2(.076f*axis-.025f*crossDir,
                                        .0308f*crossDir+.011f*axis);
                float2x2 froth=float2x2(.135f*axis+.059f*crossDir,
                                        .127f*crossDir-.095f*axis);
                float4 aeration=offshoreCells.SampleGrad(offshoreSampler,mul(torn,held),
                    mul(torn,du)*1.19f,mul(torn,dv)*1.19f);
                float2 bend=.73f*(aeration.ba-.5f)+.38f*shortSlope;
                float4 traceCells=offshoreCells.SampleGrad(offshoreSampler,mul(creel,held+bend),
                    mul(creel,du)*1.34f,mul(creel,dv)*1.34f);
                float2 slip=.36f*bend+.38f*(traceCells.ba-.5f);
                float4 pores=offshoreCells.SampleGrad(offshoreSampler,mul(froth,held+slip),
                    mul(froth,du)*1.26f,mul(froth,dv)*1.26f);
                float gap=.58f*(aeration.r-.519f)+.42f*(aeration.g-.354f);
                float curl=.41f*(traceCells.r-.519f)+.59f*(traceCells.g-.354f);
                float fine=(.53f*(pores.r-.519f)+.47f*(pores.g-.354f))*
                           (1.f-smoothstep(.18f,.77f,shortSpan));
                float split=.36f*gap+.59f*curl+.63f*fine;
                float core=smoothstep(-.097f,.183f,split+.051f*(crossWash-.5f));
                float rim=smoothstep(.02f,.18f,.56f*curl+.79f*fine-.25f*gap);
                float loadFactor=.22f+1.37f*core+.74f*rim;
                // The oldest films drain. New foam needs more than
                // the crest colour alone to form a dense white cap.
                float area=whiteFraction*loadFactor;
                float tip=saturate(area)*(1.f-.33f*(1.f-core)*(1.f-rim));
                float cloud=saturate(whiteFraction-tip);
                whiteFraction=lerp(whiteFraction,tip,airWindow);
                // A thin scattering tail remains submerged in the gaps.
                float3 subsurface=zenith*float3(.065f,.27f,.29f);
                sea+=max(0.f,subsurface-body)*(cloud*airWindow*.79f);
            }
        }
        float2 orbital=deepWave.xy*(.86f-.31f*mainWeight)+)NOISENEW"},
    {R"NOISEOLD(    sea=lerp(sea,saturate(fogColor.rgb),fogMix*(1.f-.48f*aerial));)NOISEOLD", R"NOISENEW(    // Replace the covered area with an aerated, diffusely reflecting
    // surface. The atmospheric receiver still shades the entire return.
    float3 capLight=lerp(air,zenith,.53f)*float3(.78f,.83f,.86f);
    float3 foamSun=fogSunColorIntensity.rgb*saturate(fogSunColorIntensity.w)*.21f*saturate(sun.y);
    capLight+=foamSun;
    // A diffuse ceiling still lights the white side of a roller. The
    // transmitted direct beam is separately shadowed below. Use the
    // overcast sky only while looking into an illuminated rain path.
    float sprayCover=aerial*smoothstep(.39f,2.18f,voyageSwell.z)*
        smoothstep(.09f,.62f,atmosphereSkyParams3.y)*smoothstep(.015f,.32f,sun.y);
    float3 skyFill=max(zenith,max(cloudAmbientTop.rgb,fogColor.rgb*.86f));
    float3 cloudy=skyFill*float3(1.58f,1.81f,1.84f);
    capLight+=sprayCover*max(cloudy-(capLight-foamSun),0.f);
    float3 foam=max(body,capLight);
    sea=lerp(sea,foam,whiteFraction);
    directWater=lerp(directWater,foam-max(body,capLight-foamSun),whiteFraction);
    // Avoid applying the old flat distance wash at full strength
    // in the clear overlap. Retain it for mist, rain and long paths.
    float clearAir=(1.f-smoothstep(.025f,.49f,wet))*smoothstep(.055f,.34f,sun.y);
    float section=smoothstep(.044f,.20f,surfaceCosine)*(1.f-smoothstep(1800.f,5200.f,range));
    // Under a squall a dark shaft cuts the downwelling diffuse field
    // above the local receiver. This is independent of view length.
    // Limit this path to open water where the mesh gives way to the
    // distant surface. The directional sun path remains separate.
    float rainFloor=smoothstep(.051f,.55f,atmosphereSkyParams3.y)*section*aerial;
    [branch] if(rainFloor>.0001f) {
        float2 bearing=normalize(weatherWindParams.xy+float2(.0001f,0.f));
        float2 heel=MaritimeRainColumn(float3(waterXZ.x,0.f,waterXZ.y),bearing);
        float3 diffuse=max(0.f,sea-directWater);
        float dim=clamp(.54f*(heel.y-1.f)-.12f*(heel.x-1.f),-.26f,.18f);
        sea+=diffuse*(dim*rainFloor);
    }
    float wash=fogMix*(1.f-aerial*(.48f+.24f*clearAir*section));
    sea=lerp(sea,saturate(fogColor.rgb),wash);
    sunPath=aerial*max(0.f,min(sea,(1.f-wash)*directWater));)NOISENEW"},
    {R"NOISEOLD(    return lerp(air,sea,transmittance);)NOISEOLD", R"NOISENEW(    sunPath*=transmittance;
    return lerp(air,sea,transmittance);)NOISENEW"},
    {R"NOISEOLD(float LocalFogCellDensity(float3 p, float active))NOISEOLD",R"NOISENEW(// The same weather integral can run in the transfer pass, on a
// native ray or at the tangent. Floating corner hashes were sensitive
// to contraction in different programs. Agree bit for bit at the
// common nodes before interpolating. Leave the sky fields unchanged.
float MaritimeFogNoise(float2 p, float salt)
{
    int2 ij=(int2)floor(p);
    // Every shared corner receives one reproducible integer key.
    uint2 a0=asuint(ij);
    uint x=0x85ebca77u,y=0x9e3779b9u;
    uint4 q=(a0.x*x+a0.y*y+asuint(salt)*0xc2b2ae3du)+uint4(0u,x,y,x+y);
    q=(q^(q>>16))*0x7feb352du;
    q=(q^(q>>15))*0x846ca68bu;
    q=q^(q>>16);
    float4 nodes=float4(q>>8)*(1.f/16777216.f);
    float2 f=frac(p);
    float a=nodes.x,b=nodes.y,c=nodes.z,d=nodes.w;
    float2 u=f*f*(3.f-2.f*f);
    return lerp(lerp(a,b,u.x),lerp(c,d,u.x),u.y);
}

float LocalFogCellDensity(float3 p, float active))NOISENEW"},
    {R"NOISEOLD(    float broadWarp = Noise2D(fogUv * 0.46f + fogPoint.y * float2(0.17f, -0.13f), 17.3f) - 0.5f;)NOISEOLD",R"NOISENEW(    float broadWarp = MaritimeFogNoise(fogUv * 0.46f + fogPoint.y * float2(0.17f, -0.13f), 17.3f) - 0.5f;)NOISENEW"},
    {R"NOISEOLD(    float sideWarp = Noise2D(fogUv.yx * 0.61f + fogPoint.y * float2(-0.11f, 0.19f), 29.1f) - 0.5f;)NOISEOLD",R"NOISENEW(    float sideWarp = MaritimeFogNoise(fogUv.yx * 0.61f + fogPoint.y * float2(-0.11f, 0.19f), 29.1f) - 0.5f;)NOISENEW"},
    {R"NOISEOLD(    float broad = Noise2D(warpedUv * 0.74f + fogPoint.y * float2(0.21f, -0.16f), 41.7f);)NOISEOLD",R"NOISENEW(    float broad = MaritimeFogNoise(warpedUv * 0.74f + fogPoint.y * float2(0.21f, -0.16f), 41.7f);)NOISENEW"},
    {R"NOISEOLD(    float middle = Noise2D(warpedUv * 1.58f - fogPoint.y * float2(0.16f, 0.23f), 73.4f);)NOISEOLD",R"NOISENEW(    float middle = MaritimeFogNoise(warpedUv * 1.58f - fogPoint.y * float2(0.16f, 0.23f), 73.4f);)NOISENEW"},
    {R"NOISEOLD(    float broadWarp = Noise2D(
        relative * 0.0065f + float2(fogNoiseParams.z * 0.0032f, -fogNoiseParams.z * 0.0021f),)NOISEOLD",R"NOISENEW(    float broadWarp = MaritimeFogNoise(
        relative * 0.0065f + float2(fogNoiseParams.z * 0.0032f, -fogNoiseParams.z * 0.0021f),)NOISENEW"},
    {R"NOISEOLD(    float fineWarp = Noise2D(
        relative * 0.017f - float2(fogNoiseParams.z * 0.0051f, fogNoiseParams.z * 0.0037f),)NOISEOLD",R"NOISENEW(    float fineWarp = MaritimeFogNoise(
        relative * 0.017f - float2(fogNoiseParams.z * 0.0051f, fogNoiseParams.z * 0.0037f),)NOISENEW"},
    {R"NOISEOLD(    float fogJitterNoise = Noise2D(uv * float2(236.0f, 133.0f), 829.7f) - 0.5f;)NOISEOLD",R"NOISENEW(    float fogJitterNoise = MaritimeFogNoise(uv * float2(236.0f, 133.0f), 829.7f) - 0.5f;)NOISENEW"},
    {R"NOISEOLD(        float coarse = Noise2D(
            p.xz * fogNoiseParams.x + flow.xz + p.y * fogNoiseParams.x * float2(1.35f, -1.05f),)NOISEOLD",R"NOISENEW(        float coarse = MaritimeFogNoise(
            p.xz * fogNoiseParams.x + flow.xz + p.y * fogNoiseParams.x * float2(1.35f, -1.05f),)NOISENEW"},
    {R"NOISEOLD(        float fine = Noise2D(
            p.xz * fogNoiseParams.y - flow.xz * 1.8f + p.y * fogNoiseParams.y * float2(-0.82f, 1.28f),)NOISEOLD",R"NOISENEW(        float fine = MaritimeFogNoise(
            p.xz * fogNoiseParams.y - flow.xz * 1.8f + p.y * fogNoiseParams.y * float2(-0.82f, 1.28f),)NOISENEW"},
    {R"NOISEOLD(        float coarse = Noise2D(
            tailP.xz * fogNoiseParams.x + flow.xz + tailP.y * fogNoiseParams.x * float2(1.35f, -1.05f),)NOISEOLD",R"NOISENEW(        float coarse = MaritimeFogNoise(
            tailP.xz * fogNoiseParams.x + flow.xz + tailP.y * fogNoiseParams.x * float2(1.35f, -1.05f),)NOISENEW"},
    {R"NOISEOLD(        float fine = Noise2D(
            tailP.xz * fogNoiseParams.y - flow.xz * 1.8f + tailP.y * fogNoiseParams.y * float2(-0.82f, 1.28f),)NOISEOLD",R"NOISENEW(        float fine = MaritimeFogNoise(
            tailP.xz * fogNoiseParams.y - flow.xz * 1.8f + tailP.y * fogNoiseParams.y * float2(-0.82f, 1.28f),)NOISENEW"},
    {R"NOISEOLD(            float4 hit=MetricStormPacket(wavePoint.x*k,wavePoint.y*k,travel,0.f);)NOISEOLD",R"NOISENEW(            float4 hit=MetricStormPacket(wavePoint.x*k,wavePoint.y*k,travel,0.f);
            // Refine the intersection against the displaced packet. The same
            // along-ray offset places the short-wave fields and the cap.
            // Regularise the derivative on grazing / overturned shoulders.
            float refine=smoothstep(.107f,.34f,surfaceCosine)*smoothstep(.26f,1.25f,amplitude)*weight;
            [branch] if(refine>.0001f) {
                float miss=amplitude*hit.x-driftRay*surfaceCosine;
                float jacobian=surfaceCosine+amplitude*k*weight*dot(hit.yz,sight);
                float guard=.076f+.074f*(1.f-smoothstep(.134f,.383f,surfaceCosine));
                float update=miss*jacobian/(guard*guard+jacobian*jacobian);
                float bound=.362f+2.84f*amplitude;
                update*=refine*rsqrt(1.f+update*update/(bound*bound));
                float2 trial=wavePoint-sight*(update*weight);
                float4 nextHit=MetricStormPacket(trial.x*k,trial.y*k,travel,0.f);
                float residual=amplitude*nextHit.x-(driftRay+update)*surfaceCosine;
                float trust=1.f-smoothstep(.57f,1.30f,abs(residual)/(.008f+abs(miss)));
                hit=lerp(hit,nextHit,trust);
                intercept-=ray.xz*(trust*update*weight);
            })NOISENEW"},
    {R"NOISEOLD(        float2 dv=projectedPixel*(filmY.xz+filmY.y*tangent);)NOISEOLD",R"NOISENEW(        float2 dv=projectedPixel*(filmY.xz+filmY.y*tangent);
        // The lee side projects a larger patch of short waves into a
        // pixel. Carry the differential of this hit into every filtered
        // wave sample. Limit compression near silhouettes as a ray can
        // straddle two crests in one footprint.
        float2 faceTilt=mainSlope/max(.55f,voyageSwell.w);
        float fieldCos=surfaceCosine-dot(faceTilt,ray.xz);
        float jac=fieldCos/(fieldCos*fieldCos+.026f);
        float2 covector=faceTilt*(jac*smoothstep(.11f,.32f,surfaceCosine));
        covector*=rsqrt(1.f+1.33f*dot(covector,covector));
        du+=ray.xz*dot(du,covector);
        dv+=ray.xz*dot(dv,covector);)NOISENEW"},
    {R"NOISEOLD(    float dryFold=(1.f-smoothstep(.52f,.90f,wet))*saturate(cloudMaterialShape0.w);)NOISEOLD",R"NOISENEW(    // A precipitating tower can hide the whole lower bank. Carve its
    // own underside where drier air is drawn up into the falling rain.
    // Stay inside the original lobe, including the light-trace bounds.
    float rainFoot=smoothstep(.23f,.81f,localRain)*(1.f-smoothstep(.059f,.28f,baseH))*
        saturate(cloudMaterialShape0.w);
    [branch] if(body>.0f && rainFoot>.0001f) {
        float y=height*depth/cloudUnifiedGeometry.y;
        float2 shear=uv+wind*(.48f*y+.024f*(sideFold-.5f))+
            lowCloudWindParams.xy*(2.87f/cloudUnifiedGeometry.y);
        float3 st=float3(2.9f*shear.x+1.57f*shear.y,2.22f*y,
                         2.9f*shear.y-1.57f*shear.x);
        st+=float3(.095f*relief,.052f*(baseDryness-.5f),-.091f*erosion);
        float4 w=cloudBaseNoise.SampleLevel(cloudNoiseSampler,st+.37f,max(0.f,lod-.43f));
        float twist=.7f*(w.y-.467f)-.39f*(w.x-.734f);
        float4 roll=cloudDetailNoise.SampleLevel(cloudNoiseSampler,
            // Resolve the smaller roll at the true volume texture pitch
            // (32 cells). The broader field carries it around a lobe.
            st*float3(4.43f,2.72f,4.18f)+.26f*twist+.09f*(w.zwy-.47f),max(0.f,detailLod-1.86f));
        float wake=.89f*(w.z-.477f)+.83f*(w.w-.479f);
        float fibers=1.f-smoothstep(3.14f,5.1f,detailLod);
        float fray=fibers*(.81f*(roll.x-.483f)-.72f*(roll.y-.479f)+
                          .52f*(roll.a-.5f)-.52f*(roll.z-.479f));
        float slot=smoothstep(-.29f,.31f,1.16f*twist+.53f*fray-.41f*wake+
            .58f*(baseDryness-.5f)-.32f*relief);
        float edge=smoothstep(-.45f,.45f,wake+1.04f*fray+.69f*twist+.33f*(sideFold-.5f));
        // The cut and the lit face travel together. Avoid thresholding
        // cloud mass at the edge, where a thin veil can still catch light.
        float bite=smoothstep(.04f,.88f,slot+.12f*(edge-.5f));
        float clearance=.017f+.087f*bite+.051f*fray;
        float underside=1.f-smoothstep(clearance-.059f,clearance+.076f,baseH);
        body*=1.f-rainFoot*underside*(.31f+.66f*bite);
        sideFold=lerp(sideFold,.77f*edge+.23f*slot,rainFoot);
        relief+=rainFoot*(.53f*(edge-.5f)+.32f*twist+.17f*fray);
    }
    float dryFold=(1.f-smoothstep(.52f,.90f,wet))*saturate(cloudMaterialShape0.w);)NOISENEW"},
    {R"NOISEOLD(            ambient*=lerp(1.f,gain,screened);)NOISEOLD",R"NOISENEW(            ambient*=lerp(1.f,gain,screened);
            // Horizon light reaches the windward rolls of a rain tower
            // even when the sun is almost down and fully screened. The
            // upper lobe, clear sky and night keep their original light.
            float wetRim=smoothstep(.21f,.84f,cloudWeather.rain)*
                (1.f-smoothstep(.049f,.277f,shoulder.x))*
                smoothstep(-.057f,.115f,lightDirection.y)*(1.f-saturate(cloudLightDirection.w));
            wetRim*=1.f-smoothstep(.032f,.41f,sunlight);
            float access=smoothstep(.118f,.839f,.70f*shoulder.y+.30f*folds+.089f*slope);
            // Limit the fill from the open horizon under an opaque shelf.
            float heavy=smoothstep(.085f,.44f,lightDirection.y);
            float bounce=max(lerp(.417f,.446f,heavy)*incident,oldLum*.949f);
            float lightScale=lerp(.493f,1.49f,access);
            float3 edgeLight=float3(.93f,1.006f,1.074f)*bounce*lightScale;
            ambient=lerp(ambient,edgeLight,.91f*wetRim);
            multipleLighting*=1.f+.52f*wetRim*(access-.59f);)NOISENEW"},
    {R"NOISEOLD(        body*=1.f-.19f*filteredDry*(1.f-squeeze)*torn;)NOISEOLD",R"NOISENEW(        body*=1.f-.19f*filteredDry*(1.f-squeeze)*torn;
        // Dry ascending air mixes through the flanks before it reaches
        // the core. Form recesses in the density itself so the light ray,
        // view and the reflected view all meet the same mobile boundary.
        float distance2=dot(cameraOffset,cameraOffset);
        float inlet=filteredDry*(1.f-smoothstep(.08f,.55f,localRain))*
            (1.f-smoothstep(1.44e7f,5.76e7f,distance2))*
            (1.f-smoothstep(5.48f,6.94f,detailLod));
        [branch] if(body>0.f && inlet>.0001f) {
            float y=height*depth/cloudUnifiedGeometry.y;
            float2 churn=uv+wind*.21f*y+lowCloudWindParams.xy*(.97f/cloudUnifiedGeometry.y);
            float3 p=float3(3.55f*churn.x-1.36f*churn.y,3.02f*y,
                           3.55f*churn.y+1.36f*churn.x);
            p+=float3(.066f*(sideFold-.5f),-.047f*erosion,.071f*relief);
            // The light kernel is sized for the 256-sample layout field.
            // These three-dimensional volumes have their own voxel spans.
            // Keep a screen-space floor as well as the integration filter.
            float2 travel=abs(cameraOffset);
            float distance=length(travel);
            float footprint3D=max(1.f,distance*(.00472f*246.f/cloudUnifiedGeometry.y));
            float fineMip=log2(footprint3D);
            float wideMip=max(fineMip*.87f,lod-2.36f);
            float4 wide=cloudBaseNoise.SampleLevel(cloudNoiseSampler,p+.08f,wideMip);
            float3 turn=wide.yzw-float3(.467f,.477f,.479f);
            float4 fleck=cloudDetailNoise.SampleLevel(cloudNoiseSampler,
                float3(2.61f,2.89f,2.38f)*p+.26f*turn.zxy,max(fineMip,detailLod-3.88f));
            fleck-=float4(.481f,.478f,.476f,.50f);
            float knot=.76f*turn.x-.79f*turn.z+.48f*turn.y;
            float tuft=.57f*fleck.x+.51f*fleck.w-.42f*fleck.y-.71f*fleck.z;
            float roll=knot+.57f*tuft+.21f*(sideFold-.5f);
            float wave=smoothstep(-.39f,.41f,roll-.41f*(abs(tuft)-.085f));
            float lip=1.f-smoothstep(.38f,1.f,body);
            float cut=inlet*(.21f+.79f*lip);
            float channel=.06f+.26f*(1.f-wave)+.21f*smoothstep(.04f,.46f,-roll);
            float ratio=saturate(1.f-cut*channel);
            float scallop=clamp(.31f*tuft+.13f*turn.y,-.18f,.18f);
            ratio*=saturate(1.f+inlet*scallop);
            body=max(0.f,body*ratio-cut*saturate(.073f-.43f*roll)*(.57f+.43f*thermal));
            relief+=inlet*(.34f*(wave-.5f)+.32f*tuft);
            sideFold=lerp(sideFold,.28f*sideFold+.72f*wave,inlet);
        })NOISENEW"},
    {R"NOISEOLD(            multipleLighting*=1.f+.52f*wetRim*(access-.59f);)NOISEOLD",R"NOISENEW(            multipleLighting*=1.f+.52f*wetRim*(access-.59f);
            // Limit the diffuse sky reaching the shaded sides of the
            // flutes. The lit rim stays coupled to the filtered density.
            float flute=daylight*(1.f-smoothstep(.08f,.51f,cloudWeather.rainOrFog));
            float side=saturate(.40f*shoulder.y+.60f*folds+.07f*slope);
            float depthTone=2.f*side-1.f;
            float pale=flute*smoothstep(.014f,.51f,sunlight);
            directLighting*=1.f+pale*(.19f*depthTone-.052f);
            multipleLighting*=1.f+pale*(.18f*depthTone-.037f);
            float shoulderAO=1.f-smoothstep(.40f,.94f,sunlight);
            ambient*=1.f+flute*(.42f*depthTone-.029f)*shoulderAO;
            multipleLighting*=1.f+flute*(.27f*depthTone-.079f)*shoulderAO;)NOISENEW"},
    {R"NOISEOLD(    float facetWidth=4.f;)NOISEOLD",R"NOISENEW(    float facetWidth=4.f;
    float stress=0.f,ruffles=0.f;)NOISENEW"},
    {R"NOISEOLD(        float gain=.37f+.63f*developing;)NOISEOLD",R"NOISENEW(        float gain=.37f+.63f*developing;
        // Wind leaves alternating patches of rippled and sheltered
        // water. Both rolls travel in ocean space with the broad fetch.
        // The material drift and phase do not depend on eye position.
        ruffles=daylight*openness*smoothstep(.13f,.59f,wind)*
            (1.f-smoothstep(.16f,.66f,wet))*(1.f-smoothstep(2.f,8.1f,projectedPixel));
        [branch] if(ruffles>.0001f) {
            float2 streaks=waterXZ-cameraPositionTime.w*float2(5.43f,2.87f)+
                18.f*fetch+8.6f*deepWave.xy;
            float2 uv=float2(dot(streaks,float2(.64f,.77f))/6664.f,
                             dot(streaks,float2(-.77f,.64f))/3037.f);
            float band=max(.0f,log2(max(1.f,span*(256.f/3037.f))));
            float2 gust=cloudPlaneNoise.SampleLevel(cloudNoiseSampler,uv,band).zw-
                        float2(.5002f,.5125f);
            float windage=.75f*fetch.x-.47f*fetch.y+.59f*gust.x-.51f*gust.y;
            float leeFace=dot(axis,deepWave.xy+.83f*running.xy);
            float combine=1.24f*windage-.94f*leeFace+.93f*load;
            stress=ruffles*combine*rsqrt(1.f+1.67f*combine*combine);
        })NOISENEW"},
    {R"NOISEOLD(                filmSlope=-ripple.xy*(.72f*strength*gain);)NOISEOLD",R"NOISENEW(                filmSlope=-ripple.xy*(.72f*strength*gain);
                filmSlope*=(1.f+.97f*stress+.18f*ruffles);)NOISENEW"},
    {R"NOISEOLD(            shortSlope*=resolveFilm*(.84f+.27f*exposure);)NOISEOLD",R"NOISENEW(            shortSlope*=resolveFilm*(.84f+.27f*exposure);
            // Preserve the fine end of the resolved spectrum on the
            // exposed side. Subtract the local average so this does not
            // tilt the face twice or imprint an artificial ripple.
            [branch] if(ruffles*resolveFilm>.0001f) {
                float2 guide=offshoreFilm.SampleGrad(offshoreSampler,
                    float3(filmSite/57.f+.5f/256.f,0.f),
                    du*(4.37f/57.f),dv*(4.37f/57.f)).xy;
                float2 shortEnd=film.xy-guide;
                float sharp=smoothstep(.042f,.256f,shortSpan)*
                    (1.f-smoothstep(.59f,1.61f,shortSpan));
                shortSlope+=shortEnd*(sharp*ruffles*(.49f+.21f*front));
                shortSlope*=1.f+stress*.86f;
            })NOISENEW"},
    {R"NOISEOLD(        resolvedSlope-=gain*lee*(.41f*shortSlope+.23f*chop.xy);)NOISEOLD",R"NOISENEW(        resolvedSlope-=gain*lee*(.41f*shortSlope+.23f*chop.xy);
        resolvedSlope-=gain*(.62f*stress*chop.xy+.16f*stress*running.xy);)NOISENEW"},
    {R"NOISEOLD(        float2 sigma=sqrt(sx*sx*float2(1.f,.622f)+unresolved*float2(.0053f,.0021f));)NOISEOLD",R"NOISENEW(        float2 sigma=sqrt(sx*sx*float2(1.f,.622f)+unresolved*float2(.0053f,.0021f));
        // Reciprocal area in both lobes accounts for the change of
        // spread. No light is added by the variation in wind stress.
        sigma*=1.f+stress*float2(.52f,.68f);)NOISENEW"},
    {R"NOISEOLD(        float crossWash=.5f;)NOISEOLD",R"NOISENEW(        float crossWash=.5f;
        float smallCap=0.f;
        // In a partial sea, only the fastest, steepest tips entrain air.
        // A low uniform white fraction would act as a diffuse tint across
        // the entire face. Group it into isolated events before filtration.
        float partial=smoothstep(.094f,.292f,wind)*(1.f-smoothstep(.51f,.79f,wind));
        partial*=(1.f-smoothstep(.18f,.63f,wet))*(1.f-smoothstep(.52f,2.21f,shortSpan));
        float agitation=smoothstep(.146f,.56f,wind);
        float inception=.393f-.143f*agitation;
        float exposureScale=smoothstep(.11f,.326f,wind);)NOISENEW"},
    {R"NOISEOLD(            float contraction=1.63f*comb.w+.65f*film.w+.23f*shortAdvance;)NOISEOLD",R"NOISENEW(            float contraction=1.63f*comb.w+.65f*film.w+.23f*shortAdvance;
            float cusp=.92f*pressure+.65f*contraction+.111f*shortAdvance;
            float windLip=smoothstep(-.114f,.223f,advance+.68f*shortAdvance+.75f*contraction);
            // Breaking peaks where the leading side of the short wave
            // buckles. A narrow central lip joins loose coarser fragments.
            float pinch=1.f-smoothstep(.012f,.162f,abs(shortAdvance-.116f+.28f*advance));
            float cutIn=cusp+.038f*(pinch-.42f)+.21f*(film.w-.27f*comb.w);
            float overturn=smoothstep(inception-.027f,inception+.108f,cutIn);
            smallCap=overturn*(.39f+.57f*windLip)*(.65f+.51f*pinch)*exposureScale*resolveFilm;)NOISENEW"},
    {R"NOISEOLD(            whiteFraction=lerp(whiteFraction,tip+(1.f-tip)*saturate(aged),remember);)NOISEOLD",R"NOISENEW(            whiteFraction=lerp(whiteFraction,tip+(1.f-tip)*saturate(aged),remember);
            // This older froth has travelled with the water. Most of the
            // earlier events are gone before the next crest arrives.
            float4 streak=smoothstep(inception-.078f,inception+.071f,force);
            float faded=dot(streak,float4(.21f,.17f,.09f,.04f))*
                        (.26f+.76f*crossWash)*exposureScale;
            float burst=smallCap+(1.f-smallCap)*faded*remember*1.28f;
            float spray=burst*openness*capExposure*resolved*aerial;
            whiteFraction=saturate(whiteFraction+partial*(spray-.83f*whiteFraction));)NOISENEW"},
    {R"NOISEOLD(                float tip=saturate(area)*(1.f-.33f*(1.f-core)*(1.f-rim));)NOISEOLD",R"NOISENEW(                float tip=saturate(area)*(1.f-.33f*(1.f-core)*(1.f-rim));
                // At low wind a rare isolated breaker can fragment before
                // the body has time to cover its whole pixel. Keep subpixel
                // gaps and the draining rim, even when a crest is very bright.
                float refill=smoothstep(-.179f,.157f,
                    1.31f*fine-.68f*curl+.52f*gap+.151f*(crossWash-.5f));
                float smallArea=whiteFraction*(.78f+.48f*core+.48f*rim)*
                    (.53f+.82f*refill);
                float bubbles=smallArea*rsqrt(1.f+1.16f*smallArea*smallArea);
                tip=lerp(tip,bubbles,partial);)NOISENEW"},
    {R"NOISEOLD(                // Leave mixed silhouettes and solid pixels inside the cloud
                // on the native path. Valid cache entries always hold the
                // whole sky integral and can safely filter with one another.
                if(furthest==1.0f) return output;)NOISEOLD",R"NOISENEW(                // A distant opaque sea next to empty depth can still be
                // behind the entire cloud column. Use the nearest opaque
                // depth in the conservative whole-block test below. Leave
                // foreground silhouettes and interrupted rays on native
                // pixels. The depth and colour of the sea stay full-size.
                bool distantSea=cameraPositionTime.y>82.f && cloudHighDistanceControls.w>0.f &&
                    cloudBrushDomain.w<.5f && cloudVariant.x<-.5f &&
                    max(atmosphereCutMeta.x,atmosphereCutMeta.y)<.5f &&
                    max(beamCloudEndIntensity.w,beamCloudPreviousEndIntensity.w)<=0.f;
                if(furthest==1.0f && !distantSea)return output;)NOISENEW"},
    {R"NOISEOLD(        float2 stablePosition=nativePosition/cloudVolumeReconstructionParams.x-.5f;)NOISEOLD",R"NOISENEW(        float2 stablePosition=nativePosition/cloudVolumeReconstructionParams.x-.5f;
        // At the outermost subpixel the other half of the footprint
        // falls outside the view. Clamp the integration support for
        // complete aerial rays; do not extend a silhouette or a cut.
        bool exterior=completeRay && cameraPositionTime.y>82.f && cloudHighDistanceControls.w>0.f &&
            cloudBrushDomain.w<.5f && cloudVariant.x<-.5f &&
            cloudVolumeReconstructionParams.x==2.f && width>2 && height>2 &&
            CloudVisibilityBudgetEnabled() && max(atmosphereCutMeta.x,atmosphereCutMeta.y)<.5f &&
            max(beamCloudEndIntensity.w,beamCloudPreviousEndIntensity.w)<=0.f;
        float2 lastCentre=max(0.f,float2(width,height)-1.002f);)NOISENEW"},
    {R"NOISEOLD(            stableBlocksValid=all(first>=0)&&all(last<int2(width,height));)NOISEOLD",R"NOISENEW(            if(exterior) {
                first=max(int2(0,0),first);
                last=min(last,int2(width,height)-1);
            }
            stableBlocksValid=all(first>=0)&&all(last<int2(width,height));)NOISENEW"},
    {R"NOISEOLD(        float2 samplePosition = stablePosition-CloudCurrentSubpixelJitter();)NOISEOLD",R"NOISENEW(        float2 samplePosition = stablePosition-CloudCurrentSubpixelJitter();
        if(exterior)samplePosition=clamp(samplePosition,0.f,lastCentre);)NOISENEW"},
    {R"NOISEOLD(        float facet=1.f-smoothstep(.31f,.85f,length(resolvedSlope));)NOISEOLD",R"NOISENEW(        // A wide footprint still resolves the weather side of a short
        // gravity wave. Isolate that octave in the same moving spectrum
        // rather than increasing the underlying displacement.
        float catchWind=ruffles*steepView*smoothstep(.18f,.89f,shortSpan)*
            (1.f-smoothstep(2.18f,5.47f,shortSpan));
        [branch] if(catchWind>.0001f) {
            float2 low=offshoreWaves.SampleGrad(offshoreSampler,
                float3(shortSite/chopPeriod+.5f/256.f,1.f),
                du*(4.27f/chopPeriod),dv*(4.27f/chopPeriod)).xy;
            float exposureMask=saturate(.54f+stress+.39f*loading+.47f*load);
            float2 lipSlope=chop.xy-low;
            resolvedSlope-=gain*catchWind*(.68f+1.06f*exposureMask)*lipSlope;
        }
        float facet=1.f-smoothstep(.31f,.85f,length(resolvedSlope));)NOISENEW"},
    {R"NOISEOLD(        float3 waterRelief=body*(relief*(1.f+.49f*lee)+incoming*throughWater)+volume*(.17f+.83f*daylight);)NOISEOLD",R"NOISENEW(        float3 waterRelief=body*(relief*(1.f+.49f*lee)+incoming*throughWater)+volume*(.17f+.83f*daylight);
        // The direct slope determines the sky seen by a facet. Reduce
        // the broad coloured contrast through water under a short fetch.
        // Keep irradiance from neighbouring facets small and correlated
        // with the breaking face, including on the shadow side.
        float glancing=dot(resolvedSlope,ray.xz);
        float coherent=dot(chop.xy+shortSlope,sun.xz+.35f*ray.xz);
        float beamFace=clamp(.56f*face+.34f*glancing-.49f*coherent,-.24f,.27f);
        float3 transmittedBody=body*(beamFace+.56f*incoming*throughWater)+.59f*volume;
        waterRelief=lerp(waterRelief,transmittedBody,.79f*steep*openWeather);)NOISENEW"},
    {R"NOISEOLD(    sea+=(reflection-body)*changeOfSky;)NOISEOLD",R"NOISENEW(    sea+=(reflection-body)*changeOfSky;
    // Gather the actual sky gradient in the reflected direction,
    // evaluated at the water. Its broad daylight aureole is distinct
    // from the solar disc integrated below. Keep clouds attenuating it.
    float seeSky=smoothstep(.31f,.83f,surfaceCosine)*smoothstep(.071f,.35f,sun.y)*
        (1.f-smoothstep(.03f,.44f,wet))*aerial*resolved;
    [branch] if(seeSky>.0001f) {
        float3 facetRay=reflect(ray,normalize(float3(mirrorSlope.x,1.f,mirrorSlope.y)));
        float viewSupport=smoothstep(.03f,.23f,facetRay.y);
        float3 rayColour=EvaluateAtmosphericSkyCore(facetRay,
            atmosphereSkyParams0,atmosphereSkyParams1,atmosphereSkyParams2,atmosphereSkyParams3,
            nightSkyParams.w,fogSunDirection.xyz,fogSunColorIntensity.rgb,
            paletteHorizonTint.rgb,paletteSunsetTint.rgb,paletteNightTint.rgb,paletteSunTint.rgb);
        float3 deltaSky=(max(0.f,rayColour)*.93f-reflection)*(seeSky*viewSupport);
        reflection+=deltaSky;
        sea+=deltaSky*skyReturn;
    })NOISENEW"},
    {R"NOISEOLD(        whiteFraction+=(1.f-whiteFraction)*edge;)NOISEOLD",R"NOISENEW(        whiteFraction+=(1.f-whiteFraction)*edge;
        // Follow the compression of a whole running crest. The long
        // waves load it, the wind-facing slope locates its narrow lip
        // and the faster chop breaks holes along the spill. Pressure and
        // tangent use the same displaced address as the wave normal.
        float largeBreak=smoothstep(.17f,.41f,wind)*daylight*resolved*aerial*
            openness*(1.f-smoothstep(3.82f,9.62f,shortSpan));
        [branch] if(largeBreak>.0001f) {
            float forceBand=smoothstep(.27f,.92f,wind);
            float converging=.61f*deepWave.w/.347f+.91f*running.w/.741f+
                .18f*chop.w*1.42f+.059f*advance;
            float riding=-dot(.32f*deepWave.xy+running.xy+.095f*chop.xy,axis);
            float threshold=.232f-.108f*forceBand-.027f*mainCap-.014f*stress;
            float group=smoothstep(threshold-.051f,threshold+.074f,converging);
            float slip=riding-.020f-.013f*forceBand;
            float spanAlong=dot(du,axis)*dot(du,axis)+dot(dv,axis)*dot(dv,axis);
            // Integrate the advancing strip across this pixel, preserving
            // area when the strip itself is narrower than a pixel.
            float width0=.018f+.006f*forceBand;
            float inv=rsqrt(width0*width0+.000289f*(.79f*spanAlong+.21f*shortSpan*shortSpan));
            float front=exp2(-.72134752f*slip*slip*inv*inv)*(width0*inv);
            float spill=group*front*(.66f+.29f*loading+.14f*crossWash);
            float supportArea=largeBreak*smoothstep(.57f,1.95f,shortSpan);
            whiteFraction*=1.f-.31f*supportArea;
            whiteFraction+=(1.f-whiteFraction)*saturate(spill*largeBreak*.73f);
        })NOISENEW"},
    {R"NOISEOLD(    float stress=0.f,ruffles=0.f;)NOISEOLD",R"NOISENEW(    float stress=0.f,ruffles=0.f;
    float2 opticalBand=0.f;)NOISENEW"},
    {R"NOISEOLD(                shortSlope*=1.f+stress*.86f;)NOISEOLD",R"NOISENEW(                shortSlope*=1.f+stress*.86f;
            // Keep the last resolved part of the capillary spectrum in
            // the centre of the reflection. It shares the phase of the
            // underlying slope and becomes a distribution again at range.
            opticalBand=-shortEnd*(.61f*sharp*ruffles*gain);)NOISENEW"},
    {R"NOISEOLD(        [branch] if(catchWind>.0001f) {)NOISEOLD",R"NOISENEW(        float grazingSea=ruffles*smoothstep(.077f,.23f,surfaceCosine)*
            smoothstep(.29f,1.75f,shortSpan)*(1.f-smoothstep(3.78f,8.89f,shortSpan));
        [branch] if(max(catchWind,grazingSea)>.0001f) {)NOISENEW"},
    {R"NOISEOLD(            resolvedSlope-=gain*catchWind*(.68f+1.06f*exposureMask)*lipSlope;)NOISEOLD",R"NOISENEW(            resolvedSlope-=gain*catchWind*(.68f+1.06f*exposureMask)*lipSlope;
            opticalBand-=lipSlope*(gain*grazingSea*(1.31f-.47f*steepView));)NOISENEW"},
    {R"NOISEOLD(        float2 t=offset/center;)NOISEOLD",R"NOISENEW(        // A footprint spanning several metres still resolves the
        // slant of a small wave group. Centre only the specular core
        // on that measured slope. The broader tail accounts for
        // small waves travelling in other directions. Both lobes have
        // unit integral in the tangent plane before Fresnel and masking.
        float returned=smoothstep(.12f,.72f,facetWidth)*
            (1.f-smoothstep(3.81f,8.91f,facetWidth))*ruffles;
        float2 lean=opticalBand*resolved;
        lean*=rsqrt(1.f+15.f*dot(lean,lean));
        float2 shift=float2(dot(lean,sunAxis),dot(lean,float2(-sunAxis.y,sunAxis.x)));
        float2 spread=1.f-returned*lerp(float2(.214f,.161f),float2(.34f,.29f),unresolved);
        center*=spread;
        float2 t=(offset-shift)/center;)NOISENEW"},
    {R"NOISEOLD(    float2 opticalBand=0.f;)NOISEOLD",R"NOISENEW(    float2 opticalBand=0.f;
    float2 leaningSea=0.f;)NOISENEW"},
    {R"NOISEOLD(            opticalBand-=lipSlope*(gain*grazingSea*(1.31f-.47f*steepView));)NOISEOLD",R"NOISENEW(            opticalBand-=lipSlope*(gain*grazingSea*(1.31f-.47f*steepView));
            // The projected footprint on a receding face becomes much
            // longer than it is wide. Resolve the intermediate gravity
            // waves with those same two axes before filtering the last
            // slope distribution. The average wave stays in the normal.
            float rolling=grazingSea*smoothstep(.61f,2.31f,shortSpan);
            [branch] if(rolling>.0001f) {
                float2 meanRise=offshoreWaves.SampleGrad(offshoreSampler,
                    float3(broadSite/runPeriod+.5f/256.f,0.f),
                    du*(4.56f/runPeriod),dv*(4.56f/runPeriod)).xy;
                float2 ridge=(running.xy-meanRise)+.49f*lipSlope;
                float2 bend=(1.55f+.42f*exposureMask-.47f*steepView)*ridge;
                leaningSea=-gain*rolling*bend*rsqrt(1.f+12.5f*dot(bend,bend));
            })NOISENEW"},
    {R"NOISEOLD(        float2 mean=slope*resolved+1.21f*filmSlope;)NOISEOLD",R"NOISENEW(        float2 mean=slope*resolved+1.21f*filmSlope;
        mean+=leaningSea*resolved;)NOISENEW"},
    {R"NOISEOLD(        float2 t=(offset-shift)/center;)NOISEOLD",R"NOISENEW(        float sharpReturn=returned*smoothstep(.75f,2.46f,facetWidth);
        center*=1.f-sharpReturn*float2(.15f,.092f);
        shoulder*=1.f-.19f*sharpReturn;
        float2 t=(offset-shift)/center;)NOISENEW"}
};

inline std::string Source(std::string source) {
    for(const auto& edit : edits) {
        const std::string before(edit.before);
        const auto pos=source.find(before);
        if(pos==std::string::npos || source.find(before,pos+before.size())!=std::string::npos)
            return {};
        source.replace(pos,before.size(),edit.after);
    }
    return source;
}
}

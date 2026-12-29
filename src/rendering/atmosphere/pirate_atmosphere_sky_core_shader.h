#pragma once

// One radiance recipe for the procedural sky and the outer sea's tangent limit.
// Sky radiance stays independent of the cloud-layout helper in this shared source.
inline constexpr const char* kAtmosphereSkyCoreShader = R"ASKY(
// Shared by volume density and the water's approximate cloud reflection.
cbuffer CloudBrushConstants : register(b7)
{
    float4 cloudBrushDomain;
    float4 cloudBrushLayers[8]; // base, depth, has positive paint, has edits
    float4 cloudBrushBounds; // painted min/max height, any paint, approximate natural centre
    float4 cloudBrushMotion; // current cos/sin; frame-delta cos/sin
};
Texture2DArray<float> cloudBrushTexture : register(t32);
Texture2DArray<float4> cloudBrushInkTexture : register(t33);
SamplerState cloudBrushSampler : register(s15);
float CloudBrushLayerAt(float2 worldXZ,int layer)
{
    [branch] if(cloudBrushDomain.w<.5f||cloudBrushLayers[layer].w<.5f)return 0.0f;
    float2 centre=cloudBrushDomain.xy+.5f/cloudBrushDomain.z;
    float2 delta=worldXZ-centre;
    worldXZ=centre+float2(cloudBrushMotion.x*delta.x+cloudBrushMotion.y*delta.y,
        -cloudBrushMotion.y*delta.x+cloudBrushMotion.x*delta.y);
    float2 uv=(worldXZ-cloudBrushDomain.xy)*cloudBrushDomain.z;
    [branch] if(any(uv<0.0f)||any(uv>=1.0f))return 0.0f;
    return clamp(cloudBrushTexture.SampleLevel(cloudBrushSampler,float3(uv,(float)layer),0.0f),-1.0f,1.0f);
}
float4 CloudBrushInkAt(float2 worldXZ,int layer)
{
    [branch] if(cloudBrushLayers[layer].z<1.5f)return 0.0f;
    float2 centre=cloudBrushDomain.xy+.5f/cloudBrushDomain.z,delta=worldXZ-centre;
    worldXZ=centre+float2(cloudBrushMotion.x*delta.x+cloudBrushMotion.y*delta.y,
        -cloudBrushMotion.y*delta.x+cloudBrushMotion.x*delta.y);
    float2 uv=(worldXZ-cloudBrushDomain.xy)*cloudBrushDomain.z;
    if(any(uv<0.0f)||any(uv>=1.0f))return 0.0f;
    return cloudBrushInkTexture.SampleLevel(cloudBrushSampler,float3(uv,(float)layer),0.0f);
}
float3 CloudBrushPreviousPoint(float3 world,float2 windDelta)
{
    float2 windPoint=world.xz-windDelta;
    if(cloudBrushDomain.w<.5f||abs(cloudBrushMotion.w)<.0000001f){world.xz=windPoint;return world;}
    float paint=0;
    [loop] for(int layer=0;layer<8;++layer)
    {
        float4 band=cloudBrushLayers[layer];
        if(band.z>.5f&&world.y>band.x&&world.y<band.x+band.y)
            paint=max(paint,CloudBrushLayerAt(world.xz,layer));
    }
    float2 centre=cloudBrushDomain.xy+.5f/cloudBrushDomain.z,delta=world.xz-centre;
    float2 previous=centre+float2(cloudBrushMotion.z*delta.x+cloudBrushMotion.w*delta.y,
        -cloudBrushMotion.w*delta.x+cloudBrushMotion.z*delta.y);
    world.xz=lerp(windPoint,previous,smoothstep(.05f,.8f,paint));return world;
}
float3 EvaluateAtmosphericSkyCore(float3 rayDir,
    float4 atmosphereSkyParams0, float4 atmosphereSkyParams1,
    float4 atmosphereSkyParams2, float4 atmosphereSkyParams3,
    float moonIllumination, float3 skySunDirection, float3 skySunColor,
    float3 paletteHorizonTint, float3 paletteSunsetTint,
    float3 paletteNightTint, float3 paletteSunTint)
{
    float3 baseSky = max(atmosphereSkyParams0.rgb, 0.0f);
    float3 haze = max(atmosphereSkyParams1.rgb, 0.0f);
    float daylight = saturate(atmosphereSkyParams0.a);
    float twilight = saturate(atmosphereSkyParams1.a);
    float cloud = saturate(atmosphereSkyParams2.x);
    float storm = saturate(atmosphereSkyParams2.y);
    float night = saturate(atmosphereSkyParams2.z);
    float lightning = saturate(atmosphereSkyParams2.w);
    float fogAmount = saturate(atmosphereSkyParams3.x);
    float rain = saturate(atmosphereSkyParams3.y);
    float pressure = saturate(atmosphereSkyParams3.w);

    float3 sunDir = normalize(skySunDirection + float3(0.0001f, 0.0001f, 0.0001f));
    float up = saturate(rayDir.y);
    float horizonDepth = exp(-up * lerp(5.8f, 3.4f, fogAmount));

    float3 dayZenith = baseSky * lerp(0.72f, 1.08f, daylight);
    dayZenith *= lerp(float3(0.78f, 0.88f, 1.12f), float3(1.0f, 1.0f, 1.0f), daylight);
    float3 nightZenith = baseSky * float3(0.48f, 0.58f, 0.90f);
    float3 zenith = lerp(dayZenith, nightZenith, night * 0.72f);

    float2 flatRay = normalize(rayDir.xz + float2(0.0001f, 0.0001f));
    float2 flatSun = normalize(sunDir.xz + float2(0.0001f, 0.0001f));
    float sunward = pow(saturate(dot(flatRay, flatSun) * 0.5f + 0.5f), 4.5f);
    float lowSun = twilight * saturate(1.0f - abs(sunDir.y) * 2.8f);
    float3 warmHorizon = lerp(float3(1.00f, 0.48f, 0.17f), float3(1.00f, 0.72f, 0.38f), daylight);
    // The CPU already colors baseSky and haze. Only independent authored
    // endpoints need the matching palette here, including the sea's horizon.
    warmHorizon *= paletteHorizonTint * paletteSunsetTint;
    float3 horizonColor = lerp(haze, warmHorizon, lowSun * sunward * (1.0f - pressure * 0.62f));
    // Daylight haze is intentionally bright, but reusing it after sunset made
    // the open-ocean horizon turn into a broad grey-white band. Deep night has
    // only weak airglow and moon scatter, both kept close to the dark zenith.
    float moonSky = saturate(moonIllumination);
    float3 darkAirglow = max(
        baseSky * float3(0.34f, 0.44f, 0.68f),
        float3(0.005f, 0.009f, 0.022f) * paletteNightTint);
    float3 moonAirglow = max(
        baseSky * float3(0.62f, 0.72f, 0.96f),
        float3(0.016f, 0.026f, 0.052f) * paletteNightTint);
    float3 nightHorizon = lerp(darkAirglow, moonAirglow, moonSky * 0.72f);
    nightHorizon *= 1.0f + fogAmount * 0.10f;
    nightHorizon *= paletteHorizonTint;
    float nightHorizonBlend = smoothstep(0.16f, 0.90f, night);
    horizonColor = lerp(horizonColor, nightHorizon, nightHorizonBlend);

    float3 sky = lerp(zenith, horizonColor, saturate(horizonDepth * (0.78f + twilight * 0.22f)));
    // The lateral air column cools well before the point opposite the sun.
    // Use a spherical lobe so all azimuths meet smoothly at the zenith.
    float duskWindow = smoothstep(-0.18f, -0.055f, sunDir.y) *
        (1.0f - smoothstep(0.09f, 0.34f, sunDir.y));
    float obscuration = max(max(fogAmount, rain), max(storm, pressure));
    float clearAir = (1.0f - smoothstep(0.16f, 0.86f, obscuration)) * (1.0f - lightning);
    float duskAir = duskWindow * clearAir;
    [branch] if (duskAir > 0.0f)
    {
        float facing = dot(rayDir.xz, flatSun);
        float solarSector = smoothstep(0.10f, 0.96f, facing);
        float solarFan = solarSector * solarSector;
        float lowSky = exp(-2.8f * up);
        float3 indigo = float3(0.063f, 0.045f, 0.162f) * paletteNightTint;
        float3 violet = float3(0.165f, 0.084f, 0.213f) * paletteHorizonTint;
        float3 amber = float3(1.00f, 0.365f, 0.095f) * paletteHorizonTint * paletteSunsetTint;
        float3 duskZenith = lerp(zenith, indigo, 0.80f);
        float3 duskHorizon = lerp(violet, amber, solarFan);
        float3 duskSky = lerp(duskZenith, duskHorizon, lowSky);
        sky = lerp(sky, duskSky, duskAir);
    }
    float viewSun = saturate(dot(rayDir, sunDir));
    // Broad daylight airlight beneath the existing tight solar aureole.
    // A 3D scattering angle keeps the transition continuous across the zenith.
    float dayAir = smoothstep(0.12f, 0.40f, sunDir.y) * daylight * clearAir;
    [branch] if (dayAir > 0.0f)
    {
        float forward = smoothstep(-0.18f, 0.93f, dot(rayDir, sunDir));
        float3 blueSky = sky * float3(0.73f, 0.84f, 0.99f);
        float3 sunlitSky = sky + haze * float3(0.26f, 0.23f, 0.18f);
        sky = lerp(sky, lerp(blueSky, sunlitSky, forward * forward), dayAir);
    }
    float sunAboveHorizon = smoothstep(-0.10f, 0.08f, sunDir.y);
    float mieWide = pow(viewSun, lerp(10.0f, 5.0f, fogAmount + pressure * 0.35f));
    float mieShoulder = pow(viewSun, lerp(32.0f, 18.0f, fogAmount));
    float mieCore = pow(viewSun, 110.0f);
    float3 scatterTint = lerp(float3(1.00f, 0.62f, 0.28f) * paletteSunsetTint * paletteSunTint,
        skySunColor, daylight);
    float scatterVisibility = sunAboveHorizon * (1.0f - pressure * 0.72f) * (1.0f - storm * 0.38f);
    sky += scatterTint * (
        mieWide * (0.038f + lowSun * 0.13f + fogAmount * 0.025f) +
        mieShoulder * (0.075f + lowSun * 0.08f) +
        mieCore * 0.14f) * scatterVisibility;

    // Weather pressure removes saturation and contrast before the volume cloud
    // pass, making an approaching front affect even still-clear portions of sky.
    float weatherPressure = saturate(pressure * 0.82f + cloud * 0.12f + rain * 0.16f);
    float skyLuma = dot(sky, float3(0.30f, 0.59f, 0.11f));
    sky = lerp(sky, skyLuma.xxx * float3(0.88f, 0.94f, 1.02f), weatherPressure * 0.34f);
    sky = lerp(sky, haze * (0.58f + lightning * 0.52f), pressure * 0.18f + storm * 0.12f);
    sky += float3(0.58f, 0.72f, 1.0f) * lightning * (0.18f + horizonDepth * 0.14f);
    return sky;
}
)ASKY";

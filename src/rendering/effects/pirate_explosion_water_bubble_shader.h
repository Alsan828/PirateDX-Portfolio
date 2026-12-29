#pragma once

// Near-surface bubble visibility through the opaque sea is an optical
// approximation. The real bubble remains below the real water in simulation.
// Draw only this material without DSV testing; t4 replaces it with strict
// pre-sea solid-depth rejection. t2 proves a water surface lies in front and
// supplies the metre-length of water traversed. This does not refract a scene
// colour buffer or turn the main sea into transparent water.
inline constexpr const char* kExplosionBubbleShader = R"BUBBLE(
cbuffer CameraConstants : register(b0)
{
    matrix world; matrix view; matrix projection; matrix lightViewProjection;
    float4 cameraPositionTime; float4 fogColor; float4 fogParams; float4 volumeFogParams;
    float4 fogSunDirection; float4 fogSunColorIntensity; float4 fogAmbientColor; float4 fogNoiseParams;
    float4 fogShadowParams; float4 fogPhysicalParams; float4 localLightPositionRadius; float4 localLightColorIntensity;
    float4 localLightParams; float4 sceneLightDirection; float4 sceneLightColorIntensity; float4 sceneLightingParams;
    float4 sceneMaterialParams; float4 sceneCloudShadowParams; float4 sceneWindParams; float4 sailAnimParams;
    float4 grassInteractionParams;
};
Texture2D<float> bubbleWaterDepth : register(t2);
Texture2D<float> bubbleSolidDepth : register(t4);
struct PSIn
{
    float4 position : SV_POSITION;
    float4 color : COLOR;
    float viewDepth : TEXCOORD0;
    float3 localPosition : TEXCOORD1;
    float3 worldPosition : TEXCOORD2;
    float4 shadowPosition : TEXCOORD3;
    float2 uv : TEXCOORD4;
    float2 flags : TEXCOORD5;
};
float BubbleViewZ(float deviceDepth)
{
    float denominator = deviceDepth - projection._33;
    return abs(denominator) > .0000001f ? projection._43 / denominator : 10000000.0f;
}
float3 BubbleSafeUnit(float3 value, float3 fallback)
{
    float lengthSquared = dot(value, value);
    return lengthSquared > .0000001f ? value * rsqrt(lengthSquared) : fallback;
}
// Sky cloud noise is evaluated only by the uniform layer-2 branch below.
float BubbleCloudNoise(float3 p)
{
    float3 i = floor(p), f = frac(p);
    f = f * f * (3.0f - 2.0f * f);
    float4 h0 = frac(sin(float4(dot(i,float3(127.1f,311.7f,74.7f)),
        dot(i+float3(1,0,0),float3(127.1f,311.7f,74.7f)),
        dot(i+float3(0,1,0),float3(127.1f,311.7f,74.7f)),
        dot(i+float3(1,1,0),float3(127.1f,311.7f,74.7f)))) * 43758.5453f);
    i.z += 1.0f;
    float4 h1 = frac(sin(float4(dot(i,float3(127.1f,311.7f,74.7f)),
        dot(i+float3(1,0,0),float3(127.1f,311.7f,74.7f)),
        dot(i+float3(0,1,0),float3(127.1f,311.7f,74.7f)),
        dot(i+float3(1,1,0),float3(127.1f,311.7f,74.7f)))) * 43758.5453f);
    return lerp(lerp(lerp(h0.x,h0.y,f.x),lerp(h0.z,h0.w,f.x),f.y),
        lerp(lerp(h1.x,h1.y,f.x),lerp(h1.z,h1.w,f.x),f.y),f.z);
}
// End Sky cloud helper.
float4 PSMain(PSIn input) : SV_TARGET
{
    // Dedicated tag: ordinary mist/streams never enter this shader/depth mode.
    clip(grassInteractionParams.y - 255.5f);
    float depthBelowSurface = grassInteractionParams.z;
    clip(depthBelowSurface + .001f);
    float seed = volumeFogParams.y + (grassInteractionParams.y - 256.0f) * 7.13f;
    float age = max(volumeFogParams.x, 0.0f);
    float2 p = input.uv * 2.0f - 1.0f;
    // Continuous membrane flex, never frame-wise white noise or solid dots.
    float flex = sin(age * 3.1f + seed) * .025f;
    p *= float2(1.0f + flex, 1.0f - flex);
    float radialSquared = dot(p, p);
    float radial = sqrt(max(radialSquared, 0.0f));
    float aa = max(fwidth(radial), .003f);
    float silhouette = 1.0f - smoothstep(1.0f - aa, 1.0f + aa, radial);
    clip(silhouette - .002f);
    float normalZ = sqrt(saturate(1.0f - radialSquared));
    float radiusX = max(length(world[0].xyz), .0001f);
    float radiusY = max(length(world[1].xyz), .0001f);
    float radius = min(radiusX, radiusY);
    float3 right = world[0].xyz / radiusX;
    float3 up = world[1].xyz / radiusY;
    float3 towardEye = BubbleSafeUnit(cameraPositionTime.xyz - input.worldPosition, float3(0,0,-1));
    // Preserve the main vertex shader's existing sea-curvature view depth.
    // Only the small sphere's front offset is transformed as a direction.
    float frontZ = input.viewDepth + mul(float4(towardEye * radius * normalZ, 0.0f), view).z;
    clip(frontZ - .001f);
    float3 n = BubbleSafeUnit(right * p.x + up * p.y + towardEye * normalZ, towardEye);

    uint waterWidth = 1, waterHeight = 1;
    uint solidWidth = 1, solidHeight = 1;
    bubbleWaterDepth.GetDimensions(waterWidth, waterHeight);
    bubbleSolidDepth.GetDimensions(solidWidth, solidHeight);
    float2 screenUv = input.position.xy / float2(max(waterWidth, 1u), max(waterHeight, 1u));
    int2 waterPixel = clamp(int2(input.position.xy), int2(0,0),
        int2(max(waterWidth, 1u) - 1u, max(waterHeight, 1u) - 1u));
    int2 solidPixel = clamp(int2(screenUv * float2(solidWidth, solidHeight)), int2(0,0),
        int2(max(solidWidth, 1u) - 1u, max(solidHeight, 1u) - 1u));
    // Point loads preserve a foreground boat/shore silhouette. Bilinear depth
    // would leak bubbles through a thin hull or shore edge with DSV disabled.
    float seaDevice = bubbleWaterDepth.Load(int3(waterPixel, 0));
    float solidDevice = bubbleSolidDepth.Load(int3(solidPixel, 0));
    if (seaDevice >= 1.0f || seaDevice <= 0.0f) discard;
    float seaZ = BubbleViewZ(seaDevice);
    float solidZ = solidDevice >= 1.0f ? 10000000.0f : BubbleViewZ(solidDevice);
    float bubbleZ = input.viewDepth;
    // There must be a real sea write before this underwater volume, rather
    // than depth 1, a sky ray, or a solid-only copy masquerading as the sea.
    clip(seaZ - .001f);
    clip(bubbleZ - seaZ - .001f);
    clip(solidZ - seaZ - .001f);
    float solidGap = solidZ - frontZ;
    clip(solidGap - .002f);
    float solidFade = smoothstep(.002f, .055f, solidGap);
    float rayScale = length(cameraPositionTime.xyz - input.worldPosition) / max(bubbleZ, .001f);
    float waterPath = max((bubbleZ - seaZ) * rayScale, 0.0f);
    // Grazing views traverse much more water than their vertical depth. These
    // bubbles disappear through water rather than floating over its horizon.
    float3 waterTransmission = exp(-float3(.72f,.31f,.19f) * waterPath);
    float visibility = exp(-waterPath * .25f) * exp(-max(depthBelowSurface, 0.0f) * .10f);

    // Sky entrained-air clouds retain all real sea/solid tests above. Layer 1
    // keeps the original thin membrane below without sampling cloud noise.
    [branch] if (sailAnimParams.w > 1.5f && sailAnimParams.w < 2.5f)
    {
        float3 q = float3(p * .82f, normalZ * .70f) +
            float3(seed * .071f,seed * .113f,seed * .037f) +
            float3(age * .07f,-age * .10f,age * .045f);
        // Unresolved micro-pores converge to their mean at long distance.
        // Continuous derivatives avoid camera-dependent subpixel speckle.
        float footprint = max(length(ddx(q)),length(ddy(q)));
        float broad = lerp(.5f,BubbleCloudNoise(q * 2.3f),
            1.0f-smoothstep(.35f,.95f,footprint * 2.3f));
        float grain = lerp(.5f,BubbleCloudNoise(q * 7.7f + 13.7f),
            1.0f-smoothstep(.20f,.75f,footprint * 7.7f));
        float fine = lerp(.5f,BubbleCloudNoise(q * 19.0f - 5.3f),
            1.0f-smoothstep(.20f,.75f,footprint * 19.0f));
        float edgeRadius = .70f + broad * .19f +
            sin(atan2(p.y,p.x) * 3.0f + seed * .51f) * .065f;
        float envelope = 1.0f - smoothstep(edgeRadius - .22f,edgeRadius + .03f,radial);
        float pores = smoothstep(.67f,.88f,fine) * (1.0f - smoothstep(.22f,.50f,grain));
        float airDensity = envelope * (.32f + broad * .68f) *
            smoothstep(.12f,.68f,grain) * (1.0f - pores * .75f);
        float thickness = 2.0f * radius * normalZ;
        float opticalDepth = airDensity * (.35f + thickness * .80f);
        // Dense micro-air scatters white near the surface, then becomes wet
        // blue-grey with travelled water. No scene-colour refraction is used.
        float3 cloudTransmission = exp(-float3(.10f,.045f,.030f) * waterPath);
        float cloudVisibility = exp(-waterPath * .045f - max(depthBelowSurface,0.0f) * .025f);
        float3 cloudLight = BubbleSafeUnit(sceneLightDirection.xyz,float3(.2f,.8f,.3f));
        float diffuse = .70f + .30f * saturate(dot(n,cloudLight));
        float3 whiteScatter = saturate(float3(.76f,.82f,.81f) * diffuse +
            max(fogAmbientColor.rgb,0.0f) * .20f +
            max(sceneLightColorIntensity.rgb,0.0f) * max(sceneLightColorIntensity.a,0.0f) * .08f);
        whiteScatter *= .83f + grain * .17f;
        float3 cloudColor = lerp(float3(.075f,.20f,.235f),whiteScatter,cloudTransmission);
        cloudColor *= max(sailAnimParams.y,.05f);
        cloudColor = lerp(cloudColor,cloudColor * float3(.64f,.79f,.90f),
            saturate(sceneLightingParams.z) * .38f);
        [branch] if(sceneMaterialParams.w>0)
            cloudColor=lerp(cloudColor,dot(cloudColor,float3(.2126f,.7152f,.0722f))*(.15f+sceneMaterialParams.rgb),
                saturate(sceneMaterialParams.w));
        float cloudFogDistance = max(input.viewDepth-fogParams.x,0.0f) /
            max(fogParams.y-fogParams.x,.001f);
        float cloudFog = (1.0f-exp(-cloudFogDistance * 2.2f)) * saturate(fogParams.z) * saturate(fogParams.w);
        cloudColor = lerp(cloudColor,fogColor.rgb,saturate(cloudFog));
        float cloudAlpha = (1.0f-exp(-opticalDepth * .95f)) * .72f *
            cloudVisibility * solidFade * saturate(grassInteractionParams.w) * max(sailAnimParams.z,.05f);
        cloudAlpha = saturate(cloudAlpha);
        clip(cloudAlpha - .0015f);
        if (sailAnimParams.x > .5f) return float4(1.0f,.02f,.02f,max(cloudAlpha,.65f));
        return float4(saturate(cloudColor),cloudAlpha);
    }
    // End Sky entrained-air branch.

    float ndv = saturate(dot(n, towardEye));
    float fresnel = .0204f + .9796f * pow(1.0f - ndv, 5.0f);
    float outerFilm = smoothstep(.65f - aa, .95f + aa, radial);
    float innerRim = exp(-pow((radial - .72f) / max(.055f, aa), 2.0f));
    float azimuth = atan2(p.y, p.x);
    float arc = .35f + .65f * pow(saturate(.5f + .5f * sin(azimuth + seed * .71f)), 2.0f);
    float membrane = (outerFilm * (.27f + fresnel * .45f) * arc + innerRim * .055f) * silhouette;
    // Only a trace of entrained micro-air occupies the centre. The thin bubble
    // shell remains visibly hollow instead of becoming an opaque white point.
    float mixedAir = (1.0f - smoothstep(.20f, .78f, radial)) * .016f;
    float3 l = BubbleSafeUnit(sceneLightDirection.xyz, float3(.2f,.8f,.3f));
    float3 h = BubbleSafeUnit(l + towardEye, towardEye);
    float highlight = pow(saturate(dot(n, h)), 80.0f) * (.12f + fresnel * .42f);
    float3 ambient = max(fogAmbientColor.rgb, float3(.04f,.06f,.07f));
    float3 sunColor = max(sceneLightColorIntensity.rgb, 0.0f) * max(sceneLightColorIntensity.a, 0.0f);
    float3 deepTint = float3(.055f,.19f,.24f);
    float3 film = ambient * .70f + float3(.20f,.33f,.35f);
    // The opposite dark/bright arcs suggest the membrane's refractive boundary;
    // scene colour is not sampled, so this is not claimed as real refraction.
    film *= .72f + .28f * dot(p, float2(-.55f,.83f));
    film += sunColor * highlight;
    float3 color = lerp(deepTint, film, waterTransmission);
    color *= max(sailAnimParams.y, .05f);
    color = lerp(color, color * float3(.64f,.79f,.90f), saturate(sceneLightingParams.z) * .38f);
    [branch] if(sceneMaterialParams.w>0)
        color=lerp(color,dot(color,float3(.2126f,.7152f,.0722f))*(.15f+sceneMaterialParams.rgb),
            saturate(sceneMaterialParams.w));
    float fogDistance = max(input.viewDepth - fogParams.x, 0.0f) / max(fogParams.y - fogParams.x, .001f);
    float fog = (1.0f - exp(-fogDistance * 2.2f)) * saturate(fogParams.z) * saturate(fogParams.w);
    color = lerp(color, fogColor.rgb, saturate(fog));
    float alpha = saturate((membrane + mixedAir) * visibility * solidFade *
        saturate(grassInteractionParams.w) * max(sailAnimParams.z, .05f));
    clip(alpha - .0015f);
    if (sailAnimParams.x > .5f) return float4(1.0f,.02f,.02f,max(alpha,.65f));
    return float4(saturate(color), alpha);
}
)BUBBLE";

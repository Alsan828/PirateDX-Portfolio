#pragma once

// Explosion-only airborne water. These tags never select ordinary sea, bow,
// deck, swimming or weather particles. The existing mesh VS and read-only
// scene DSV remain authoritative; t2 supplies a metre-scale soft intersection.
namespace ExplosionAirSplashMaterial
{
inline constexpr float kAppearanceTag = 512.0f;
inline constexpr float kAppearanceEnd = 544.0f;
inline constexpr int kVariantCount = 8;
}

// b0 is the ordinary 608-byte mesh payload. grass = life, class/variant,
// strength, phase opacity; sail.w = aeration. Class 0/1/2/3 is bead, ligament,
// fine spray, mist. UVs cover one proxy in [0,1]; its world matrix owns size
// and aspect. Geometry tint/alpha are deliberately not a water-material input.
inline constexpr const char* kExplosionAirSplashShader = R"AIRSPLASH(
cbuffer CameraConstants : register(b0)
{
    matrix world; matrix view; matrix projection; matrix lightViewProjection;
    float4 cameraPositionTime; float4 fogColor; float4 fogParams; float4 volumeFogParams;
    float4 fogSunDirection; float4 fogSunColorIntensity; float4 fogAmbientColor; float4 fogNoiseParams;
    float4 fogShadowParams; float4 fogPhysicalParams; float4 localLightPositionRadius; float4 localLightColorIntensity;
    float4 localLightParams; float4 sceneLightDirection; float4 sceneLightColorIntensity; float4 sceneLightingParams;
    float4 sceneMaterialParams; float4 sceneCloudShadowParams; float4 sceneWindParams; float4 sailAnimParams;
    float4 grassInteractionParams; float4 weatherResolveParams;
};
Texture2D<float> airSplashSolidDepth : register(t2);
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
float3 AirUnit(float3 value, float3 fallback)
{
    float squaredLength = dot(value, value);
    return squaredLength > .0000001f ? value * rsqrt(squaredLength) : fallback;
}
float AirHash(float2 p)
{
    float3 q = frac(float3(p.xyx) * .1031f);
    q += dot(q, q.yzx + 33.33f);
    return frac((q.x + q.y) * q.z);
}
float AirNoise(float2 p)
{
    float2 i = floor(p), f = frac(p);
    f = f * f * (3.0f - 2.0f * f);
    return lerp(lerp(AirHash(i), AirHash(i + float2(1,0)), f.x),
        lerp(AirHash(i + float2(0,1)), AirHash(i + float2(1,1)), f.x), f.y);
}
float AirContact(PSIn input, float radius)
{
    uint width = 1, height = 1;
    airSplashSolidDepth.GetDimensions(width, height);
    int2 pixel = clamp(int2(input.position.xy), int2(0,0),
        int2(max(width, 1u) - 1u, max(height, 1u) - 1u));
    float hardwareDepth = airSplashSolidDepth.Load(int3(pixel, 0));
    if (hardwareDepth >= 1.0f) return 1.0f;
    float denominator = hardwareDepth - projection._33;
    float solidZ = abs(denominator) > .0000001f ? projection._43 / denominator : input.viewDepth;
    return smoothstep(0.0f, clamp(radius * 1.8f, .025f, .14f), solidZ - input.viewDepth);
}
float4 PSMain(PSIn input) : SV_TARGET
{
    float encoded = floor(grassInteractionParams.y + .5f) - 512.0f;
    clip(encoded + .1f);
    clip(31.1f - encoded);
    int waterClass = (int)floor(encoded / 8.0f);
    float variant = fmod(encoded, 8.0f);
    float life = saturate(grassInteractionParams.x);
    float age = max(volumeFogParams.x, 0.0f);
    float seed = volumeFogParams.y + variant * 13.173f;
    float strength = clamp(grassInteractionParams.z, .50f, 1.65f);
    float phaseOpacity = saturate(grassInteractionParams.w);
    float aeration = saturate(sailAnimParams.w);
    // AddUvQuad maps local +Y to uv.y=0. Keep material axes aligned with the
    // world-row/cofactor basis used by the velocity-stretched proxy.
    float2 p = float2(input.uv.x * 2.0f - 1.0f, 1.0f - input.uv.y * 2.0f);
    float2 seedOffset = float2(seed * .071f, seed * .113f);
    float broad = AirNoise(p * 2.8f + seedOffset);
    float fine = AirNoise(p * 8.2f + seedOffset.yx + broad * .45f);
    float3 rowX = world[0].xyz, rowY = world[1].xyz;
    float gx = dot(rowX,rowX), gy = dot(rowY,rowY), gxy = dot(rowX,rowY);
    float mean = (gx + gy) * .5f;
    float delta = sqrt(max((gx - gy) * (gx - gy) * .25f + gxy * gxy, 0.0f));
    float majorRadius = sqrt(max(mean + delta, .00000001f));
    float3 cardCross = cross(rowX,rowY);
    float minorRadius = max(length(cardCross) / majorRadius, .0001f);
    float3 v = AirUnit(cameraPositionTime.xyz - input.worldPosition, float3(0,0,-1));
    float3 front = AirUnit(cardCross, v);
    front *= dot(front, v) < 0.0f ? -1.0f : 1.0f;
    float3 virtualZ = front * minorRadius;
    float orientation = dot(cardCross,front) < 0.0f ? -1.0f : 1.0f;
    // Cofactors handle the stable symmetric speed-stretch matrix, whose two
    // rows can be nonorthogonal. Row lengths alone over-thicken diagonal jets.
    float3 normalX = cross(rowY,virtualZ) * orientation;
    float3 normalY = cross(virtualZ,rowX) * orientation;
    float3 normalZ = cardCross * orientation;
    float3 l = AirUnit(sceneLightDirection.xyz, float3(.2f,.8f,.3f));
    float3 sun = max(sceneLightColorIntensity.rgb, 0.0f) * max(sceneLightColorIntensity.a, 0.0f);
    float3 ambient = max(fogAmbientColor.rgb, 0.0f) * max(fogAmbientColor.a, .12f);
    float contact = AirContact(input, minorRadius);
    float alpha = 0.0f;
    float3 color = 0.0f;

    if (waterClass == 3)
    {
        // A loose suspension of wet micro-droplets. The continuous local
        // advection follows age, never quantized frame time or screen pixels.
        float2 q = p + float2(age * .035f, -age * .045f);
        float cells = AirNoise(q * 3.1f + seedOffset);
        float threads = AirNoise(q * float2(7.6f, 4.7f) + seedOffset.yx);
        float radialSquared = dot(p * float2(.94f, 1.0f), p * float2(.94f, 1.0f));
        float edge = 1.0f - smoothstep(.12f, 1.0f, radialSquared);
        float density = edge * saturate((cells * .65f + threads * .35f - .28f) * 1.75f);
        float opticalDepth = density * strength * (.25f + aeration * .28f);
        float forwardScatter = pow(saturate(dot(-l, v)), 3.2f);
        float silverEdge = pow(saturate(dot(l, v)), 5.0f) * (1.0f - density);
        float3 wetScatter = float3(.75f,.88f,.89f) *
            (ambient * .76f + sun * (.19f + forwardScatter * .58f + silverEdge * .08f));
        color = wetScatter;
        alpha = (1.0f - exp(-opticalDepth)) * .66f;
    }
    else
    {
        float silhouette, roundness;
        float3 n;
        if (waterClass == 1)
        {
            // One narrow ligament. Stable thick beads and narrowing necks
            // lead into the CPU-owned split, without inventing spray births.
            float angle = .5f * atan2(gxy * 2.0f, gx - gy + .00000000000000000001f);
            float2 majorUv = float2(cos(angle),sin(angle));
            float2 minorUv = float2(majorUv.y,-majorUv.x);
            float majorCoord = dot(p,majorUv), minorCoord = dot(p,minorUv);
            float t = saturate(abs(majorCoord));
            float bead = .74f + sin(t * 17.0f + seed * .13f) * .13f + (broad - .5f) * .16f;
            float breakup = smoothstep(.08f, .60f, life);
            float width = lerp(.86f, bead, breakup);
            float across = minorCoord / max(width, .30f);
            float aa = max(fwidth(across), .006f);
            float cap = 1.0f - smoothstep(.88f, 1.0f, t);
            float anisotropy = saturate((majorRadius / minorRadius - 1.0f) * .65f);
            float sphereRound = sqrt(saturate(1.0f - dot(p,p)));
            float sphereEdge = 1.0f - smoothstep(1.0f - aa, 1.0f + aa, dot(p,p));
            float strandEdge = (1.0f - smoothstep(1.0f - aa, 1.0f + aa, abs(across))) * cap;
            silhouette = lerp(sphereEdge,strandEdge,anisotropy);
            roundness = lerp(sphereRound,sqrt(saturate(1.0f - across * across)) * sqrt(cap),anisotropy);
            float3 minorAxis = AirUnit(rowX * minorUv.x + rowY * minorUv.y,front);
            float3 majorAxis = AirUnit(rowX * majorUv.x + rowY * majorUv.y,front);
            float3 beadNormal = AirUnit(normalX * p.x + normalY * p.y + normalZ * sphereRound,front);
            float3 strandNormal = AirUnit(minorAxis * across + majorAxis *
                (sin(majorCoord * 11.0f) * .12f * minorRadius / majorRadius) + front * roundness,front);
            n = AirUnit(lerp(beadNormal,strandNormal,anisotropy),front);
        }
        else
        {
            // Whole beads are round and wet. Fine spray is a slightly ragged
            // small ellipsoid, with no painted multi-drop stamp or bright rod.
            float contour = waterClass == 2 ? 1.0f + (broad - .5f) * .15f : 1.0f;
            float2 q = p / contour;
            float radialSquared = dot(q, q);
            float aa = max(fwidth(radialSquared), .007f);
            silhouette = 1.0f - smoothstep(1.0f - aa, 1.0f + aa, radialSquared);
            roundness = sqrt(saturate(1.0f - radialSquared));
            n = AirUnit(normalX * q.x + normalY * q.y + normalZ * roundness,front);
        }
        clip(silhouette - .002f);
        float ndv = saturate(dot(n, v));
        float fresnel = .0204f + .9796f * pow(1.0f - ndv, 5.0f);
        float path = clamp(minorRadius * 1.8f * roundness, .0015f, .48f);
        float3 absorption = exp(-float3(4.0f, 1.50f, .90f) * path);
        float bubbleClusters = smoothstep(.42f,.76f,broad * .64f + fine * .36f);
        float mixedAir = aeration * (.18f + bubbleClusters * .66f);
        float scatter = 1.0f - exp(-mixedAir * path * 19.0f);
        float diffuse = .28f + .72f * saturate(dot(n, l));
        float3 reflected = reflect(-v, n);
        float skyMix = saturate(reflected.y * .5f + .5f);
        float3 sky = lerp(max(fogColor.rgb,0.0f) * .50f,
            ambient * .92f + sun * .12f, skyMix);
        float3 deepWater = float3(.035f,.15f,.20f) * (ambient * .72f + sun * diffuse * .19f);
        float3 clearWater = float3(.20f,.47f,.51f) * (ambient * .85f + sun * diffuse * .23f);
        color = lerp(deepWater, clearWater, absorption);
        color = lerp(color, sky, fresnel * .82f);
        float3 h = AirUnit(l + v, v);
        float ndh = saturate(dot(n,h));
        // Derivative-broadened highlights remain readable on small droplets
        // without frame-quantized sparkle or a single saturated white pixel.
        float specularPower = lerp(112.0f, 32.0f, saturate(fwidth(ndh) * 6.0f + mixedAir * .25f));
        float highlight = pow(ndh, specularPower) * (.17f + fresnel * .47f);
        float backlight = pow(saturate(dot(-l, v)), 3.0f) * (1.0f - absorption.g) * (1.0f - scatter);
        float3 wetWhite = float3(.83f,.91f,.91f) * (ambient * .73f + sun * diffuse * .37f);
        color = lerp(color, wetWhite, scatter);
        color += sun * (highlight * (1.0f - scatter * .64f) + backlight * .12f);
        float extinction = (1.0f - absorption.g) * .62f + fresnel * .56f + scatter * .62f;
        // Fine spray is allowed to read as individual wet grains, while the
        // centre of a large clear bead stays partly transparent.
        if (waterClass == 2) extinction += .055f + mixedAir * .10f;
        alpha = saturate(extinction) * silhouette;
    }
    color *= max(sailAnimParams.y, .05f);
    color = lerp(color, color * float3(.68f,.79f,.91f), saturate(sceneLightingParams.z) * .34f);
    [branch] if(sceneMaterialParams.w>0)
        color=lerp(color,dot(color,float3(.2126f,.7152f,.0722f))*(.15f+sceneMaterialParams.rgb),
            saturate(sceneMaterialParams.w));
    float fog = saturate((input.viewDepth - fogParams.x) / max(fogParams.y - fogParams.x, .001f)) * saturate(fogParams.z);
    color = lerp(color, fogColor.rgb, fog);
    alpha = saturate(alpha * strength * phaseOpacity * max(sailAnimParams.z, .05f)) * contact;
    clip(alpha - .0015f);
    if (sailAnimParams.x > .5f) return float4(1.0f,.02f,.02f,max(alpha,.75f));
    return float4(max(color, 0.0f), alpha);
}
)AIRSPLASH";

#pragma once

// Composed only into the authored exterior hull pixel shader.
inline constexpr const char* kHullWaterBounceShader = R"(
Texture2D<float4> hullWaterWaveField : register(t13);
cbuffer HullWaterBounce : register(b12)
{
    float4 hullWaveGrid;      // Lower XZ corner, inverse XZ extent.
    float4 hullLightControls; // Reflection strength and height, refraction strength and depth.
    float4 hullReceiver;      // Ship centre XZ, shell UV stern Z and slope.
};

static const float HullAirToWaterIndex = 1.0f / 1.333f;

struct HullWaterRay
{
    float2 landing;
    float3 source;
    float3 waterNormal;
    float3 direction;
    float distance;
    float incidentCosine;
};

bool HullWaterGridContains(float2 uv, float2 border)
{
    return all(uv >= border) && all(uv <= 1.0f - border);
}

// Model the returning wave fronts in the outboard water patch. Their smooth
// curvature field has folds that bend, split and fade as the waves interfere.
float3 HullRippleFolds(float2 projectedXZ, float3 field, float clearance, float footprint)
{
    float time = cameraPositionTime.w;
    float spread = saturate(clearance / max(0.20f, hullLightControls.y));
    // A change in surface tilt sweeps the reflected ray further on high planks.
    float2 p = projectedXZ + (0.65f + 0.43f * clearance) * field.yz +
        field.x * float2(0.19f, -0.14f);
    float2 swell = sin(float2(dot(p, float2(1.17f, 0.61f)), dot(p, float2(-0.72f, 1.53f))) +
        time * float2(0.62f, -0.55f));
    float2 phase = float2(dot(p, float2(7.45f, 3.20f)), dot(p, float2(-3.35f, 6.74f))) +
        time * float2(1.34f, -1.72f) + 1.40f * swell.yx;
    float2 waves, waveSlope;
    sincos(phase, waves, waveSlope);
    float crossing = sin(dot(p, float2(4.34f, -4.17f)) + 0.96f * time +
        0.95f * swell.x - 0.58f * swell.y);
    float crossWeight = 0.43f + 0.22f * swell.x;
    float fold = 0.65f * waves.x + crossWeight * waves.y + 0.23f * crossing -
        (0.18f + 0.20f * swell.y);
    // Only the converging flank returns a concentrated ribbon to this plank.
    float flank = 0.71f * waveSlope.x + crossWeight * waveSlope.y + 0.23f * crossing;
    float facingRim = smoothstep(-0.38f, 0.53f, flank);
    float separation = 0.53f * smoothstep(-0.12f, 0.86f,
        0.61f * waves.y + 0.46f * crossing - 0.29f * swell.x);
    float packet = 0.62f * swell.x + 0.46f * swell.y + 0.27f * crossing +
        dot(field.yz, float2(1.04f, -0.78f));
    float patchFocus = lerp(0.06f, 1.0f, smoothstep(-0.60f, 0.61f, packet));

    float aa = clamp(footprint * 3.1f, 0.014f, 0.29f);
    float width = lerp(0.080f, 0.156f, spread) + 0.025f * waves.y;
    float3 distance = float3(fold / (width + aa), (fold - 0.060f) / (2.65f * width + aa),
        (fold - separation) / (1.32f * width + aa));
    float3 profile = exp2(-1.62f * distance * distance);
    float branch = profile.z * smoothstep(0.04f, 0.34f, separation) *
        smoothstep(-0.14f, 0.63f, 0.63f * crossing - 0.41f * waveSlope.y);
    float core = profile.x * facingRim + 0.66f * branch;
    float shoulder = profile.y * lerp(0.11f, 1.0f, facingRim) + 0.23f * branch;
    float wash = smoothstep(-0.25f, 0.80f, packet) * (0.096f + 0.055f * crossing);
    float resolved = 1.0f - smoothstep(0.075f, 0.21f, footprint);
    return float3(0.77f * core, 0.36f * shoulder, wash) * patchFocus * resolved;
}

float3 HullReflectedRippleLight(MaterialInfo material, float3 receiver, float3 geometricNormal,
    float3 toSun, float clearance, float heightWeight, float outerFace, float2 texel, float footprint)
{
    float sunlight = saturate(sceneLightColorIntensity.a) * smoothstep(0.06f, 0.29f, toSun.y) *
        (1.0f - smoothstep(0.36f, 0.92f, sceneLightingParams.z)) *
        (1.0f - smoothstep(0.16f, 0.80f, rainSurfaceParams.x));
    if (sunlight <= 0.001f || footprint >= 0.21f)
        return float3(0, 0, 0);

    float2 outward = normalize(geometricNormal.xz);
    float2 sunOffset = toSun.xz * min(0.32f * clearance / max(toSun.y, 0.18f), 2.2f);
    // The outboard tap is inside the CPU field's four-cell guard, including
    // bilinear and slope support. Its solar displacement is inside the sunward sweep.
    float2 sourceXZ = receiver.xz + outward * min(0.70f + 0.76f * clearance, 1.70f) + sunOffset;
    float2 uv = (sourceXZ - hullWaveGrid.xy) * hullWaveGrid.zw;
    if (!HullWaterGridContains(uv, texel))
        return float3(0, 0, 0);
    float3 field = hullWaterWaveField.SampleLevel(authoredSampler, uv, 0.0f).rgb;
    float3 source = float3(sourceXZ.x, field.x, sourceXZ.y);
    float3 waterNormal = normalize(float3(-field.y, 1.0f, -field.z));
    float3 towardsHull = normalize(receiver - source);
    float incident = saturate(dot(waterNormal, toSun));
    float facing = smoothstep(0.0f, 0.68f, dot(geometricNormal, -towardsHull));
    float abovePatch = smoothstep(-0.12f, 0.16f, receiver.y - source.y);
    float alignment = dot(reflect(-toSun, waterNormal), towardsHull);
    // Finite angular spread represents unresolved short, tilted wave faces.
    float focus = lerp(0.32f, 1.0f, smoothstep(-0.22f, 0.82f, alignment));
    float2 projectedXZ = receiver.xz + outward * (clearance * 1.28f) + sunOffset;
    float3 folds = HullRippleFolds(projectedXZ, field, clearance, footprint);
    float energy = heightWeight * outerFace * sunlight * incident * facing * abovePatch * focus;
    if ((folds.x + folds.y + folds.z) * energy <= 0.0001f)
        return float3(0, 0, 0);
    float visibility = SampleSceneShadow(source, waterNormal, toSun) * CloudShadowAt(source);
    // Dark planks retain their grain. The neutral wet surface film can catch
    // the concentrated light even where the diffuse wood pigment is nearly black.
    float3 pigment = sqrt(saturate(material.albedo));
    float3 timber = 0.70f * pigment + lerp(0.16f, 0.23f, material.wetness);
    float3 ribbons = timber * (folds.x * float3(0.81f, 0.96f, 1.0f) +
        folds.y * float3(0.56f, 0.84f, 1.0f));
    // The broad reflected patch picks up the grain beneath the wet surface film.
    float3 wash = (0.94f * pigment + 0.035f) * folds.z * float3(0.62f, 0.87f, 1.0f);
    return (ribbons + wash) * sceneLightColorIntensity.rgb *
        (2.65f * energy * visibility * hullLightControls.x);
}

bool HullWaterProjectRay(float2 sourceXZ, float receiverHeight, float3 toSun,
    float2 texel, float maxDistance, bool transmitted, out HullWaterRay ray)
{
    ray = (HullWaterRay)0;
    float2 uv = (sourceXZ - hullWaveGrid.xy) * hullWaveGrid.zw;
    if (!HullWaterGridContains(uv, texel * 0.5f))
        return false;

    float3 field = hullWaterWaveField.SampleLevel(authoredSampler, uv, 0.0f).rgb;
    float2 slope = field.yz;
    ray.waterNormal = normalize(float3(-slope.x, 1.0f, -slope.y));
    ray.incidentCosine = dot(ray.waterNormal, toSun);
    ray.direction = transmitted ? refract(-toSun, ray.waterNormal, HullAirToWaterIndex) :
        reflect(-toSun, ray.waterNormal);
    float verticalDirection = transmitted ? -ray.direction.y : ray.direction.y;
    float separation = transmitted ? field.x - receiverHeight : receiverHeight - field.x;
    if (ray.incidentCosine <= 0.0f || verticalDirection <= 0.04f || separation <= 0.0f)
        return false;

    ray.distance = separation / verticalDirection;
    if (ray.distance >= maxDistance)
        return false;

    ray.source = float3(sourceXZ.x, field.x, sourceXZ.y);
    ray.landing = sourceXZ + ray.direction.xz * ray.distance;
    return true;
}

// Trace folds of the measured wave surface for grazing reflection and underwater refraction.
float3 HullProjectedLight(MaterialInfo material, float3 normal, float3 viewDir, float3 geometricNormal,
    float3 receiver, float3 toSun, float2 texel, float2 sourceXZ, float heightWeight,
    float outerFace, bool transmitted)
{
    // Refine the flat-surface inverse with one bounded update of the wave ray mapping.
    float2 step = 0.75f * texel / hullWaveGrid.zw;
    float maxDistance = min(42.0f, 0.48f / max(hullWaveGrid.z, hullWaveGrid.w));
    HullWaterRay ray, rayX, rayZ;
    if (!HullWaterProjectRay(sourceXZ, receiver.y, toSun, texel, maxDistance, transmitted, ray) ||
        !HullWaterProjectRay(sourceXZ + float2(step.x, 0), receiver.y, toSun, texel, maxDistance, transmitted, rayX) ||
        !HullWaterProjectRay(sourceXZ + float2(0, step.y), receiver.y, toSun, texel, maxDistance, transmitted, rayZ))
        return float3(0, 0, 0);

    float2 tangentX = (rayX.landing - ray.landing) / step.x;
    float2 tangentZ = (rayZ.landing - ray.landing) / step.y;
    float determinant = tangentX.x * tangentZ.y - tangentX.y * tangentZ.x;
    float2 error = receiver.xz - ray.landing;
    [branch] if (abs(determinant) > 0.05f && dot(error, error) > 0.0001f)
    {
        float2 correction = float2(error.x * tangentZ.y - error.y * tangentZ.x,
            tangentX.x * error.y - tangentX.y * error.x) / determinant;
        correction = clamp(correction, -1.5f * step, 1.5f * step);
        HullWaterRay refined;
        if (HullWaterProjectRay(sourceXZ + correction, receiver.y, toSun, texel, maxDistance, transmitted, refined))
        {
            float2 refinedError = receiver.xz - refined.landing;
            if (dot(refinedError, refinedError) < dot(error, error))
            {
                ray = refined;
                error = refinedError;
            }
        }
    }

    // Projected area controls concentration. Clamp the fold singularity and
    // soften sub-grid misses, which otherwise produce needle-like flashes.
    float concentration = clamp(rcp(max(abs(determinant), 0.32f)), 0.20f, 3.0f);
    // Transmitted light adds only the focused excess over the flat-water footprint.
    [branch] if (transmitted)
    {
        concentration = max(concentration - 1.0f, 0.0f);
        if (concentration <= 0.0001f)
            return float3(0, 0, 0);
    }
    float2 cellError = error / step;
    float fieldWeight = 1.0f - smoothstep(0.12f, 1.10f, length(cellError));
    float3 incoming = -ray.direction;
    float receiverFacing = smoothstep(0.01f, 0.20f, dot(geometricNormal, incoming));
    float verticalDirection = transmitted ? -ray.direction.y : ray.direction.y;
    float weight = heightWeight * outerFace * receiverFacing * fieldWeight *
        smoothstep(0.06f, 0.16f, toSun.y) * smoothstep(0.04f, 0.18f, verticalDirection) *
        (1.0f - smoothstep(0.72f * maxDistance, maxDistance, ray.distance)) *
        (1.0f - smoothstep(0.55f, 0.98f, sceneLightingParams.z));
    if (weight <= 0.0001f)
        return float3(0, 0, 0);

    float grazing = 1.0f - saturate(ray.incidentCosine);
    float grazingSquared = grazing * grazing;
    float fresnel = 0.0204f + 0.9796f * grazingSquared * grazingSquared * grazing;
    float projectedEnergy = ray.incidentCosine /
        max(ray.waterNormal.y * verticalDirection, 0.12f);
    float visibility = SampleSceneShadow(ray.source, ray.waterNormal, toSun) * CloudShadowAt(ray.source);
    [branch] if (transmitted)
    {
        // Clear seawater attenuates red faster than blue over the submerged ray length.
        float3 transmittance = exp(-ray.distance * float3(0.28f, 0.12f, 0.065f));
        float energy = min((1.0f - fresnel) * concentration * projectedEnergy, 1.0f) *
            visibility * weight * hullLightControls.z * saturate(sceneLightColorIntensity.a);
        float3 radiance = sceneLightColorIntensity.rgb * transmittance * (3.4f * energy);
        return EvaluatePbrLight(material, normal, viewDir, incoming, radiance);
    }

    float energy = min(fresnel * concentration * projectedEnergy, 1.0f) *
        visibility * weight * hullLightControls.x * saturate(sceneLightColorIntensity.a);
    float3 radiance = sceneLightColorIntensity.rgb * (3.4f * energy);
    return EvaluatePbrLight(material, normal, viewDir, incoming, radiance);
}

float3 EvaluateHullWaterBounce(MaterialInfo material, float3 normal, float3 viewDir,
    VSOut input, float3 toSun)
{
    // Evaluate derivatives before the waterline/receiver masks split a pixel quad.
    float footprint = max(length(ddx(input.worldPosition)), length(ddy(input.worldPosition)));
    bool reflectionEnabled = hullLightControls.x > 0.0f;
    bool refractionEnabled = hullLightControls.z > 0.0f && hullLightControls.w > 0.0f;
    [branch] if ((!reflectionEnabled && !refractionEnabled) || any(hullWaveGrid.zw <= 0.0f) ||
        sceneLightColorIntensity.a <= 0.0001f || toSun.y <= 0.06f ||
        sceneLightingParams.z >= 0.98f || authoredPass.x > 0.5f)
        return float3(0, 0, 0);

    float3 receiver = input.worldPosition;
    // The exported timber draw merges hull and several other pieces. The
    // hull planking's longitudinal source UV provides a separate receiver mask.
    float sourceZ = mul(float4(receiver, 1), shipLampWorldToSource).z;
    float shellU = (sourceZ - hullReceiver.z) * hullReceiver.w;
    if (abs(input.uv.x - shellU) > 0.001f || input.uv.y < -0.001f || input.uv.y > 3.001f)
        return float3(0, 0, 0);

    // Shell V: gunwale 0, keel 1.5, gunwale 3. sin(pi*v/3) is the depth
    // below the sheer line; fade out before the planking ends.
    float sheerDepth = sin(min(input.uv.y, 3.0f - input.uv.y) * (3.14159265f / 3.0f));
    float sheerFade = smoothstep(0.02f, 0.42f, sheerDepth);
    if (sheerFade <= 0.0f)
        return float3(0, 0, 0);

    float3 geometricNormal = normalize(input.authoredWorldNormal);
    float2 shellOffset = receiver.xz - hullReceiver.xy;
    float2 exterior = shellOffset * rsqrt(max(dot(shellOffset, shellOffset), 0.01f));
    float outerFace = smoothstep(0.02f, 0.30f, dot(geometricNormal.xz, exterior));
    outerFace *= 1.0f - smoothstep(0.48f, 0.90f, abs(geometricNormal.y));
    outerFace *= sheerFade;
    if (outerFace <= 0.0f || dot(geometricNormal, viewDir) <= 0.0f)
        return float3(0, 0, 0);

    uint width, height;
    hullWaterWaveField.GetDimensions(width, height);
    if (width < 4 || height < 4)
        return float3(0, 0, 0);

    float2 texel = rcp(float2(width, height));
    float2 uv = (receiver.xz - hullWaveGrid.xy) * hullWaveGrid.zw;
    if (!HullWaterGridContains(uv, texel))
        return float3(0, 0, 0);

    float localWaterHeight = hullWaterWaveField.SampleLevel(authoredSampler, uv, 0.0f).r;
    float clearance = receiver.y - localWaterHeight;
    bool transmitted = clearance < 0.0f;
    float heightWeight;
    float2 sourceXZ;
    float3 rippleLight = float3(0, 0, 0);
    [branch] if (!transmitted)
    {
        if (!reflectionEnabled)
            return float3(0, 0, 0);
        float heightRange = max(hullLightControls.y, 0.20f);
        // Brightest at the waterline, fading to zero at the height limit.
        float heightFall = saturate(1.0f - clearance / heightRange);
        heightFall *= heightFall;
        float rippleHeight = smoothstep(0.01f, 0.11f, clearance) * heightFall;
        if (rippleHeight <= 0.0f)
            return float3(0, 0, 0);
        rippleLight = HullReflectedRippleLight(material, receiver, geometricNormal, toSun, clearance,
            rippleHeight, outerFace, texel, footprint);

        // At low sun, long waves also form a directional mirror beneath the hull.
        // The short-wave net rides over it; high sun only needs the local patch.
        float mirrorWeight = (1.0f - smoothstep(0.20f, 0.45f, toSun.y)) *
            (1.0f - smoothstep(0.87f, 0.92f, sceneLightingParams.z)) *
            (1.0f - smoothstep(0.16f, 0.80f, rainSurfaceParams.x));
        [branch] if (mirrorWeight <= 0.0f) return rippleLight;
        heightWeight = smoothstep(0.02f, 0.15f, clearance) * heightFall * mirrorWeight;
        sourceXZ = receiver.xz + toSun.xz * (clearance / toSun.y);
    }
    else
    {
        if (!refractionEnabled)
            return float3(0, 0, 0);
        float depth = -clearance;
        float depthRange = max(hullLightControls.w, 0.20f);
        heightWeight = smoothstep(0.025f, 0.18f, depth) *
            (1.0f - smoothstep(0.68f * depthRange, depthRange, depth));
        float3 flatRay = refract(-toSun, float3(0, 1, 0), HullAirToWaterIndex);
        sourceXZ = receiver.xz - flatRay.xz * (depth / -flatRay.y);
    }
    if (heightWeight <= 0.0f) return rippleLight;
    return rippleLight + HullProjectedLight(material, normal, viewDir, geometricNormal, receiver,
        toSun, texel, sourceXZ, heightWeight, outerFace, transmitted);
}
)";

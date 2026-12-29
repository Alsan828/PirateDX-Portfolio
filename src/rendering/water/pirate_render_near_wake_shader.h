#pragma once

// Exact near wake MRT source shared by the DX11 path and future native DX12 precompilation.
namespace PirateRender
{
inline constexpr const char* kNearWakeShaderSource = R"WAKE(
struct Instance
{
    float4 centerAxes;
    float4 directionAge;
    float4 material;
    float4 wave;
    float4 flow;
};
StructuredBuffer<Instance> instances : register(t0);
StructuredBuffer<uint> instanceIndices : register(t1);
cbuffer MapConstants : register(b0) { float4 mapParams; uint4 mapIndexParams; };
struct Varying
{
    float4 position : SV_POSITION;
    float2 local : TEXCOORD0;
    nointerpolation float4 axesAge : TEXCOORD1;
    nointerpolation float4 material : TEXCOORD2;
    nointerpolation float4 wave : TEXCOORD3;
    nointerpolation float4 flow : TEXCOORD4;
    nointerpolation float2 direction : TEXCOORD5;
    float2 worldXZ : TEXCOORD6;
};
Varying VSMain(uint vertex : SV_VertexID, uint instance : SV_InstanceID)
{
    const float2 corners[6] = {float2(-1,-1), float2(-1,1), float2(1,1),
        float2(-1,-1), float2(1,1), float2(1,-1)};
    Instance p = instances[instanceIndices[mapIndexParams.x + instance]];
    float2 local = corners[vertex] * p.centerAxes.zw;
    float2 direction = p.directionAge.xy;
    float2 crossDirection = float2(direction.y, -direction.x);
    float2 world = p.centerAxes.xy + direction * local.x + crossDirection * local.y;
    Varying result;
    float2 clip = (world - mapParams.xy) * mapParams.z * 2.0;
    result.position = float4(clip.x, -clip.y, 0, 1);
    result.local = local;
    result.axesAge = float4(p.centerAxes.zw, p.directionAge.zw);
    result.material = p.material;
    result.wave = p.wave;
    result.flow = p.flow;
    result.direction = direction;
    result.worldXZ = world;
    return result;
}
float Hash(float2 p)
{
    float3 q = frac(float3(p.xyx) * 0.1031);
    q += dot(q, q.yzx + 33.33);
    return frac((q.x + q.y) * q.z);
}
float Noise(float2 p)
{
    float2 b = floor(p), f = frac(p);
    f = f * f * (3 - 2 * f);
    return lerp(lerp(Hash(b), Hash(b + float2(1,0)), f.x),
        lerp(Hash(b + float2(0,1)), Hash(b + 1), f.x), f.y);
}
struct Output
{
    float4 wave : SV_TARGET0;
    float4 material : SV_TARGET1;
    float4 detail : SV_TARGET2;
    float4 flow : SV_TARGET3;
    float4 sweep : SV_TARGET4;
};
Output PSMain(Varying i)
{
    Output o = (Output)0;
    float age = i.axesAge.z;
    float life = saturate(age / i.axesAge.w);
    float2 uv = i.local / i.axesAge.xy;
    if (i.wave.x < -2.5)
    {
        // Leviathan-only translating ridge. Keep in sync with
        // ShipWake::ForwardWave::Sample: steep front, longer back slope,
        // broad transverse crest and shallow returning troughs.
        // This rectangular support must precede the old ellipse discard.
        float frontScale = i.local.x >= 0 ? 0.60 : 1.0;
        float longitudinalScale = frontScale * i.axesAge.x;
        float q = i.local.x / longitudinalScale;
        float v = i.local.y / i.axesAge.y;
        if (abs(q) >= 1 || abs(v) >= 1) discard;
        float q2 = q*q, edge = 1-q2;
        float v2 = v*v, crossEdge = 1-v2*v2;
        float profile = edge*edge*(1-3*q2);
        float crossProfile = crossEdge*crossEdge;
        float profileDerivative = -2*q*edge*(5-9*q2);
        float crossDerivative = -8*v*v2*crossEdge;
        float2 tangent = float2(i.direction.y,-i.direction.x);
        float2 localSlope = i.wave.y * float2(
            profileDerivative*crossProfile/longitudinalScale,
            profile*crossDerivative/i.axesAge.y);
        float qRate = -dot(i.flow.xy,i.direction)/longitudinalScale -
            q*i.material.x/i.axesAge.x;
        float vRate = -dot(i.flow.xy,tangent)/i.axesAge.y -
            v*i.material.y/i.axesAge.y;
        // Adot includes expansion, age fade and decay. Terrain wetness is
        // the externally sampled attenuation, as in the existing wave path.
        float rate = i.wave.z*profile*crossProfile + i.wave.y*(
            profileDerivative*crossProfile*qRate + profile*crossDerivative*vRate);
        o.wave = float4(i.wave.y*profile*crossProfile,rate,
            i.direction*localSlope.x+tangent*localSlope.y);
        return o;
    }
    if (i.wave.x < -1.5)
    {
        // Continuous radial crest/trough, written into the SAME signed wave
        // field sampled by sea tessellation, water normals and reflections.
        float distance = length(i.local);
        float q = (distance - i.wave.y) / i.wave.z;
        if (abs(q) >= 1) discard;
        float q2 = q * q, edge = 1 - q2;
        float profile = edge * edge * (1 - 7 * q2);
        float derivative = -6 * q * edge * (3 - 7 * q2);
        float2 radial = (i.direction * i.local.x + float2(i.direction.y, -i.direction.x) * i.local.y) / max(distance, 0.001);
        float2 gradient = radial * (i.wave.w * derivative / i.wave.z);
        float rate = i.material.x * profile - i.wave.w * derivative *
            (i.material.z + q * i.material.w) / i.wave.z - dot(gradient, i.flow.xy);
        o.wave = float4(i.wave.w * profile, rate, gradient);
        float crest = max(profile, 0);
        float breakup = 1.0;
        if (i.flow.w > 0.5)
        {
            // Blast-only visible foam: unequal lobes, displaced crest edges
            // and gaps. The signed height/rate/gradient above remain exactly
            // the CPU buoyancy kernel; swimmer/ordinary ripples keep flow.w=0.
            float angle = atan2(i.local.y, i.local.x);
            float seed = i.flow.z;
            float phase = sin(angle * 3.0 + seed) * 0.22 +
                sin(angle * 7.0 - seed * 1.7 + age * 0.24) * 0.10;
            float foamQ = clamp(q + phase, -1.0, 1.0);
            float foamEdge = 1.0 - foamQ * foamQ;
            crest = max(foamEdge * foamEdge * (1.0 - 7.0 * foamQ * foamQ), 0);
            float sector = Noise(radial * 4.3 + float2(seed, seed * 0.73));
            float flecks = Noise(i.local * 1.2 + float2(seed * 2.1, -seed));
            breakup = smoothstep(0.26, 0.68, sector) * (0.45 + flecks * 0.55) *
                exp(-age * (0.035 + (1.0 - sector) * 0.085));
        }
        float foam = crest * crest * i.material.y * saturate(i.wave.w) *
            smoothstep(0.30, 0.72, Noise(i.local * 0.85)) * breakup;
        o.material = float4(foam, foam * 0.72, foam, foam * life);
        o.detail = float4(foam * 0.65, foam * 0.25, foam * 0.10, 0);
        o.flow = float4((i.flow.xy + radial * i.material.z * 0.16) * foam, foam, foam * life);
        return o;
    }
    if (i.wave.x < 0)
    {
        // Birth width is independent of the expanding raster bounds. The ridge
        // and foam travel together, while the swept lane gradually recovers.
        float alongT = saturate((abs(uv.x) - 0.55) / 0.45);
        float along = 1 - alongT * alongT * (3 - 2 * alongT);
        float alongGradient = -6 * alongT * (1 - alongT) *
            (i.local.x >= 0 ? 1 : -1) / (i.axesAge.x * 0.45);
        float wetWidth = i.flow.w * i.material.z;
        float crossDistance = abs(i.local.y);
        float travel = i.wave.y;
        float outwardSpeed = i.wave.z;
        float ridgeWidth = i.wave.w;
        float laneWidth = wetWidth + travel * 0.45;
        float clear = 1 - smoothstep(laneWidth * 0.78, laneWidth + 0.065, crossDistance);
        float ridgeDistance = crossDistance - (wetWidth + 0.10 + travel);
        float edgeQ = ridgeDistance / (0.24 + i.material.y * 0.12 + age * 0.035);
        float edge = saturate(1 - edgeQ * edgeQ);
        edge *= edge;
        float recoveryT = saturate((life - 0.28) / 0.72);
        float recovery = 1 - recoveryT * recoveryT * (3 - 2 * recoveryT);
        float mass = i.material.x * along * recovery;
        float2 outward = float2(i.direction.y, -i.direction.x) * (uv.y >= 0 ? 1 : -1);
        o.sweep = float4(clear * mass, edge * mass,
            outward * edge * mass * (0.12 + travel));

        // A compact signed crest/trough profile: its transverse integral is
        // zero, and both height and slope vanish at its support boundary.
        float q = clamp(ridgeDistance / ridgeWidth, -1, 1);
        float q2 = q * q;
        float envelope = (1 - q2) * (1 - q2);
        float profile = envelope * (1 - 7 * q2);
        float profileGradient = -6 * q * (1 - q2) * (3 - 7 * q2);
        float growthT = saturate((age - 0.02) / 0.20);
        float growth = growthT * growthT * (3 - 2 * growthT);
        float decay = exp(-age * 0.65);
        float strength = i.material.x * (0.055 + i.material.y * 0.065);
        float amplitude = strength * growth * recovery * decay;
        float height = amplitude * along * profile;
        float2 gradient = amplitude * (i.direction * alongGradient * profile +
            outward * along * profileGradient / ridgeWidth);
        float growthRate = 6 * growthT * (1 - growthT) / 0.20;
        float recoveryRate = -6 * recoveryT * (1 - recoveryT) / (i.axesAge.w * 0.72);
        float amplitudeRate = strength * decay * (growthRate * recovery +
            growth * recoveryRate - growth * recovery * 0.73);
        float heightRate = along * (amplitudeRate * profile - amplitude *
            profileGradient * (outwardSpeed + q * 0.07) / ridgeWidth);
        o.wave = float4(height, heightRate, gradient);
        // Only explicitly marked player sweeps use the mature breakup. The
        // field drifts through world space coherently across overlapping slabs.
        [branch]
        if (i.wave.x == -1.0 && i.material.w == -1.0 && age > 0.85)
        {
            const float2 axisA = float2(1.48, 1.72);
            const float2 axisB = float2(-1.24, 2.48);
            const float2 drift = float2(0.32, -0.21);
            float sinA, cosA, sinB, cosB;
            // Sweep flow.xy carries two phase offsets already wrapped by the CPU.
            sincos(dot(i.worldXZ, axisA) + i.flow.x + 0.47, sinA, cosA);
            sincos(dot(i.worldXZ, axisB) + i.flow.y + 1.76, sinB, cosB);
            float field = 0.50 + 0.28 * sinA + 0.22 * sinB;
            float segment = saturate((field - 0.34) / 0.40);
            float pattern = 0.08 + 0.92 * segment * segment * (3.0 - 2.0 * segment);
            float2 fieldSlope = 0.28 * cosA * axisA + 0.22 * cosB * axisB;
            float2 patternSlope = (0.92 * 6.0 / 0.40) * segment * (1.0 - segment) * fieldSlope;

            float ageT = saturate((age - 0.85) / 1.75);
            float mature = ageT * ageT * (3.0 - 2.0 * ageT);
            float matureRate = (6.0 / 1.75) * ageT * (1.0 - ageT);
            float coverage = lerp(1.0, pattern, mature);
            float2 coverageSlope = mature * patternSlope;
            float coverageRate = matureRate * (pattern - 1.0) - dot(coverageSlope, drift);

            // Keep the cleared lane continuous. Edge coverage and its transport
            // numerator fade together. The signed visual field obeys the product
            // rule for both time and world-space derivatives.
            o.sweep.gba *= coverage;
            o.wave = float4(height * coverage, heightRate * coverage + height * coverageRate,
                gradient * coverage + height * coverageSlope);
        }
        return o;
    }
    float r2 = dot(uv, uv);
    if (r2 >= 1) discard;
    // Compact C1 support: exactly zero outside, no rectangular texture edge.
    float envelope = (1 - r2) * (1 - r2);
    float ending = 1 - smoothstep(0.78, 1, life);
    if (i.wave.x > 0)
    {
        float phase = i.local.x * i.wave.x + i.wave.y;
        float amplitude = i.wave.z * ending;
        float c = cos(phase), s = sin(phase);
        float h = envelope * amplitude * c;
        float2 envelopeGradient = -4 * (1 - r2) * i.local / (i.axesAge.xy * i.axesAge.xy);
        float2 localSlope = amplitude * (envelopeGradient * c - float2(envelope * i.wave.x * s, 0));
        float2 crossDirection = float2(i.direction.y, -i.direction.x);
        o.wave = float4(h, envelope * amplitude * i.wave.w * s,
            i.direction * localSlope.x + crossDirection * localSlope.y);
        return o;
    }
    // Material coordinates belong to this patch. Stretching is a deformation
    // of birth coordinates, never dot(absolute world position, changing flow).
    float2 local = uv * i.flow.zw;
    if (i.material.w >= 200.0f) local *= 5.0f; // Swimmer-scale fragmented bubbles.
    float2 seed = float2(i.material.w, i.material.w * 0.731);
    float body = Noise(local * float2(1.2, 1.7) + seed);
    float hole = Noise(local * float2(2.7, 3.1) - seed * 0.63);
    float strand = Noise(local * float2(1.1, 6.0) + seed * 0.41);
    float aa = max(fwidth(hole), 0.04);
    float footprint = envelope * ending;
    float mass = max(i.material.x, 0) * footprint;
    float shear = saturate(i.material.z);
    // Morphology is evaluated for EACH particle before accumulation. Averaging
    // ages in the water shader would let a new crossing rejuvenate an old trail.
    // Seconds, rather than fractions of the carrier lifetime, control how long
    // a connected white band survives. Reuse the existing three noise fields.
    float breakup = smoothstep(0.65, 2.8, age);
    float opening = smoothstep(lerp(0.22, 0.52, breakup) - aa,
        lerp(0.44, 0.73, breakup) + aa, hole);
    float islands = opening * smoothstep(0.48, 0.76, body);
    float wetBody = lerp(0.65 + 0.35 * smoothstep(0.22, 0.76, body), opening, breakup);
    float fresh = 1 - smoothstep(0.8, 2.4, age);
    float shearSurvival = 1 - smoothstep(1.6, 4.0, age);
    float filamentSurvival = smoothstep(1.0, 2.0, age) * (1 - smoothstep(3.0, 5.2, age));
    float residualSurvival = smoothstep(2.4, 4.0, age) * (1 - smoothstep(4.5, 7.0, age));
    float threads = smoothstep(0.60, 0.83, strand) * opening;
    float feather = opening * lerp(0.32 + 0.68 * smoothstep(0.38, 0.72, strand), islands, breakup);
    float4 surviving = float4(
        wetBody * fresh * (1 - shear * 0.65) * 0.80,
        feather * shear * shearSurvival * 0.65,
        threads * filamentSurvival * 0.16,
        islands * residualSurvival * 0.12);
    // Cap overlaps only downwards. Missing coverage remains missing: there is
    // no division by a shrinking population sum that refills the remaining layer.
    surviving /= max(1.0, dot(surviving, float4(1, 1, 1, 1)));
    float4 survivingThickness = mass * surviving;
    float surfaceThickness = dot(survivingThickness, float4(1, 1, 1, 1));
    o.material = float4(surfaceThickness, mass * i.material.y * exp(-age * 0.55),
        mass * exp(-age * 0.22), mass * life);
    o.detail = survivingThickness;
    o.flow = float4(i.flow.xy * mass, mass, mass * life);
    return o;
}
)WAKE";
}

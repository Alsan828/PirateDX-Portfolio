#pragma once

// Appended to the authored mesh shader before VSMain. The explicit per-ship
// state is identical for the main, reflected and directional-shadow passes.
// Slot t14 belongs to CSM in that source; the rig exclusively uses VS t30/31.
// Fixed source-space sail frames keep the analytic Jacobian consistent across
// curved cloth and repaired rim UVs. Per-part frequencies never multiply live
// weather strength, avoiding phase jumps. Across/up waves remain visible in
// chase views; transverse gusts keep parallel-wind ropes active. Smooth radial
// caps include their exact derivative: sail < .16 span; own tight/slack rope
// < .04/.14 rest length, plus one-level parent and exact reef-endpoint offsets.
inline constexpr const char* kShipStormRigShader = R"SHIPSTORM(
#ifdef AUTHORED_MESH
struct ShipStormRigVertex
{
float4 coord;
float4 gradU;
float4 gradV;
float4 extra;
};
struct ShipStormRigRope
{
float4 endpointA;
float4 endpointB;
float4 shape;
float4 anchors;
float4 sailPivotA;
float4 sailPivotB;
};
StructuredBuffer<ShipStormRigRope> shipStormRigRopes : register(t30);
StructuredBuffer<ShipStormRigVertex> shipStormRigVertices : register(t31);
cbuffer ShipStormRigDraw : register(b9)
{
float4 rigWind;
float4 rigWeather;
float4 rigControl;
float4 rigResponse;
float4 rigTuning;
float4 rigReserved;
};
float3 ShipRigSafeNormal(float3 value, float3 fallback)
{
float normSquared = dot(value, value);
return normSquared > 0.00000001f ? value * rsqrt(normSquared) : fallback;
}
float3 ShipRigProduct(float3 a, float3 b)
{
return float3(a.x * b.x, a.y * b.x + a.x * b.y,
a.z * b.x + a.x * b.z);
}
float3 ShipRigSine(float3 angle)
{
float sineValue, cosineValue;
sincos(angle.x, sineValue, cosineValue);
return float3(sineValue, cosineValue * angle.y, cosineValue * angle.z);
}
float3 ShipRigCosine(float3 angle)
{
float sineValue, cosineValue;
sincos(angle.x, sineValue, cosineValue);
return float3(cosineValue, -sineValue * angle.y, -sineValue * angle.z);
}
struct ShipRigDeformation
{
float3 displacement;
float3 du;
float3 dv;
};
void ShipRigAccumulate(inout ShipRigDeformation result, float3 direction, float3 weightField)
{
result.displacement += direction * weightField.x;
result.du += direction * weightField.y;
result.dv += direction * weightField.z;
}
ShipRigDeformation ShipRigBound(ShipRigDeformation motion, float limit)
{
float inverseLimitSquared = 1.0f / max(limit * limit, 0.00000001f);
float scale = rsqrt(1.0f + dot(motion.displacement, motion.displacement) * inverseLimitSquared);
float scaleCubed = scale * scale * scale;
ShipRigDeformation result;
result.displacement = motion.displacement * scale;
result.du = motion.du * scale - motion.displacement *
(dot(motion.displacement, motion.du) * inverseLimitSquared * scaleCubed);
result.dv = motion.dv * scale - motion.displacement *
(dot(motion.displacement, motion.dv) * inverseLimitSquared * scaleCubed);
return result;
}
ShipRigDeformation ShipRigSailDeformation(ShipStormRigVertex binding)
{
const float3 one = float3(1.0f, 0.0f, 0.0f);
float3 u = float3(saturate(binding.coord.x), 1.0f, 0.0f);
float3 v = float3(saturate(binding.coord.y), 0.0f, 1.0f);
float3 bellyMask, edgeMask;
if (binding.coord.z < 1.5f)
{
float3 across = ShipRigProduct(u, one - u) * 4.0f;
float3 vertical = ShipRigProduct(v, one - v) * 4.0f;
float3 topEase = ShipRigProduct(ShipRigProduct(v, v), one * 3.0f - v * 2.0f);
bellyMask = ShipRigProduct(across, vertical);
edgeMask = ShipRigProduct(across, ShipRigProduct(v, v)) +
ShipRigProduct(ShipRigProduct(one - across, vertical), topEase) * 0.55f;
}
else
{
float3 b2 = float3(max(1.0f - u.x - v.x, 0.0f), -1.0f, -1.0f);
float3 distanceFromHead = binding.extra.x < 0.5f ? u :
(binding.extra.x < 1.5f ? v : b2);
bellyMask = ShipRigProduct(ShipRigProduct(u, v), b2) * 27.0f;
edgeMask = ShipRigProduct(distanceFromHead, one - distanceFromHead) * 4.0f;
}
float energy = saturate(rigWind.w);
float energyEase = energy * energy * (3.0f - 2.0f * energy);
float storm = saturate(rigResponse.y);
float gust = saturate(rigWeather.x);
float turbulence = saturate(rigWeather.y);
float open = saturate(rigWeather.w);
float openEase = open * open * (3.0f - 2.0f * open);
float loose = 1.0f - saturate(rigResponse.x);
float span = max(max(binding.gradU.w, binding.gradV.w), 0.01f);
float phase = rigControl.w + binding.coord.w;
float time = rigWeather.z;
float broadRate = 2.3f + sin(phase * 0.71f) * 0.23f;
float edgeRate = 11.4f + sin(phase * 0.37f) * 1.7f;
float3 broadPhase = one * (time * broadRate + phase) +
u * 4.6f + v * 2.9f;
float3 broadSecondPhase = broadPhase * 0.73f + one * 1.4f;
float3 broadSin = ShipRigSine(broadPhase);
float3 broadCos = ShipRigCosine(broadPhase);
float3 broadSecondSin = ShipRigSine(broadSecondPhase);
float3 broadSecondCos = ShipRigCosine(broadSecondPhase);
float3 broadWave = broadSin * 0.72f + broadSecondSin * 0.28f;
float3 edgePhase = one * (time * edgeRate + phase * 1.37f) +
u * 10.8f - v * 9.1f;
float3 edgeSecondPhase = edgePhase * 1.61f + one * 2.0f;
float3 edgeSin = ShipRigSine(edgePhase);
float3 edgeCos = ShipRigCosine(edgePhase);
float3 edgeSecondSin = ShipRigSine(edgeSecondPhase);
float3 edgeSecondCos = ShipRigCosine(edgeSecondPhase);
float3 edgeWave = edgeSin * 0.74f + edgeSecondSin * 0.26f;
float bodyGain = min(max(rigControl.y, 0.0f) * max(rigTuning.x, 0.0f), 2.0f);
float edgeGain = min(max(rigControl.y, 0.0f) * max(rigTuning.y, 0.0f), 2.0f);
float3 body = bellyMask *
(span * lerp(0.012f, 0.055f, storm) * energyEase *
(0.70f + gust * 0.30f) * openEase * bodyGain);
float3 edge = edgeMask *
(span * lerp(0.014f, 0.075f, storm) * energyEase * (0.55f + loose * 0.45f) *
(0.65f + turbulence * 0.35f) * openEase * edgeGain);
float3 wind = ShipRigSafeNormal(rigWind.xyz, float3(0.0f, 0.0f, 1.0f));
float3 surfaceNormal = ShipRigSafeNormal(binding.extra.yzw,
float3(0.0f, 0.0f, 1.0f));
float normalFacing = dot(wind, surfaceNormal);
float pressureFacing = normalFacing * rsqrt(normalFacing * normalFacing + 0.0225f);
float3 upProjection = float3(0.0f, 1.0f, 0.0f) - surfaceNormal * surfaceNormal.y;
float3 upFallback = ShipRigSafeNormal(
float3(0.0f, 0.0f, 1.0f) - surfaceNormal * surfaceNormal.z,
float3(1.0f, 0.0f, 0.0f));
float3 sailUp = ShipRigSafeNormal(upProjection, upFallback);
float3 sailAcross = ShipRigSafeNormal(cross(sailUp, surfaceNormal), float3(1.0f, 0.0f, 0.0f));
float buffet = saturate(storm * 0.60f + turbulence * 0.40f);
float3 bodyNormalWave = broadWave * pressureFacing + broadSecondCos * (buffet * 0.45f);
float3 bodyAcrossWave = (broadCos * 0.75f + broadSecondSin * 0.25f) * (0.35f + storm * 0.20f);
float3 bodyUpWave = (broadSin * 0.62f - broadSecondCos * 0.38f) * (0.18f + storm * 0.12f);
float3 edgeNormalWave = edgeWave * pressureFacing + edgeSecondCos * (buffet * 0.65f);
float3 edgeAcrossWave = (edgeCos * 0.65f + edgeSecondSin * 0.35f) * (0.70f + storm * 0.30f);
float3 edgeUpWave = (edgeSin * 0.62f - edgeSecondCos * 0.38f) * (0.45f + storm * 0.35f);
ShipRigDeformation result;
result.displacement = float3(0.0f, 0.0f, 0.0f);
result.du = float3(0.0f, 0.0f, 0.0f);
result.dv = float3(0.0f, 0.0f, 0.0f);
ShipRigAccumulate(result, surfaceNormal, ShipRigProduct(body, bodyNormalWave));
ShipRigAccumulate(result, sailAcross, ShipRigProduct(body, bodyAcrossWave));
ShipRigAccumulate(result, sailUp, ShipRigProduct(body, bodyUpWave));
ShipRigAccumulate(result, surfaceNormal, ShipRigProduct(edge, edgeNormalWave));
ShipRigAccumulate(result, sailAcross, ShipRigProduct(edge, edgeAcrossWave));
ShipRigAccumulate(result, sailUp, ShipRigProduct(edge, edgeUpWave));
return ShipRigBound(result, span * 0.16f);
}
ShipRigDeformation ShipRigRopeBase(ShipStormRigRope rope, float parameter)
{
float t = saturate(parameter);
float energy = saturate(rigWind.w);
float energyEase = energy * energy * (3.0f - 2.0f * energy);
float storm = saturate(rigResponse.y);
float turbulence = saturate(rigWeather.y);
float loose = saturate(rope.shape.w);
float lengthValue = max(rope.shape.x, 0.01f);
float gain = min(max(rigControl.z, 0.0f) *
max(lerp(rigTuning.z, rigTuning.w, loose), 0.0f), 2.0f);
float tightAmplitude = lerp(0.0015f, 0.012f, storm);
float looseAmplitude = lerp(0.012f, 0.065f, storm) *
(0.35f + 0.65f * saturate(rope.shape.y));
float amplitude = lengthValue * lerp(tightAmplitude, looseAmplitude, loose) * energyEase * gain;
float3 axis = ShipRigSafeNormal(rope.endpointB.xyz - rope.endpointA.xyz,
float3(0.0f, 1.0f, 0.0f));
float3 wind = ShipRigSafeNormal(rigWind.xyz, float3(0.0f, 0.0f, 1.0f));
float3 transverseWind = wind - axis * dot(axis, wind);
float3 gustAcross = ShipRigSafeNormal(cross(axis, float3(0.0f, 1.0f, 0.0f)),
ShipRigSafeNormal(cross(axis, float3(1.0f, 0.0f, 0.0f)), float3(0.0f, 0.0f, 1.0f)));
float3 gustUp = ShipRigSafeNormal(cross(axis, gustAcross), float3(0.0f, 1.0f, 0.0f));
float gustAmount = saturate(0.15f + storm * 0.55f + turbulence * 0.30f);
float phase = rope.shape.z + rigControl.w;
float rate = lerp(8.1f + sin(phase * 0.17f) * 1.1f,
2.3f + sin(phase * 0.37f) * 0.4f, loose);
float3 angle = float3(rigWeather.z * rate + phase + t * 6.28318531f,
6.28318531f, 0.0f);
float3 secondAngle = angle * 1.47f + float3(1.1f, 0.0f, 0.0f);
float3 waveSin = ShipRigSine(angle);
float3 waveCos = ShipRigCosine(angle);
float3 secondSin = ShipRigSine(secondAngle);
float3 secondCos = ShipRigCosine(secondAngle);
float3 wave = waveSin * 0.70f + secondSin * 0.30f;
float3 envelope = ShipRigSine(float3(t * 3.14159265f, 3.14159265f, 0.0f));
envelope = ShipRigProduct(envelope, envelope);
float3 deflection = ShipRigProduct(envelope,
float3(0.25f, 0.0f, 0.0f) + wave * 0.50f) * amplitude;
float3 acrossDeflection = ShipRigProduct(envelope,
waveCos * 0.70f + secondSin * 0.30f) * (amplitude * 0.55f * gustAmount);
float3 upDeflection = ShipRigProduct(envelope,
waveSin * 0.65f - secondCos * 0.35f) * (amplitude * 0.40f * gustAmount);
ShipRigDeformation result;
result.displacement = float3(0.0f, 0.0f, 0.0f);
result.du = float3(0.0f, 0.0f, 0.0f);
result.dv = float3(0.0f, 0.0f, 0.0f);
ShipRigAccumulate(result, transverseWind, deflection);
ShipRigAccumulate(result, gustAcross, acrossDeflection);
ShipRigAccumulate(result, gustUp, upDeflection);
return ShipRigBound(result, lengthValue * lerp(0.04f, 0.14f, loose));
}
ShipRigDeformation ShipRigRopeDeformation(ShipStormRigVertex binding)
{
ShipStormRigRope rope = shipStormRigRopes[(uint)binding.coord.w];
float t = saturate(binding.coord.x);
ShipRigDeformation result = ShipRigRopeBase(rope, t);
float3 anchorA = float3(0.0f, 0.0f, 0.0f);
float3 anchorB = float3(0.0f, 0.0f, 0.0f);
if (rope.endpointA.w >= 0.0f)
anchorA = ShipRigRopeBase(shipStormRigRopes[(uint)rope.endpointA.w], rope.anchors.x).displacement;
if (rope.endpointB.w >= 0.0f)
anchorB = ShipRigRopeBase(shipStormRigRopes[(uint)rope.endpointB.w], rope.anchors.y).displacement;
float open = saturate(rigWeather.w);
float fullness = clamp(0.28f + 0.72f * rigResponse.x, 0.22f, 1.05f);
float3 reefScaleDelta = float3(0.0f, (0.045f + 0.955f * open) - 1.0f,
(0.18f + 0.82f * open * fullness) - 1.0f);
if (rope.sailPivotA.w > 0.5f)
anchorA += (rope.endpointA.xyz - rope.sailPivotA.xyz) * reefScaleDelta;
if (rope.sailPivotB.w > 0.5f)
anchorB += (rope.endpointB.xyz - rope.sailPivotB.xyz) * reefScaleDelta;
result.displacement += lerp(anchorA, anchorB, t);
result.du += anchorB - anchorA;
return result;
}
float3 ShipStormRigDeform(uint vertexID, float3 position,
inout float3 normal, inout float4 tangent)
{
if (rigControl.x < 0.5f) return position;
ShipStormRigVertex binding = shipStormRigVertices[vertexID];
if (binding.coord.z < 0.5f) return position;
ShipRigDeformation motion;
if (binding.coord.z < 2.5f) motion = ShipRigSailDeformation(binding);
else motion = ShipRigRopeDeformation(binding);
float3 jacobianX = float3(1.0f, 0.0f, 0.0f) +
motion.du * binding.gradU.x + motion.dv * binding.gradV.x;
float3 jacobianY = float3(0.0f, 1.0f, 0.0f) +
motion.du * binding.gradU.y + motion.dv * binding.gradV.y;
float3 jacobianZ = float3(0.0f, 0.0f, 1.0f) +
motion.du * binding.gradU.z + motion.dv * binding.gradV.z;
float3 cofactorX = cross(jacobianY, jacobianZ);
float3 cofactorY = cross(jacobianZ, jacobianX);
float3 cofactorZ = cross(jacobianX, jacobianY);
float determinantValue = dot(jacobianX, cofactorX);
float handedness = determinantValue < 0.0f ? -1.0f : 1.0f;
float3 transformedNormal = (cofactorX * normal.x + cofactorY * normal.y +
cofactorZ * normal.z) * handedness;
normal = ShipRigSafeNormal(transformedNormal, normal);
float3 transformedTangent = jacobianX * tangent.x +
jacobianY * tangent.y + jacobianZ * tangent.z;
transformedTangent -= normal * dot(normal, transformedTangent);
tangent.xyz = ShipRigSafeNormal(transformedTangent, tangent.xyz);
tangent.w *= handedness;
return position + motion.displacement;
}
float4 ShipStormRigDebugColor(uint vertexID, float4 original)
{
if (rigControl.x < 0.5f || rigReserved.x <= 0.0f) return original;
ShipStormRigVertex binding = shipStormRigVertices[vertexID];
if (binding.coord.z < 0.5f) return original;
float3 fixedColor = float3(0.10f, 0.95f, 0.25f);
if (binding.coord.z > 2.5f)
{
float t = saturate(binding.coord.x);
float movable = smoothstep(0.0f, 0.10f, min(t, 1.0f - t));
return float4(lerp(fixedColor, float3(1.0f, 0.48f, 0.06f), movable), original.a);
}
float u = saturate(binding.coord.x);
float v = saturate(binding.coord.y);
float bellyMask, edgeMask;
if (binding.coord.z < 1.5f)
{
float across = 4.0f * u * (1.0f - u);
float vertical = 4.0f * v * (1.0f - v);
float topEase = v * v * (3.0f - 2.0f * v);
bellyMask = across * vertical;
edgeMask = across * v * v + 0.55f * (1.0f - across) * vertical * topEase;
}
else
{
float b2 = max(1.0f - u - v, 0.0f);
float distanceFromHead = binding.extra.x < 0.5f ? u :
(binding.extra.x < 1.5f ? v : b2);
bellyMask = 27.0f * u * v * b2;
edgeMask = 4.0f * distanceFromHead * (1.0f - distanceFromHead);
}
float movable = saturate(max(bellyMask, edgeMask));
return float4(lerp(fixedColor, float3(1.0f, 0.10f, 0.06f), movable), original.a);
}
#endif
)SHIPSTORM";

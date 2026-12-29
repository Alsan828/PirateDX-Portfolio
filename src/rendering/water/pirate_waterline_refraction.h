#pragma once

namespace WaterlineRefraction
{
// The two opaque-depth samples and the scene-colour fetch are the existing
// deck material's inputs. No second scene pass or wave-field read is needed.
inline constexpr char begin[] = "    float2 refractCandidateUv = ";
inline constexpr char end[] = "    float depthGap = ";
inline constexpr char block[] = R"LINE(
    float hardwareDepth = depthTexture.Sample(depthSampler, uv).r;
    float sceneDepth = ViewDepthFromHardwareDepth(hardwareDepth, uv);
    float waterDepth = max(input.viewPosition.z, 0.0f);
    float sceneDepthEdge = abs(ddx(sceneDepth)) + abs(ddy(sceneDepth));
    float depthEdgeStability = smoothstep(0.22f, 3.6f, sceneDepthEdge);
    float local = (1.0f-smoothstep(20.0f,30.0f,eyeAboveSea)) *
        (1.0f-smoothstep(40.0f,64.0f,cameraDistance));
    float2 oldOffset = refractionNormal.xz * distortion;
    float2 candidate = uv + oldOffset;
    [branch] if (local > 0.0f && hardwareDepth < 1.0f) {
        // Convert view-Z separation along this ray into vertical immersion.
        float submerged = max(sceneDepth-waterDepth,0.0f) *
            max(cameraDelta.y,0.0f) / max(waterDepth,0.001f);
        // A tilted air/water interface deflects the ray towards its normal.
        // The optical path starts at the actual displaced water surface.
        float2 slope = -refractionNormal.xz / max(refractionNormal.y,0.40f);
        float2 shift = 0.25f * min(submerged,4.0f) * slope;
        float3 rayShift = mul(float3(shift.x,0.0f,shift.y),(float3x3)view);
        float2 ndc = float2(2.0f*uv.x-1.0f,1.0f-2.0f*uv.y);
        float2 delta = (rayShift.xy * float2(projection._11,projection._22) - ndc*rayShift.z)
            / max(sceneDepth+rayShift.z,0.01f);
        float2 offset = delta*float2(0.5f,-0.5f)*(1.0f-depthEdgeStability);
        candidate = uv + lerp(oldOffset,offset,local);
    } else {
        local = 0.0f;
    }
    float2 refractCandidateUv = saturate(candidate);
    float refractCandidateDepth = depthTexture.Sample(depthSampler,refractCandidateUv).r;
    float candidateSceneDepth = ViewDepthFromHardwareDepth(refractCandidateDepth,refractCandidateUv);
    float oldValidity = smoothstep(0.06f,0.72f,candidateSceneDepth-waterDepth) *
        (1.0f-depthEdgeStability*0.82f);
    // Accept the probed texel only if it contains submerged opaque geometry.
    float safe = all(candidate==refractCandidateUv) && refractCandidateDepth<1.0f &&
        candidateSceneDepth>waterDepth ? 1.0f : 0.0f;
    float refractionValidity = lerp(oldValidity,safe,local);
    float2 refractUv = lerp(uv,refractCandidateUv,refractionValidity);
    float refractedSceneDepth = lerp(sceneDepth,candidateSceneDepth,refractionValidity);
)LINE";

inline std::string Source(std::string source)
{
    const auto first=source.find(begin);
    const auto last=source.find(end,first);
    if(first==std::string::npos || last==std::string::npos ||
        source.find(begin,first+1)!=std::string::npos || source.find(end,last+1)!=std::string::npos)
        return {};
    source.replace(first,last-first,block);
    return source;
}
}

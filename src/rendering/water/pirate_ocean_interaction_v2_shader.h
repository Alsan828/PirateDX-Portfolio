#pragma once

// R is signed height in world units. G is vertical velocity in world units/s,
// so changing the fixed step does not reinterpret a stored previous height.
inline constexpr const char* kOceanInteractionStepShader = R"HLSL(
Texture2D<float2> sourceField : register(t0);
RWTexture2D<float2> targetField : register(u0);
cbuffer WaveStep : register(b0)
{
    int2 sourceOffset;
    int integrate;
    int impulseCount;
    float2 worldCorner;
    float cellWidth;
    float dt;
    float accelerationDt;
    float velocityDecay;
    float2 reserved;
    float4 impulses[8]; // centre XZ, reciprocal world radius, signed world height
    float4 sweeps[8]; // previous endpoint relative to centre in radii, inverse squared length
};

bool Inside(int2 p, int2 size)
{
    return all(p >= 0) && all(p < size);
}

float HeightAt(int2 source, int2 target, int2 size)
{
    // A neighbor leaving either domain is exterior water. In particular, a
    // cropped cell must not send a wave back in from beyond the new domain.
    float neighbor = 0.0;
    if (Inside(source, size) && Inside(target, size))
        neighbor = sourceField.Load(int3(source, 0)).x;
    return neighbor;
}

[numthreads(8,8,1)]
void CSOceanInteractionStep(uint3 threadId : SV_DispatchThreadID)
{
    uint width, height;
    targetField.GetDimensions(width, height);
    int2 size = int2(width, height);
    int2 dst = int2(threadId.xy);
    if (!Inside(dst, size)) return;
    int2 src = dst + sourceOffset;
    float2 hv = 0;
    if (Inside(src, size)) hv = sourceField.Load(int3(src, 0));
    if (integrate == 0) {
        targetField[dst] = hv;
        return;
    }

    // Freshly revealed cells start at rest. On the NEXT tick energy can flow
    // into them. No modulo addressing or old opposite-edge history is used.
    if (Inside(src, size)) {
        int2 dx = int2(1, 0), dz = int2(0, 1);
        float lap = HeightAt(src-dx, dst-dx, size) + HeightAt(src+dx, dst+dx, size)
                  + HeightAt(src-dz, dst-dz, size) + HeightAt(src+dz, dst+dz, size) - 4.0*hv.x;
        float2 margin = min(dst, size - 1 - dst);
        float sponge = saturate(1.0 - min(margin.x, margin.y) / 24.0);
        sponge *= sponge;
        // Damping both characteristic variables within the sponge attenuates
        // an outgoing packet before it reaches the zero-height exterior.
        float edgeDecay = exp(-dt * 24.0 * sponge);
        hv.y = (hv.y + accelerationDt * lap) * velocityDecay;
        hv.x += dt * hv.y;
        hv *= edgeDecay;
    }

    float2 world = worldCorner + (float2(dst) + 0.5) * cellWidth;
    [loop] for (int i = 0; i < impulseCount; ++i) {
        float2 r = (world - impulses[i].xy) * impulses[i].z;
        float4 sweep = sweeps[i];
        r -= sweep.xy * saturate(dot(r,sweep.xy)*sweep.z);
        float kernel = saturate(1.0 - dot(r,r));
        // The radial integral of (1-u)^2 (1-4u), u=r^2, is zero on the disk.
        float profile = impulses[i].z < 0 ? 4.0*kernel-3.0 : kernel;
        hv.x += impulses[i].w * kernel * kernel * profile;
    }
    targetField[dst] = hv;
}
)HLSL";

// Prepare the displaced surface once per changed simulation frame. Bilinear
// interpolation of centred differences commutes with the difference in the
// interior. The four-cell rim tapers to zero on the same world lattice.
inline constexpr const char* kOceanInteractionSurfaceShader = R"HLSL(
Texture2D<float2> state : register(t0);
RWTexture2D<float4> surface : register(u0);
cbuffer SurfaceParameters : register(b0) {
    int4 stepFlags; float2 corner; float cellWidth; float stepTime;
};
float Height(int2 p, int2 size) {
    p=clamp(p,0,size-1);
    int2 border=min(p,size-1-p);
    float fade=smoothstep(0.0f,4.0f,min(border.x,border.y)+.5f);
    return clamp(state.Load(int3(p,0)).x,-.5f,.5f)*fade;
}
[numthreads(8,8,1)]
void CSOceanInteractionSurface(uint3 tid:SV_DispatchThreadID) {
    uint w,h; surface.GetDimensions(w,h);
    int2 p=int2(tid.xy), size=int2(w,h);
    if(any(p>=size)) return;
    float2 grad=float2(Height(p+int2(1,0),size)-Height(p-int2(1,0),size),
                       Height(p+int2(0,1),size)-Height(p-int2(0,1),size))*(.5f/cellWidth);
    surface[p]=float4(Height(p,size),grad,state.Load(int3(p,0)).y);
}
)HLSL";

// Partial coverage resolve for close characters. Keep the opaque scene at its
// original resolution and test every foreground sample against its real depth.
Texture2D<float4> detailColour : register(t0);
Texture2D<float4> detailMask : register(t1);
Texture2D<float> detailZ : register(t2);
Texture2D<float> publicZ : register(t3);
float4 SheetVS(uint id : SV_VertexID) : SV_Position
{
    return float4(float2((id << 1) & 2, id & 2)*float2(2.f,-2.f)+float2(-1.f,1.f),0.f,1.f);
}
struct Result
{
    float4 rgb : SV_Target0;
    float4 mask : SV_Target1;
    float depth : SV_Depth;
};
Result SheetPS(float4 pos : SV_Position)
{
    uint2 pixel=uint2(pos.xy);
    uint2 origin=pixel*2;
    const uint2 a=origin;
    const uint2 b=origin+uint2(1,0);
    const uint2 c=origin+uint2(0,1);
    const uint2 d=origin+uint2(1,1);
    float4 z=float4(detailZ.Load(int3(a,0)), detailZ.Load(int3(b,0)),
                    detailZ.Load(int3(c,0)), detailZ.Load(int3(d,0)));
    float nearest=min(min(z.x,z.y),min(z.z,z.w));
    [branch] if(nearest>=1.f)discard;
    float depth=publicZ.Load(int3(pixel,0));
    float4 hit=step(z,min(depth,0.99999988f).xxxx);
    float n=dot(hit,1.f.xxxx);
    [branch] if(n<.5f)discard;
    // Colour is averaged in the same linear space in which the characters are lit.
    float3 radiance=detailColour.Load(int3(a,0)).rgb*hit.x+detailColour.Load(int3(b,0)).rgb*hit.y+
                    detailColour.Load(int3(c,0)).rgb*hit.z+detailColour.Load(int3(d,0)).rgb*hit.w;
    float4 m0=detailMask.Load(int3(a,0));
    float4 m1=detailMask.Load(int3(b,0));
    float4 m2=detailMask.Load(int3(c,0));
    float4 m3=detailMask.Load(int3(d,0));
    float4 masks=m0*hit.x+m1*hit.y+m2*hit.z+m3*hit.w;
    Result result;
    result.rgb=float4(radiance/n,n*.25f);
    // Never interpolate the material class with empty samples or the contour.
    result.mask=float4(masks.rgb/n,nearest==z.x?m0.a:nearest==z.y?m1.a:nearest==z.z?m2.a:m3.a);
    result.depth=nearest;
    return result;
}

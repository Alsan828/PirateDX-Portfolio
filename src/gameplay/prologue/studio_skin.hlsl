// All levels use the same rest-space face deltas and bones. No texture lookup is needed here.
// Rows match XMMATRIX. Byte offsets follow the checked records in studio_asset.h.
cbuffer Performance : register(b0) {
    row_major float4x4 Bone[96];
    float4 Expression[12];
    uint4 Tables;   // offsets of charts, skin, offset table and deltas
    uint4 Draw;     // first index in order, count, actor and contour toggle
};
ByteAddressBuffer Data : register(t0);
RWByteAddressBuffer Body : register(u0);
RWByteAddressBuffer Basis : register(u1);
RWByteAddressBuffer Lines : register(u2);
float3 unitVector(float3 v) {
    return v*rsqrt(max(dot(v,v),1.e-30f));
}
[numthreads(64,1,1)]
void main(uint3 index : SV_DispatchThreadID) {
    const uint i=index.x;
    if (i>=Draw.y) return;
    const uint chart=Tables.x+Data.Load((Draw.x+i)*4)*48;
    const uint pointIndex=Data.Load(chart+40);
    const uint pt=Tables.y+pointIndex*44;
    const uint2 influence=Data.Load2(Tables.z+pointIndex*8);
    float3 rest=asfloat(Data.Load3(pt));
    [loop] for(uint k=0;k<influence.y;++k) {
        const uint4 entry=Data.Load4(Tables.w+16*(influence.x+k));
        const float amount=Expression[entry.x>>2][entry.x&3];
        rest+=asfloat(entry.yzw)*amount;
    }
    const float4 w=asfloat(Data.Load4(pt+12));
    const uint js=Data.Load(pt+40);
    const uint4 j=uint4(js,js>>8,js>>16,js>>24)&255;
    float4x4 T=Bone[j.x];
    [branch] if(w.y>0) {
        T=T*w.x+Bone[j.y]*w.y;
        [branch] if(w.z>0)T+=Bone[j.z]*w.z;
        [branch] if(w.w>0)T+=Bone[j.w]*w.w;
    }
    const float4 pos=mul(float4(rest,1.f),T);
    const float3 n=unitVector(mul(asfloat(Data.Load3(chart)),(float3x3)T));
    const float4 t=asfloat(Data.Load4(chart+12));
    const float3 tx=mul(t.xyz,(float3x3)T);
    const float3 tangent=unitVector(tx-n*dot(tx,n));
    const uint codes=Data.Load(chart+44);
    const float shade=float((codes>>16)&255u)*(1.f/65536.f);
    const float sky=2.f+4096.f*Draw.z+float(codes>>24);
    const float4 pigment=float4(19.75f+shade,16.f+asfloat(Data.Load(chart+36)),sky,1.f);
    const float2 flags=float2(-float(codes&255)/255.f,-20.f-float((codes>>8)&255)/255.f);
    Body.Store3(i*44,asuint(pos.xyz/pos.w));
    Body.Store4(i*44+12,asuint(pigment));
    Body.Store2(i*44+28,Data.Load2(chart+28));
    Body.Store2(i*44+36,asuint(flags));
    Basis.Store3(i*28,asuint(n));
    Basis.Store4(i*28+12,asuint(float4(tangent,t.w)));
    if (Draw.w) {
        const float3 outward=unitVector(mul(asfloat(Data.Load3(pt+28)),(float3x3)T));
        Lines.Store3(i*28,asuint(outward));
        Lines.Store4(i*28+12,asuint(float4(1.f,0.f,0.f,1.f)));
    }
}


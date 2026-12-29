// Nightwatch. The ship's moving textiles and both wearable giants share a
// read-only chart, with different kernels for sails and dual quaternion skinning.
struct Motor { float4 r; float4 d; };
cbuffer Frame : register(b0) {
    Motor bones[96];
    uint4 info;       // vertex count, link byte offset, 0 sea 1 sky 2 sail 3 flag 4 hem, home
    float4 weather;   // phase, load, wear, unused
};
ByteAddressBuffer bindChart : register(t0);
RWByteAddressBuffer surface : register(u0);
RWByteAddressBuffer vectors : register(u1);
uint4 splitBytes(uint v){ return (v.xxxx>>uint4(0,8,16,24))&255u; }
float3 turn(float3 p, float4 q) {
    float3 t=2.f*cross(q.xyz,p);
    return p+q.w*t+cross(q.xyz,t);
}
[numthreads(64,1,1)]
void CSForm(uint i : SV_DispatchThreadID) {
    if(i>=info.x)return;
    uint pos=i*48;
    float3 p=asfloat(bindChart.Load3(pos));
    float3 n=asfloat(bindChart.Load3(pos+12));
    float4 t=asfloat(bindChart.Load4(pos+24));
    uint2 link=bindChart.Load2(info.y+i*8);
    uint4 j=splitBytes(link.x),w=splitBytes(link.y);

    // The final four register pairs are transient bind-space contacts.
    // Update the surface derivatives with the same compact bump as the
    // position to keep moving highlights on the dent.
    [loop] for(uint h=0;h<(uint)weather.x;h++) {
        Motor hit=bones[92+h];
        float3 q=p-hit.r.xyz;
        float u=saturate(1.f-dot(q,q)*hit.r.w);
        float3 g=(-6.f*hit.r.w*u*u)*q;
        p+=hit.d.xyz*(u*u*u);
        t.xyz+=hit.d.xyz*dot(g,t.xyz);
        n-=g*(dot(n,hit.d.xyz)/max(.4f,1.f+dot(g,hit.d.xyz)));
    }
    if(weather.x>0.f){n=normalize(n);t.xyz=normalize(t.xyz);}
    Motor a=bones[j.x];
    if(w.x!=255) {
        float4 r=a.r*float(w.x),d=a.d*float(w.x);
        [unroll] for(uint k=1;k<4;++k) {
            if(w[k]) {
                Motor b=bones[j[k]];
                float c=float(w[k])*(dot(a.r,b.r)<0.f?-1.f:1.f);
                r+=b.r*c;d+=b.d*c;
            }
        }
        float norm=rsqrt(max(1e-16f,dot(r,r)));
        a.r=r*norm;a.d=d*norm;
    }
    float3 movement=2.f*(a.r.w*a.d.xyz - a.d.w*a.r.xyz + cross(a.r.xyz,a.d.xyz));
    float3 at=turn(p,a.r)+movement;
    surface.Store3(i*44,asuint(at));
    surface.Store4(i*44+12,asuint(1.f.xxxx));
    surface.Store2(i*44+28,bindChart.Load2(pos+40));
    surface.Store2(i*44+36,asuint(float2(0,info.z==1?-33.f:-32.f)));
    vectors.Store3(i*28,asuint(turn(n,a.r)));
    vectors.Store4(i*28+12,asuint(float4(turn(t.xyz,a.r),t.w)));
}
[numthreads(64,1,1)]
void CSCanvas(uint i : SV_DispatchThreadID) {
    if(i>=info.x)return;
    uint pos=i*48;
    float3 p=asfloat(bindChart.Load3(pos));
    uint2 lk=bindChart.Load2(info.y+i*8);
    uint4 link=splitBytes(lk.x);
    bool flag=info.z==3;
    float phase=weather.x,load=weather.y,wear=weather.z;
    float u=float(link.w)/255.f,y=float(link.z)/255.f;
    precise float wavePhase=phase+p.y*.91f+p.x*.57f-p.z*.7f;
    precise float wrapPhase=phase*1.57f+p.y*2.7f+p.z*2.f;
    float ripple=sin(wavePhase);
    float flex=(float(link.x)/255.f)*load;
    float flutter=sin(wrapPhase);
    if(flag||link.y)p.x+=flex*(ripple+.29f*flutter);
    else p.z+=flex*(ripple+.29f*flutter);
    p.y+=flex*(flag?.48f:.13f)*flutter;
    float loose=4.f*u*(1.f-u)*(1.f-y);
    float strain=wear*loose;
    p.y-=.12f*strain;
    float coverage=1.f;
    float tear=float(lk.y&255u)/255.f;
    if(wear>0.f && info.z==2){
        coverage=saturate(.505f+(tear-wear)*5.7f);
        float flap=max(0.f,1.f-abs(wear-tear)*7.f)*wear;
        p.y+=.043f*flap*flutter;
        if(link.y)p.x+=.092f*flap*flutter;
        else p.z+=.092f*flap*flutter;
    }
    float soot=1.f-.34f*strain-.26f*(1.f-coverage);
    surface.Store3(i*44,asuint(p));
    surface.Store4(i*44+12,asuint(float4(soot,flag?.5f:1.f,info.w!=0?2.f:1.f,coverage)));
    surface.Store2(i*44+28,bindChart.Load2(pos+40));
    surface.Store2(i*44+36,asuint(float2(0,-30.f-wear)));
}


#pragma once

#include "../atmosphere/pirate_cloud_altitude.h"
// Short gravity waves in the voyage coordinate system. The CPU seeds a stationary distribution once.
// Both directions of a travelling mode are evolved on the GPU. Directional
// spreading changes the energy, never the phase or orientation of the grid.
namespace WindSea {
constexpr UINT Side = 256, Bands = 3;
// Heights and slopes occupy three layers. The two geometric bands also
// supply in-plane displacement and the symmetric compression tensor.
constexpr UINT Layers = Bands + 2;
constexpr float Gravity = 9.81f*PirateCloudAltitude::WorldUnitsPerMetre;
static_assert(Gravity>4.53318f && Gravity<4.53320f);
constexpr float Period[Bands] = { 57.0f, 8.625f, 181.25f };
constexpr float SlopeRms[Bands] = { .142f, .102f, .109f };
constexpr float OffshorePeriod[Bands]={697.25f,223.625f,2117.50f};
constexpr float OffshoreRms[Bands]={.094f,.102f,.071f};

inline constexpr const char* kWindSeaTransform = R"WINDFFT(
cbuffer WindSeaStep : register(b3) {
    float4 dispersion; // normalized wind xz, seconds, gravity
    float4 periods;    // independent patch widths in world units
};
Texture2DArray<float4> modes : register(t46);
RWTexture2DArray<float4> result : register(u2);
groupshared float4 strip[256];

float2 Cmul(float2 a,float2 b) {
    return float2(a.x*b.x-a.y*b.y,a.x*b.y+a.y*b.x);
}
float2 TimesI(float2 z) { return float2(-z.y,z.x); }

float4 Evolve(uint2 bin, uint layer) {
    uint band=layer<3u?layer:(layer-3u)*2u;
    float4 seed=modes.Load(int4(bin,band,0));
    int2 n=int2((bin+128u)&255u)-128;
    float2 k=float2(n)*(6.28318530718/periods[band]);
    float m=max(length(k),.0001);
    float2 unit=k/m;
    float alignment=dot(unit,dispersion.xy);
    float2 d=saturate(float2(alignment,-alignment));
    float2 d4=(d*d)*(d*d);
    // On long fetch, the shortest ripples can still run across the larger
    // packets. Put more of the intermediate energy into the wind direction.
    // Both distributions have the same angular integral as the original.
    float crossEnergy=saturate(1-alignment*alignment);
    float2 crest=.012+7.615*d4*d4*d4+.118*crossEnergy;
    float2 facets=.039+5.605*d4*d4+.249*crossEnergy;
    float2 spread=lerp(crest,facets,smoothstep(4.6,16.5,m));
    [branch] if(band==2u) {
        // A longer train narrows around the local wind, with a second
        // oblique fetch. The seed remains fixed across changes in wind.
        float2 beam=float2(-dispersion.y,dispersion.x);
        float across=dot(unit,.796084*dispersion.xy+.605186*beam);
        float2 b=saturate(float2(across,-across));
        float2 b4=b*b*b*b;
        spread=.026+5.30*d4*d4+1.32*b4*b*b;
    }
    // Shorter chop grows across a longer wind sea. Allow a
    // secondary fetch and split its distribution on either
    // side of the main fetch. Use the same modes at all sample ages
    // so that the ridges and the aeration they leave travel together.
    [branch] if(periods.x>500.f || band!=1u) {
        float lateral=dot(unit,float2(-dispersion.y,dispersion.x));
        float port=.7038453f*alignment-.7103533f*lateral;
        float starboard=.7960838f*alignment+.6051864f*lateral;
        float2 p=saturate(float2(port,-port));
        float2 s=saturate(float2(starboard,-starboard));
        float2 p3=p*p*p;
        float2 s3=s*s*s;
        float balance=band==2u?.604f:lerp(.47f,.68f,smoothstep(.12f,.74f,m));
        // Integral of a positive cosine to the sixth power over a
        // full turn is 5/32 of a turn. Conserve the angular mean of
        // each original band before accounting for finite grid error.
        float2 side=.021f+(band==2u?5.98950f:5.81708f)*lerp(s3*s3,p3*p3,balance);
        // A secondary swell arrives at a different heading. Spread
        // its middle scales where the old deep and running bands
        // reinforced one another into parallel trains. Keep the
        // longest gravity waves directional across the open fetch.
        float splitting=smoothstep(.027f,.109f,m);
        float fan=band==2u?lerp(.207f,.516f,splitting):
            lerp(.477f,.553f,smoothstep(.12f,1.1f,m));
        // A tight wind train breaks into shorter pieces with an
        // oblique group. Keep the same transform for displacement,
        // compression, reflection, and the older ages of the film.
        if(periods.x<500.f) {
            balance=band==2u?.72f:.55f;
            side=.021f+(band==2u?5.98950f:5.81708f)*lerp(s3*s3,p3*p3,balance);
            fan=band==2u?.672f:lerp(.47f,.22f,smoothstep(2.f,5.85f,m));
        }
        spread=lerp(spread,side,fan);
    }
    float2 gain=sqrt(spread);
    float2 spin;
    sincos(sqrt(dispersion.w*m)*dispersion.z,spin.y,spin.x);
    // Seed stores |k| A(k) and conj(|k| A(-k)). Project to a Hermitian
    // spectrum at this time, before packing the four real output fields.
    // Prevent driver reassociation between cold and warm variants. A tiny
    // phase difference near a half boundary can survive for seconds in foam.
    precise float2 z=.5*(gain.x*Cmul(seed.xy,spin*float2(1,-1))+gain.y*Cmul(seed.zw,spin));
    // For each wave component H, the lateral orbit i k/|k| H has a
    // quarter cycle lead. Its negative derivative is the symmetric tensor
    // C=(k k^T / |k|) H. Both come from the identical complex phase.
    precise float2 slope=TimesI(z)*unit.x-z*unit.y;
    // Integral samples at fixed ages, back-advected with the surface drift.
    // A wind change rotates the fetch continuously. Both travelling
    // populations keep their own dispersion sign but share this drift.
    // The near-water transform still stores the full displacement tensors.
    [branch] if(layer>=3u && periods.w>.5f) {
        float4 age=float4(.28f,.68f,1.27f,2.18f);
        float frequency=sqrt(dispersion.w*m);
        float drift=.441f*m*alignment;
        float4 sa,ca,sb,cb;
        sincos(age*(frequency-drift),sa,ca);
        sincos(age*(-frequency-drift),sb,cb);
        float2 forward=.5f*gain.x*Cmul(seed.xy,spin*float2(1.f,-1.f));
        float2 backward=.5f*gain.y*Cmul(seed.zw,spin);
        float4 realPart=ca*forward.x-sa*forward.y+cb*backward.x-sb*backward.y;
        float4 imagPart=sa*forward.x+ca*forward.y+sb*backward.x+cb*backward.y;
        // Compression plus the steepness of the up-running face.
        float4 realLoad=realPart+(.26f*alignment)*imagPart;
        float4 imagLoad=imagPart-(.26f*alignment)*realPart;
        // Four Hermitian inputs, packed as two complex transforms.
        return float4(realLoad.x-imagLoad.y,imagLoad.x+realLoad.y,
                      realLoad.z-imagLoad.w,imagLoad.z+realLoad.w);
    }
    if(layer>=3u) {
        precise float2 compression=unit.x*(unit.x*z+unit.y*TimesI(z));
        precise float4 orbit=float4(slope/m,compression);
        return orbit;
    }
    // Czz follows from tr(C) = |k| H. Preserve the RMS of the former
    // foam signal in .w. The finest band retains its curvature weighting.
    float scale=band==0u?.741:(band==2u?.347:length(float2(n))/52.);
    precise float2 heightAndCompression=z/m+TimesI(z)*scale;
    return float4(slope,heightAndCompression);
}

// Inverse DFT in two passes. Seeds already have physical amplitudes, so
// the inverse is an unnormalised sum. Each butterfly has exactly one owner.
void Inverse(uint id, float4 lo, float4 hi, uint rowIndex, uint band) {
    strip[reversebits(id)>>24]=lo;
    strip[reversebits(id+128)>>24]=hi;
    [unroll] for(uint halfWidth=1;halfWidth<256;halfWidth*=2) {
        GroupMemoryBarrierWithGroupSync();
        uint j=id&(halfWidth-1);
        uint a=2*(id-j)+j;
        uint b=a+halfWidth;
        float2 w;
        sincos(3.14159265359*float(j)/float(halfWidth),w.y,w.x);
        float4 even=strip[a],odd=strip[b];
        precise float4 delta=float4(Cmul(odd.xy,w),Cmul(odd.zw,w));
        precise float4 sum=even+delta,difference=even-delta;
        strip[a]=sum;
        strip[b]=difference;
    }
    GroupMemoryBarrierWithGroupSync();
    // The intermediate is transposed to keep both reads coalesced.
    result[uint3(rowIndex,id,band)]=strip[id];
    result[uint3(rowIndex,id+128,band)]=strip[id+128];
}
[numthreads(128,1,1)]
void CSWindRows(uint3 group:SV_GroupID,uint id:SV_GroupIndex) {
    uint y=group.x,band=group.y;
    Inverse(id,Evolve(uint2(id,y),band),Evolve(uint2(id+128,y),band),y,band);
}
[numthreads(128,1,1)]
void CSWindColumns(uint3 group:SV_GroupID,uint id:SV_GroupIndex) {
    uint x=group.x,band=group.y;
    Inverse(id,modes.Load(int4(id,x,band,0)),modes.Load(int4(id+128,x,band,0)),x,band);
}
)WINDFFT";

struct Seed {
    static unsigned Mix(unsigned x) {
        x^=x>>16; x*=0x7feb352du; x^=x>>15; x*=0x846ca68bu; x^=x>>16;
        return x;
    }
    static float Uniform(unsigned x) {return (float(Mix(x)>>9)+.5f)*(1.f/8388608.f);}
    static float Ramp(float x) {
        x=std::clamp(x,0.f,1.f); return x*x*(3.f-2.f*x);
    }
    std::vector<XMFLOAT4> data;
    explicit Seed(bool offshore=false):data(Side*Side*Bands) {
        for(unsigned band=0;band<Bands;++band) {
            auto* plane=data.data()+band*Side*Side;
            double sum=0;
            for(unsigned y=0;y<Side;++y)for(unsigned x=0;x<Side;++x) {
                const int i=int((x+128u)&255u)-128, j=int((y+128u)&255u)-128;
                const float r=std::sqrt(float(i*i+j*j));
                // Equal slope variance per octave in the equilibrium range.
                // Smooth rolloffs remove the fundamental tile and Nyquist axes.
                // Long fetch uses independent supports. Leave overlapping
                // shoulders in log wavelength instead of isolated peaks.
                const float low=offshore ? (band==2?9.4f:(band?11.8f:8.8f)) :
                    (band==2?5.8f:(band?8.f:4.2f));
                // Fill the gap between the long swell and the short chop.
                // Cut off before the first chop band acquires full weight.
                const float high=offshore ?
                    (band==2 ? Ramp((r-32.f)/23.f) :
                     (band ? Ramp((r-69.f)/32.f) : Ramp((r-54.f)/35.f))) :
                    (band==2 ? Ramp((r-22.f)/16.f):Ramp((r-77.f)/32.f));
                const float window=Ramp((r-low)/low)*(1.f-high);
                unsigned index=y*Side+x;
                unsigned key=(index+band*Side*Side)*2u+(offshore?0x795ccb37u:0x7135fa09u);
                float phi=6.28318530718f*Uniform(key);
                float m=window*std::sqrt(-std::log(Uniform(key+1u)))/std::max(r,1.f);
                plane[index]={m*std::cos(phi),m*std::sin(phi),0,0};
                sum+=double(m)*m;
            }
            // Real part of independent travelling waves keeps half their power.
            const float target=offshore?OffshoreRms[band]:SlopeRms[band];
            const float gain=target*std::sqrt(2.f/(.93f*float(sum)));
            for(unsigned k=0;k<Side*Side;++k){plane[k].x*=gain;plane[k].y*=gain;}
            for(unsigned y=0;y<Side;++y)for(unsigned x=0;x<Side;++x) {
                const auto& opposite=plane[((Side-y)&255u)*Side+((Side-x)&255u)];
                auto& value=plane[y*Side+x];
                value.z=opposite.x;value.w=-opposite.y;
            }
        }
    }
};
struct Field {
    ComPtr<ID3D11ShaderResourceView> read;
    ComPtr<ID3D11UnorderedAccessView> write;
    void Create(ID3D11Device* d,const Seed* spectrum,bool mips,UINT count=Layers) {
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width=desc.Height=Side;desc.MipLevels=mips?9:1;desc.ArraySize=spectrum?Bands:count;
        desc.SampleDesc.Count=1;
        desc.Format=mips?DXGI_FORMAT_R16G16B16A16_FLOAT:DXGI_FORMAT_R32G32B32A32_FLOAT;
        desc.Usage=spectrum?D3D11_USAGE_IMMUTABLE:D3D11_USAGE_DEFAULT;
        desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;
        if(!spectrum)desc.BindFlags|=D3D11_BIND_UNORDERED_ACCESS;
        if(mips){desc.BindFlags|=D3D11_BIND_RENDER_TARGET;desc.MiscFlags=D3D11_RESOURCE_MISC_GENERATE_MIPS;}
        D3D11_SUBRESOURCE_DATA init[Bands]{};
        if(spectrum)for(UINT i=0;i<Bands;++i) {
            init[i].pSysMem=spectrum->data.data()+Side*Side*i;
            init[i].SysMemPitch=Side*sizeof(XMFLOAT4);
        }
        ComPtr<ID3D11Texture2D> texture;
        ThrowIfFailed(d->CreateTexture2D(&desc,spectrum?init:nullptr,&texture),"Wind sea array");
        ThrowIfFailed(d->CreateShaderResourceView(texture.Get(),nullptr,&read),"Wind sea SRV");
        if(!spectrum) {
            D3D11_UNORDERED_ACCESS_VIEW_DESC u{};
            u.Format=desc.Format;u.ViewDimension=D3D11_UAV_DIMENSION_TEXTURE2DARRAY;
            u.Texture2DArray.ArraySize=desc.ArraySize;
            ThrowIfFailed(d->CreateUnorderedAccessView(texture.Get(),&u,&write),"Wind sea UAV");
        }
    }
};
inline Field initial,halfTransform,surface,offshoreInitial,offshore,outerFilm;
// The native material and atmospheric composite can both need the same
// filtered short waves. The field is a pure function of the immutable
// spectrum, wind direction and time. Do not repeat its FFT for a second
// consumer of those exact inputs. No temporal approximation is involved.
struct OffshoreFilmKey {
    ID3D11DeviceContext* owner=nullptr;
    float x=0,z=0,seconds=0;
};
inline OffshoreFilmKey filmKey;
inline ComPtr<ID3D11SamplerState> offshoreWrap;
inline ComPtr<ID3D11Buffer> domeFrame;
inline ComPtr<ID3D11Buffer> step;
inline ComPtr<ID3D11ComputeShader> rows,columns;
struct StepData { XMFLOAT4 windTime,periods; };
static_assert(sizeof(StepData)==32);
inline void Init(ID3D11Device* d) {
    Seed modes;
    const Seed deep(true);
    offshoreInitial.Create(d,&deep,false);
    offshore.Create(d,nullptr,true,Layers);
    outerFilm.Create(d,nullptr,true,Layers);
    filmKey={};
    D3D11_SAMPLER_DESC filter{};
    filter.Filter=D3D11_FILTER_ANISOTROPIC;filter.MaxAnisotropy=8;
    filter.AddressU=filter.AddressV=filter.AddressW=D3D11_TEXTURE_ADDRESS_WRAP;
    filter.MaxLOD=D3D11_FLOAT32_MAX;filter.ComparisonFunc=D3D11_COMPARISON_NEVER;
    ThrowIfFailed(d->CreateSamplerState(&filter,&offshoreWrap),"Offshore wave filter");
    initial.Create(d,&modes,false);halfTransform.Create(d,nullptr,false);surface.Create(d,nullptr,true);
    auto create=[&](const char* name,ID3D11ComputeShader** cs){
        auto code=CompileShader(kWindSeaTransform,name,"cs_5_0");
        ThrowIfFailed(d->CreateComputeShader(code->GetBufferPointer(),code->GetBufferSize(),nullptr,cs),name);
    };
    create("CSWindRows",rows.ReleaseAndGetAddressOf());
    create("CSWindColumns",columns.ReleaseAndGetAddressOf());
    D3D11_BUFFER_DESC desc{};desc.BindFlags=D3D11_BIND_CONSTANT_BUFFER;desc.ByteWidth=sizeof(StepData);
    ThrowIfFailed(d->CreateBuffer(&desc,nullptr,&step),"Wind sea constants");
    desc.ByteWidth=sizeof(XMFLOAT4);
    ThrowIfFailed(d->CreateBuffer(&desc,nullptr,&domeFrame),"Offshore reflected sky");
}
inline void Release() {
    offshoreInitial={};offshore={};outerFilm={};offshoreWrap.Reset();domeFrame.Reset();
    filmKey={};
    initial={};halfTransform={};surface={};step.Reset();rows.Reset();columns.Reset();
}
// Called inside Whitewater::Dispatch, which saves/restores CS and u2.
// Bindings scopes t46 on the pixel stage and releases it before writing.
// Run both transforms on the same scratch array. The two outputs are
// independent. In the offshore fields the two extra planes hold the
// recent history of compression instead of deck displacement tensors.
inline void Transform(ID3D11DeviceContext* c,float x,float z,float timeSeconds,
                      const float* widths,const Field& spectrum,Field& output,UINT count,bool history=false) {
    ComPtr<ID3D11Buffer> oldStep;
    ComPtr<ID3D11ShaderResourceView> oldField;
    c->CSGetConstantBuffers(3,1,&oldStep);c->CSGetShaderResources(46,1,&oldField);
    const float norm=1.f/std::sqrt(std::max(.000001f,x*x+z*z));
    const StepData data{{x*norm,z*norm,timeSeconds,Gravity},{widths[0],widths[1],widths[2],history?1.f:0.f}};
    c->UpdateSubresource(step.Get(),0,nullptr,&data,0,0);
    c->CSSetConstantBuffers(3,1,step.GetAddressOf());
    c->CSSetShaderResources(46,1,spectrum.read.GetAddressOf());
    c->CSSetUnorderedAccessViews(2,1,halfTransform.write.GetAddressOf(),nullptr);
    c->CSSetShader(rows.Get(),nullptr,0);c->Dispatch(Side,count,1);
    c->CSSetUnorderedAccessViews(2,1,output.write.GetAddressOf(),nullptr);
    c->CSSetShaderResources(46,1,halfTransform.read.GetAddressOf());
    c->CSSetShader(columns.Get(),nullptr,0);c->Dispatch(Side,count,1);
    ID3D11UnorderedAccessView* empty=nullptr;
    c->CSSetUnorderedAccessViews(2,1,&empty,nullptr);
    c->CSSetShaderResources(46,1,oldField.GetAddressOf());c->CSSetConstantBuffers(3,1,oldStep.GetAddressOf());
    c->GenerateMips(output.read.Get());
}
inline void Update(ID3D11DeviceContext* c,float x,float z,float timeSeconds) {
    Transform(c,x,z,timeSeconds,Period,initial,surface,Layers);
}
inline void PrepareFilm(ID3D11DeviceContext* c,float x,float z,float seconds) {
    if(c==filmKey.owner && x==filmKey.x && z==filmKey.z && seconds==filmKey.seconds)return;
    Transform(c,x,z,seconds,Period,initial,outerFilm,Layers,true);
    filmKey={c,x,z,seconds};
}

// Only high-camera voyage composites sample the long-fetch field. The
// normal water draw keeps its original UAV, scratch, shader and material.
struct OffshoreView {
    ID3D11DeviceContext* context=nullptr;
    ComPtr<ID3D11ShaderResourceView> prior;
    ComPtr<ID3D11SamplerState> priorSampler;
    ComPtr<ID3D11ShaderResourceView> priorDome,priorFilm,priorCells;
    ComPtr<ID3D11Buffer> priorFrame;
    OffshoreView(ID3D11DeviceContext* c,const XMFLOAT4& eye,bool used,
                 ID3D11ShaderResourceView* clouds,const XMFLOAT4& origin,ID3D11ShaderResourceView* cells) {
        if(!used || !(eye.y>65.f*PirateCloudAltitude::WorldUnitsPerMetre) ||
           !std::isfinite(eye.w) || !offshore.read || !offshoreWrap || !rows || !columns) return;
        context=c;
        c->PSGetShaderResources(102,1,&prior);
        c->PSGetSamplers(13,1,&priorSampler);
        ComPtr<ID3D11ComputeShader> cs;
        ComPtr<ID3D11UnorderedAccessView> uav;
        c->CSGetShader(&cs,nullptr,nullptr);
        c->CSGetUnorderedAccessViews(2,1,&uav);
        const auto axis=::OceanCarrierDirection();
        Transform(c,axis.x+.001f,axis.y,eye.w,OffshorePeriod,offshoreInitial,offshore,Layers,true);
        // The whitewater sheet is asleep at altitude. Reconstruct the
        // short gravity spectrum directly from its immutable seed and
        // dispersion clock. Its separate target cannot touch hull history.
        PrepareFilm(c,axis.x+.001f,axis.y,eye.w);
        c->CSSetUnorderedAccessViews(2,1,uav.GetAddressOf(),nullptr);
        c->CSSetShader(cs.Get(),nullptr,0);
        c->PSSetShaderResources(102,1,offshore.read.GetAddressOf());
        c->PSSetSamplers(13,1,offshoreWrap.GetAddressOf());
        c->PSGetShaderResources(103,1,&priorDome);
        c->PSGetConstantBuffers(13,1,&priorFrame);
        c->UpdateSubresource(domeFrame.Get(),0,nullptr,&origin,0,0);
        c->PSSetShaderResources(103,1,&clouds);
        c->PSGetShaderResources(104,1,&priorFilm);
        c->PSSetShaderResources(104,1,outerFilm.read.GetAddressOf());
        c->PSGetShaderResources(105,1,&priorCells);
        c->PSSetShaderResources(105,1,&cells);
        c->PSSetConstantBuffers(13,1,domeFrame.GetAddressOf());
    }
    OffshoreView(const OffshoreView&)=delete;
    OffshoreView& operator=(const OffshoreView&)=delete;
    ~OffshoreView() {
        if(!context)return;
        context->PSSetShaderResources(102,1,prior.GetAddressOf());
        context->PSSetSamplers(13,1,priorSampler.GetAddressOf());
        context->PSSetShaderResources(103,1,priorDome.GetAddressOf());
        context->PSSetShaderResources(104,1,priorFilm.GetAddressOf());
        context->PSSetShaderResources(105,1,priorCells.GetAddressOf());
        context->PSSetConstantBuffers(13,1,priorFrame.GetAddressOf());
    }
};
}


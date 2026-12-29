#pragma once
// One tile in material space. R is air packing, G is the thin wet wall left
// by drained cells. BA are derivatives of a separate, periodic height band.
// Its spectrum is shorter than the analytic wind sea. No tile moves on its
// own. The renderer supplies the two coordinates and the pixel footprint.
namespace AeratedSea {
constexpr unsigned Side=512, Levels=10;
static_assert((1u<<(Levels-1))==Side);
struct Texel { unsigned char pack, rim, dx, dz; };
static_assert(sizeof(Texel)==4);
struct Tile {
    std::vector<Texel> data;
    static float Sat(float x) { return std::clamp(x,0.f,1.f); }
    static float S(float x){ x=Sat(x);return x*x*(3.f-2.f*x); }
    static unsigned char Byte(float x){return static_cast<unsigned char>(Sat(x)*255.f+.5f);}
    static float At(int x,int z,int n,unsigned salt) {
        auto i=unsigned((x%n+n)%n),j=unsigned((z%n+n)%n);
        unsigned f=i*0x85ebca6bu ^ j*0xc2b2ae35u ^ salt;
        f^=f>>16;f*=0x7feb352du;f^=f>>15;f*=0x846ca68bu;f^=f>>16;
        return float(f>>8)*(1.f/16777216.f);
    }
    static float Noise(float x,float z,int n,unsigned salt) {
        x*=float(n);z*=float(n);
        const int i=int(std::floor(x)),j=int(std::floor(z));
        float a=S(x-i),b=S(z-j);
        return (1.f-b)*((1.f-a)*At(i,j,n,salt)+a*At(i+1,j,n,salt))+
                    b*((1.f-a)*At(i,j+1,n,salt)+a*At(i+1,j+1,n,salt));
    }
    // Return a normalized distance to the nearest cell wall. Warping is
    // periodic across the tile, including the cell sites outside the edge.
    static float Edge(float x,float z,int n,unsigned salt) {
        x*=n;z*=n;
        int i=int(std::floor(x)),j=int(std::floor(z));
        float a=6.f,b=6.f;
        for(int y=j-1;y<=j+1;++y)for(int k=i-1;k<=i+1;++k) {
            float du=k+.12f+.76f*At(k,y,n,salt)-x;
            float dv=y+.12f+.76f*At(k,y,n,salt+137u)-z;
            float d=du*du+dv*dv;
            b=std::min(b,std::max(a,d));a=std::min(a,d);
        }
        return std::sqrt(b)-std::sqrt(a);
    }
    Tile() {
        data.resize((4*Side*Side-1)/3);
        std::vector<float> height(Side*Side);
        for(unsigned j=0;j<Side;++j)for(unsigned i=0;i<Side;++i) {
            float x=(i+.5f)/Side,y=(j+.5f)/Side;
            float bend=Noise(x,y,5,193)-.5f;
            float curl=Noise(x,y,7,13)-.5f;
            float fine=Noise(x,y,28,411)-.5f;
            float p=x+.069f*bend+.010f*fine,q=y+.058f*curl+.014f*(Noise(x,y,31,7)-.5f);
            float body=Noise(p,q,9,67)-.5f;
            float fold=Noise(p+q,p-q,17,281)-.5f;
            float air=Noise(p,q,52,137)-.5f;
            float salt=At(i,j,int(Side),431)-.5f;
            float lobe=1.f-S((Edge(p,q,14,97)-.01f)/.22f);
            float network=1.f-S((Edge(p+.027f*fold,q+.019f*body,33,193)-.018f)/.24f);
            float pores=1.f-S((Edge(p,q,77,319)-.05f)/.33f);
            float density=.38f+.68f*body+.46f*fold+.34f*air+.17f*fine+.17f*salt+
                lobe*.17f+network*.17f+pores*.12f;
            float trace=(lobe*.87f+network*.76f+.33f*pores)*Sat(.66f+body+fine*.59f+salt*.36f);
            const unsigned k=i+j*Side;
            data[k]={Byte(density),Byte(trace),0,0};
            // Signed capillary slopes must have zero mean on every row and
            // column. The wrapped central difference preserves that property.
            height[k]=Noise(p,q,17,172)+.52f*Noise(q-p,p+q,29,347)
                    +.32f*Noise(p,q,79,181)+.145f*Noise(x,y,137,89);
        }
        for(unsigned j=0;j<Side;++j)for(unsigned i=0;i<Side;++i) {
            auto h=[&](unsigned x,unsigned z){return height[(x&(Side-1))+(z&(Side-1))*Side];};
            auto& t=data[i+j*Side];
            t.dx=Byte(.5f+1.62f*(h(i+1,j)-h(i-1,j)));
            t.dz=Byte(.5f+1.62f*(h(i,j+1)-h(i,j-1)));
        }
        unsigned start=0;
        for(unsigned size=Side;size>1;size/=2){
            unsigned next=start+size*size;
            for(unsigned y=0;y<size;y+=2) for(unsigned x=0;x<size;x+=2) {
                const Texel* p=&data[start+x+y*size];
                auto mean=[&](unsigned char Texel::*m){
                    return static_cast<unsigned char>((p[0].*m+p[1].*m+p[size].*m+p[size+1].*m+2)/4);
                };
                data[next+x/2+(y/2)*(size/2)]={mean(&Texel::pack),mean(&Texel::rim),mean(&Texel::dx),mean(&Texel::dz)};
            }
            start=next;
        }
    }
};
inline ComPtr<ID3D11ShaderResourceView> cells;
inline ComPtr<ID3D11SamplerState> wrap;
inline void Release(){ cells.Reset();wrap.Reset(); }
inline void Init(ID3D11Device* device) {
    Tile content;
    D3D11_SUBRESOURCE_DATA levels[Levels]{};
    unsigned offset=0;
    for(unsigned i=0;i<Levels;++i) {
        const unsigned size=Side>>i;
        levels[i].pSysMem=&content.data[offset];
        levels[i].SysMemPitch=size*sizeof(Texel);
        offset+=size*size;
    }
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width=desc.Height=Side;desc.MipLevels=Levels;desc.ArraySize=1;
    desc.SampleDesc.Count=1;desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;desc.Usage=D3D11_USAGE_IMMUTABLE;
    ComPtr<ID3D11Texture2D> tile;
    ThrowIfFailed(device->CreateTexture2D(&desc,levels,&tile),"SeaLight capillary texture");
    ThrowIfFailed(device->CreateShaderResourceView(tile.Get(),nullptr,&cells),"SeaLight capillary view");
    D3D11_SAMPLER_DESC sampler{};
    sampler.Filter=D3D11_FILTER_ANISOTROPIC;
    sampler.MaxAnisotropy=8;
    sampler.AddressU=sampler.AddressV=sampler.AddressW=D3D11_TEXTURE_ADDRESS_WRAP;
    sampler.MaxLOD=float(Levels-1);
    sampler.ComparisonFunc=D3D11_COMPARISON_NEVER;
    ThrowIfFailed(device->CreateSamplerState(&sampler,&wrap),"SeaLight capillary sampler");
}
}


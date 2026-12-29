#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <vector>

namespace CloudBrush
{
inline constexpr int Size=128,LayerCount=8;
inline constexpr float Cell=32.0f,Span=Size*Cell;
struct Layer
{
    float base=80,depth=160;
    std::array<float,Size*Size> pixels{};
    std::array<std::uint32_t,Size*Size> ink{}; // RGBA8 weights: cumulus, broken, wisps, storm.
    bool hasInk=false;
    bool hasEdits=false,hasPaint=false;
};
struct Layout
{
    float minimumX=-Span*.5f,minimumZ=-Span*.5f;
    std::array<Layer,LayerCount> layers;
    float minimumY=0,maximumY=0;
    bool hasEdits=false,hasPaint=false;
    Layout(){for(int i=0;i<LayerCount;++i)layers[i].base=80.0f+i*220.0f;}
};
using Snapshot=std::shared_ptr<const Layout>;
inline Snapshot layout=std::make_shared<Layout>();
inline std::vector<Snapshot> undo;
inline std::uint64_t revision=1;
inline bool enabled=false,editing=false,stroke=false,strokeSaved=false;
inline int mode=0,activeLayer=0,cloudType=0;
inline float radius=180,strength=.65f;
inline float rotationSpeed=0,rotationPhase=0,phaseTime=0,stormInterval=12;
inline std::uint64_t motionEpoch=1;
inline bool storm=false,renderActive=false;
inline float Phase(float time)
{
    return rotationPhase+(renderActive?rotationSpeed*.0174532925199433f*std::clamp(time-phaseTime,0.0f,.25f):0.0f);
}
inline void ResetRotation(){rotationPhase=0;++motionEpoch;}

using Ink=std::array<float,4>;
inline Ink Unpack(std::uint32_t value)
{return {float(value&255)/255,float((value>>8)&255)/255,float((value>>16)&255)/255,float(value>>24)/255};}
inline bool ValidInk(std::uint32_t value)
{return (value&255)+((value>>8)&255)+((value>>16)&255)+(value>>24)<=255;}
inline std::uint32_t Pack(Ink value)
{
    float sum=0;for(float& x:value){x=std::clamp(x,0.0f,1.0f);sum+=x;}
    const float scale=255/std::max(1.0f,sum);std::uint32_t result=0;
    for(int i=0;i<4;++i)result|=std::uint32_t(std::floor(value[i]*scale+.00001f))<<(i*8);
    // Rounding cannot manufacture more than one unit of density ownership.
    while(!ValidInk(result))for(int i=0;i<4;++i)if((result>>(i*8))&255){result-=1u<<(i*8);break;}
    return result;
}
inline std::uint32_t MixInk(std::uint32_t a,float massA,std::uint32_t b,float massB)
{
    if(massA+massB<=0)return 0;
    auto x=Unpack(a),y=Unpack(b);
    for(int i=0;i<4;++i)x[i]=(x[i]*massA+y[i]*massB)/(massA+massB);
    return Pack(x);
}
inline void RebuildBounds(Layout& value)
{
    value.hasEdits=value.hasPaint=false;value.minimumY=value.maximumY=0;
    for(const auto& layer:value.layers)
    {
        value.hasEdits|=layer.hasEdits;
        if(!layer.hasPaint)continue;
        value.minimumY=value.hasPaint?std::min(value.minimumY,layer.base):layer.base;
        value.maximumY=std::max(value.maximumY,layer.base+layer.depth);value.hasPaint=true;
    }
}
inline void RebuildLayer(Layout& value,int index)
{
    auto& layer=value.layers[index];layer.hasEdits=layer.hasPaint=layer.hasInk=false;
    for(std::size_t i=0;i<layer.pixels.size();++i){const float pixel=layer.pixels[i];
        layer.hasEdits|=pixel!=0;layer.hasPaint|=pixel>0;layer.hasInk|=layer.ink[i]!=0;}
    RebuildBounds(value);
}
inline void Rebuild(Layout& value)
{
    for(auto& layer:value.layers)
    {
        layer.hasEdits=layer.hasPaint=layer.hasInk=false;
        for(std::size_t i=0;i<layer.pixels.size();++i){const float pixel=layer.pixels[i];
            layer.hasEdits|=pixel!=0;layer.hasPaint|=pixel>0;layer.hasInk|=layer.ink[i]!=0;}
    }
    RebuildBounds(value);
}
inline bool Valid(const Layout& value)
{
    if(!std::isfinite(value.minimumX)||!std::isfinite(value.minimumZ)||
        std::abs(value.minimumX)>1000000||std::abs(value.minimumZ)>1000000)return false;
    bool any=false,paint=false;float low=0,high=0;
    for(const auto& layer:value.layers)
    {
        if(!std::isfinite(layer.base)||!std::isfinite(layer.depth)||
            layer.base<0||layer.base>2000||layer.depth<24||layer.depth>800)return false;
        bool edits=false,positive=false,ink=false;
        for(std::size_t i=0;i<layer.pixels.size();++i)
        {
            if(!ValidInk(layer.ink[i])||(layer.ink[i]!=0&&layer.pixels[i]<=0))return false;
            ink|=layer.ink[i]!=0;
        }
        if(ink!=layer.hasInk)return false;
        for(float pixel:layer.pixels)
        {
            if(!std::isfinite(pixel)||pixel < -1||pixel > 1)return false;
            edits|=pixel!=0;positive|=pixel>0;
        }
        if(edits!=layer.hasEdits||positive!=layer.hasPaint)return false;
        any|=edits;
        if(positive){low=paint?std::min(low,layer.base):layer.base;
            high=std::max(high,layer.base+layer.depth);paint=true;}
    }
    return any==value.hasEdits&&paint==value.hasPaint&&low==value.minimumY&&high==value.maximumY;
}
inline bool Equal(const Layout& a,const Layout& b)
{
    if(a.minimumX!=b.minimumX||a.minimumZ!=b.minimumZ)return false;
    for(int i=0;i<LayerCount;++i)
        if(a.layers[i].base!=b.layers[i].base||a.layers[i].depth!=b.layers[i].depth||
            a.layers[i].pixels!=b.layers[i].pixels||a.layers[i].ink!=b.layers[i].ink)return false;
    return true;
}
inline void EndStroke(){stroke=strokeSaved=false;}
inline void Remember()
{
    if(strokeSaved)return;
    if(undo.size()==32)undo.erase(undo.begin());
    undo.push_back(layout);strokeSaved=true;
}
inline void Restore(Snapshot value)
{
    if(!value||!Valid(*value))return;
    EndStroke();if(layout==value)return;
    layout=std::move(value);undo.clear();++revision;ResetRotation();
}
inline void Undo()
{
    EndStroke();if(undo.empty())return;
    layout=undo.back();undo.pop_back();++revision;
}
inline void Clear(int index=-1)
{
    EndStroke();if(index < -1||index>=LayerCount)return;
    if(index<0?!layout->hasEdits:!layout->layers[index].hasEdits)return;
    Remember();auto next=std::make_shared<Layout>(*layout);
    for(int i=0;i<LayerCount;++i)if(index<0||index==i)
    {
        next->layers[i].pixels.fill(0);next->layers[i].ink.fill(0);
        next->layers[i].hasEdits=next->layers[i].hasPaint=next->layers[i].hasInk=false;
    }
    RebuildBounds(*next);layout=std::move(next);++revision;EndStroke();
}
inline void SetLayerHeight(int index,float base,float depth)
{
    if(index<0||index>=LayerCount||!std::isfinite(base)||!std::isfinite(depth))return;
    base=std::clamp(base,0.0f,2000.0f);depth=std::clamp(depth,24.0f,800.0f);
    if(layout->layers[index].base==base&&layout->layers[index].depth==depth)return;
    EndStroke();Remember();auto next=std::make_shared<Layout>(*layout);
    next->layers[index].base=base;next->layers[index].depth=depth;RebuildBounds(*next);
    layout=std::move(next);++revision;EndStroke();
}
inline void Move(float centerX,float centerZ)
{
    if(!std::isfinite(centerX)||!std::isfinite(centerZ))return;
    auto next=std::make_shared<Layout>(*layout);
    next->minimumX=std::clamp(centerX-Span*.5f,-1000000.0f,1000000.0f);
    next->minimumZ=std::clamp(centerZ-Span*.5f,-1000000.0f,1000000.0f);
    if(next->minimumX==layout->minimumX&&next->minimumZ==layout->minimumZ)return;
    EndStroke();Remember();layout=std::move(next);++revision;EndStroke();
}
inline float Sample(const Layout& value,int index,float worldX,float worldZ,float cosine=1,float sine=0)
{
    if(index<0||index>=LayerCount)return 0;
    const float cx=value.minimumX+Span*.5f,cz=value.minimumZ+Span*.5f;
    const float dx=worldX-cx,dz=worldZ-cz;
    worldX=cx+cosine*dx+sine*dz;worldZ=cz-sine*dx+cosine*dz;
    const float u=(worldX-value.minimumX)/Span,v=(worldZ-value.minimumZ)/Span;
    if(!std::isfinite(u)||!std::isfinite(v)||u<0||v<0||u>=1||v>=1)return 0;
    const float x=u*Size-.5f,z=v*Size-.5f;
    const int ix=int(std::floor(x)),iz=int(std::floor(z));
    const float tx=x-ix,tz=z-iz;
    const auto& pixels=value.layers[index].pixels;
    const auto at=[&](int a,int b){return pixels[std::clamp(b,0,Size-1)*Size+std::clamp(a,0,Size-1)];};
    const float a=at(ix,iz)+(at(ix+1,iz)-at(ix,iz))*tx;
    const float b=at(ix,iz+1)+(at(ix+1,iz+1)-at(ix,iz+1))*tx;
    return a+(b-a)*tz;
}
inline Ink SampleInk(const Layout& value,int layer,float worldX,float worldZ,float cosine=1,float sine=0)
{
    if(layer<0||layer>=LayerCount||!value.layers[layer].hasInk)return {};
    const float cx=value.minimumX+Span*.5f,cz=value.minimumZ+Span*.5f;
    const float dx=worldX-cx,dz=worldZ-cz;
    const float u=(cx+cosine*dx+sine*dz-value.minimumX)/Span;
    const float v=(cz-sine*dx+cosine*dz-value.minimumZ)/Span;
    if(!std::isfinite(u)||!std::isfinite(v)||u<0||v<0||u>=1||v>=1)return {};
    const float x=u*Size-.5f,z=v*Size-.5f;const int ix=int(std::floor(x)),iz=int(std::floor(z));
    const float tx=x-ix,tz=z-iz;
    const auto at=[&](int a,int b){return Unpack(value.layers[layer].ink[std::clamp(b,0,Size-1)*Size+std::clamp(a,0,Size-1)]);};
    const auto a=at(ix,iz),b=at(ix+1,iz),c=at(ix,iz+1),d=at(ix+1,iz+1);Ink result{};
    for(int i=0;i<4;++i)result[i]=(a[i]+(b[i]-a[i])*tx)*(1-tz)+(c[i]+(d[i]-c[i])*tx)*tz;
    return result;
}
inline bool Dab(float x,float z,float amount)
{
    if(!editing||!enabled||!stroke||activeLayer<0||activeLayer>=LayerCount||
        !std::isfinite(x)||!std::isfinite(z)||!std::isfinite(radius)||!std::isfinite(amount))return false;
    const float r=std::clamp(radius,Cell*2,1000.0f);
    if(x+r<layout->minimumX||z+r<layout->minimumZ||
        x-r>layout->minimumX+Span||z-r>layout->minimumZ+Span)return false;
    amount=std::clamp(amount,0.0f,1.0f);if(amount==0)return false;
    auto next=std::make_shared<Layout>(*layout);
    const auto& pixels=layout->layers[activeLayer].pixels;
    auto& output=next->layers[activeLayer].pixels;
    const auto& oldInk=layout->layers[activeLayer].ink;auto& newInk=next->layers[activeLayer].ink;
    const std::uint32_t selectedInk=cloudType>0&&cloudType<=4?255u<<((cloudType-1)*8):0;
    const int x0=std::clamp(int(std::floor((x-r-layout->minimumX)/Cell)),1,Size-2);
    const int x1=std::clamp(int(std::ceil((x+r-layout->minimumX)/Cell)),1,Size-2);
    const int z0=std::clamp(int(std::floor((z-r-layout->minimumZ)/Cell)),1,Size-2);
    const int z1=std::clamp(int(std::ceil((z+r-layout->minimumZ)/Cell)),1,Size-2);
    bool changed=false;
    for(int row=z0;row<=z1;++row)for(int column=x0;column<=x1;++column)
    {
        const float dx=(layout->minimumX+(column+.5f)*Cell-x)/r;
        const float dz=(layout->minimumZ+(row+.5f)*Cell-z)/r;
        const float distance=std::sqrt(dx*dx+dz*dz);if(distance>=1)continue;
        const int index=row*Size+column;float target=mode==1?-1.0f:1.0f;
        if(mode==2)
        {
            target=0;
            for(int b=-1;b<=1;++b)for(int a=-1;a<=1;++a)target+=pixels[index+b*Size+a]/9.0f;
        }
        const float edge=1-distance,weight=amount*edge*edge*(3-2*edge);
        const float pixel=std::clamp(pixels[index]+(target-pixels[index])*weight,-1.0f,1.0f);
        std::uint32_t ink=oldInk[index];
        if(pixel<=0)ink=0;
        else if(mode==0)ink=pixels[index]<=0?selectedInk:
            MixInk(oldInk[index],pixels[index]*(1-weight),selectedInk,weight);
        else if(mode==2)
        {
            Ink average{};float mass=0;
            for(int b=-1;b<=1;++b)for(int a=-1;a<=1;++a)
            {
                const int at=index+b*Size+a;const float m=std::max(0.0f,pixels[at]);
                const auto weights=Unpack(oldInk[at]);mass+=m;
                for(int channel=0;channel<4;++channel)average[channel]+=weights[channel]*m;
            }
            if(mass>0)for(float& channel:average)channel/=mass;
            ink=MixInk(oldInk[index],std::max(0.0f,pixels[index])*(1-weight),Pack(average),std::max(0.0f,target)*weight);
        }
        changed|=pixel!=pixels[index]||ink!=oldInk[index];output[index]=pixel;newInk[index]=ink;
    }
    if(!changed)return false;
    Remember();RebuildLayer(*next,activeLayer);layout=std::move(next);++revision;return true;
}
inline std::uint64_t Hash(const Layout& value)
{
    std::uint64_t hash=14695981039346656037ull;
    const auto number=[&](float x){
        std::uint32_t bits=0;std::memcpy(&bits,&x,4);
        if((bits&0x7fffffffu)==0)bits=0; // Canonical zero for sparse preset round trips.
        for(int i=0;i<4;++i){hash^=(bits>>(i*8))&255;hash*=1099511628211ull;}
    };
    number(value.minimumX);number(value.minimumZ);
    for(const auto& layer:value.layers){number(layer.base);number(layer.depth);for(float x:layer.pixels)number(x);}
    // Zero ink keeps the accepted layout checksum exactly unchanged.
    bool typed=false;for(const auto& layer:value.layers)for(auto ink:layer.ink)typed|=ink!=0;
    if(typed)
    {
        hash^=0x49;hash*=1099511628211ull;
        for(const auto& layer:value.layers)for(auto ink:layer.ink)
            for(int i=0;i<4;++i){hash^=(ink>>(i*8))&255;hash*=1099511628211ull;}
    }
    return hash;
}
}

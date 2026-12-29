#pragma once
// Frame45 is opt-in. Keep High and its resource paths for normal startup.
namespace Frame45 {
inline bool Enabled(const wchar_t* name){
    wchar_t value[4]{};
    return GetEnvironmentVariableW(name,value,4)==1 && value[0]==L'1';
}
struct Plan {
    bool on=Enabled(L"PIRATEDX_FRAME45");
    bool shipShadows=on || Enabled(L"PIRATEDX_SHIP_SHADOWS");
    static constexpr unsigned height=720,grid=4;
    static constexpr int water=70,view=55,light=55;
    static constexpr int edge=4,cap=4,distance=2,local=5,heightCache=6000;
    static constexpr bool vertical=false;
    int pace=on && !Enabled(L"PIRATEDX_FRAME45_UNCAPPED")?72:0;
};
inline const Plan plan;

// A local high-resolution timer avoids busy waiting or changing the system
// timer period. A late frame never accumulates debt into the next one.
inline void Pace(const std::chrono::steady_clock::time_point& start){
    if(!plan.on || plan.pace<45)return;
    struct Timer {
        HANDLE event=CreateWaitableTimerExW(nullptr,nullptr,0x2u,TIMER_MODIFY_STATE|SYNCHRONIZE);
        ~Timer(){if(event)CloseHandle(event);}
    };
    static Timer timer;
    if(!timer.event)return;
    const auto used=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-start).count();
    const auto remain=1000000000LL/plan.pace-used;
    if(remain<320000LL || remain>24000000LL)return;
    LARGE_INTEGER due{};
    due.QuadPart=-(remain-130000LL)/100;
    if(SetWaitableTimer(timer.event,&due,0,nullptr,nullptr,FALSE))
        WaitForSingleObject(timer.event,25);
}


// Reserve 22.22ms for a complete presented frame. GPU timestamps include
// command gaps and may arrive out of order. Act only on fresh observations.
// Dropping one lighting tier reuses all attachments, geometry and history.
struct Budget {
    uint64_t last=0,generation=0;
    unsigned height=0,scale=70,seed=0;
    unsigned pressure=0,recovery=0,settle=0,stable=0;
    float average=16.f,spread=1.f;
    bool live=false;
    void Reset(){live=false;}
    UINT Water()const{return !live?UINT(plan.water):scale;}
    UINT Size()const{return height;}
    void Observe(){
        if(!GetEnvironmentVariableW(L"PIRATEDX_UI_VALIDATION_DIRECTORY",nullptr,0))return;
        char msg[112]{};
        std::snprintf(msg,sizeof msg,"frame=%llu height=%u lighting=%u estimate=%.2f spread=%.2f",
            last,height,scale,average,spread);
        WriteRuntimeDiagnostic("frame45_budget",msg);
    }
    UINT Choose(uint64_t frame,uint64_t id,unsigned world,bool valid,uint64_t sample,float ms,bool surface){
        if(!live || seed!=world || frame<last){
            *this=Budget{};
            live=true;seed=world;last=frame;generation=id;
            height=std::clamp((plan.height/9u)*9u,576u,810u);
            scale=unsigned(plan.water);
            Observe();
        }
        if(generation!=id){
            generation=id;last=frame;
            settle=9;pressure=recovery=stable=0;
            average=16.f;spread=1.f;
        }
        if(!valid || sample<=last || sample>frame || frame-sample>48u ||
           !(ms>0.f) || !std::isfinite(ms))return Size();
        last=sample;
        if(settle){--settle;return Size();}
        const auto x=std::min(29.f,ms);
        const float step=x-average;
        average+=step*.12f;
        spread+=(std::abs(step)-spread)*.09f;
        const float cost=average+.63f*std::min(3.8f,spread);
        if(stable<600u)++stable;
        // Retain the previous surface footprint in underwater cuts.
        if(!surface){
            recovery=pressure=0;
            return Size();
        }
        // A rising sea spends its budget on cloud integration and on
        // geometry even before the distant water is lit. One scene resize
        // is cheaper than several swaps of all the full-screen resources.
        // The lighting grid can be resized without allocations.
        if(ms>22.15f || cost>19.0f){
            recovery=0;
            pressure+=ms>=22.15f?2u:1u;
            if(pressure<6u)return Size();
            pressure=0;
            const bool severe=cost>22.25f || (ms>23.2f && cost>20.25f);
            const bool urgent=severe || cost>20.85f;
            const UINT previous=height;
            if(height>576 && (urgent || (scale<=57 && stable>60u))){
                if(severe && (height<=648u || cost>25.1f))height=576u;
                else if(height>=810u)height=urgent?648u:720u;
                else if(height==720u)height=648u;
                else if(cost>20.1f)height=576u;
                else if(scale>50u)scale=50u;
                else return Size();
                if(height!=previous)scale=urgent?56u:62u;
            }else if(scale>50u){
                scale=scale>86u?74u:scale>65u?56u:50u;
            }else return Size();
            settle=5;Observe();
            return Size();
        }
        if(pressure)--pressure;
        if(cost<16.2f && ms<19.7f)++recovery;
        else recovery=recovery>3u?recovery-3u:0u;
        if(recovery<86u || stable<106u)return Size();
        if(height<720u && scale>=65u && stable>=240u && cost<14.8f){
            height=height<648u?648u:720u;
            scale=67u;
        }else if(scale<100u){
            scale=scale<66u?66u:scale<77u?77u:scale<89u?89u:100u;
        }else if(height==720u && stable>460u && cost<12.7f){
            height=810u;scale=88u;
        }else{recovery=56u;return Size();}
        pressure=recovery=0;
        settle=6;Observe();
        return Size();
    }
};
inline Budget budget;

inline bool priming=false,story=false;

// Embedded source keys identify the compatible resource layout. Medium
// shaders have their own hashed entries, separate from High.
inline bool Program(const char* name,std::vector<char>& binary){
    if(!plan.on || !name || !*name)return false;
    const auto path=std::filesystem::path(L"Gullhook/Frame45")/name;
    std::ifstream f(path,std::ios::binary|std::ios::ate);
    if(!f)return false;
    const auto length=f.tellg();
    if(length<std::streampos(40)||length>std::streampos(64*1024*1024))return false;
    std::vector<char> input(static_cast<std::size_t>(length));
    f.seekg(0);
    if(!f.read(input.data(),std::streamsize(length)) || std::memcmp(input.data(),"DXBC",4))return false;
    binary.swap(input);
    if(GetEnvironmentVariableW(L"PIRATEDX_UI_VALIDATION_DIRECTORY",nullptr,0))
        WriteRuntimeDiagnostic("frame45_program",name);
    return true;
}


struct Target {
    ComPtr<ID3D11RenderTargetView> rtv;
    ComPtr<ID3D11ShaderResourceView> srv;
    bool Create(ID3D11Device* dev,UINT w,UINT h,DXGI_FORMAT format=DXGI_FORMAT_R16G16B16A16_FLOAT){
        D3D11_TEXTURE2D_DESC d{};
        d.Width=w;d.Height=h;d.ArraySize=d.MipLevels=d.SampleDesc.Count=1;
        d.Format=format;d.BindFlags=D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_RENDER_TARGET;
        ComPtr<ID3D11Texture2D> surface;Target next;
        if(FAILED(dev->CreateTexture2D(&d,nullptr,&surface)) ||
           FAILED(dev->CreateRenderTargetView(surface.Get(),nullptr,&next.rtv)) ||
           FAILED(dev->CreateShaderResourceView(surface.Get(),nullptr,&next.srv)))return false;
        *this=std::move(next);
        return true;
    }
};
inline bool LoadPS(ID3D11Device* dev,const char* path,ComPtr<ID3D11PixelShader>& dst){
    std::vector<char> blob;
    return Program(path,blob) && SUCCEEDED(dev->CreatePixelShader(blob.data(),blob.size(),nullptr,dst.ReleaseAndGetAddressOf()));
}
inline bool LoadVS(ID3D11Device* dev,const char* path,ComPtr<ID3D11VertexShader>& dst){
    std::vector<char> blob;
    return Program(path,blob) && SUCCEEDED(dev->CreateVertexShader(blob.data(),blob.size(),nullptr,dst.ReleaseAndGetAddressOf()));
}

// Share only the atmospheric response. Receiver radiance, geometry and
// actor occlusion are evaluated against the full current scene. These
// resources contain no history, including when viewpoints or sizes change.

// Optional path witnesses are limited to private backbuffer captures.
inline void Seen(unsigned bit,UINT x,UINT y) {
    static unsigned seen=0;
    if(seen&bit)return;
    seen|=bit;
    if(!GetEnvironmentVariableW(L"PIRATEDX_UI_VALIDATION_DIRECTORY",nullptr,0))return;
    char msg[140]{};
    std::snprintf(msg,sizeof msg,"pass=%s size=%ux%u",bit==1?"spray":bit==2?"atmosphere":bit==4?"low_fog":bit==32?"channel":"samples",x,y);
    WriteRuntimeDiagnostic("frame45_pass",msg);
}

struct Air {
    ID3D11Device* device=nullptr;
    ComPtr<ID3D11PixelShader> sea,fog,resolve,channelSea,channelFog;
    Target samples,reference;
    UINT w=0,h=0;
    void Resize(){samples={};reference={};w=h=0;}
    void Initialize(ID3D11Device* d){
        if(device==d || !plan.on)return;
        *this=Air{};device=d;
        if(!LoadPS(d,"AirRestorePS.cso",resolve))return;
        LoadPS(d,"AirSeaPS.cso",sea);
        LoadPS(d,"AirFogPS.cso",fog);
        LoadPS(d,"ChannelSeaPS.cso",channelSea);
        LoadPS(d,"ChannelFogPS.cso",channelFog);
    }
    bool Render(ID3D11Device* d,ID3D11DeviceContext* c,ID3D11PixelShader* saved,bool weather,bool finite,
        ID3D11RenderTargetView* output,const D3D11_VIEWPORT& vp){
        if(!plan.on)return false;
        Initialize(d);
        auto* shader=finite?(weather?channelFog.Get():channelSea.Get()):(weather?fog.Get():sea.Get());
        if(!shader || !resolve || vp.TopLeftX || vp.TopLeftY)return false;
        // Only finite cloud channels at the lowest two pressure tiers
        // use the wider optical footprint. Depth stays at scene resolution.
        // ChannelSeaPS/ChannelFogPS and AirRestorePS share this layout.
        const UINT stride=finite && vp.Height<=648.f?3u:2u;
        const UINT x=(UINT(vp.Width)+stride-1u)/stride, y=(UINT(vp.Height)+stride-1u)/stride;
        if(w!=x || h!=y){
            Resize();
            if(!samples.Create(d,x,y) || !reference.Create(d,x,y))return false;
            w=x;h=y;
        }
        Seen(finite?32u:(weather?4u:2u),w,h);
        D3D11_VIEWPORT grid{0.f,0.f,float(w),float(h),0.f,1.f};
        ID3D11RenderTargetView* targets[]={samples.rtv.Get(),reference.rtv.Get()};
        c->OMSetRenderTargets(2,targets,nullptr);c->RSSetViewports(1,&grid);
        c->PSSetShader(shader,nullptr,0);c->DrawIndexed(6,0,0);
        c->OMSetRenderTargets(1,&output,nullptr);c->RSSetViewports(1,&vp);
        ID3D11ShaderResourceView* optical[]={samples.srv.Get(),reference.srv.Get()};
        ID3D11ShaderResourceView* empty[2]{};
        c->PSSetShaderResources(112,2,optical);
        c->PSSetShader(resolve.Get(),nullptr,0);c->DrawIndexed(6,0,0);
        c->PSSetShaderResources(112,2,empty);c->PSSetShader(saved,nullptr,0);
        return true;
    }
};
inline Air air;

}

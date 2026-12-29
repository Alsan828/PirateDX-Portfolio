#pragma once
#include <dxgi1_6.h>
#include <wrl/client.h>

// DX11 only. This project's mode switches change borderless Win32 styles;
// DXGI exclusive Alt+Enter is disabled at swap-chain creation.
namespace Dx11Presentation
{
static_assert(DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING==2048&&DXGI_PRESENT_ALLOW_TEARING==512,
    "Update performance-log analyzer creation/present flag masks for this SDK.");
struct State
{
    bool detectionAttempted=false,tearingSupported=false,windowed=false;
    HRESULT supportResult=E_PENDING;
    HRESULT queueResult=E_PENDING;
    UINT startupQueueLimit=0;
    UINT creationFlags=0;
    DXGI_SWAP_EFFECT swapEffect=DXGI_SWAP_EFFECT_DISCARD;
};
inline State state;
inline Microsoft::WRL::ComPtr<IDXGIAdapter1> HighPerformanceAdapter()
{
    Microsoft::WRL::ComPtr<IDXGIFactory6> factory;
    if(FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))))return {};
    for(UINT index=0;;++index)
    {
        Microsoft::WRL::ComPtr<IDXGIAdapter1> adapter;
        if(FAILED(factory->EnumAdapterByGpuPreference(index,DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE,
            IID_PPV_ARGS(&adapter))))return {};
        DXGI_ADAPTER_DESC1 desc{};
        if(SUCCEEDED(adapter->GetDesc1(&desc)) && !(desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE))
            return adapter;
    }
}

// Transient comparison override; normal VSync OFF permits the supported path.
inline bool allowTearing=true;
inline UINT CreationFlags(bool flipRequested)
{
    state={};
    if(!flipRequested)return 0;
    state.detectionAttempted=true;
    Microsoft::WRL::ComPtr<IDXGIFactory1> factory;
    HRESULT hr=CreateDXGIFactory1(IID_PPV_ARGS(&factory));
    Microsoft::WRL::ComPtr<IDXGIFactory5> factory5;
    if(SUCCEEDED(hr))hr=factory.As(&factory5);
    BOOL supported=FALSE;
    if(SUCCEEDED(hr))hr=factory5->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING,&supported,sizeof(supported));
    state.supportResult=hr;state.tearingSupported=SUCCEEDED(hr)&&supported!=FALSE;
    return state.tearingSupported?DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING:0;
}
inline void Attach(const DXGI_SWAP_CHAIN_DESC& actual)
{
    state.creationFlags=actual.Flags;state.windowed=actual.Windowed!=FALSE;state.swapEffect=actual.SwapEffect;
}
// Apply once per successfully created device. Resize/Attach must not reset an
// active ABBA leg. Unsupported drivers keep their existing setting.
inline void InitializeQueue(IUnknown* device)
{
    state.startupQueueLimit=0;
    Microsoft::WRL::ComPtr<IDXGIDevice1> dxgiDevice;
    state.queueResult=device?device->QueryInterface(IID_PPV_ARGS(&dxgiDevice)):E_POINTER;
    if(SUCCEEDED(state.queueResult))state.queueResult=dxgiDevice->SetMaximumFrameLatency(1);
    if(dxgiDevice){
        const HRESULT observed=dxgiDevice->GetMaximumFrameLatency(&state.startupQueueLimit);
        if(SUCCEEDED(state.queueResult))state.queueResult=FAILED(observed)?observed:
            (state.startupQueueLimit==1?S_OK:E_FAIL);
    }
    if(FAILED(state.queueResult))OutputDebugStringW(L"PirateDX: frame queue default 1 unavailable; check performance metadata.\n");
}
inline bool Capable()
{
    return state.tearingSupported&&state.windowed&&(state.creationFlags&DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING)!=0&&
        (state.swapEffect==DXGI_SWAP_EFFECT_FLIP_DISCARD||state.swapEffect==DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL);
}
inline UINT PresentFlags(UINT syncInterval)
{
    return syncInterval==0&&allowTearing&&Capable()?DXGI_PRESENT_ALLOW_TEARING:0;
}
}

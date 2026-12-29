#pragma once
#include <d3d11.h>
#include <wrl/client.h>

namespace CrestSprayDepth
{
// Exchanged together with the depth texture, its SRV and the writable DSV.
inline Microsoft::WRL::ComPtr<ID3D11DepthStencilView> activeReadOnlyView;

inline Microsoft::WRL::ComPtr<ID3D11DepthStencilView> CreateReadOnlyView(
    ID3D11Device* device, ID3D11Texture2D* texture, D3D11_DEPTH_STENCIL_VIEW_DESC dsv)
{
    Microsoft::WRL::ComPtr<ID3D11DepthStencilView> view;
    if (device && texture && dsv.Format == DXGI_FORMAT_D24_UNORM_S8_UINT &&
        dsv.ViewDimension == D3D11_DSV_DIMENSION_TEXTURE2D)
    {
        dsv.Flags = D3D11_DSV_READ_ONLY_DEPTH | D3D11_DSV_READ_ONLY_STENCIL;
        device->CreateDepthStencilView(texture, &dsv, view.GetAddressOf());
    }
    return view;
}

inline bool CanReadDirect(ID3D11DepthStencilView* readOnly, ID3D11ShaderResourceView* sceneDepth,
    bool hasDepthConsumers, bool hasOrderedObjects, bool drawsCrest, bool useReference)
{
    return drawsCrest && !hasDepthConsumers && !hasOrderedObjects && !useReference && readOnly && sceneDepth;
}

inline bool UseReference()
{
    static const bool useCopy=[] {
        wchar_t option[2]{};
        return GetEnvironmentVariableW(L"PIRATEDX_CREST_DEPTH_COPY", option, 2)==1 && option[0]==L'1';
    }();
    return useCopy;
}
}

#pragma once
// Capture the exact front-facing visible wave data once, together with the
// original native depth. Evaluate expensive lighting in coherent screen quads,
// not once per partial triangle in each subpixel wave. No simulation history.
struct SurfaceSamples {
    Frame45::Target geometry[5],color,sun,distance;
    ComPtr<ID3D11PixelShader> shade[32],visibility,composite;
    ComPtr<ID3D11VertexShader> screen;
    ComPtr<ID3D11Buffer> sampling;
    UINT w=0,h=0,u=0,v=0,key=0,seen=0;
    void Init(ID3D11Device* d){
        if(!Frame45::plan.on || !Frame45::LoadPS(d,"WaveWritePS.cso",visibility) ||
           !Frame45::LoadPS(d,"WaveRestorePS.cso",composite) || !Frame45::LoadVS(d,"ScreenVS.cso",screen))return;
        D3D11_BUFFER_DESC b{};
        b.ByteWidth=16;b.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
        if(FAILED(d->CreateBuffer(&b,nullptr,&sampling)))return;
        for(UINT k:{1u,2u,3u,4u,5u,6u,7u,8u,9u,10u,11u,17u,20u,23u,26u})
            Frame45::LoadPS(d,("Wave"+std::to_string(k)+"PS.cso").c_str(),shade[k]);
    }
    bool Allocate(UINT width,UINT height){
        // The resolve shader clamps reads to the active viewport, so a lower
        // shading rate needs no new texture and cannot reuse stale texels.
        const UINT x=width,y=height;
        if(w==width && h==height && u==x && v==y)return true;
        auto* d=g_renderer.device.Get();
        if(w!=width || h!=height){
            w=h=0;
            for(unsigned k=0;k<5;++k)
                if(!geometry[k].Create(d,width,height,k<2?DXGI_FORMAT_R32G32B32A32_FLOAT:DXGI_FORMAT_R16G16B16A16_FLOAT))return false;
            w=width;h=height;
        }
        u=v=0;
        if(!color.Create(d,x,y) || !sun.Create(d,x,y) || !distance.Create(d,x,y,DXGI_FORMAT_R32_FLOAT))return false;
        u=x;v=y;
        return true;
    }
    bool Draw(ID3D11DeviceContext* c,UINT count,UINT first){
        if(!sampling || !key || key>=32)return false;
        if(!(seen&(1u<<key))){
            seen|=1u<<key;
            if(GetEnvironmentVariableW(L"PIRATEDX_UI_VALIDATION_DIRECTORY",nullptr,0)){
                char msg[100]{};
                std::snprintf(msg,sizeof msg,"material=%u eligible=%d",key,int(shade[key]!=nullptr));
                WriteRuntimeDiagnostic("frame45_wave",msg);
            }
        }
        if(!shade[key])return false;
        D3D11_VIEWPORT vp{};UINT n=1;c->RSGetViewports(&n,&vp);
        if(n!=1 || vp.TopLeftX || vp.TopLeftY ||
            vp.Width!=float(SceneRenderWidth()) || vp.Height!=float(SceneRenderHeight()))return false;
        const UINT scale=Frame45::budget.Water();
        UINT x=(UINT(vp.Width)*scale+99u)/100u,y=(UINT(vp.Height)*scale+99u)/100u;
        ComPtr<ID3D11DepthStencilView> z;
        ID3D11RenderTargetView* original[2]{};
        c->OMGetRenderTargets(2,original,&z);
        ComPtr<ID3D11RenderTargetView> rt0,rt1;
        rt0.Attach(original[0]);rt1.Attach(original[1]);
        if(!z || rt0.Get()!=g_renderer.lowResRtv.Get() || !Allocate(UINT(vp.Width),UINT(vp.Height)))return false;
        Frame45::Seen(16,x,y);
        ComPtr<ID3D11VertexShader> vs;
        ComPtr<ID3D11HullShader> hs;
        ComPtr<ID3D11DomainShader> ds;
        ComPtr<ID3D11PixelShader> ps;
        ComPtr<ID3D11InputLayout> il;
        ComPtr<ID3D11Buffer> b13;
        ComPtr<ID3D11BlendState> blend;
        D3D11_PRIMITIVE_TOPOLOGY topology{};
        FLOAT factors[4]{};UINT mask=0;
        c->VSGetShader(&vs,nullptr,nullptr);c->HSGetShader(&hs,nullptr,nullptr);
        c->DSGetShader(&ds,nullptr,nullptr);c->PSGetShader(&ps,nullptr,nullptr);
        c->IAGetInputLayout(&il);c->IAGetPrimitiveTopology(&topology);
        c->PSGetConstantBuffers(13,1,&b13);
        c->OMGetBlendState(&blend,factors,&mask);
        c->OMSetBlendState(nullptr,nullptr,0xffffffffu);
        ID3D11RenderTargetView* targets[5]{};
        ID3D11ShaderResourceView* inputs[5]{};
        const float zero[4]{};
        for(UINT k=0;k<5;++k){
            targets[k]=geometry[k].rtv.Get();
            inputs[k]=geometry[k].srv.Get();
        }
        c->OMSetRenderTargets(5,targets,z.Get());
        c->ClearRenderTargetView(targets[0],zero); // Invalid samples have no positive view Z.
        c->PSSetShader(visibility.Get(),nullptr,0);
        c->DrawIndexed(count,first,0);
        ID3D11RenderTargetView* light[]={color.rtv.Get(),sun.rtv.Get(),distance.rtv.Get()};
        c->OMSetRenderTargets(3,light,nullptr);
        for(auto* t:light)c->ClearRenderTargetView(t,zero);
        D3D11_VIEWPORT grid{0.f,0.f,float(x),float(y),0.f,1.f};
        c->RSSetViewports(1,&grid);
        c->VSSetShader(screen.Get(),nullptr,0);c->HSSetShader(nullptr,nullptr,0);c->DSSetShader(nullptr,nullptr,0);
        c->IASetInputLayout(nullptr);c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        c->PSSetShaderResources(106,5,inputs);
        XMFLOAT4 ratios{float(x)/vp.Width,float(y)/vp.Height,float(x),float(y)};
        c->UpdateSubresource(sampling.Get(),0,nullptr,&ratios,0,0);
        c->PSSetConstantBuffers(13,1,sampling.GetAddressOf());

        if(Frame45::priming){
            // The driver may finish translating DXBC only on its first
            // draw. Bind the real targets and vertex layout for a single
            // pixel while the loading card is still up. Clear it afterwards.
            D3D11_VIEWPORT tiny{0.f,0.f,1.f,1.f,0.f,1.f};
            c->RSSetViewports(1,&tiny);
            for(unsigned k:{2u,4u,5u,17u,20u,26u}){
                if(k==key || !shade[k] || (!Frame45::story && k>=16u) || (Frame45::story && k==4u))continue;
                c->PSSetShader(shade[k].Get(),nullptr,0);
                c->Draw(3,0);
            }
            for(auto* t:light)c->ClearRenderTargetView(t,zero);
            c->RSSetViewports(1,&grid);
        }
        c->PSSetShader(shade[key].Get(),nullptr,0);
        c->Draw(3,0);
        c->OMSetRenderTargets(rt1?2u:1u,original,nullptr);
        c->RSSetViewports(1,&vp);
        c->OMSetBlendState(blend.Get(),factors,mask);
        ID3D11ShaderResourceView* fields[]={color.srv.Get(),sun.srv.Get(),distance.srv.Get()};
        ID3D11ShaderResourceView* empty[9]{};
        c->PSSetShaderResources(112,3,fields);
        c->PSSetShader(composite.Get(),nullptr,0);
        c->Draw(3,0);
        c->PSSetShaderResources(106,5,empty);c->PSSetShaderResources(112,3,empty);
        c->PSSetConstantBuffers(13,1,b13.GetAddressOf());
        c->PSSetShader(ps.Get(),nullptr,0);c->VSSetShader(vs.Get(),nullptr,0);
        c->IASetInputLayout(il.Get());c->IASetPrimitiveTopology(topology);
        c->HSSetShader(hs.Get(),nullptr,0);c->DSSetShader(ds.Get(),nullptr,0);
        c->OMSetRenderTargets(rt1?2u:1u,original,z.Get());
        return true;
    }
};
inline SurfaceSamples surfaceSamples;

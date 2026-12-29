#pragma once
#include "pirate_graphics_showcase.h"
#include "../../../third_party/imgui/imgui.h"
#include <windows.h>
#include <DirectXMath.h>
#include <chrono>
#include <vector>

namespace PirateGraphics
{
inline void SeedCamera(const DirectX::XMMATRIX& view)
{
    using namespace DirectX;
    const auto inverse=XMMatrixInverse(nullptr,view);
    XMFLOAT3 eye{},forward{};
    XMStoreFloat3(&eye,inverse.r[3]);
    XMStoreFloat3(&forward,XMVector3Normalize(inverse.r[2]));
    flyCamera.seed.position={eye.x,eye.y,eye.z};
    flyCamera.seed.yaw=std::atan2(forward.x,forward.z);
    flyCamera.seed.pitch=std::asin(std::clamp(forward.y,-1.f,1.f));
    flyCamera.seedReady=true;
}
inline bool FlyKey(WPARAM key)
{
    return key=='W'||key=='A'||key=='S'||key=='D'||key=='Q'||key=='E'||
        key==VK_SHIFT||key==VK_CONTROL||key==VK_SPACE;
}
inline bool FlyInput(HWND hwnd,UINT message,WPARAM w,LPARAM l,bool panelOpen)
{
    auto& camera=flyCamera;
    if(message==WM_CAPTURECHANGED)camera.look=false;
    if(message==WM_KILLFOCUS || (message==WM_ACTIVATEAPP&&!w)) {
        camera.look=false;camera.rawX=camera.rawY=0;
    }
    if(!camera.enabled)return false;
    if(parameterComparisonHeld) {
        camera.look=false;camera.rawX=camera.rawY=0;
        if(message==WM_INPUT){DefWindowProcW(hwnd,message,w,l);return true;}
        const bool uiKeyboard=panelOpen&&ImGui::GetCurrentContext()&&ImGui::GetIO().WantCaptureKeyboard;
        const bool uiMouse=ImGui::GetCurrentContext()&&ImGui::GetIO().WantCaptureMouse;
        if((!uiMouse&&(message==WM_RBUTTONDOWN||message==WM_RBUTTONUP))||
           (!uiKeyboard&&(message==WM_KEYDOWN||message==WM_KEYUP||message==WM_SYSKEYDOWN||message==WM_SYSKEYUP)&&FlyKey(w)))return true;
    }
    if(parameterComparisonHeld)return false;
    if(message==WM_RBUTTONDOWN && (!ImGui::GetCurrentContext() || !ImGui::GetIO().WantCaptureMouse)) {
        camera.look=true;SetCapture(hwnd);return true;
    }
    if(message==WM_RBUTTONUP && camera.look) {
        camera.look=false;if(GetCapture()==hwnd)ReleaseCapture();return true;
    }
    if(message==WM_INPUT && camera.look) {
        RAWINPUT input{};UINT size=sizeof(input);
        const auto result=GetRawInputData(reinterpret_cast<HRAWINPUT>(l),RID_INPUT,&input,&size,sizeof(RAWINPUTHEADER));
        if(result!=UINT(-1)&&input.header.dwType==RIM_TYPEMOUSE && !(input.data.mouse.usFlags&MOUSE_MOVE_ABSOLUTE)) {
            camera.rawX+=float(input.data.mouse.lLastX);camera.rawY+=float(input.data.mouse.lLastY);
        }
        DefWindowProcW(hwnd,message,w,l);return true;
    }
    if((message==WM_KEYDOWN||message==WM_KEYUP||message==WM_SYSKEYDOWN||message==WM_SYSKEYUP)&&FlyKey(w)&&
        (!panelOpen||camera.look||!ImGui::GetCurrentContext()||!ImGui::GetIO().WantCaptureKeyboard))return true;
    // A fly-camera session consumes scene clicks, including fire/interact actions.
    if(!panelOpen&&(message==WM_LBUTTONDOWN||message==WM_LBUTTONUP||message==WM_MOUSEMOVE||message==WM_MOUSEWHEEL))return true;
    return false;
}
inline void AdvanceCamera(HWND hwnd,float dt,bool panelOpen)
{
    auto& camera=flyCamera;
    if(parameterComparisonHeld) {
        camera.enabled=camera.initialized=true;
        camera.pose.position=parameterComparisonPose.position;
        camera.pose.yaw=parameterComparisonPose.yaw;camera.pose.pitch=parameterComparisonPose.pitch;
        camera.look=false;camera.rawX=camera.rawY=0;
        return;
    }
    if(!camera.enabled){
        if(camera.ownsRawMouse){const RAWINPUTDEVICE remove{1,2,RIDEV_REMOVE,nullptr};RegisterRawInputDevices(&remove,1,sizeof(remove));camera.ownsRawMouse=false;}
        if(camera.sessionActive&&GetCapture()==hwnd)ReleaseCapture();
        camera.sessionActive=false;camera.initialized=false;camera.rawX=camera.rawY=0;return;
    }
    if(!camera.initialized) {
        if(!camera.seedReady)return;
        camera.pose=camera.seed;camera.initialized=true;
    }
    if(!camera.sessionActive) {
        UINT count=0;GetRegisteredRawInputDevices(nullptr,&count,sizeof(RAWINPUTDEVICE));
        std::vector<RAWINPUTDEVICE> registrations(count);
        if(count)GetRegisteredRawInputDevices(registrations.data(),&count,sizeof(RAWINPUTDEVICE));
        bool registered=false;for(const auto& device:registrations)if(device.usUsagePage==1&&device.usUsage==2)registered=true;
        if(!registered){const RAWINPUTDEVICE device{1,2,0,hwnd};camera.ownsRawMouse=RegisterRawInputDevices(&device,1,sizeof(device))!=FALSE;}
        camera.sessionActive=true;
    }
    if(GetForegroundWindow()!=hwnd){camera.look=false;camera.rawX=camera.rawY=0;return;}
    if(camera.look) {
        camera.pose.yaw+=camera.rawX*.0025f;
        camera.pose.pitch=std::clamp(camera.pose.pitch-camera.rawY*.0025f,-1.5533f,1.5533f);
    }
    camera.rawX=camera.rawY=0;
    if(panelOpen&&!camera.look)return;
    if(panelOpen&&ImGui::GetCurrentContext()&&ImGui::GetIO().WantCaptureKeyboard&&!camera.look)return;
    const auto down=[](int key){return (GetAsyncKeyState(key)&0x8000)!=0;};
    const float forward=float(down('W'))-float(down('S'));
    const float side=float(down('D'))-float(down('A'));
    const float up=float(down('E'))-float(down('Q'));
    const float cy=std::cos(camera.pose.yaw),sy=std::sin(camera.pose.yaw);
    const float cp=std::cos(camera.pose.pitch),sp=std::sin(camera.pose.pitch);
    const float length=std::max(1.f,std::sqrt(forward*forward+side*side+up*up));
    const float step=std::clamp(dt,0.f,.1f)*camera.speed*(down(VK_SHIFT)?4.f:1.f)*(down(VK_CONTROL)?.2f:1.f)/length;
    camera.pose.position[0]+=(forward*sy*cp+side*cy)*step;
    camera.pose.position[1]+=(forward*sp+up)*step;
    camera.pose.position[2]+=(forward*cy*cp-side*sy)*step;
}
inline bool CameraView(DirectX::XMMATRIX& view,DirectX::XMMATRIX& projection,DirectX::XMFLOAT3& eye,float aspect)
{
    using namespace DirectX;
    if(!flyCamera.enabled||!flyCamera.initialized){
        SeedCamera(view);
        const float scale=XMVectorGetY(projection.r[1]);
        if(scale>0)flyCamera.seed.fov=XMConvertToDegrees(2.f*std::atan(1.f/scale));
        return false;
    }
    const auto& pose=flyCamera.pose;
    eye={pose.position[0],pose.position[1],pose.position[2]};
    const XMVECTOR direction=XMVectorSet(std::sin(pose.yaw)*std::cos(pose.pitch),std::sin(pose.pitch),std::cos(pose.yaw)*std::cos(pose.pitch),0);
    view=XMMatrixLookToLH(XMLoadFloat3(&eye),direction,XMVectorSet(0,1,0,0));
    projection=XMMatrixPerspectiveFovLH(XMConvertToRadians(pose.fov),aspect,flyCamera.nearClip,flyCamera.farClip);
    return true;
}
}

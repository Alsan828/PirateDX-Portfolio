#pragma once
#include <windows.h>
#include <windowsx.h>
#include <string>
#include <cstdint>

// The explicit disposable UI profile owns its input stream. Normal play never
// filters messages. Internal requests still enter the real window handlers.
namespace PirateUiValidationInput
{
inline bool dispatching=false,leftDown=false;
inline float pointerX=.5f,pointerY=.5f;
inline std::uint64_t blockedNative=0;
inline bool Enabled()
{
    static const bool enabled=[] {
        wchar_t directory[2048]{},profile[2048]{};
        GetEnvironmentVariableW(L"PIRATEDX_UI_VALIDATION_DIRECTORY",directory,2048);
        GetEnvironmentVariableW(L"PIRATEDX_SAVE_DIRECTORY",profile,2048);
        return directory[0]&&std::wstring(directory)==profile&&
            std::wstring(directory).find(L"ui_validation")!=std::wstring::npos;
    }();
    return enabled;
}
inline bool Block(UINT message)
{
    if(!Enabled()||dispatching)return false;
    switch(message){
    case WM_KEYDOWN:case WM_KEYUP:case WM_SYSKEYDOWN:case WM_SYSKEYUP:
    case WM_CHAR:case WM_SYSCHAR:case WM_UNICHAR:case WM_INPUT:
    case WM_IME_STARTCOMPOSITION:case WM_IME_COMPOSITION:case WM_IME_ENDCOMPOSITION:
    case WM_MOUSEMOVE:case WM_MOUSEWHEEL:case WM_MOUSEHWHEEL:
    case WM_LBUTTONDOWN:case WM_LBUTTONUP:case WM_LBUTTONDBLCLK:
    case WM_RBUTTONDOWN:case WM_RBUTTONUP:case WM_RBUTTONDBLCLK:
    case WM_MBUTTONDOWN:case WM_MBUTTONUP:case WM_XBUTTONDOWN:case WM_XBUTTONUP:
        ++blockedNative;return true;
    default:return false;
    }
}
inline LRESULT Send(HWND hwnd,UINT message,WPARAM wParam,LPARAM lParam)
{
    if(message==WM_MOUSEMOVE||message==WM_LBUTTONDOWN||message==WM_LBUTTONUP||
       message==WM_RBUTTONDOWN||message==WM_RBUTTONUP){
        RECT rect{};GetClientRect(hwnd,&rect);
        pointerX=float(GET_X_LPARAM(lParam))/float(rect.right>0?rect.right:1);
        pointerY=float(GET_Y_LPARAM(lParam))/float(rect.bottom>0?rect.bottom:1);
    }
    if(message==WM_LBUTTONDOWN)leftDown=true;
    if(message==WM_LBUTTONUP)leftDown=false;
    struct Scope {bool previous=dispatching;Scope(){dispatching=true;}~Scope(){dispatching=previous;}} scope;
    return SendMessageW(hwnd,message,wParam,lParam);
}
}

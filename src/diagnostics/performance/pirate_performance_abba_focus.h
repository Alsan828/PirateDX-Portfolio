#pragma once
#include <shellapi.h>

// A dedicated instance of this executable supplies a real foreground change.
// It exits before renderer/game initialization and never opens a gameplay save.
namespace PerformanceAbbaFocus
{
struct Shared
{
    LONG state=0; // 0 launching, 1 foreground, 2 returning, 3 returned, 4 parent acknowledged
    DWORD parentPid=0;
    UINT64 parentWindow=0,beginQpc=0,endQpc=0,frequency=0;
    LONG failure=0; // 1 lost focus, 2 return denied, 3 startup, 4 parent acknowledgement timeout
};
inline HANDLE process=nullptr,mapping=nullptr;
inline Shared* shared=nullptr;
inline DWORD childPid=0;
inline bool Active(){return shared!=nullptr;}
inline void Cancel(){if(shared)InterlockedExchange(&shared->state,-2);}
inline void Release()
{
    if(shared)UnmapViewOfFile(shared);if(mapping)CloseHandle(mapping);if(process)CloseHandle(process);
    shared=nullptr;mapping=process=nullptr;childPid=0;
}
inline bool Launch(HWND parent,std::string& error)
{
    if(Active()){error="A focus helper is already active";return false;}
    LARGE_INTEGER tick{},frequency{};QueryPerformanceCounter(&tick);QueryPerformanceFrequency(&frequency);
    const std::wstring name=L"Local\\PirateDX_ABBA_"+std::to_wstring(GetCurrentProcessId())+L"_"+std::to_wstring(tick.QuadPart);
    mapping=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(Shared),name.c_str());
    if(!mapping||GetLastError()==ERROR_ALREADY_EXISTS){error="Cannot create a private focus-helper channel";Release();return false;}
    shared=static_cast<Shared*>(MapViewOfFile(mapping,FILE_MAP_ALL_ACCESS,0,0,sizeof(Shared)));
    if(!shared){error="Cannot map the focus-helper channel";Release();return false;}
    *shared={};shared->parentPid=GetCurrentProcessId();shared->parentWindow=reinterpret_cast<UINT64>(parent);shared->frequency=frequency.QuadPart;
    wchar_t path[32768]{};const DWORD n=GetModuleFileNameW(nullptr,path,DWORD(std::size(path)));
    if(!n||n>=std::size(path)){error="Executable path unavailable";Release();return false;}
    std::wstring command=L"\""+std::wstring(path)+L"\" --abba-focus-helper "+name;
    STARTUPINFOW startup{};startup.cb=sizeof(startup);PROCESS_INFORMATION info{};
    if(!CreateProcessW(path,command.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&startup,&info)) {
        error="Cannot start the focus helper";Release();return false;
    }
    CloseHandle(info.hThread);process=info.hProcess;childPid=info.dwProcessId;return true;
}
inline bool OwnForeground(HWND game,HWND front=GetForegroundWindow())
{
    if(front==game)return true;
    DWORD pid=0;GetWindowThreadProcessId(front,&pid);return Active()&&pid==childPid;
}
inline Shared* helperShared=nullptr;
inline ULONGLONG helperStarted=0;
inline ULONGLONG returnStarted=0;
inline LRESULT CALLBACK HelperProc(HWND hwnd,UINT message,WPARAM wParam,LPARAM lParam)
{
    if(message==WM_KEYDOWN&&(wParam==VK_ESCAPE||wParam==VK_F1)) {
        if(helperShared)InterlockedExchange(&helperShared->state,-2);DestroyWindow(hwnd);return 0;
    }
    if(message==WM_PAINT) {
        PAINTSTRUCT paint{};const HDC dc=BeginPaint(hwnd,&paint);RECT area{};GetClientRect(hwnd,&area);
        DrawTextW(dc,L"Automatic performance comparison\nReturning to the game after two seconds",-1,&area,DT_CENTER|DT_VCENTER|DT_WORDBREAK);
        EndPaint(hwnd,&paint);return 0;
    }
    if(message==WM_TIMER&&helperShared) {
        const LONG state=InterlockedCompareExchange(&helperShared->state,0,0);
        if(state<0){DestroyWindow(hwnd);return 0;}
        if(state==4){DestroyWindow(hwnd);return 0;}
        const HWND parent=reinterpret_cast<HWND>(helperShared->parentWindow);
        const HWND front=GetForegroundWindow();
        if(state==2||state==3) {
            // Keep the helper alive until the parent has observed the return.
            // Destroying the foreground helper during activation can leave a
            // transient NULL foreground HWND or activate an unrelated window.
            if(state==2&&front==parent){LARGE_INTEGER now{};QueryPerformanceCounter(&now);
                helperShared->endQpc=now.QuadPart;InterlockedExchange(&helperShared->state,3);}
            else if((front&&front!=parent&&front!=hwnd)||GetTickCount64()-returnStarted>3000){
                helperShared->failure=state==3?4:2;InterlockedExchange(&helperShared->state,-1);DestroyWindow(hwnd);}
            return 0;
        }
        if(front!=hwnd) {
            if((state==1&&front)||GetTickCount64()-helperStarted>3000){helperShared->failure=1;InterlockedExchange(&helperShared->state,-1);DestroyWindow(hwnd);}
            return 0;
        }
        LARGE_INTEGER now{};QueryPerformanceCounter(&now);
        if(state==0){helperShared->beginQpc=now.QuadPart;InterlockedExchange(&helperShared->state,1);}
        else if(state==1&&double(now.QuadPart-helperShared->beginQpc)/double(helperShared->frequency)>=2.0) {
            DWORD pid=0;GetWindowThreadProcessId(parent,&pid);
            if(pid==helperShared->parentPid&&IsWindow(parent)){
                returnStarted=GetTickCount64();InterlockedExchange(&helperShared->state,2);
                // A successful request is not proof that activation completed.
                // The next timer observes the actual HWND; the parent then ACKs.
                SetForegroundWindow(parent);
            }else {helperShared->failure=2;InterlockedExchange(&helperShared->state,-1);DestroyWindow(hwnd);}
        }
        return 0;
    }
    if(message==WM_CLOSE){if(helperShared)InterlockedExchange(&helperShared->state,-2);DestroyWindow(hwnd);return 0;}
    if(message==WM_DESTROY){PostQuitMessage(0);return 0;}
    return DefWindowProcW(hwnd,message,wParam,lParam);
}
inline int RunIfRequested(HINSTANCE instance)
{
    int argc=0;LPWSTR* argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    const bool requested=argv&&argc>1&&std::wcscmp(argv[1],L"--abba-focus-helper")==0;
    if(!requested){if(argv)LocalFree(argv);return -1;}
    if(argc!=3){LocalFree(argv);return 10;}
    const std::wstring name=argv[2];LocalFree(argv);
    if(name.rfind(L"Local\\PirateDX_ABBA_",0)!=0)return 11;
    const HANDLE channel=OpenFileMappingW(FILE_MAP_ALL_ACCESS,FALSE,name.c_str());if(!channel)return 12;
    helperShared=static_cast<Shared*>(MapViewOfFile(channel,FILE_MAP_ALL_ACCESS,0,0,sizeof(Shared)));
    if(!helperShared){CloseHandle(channel);return 13;}
    const HWND parent=reinterpret_cast<HWND>(helperShared->parentWindow);DWORD pid=0;GetWindowThreadProcessId(parent,&pid);
    if(!IsWindow(parent)||pid!=helperShared->parentPid||!helperShared->frequency) {
        UnmapViewOfFile(helperShared);helperShared=nullptr;CloseHandle(channel);return 14;
    }
    WNDCLASSW type{};type.hInstance=instance;type.lpfnWndProc=HelperProc;type.lpszClassName=L"PirateDXAbbaFocusHelper";
    type.hCursor=LoadCursorW(nullptr,IDC_ARROW);type.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_WINDOW+1);
    if(!RegisterClassW(&type)){InterlockedExchange(&helperShared->state,-1);UnmapViewOfFile(helperShared);helperShared=nullptr;CloseHandle(channel);return 15;}
    const HWND hwnd=CreateWindowW(type.lpszClassName,L"Automatic A/B: two-second foreground check",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU,
        CW_USEDEFAULT,CW_USEDEFAULT,470,150,nullptr,nullptr,instance,nullptr);
    if (hwnd && InterlockedCompareExchange(&helperShared->state,0,0) >= 0 &&
        GetForegroundWindow() == parent && SetTimer(hwnd,1,10,nullptr) != 0)
    {
        helperStarted = GetTickCount64();
        ShowWindow(hwnd, SW_SHOW);
        SetForegroundWindow(hwnd);
        MSG message{};
        while (GetMessageW(&message,nullptr,0,0) > 0)
        {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }
    else
    {
        helperShared->failure = 3;
        InterlockedExchange(&helperShared->state,-1);
        if (hwnd) DestroyWindow(hwnd);
    }
    const int result=helperShared->state==4?0:16;UnmapViewOfFile(helperShared);helperShared=nullptr;CloseHandle(channel);return result;
}
}

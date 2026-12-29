#pragma once
#include <atomic>
#include <cstdint>
#include <cwchar>
#include <ostream>
#include <string>
#include <mmsystem.h>
#include "pirate_naval_performance.h"

// The existing volume-capable MCI path already serves thunder. The candidate
// also uses it for explosion/cannon WAVs and warms silent, stopped voices at load.
namespace NavalAudioObservation {
inline bool reliableDevice=true,validate=false;
inline std::atomic<DWORD> thread{0};
inline thread_local unsigned layerDepth=0;
inline uint64_t calls=0,failures=0,layerCalls=0,layerFailures=0,opens=0,openFailures=0;
inline uint64_t volumeCalls=0,volumeFailures=0,playCalls=0,playFailures=0,voiceStarts=0,statusChecks=0,statusPlaying=0;
inline unsigned firstError=0,warmReady=0;
inline bool Active(){return thread.load(std::memory_order_relaxed)==GetCurrentThreadId()&&g_navalPerformanceCapture;}
inline void Reset(){
    thread.store(GetCurrentThreadId(),std::memory_order_relaxed);
    calls=failures=layerCalls=layerFailures=opens=openFailures=volumeCalls=volumeFailures=playCalls=playFailures=voiceStarts=statusChecks=statusPlaying=0;
    firstError=0;
}
struct LayerScope {LayerScope(){++layerDepth;}~LayerScope(){--layerDepth;}};
inline void Observe(const wchar_t* command,MCIERROR error){
    ++calls;if(error){++failures;if(!firstError)firstError=error;}
    if(!layerDepth)return;
    ++layerCalls;layerFailures+=error!=0;
    if(std::wcsncmp(command,L"open ",5)==0){++opens;openFailures+=error!=0;}
    if(std::wcsncmp(command,L"setaudio ",9)==0){++volumeCalls;volumeFailures+=error!=0;}
    if(std::wcsncmp(command,L"play ",5)==0){++playCalls;playFailures+=error!=0;}
}
inline void VoiceStarted(const std::wstring& alias){
    if(!Active())return;++voiceStarts;
    if(!validate||statusChecks>=12)return;
    ++statusChecks;wchar_t status[64]{};
    const auto error=mciSendStringW((L"status "+alias+L" mode").c_str(),status,DWORD(std::size(status)),nullptr);
    statusPlaying+=!error&&std::wcscmp(status,L"playing")==0;
}
inline void Write(std::ostream& out,float volume){
    out<<"{\"reliable_device\":"<<(reliableDevice?"true":"false")
       <<",\"scope\":\"owned_main_thread_MCI_calls_during_recorder_warmup_and_recording\""
       <<",\"master_volume\":"<<volume<<",\"startup_warm_ready\":"<<warmReady
       <<",\"calls\":"<<calls<<",\"failures\":"<<failures<<",\"first_error\":"<<firstError
       <<",\"layer_calls\":"<<layerCalls<<",\"layer_failures\":"<<layerFailures
       <<",\"layer_opens\":"<<opens<<",\"layer_open_failures\":"<<openFailures
       <<",\"layer_volume_calls\":"<<volumeCalls<<",\"layer_volume_failures\":"<<volumeFailures
       <<",\"layer_play_calls\":"<<playCalls<<",\"layer_play_failures\":"<<playFailures
       <<",\"voice_starts\":"<<voiceStarts<<",\"status_checks\":"<<statusChecks<<",\"status_playing\":"<<statusPlaying<<"}";
}
}

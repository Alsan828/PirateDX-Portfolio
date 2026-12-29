#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>
#include "gameplay/creatures/leviathan/pirate_leviathan_beam_tuning.h"
#include "rendering/animation/pirate_leviathan_roar_motion.h"

// Self-authored PCM: four beam voices and one bounded transformation roar.
// Included after the engine backend; no simulation or ability state is owned here.
namespace LeviathanAudio
{
inline constexpr std::uint32_t SampleRate=24000;
inline constexpr float Tau=6.28318530718f;
struct Voice {IXAudio2SourceVoice* handle=nullptr;float gain=0;bool playing=false;};
struct State
{
    std::array<std::vector<std::int16_t>,4> pcm;
    std::vector<std::int16_t> pulsePcm,roarPcm;
    Voice roar;
    std::uint64_t roarSampleBase=0;
    std::uint32_t roarSampleOffset=0;
    float roarActionSeconds=-1;
    bool roarAttempted=false,roarSuspended=true;
    std::array<Voice,4> voices{};
    std::uint64_t lastShot=0;
    bool ready=false,attempted=false,wasSustainedFiring=false;
};
inline State state;

inline void SilenceBeam()
{
    for(std::size_t i=0;i<state.voices.size();++i)
    {
        auto& voice=state.voices[i];
        if(voice.handle)
        {
            voice.handle->SetVolume(0);voice.handle->Stop();
            if(i>=2)voice.handle->FlushSourceBuffers();
        }
        voice.playing=false;voice.gain=0;
    }
    state.wasSustainedFiring=false;
}
inline void PauseRoar()
{
    // Stop keeps the buffer alive. Resume seeks to the accepted action clock,
    // so focus loss, a modal or mute never repeats the beginning of the howl.
    if(state.roar.handle){state.roar.handle->SetVolume(0);state.roar.handle->Stop();}
    state.roar.playing=false;state.roar.gain=0;state.roarSuspended=true;
}
inline void ResetRoar()
{
    PauseRoar();
    if(state.roar.handle)state.roar.handle->FlushSourceBuffers();
    state.roarActionSeconds=-1;state.roarSampleBase=0;state.roarSampleOffset=0;
}
inline void Silence()
{
    SilenceBeam();PauseRoar();
}
inline void Shutdown()
{
    Silence();
    for(auto& voice:state.voices)if(voice.handle)voice.handle->DestroyVoice();
    if(state.roar.handle)state.roar.handle->DestroyVoice();
    state={};
}
inline std::vector<std::int16_t> Synthesize(std::size_t kind)
{
    const bool loop=kind<2;
    const float duration=loop?2.0f:(kind==2?.42f:.55f);
    const auto count=static_cast<std::uint32_t>(duration*SampleRate);
    const std::uint32_t blend=loop?1024:0;
    std::vector<float> raw(count+blend);
    std::uint32_t rng=0xB76319A5u+static_cast<std::uint32_t>(kind)*7919u;
    float low=0,body=0;
    for(std::size_t i=0;i<raw.size();++i)
    {
        rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;
        const float noise=float(rng>>8)/8388608.0f-1.0f;
        low+=(noise-low)*.022f;body+=(noise-body)*.16f;
        const float t=float(i)/SampleRate;
        float signal=0;
        if(kind==0)
            signal=(.14f*std::sin(Tau*72*t)+.07f*std::sin(Tau*144*t)+
                .025f*std::sin(Tau*360*t)+.10f*low+.035f*body)*
                (.90f+.10f*std::sin(Tau*6*t));
        else if(kind==1)
            signal=.15f*std::sin(Tau*48*t)+.07f*std::sin(Tau*96*t)+
                .55f*low+.24f*body+.025f*(noise-body);
        else
        {
            const float attack=1-std::exp(-t*110);
            const float decay=std::exp(-t*(kind==2?8.0f:6.0f));
            const float sweep=kind==2?95*t-65*t*t:115*t-75*t*t;
            signal=(.22f*std::sin(Tau*sweep)+.65f*low+.22f*body)*attack*decay;
            signal*=std::clamp((duration-t)/.06f,0.0f,1.0f);
        }
        raw[i]=std::tanh(signal*1.4f)*.70f;
    }
    std::vector<std::int16_t> pcm(count);
    for(std::uint32_t i=0;i<count;++i)
    {
        float signal=raw[i];
        if(i<blend)
        {
            const float t=float(i)/blend,mix=t*t*(3-2*t);
            signal=raw[count+i]*(1-mix)+raw[i]*mix;
        }
        pcm[i]=static_cast<std::int16_t>(std::clamp(signal,-1.0f,1.0f)*32767);
    }
    return pcm;
}
inline std::vector<std::int16_t> SynthesizePulse()
{
    // Cache one original, non-looping 300 ms blast. The first millisecond
    // opens cleanly into a dry air crack, followed by a falling bass impulse.
    constexpr std::uint32_t count=SampleRate*3/10;
    constexpr float duration=float(count)/SampleRate;
    std::vector<std::int16_t> pcm(count);
    std::uint32_t rng=0x50424C53u;
    float low=0,body=0;
    for(std::uint32_t i=0;i<count;++i)
    {
        rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;
        const float noise=float(rng>>8)/8388608.0f-1.0f;
        low+=(noise-low)*.018f;body+=(noise-body)*.22f;
        const float t=float(i)/SampleRate;
        const float onset=std::clamp(t/.0015f,0.0f,1.0f);
        const float attack=onset*(2-onset);
        const float crack=(noise-body)*.55f*std::exp(-t*125)+
            body*.45f*std::exp(-t*55);
        // Integrating the frequency fall keeps phase continuous throughout
        // the hit, rather than producing a separate pitched whistle.
        const float phase=54*t+1.65f*(1-std::exp(-t*34));
        const float thump=(.50f*std::sin(Tau*phase)+
            .18f*std::sin(Tau*112*t))*std::exp(-t*19);
        const float air=.24f*low*std::exp(-t*13);
        const float release=std::clamp((duration-t)/.035f,0.0f,1.0f);
        const float tail=release*release*(3-2*release);
        const float signal=std::tanh((crack+thump+air)*attack*1.5f)*.76f*tail;
        pcm[i]=static_cast<std::int16_t>(std::clamp(signal,-1.0f,1.0f)*32767);
    }
    return pcm;
}
inline std::vector<std::int16_t> SynthesizeRoar()
{
    using namespace PirateColossusTest::RoarMotion;
    constexpr float duration=VoiceEnd-VoiceStart;
    const auto count=static_cast<std::uint32_t>(duration*SampleRate+.5f);
    std::vector<std::int16_t> pcm(count);
    std::uint32_t rng=0x4C56524Fu;
    float low=0,body=0,phase=0;
    for(std::uint32_t i=0;i<count;++i)
    {
        rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;
        const float noise=float(rng>>8)/8388608.0f-1.0f;
        low+=(noise-low)*.018f;body+=(noise-body)*.13f;
        const float t=float(i)/SampleRate,u=t/duration;
        const float attack=std::clamp(t/.12f,0.0f,1.0f);
        const float release=std::clamp((duration-t)/.34f,0.0f,1.0f);
        const float envelope=attack*attack*(3-2*attack)*release*release*(3-2*release);
        // A falling, rough voiced call with a low chest resonance. This is
        // authored in PCM here; it does not load an external creature sample.
        const float frequency=76-25*u+4*std::sin(Tau*1.25f*t);
        phase+=Tau*frequency/SampleRate;
        const float throat=.88f+.12f*std::sin(Tau*8.5f*t);
        const float voiced=.31f*std::sin(phase)+.16f*std::sin(2*phase+.18f)+
            .08f*std::sin(3*phase)+.035f*std::sin(5*phase);
        const float chest=.11f*std::sin(Tau*34*t);
        const float breath=.55f*low+.21f*(body-low)+.035f*(noise-body);
        const float signal=std::tanh((voiced*throat+chest+breath)*1.55f)*.78f*envelope;
        pcm[i]=static_cast<std::int16_t>(std::clamp(signal,-1.0f,1.0f)*32767);
    }
    return pcm;
}
inline bool InitializeRoar()
{
    if(state.roar.handle)return true;
    if(state.roarAttempted||!g_audio.musicXAudioReady||!g_audio.musicEngine)return false;
    state.roarAttempted=true;
    WAVEFORMATEX format{};
    format.wFormatTag=WAVE_FORMAT_PCM;format.nChannels=1;format.nSamplesPerSec=SampleRate;
    format.wBitsPerSample=16;format.nBlockAlign=2;format.nAvgBytesPerSec=SampleRate*2;
    state.roarPcm=SynthesizeRoar();
    if(FAILED(g_audio.musicEngine->CreateSourceVoice(&state.roar.handle,&format)))
    {state.roarPcm.clear();return false;}
    state.roar.handle->SetVolume(0);state.roar.handle->SetFrequencyRatio(1);
    return true;
}
inline void UpdateRoar(float dt,float actionSeconds,float distanceGain=1.0f)
{
    SilenceBeam();
    if(!g_audio.initialized||!g_audio.appActive||g_audio.loadingActive||
        g_game.flow!=GameFlow::Playing||g_game.pauseMenuOpen||g_game.masterVolume<=.001f||
        !std::isfinite(dt)||dt<=0||!std::isfinite(actionSeconds))
    {PauseRoar();return;}
    using namespace PirateColossusTest::RoarMotion;
    if(actionSeconds<VoiceStart||actionSeconds>=VoiceEnd){ResetRoar();return;}
    if(!InitializeRoar())return; // Sound availability never holds up the action.
    auto& voice=state.roar;
    const auto count=static_cast<std::uint32_t>(state.roarPcm.size());
    const auto offset=std::min(count-1,static_cast<std::uint32_t>((actionSeconds-VoiceStart)*SampleRate));
    XAUDIO2_VOICE_STATE status{};voice.handle->GetState(&status);
    const auto advanced=status.SamplesPlayed>=state.roarSampleBase?status.SamplesPlayed-state.roarSampleBase:0;
    const auto actual=std::min<std::uint64_t>(count,std::uint64_t(state.roarSampleOffset)+advanced);
    const auto error=actual>offset?actual-offset:offset-actual;
    const bool seek=state.roarSuspended||!status.BuffersQueued||
        actionSeconds+.001f<state.roarActionSeconds||error>SampleRate/8;
    voice.gain=.28f*(std::isfinite(distanceGain)?std::clamp(distanceGain,0.0f,1.0f):0.0f);
    voice.handle->SetVolume(voice.gain*std::clamp(g_game.masterVolume,0.0f,1.0f));
    if(seek)
    {
        voice.handle->Stop();voice.handle->FlushSourceBuffers();
        voice.handle->GetState(&status);
        state.roarSampleBase=status.SamplesPlayed;state.roarSampleOffset=offset;
        XAUDIO2_BUFFER buffer{};buffer.Flags=XAUDIO2_END_OF_STREAM;
        buffer.AudioBytes=static_cast<UINT32>(state.roarPcm.size()*sizeof(std::int16_t));
        buffer.pAudioData=reinterpret_cast<const BYTE*>(state.roarPcm.data());
        buffer.PlayBegin=offset;buffer.PlayLength=count-offset;
        voice.playing=SUCCEEDED(voice.handle->SubmitSourceBuffer(&buffer))&&SUCCEEDED(voice.handle->Start());
        if(!voice.playing)
        {voice.handle->Stop();voice.handle->FlushSourceBuffers();state.roarSuspended=true;return;}
    }
    state.roarSuspended=false;state.roarActionSeconds=actionSeconds;
}
inline bool Initialize()
{
    if(state.ready)return true;
    if(state.attempted||!g_audio.musicXAudioReady||!g_audio.musicEngine)return false;
    state.attempted=true;
    WAVEFORMATEX format{};
    format.wFormatTag=WAVE_FORMAT_PCM;format.nChannels=1;format.nSamplesPerSec=SampleRate;
    format.wBitsPerSample=16;format.nBlockAlign=2;format.nAvgBytesPerSec=SampleRate*2;
    state.pulsePcm=SynthesizePulse();
    for(std::size_t i=0;i<state.voices.size();++i)
    {
        state.pcm[i]=Synthesize(i);
        auto& voice=state.voices[i];
        if(FAILED(g_audio.musicEngine->CreateSourceVoice(&voice.handle,&format)))
        {Shutdown();state.attempted=true;return false;}
        voice.handle->SetVolume(0);
        if(i<2)
        {
            XAUDIO2_BUFFER buffer{};
            buffer.AudioBytes=static_cast<UINT32>(state.pcm[i].size()*sizeof(std::int16_t));
            buffer.pAudioData=reinterpret_cast<const BYTE*>(state.pcm[i].data());
            buffer.LoopCount=XAUDIO2_LOOP_INFINITE;
            if(FAILED(voice.handle->SubmitSourceBuffer(&buffer)))
            {Shutdown();state.attempted=true;return false;}
        }
    }
    state.ready=true;return true;
}
inline void Pulse(std::size_t index,float volume,bool pulseShot=false)
{
    auto& voice=state.voices[index];
    const auto& pcm=pulseShot&&index==2?state.pulsePcm:state.pcm[index];
    voice.handle->Stop();voice.handle->FlushSourceBuffers();
    voice.handle->SetVolume(volume*std::clamp(g_game.masterVolume,0.0f,1.0f));
    XAUDIO2_BUFFER buffer{};buffer.Flags=XAUDIO2_END_OF_STREAM;
    buffer.AudioBytes=static_cast<UINT32>(pcm.size()*sizeof(std::int16_t));
    buffer.pAudioData=reinterpret_cast<const BYTE*>(pcm.data());
    voice.gain=volume;
    voice.playing=SUCCEEDED(voice.handle->SubmitSourceBuffer(&buffer))&&SUCCEEDED(voice.handle->Start());
    if(!voice.playing){voice.handle->Stop();voice.handle->FlushSourceBuffers();}
}
inline void Update(float dt,bool charging,bool firing,float charge,float width,std::uint64_t shot,
    bool sustained=true)
{
    if(!g_audio.initialized||!g_audio.appActive||g_audio.loadingActive||
        g_game.flow!=GameFlow::Playing||g_game.pauseMenuOpen||g_game.masterVolume<=.001f)
    {Silence();return;}
    if(!std::isfinite(dt)||!std::isfinite(charge)||!std::isfinite(width)||dt<=0)return;
    if(!state.ready&&!charging&&!firing)return;
    if(!Initialize())return;
    dt=std::clamp(dt,0.0f,.1f);charge=std::clamp(charge,0.0f,1.0f);
    const float power=PirateLeviathanBeamTuning::WidthPower(width);
    if(firing&&shot!=state.lastShot)
    {state.lastShot=shot;Pulse(2,.12f+.04f*power,!sustained);}
    if(!firing&&state.wasSustainedFiring)Pulse(3,.07f);
    state.wasSustainedFiring=firing&&sustained;
    const std::array<float,2> targets{{charging?.035f+.075f*charge*charge:0,
        firing&&sustained?.16f+.055f*power:0}};
    for(std::size_t i=0;i<2;++i)
    {
        auto& voice=state.voices[i];
        if(i==1&&!sustained)
        {
            // A pulse never starts or inherits the continuous jet. Keep its
            // submitted loop buffer available for a later sustained shot.
            voice.handle->SetVolume(0);voice.handle->Stop();
            voice.playing=false;voice.gain=0;continue;
        }
        voice.gain+=(targets[i]-voice.gain)*(1-std::exp(-dt*18));
        voice.handle->SetVolume(voice.gain*std::clamp(g_game.masterVolume,0.0f,1.0f));
        voice.handle->SetFrequencyRatio(i==0?.75f+charge*.80f:.85f+power*.20f);
        if(targets[i]>0&&!voice.playing)voice.playing=SUCCEEDED(voice.handle->Start());
        if(targets[i]==0&&voice.gain<.0005f&&voice.playing)
        {voice.handle->Stop();voice.playing=false;voice.gain=0;}
    }
    for(std::size_t i=2;i<state.voices.size();++i)
    {
        auto& voice=state.voices[i];
        if(!voice.playing)continue;
        XAUDIO2_VOICE_STATE status{};
        voice.handle->GetState(&status,XAUDIO2_VOICE_NOSAMPLESPLAYED);
        if(!status.BuffersQueued){voice.handle->Stop();voice.playing=false;}
        else voice.handle->SetVolume(voice.gain*std::clamp(g_game.masterVolume,0.0f,1.0f));
    }
}
}

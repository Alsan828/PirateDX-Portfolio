#pragma once

// Immutable procedural PCM clips and stopped source voices live as long as the
// existing XAudio engine. Never read files or construct a device on a shot.
namespace ExplosionPcmAudio {
struct Clip { std::wstring path; WAVEFORMATEX format{}; std::vector<uint8_t> bytes; };
inline std::vector<Clip> clips;
inline std::array<IXAudio2SourceVoice*,12> voices{};
inline uint64_t starts=0,failures=0,queuedChecks=0,volumeChecks=0;
inline bool ready=false;
inline void Reset(){starts=failures=queuedChecks=volumeChecks=0;}
inline void Stop(int index){if(voices[index]){voices[index]->Stop();voices[index]->FlushSourceBuffers();}}
inline void Shutdown(){
    for(auto*& voice:voices)if(voice){voice->DestroyVoice();voice=nullptr;}
    clips.clear();ready=false;
}
inline bool Initialize(){
    if(ready)return true;
    if(!g_audio.musicXAudioReady||!g_audio.musicEngine)return false;
    Shutdown();
    const auto load=[](const std::wstring& path){
        std::ifstream stream(std::filesystem::path(path),std::ios::binary);
        std::array<uint8_t,44> header{};
        if(!stream.read(reinterpret_cast<char*>(header.data()),header.size()))return false;
        uint32_t fmtSize=0,dataSize=0;WAVEFORMATEX format{};
        std::memcpy(&fmtSize,header.data()+16,4);std::memcpy(&format,header.data()+20,16);
        std::memcpy(&dataSize,header.data()+40,4);
        // These are only the project's own WriteExplosionSfxWav outputs.
        if(std::memcmp(header.data(),"RIFF",4)||std::memcmp(header.data()+8,"WAVEfmt ",8)||
           std::memcmp(header.data()+36,"data",4)||fmtSize!=16||format.wFormatTag!=WAVE_FORMAT_PCM||
           format.nChannels!=2||format.nSamplesPerSec!=22050||format.wBitsPerSample!=16||
           format.nBlockAlign!=4||format.nAvgBytesPerSec!=88200||!dataSize||dataSize>16*1024*1024||dataSize%4)return false;
        Clip clip;clip.path=path;clip.format=format;clip.bytes.resize(dataSize);
        if(!stream.read(reinterpret_cast<char*>(clip.bytes.data()),dataSize))return false;
        clips.push_back(std::move(clip));return true;
    };
    clips.reserve(18);
    for(const auto* paths:{&g_audio.explosionStylePaths,&g_audio.explosionSurfacePaths,&g_audio.explosionImpactPaths})
        for(const auto& path:*paths)if(!load(path)){Shutdown();return false;}
    for(auto*& voice:voices){
        if(FAILED(g_audio.musicEngine->CreateSourceVoice(&voice,&clips.front().format))){Shutdown();return false;}
    }
    ready=true;return true;
}
inline bool Has(const std::wstring& path){
    if(!enabled||!ready)return false;
    for(const auto& clip:clips)if(clip.path==path)return true;
    return false;
}
inline bool Play(int index,const std::wstring& path,float duration,float volume){
    const Clip* found=nullptr;for(const auto& clip:clips)if(clip.path==path){found=&clip;break;}
    if(!found||!voices[index])return false;
    auto& channel=g_audio.explosionSfxChannels[index];
    if(channel.open&&!channel.pcmVoice)CloseExplosionSfxChannel(index);
    Stop(index);
    const float sent=static_cast<int>(Clamp01(volume)*1000.f+.5f)/1000.f;
    XAUDIO2_BUFFER buffer{};buffer.AudioBytes=static_cast<UINT32>(found->bytes.size());
    buffer.pAudioData=found->bytes.data();buffer.Flags=XAUDIO2_END_OF_STREAM;
    auto* voice=voices[index];
    if(FAILED(voice->SetVolume(sent))||FAILED(voice->SubmitSourceBuffer(&buffer))||FAILED(voice->Start())){
        ++failures;Stop(index);channel={};return false;
    }
    channel.open=true;channel.playing=true;channel.pcmVoice=true;channel.volumeDevice=false;
    channel.remaining=duration+.10f;channel.path=path;++starts;
    if(validate){
        XAUDIO2_VOICE_STATE state{};voice->GetState(&state,XAUDIO2_VOICE_NOSAMPLESPLAYED);
        float observed=0;voice->GetVolume(&observed);
        queuedChecks+=state.BuffersQueued>0;volumeChecks+=observed==sent;
    }
    return true;
}
inline void Write(std::ostream& out){out<<"{\"enabled\":"<<(enabled?"true":"false")
    <<",\"ready\":"<<(ready?"true":"false")<<",\"clips\":"<<clips.size()
    <<",\"starts\":"<<starts<<",\"failures\":"<<failures<<",\"queued_checks\":"<<queuedChecks
    <<",\"volume_checks\":"<<volumeChecks<<"}";}
}

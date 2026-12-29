#pragma once
// Compact, original acoustic cues. The same envelope drives all bells so that
// the second, shorter warning can be recognised without looking at the strip.
namespace Tidebreak::Chime {
enum class Note : int { Watch, Blockade, Clear, Victory, Defeat, Horn, Depth, Wake, Rattle, Shelter, Timber, Crossing, Count };
constexpr int channels=int(Note::Count), hz=32000;
inline std::vector<int16_t> Synthesize(Note cue){
    constexpr float lengths[channels]={1.16f,1.25f,.79f,2.46f,2.62f,3.45f,8.4f,2.84f,2.84f,.46f,.66f,.85f};
    float length=lengths[int(cue)];
    std::vector<float> mix(size_t(hz*length),0);
    const auto stroke=[&](float onset,float pitch,float gain,float ring){
        // A fast strike with more rapidly damped, inharmonic upper partials.
        constexpr float ratio[]={.5f,1.f,1.195f,1.505f,2.017f,2.57f,3.19f,4.13f,5.24f};
        constexpr float power[]={.14f,.41f,.048f,.093f,.21f,.068f,.089f,.052f,.025f};
        int start=int(onset*hz);
        for(int j=0;j<9;++j){
            double phase=6.283185307179586*pitch*ratio[j]/hz;
            double c=2*std::cos(phase),previous=-std::sin(phase),value=0;
            const float fade=std::exp(-(3.9f+.37f*j*j)/(hz*ring));
            float a=gain*power[j];
            for(size_t i=start;i<mix.size() && a>.00001f;++i){
                mix[i]+=a*float(value)*std::min(1.f,float(i-start)/74.f);
                a*=fade;
                double next=c*value-previous;previous=value;value=next;
            }
        }
    };
    switch(cue){
        case Note::Crossing:
            stroke(0,329.63f,.68f,.54f);stroke(.13f,246.94f,.61f,.61f);break;
        case Note::Watch:stroke(0,587.33f,.71f,1.03f);break;
        case Note::Blockade:
            stroke(0,587.33f,.64f,.59f);stroke(.168f,587.33f,.7f,1.03f);break;
        case Note::Clear:
            stroke(0,880.f,.31f,.42f);stroke(.086f,1318.51f,.24f,.57f);break;
        case Note::Victory:
            stroke(.2f,293.66f,.65f,1.45f);stroke(.48f,440,.50f,1.15f);
            stroke(.86f,587.33f,.39f,1.4f);stroke(.93f,739.99f,.24f,1.28f);break;
        case Note::Defeat:
            stroke(.17f,220.f,.65f,1.55f);stroke(.66f,146.83f,.74f,1.88f);break;
        case Note::Shelter:
        case Note::Timber:{
            // A batten being drawn across the rail and a lower hull response.
            const bool latch=cue==Note::Shelter;
            uint32_t key=0xa371fb23u;
            float damp=0;
            for(int i=0;i<int(mix.size());++i){
                const float t=float(i)/hz;
                key=1664525u*key+1013904223u;
                damp+=.09f*(float(key>>8)*(2.f/16777216.f)-1.f-damp);
                const float base=latch?154.f:83.f;
                const float env=std::min(1.f,t*320.f)*std::exp(-(latch?19.f:10.f)*t);
                mix[i]=env*(.44f*damp+.28f*std::sin(6.283185f*base*t*(1.f+.29f*std::exp(-35*t))));
            }
            stroke(.056f,latch?342.f:125.f,.35f,.27f);
            break;
        }
        case Note::Horn:
        case Note::Depth:
        case Note::Wake:
        case Note::Rattle:{
            // Band-limited breath and noise, using our own deterministic
            // source. These one-shots obey the normal pause/volume routing.
            uint32_t key=0x81d93f23u;
            float low=0,mid=0,hum=0;
            double phase=0;
            const auto ease=[](float x){x=std::clamp(x,0.f,1.f);return x*x*(3-2*x);};
            for(size_t i=0;i<mix.size();++i){
                const float t=float(i)/hz;
                key=1664525u*key+1013904223u;
                const float noise=float(key>>8)*(2.f/16777216.f)-1.f;
                low+=.024f*(noise-low);mid+=.14f*(noise-mid);hum+=.012f*(low-hum);
                if(cue==Note::Horn){
                    const float env=ease(t/.21f)*(1-ease((t-1.78f)/1.62f));
                    phase+=6.2831853*(71.8f+.84f*ease(t/.36f)+.13f*std::sin(9.f*t))/hz;
                    mix[i]=env*(.34f*float(std::sin(phase))+.26f*float(std::sin(phase*2.004))+
                        .162f*float(std::sin(phase*3))+.073f*float(std::sin(phase*5.006))+.22f*low);
                }else if(cue==Note::Depth){
                    const float env=ease(t/.141f)*(1.f-ease((t-.449f)/3.238f));
                    phase+=6.2831853*(48.f+7.f*std::sin(.48f*t))/hz;
                    mix[i]=env*(.65f*low+1.46f*hum+.078f*float(std::sin(phase)));
                }else if(cue==Note::Wake){
                    const float power=ease(t/.61f)*(1-ease((t-.86f)/1.97f));
                    mix[i]=power*(1.8f*hum+.72f*low+.48f*mid);
                }else{
                    const float env=ease(t/.06f)*(1-ease((t-.69f)/2.1f));
                    mix[i]=env*(.76f*low+1.8f*hum+.27f*mid*std::max(0.f,std::sin(35*t)*std::sin(61*t)));
                }
            }
            if(cue==Note::Depth){
                for(int n=0;n<61;++n){
                    const float pos=std::fmod(.037f+float(n)*.381966f,1.f);
                    const float born=.038f+3.443f*pos*pos;
                    const int start=int(born*hz);
                    const float heard=1.f-ease((born-.185f)/3.205f);
                    const float freq=304.f+168.f*std::sin(6.2f*n)+164.f*std::sin(2.37f*n);
                    for(int j=0;j<hz/7;++j){
                        const float age=float(j)/hz;
                        mix[start+j]+=.117f*heard*std::sin(6.283185f*age*freq*(1.f+3.8f*age))*std::exp(-39.f*age);
                    }
                }
            }
            if(cue==Note::Wake){stroke(.12f,293.66f,.27f,2.1f);stroke(.49f,440.f,.22f,2.7f);}
            if(cue==Note::Rattle){stroke(.1f,73.42f,.4f,1.5f);stroke(.24f,98.f,.23f,2.3f);}
            break;
        }
        default:break;
    }
    std::vector<int16_t> pcm(mix.size());
    for(size_t i=0;i<mix.size();++i){
        float endFade=std::min(1.f,float(mix.size()-1-i)/1600.f);
        pcm[i]=int16_t(32760.f*endFade*std::clamp(mix[i],-1.f,1.f));
    }
    return pcm;
}
struct Alert {
    IXAudio2SourceVoice* voice=nullptr;
    std::vector<int16_t> pcm;
};
inline std::array<Alert,channels> sound;
inline void Prepare(){
    if(!g_audio.musicXAudioReady || !g_audio.musicEngine)return;
    WAVEFORMATEX format{};
    format.wFormatTag=WAVE_FORMAT_PCM;
    format.nChannels=1;format.nSamplesPerSec=hz;format.wBitsPerSample=16;
    format.nBlockAlign=2;format.nAvgBytesPerSec=hz*2;
    for(int i=0;i<channels;++i){
        auto& a=sound[i];
        if(a.voice)continue;
        if(a.pcm.empty())a.pcm=Synthesize(Note(i));
        if(FAILED(g_audio.musicEngine->CreateSourceVoice(&a.voice,&format)))a.voice=nullptr;
    }
}
inline void Silence(bool freeVoice=false){
    for(auto& a:sound)if(a.voice){
        a.voice->Stop();
        a.voice->FlushSourceBuffers();
        if(freeVoice){
            a.voice->DestroyVoice();
            a.voice=nullptr;
        }
    }
}
inline void Play(Note cue,float side=0.f){
    auto& a=sound[int(cue)];
    if(!g_audio.appActive || !a.voice || g_game.masterVolume<=.01f || a.pcm.empty())return;
    a.voice->Stop();
    a.voice->FlushSourceBuffers();
    // Bearings use the bow as zero, just like the rose. Leave the mono
    // and surround routes intact. Equal power preserves quiet off-side cues.
    if((cue==Note::Watch||cue==Note::Blockade||cue==Note::Crossing||cue==Note::Timber) && g_audio.musicMasteringVoice){
        XAUDIO2_VOICE_DETAILS info{};
        g_audio.musicMasteringVoice->GetVoiceDetails(&info);
        if(info.InputChannels==2){
            const float pan=std::clamp(side,-1.f,1.f)*.78f;
            const float gains[2]={std::sqrt(.5f*(1.f-pan)),std::sqrt(.5f*(1.f+pan))};
            a.voice->SetOutputMatrix(g_audio.musicMasteringVoice,1,2,gains);
        }
    }
    a.voice->SetVolume(std::clamp(g_game.masterVolume,0.f,1.f)*.43f);
    XAUDIO2_BUFFER buf{};
    buf.Flags=XAUDIO2_END_OF_STREAM;
    buf.AudioBytes=UINT32(a.pcm.size()*sizeof(int16_t));
    buf.pAudioData=reinterpret_cast<const BYTE*>(a.pcm.data());
    if(SUCCEEDED(a.voice->SubmitSourceBuffer(&buf)))a.voice->Start();
}
}

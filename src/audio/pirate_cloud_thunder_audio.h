#pragma once
#include "rendering/atmosphere/pirate_cloud_brush.h"

namespace CloudThunder
{
inline std::wstring path;
struct Pending{float delay=0,volume=0;};
inline std::array<Pending,8> pending{};
inline bool wasActive=false;
inline float cooldown=3,lastGameTime=0;
inline uint32_t selectionSequence=0;

inline void Initialize()
{
    path=AudioFullPath(L"generated_audio\\cloud_thunder_v1.wav");
    if(AudioFileExists(path))return;
    constexpr uint32_t rate=22050,frames=rate*6,bytes=frames*2,riff=36+bytes,fmt=16,byteRate=rate*2;
    constexpr uint16_t pcm=1,channels=1,align=2,bits=16;
    std::vector<int16_t> samples(frames);uint32_t random=0x619d82abu;
    float low=0,body=0;
    for(uint32_t i=0;i<frames;++i)
    {
        random^=random<<13;random^=random>>17;random^=random<<5;
        const float noise=float(static_cast<int32_t>(random))/2147483648.0f,t=float(i)/rate;
        low+=(noise-low)*.025f;body+=(low-body)*.035f;
        const float rumble=(low*.8f+body*3.0f+std::sin(t*47.0f)*.025f)*
            std::exp(-t*.65f)*(1-std::exp(-t*14.0f));
        float crack=0;
        for(int hit=0;hit<4;++hit)
        {
            const float local=t-hit*hit*.065f;
            if(local>=0)crack+=noise*.18f*std::exp(-local*(34+hit*9));
        }
        const float tail=std::min(1.0f,(6-t)*2);
        samples[i]=int16_t(std::tanh((rumble+crack)*1.5f)*tail*29000);
    }
    CreateDirectoryW(L"generated_audio",nullptr);
    std::ofstream file(path,std::ios::binary|std::ios::trunc);if(!file)return;
    const auto put=[&](const auto& value){file.write(reinterpret_cast<const char*>(&value),sizeof(value));};
    file.write("RIFF",4);put(riff);file.write("WAVEfmt ",8);put(fmt);put(pcm);put(channels);
    put(rate);put(byteRate);put(align);put(bits);file.write("data",4);put(bytes);
    file.write(reinterpret_cast<const char*>(samples.data()),bytes);
}
inline void Update(float dt)
{
    const float elapsed=std::clamp(g_game.timeSeconds-lastGameTime,0.0f,.25f);lastGameTime=g_game.timeSeconds;
    const bool active=CloudBrush::enabled&&CloudBrush::renderActive&&CloudBrush::layout->hasPaint&&CloudBrush::storm&&
        g_game.debugVolumetricCloudsEnabled&&g_game.debugCloudLightningEnabled&&g_game.debugCloudLightningDensity>0&&
        g_game.flow==GameFlow::Playing&&g_audio.appActive;
    if(!active){pending={};cooldown=3;wasActive=false;return;}
    if(!wasActive){cooldown=3;wasActive=true;}
    for(auto& sound:pending)if(sound.volume>0)
    {
        sound.delay-=std::max(dt,0.0f);
        if(sound.delay<=0)
        {
            if(ExplosionSfxEnabled())PlayExplosionSfxLayerNow(path,6,sound.volume*g_game.masterVolume,true,true);
            sound={};
        }
    }
    cooldown-=elapsed*std::clamp(g_game.debugCloudLightningDensity/3.0f,0.0f,1.0f);
    if(cooldown>0)return;
    // A missed painted cell must advance sampling too; the event count only
    // advances for a real strike and otherwise repeats the same empty sample.
    const uint32_t seed=++selectionSequence;
    cooldown=CloudBrush::stormInterval*(.75f+.5f*LightningHash01(seed,871u));
    auto listener=ExplosionListenerPosition();
    if(PirateGraphics::flyCamera.enabled&&PirateGraphics::flyCamera.initialized)
    {
        const auto& p=PirateGraphics::flyCamera.pose.position;listener={p[0],p[1],p[2]};
    }
    const auto& layout=*CloudBrush::layout;
    const float phase=CloudBrush::Phase(g_game.timeSeconds),c=std::cos(phase),s=std::sin(phase);
    const float cx=layout.minimumX+CloudBrush::Span*.5f,cz=layout.minimumZ+CloudBrush::Span*.5f;
    float score=0;XMFLOAT3 position{};
    for(uint32_t attempt=0;attempt<40;++attempt)
    {
        const int index=int(LightningHash01(seed,880u+attempt*3)*CloudBrush::LayerCount)%CloudBrush::LayerCount;
        const auto& layer=layout.layers[index];if(!layer.hasPaint)continue;
        const int x=1+int(LightningHash01(seed,881u+attempt*3)*(CloudBrush::Size-2))%(CloudBrush::Size-2);
        const int z=1+int(LightningHash01(seed,882u+attempt*3)*(CloudBrush::Size-2))%(CloudBrush::Size-2);
        const float mass=layer.pixels[z*CloudBrush::Size+x];if(mass<.45f)continue;
        const float dx=(x+.5f)*CloudBrush::Cell-CloudBrush::Span*.5f;
        const float dz=(z+.5f)*CloudBrush::Cell-CloudBrush::Span*.5f;
        const XMFLOAT3 candidate{cx+c*dx-s*dz,layer.base+layer.depth*.5f,cz+s*dx+c*dz};
        const float a=candidate.x-listener.x,b=candidate.z-listener.z;
        if(a*a+b*b>3000.0f*3000.0f)continue;
        if(mass>score){score=mass;position=candidate;}
    }
    if(score==0)return;
    for(auto& event:g_game.lightningEvents)if(!event.active)
    {
        event={};event.active=true;event.authoredCloud=true;event.cloudToGround=false;
        event.worldPosition={position.x,position.z};event.strikeHeight=position.y;
        event.duration=.72f+.18f*LightningHash01(seed,901u);event.intensity=1.1f;
        event.seed=(++g_game.lightningEventCounter)*0x9e3779b9u+0x7f4a7c15u;
        const float x=position.x-listener.x,y=position.y-listener.y,z=position.z-listener.z;
        const float distance=std::sqrt(x*x+y*y+z*z);
        for(auto& sound:pending)if(sound.volume==0)
        {sound={distance/343.0f,.85f/(1+distance/1100.0f)};break;}
        break;
    }
}
}

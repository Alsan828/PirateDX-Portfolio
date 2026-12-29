#pragma once
#include "diagnostics/performance/pirate_naval_audio_observation.h"

#include <mmsystem.h>
#include "app/pirate_startup_inline_video.h"
#include "rendering/ui/pirate_ui_style.h"

#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mfreadwrite.lib")
#pragma comment(lib, "mfuuid.lib")
#pragma comment(lib, "xaudio2.lib")

enum class UiSfxCue
{
    Click,
    Confirm,
    Back,
    Coin,
    Pickup,
    Equip,
    Open,
    Error,
    Count
};

enum class MusicTrack
{
    None,
    OpenSea1,
    OpenSea2,
    OpenSea3,
    Rainstorm,
    Fog,
    Night,
    Tavern,
    Nameless,
    Island1,
    Island2,
    PirateDX,
    Town,
    PiratesLife,
    Count
};

struct MusicChannel
{
    bool open = false;
    bool usesXAudio = false;
    bool repeat = false;
    MusicTrack track = MusicTrack::None;
    float volume = 0.0f;
    int volumeSent = -1;
    long long durationMs = 0;
    uint32_t sampleRate = 0;
    IXAudio2SourceVoice* sourceVoice = nullptr;
    std::vector<uint8_t> pcmData;
};

struct UiSfxChannel
{
    bool open = false;
    bool playing = false;
    float remaining = 0.0f;
    std::wstring path;
};

namespace ExplosionPcmAudio {
inline bool enabled=true,validate=false;
inline bool Initialize();inline bool Has(const std::wstring&);
inline bool Play(int,const std::wstring&,float,float);inline void Stop(int);inline void Shutdown();
}

struct ExplosionSfxChannel
{
    // An idle channel can retain its WAV while remaining available to the
    // original first-idle/shortest-playing-voice selection policy.
    bool open = false;
    bool playing = false;
    bool volumeDevice = false;
    bool pcmVoice = false;
    float remaining = 0.0f;
    std::wstring path;
};

struct AudioState
{
    bool initialized = false;
    bool musicComOwned = false;
    bool musicMfStarted = false;
    bool musicXAudioReady = false;
    IXAudio2* musicEngine = nullptr;
    IXAudio2MasteringVoice* musicMasteringVoice = nullptr;
    bool appActive = true;
    bool loadingActive = false;
    bool rainOpen = false;
    bool windOpen = false;
    float rainVolume = 0.0f;
    float windVolume = 0.0f;
    int rainVolumeSent = -1;
    int windVolumeSent = -1;
    int activeMusicChannel = 0;
    MusicTrack currentMusicTrack = MusicTrack::None;
    MusicTrack pendingMusicTrack = MusicTrack::None;
    bool pendingMusicRepeat = false;
    bool musicFadeOutActive = false;
    float musicFadeOutTimer = 0.0f;
    std::array<float, 2> musicFadeOutStartVolumes{};
    int menuMusicIndex = 0;
    float menuMusicProgress = 0.0f;
    float menuMusicPollTimer = 0.0f;
    float menuMusicVisualClock = 0.0f;
    bool menuMusicPaused = false;
    float menuMusicPlayerLeft = 0.018f;
    float menuMusicPlayerTop = 0.914f;
    bool menuMusicPlayerMinimized = true;
    std::wstring rainAmbiencePath;
    std::wstring windAmbiencePath;
    std::array<std::wstring, static_cast<size_t>(MusicTrack::Count)> musicPaths{};
    std::array<MusicChannel, 2> musicChannels{};
    std::array<std::wstring, static_cast<size_t>(UiSfxCue::Count)> uiSfxPaths{};
    std::array<UiSfxChannel, 8> uiSfxChannels{};
    int uiSfxCursor = 0;
    std::array<std::wstring, 6> explosionStylePaths{};
    std::array<std::wstring, 6> explosionSurfacePaths{};
    std::array<std::wstring, 6> explosionImpactPaths{};
    float explosionImpactCooldown = 0.0f;
    std::array<ExplosionSfxChannel, 12> explosionSfxChannels{};
    int explosionSfxCursor = 0;
};

AudioState g_audio;
#include "gameplay/tidebreak/chime.h"

struct MenuMusicPlayerLayout
{
    float left,top,width,height,aspect;
    bool compact;

    PirateUi::Rect Bounds() const { return {left,top,width,height}; }
    PirateUi::Rect Toggle() const
    {
        if(compact)return Bounds();
        const float size=.045f, w=size*aspect;
        return {left+width-w-.012f*aspect,top+.010f,w,size};
    }
    PirateUi::Rect DragHandle() const
    {
        return {left,top,Toggle().x-left,.078f};
    }
    PirateUi::Rect Control(int index) const
    {
        constexpr float buttonHeight=.044f;
        const float buttonWidth=buttonHeight*aspect;
        const float x=index<3?left+(.019f+.055f*index)*aspect:
            left+width-(index==3?.151f:.063f)*aspect;
        return {x,top+.123f,buttonWidth,buttonHeight};
    }
};

MenuMusicPlayerLayout CurrentMenuMusicPlayerLayout(float aspect)
{
    aspect=std::clamp(aspect,.01f,2.f);
    const bool compact=g_audio.menuMusicPlayerMinimized;
    const float width=compact?std::max(.224f,.340f*aspect):std::max(.318f,.395f*aspect);
    const float height=compact?.050f:.183f;
    constexpr float margin=.008f;
    return {std::clamp(g_audio.menuMusicPlayerLeft,margin,1.f-width-margin),
        std::clamp(g_audio.menuMusicPlayerTop,margin,1.f-height-margin),width,height,aspect,compact};
}

void ClampMenuMusicPlayerPosition(float aspect)
{
    const auto layout=CurrentMenuMusicPlayerLayout(aspect);
    g_audio.menuMusicPlayerLeft=layout.left;
    g_audio.menuMusicPlayerTop=layout.top;
}

constexpr std::array<MusicTrack, 10> kMenuMusicPlaylist{
    MusicTrack::PirateDX,
    MusicTrack::Nameless,
    MusicTrack::Tavern,
    MusicTrack::OpenSea1,
    MusicTrack::OpenSea2,
    MusicTrack::OpenSea3,
    MusicTrack::Rainstorm,
    MusicTrack::Fog,
    MusicTrack::Night,
    MusicTrack::PiratesLife};

const char* MusicTrackDisplayName(MusicTrack track)
{
    switch (track)
    {
    case MusicTrack::OpenSea1: return "BLUE WATER PASSAGE";
    case MusicTrack::OpenSea2: return "RIDE ON, OVER THE BLUE";
    case MusicTrack::OpenSea3: return "SALTWIND PASSAGE";
    case MusicTrack::Rainstorm: return "HEAVE HO RAINSTORM";
    case MusicTrack::Fog: return "THE FOG THAT SWALLOWS NAMES";
    case MusicTrack::Night: return "MOONLIT KEEL";
    case MusicTrack::Tavern: return "THE SEA'S LAST CALL";
    case MusicTrack::Nameless: return "NAMELESS";
    case MusicTrack::PirateDX: return "PIRATEDX";
    case MusicTrack::PiratesLife: return "A PIRATE'S LIFE IS ALL I WANT";
    case MusicTrack::Town: return "海风归处";
    case MusicTrack::Island1: return "ISLAND 1";
    case MusicTrack::Island2: return "ISLAND 2";
    default: return "NO TRACK";
    }
}

bool AudioFileExists(const std::wstring& path)
{
    const DWORD attributes = GetFileAttributesW(path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

std::wstring AudioDirectoryOf(const std::wstring& path)
{
    const size_t slash = path.find_last_of(L"\\/");
    return slash == std::wstring::npos ? L"." : path.substr(0, slash);
}

std::wstring AudioFullPath(const std::wstring& path)
{
    wchar_t fullPath[MAX_PATH]{};
    const DWORD written = GetFullPathNameW(path.c_str(), static_cast<DWORD>(std::size(fullPath)), fullPath, nullptr);
    return written > 0 && written < std::size(fullPath) ? std::wstring(fullPath) : path;
}

std::wstring ResolveAudioAssetPath(const wchar_t* fileName)
{
    std::array<std::wstring, 4> roots{};
    roots[0] = L"assets\\audio\\";

    wchar_t modulePath[MAX_PATH]{};
    if (GetModuleFileNameW(nullptr, modulePath, static_cast<DWORD>(std::size(modulePath))) > 0)
    {
        const std::wstring exeDir = AudioDirectoryOf(modulePath);
        roots[1] = exeDir + L"\\assets\\audio\\";
        roots[2] = exeDir + L"\\..\\..\\..\\assets\\audio\\";
    }

    wchar_t currentDir[MAX_PATH]{};
    if (GetCurrentDirectoryW(static_cast<DWORD>(std::size(currentDir)), currentDir) > 0)
    {
        roots[3] = std::wstring(currentDir) + L"\\assets\\audio\\";
    }

    for (const std::wstring& root : roots)
    {
        if (root.empty())
        {
            continue;
        }

        const std::wstring candidate = AudioFullPath(root + fileName);
        if (AudioFileExists(candidate))
        {
            return candidate;
        }
    }
    return L"";
}

bool AudioSendMciCommand(const wchar_t* command)
{
    if(!NavalAudioObservation::Active())return mciSendStringW(command,nullptr,0,nullptr)==0;
    CreaturePerformanceTimer timer(CreatureCpuStage::NavalMciCommands);
    const auto error=mciSendStringW(command,nullptr,0,nullptr);
    NavalAudioObservation::Observe(command,error);return error==0;
}

bool AudioSendMciCommand(const std::wstring& command)
{
    return AudioSendMciCommand(command.c_str());
}

float UiSfxDuration(UiSfxCue cue)
{
    switch (cue)
    {
    case UiSfxCue::Click: return 0.09f;
    case UiSfxCue::Confirm: return 0.17f;
    case UiSfxCue::Back: return 0.14f;
    case UiSfxCue::Coin: return 0.32f;
    case UiSfxCue::Pickup: return 0.22f;
    case UiSfxCue::Equip: return 0.18f;
    case UiSfxCue::Open: return 0.34f;
    case UiSfxCue::Error: return 0.20f;
    default: return 0.12f;
    }
}

float UiSfxVolume(UiSfxCue cue)
{
    switch (cue)
    {
    case UiSfxCue::Click: return 0.12f;
    case UiSfxCue::Confirm: return 0.18f;
    case UiSfxCue::Back: return 0.15f;
    case UiSfxCue::Coin: return 0.24f;
    case UiSfxCue::Pickup: return 0.18f;
    case UiSfxCue::Equip: return 0.17f;
    case UiSfxCue::Open: return 0.19f;
    case UiSfxCue::Error: return 0.16f;
    default: return 0.15f;
    }
}

void WriteUiSfxWav(const std::wstring& path, UiSfxCue cue)
{
    constexpr uint32_t sampleRate = 22050;
    constexpr uint16_t channels = 2;
    constexpr uint16_t bitsPerSample = 16;
    const float duration = UiSfxDuration(cue);
    const uint32_t frameCount = static_cast<uint32_t>(duration * sampleRate);
    std::vector<int16_t> samples(static_cast<size_t>(frameCount) * channels);
    uint32_t noiseState = 0x9E3779B9u ^ (static_cast<uint32_t>(cue) + 1u) * 0x85EBCA6Bu;
    float woodBody = 0.0f;
    const auto tone = [](float t, float frequency, float decay, float delay = 0.0f)
    {
        const float local = t - delay;
        if (local < 0.0f) return 0.0f;
        const float attack = 1.0f - std::exp(-local * 240.0f);
        return std::sin(local * frequency * 2.0f * kPi) * attack * std::exp(-local * decay);
    };

    for (uint32_t frame = 0; frame < frameCount; ++frame)
    {
        noiseState ^= noiseState << 13;
        noiseState ^= noiseState >> 17;
        noiseState ^= noiseState << 5;
        const float noise = static_cast<float>(static_cast<int32_t>(noiseState)) / 2147483648.0f;
        woodBody += (noise - woodBody) * 0.11f;
        const float t = static_cast<float>(frame) / static_cast<float>(sampleRate);
        float signal = 0.0f;
        switch (cue)
        {
        case UiSfxCue::Click:
            signal = tone(t, 920.0f, 42.0f) * 0.34f + woodBody * std::exp(-t * 52.0f) * 0.22f;
            break;
        case UiSfxCue::Confirm:
            signal = tone(t, 660.0f, 24.0f) * 0.28f + tone(t, 990.0f, 25.0f, 0.052f) * 0.34f;
            break;
        case UiSfxCue::Back:
            signal = tone(t, 610.0f, 27.0f) * 0.26f + tone(t, 390.0f, 25.0f, 0.035f) * 0.24f;
            break;
        case UiSfxCue::Coin:
            signal = tone(t, 1840.0f, 13.0f) * 0.27f + tone(t, 2790.0f, 16.0f) * 0.17f +
                tone(t, 2250.0f, 14.0f, 0.075f) * 0.29f + tone(t, 3370.0f, 18.0f, 0.075f) * 0.13f;
            break;
        case UiSfxCue::Pickup:
            signal = woodBody * std::exp(-t * 18.0f) * 0.19f + tone(t, 760.0f, 18.0f, 0.055f) * 0.24f +
                tone(t, 1140.0f, 21.0f, 0.085f) * 0.18f;
            break;
        case UiSfxCue::Equip:
            signal = tone(t, 175.0f, 30.0f) * 0.34f + woodBody * std::exp(-t * 34.0f) * 0.25f +
                tone(t, 880.0f, 27.0f, 0.038f) * 0.16f;
            break;
        case UiSfxCue::Open:
        {
            const float creakFrequency = 150.0f + t * 260.0f;
            signal = std::sin(t * creakFrequency * 2.0f * kPi) * std::exp(-t * 7.0f) * 0.16f +
                woodBody * std::exp(-t * 8.0f) * 0.18f + tone(t, 125.0f, 20.0f, 0.19f) * 0.25f;
            break;
        }
        case UiSfxCue::Error:
            signal = tone(t, 205.0f, 22.0f) * 0.31f + tone(t, 168.0f, 24.0f, 0.075f) * 0.29f;
            break;
        default:
            break;
        }
        signal = std::tanh(signal * 1.45f) * 0.82f;
        const float tail = Clamp01((duration - t) / 0.018f);
        const int16_t pcm = static_cast<int16_t>(std::clamp(signal * tail, -1.0f, 1.0f) * 32767.0f);
        samples[static_cast<size_t>(frame) * 2] = pcm;
        samples[static_cast<size_t>(frame) * 2 + 1] = pcm;
    }

    const uint32_t dataSize = static_cast<uint32_t>(samples.size() * sizeof(int16_t));
    const uint32_t riffSize = 36u + dataSize;
    const uint32_t byteRate = sampleRate * channels * bitsPerSample / 8u;
    const uint16_t blockAlign = channels * bitsPerSample / 8u;
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    if (!file) return;
    file.write("RIFF", 4);
    file.write(reinterpret_cast<const char*>(&riffSize), sizeof(riffSize));
    file.write("WAVEfmt ", 8);
    const uint32_t fmtSize = 16;
    const uint16_t format = 1;
    file.write(reinterpret_cast<const char*>(&fmtSize), sizeof(fmtSize));
    file.write(reinterpret_cast<const char*>(&format), sizeof(format));
    file.write(reinterpret_cast<const char*>(&channels), sizeof(channels));
    file.write(reinterpret_cast<const char*>(&sampleRate), sizeof(sampleRate));
    file.write(reinterpret_cast<const char*>(&byteRate), sizeof(byteRate));
    file.write(reinterpret_cast<const char*>(&blockAlign), sizeof(blockAlign));
    file.write(reinterpret_cast<const char*>(&bitsPerSample), sizeof(bitsPerSample));
    file.write("data", 4);
    file.write(reinterpret_cast<const char*>(&dataSize), sizeof(dataSize));
    file.write(reinterpret_cast<const char*>(samples.data()), dataSize);
}

void InitializeUiSfxAudio()
{
    CreateDirectoryW(L"generated_audio", nullptr);
    const std::array<const wchar_t*, static_cast<size_t>(UiSfxCue::Count)> names{{
        L"generated_audio\\ui_click.wav",
        L"generated_audio\\ui_confirm.wav",
        L"generated_audio\\ui_back.wav",
        L"generated_audio\\ui_coin.wav",
        L"generated_audio\\ui_pickup.wav",
        L"generated_audio\\ui_equip.wav",
        L"generated_audio\\ui_open.wav",
        L"generated_audio\\ui_error.wav"}};
    for (size_t i = 0; i < names.size(); ++i)
    {
        g_audio.uiSfxPaths[i] = AudioFullPath(names[i]);
        if (!AudioFileExists(g_audio.uiSfxPaths[i]))
        {
            WriteUiSfxWav(g_audio.uiSfxPaths[i], static_cast<UiSfxCue>(i));
        }
    }
}

void CloseUiSfxChannel(int channelIndex)
{
    if (channelIndex < 0 || channelIndex >= static_cast<int>(g_audio.uiSfxChannels.size())) return;
    UiSfxChannel& channel = g_audio.uiSfxChannels[static_cast<size_t>(channelIndex)];
    if (channel.open)
    {
        const std::wstring alias = L"pirate_ui_sfx_" + std::to_wstring(channelIndex);
        AudioSendMciCommand(L"stop " + alias);
        AudioSendMciCommand(L"close " + alias);
    }
    channel = {};
}

void PlayUiSfx(UiSfxCue cue)
{
    if (!g_audio.initialized || !g_audio.appActive || g_game.masterVolume <= 0.01f) return;
    const size_t cueIndex = static_cast<size_t>(cue);
    if (cueIndex >= g_audio.uiSfxPaths.size()) return;
    const std::wstring& path = g_audio.uiSfxPaths[cueIndex];
    if (path.empty()) return;

    const int channelIndex = g_audio.uiSfxCursor % static_cast<int>(g_audio.uiSfxChannels.size());
    UiSfxChannel& channel = g_audio.uiSfxChannels[static_cast<size_t>(channelIndex)];
    const bool reuse = channel.open && channel.path == path;
    // Keep the original round-robin choice and missing-file cursor behavior.
    if (!reuse && !AudioFileExists(path)) return;
    ++g_audio.uiSfxCursor;
    const std::wstring alias = L"pirate_ui_sfx_" + std::to_wstring(channelIndex);
    const int volume = static_cast<int>(Clamp01(g_game.masterVolume * UiSfxVolume(cue)) * 1000.0f + 0.5f);
    const auto play = [&]()
    {
        return AudioSendMciCommand(L"setaudio " + alias + L" volume to " + std::to_wstring(volume)) &&
            AudioSendMciCommand(L"play " + alias + L" from 0");
    };
    if (reuse && (!channel.playing || AudioSendMciCommand(L"stop " + alias)) && play())
    {
        channel.playing = true;
        channel.remaining = UiSfxDuration(cue) + 0.08f;
        return;
    }
    CloseUiSfxChannel(channelIndex);
    if (!AudioSendMciCommand(L"open \"" + path + L"\" type waveaudio alias " + alias)) return;
    channel.open = true;
    channel.path = path;
    if (!play())
    {
        CloseUiSfxChannel(channelIndex);
        return;
    }
    channel.playing = true;
    channel.remaining = UiSfxDuration(cue) + 0.08f;
}

void UpdateUiSfx(float dt)
{
    for (int i = 0; i < static_cast<int>(g_audio.uiSfxChannels.size()); ++i)
    {
        UiSfxChannel& channel = g_audio.uiSfxChannels[static_cast<size_t>(i)];
        if (!channel.playing) continue;
        channel.remaining -= std::max(dt, 0.0f);
        if (channel.remaining <= 0.0f)
        {
            const std::wstring alias = L"pirate_ui_sfx_" + std::to_wstring(i);
            if (!AudioSendMciCommand(L"stop " + alias)) CloseUiSfxChannel(i);
            else
            {
                channel.playing = false;
                channel.remaining = 0.0f;
            }
        }
    }
}

float ExplosionStyleSfxDuration(ExplosionStyle style)
{
    switch (style)
    {
    case ExplosionStyle::Incendiary: return 2.8f;
    case ExplosionStyle::Electrical: return 2.1f;
    case ExplosionStyle::BlackPowder: return 3.4f;
    case ExplosionStyle::GroundImpact: return 2.4f;
    case ExplosionStyle::RockImpact: return 2.1f;
    default: return 3.0f;
    }
}

void WriteExplosionSfxWav(const std::wstring& path, int profile, bool surfaceLayer, bool landingLayer = false)
{
    constexpr uint32_t sampleRate = 22050;
    constexpr uint16_t channels = 2;
    constexpr uint16_t bitsPerSample = 16;
    const float duration = landingLayer ? 0.42f : surfaceLayer ? 0.92f : ExplosionStyleSfxDuration(static_cast<ExplosionStyle>(profile));
    const uint32_t frameCount = static_cast<uint32_t>(duration * sampleRate);
    std::vector<int16_t> samples(static_cast<size_t>(frameCount) * channels);
    uint32_t noiseState = 0xA341316Cu ^ (static_cast<uint32_t>(profile) + 1u) * 0x9E3779B9u ^ (surfaceLayer ? 0xC8013EA4u : 0u);
    float low = 0.0f;
    float low2 = 0.0f;
    float debrisBody = 0.0f;
    for (uint32_t frame = 0; frame < frameCount; ++frame)
    {
        noiseState ^= noiseState << 13;
        noiseState ^= noiseState >> 17;
        noiseState ^= noiseState << 5;
        const float noise = static_cast<float>(static_cast<int32_t>(noiseState)) / 2147483648.0f;
        low += (noise - low) * 0.018f;
        low2 += (low - low2) * 0.010f;
        debrisBody += (noise - debrisBody) * (surfaceLayer && profile == static_cast<int>(ExplosionSurfaceKind::Metal) ? 0.28f : 0.10f);
        const float high = noise - low;
        const float t = static_cast<float>(frame) / static_cast<float>(sampleRate);
        float signal = 0.0f;
        if (surfaceLayer)
        {
            const float materialTone = profile == static_cast<int>(ExplosionSurfaceKind::Metal) ? 940.0f :
                (profile == static_cast<int>(ExplosionSurfaceKind::Wood) ? 235.0f :
                (profile == static_cast<int>(ExplosionSurfaceKind::Water) ? 118.0f : 155.0f));
            for (int hit = 0; hit < (landingLayer ? 1 : 7); ++hit)
            {
                const float start = landingLayer ? 0.0f : 0.040f + static_cast<float>(hit * hit) * 0.012f + static_cast<float>((hit * 7 + profile * 3) % 5) * 0.008f;
                const float local = t - start;
                if (local < 0.0f) continue;
                const float hitEnvelope = std::exp(-local * (24.0f + static_cast<float>(hit) * 2.7f));
                signal += (debrisBody * 0.46f + std::sin(local * materialTone * (1.0f + hit * 0.11f) * 2.0f * kPi) * 0.18f) * hitEnvelope;
            }
            if (profile == static_cast<int>(ExplosionSurfaceKind::Water))
            {
                signal += low * std::exp(-t * 3.2f) * 0.62f + high * std::exp(-t * 8.0f) * 0.10f;
            }
            else if (profile == static_cast<int>(ExplosionSurfaceKind::Mud) || profile == static_cast<int>(ExplosionSurfaceKind::Grass))
            {
                signal += low * std::exp(-t * 5.5f) * 0.38f;
            }
        }
        else
        {
            const ExplosionStyle style = static_cast<ExplosionStyle>(profile);
            const float crack = high * std::exp(-t * (style == ExplosionStyle::Electrical ? 92.0f : 58.0f));
            const float boomFrequency = style == ExplosionStyle::BlackPowder ? 54.0f :
                (style == ExplosionStyle::GroundImpact || style == ExplosionStyle::RockImpact ? 68.0f : 76.0f);
            const float boomDecay = style == ExplosionStyle::Incendiary ? 2.4f :
                (style == ExplosionStyle::BlackPowder ? 2.0f : 3.3f);
            const float boomT = std::max(0.0f, t - 0.016f);
            const float boom = std::sin(boomT * boomFrequency * (1.0f - std::min(boomT, 0.8f) * 0.18f) * 2.0f * kPi) * std::exp(-boomT * boomDecay) * Clamp01(boomT / 0.012f);
            const float tailT = std::max(0.0f, t - 0.11f);
            const float tail = (low * 0.55f + low2 * 3.0f) * std::exp(-tailT * 1.25f) * Clamp01(tailT / 0.18f);
            switch (style)
            {
            case ExplosionStyle::Incendiary:
                signal = crack * 0.28f + boom * 0.52f + low * std::exp(-t * 2.1f) * 0.42f + tail * 0.54f;
                break;
            case ExplosionStyle::Electrical:
            {
                const float discharge = ExplosionDischargePulse(t);
                const float snapTrain = (high * 0.78f + std::sin(t * 1730.0f * 2.0f * kPi) * 0.12f) * discharge;
                signal = crack * 0.60f + snapTrain * 0.48f + boom * 0.42f + tail * 0.58f;
                break;
            }
            case ExplosionStyle::BlackPowder:
                signal = crack * 0.54f + boom * 0.74f + low * std::exp(-t * 2.7f) * 0.44f + tail * 0.72f;
                break;
            case ExplosionStyle::GroundImpact:
                signal = crack * 0.18f + boom * 0.58f + low * std::exp(-t * 4.8f) * 0.46f + tail * 0.24f;
                break;
            case ExplosionStyle::RockImpact:
                signal = crack * 0.26f + boom * 0.62f + debrisBody * std::exp(-t * 6.2f) * 0.28f + tail * 0.32f;
                break;
            default:
                signal = crack * 0.64f + boom * 0.72f + low * std::exp(-t * 3.8f) * 0.38f + tail * 0.48f;
                break;
            }
        }
        signal = std::tanh(signal * 1.38f) * 0.88f;
        const float endFade = Clamp01((duration - t) / 0.045f);
        const float panNoise = surfaceLayer ? 0.035f : 0.012f;
        const int16_t left = static_cast<int16_t>(std::clamp(signal * (1.0f - panNoise) * endFade, -1.0f, 1.0f) * 32767.0f);
        const int16_t right = static_cast<int16_t>(std::clamp(signal * (1.0f + panNoise) * endFade, -1.0f, 1.0f) * 32767.0f);
        samples[static_cast<size_t>(frame) * 2] = left;
        samples[static_cast<size_t>(frame) * 2 + 1] = right;
    }

    const uint32_t dataSize = static_cast<uint32_t>(samples.size() * sizeof(int16_t));
    const uint32_t riffSize = 36u + dataSize;
    const uint32_t byteRate = sampleRate * channels * bitsPerSample / 8u;
    const uint16_t blockAlign = channels * bitsPerSample / 8u;
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    if (!file) return;
    file.write("RIFF", 4);
    file.write(reinterpret_cast<const char*>(&riffSize), sizeof(riffSize));
    file.write("WAVEfmt ", 8);
    const uint32_t fmtSize = 16;
    const uint16_t format = 1;
    file.write(reinterpret_cast<const char*>(&fmtSize), sizeof(fmtSize));
    file.write(reinterpret_cast<const char*>(&format), sizeof(format));
    file.write(reinterpret_cast<const char*>(&channels), sizeof(channels));
    file.write(reinterpret_cast<const char*>(&sampleRate), sizeof(sampleRate));
    file.write(reinterpret_cast<const char*>(&byteRate), sizeof(byteRate));
    file.write(reinterpret_cast<const char*>(&blockAlign), sizeof(blockAlign));
    file.write(reinterpret_cast<const char*>(&bitsPerSample), sizeof(bitsPerSample));
    file.write("data", 4);
    file.write(reinterpret_cast<const char*>(&dataSize), sizeof(dataSize));
    file.write(reinterpret_cast<const char*>(samples.data()), dataSize);
}

void WarmExplosionSfxAudio();

void InitializeExplosionSfxAudio()
{
    NavalAudioObservation::thread.store(GetCurrentThreadId(),std::memory_order_relaxed);
    CreateDirectoryW(L"generated_audio", nullptr);
    const std::array<const wchar_t*, 6> styleNames{{
        L"generated_audio\\explosion_high_explosive_layered.wav",
        L"generated_audio\\explosion_incendiary_layered.wav",
        L"generated_audio\\explosion_electrical_restrike_v2.wav",
        L"generated_audio\\explosion_black_powder_layered.wav",
        L"generated_audio\\explosion_ground_impact_layered.wav",
        L"generated_audio\\explosion_rock_impact_layered.wav"}};
    const std::array<const wchar_t*, 6> surfaceNames{{
        L"generated_audio\\explosion_debris_stone_layered.wav",
        L"generated_audio\\explosion_debris_mud_layered.wav",
        L"generated_audio\\explosion_debris_grass_layered.wav",
        L"generated_audio\\explosion_debris_wood_layered.wav",
        L"generated_audio\\explosion_debris_metal_layered.wav",
        L"generated_audio\\explosion_debris_water_layered.wav"}};
    const std::array<const wchar_t*, 6> impactNames{{
        L"generated_audio\\explosion_land_stone_layered.wav",
        L"generated_audio\\explosion_land_mud_layered.wav",
        L"generated_audio\\explosion_land_grass_layered.wav",
        L"generated_audio\\explosion_land_wood_layered.wav",
        L"generated_audio\\explosion_land_metal_layered.wav",
        L"generated_audio\\explosion_land_water_layered.wav"}};
    for (size_t i = 0; i < styleNames.size(); ++i)
    {
        g_audio.explosionImpactPaths[i] = AudioFullPath(impactNames[i]);
        if (!AudioFileExists(g_audio.explosionImpactPaths[i]))
            WriteExplosionSfxWav(g_audio.explosionImpactPaths[i], static_cast<int>(i), true, true);
        g_audio.explosionStylePaths[i] = AudioFullPath(styleNames[i]);
        if (!AudioFileExists(g_audio.explosionStylePaths[i]))
            WriteExplosionSfxWav(g_audio.explosionStylePaths[i], static_cast<int>(i), false);
        g_audio.explosionSurfacePaths[i] = AudioFullPath(surfaceNames[i]);
        if (!AudioFileExists(g_audio.explosionSurfacePaths[i]))
            WriteExplosionSfxWav(g_audio.explosionSurfacePaths[i], static_cast<int>(i), true);
    }
    if(ExplosionPcmAudio::enabled||NavalAudioObservation::reliableDevice)WarmExplosionSfxAudio();
}

void CloseExplosionSfxChannel(int channelIndex)
{
    if (channelIndex < 0 || channelIndex >= static_cast<int>(g_audio.explosionSfxChannels.size())) return;
    ExplosionSfxChannel& channel = g_audio.explosionSfxChannels[static_cast<size_t>(channelIndex)];
    if(channel.pcmVoice){ExplosionPcmAudio::Stop(channelIndex);channel={};return;}
    if (channel.open)
    {
        const std::wstring alias = L"pirate_explosion_sfx_" + std::to_wstring(channelIndex);
        AudioSendMciCommand(L"stop " + alias);
        AudioSendMciCommand(L"close " + alias);
    }
    channel = {};
}

void PlayExplosionSfxLayerNow(const std::wstring& path, float duration, float volume, bool detailLayer = false, bool volumeCapableDevice = false)
{
    if (path.empty() || volume <= 0.001f) return;
    NavalAudioObservation::LayerScope layerScope;
    const bool useVolumeDevice=volumeCapableDevice||NavalAudioObservation::reliableDevice;
    int channelIndex = -1;
    float shortestRemaining = 1000.0f;
    for (int i = 0; i < static_cast<int>(g_audio.explosionSfxChannels.size()); ++i)
    {
        const ExplosionSfxChannel& candidate = g_audio.explosionSfxChannels[static_cast<size_t>(i)];
        if (!candidate.playing) { channelIndex = i; break; }
        if (!detailLayer && candidate.remaining < shortestRemaining)
        {
            shortestRemaining = candidate.remaining;
            channelIndex = i;
        }
    }
    // A landing tick never steals a channel from an explosion's attack/body.
    if (channelIndex < 0) return;
    ExplosionSfxChannel& channel = g_audio.explosionSfxChannels[static_cast<size_t>(channelIndex)];
    if(ExplosionPcmAudio::Has(path)&&ExplosionPcmAudio::Play(channelIndex,path,duration,volume))return;
    const bool reuse = channel.open && !channel.pcmVoice && channel.path == path && channel.volumeDevice==useVolumeDevice;
    // A cached WAV is already open. Only a new path needs a filesystem lookup,
    // and a missing replacement must not interrupt the current voice.
    if (!reuse && !AudioFileExists(path)) return;
    const std::wstring alias = L"pirate_explosion_sfx_" + std::to_wstring(channelIndex);
    const int mciVolume = static_cast<int>(Clamp01(volume) * 1000.0f + 0.5f);
    const auto play = [&]()
    {
        return AudioSendMciCommand(L"setaudio " + alias + L" volume to " + std::to_wstring(mciVolume)) &&
            AudioSendMciCommand(L"play " + alias + L" from 0");
    };
    if (reuse && (!channel.playing || AudioSendMciCommand(L"stop " + alias)) && play())
    {
        channel.playing = true;
        channel.remaining = duration + 0.10f;
        NavalAudioObservation::VoiceStarted(alias);
        return;
    }
    // A different WAV or a failed cached command reopens this alias once.
    CloseExplosionSfxChannel(channelIndex);
    // The digital device supports per-voice volume and long authored thunder paths.
    if (!AudioSendMciCommand(L"open \"" + path + L"\" type " + std::wstring(useVolumeDevice?L"mpegvideo":L"waveaudio") + L" alias " + alias)) return;
    channel.open = true;
    channel.volumeDevice = useVolumeDevice;
    channel.path = path;
    if (!play())
    {
        CloseExplosionSfxChannel(channelIndex);
        return;
    }
    channel.playing = true;
    channel.remaining = duration + 0.10f;
    NavalAudioObservation::VoiceStarted(alias);
}

// Preload stopped, silent own voices before the scene begins. No playback,
// global volume change or other application's device/alias is touched.
void WarmExplosionSfxAudio()
{
    if(ExplosionPcmAudio::enabled&&ExplosionPcmAudio::Initialize())return;
    if(!NavalAudioObservation::reliableDevice)return;
    NavalAudioObservation::warmReady=0;
    const auto& path=g_audio.explosionStylePaths[static_cast<size_t>(ExplosionStyle::BlackPowder)];
    if(path.empty()||!AudioFileExists(path))return;
    for(int i=0;i<static_cast<int>(g_audio.explosionSfxChannels.size());++i){
        auto& channel=g_audio.explosionSfxChannels[static_cast<size_t>(i)];
        if(channel.playing)continue;
        if(channel.open&&channel.volumeDevice&&channel.path==path){++NavalAudioObservation::warmReady;continue;}
        CloseExplosionSfxChannel(i);const auto alias=L"pirate_explosion_sfx_"+std::to_wstring(i);
        if(!AudioSendMciCommand(L"open \""+path+L"\" type mpegvideo alias "+alias))continue;
        channel.open=true;channel.volumeDevice=true;channel.path=path;
        if(!AudioSendMciCommand(L"setaudio "+alias+L" volume to 0")){CloseExplosionSfxChannel(i);continue;}
        ++NavalAudioObservation::warmReady;
    }
}

inline XMFLOAT3 ExplosionListenerPosition()
{
    return PirateColossusTest::OwnsPlayer()?ResolveGameplayRenderEyePosition():g_game.camera.position;
}

inline bool ExplosionSfxEnabled()
{
    return g_audio.initialized && g_audio.appActive && g_game.masterVolume > 0.01f;
}

inline float ExplosionSfxVolume(ExplosionStyle style, const XMFLOAT3& position, float intensity)
{
    const auto listener=ExplosionListenerPosition();
    const float dx = position.x - listener.x;
    const float dy = position.y - listener.y;
    const float dz = position.z - listener.z;
    const float distance = std::sqrt(dx * dx + dy * dy + dz * dz);
    const float attenuation = 1.0f / (1.0f + distance * 0.045f);
    const float styleVolume = style == ExplosionStyle::Electrical ? (1.0f / 3.0f) : 1.0f;
    return Clamp01(g_game.masterVolume * intensity * attenuation * styleVolume);
}

inline constexpr float kExplosionWaterBodyVolume = 0.56f;
inline constexpr float kExplosionWaterSurfaceVolume = 0.40f;

inline void PlayExplosionSfxBodyNow(ExplosionStyle style, ExplosionSurfaceKind surface, float volume)
{
    const size_t index = std::min(static_cast<size_t>(style), g_audio.explosionStylePaths.size() - 1u);
    PlayExplosionSfxLayerNow(g_audio.explosionStylePaths[index], ExplosionStyleSfxDuration(style),
        volume * (surface == ExplosionSurfaceKind::Water ? kExplosionWaterBodyVolume : 0.72f));
}

inline void PlayExplosionSfxSurfaceNow(ExplosionSurfaceKind surface, float volume)
{
    const size_t index = std::min(static_cast<size_t>(surface), g_audio.explosionSurfacePaths.size() - 1u);
    PlayExplosionSfxLayerNow(g_audio.explosionSurfacePaths[index], 0.92f,
        volume * (surface == ExplosionSurfaceKind::Water ? kExplosionWaterSurfaceVolume : 0.24f), true);
}

// One projectile step owns the queue. Keep sparse contacts intact and combine
// crowded runs by sound style before they reach the synchronous MCI mixer.
class CannonWaterSfxBatch
{
public:
    explicit CannonWaterSfxBatch(bool enabled)
    {
        if (enabled && !active) active = this;
    }

    CannonWaterSfxBatch(const CannonWaterSfxBatch&) = delete;
    CannonWaterSfxBatch& operator=(const CannonWaterSfxBatch&) = delete;
    ~CannonWaterSfxBatch() { Finish(); }

    void Finish()
    {
        if (active != this) return;
        active = nullptr;
        Flush();
    }

    static bool Queue(ExplosionStyle style, const XMFLOAT3& position, float intensity)
    {
        if (!active) return false;
        if (!ExplosionSfxEnabled()) return true;
        const float volume = ExplosionSfxVolume(style, position, intensity);
        if (volume * kExplosionWaterBodyVolume > 0.001f) active->Add({style, volume});
        return true;
    }

    static void FlushBeforeOtherSound()
    {
        if (active) active->Flush();
    }

private:
    struct Impact
    {
        ExplosionStyle style{};
        float volume = 0;
    };
    static constexpr size_t kStyleCount = std::tuple_size_v<decltype(g_audio.explosionStylePaths)>;
    static inline CannonWaterSfxBatch* active = nullptr;
    std::array<Impact, 2> first{};
    std::array<Impact, kStyleCount> loudestByStyle{};
    size_t count = 0;
    size_t styleCount = 0;

    void Add(Impact impact)
    {
        if (count < first.size()) first[count] = impact;
        ++count;
        for (size_t i = 0; i < styleCount; ++i)
        {
            auto& loudest = loudestByStyle[i];
            if (loudest.style != impact.style) continue;
            loudest.volume = std::max(loudest.volume, impact.volume);
            return;
        }
        if (styleCount < loudestByStyle.size()) loudestByStyle[styleCount++] = impact;
    }

    void Flush()
    {
        if (count == 0) return;
        NavalSalvoProbe::Scope observe(NavalSalvoProbe::Stage::Audio);
        constexpr auto surface = ExplosionSurfaceKind::Water;
        if (count <= first.size())
        {
            for (size_t i = 0; i < count; ++i)
            {
                PlayExplosionSfxBodyNow(first[i].style, surface, first[i].volume);
                PlayExplosionSfxSurfaceNow(surface, first[i].volume);
            }
        }
        else
        {
            float strongestSurface = 0;
            for (size_t i = 0; i < styleCount; ++i)
            {
                const auto& impact = loudestByStyle[i];
                PlayExplosionSfxBodyNow(impact.style, surface, impact.volume);
                strongestSurface = std::max(strongestSurface, impact.volume);
            }
            PlayExplosionSfxSurfaceNow(surface, strongestSurface);
        }
        count = 0;
        styleCount = 0;
    }
};

void PlayExplosionSfxLayer(const std::wstring& path, float duration, float volume, bool detailLayer = false)
{
    if (path.empty() || volume <= 0.001f) return;
    CannonWaterSfxBatch::FlushBeforeOtherSound();
    PlayExplosionSfxLayerNow(path, duration, volume, detailLayer);
}

void PlayExplosionSfx(
    ExplosionStyle style,
    ExplosionSurfaceKind surface,
    const XMFLOAT3& position,
    float intensity)
{
    if (!ExplosionSfxEnabled()) return;
    CannonWaterSfxBatch::FlushBeforeOtherSound();
    const float volume = ExplosionSfxVolume(style, position, intensity);
    PlayExplosionSfxBodyNow(style, surface, volume);
    PlayExplosionSfxSurfaceNow(surface, volume);
}

void PlayExplosionDebrisImpact(ExplosionSurfaceKind surface, const XMFLOAT3& position, float strength)
{
    if (!g_audio.initialized || !g_audio.appActive || g_game.masterVolume <= 0.01f || g_audio.explosionImpactCooldown > 0.0f) return;
    const size_t index = std::min(static_cast<size_t>(surface), g_audio.explosionImpactPaths.size() - 1u);
    const float distance = Length3D(Sub3D(position, ExplosionListenerPosition()));
    const float falloff = Clamp01(1.0f - distance / 30.0f);
    const float volume = g_game.masterVolume * strength * falloff * falloff * 0.28f;
    if (volume <= 0.005f) return;
    PlayExplosionSfxLayer(g_audio.explosionImpactPaths[index], 0.42f, volume, true);
    g_audio.explosionImpactCooldown = 0.08f;
}

void UpdateExplosionSfx(float dt)
{
    g_audio.explosionImpactCooldown = std::max(0.0f, g_audio.explosionImpactCooldown - dt);
    for (int i = 0; i < static_cast<int>(g_audio.explosionSfxChannels.size()); ++i)
    {
        ExplosionSfxChannel& channel = g_audio.explosionSfxChannels[static_cast<size_t>(i)];
        if (!channel.playing) continue;
        channel.remaining -= std::max(dt, 0.0f);
        if (channel.remaining <= 0.0f)
        {
            if(channel.pcmVoice){ExplosionPcmAudio::Stop(i);channel.playing=false;channel.remaining=0;continue;}
            const std::wstring alias = L"pirate_explosion_sfx_" + std::to_wstring(i);
            if (!AudioSendMciCommand(L"stop " + alias)) CloseExplosionSfxChannel(i);
            else
            {
                channel.playing = false;
                channel.remaining = 0.0f;
            }
        }
    }
}

void WriteWeatherAmbienceWav(const std::wstring& path, bool windProfile)
{
    constexpr uint32_t sampleRate = 22050;
    constexpr uint16_t channels = 2;
    constexpr uint16_t bitsPerSample = 16;
    constexpr float duration = 12.0f;
    const uint32_t frameCount = static_cast<uint32_t>(duration * sampleRate);
    std::vector<int16_t> samples(static_cast<size_t>(frameCount) * channels);
    uint32_t noiseState = windProfile ? 0x71C35A9Du : 0xD4E12B67u;
    float low = 0.0f;
    float low2 = 0.0f;
    float rainBody = 0.0f;
    for (uint32_t frame = 0; frame < frameCount; ++frame)
    {
        noiseState ^= noiseState << 13;
        noiseState ^= noiseState >> 17;
        noiseState ^= noiseState << 5;
        const float noise = static_cast<float>(static_cast<int32_t>(noiseState)) / 2147483648.0f;
        const float t = static_cast<float>(frame) / static_cast<float>(sampleRate);
        float signal = 0.0f;
        if (windProfile)
        {
            low += (noise - low) * 0.0085f;
            low2 += (low - low2) * 0.0038f;
            const float gust = 0.56f + 0.20f * std::sin(t * 0.73f) + 0.14f * std::sin(t * 1.37f + 1.2f);
            signal = (low * 0.72f + low2 * 1.45f) * std::max(0.18f, gust) * 2.1f;
        }
        else
        {
            rainBody += (noise - rainBody) * 0.12f;
            low += (noise - low) * 0.020f;
            const float hiss = noise - rainBody * 0.35f;
            const float surface = rainBody * 0.72f + low * 0.38f;
            const float pulse = 0.88f + 0.07f * std::sin(t * 1.13f) + 0.05f * std::sin(t * 2.31f + 0.7f);
            signal = (hiss * 0.30f + surface * 0.78f) * pulse;
        }
        signal = std::tanh(signal * (windProfile ? 1.45f : 1.20f)) * (windProfile ? 0.58f : 0.52f);
        const int16_t pcm = static_cast<int16_t>(std::clamp(signal, -1.0f, 1.0f) * 32767.0f);
        samples[static_cast<size_t>(frame) * 2] = pcm;
        samples[static_cast<size_t>(frame) * 2 + 1] = pcm;
    }

    // Blend the tail toward the opening segment so MCI repeat does not expose
    // a hard discontinuity at the loop boundary.
    constexpr uint32_t crossfadeFrames = sampleRate / 2;
    for (uint32_t i = 0; i < crossfadeFrames; ++i)
    {
        const float blend = static_cast<float>(i) / static_cast<float>(crossfadeFrames - 1);
        const size_t tail = static_cast<size_t>(frameCount - crossfadeFrames + i) * 2;
        const size_t head = static_cast<size_t>(i) * 2;
        const int16_t value = static_cast<int16_t>(
            static_cast<float>(samples[tail]) * (1.0f - blend) +
            static_cast<float>(samples[head]) * blend);
        samples[tail] = value;
        samples[tail + 1] = value;
    }

    const uint32_t dataSize = static_cast<uint32_t>(samples.size() * sizeof(int16_t));
    const uint32_t riffSize = 36u + dataSize;
    const uint32_t byteRate = sampleRate * channels * bitsPerSample / 8u;
    const uint16_t blockAlign = channels * bitsPerSample / 8u;
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    if (!file)
    {
        return;
    }
    file.write("RIFF", 4);
    file.write(reinterpret_cast<const char*>(&riffSize), sizeof(riffSize));
    file.write("WAVEfmt ", 8);
    const uint32_t fmtSize = 16;
    const uint16_t format = 1;
    file.write(reinterpret_cast<const char*>(&fmtSize), sizeof(fmtSize));
    file.write(reinterpret_cast<const char*>(&format), sizeof(format));
    file.write(reinterpret_cast<const char*>(&channels), sizeof(channels));
    file.write(reinterpret_cast<const char*>(&sampleRate), sizeof(sampleRate));
    file.write(reinterpret_cast<const char*>(&byteRate), sizeof(byteRate));
    file.write(reinterpret_cast<const char*>(&blockAlign), sizeof(blockAlign));
    file.write(reinterpret_cast<const char*>(&bitsPerSample), sizeof(bitsPerSample));
    file.write("data", 4);
    file.write(reinterpret_cast<const char*>(&dataSize), sizeof(dataSize));
    file.write(reinterpret_cast<const char*>(samples.data()), dataSize);
}

void InitializeWeatherAmbienceAudio()
{
    CreateDirectoryW(L"generated_audio", nullptr);
    g_audio.rainAmbiencePath = AudioFullPath(L"generated_audio\\weather_rain_loop.wav");
    g_audio.windAmbiencePath = AudioFullPath(L"generated_audio\\weather_wind_loop.wav");
    if (!AudioFileExists(g_audio.rainAmbiencePath))
    {
        WriteWeatherAmbienceWav(g_audio.rainAmbiencePath, false);
    }
    if (!AudioFileExists(g_audio.windAmbiencePath))
    {
        WriteWeatherAmbienceWav(g_audio.windAmbiencePath, true);
    }
}

void SetMciAliasAudioVolume(const wchar_t* alias, float volume, int& volumeSent)
{
    const int mciVolume = static_cast<int>(Clamp01(volume) * 1000.0f + 0.5f);
    if (mciVolume == volumeSent || (volumeSent >= 0 && mciVolume > 0 && std::abs(mciVolume - volumeSent) < 8))
    {
        return;
    }

    volumeSent = mciVolume;
    wchar_t command[96]{};
    std::swprintf(command, std::size(command), L"setaudio %ls volume to %d", alias, mciVolume);
    AudioSendMciCommand(command);
}

using WeatherAudioClock=std::chrono::steady_clock;
WeatherAudioClock::time_point rainAudioRetry{}, windAudioRetry{};

bool TryOpenWeatherAmbience(const wchar_t* alias,const std::wstring& path,bool& open,
    int& volumeSent,WeatherAudioClock::time_point& retry)
{
    const auto now=WeatherAudioClock::now();
    if(now<retry)return false;
    retry=now+std::chrono::seconds(2);
    if(path.empty() || !AudioFileExists(path))return false;
    const std::wstring name(alias);
    const std::wstring local=(std::filesystem::path(L"generated_audio")/std::filesystem::path(path).filename()).wstring();
    const std::wstring& source=AudioFullPath(local)==path ? local : path;
    const std::wstring prefix=L"open \""+source+L"\" type ";
    AudioSendMciCommand(L"close "+name);
    for(const wchar_t* device:{L"mpegvideo",L"waveaudio"})
    {
        if(!AudioSendMciCommand(prefix+device+L" alias "+name))continue;
        if(AudioSendMciCommand(L"setaudio "+name+L" volume to 0") &&
            AudioSendMciCommand(L"play "+name+L" repeat"))
        {
            open=true;
            retry={};
            volumeSent=0;
            return true;
        }
        AudioSendMciCommand(L"close "+name);
    }
    return false;
}

void CloseWeatherAmbience(const wchar_t* alias, bool& open, float& volume, int& volumeSent)
{
    if (open)
    {
        AudioSendMciCommand(L"stop " + std::wstring(alias));
        AudioSendMciCommand(L"close " + std::wstring(alias));
    }
    open = false;
    volume = 0.0f;
    volumeSent = -1;
}

void CloseAllWeatherAmbience()
{
    rainAudioRetry={}; windAudioRetry={};
    CloseWeatherAmbience(L"pirate_rain_loop", g_audio.rainOpen, g_audio.rainVolume, g_audio.rainVolumeSent);
    CloseWeatherAmbience(L"pirate_wind_loop", g_audio.windOpen, g_audio.windVolume, g_audio.windVolumeSent);
}

void UpdateWeatherAmbience(float dt)
{
    float rainTarget = 0.0f;
    float windTarget = 0.0f;
    if (g_audio.appActive && !g_audio.loadingActive && g_game.flow == GameFlow::Playing)
    {
        const WeatherState weather = WeatherStateAtTime(GameClockSeconds());
        const float exposed = Clamp01(g_game.rainExposure);
        const float rainEnergy = SmoothStep01((PirateViewRain::Amount(LocalWeatherRain(weather)) - 0.035f) / 0.78f);
        const float windEnergy = SmoothStep01((std::max(LocalWeatherWind(weather), g_game.windStrength) - 0.12f) / 0.82f);
        // Cover removes direct impacts while keeping a quiet exterior wash.
        rainTarget = rainEnergy * (0.10f + exposed * 0.62f) * (0.72f + LocalWeatherStorm(weather) * 0.28f) * 0.52f;
        windTarget = windEnergy * (0.12f + LocalWeatherStorm(weather) * 0.42f + g_game.windGust * 0.24f) * 0.38f;
        if (g_game.inventoryOpen || g_game.pauseMenuOpen || g_game.shopOpen || g_game.saveMenuOpen)
        {
            rainTarget *= 0.68f;
            windTarget *= 0.68f;
        }
    }

    if (rainTarget > 0.001f && !g_audio.rainOpen)
    {
        TryOpenWeatherAmbience(L"pirate_rain_loop", g_audio.rainAmbiencePath, g_audio.rainOpen, g_audio.rainVolumeSent, rainAudioRetry);
    }
    if (windTarget > 0.001f && !g_audio.windOpen)
    {
        TryOpenWeatherAmbience(L"pirate_wind_loop", g_audio.windAmbiencePath, g_audio.windOpen, g_audio.windVolumeSent, windAudioRetry);
    }

    const float follow = 1.0f - std::exp(-std::max(dt, 0.0f) * 1.8f);
    g_audio.rainVolume += (rainTarget - g_audio.rainVolume) * follow;
    g_audio.windVolume += (windTarget - g_audio.windVolume) * follow;
    if (g_audio.rainOpen)
    {
        SetMciAliasAudioVolume(L"pirate_rain_loop", g_audio.rainVolume * g_game.masterVolume * g_game.ambientVolume * PiratePrologue::story.weatherGain, g_audio.rainVolumeSent);
    }
    if (g_audio.windOpen)
    {
        SetMciAliasAudioVolume(L"pirate_wind_loop", g_audio.windVolume * g_game.masterVolume * g_game.ambientVolume * PiratePrologue::story.weatherGain, g_audio.windVolumeSent);
    }
}

size_t MusicTrackIndex(MusicTrack track)
{
    return static_cast<size_t>(track);
}

const std::wstring& MusicTrackPath(MusicTrack track)
{
    static const std::wstring kEmptyPath;
    const size_t index = MusicTrackIndex(track);
    return index < g_audio.musicPaths.size() ? g_audio.musicPaths[index] : kEmptyPath;
}

bool MusicTrackAvailable(MusicTrack track)
{
    return track != MusicTrack::None && !MusicTrackPath(track).empty();
}

MusicTrack FirstAvailableMusicTrack(MusicTrack first, MusicTrack second, MusicTrack third = MusicTrack::None)
{
    if (MusicTrackAvailable(first))
    {
        return first;
    }
    if (MusicTrackAvailable(second))
    {
        return second;
    }
    return MusicTrackAvailable(third) ? third : MusicTrack::None;
}

const wchar_t* MusicChannelAlias(int channelIndex)
{
    return channelIndex == 0 ? L"pirate_bgm_a" : L"pirate_bgm_b";
}

struct DecodedMusicData
{
    WAVEFORMATEXTENSIBLE waveFormat{};
    std::vector<uint8_t> pcmData;
    uint32_t sampleRate = 0;
    long long durationMs = 0;
};

namespace GameplayMusicDecode
{
    MusicTrack track = MusicTrack::None;
    std::future<DecodedMusicData> pending;
}

void InitializeMusicPlaybackBackend()
{
    const HRESULT comResult = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    g_audio.musicComOwned = SUCCEEDED(comResult);
    if (FAILED(comResult) && comResult != RPC_E_CHANGED_MODE)
    {
        return;
    }

    if (FAILED(MFStartup(MF_VERSION, MFSTARTUP_FULL)))
    {
        return;
    }
    g_audio.musicMfStarted = true;

    if (FAILED(XAudio2Create(&g_audio.musicEngine, 0, XAUDIO2_DEFAULT_PROCESSOR)) || !g_audio.musicEngine)
    {
        return;
    }
    if (FAILED(g_audio.musicEngine->CreateMasteringVoice(
            &g_audio.musicMasteringVoice,
            XAUDIO2_DEFAULT_CHANNELS,
            XAUDIO2_DEFAULT_SAMPLERATE,
            0,
            nullptr,
            nullptr,
            AudioCategory_GameMedia)) ||
        !g_audio.musicMasteringVoice)
    {
        g_audio.musicEngine->Release();
        g_audio.musicEngine = nullptr;
        return;
    }
    g_audio.musicXAudioReady = true;
}

void ShutdownMusicPlaybackBackend()
{
    // Join the source-reader job before Media Foundation or the audio state is released.
    GameplayMusicDecode::pending = {};
    GameplayMusicDecode::track = MusicTrack::None;
    if (g_audio.musicMasteringVoice)
    {
        g_audio.musicMasteringVoice->DestroyVoice();
        g_audio.musicMasteringVoice = nullptr;
    }
    if (g_audio.musicEngine)
    {
        g_audio.musicEngine->Release();
        g_audio.musicEngine = nullptr;
    }
    g_audio.musicXAudioReady = false;
    if (g_audio.musicMfStarted)
    {
        MFShutdown();
        g_audio.musicMfStarted = false;
    }
    if (g_audio.musicComOwned)
    {
        CoUninitialize();
        g_audio.musicComOwned = false;
    }
}

bool DecodeMusicToPcm(const std::wstring& path, DecodedMusicData& decoded)
{
    decoded = {};
    if (!g_audio.musicMfStarted || path.empty())
    {
        return false;
    }

    ComPtr<IMFSourceReader> reader;
    if (FAILED(MFCreateSourceReaderFromURL(path.c_str(), nullptr, &reader)))
    {
        return false;
    }

    constexpr DWORD audioStreamIndex = static_cast<DWORD>(MF_SOURCE_READER_FIRST_AUDIO_STREAM);
    ComPtr<IMFMediaType> requestedType;
    if (FAILED(MFCreateMediaType(&requestedType)) ||
        FAILED(requestedType->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio)) ||
        FAILED(requestedType->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM)) ||
        FAILED(reader->SetCurrentMediaType(audioStreamIndex, nullptr, requestedType.Get())))
    {
        return false;
}

    ComPtr<IMFMediaType> outputType;
    if (FAILED(reader->GetCurrentMediaType(audioStreamIndex, &outputType)))
    {
        return false;
    }
    WAVEFORMATEX* allocatedFormat = nullptr;
    UINT32 formatSize = 0;
    if (FAILED(MFCreateWaveFormatExFromMFMediaType(
            outputType.Get(),
            &allocatedFormat,
            &formatSize,
            MFWaveFormatExConvertFlag_Normal)) ||
        !allocatedFormat ||
        formatSize < sizeof(WAVEFORMATEX) ||
        formatSize > sizeof(decoded.waveFormat) ||
        allocatedFormat->nSamplesPerSec == 0 ||
        allocatedFormat->nBlockAlign == 0)
    {
        if (allocatedFormat)
        {
            CoTaskMemFree(allocatedFormat);
        }
        return false;
    }
    std::memcpy(&decoded.waveFormat, allocatedFormat, formatSize);
    decoded.sampleRate = allocatedFormat->nSamplesPerSec;
    const uint16_t blockAlign = allocatedFormat->nBlockAlign;
    CoTaskMemFree(allocatedFormat);

    for (;;)
    {
        DWORD streamFlags = 0;
        ComPtr<IMFSample> sample;
        const HRESULT readResult = reader->ReadSample(
            audioStreamIndex,
            0,
            nullptr,
            &streamFlags,
            nullptr,
            &sample);
        if (FAILED(readResult) || (streamFlags & MF_SOURCE_READERF_ERROR) != 0)
        {
            decoded = {};
            return false;
        }
        if (sample)
        {
            ComPtr<IMFMediaBuffer> buffer;
            if (FAILED(sample->ConvertToContiguousBuffer(&buffer)))
            {
                decoded = {};
                return false;
            }
            BYTE* bytes = nullptr;
            DWORD currentLength = 0;
            if (FAILED(buffer->Lock(&bytes, nullptr, &currentLength)))
            {
                decoded = {};
                return false;
            }
            const bool sizeValid =
                currentLength <= XAUDIO2_MAX_BUFFER_BYTES &&
                decoded.pcmData.size() <= static_cast<size_t>(XAUDIO2_MAX_BUFFER_BYTES) - currentLength;
            if (sizeValid && currentLength > 0)
            {
                decoded.pcmData.insert(decoded.pcmData.end(), bytes, bytes + currentLength);
            }
            buffer->Unlock();
            if (!sizeValid)
            {
                decoded = {};
                return false;
            }
        }
        if ((streamFlags & MF_SOURCE_READERF_ENDOFSTREAM) != 0)
        {
            break;
        }
    }

    if (decoded.pcmData.empty())
    {
        decoded = {};
        return false;
    }
    const uint64_t sampleFrames = decoded.pcmData.size() / blockAlign;
    decoded.durationMs = static_cast<long long>(
        sampleFrames * 1000ull / std::max<uint32_t>(decoded.sampleRate, 1u));
    return decoded.durationMs > 0;
}

// Keep the current song playing while the next gameplay MP3 is decoded. XAudio
// voices, mixing and the existing crossfade stay on the game thread.
bool GameplayMusicTransitionReady(MusicTrack track)
{
    using namespace GameplayMusicDecode;
    if (track == MusicTrack::None || g_game.flow != GameFlow::Playing ||
        !g_audio.musicXAudioReady || !MusicTrackAvailable(track))
        return true;
    if (pending.valid())
    {
        if (pending.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
            return false;
        if (GameplayMusicDecode::track == track)
            return true;
        pending = {}; // The requested music changed before this decode finished.
    }
    try
    {
        pending = std::async(std::launch::async, [path=MusicTrackPath(track)] {
            DecodedMusicData result;
            if (SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)))
            {
                try { DecodeMusicToPcm(path, result); }
                catch (const std::exception&) { result = {}; }
                CoUninitialize();
            }
            return result;
        });
        GameplayMusicDecode::track = track;
        return false;
    }
    catch (const std::system_error&)
    {
        return true; // Keep the original loader when a worker cannot be started.
    }
}

#include "pirate_explosion_pcm.h"

void SetMusicChannelVolume(int channelIndex, float volume)
{
    if (channelIndex < 0 || channelIndex >= static_cast<int>(g_audio.musicChannels.size()))
    {
        return;
    }

    MusicChannel& channel = g_audio.musicChannels[static_cast<size_t>(channelIndex)];
    if (!channel.open)
    {
        return;
    }

    const float outputVolume = Clamp01(volume * g_game.masterVolume * g_game.musicVolume * PiratePrologue::story.musicGain);
    if (channel.usesXAudio && channel.sourceVoice)
    {
        channel.sourceVoice->SetVolume(outputVolume, XAUDIO2_COMMIT_NOW);
        return;
    }
    SetMciAliasAudioVolume(MusicChannelAlias(channelIndex), outputVolume, channel.volumeSent);
}

void CloseMusicChannel(int channelIndex)
{
    if (channelIndex < 0 || channelIndex >= static_cast<int>(g_audio.musicChannels.size()))
    {
        return;
    }

    MusicChannel& channel = g_audio.musicChannels[static_cast<size_t>(channelIndex)];
    if (channel.sourceVoice)
    {
        channel.sourceVoice->Stop(0, XAUDIO2_COMMIT_NOW);
        channel.sourceVoice->FlushSourceBuffers();
        channel.sourceVoice->DestroyVoice();
        channel.sourceVoice = nullptr;
    }
    if (channel.open && !channel.usesXAudio)
    {
        const wchar_t* alias = MusicChannelAlias(channelIndex);
        wchar_t command[64]{};
        std::swprintf(command, std::size(command), L"stop %ls", alias);
        AudioSendMciCommand(command);
        std::swprintf(command, std::size(command), L"close %ls", alias);
        AudioSendMciCommand(command);
    }
    channel = MusicChannel{};
}

void CloseAllMusicChannels()
{
    for (int i = 0; i < static_cast<int>(g_audio.musicChannels.size()); ++i)
    {
        CloseMusicChannel(i);
    }
    g_audio.currentMusicTrack = MusicTrack::None;
}

long long ReadMp3DurationMs(const std::wstring& path)
{
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file)
    {
        return 0;
    }
    const std::streamoff fileSize = file.tellg();
    if (fileSize <= 4 || fileSize > 256 * 1024 * 1024)
    {
        return 0;
    }
    file.seekg(0, std::ios::beg);
    std::vector<uint8_t> bytes(static_cast<size_t>(fileSize));
    if (!file.read(reinterpret_cast<char*>(bytes.data()), fileSize))
    {
        return 0;
    }

    size_t offset = 0;
    if (bytes.size() >= 10 && bytes[0] == 'I' && bytes[1] == 'D' && bytes[2] == '3')
    {
        const size_t tagSize =
            (static_cast<size_t>(bytes[6] & 0x7f) << 21) |
            (static_cast<size_t>(bytes[7] & 0x7f) << 14) |
            (static_cast<size_t>(bytes[8] & 0x7f) << 7) |
            static_cast<size_t>(bytes[9] & 0x7f);
        offset = std::min(bytes.size(), 10 + tagSize + ((bytes[5] & 0x10) != 0 ? 10 : 0));
    }

    constexpr std::array<int, 16> mpeg1Layer3Kbps{{0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 0}};
    constexpr std::array<int, 16> mpeg2Layer3Kbps{{0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0}};
    constexpr std::array<int, 3> mpeg1SampleRates{{44100, 48000, 32000}};
    double durationSeconds = 0.0;
    size_t frameCount = 0;
    while (offset + 4 <= bytes.size())
    {
        const uint32_t header =
            (static_cast<uint32_t>(bytes[offset]) << 24) |
            (static_cast<uint32_t>(bytes[offset + 1]) << 16) |
            (static_cast<uint32_t>(bytes[offset + 2]) << 8) |
            static_cast<uint32_t>(bytes[offset + 3]);
        if ((header & 0xffe00000u) != 0xffe00000u)
        {
            ++offset;
            continue;
        }
        const int versionBits = static_cast<int>((header >> 19) & 0x3u);
        const int layerBits = static_cast<int>((header >> 17) & 0x3u);
        const int bitrateIndex = static_cast<int>((header >> 12) & 0xfu);
        const int sampleRateIndex = static_cast<int>((header >> 10) & 0x3u);
        const int padding = static_cast<int>((header >> 9) & 0x1u);
        if (versionBits == 1 || layerBits != 1 || bitrateIndex == 0 || bitrateIndex == 15 || sampleRateIndex == 3)
        {
            ++offset;
            continue;
        }
        const bool mpeg1 = versionBits == 3;
        const int divisor = mpeg1 ? 1 : (versionBits == 2 ? 2 : 4);
        const int sampleRate = mpeg1SampleRates[static_cast<size_t>(sampleRateIndex)] / divisor;
        const int bitrateKbps = (mpeg1 ? mpeg1Layer3Kbps : mpeg2Layer3Kbps)[static_cast<size_t>(bitrateIndex)];
        const int frameBytes = (mpeg1 ? 144000 : 72000) * bitrateKbps / sampleRate + padding;
        if (frameBytes <= 4 || offset + static_cast<size_t>(frameBytes) > bytes.size())
        {
            ++offset;
            continue;
        }
        durationSeconds += static_cast<double>(mpeg1 ? 1152 : 576) / static_cast<double>(sampleRate);
        ++frameCount;
        offset += static_cast<size_t>(frameBytes);
    }
    if (frameCount < 4 || durationSeconds <= 0.0)
    {
        return 0;
    }
    return static_cast<long long>(std::llround(durationSeconds * 1000.0));
}

bool TryOpenMusicChannel(int channelIndex, MusicTrack track, bool repeat)
{
    if (channelIndex < 0 || channelIndex >= static_cast<int>(g_audio.musicChannels.size()) || !MusicTrackAvailable(track))
    {
        return false;
    }

    CloseMusicChannel(channelIndex);
    const std::wstring& path = MusicTrackPath(track);
    MusicChannel& channel = g_audio.musicChannels[static_cast<size_t>(channelIndex)];

    if (g_audio.musicXAudioReady)
    {
        DecodedMusicData decoded;
        bool decodedOk;
        auto& pending = GameplayMusicDecode::pending;
        if (GameplayMusicDecode::track == track && pending.valid() &&
            pending.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
        {
            decoded = pending.get();
            GameplayMusicDecode::track = MusicTrack::None;
            decodedOk = !decoded.pcmData.empty() && decoded.durationMs > 0;
        }
        else
        {
            decodedOk = DecodeMusicToPcm(path, decoded);
        }
        if (decodedOk)
        {
            channel.usesXAudio = true;
            channel.repeat = repeat;
            channel.track = track;
            channel.volume = 0.0f;
            channel.durationMs = decoded.durationMs;
            channel.sampleRate = decoded.sampleRate;
            channel.pcmData = std::move(decoded.pcmData);
            const WAVEFORMATEX* waveFormat =
                reinterpret_cast<const WAVEFORMATEX*>(&decoded.waveFormat);
            HRESULT voiceResult = g_audio.musicEngine->CreateSourceVoice(
                &channel.sourceVoice,
                waveFormat,
                0,
                XAUDIO2_DEFAULT_FREQ_RATIO,
                nullptr,
                nullptr,
                nullptr);
            if (SUCCEEDED(voiceResult) && channel.sourceVoice)
            {
                XAUDIO2_BUFFER buffer{};
                buffer.Flags = XAUDIO2_END_OF_STREAM;
                buffer.AudioBytes = static_cast<UINT32>(channel.pcmData.size());
                buffer.pAudioData = channel.pcmData.data();
                buffer.LoopCount = repeat ? XAUDIO2_LOOP_INFINITE : 0;
                voiceResult = channel.sourceVoice->SubmitSourceBuffer(&buffer);
                if (SUCCEEDED(voiceResult))
                {
                    channel.sourceVoice->SetVolume(0.0f, XAUDIO2_COMMIT_NOW);
                    voiceResult = channel.sourceVoice->Start(0, XAUDIO2_COMMIT_NOW);
                }
            }
            if (SUCCEEDED(voiceResult) && channel.sourceVoice)
            {
                channel.open = true;
                return true;
            }
            CloseMusicChannel(channelIndex);
        }
    }

    // Keep MCI only as a compatibility fallback if Media Foundation or XAudio2
    // cannot initialize on a particular machine. Normal music playback never
    // streams MP3 through this legacy path anymore.
    const wchar_t* alias = MusicChannelAlias(channelIndex);
    if (!AudioSendMciCommand(L"open \"" + path + L"\" type mpegvideo alias " + std::wstring(alias)) &&
        !AudioSendMciCommand(L"open \"" + path + L"\" alias " + std::wstring(alias)))
    {
        return false;
    }

    channel.open = true;
    channel.usesXAudio = false;
    channel.repeat = repeat;
    channel.track = track;
    channel.volume = 0.0f;
    channel.volumeSent = -1;
    AudioSendMciCommand(L"set " + std::wstring(alias) + L" time format milliseconds");
    wchar_t lengthBuffer[64]{};
    wchar_t lengthCommand[96]{};
    std::swprintf(lengthCommand, std::size(lengthCommand), L"status %ls length", alias);
    channel.durationMs = 0;
    if (mciSendStringW(lengthCommand, lengthBuffer, static_cast<UINT>(std::size(lengthBuffer)), nullptr) == 0)
    {
        channel.durationMs = std::max(0LL, std::wcstoll(lengthBuffer, nullptr, 10));
    }
    // MCI reports position in the same time format used by status/seek. Prefer
    // its duration so the visual progress cannot drift from actual playback.
    // The frame scanner remains a fallback for drivers that omit length.
    if (channel.durationMs <= 0)
    {
        channel.durationMs = ReadMp3DurationMs(path);
    }
    SetMusicChannelVolume(channelIndex, 0.0f);
    wchar_t command[64]{};
    std::swprintf(
        command,
        std::size(command),
        channel.repeat ? L"play %ls repeat" : L"play %ls",
        alias);
    AudioSendMciCommand(command);
    return true;
}

bool QueryMusicChannelPlayback(int channelIndex, bool& stopped, long long& positionMs)
{
    stopped = false;
    positionMs = 0;
    if (channelIndex < 0 || channelIndex >= static_cast<int>(g_audio.musicChannels.size()))
    {
        return false;
    }
    const MusicChannel& channel = g_audio.musicChannels[static_cast<size_t>(channelIndex)];
    if (!channel.open)
    {
        return false;
    }
    if (channel.usesXAudio && channel.sourceVoice && channel.sampleRate > 0)
    {
        XAUDIO2_VOICE_STATE state{};
        channel.sourceVoice->GetState(&state, 0);
        stopped = state.BuffersQueued == 0;
        const uint64_t playedMs = state.SamplesPlayed * 1000ull / channel.sampleRate;
        positionMs = channel.repeat && channel.durationMs > 0
            ? static_cast<long long>(playedMs % static_cast<uint64_t>(channel.durationMs))
            : static_cast<long long>(std::min<uint64_t>(playedMs, static_cast<uint64_t>(std::max(0LL, channel.durationMs))));
        return true;
    }

    const wchar_t* alias = MusicChannelAlias(channelIndex);
    wchar_t buffer[64]{};
    wchar_t command[96]{};
    std::swprintf(command, std::size(command), L"status %ls mode", alias);
    if (mciSendStringW(command, buffer, static_cast<UINT>(std::size(buffer)), nullptr) != 0)
    {
        return false;
    }
    stopped = std::wcscmp(buffer, L"stopped") == 0;
    std::swprintf(command, std::size(command), L"status %ls position", alias);
    if (mciSendStringW(command, buffer, static_cast<UINT>(std::size(buffer)), nullptr) != 0)
    {
        return false;
    }
    positionMs = std::max(0LL, std::wcstoll(buffer, nullptr, 10));
    return true;
}

MusicTrack FallbackMusicTrack(MusicTrack track)
{
    if (MusicTrackAvailable(track))
    {
        return track;
    }

    switch (track)
    {
    case MusicTrack::OpenSea1:
        return FirstAvailableMusicTrack(MusicTrack::OpenSea2, MusicTrack::OpenSea3);
    case MusicTrack::OpenSea2:
        return FirstAvailableMusicTrack(MusicTrack::OpenSea3, MusicTrack::OpenSea1);
    case MusicTrack::OpenSea3:
        return FirstAvailableMusicTrack(MusicTrack::OpenSea1, MusicTrack::OpenSea2);
    case MusicTrack::Rainstorm:
        if (MusicTrackAvailable(MusicTrack::Fog))
        {
            return MusicTrack::Fog;
        }
        return FirstAvailableMusicTrack(MusicTrack::OpenSea1, MusicTrack::OpenSea2, MusicTrack::OpenSea3);
    case MusicTrack::Fog:
        if (MusicTrackAvailable(MusicTrack::Night))
        {
            return MusicTrack::Night;
        }
        return FirstAvailableMusicTrack(MusicTrack::OpenSea1, MusicTrack::OpenSea2, MusicTrack::OpenSea3);
    case MusicTrack::Night:
    case MusicTrack::Tavern:
        return FirstAvailableMusicTrack(MusicTrack::OpenSea1, MusicTrack::OpenSea2, MusicTrack::OpenSea3);
    case MusicTrack::Nameless:
        return FallbackMusicTrack(MusicTrack::Tavern);
    case MusicTrack::Island1:
        return FirstAvailableMusicTrack(MusicTrack::Island2, MusicTrack::OpenSea1, MusicTrack::OpenSea2);
    case MusicTrack::Island2:
        return FirstAvailableMusicTrack(MusicTrack::Island1, MusicTrack::OpenSea2, MusicTrack::OpenSea3);
    case MusicTrack::Town:
        return FirstAvailableMusicTrack(MusicTrack::OpenSea1, MusicTrack::OpenSea2, MusicTrack::OpenSea3);
    default:
        break;
    }

    return MusicTrack::None;
}

MusicTrack DesiredOpenSeaMusicTrack()
{
    const int openSeaPick = static_cast<int>((g_game.worldSeed + static_cast<uint32_t>(GameDay())) % 3u);
    switch (openSeaPick)
    {
    case 1:
        return FirstAvailableMusicTrack(MusicTrack::OpenSea2, MusicTrack::OpenSea3, MusicTrack::OpenSea1);
    case 2:
        return FirstAvailableMusicTrack(MusicTrack::OpenSea3, MusicTrack::OpenSea1, MusicTrack::OpenSea2);
    default:
        return FirstAvailableMusicTrack(MusicTrack::OpenSea1, MusicTrack::OpenSea2, MusicTrack::OpenSea3);
    }
}

MusicTrack DesiredWildIslandMusicTrack()
{
    int islandIndex = -1;
    if (IsWorldIslandWalk())
    {
        islandIndex = g_game.activeWorldIslandIndex;
    }

    if (islandIndex < 0 ||
        static_cast<size_t>(islandIndex) >= g_game.islands.size() ||
        g_game.islands[static_cast<size_t>(islandIndex)].kind != IslandKind::Wild)
    {
        return MusicTrack::None;
    }

    const Island& island = g_game.islands[static_cast<size_t>(islandIndex)];
    return (island.seed & 1u) == 0u
        ? FirstAvailableMusicTrack(MusicTrack::Island1, MusicTrack::Island2)
        : FirstAvailableMusicTrack(MusicTrack::Island2, MusicTrack::Island1);
}

void StartMusicTrack(MusicTrack track);
void FinishMusicFadeOut();

MusicTrack CurrentMenuMusicTrack()
{
    const int count = static_cast<int>(kMenuMusicPlaylist.size());
    for (int offset = 0; offset < count; ++offset)
    {
        const int index = (g_audio.menuMusicIndex + offset + count) % count;
        const MusicTrack track = kMenuMusicPlaylist[static_cast<size_t>(index)];
        if (MusicTrackAvailable(track))
        {
            g_audio.menuMusicIndex = index;
            return track;
        }
    }
    return MusicTrack::None;
}

void CycleMenuMusic(int delta)
{
    if (g_game.flow == GameFlow::Playing || delta == 0)
    {
        return;
    }
    const int count = static_cast<int>(kMenuMusicPlaylist.size());
    for (int attempt = 0; attempt < count; ++attempt)
    {
        g_audio.menuMusicIndex = (g_audio.menuMusicIndex + (delta > 0 ? 1 : -1) + count) % count;
        if (MusicTrackAvailable(kMenuMusicPlaylist[static_cast<size_t>(g_audio.menuMusicIndex)]))
        {
            break;
        }
    }
    g_audio.menuMusicProgress = 0.0f;
    g_audio.menuMusicPollTimer = 0.0f;
    g_audio.menuMusicPaused = false;
    StartMusicTrack(CurrentMenuMusicTrack());
}

void SetMenuMusicPaused(bool paused)
{
    if (g_game.flow == GameFlow::Playing || g_audio.menuMusicPaused == paused)
    {
        return;
    }
    const int channel = std::clamp(g_audio.activeMusicChannel, 0, 1);
    MusicChannel& active = g_audio.musicChannels[static_cast<size_t>(channel)];
    if (!active.open)
    {
        return;
    }
    bool changed = false;
    if (active.usesXAudio && active.sourceVoice)
    {
        const HRESULT result = paused
            ? active.sourceVoice->Stop(0, XAUDIO2_COMMIT_NOW)
            : active.sourceVoice->Start(0, XAUDIO2_COMMIT_NOW);
        changed = SUCCEEDED(result);
    }
    else
    {
        wchar_t command[64]{};
        std::swprintf(command, std::size(command), paused ? L"pause %ls" : L"resume %ls", MusicChannelAlias(channel));
        changed = AudioSendMciCommand(command);
    }
    if (changed)
    {
        g_audio.menuMusicPaused = paused;
    }
}

MusicTrack DesiredMusicTrack()
{
    if (g_game.flow != GameFlow::Playing)
    {
        // The title, character creator and blocking loading stages share the
        // menu playlist, which defaults to PirateDX. The normal two-channel mixer cross-fades it
        // into the gameplay track once GameFlow becomes Playing.
        return CurrentMenuMusicTrack();
    }

    if (g_game.shopOpen && g_game.activeShop == ShopKind::Tavern)
    {
        return FallbackMusicTrack(MusicTrack::Tavern);
    }

    const MusicTrack islandTrack = DesiredWildIslandMusicTrack();
    if (islandTrack != MusicTrack::None)
    {
        return FallbackMusicTrack(islandTrack);
    }

    if (IsActiveWorldIslandTown())
    {
        return FallbackMusicTrack(MusicTrack::Town);
    }

    const WeatherState weather = WeatherStateAtTime(GameClockSeconds());
    const bool stormCurrent = g_audio.currentMusicTrack == MusicTrack::Rainstorm;
    const bool fogCurrent = g_audio.currentMusicTrack == MusicTrack::Fog;
    // Rainstorm is the dedicated storm cue. Ordinary rain can be heavy without
    // being a storm, so precipitation alone must never select this track. Keep
    // the release threshold above rain-cloud and strong-wind storm values so
    // the cue cannot linger after a storm has faded back to regular rain.
    const bool stormMusic =
        weather.storm >= (stormCurrent ? 0.24f : 0.36f);
    if (stormMusic)
    {
        return FallbackMusicTrack(MusicTrack::Rainstorm);
    }

    const float volumeFog = WeatherVolumeFogStrength(weather);
    const bool forcedFog = DebugWeatherPresetWeight(5) >= 0.50f;
    const bool fogMusic =
        forcedFog ||
        weather.fog >= (fogCurrent ? 0.24f : 0.36f) ||
        volumeFog >= (fogCurrent ? 0.24f : 0.36f);
    if (fogMusic)
    {
        return FallbackMusicTrack(MusicTrack::Fog);
    }

    const bool nightCurrent = g_audio.currentMusicTrack == MusicTrack::Night;
    const bool nightMusic =
        weather.night >= (nightCurrent ? 0.34f : 0.54f);
    if (nightMusic)
    {
        return FallbackMusicTrack(MusicTrack::Night);
    }

    return FallbackMusicTrack(DesiredOpenSeaMusicTrack());
}

float DesiredMusicVolume(MusicTrack track)
{
    if (!g_audio.appActive || track == MusicTrack::None)
    {
        return 0.0f;
    }

    float volume = 0.70f;

    if (g_game.inventoryOpen || g_game.pauseMenuOpen || g_game.saveMenuOpen || (g_game.shopOpen && track != MusicTrack::Tavern))
    {
        volume *= 0.66f;
    }
    return Clamp01(volume);
}

void StartMusicTrack(MusicTrack track)
{
    if (PirateStartupInlineVideo::IsActive() || PirateStartupInlineVideo::CancelRequested()) return;
    track = FallbackMusicTrack(track);
    // Menu songs play once so their real position can reach the end and advance
    // the playlist. Gameplay ambience keeps looping until the scene requests a
    // different track.
    const bool desiredRepeat = g_game.flow == GameFlow::Playing;
    const int activeChannel = std::clamp(g_audio.activeMusicChannel, 0, 1);
    const MusicChannel& active = g_audio.musicChannels[static_cast<size_t>(activeChannel)];
    if (!g_audio.musicFadeOutActive &&
        track == g_audio.currentMusicTrack &&
        active.open &&
        active.track == track &&
        active.repeat == desiredRepeat)
    {
        return;
    }

    if (g_audio.musicFadeOutActive &&
        track == g_audio.pendingMusicTrack &&
        desiredRepeat == g_audio.pendingMusicRepeat)
    {
        return;
    }

    if (active.open && !GameplayMusicTransitionReady(track))
        return;

    // A new request during a cross-fade keeps the incoming channel and frees
    // the old one. This preserves continuous playback even when loading and
    // weather state change in quick succession.
    if (g_audio.musicFadeOutActive)
    {
        FinishMusicFadeOut();
    }

    const bool anyMusicOpen = std::any_of(
        g_audio.musicChannels.begin(),
        g_audio.musicChannels.end(),
        [](const MusicChannel& channel) { return channel.open; });
    if (!anyMusicOpen)
    {
        const int nextChannel = 1 - activeChannel;
        if (track != MusicTrack::None && TryOpenMusicChannel(nextChannel, track, desiredRepeat))
        {
            g_audio.activeMusicChannel = nextChannel;
            g_audio.currentMusicTrack = track;
            if (g_game.flow != GameFlow::Playing)
            {
                g_audio.menuMusicProgress = 0.0f;
            }
        }
        return;
    }

    const int currentChannel = std::clamp(g_audio.activeMusicChannel, 0, 1);
    const int nextChannel = 1 - currentChannel;
    if (track == MusicTrack::None)
    {
        g_audio.pendingMusicTrack = MusicTrack::None;
        g_audio.pendingMusicRepeat = false;
        g_audio.musicFadeOutActive = true;
        g_audio.musicFadeOutTimer = 0.0f;
        for (int i = 0; i < static_cast<int>(g_audio.musicChannels.size()); ++i)
        {
            g_audio.musicFadeOutStartVolumes[static_cast<size_t>(i)] =
                g_audio.musicChannels[static_cast<size_t>(i)].volume;
        }
        return;
    }

    // Open and start the incoming song before fading the current one. The
    // second channel begins at zero volume, so there is never a silent gap.
    if (!TryOpenMusicChannel(nextChannel, track, desiredRepeat))
    {
        return;
    }
    g_audio.pendingMusicTrack = track;
    g_audio.pendingMusicRepeat = desiredRepeat;
    g_audio.activeMusicChannel = nextChannel;
    g_audio.currentMusicTrack = track;
    if (g_game.flow != GameFlow::Playing)
    {
        g_audio.menuMusicProgress = 0.0f;
    }
    g_audio.musicFadeOutActive = true;
    g_audio.musicFadeOutTimer = 0.0f;
    for (int i = 0; i < static_cast<int>(g_audio.musicChannels.size()); ++i)
    {
        g_audio.musicFadeOutStartVolumes[static_cast<size_t>(i)] =
            g_audio.musicChannels[static_cast<size_t>(i)].volume;
    }
}

void FinishMusicFadeOut()
{
    const int activeChannel = std::clamp(g_audio.activeMusicChannel, 0, 1);
    const MusicTrack nextTrack = g_audio.pendingMusicTrack;
    g_audio.musicFadeOutActive = false;
    g_audio.musicFadeOutTimer = 0.0f;
    g_audio.pendingMusicTrack = MusicTrack::None;
    g_audio.pendingMusicRepeat = false;

    if (nextTrack == MusicTrack::None)
    {
        CloseAllMusicChannels();
        return;
    }

    for (int i = 0; i < static_cast<int>(g_audio.musicChannels.size()); ++i)
    {
        if (i != activeChannel)
        {
            CloseMusicChannel(i);
        }
    }
    MusicChannel& active = g_audio.musicChannels[static_cast<size_t>(activeChannel)];
    if (active.open)
    {
        g_audio.currentMusicTrack = active.track;
    }
}

#include "pirate_cloud_thunder_audio.h"

void InitializeGeneratedAudioAssets()
{
    InitializeWeatherAmbienceAudio();
    // Opening a Windows audio device can take several frames. Start both loops
    // muted while loading. Gameplay keeps its existing gain and exposure ramp.
    if(!g_audio.rainOpen)
        TryOpenWeatherAmbience(L"pirate_rain_loop", g_audio.rainAmbiencePath, g_audio.rainOpen, g_audio.rainVolumeSent, rainAudioRetry);
    if(!g_audio.windOpen)
        TryOpenWeatherAmbience(L"pirate_wind_loop", g_audio.windAmbiencePath, g_audio.windOpen, g_audio.windVolumeSent, windAudioRetry);
    InitializeUiSfxAudio();
    InitializeExplosionSfxAudio();
    CloudThunder::Initialize();
}

void UpdateMusic(float dt)
{
    // The opening movie owns the soundtrack until its player has stopped.
    if (PirateStartupInlineVideo::IsActive() || PirateStartupInlineVideo::CancelRequested()) return;
    const MusicTrack desiredTrack = DesiredMusicTrack();
    const bool desiredRepeat = g_game.flow == GameFlow::Playing;
    const int activeChannel = std::clamp(g_audio.activeMusicChannel, 0, 1);
    const MusicChannel& active = g_audio.musicChannels[static_cast<size_t>(activeChannel)];
    const bool activeMatches = desiredTrack == g_audio.currentMusicTrack &&
        active.open &&
        active.track == desiredTrack &&
        active.repeat == desiredRepeat;
    const bool pendingMatches = g_audio.musicFadeOutActive &&
        desiredTrack == g_audio.pendingMusicTrack &&
        desiredRepeat == g_audio.pendingMusicRepeat;
    if (!activeMatches && !pendingMatches)
    {
        StartMusicTrack(desiredTrack);
    }

    constexpr float kMusicFadeOutSeconds = 0.85f;
    const float safeDt = std::min(std::max(dt, 0.0f), 0.25f);
    if (g_audio.musicFadeOutActive)
    {
        g_audio.musicFadeOutTimer += safeDt;
        const float progress = Clamp01(g_audio.musicFadeOutTimer / kMusicFadeOutSeconds);
        const float easedProgress = progress * progress * (3.0f - 2.0f * progress);
        const float incomingTarget = DesiredMusicVolume(g_audio.currentMusicTrack);
        for (int i = 0; i < static_cast<int>(g_audio.musicChannels.size()); ++i)
        {
            MusicChannel& channel = g_audio.musicChannels[static_cast<size_t>(i)];
            if (!channel.open)
            {
                continue;
            }
            if (g_audio.pendingMusicTrack != MusicTrack::None && i == g_audio.activeMusicChannel)
            {
                const float startVolume = g_audio.musicFadeOutStartVolumes[static_cast<size_t>(i)];
                channel.volume = startVolume + (incomingTarget - startVolume) * easedProgress;
            }
            else
            {
                channel.volume = g_audio.musicFadeOutStartVolumes[static_cast<size_t>(i)] * (1.0f - easedProgress);
            }
            SetMusicChannelVolume(i, channel.volume);
        }
        if (g_audio.musicFadeOutTimer >= kMusicFadeOutSeconds)
        {
            FinishMusicFadeOut();
        }
    }

    const float targetVolume = DesiredMusicVolume(g_audio.currentMusicTrack);
    const float follow = 1.0f - std::pow(0.001f, safeDt * 0.58f);
    if (!g_audio.musicFadeOutActive)
    {
        for (int i = 0; i < static_cast<int>(g_audio.musicChannels.size()); ++i)
        {
            MusicChannel& channel = g_audio.musicChannels[static_cast<size_t>(i)];
            if (!channel.open)
            {
                continue;
            }

            const bool channelActive = i == g_audio.activeMusicChannel &&
                channel.track == g_audio.currentMusicTrack &&
                g_audio.currentMusicTrack != MusicTrack::None;
            const float channelTarget = channelActive ? targetVolume : 0.0f;
            channel.volume += (channelTarget - channel.volume) * follow;
            SetMusicChannelVolume(i, channel.volume);
            if (!channelActive && channel.volume <= 0.0025f)
            {
                CloseMusicChannel(i);
            }
        }
    }

    if (g_game.flow != GameFlow::Playing)
    {
        if (!g_audio.menuMusicPaused)
        {
            g_audio.menuMusicVisualClock += std::max(dt, 0.0f);
        }
        g_audio.menuMusicPollTimer -= std::max(dt, 0.0f);
        if (g_audio.menuMusicPollTimer <= 0.0f)
        {
            g_audio.menuMusicPollTimer = 0.20f;
            const int channel = std::clamp(g_audio.activeMusicChannel, 0, 1);
            const MusicChannel& menuChannel = g_audio.musicChannels[static_cast<size_t>(channel)];
            if (!g_audio.musicFadeOutActive && menuChannel.open && menuChannel.track == g_audio.currentMusicTrack)
            {
                long long length = menuChannel.durationMs;
                bool playbackStopped = false;
                long long position = 0;
                if (length <= 0 && !menuChannel.usesXAudio)
                {
                    const wchar_t* alias = MusicChannelAlias(channel);
                    wchar_t buffer[64]{};
                    wchar_t command[96]{};
                    std::swprintf(command, std::size(command), L"status %ls length", alias);
                    const MCIERROR lengthError = mciSendStringW(command, buffer, static_cast<UINT>(std::size(buffer)), nullptr);
                    length = lengthError == 0 ? std::wcstoll(buffer, nullptr, 10) : 0;
                }
                if (QueryMusicChannelPlayback(channel, playbackStopped, position) && length > 0)
                {
                    const float nextProgress = playbackStopped
                        ? 1.0f
                        : Clamp01(static_cast<float>(static_cast<double>(position) / static_cast<double>(length)));
                    g_audio.menuMusicProgress = nextProgress;
                    if (!g_audio.menuMusicPaused && (playbackStopped || position + 120 >= length))
                    {
                        CycleMenuMusic(1);
                    }
                }
            }
        }
    }
}

#include "pirate_ship_audio.h"
#include "pirate_leviathan_audio.h"

void InitializeAudio()
{
    g_audio = AudioState{};
    InitializeMusicPlaybackBackend();
    g_audio.musicPaths[MusicTrackIndex(MusicTrack::OpenSea1)] = ResolveAudioAssetPath(L"OpenSea1.mp3");
    g_audio.musicPaths[MusicTrackIndex(MusicTrack::OpenSea2)] = ResolveAudioAssetPath(L"OpenSea2.mp3");
    g_audio.musicPaths[MusicTrackIndex(MusicTrack::OpenSea3)] = ResolveAudioAssetPath(L"OpenSea3.mp3");
    g_audio.musicPaths[MusicTrackIndex(MusicTrack::Rainstorm)] = ResolveAudioAssetPath(L"Rainstorm.mp3");
    g_audio.musicPaths[MusicTrackIndex(MusicTrack::Fog)] = ResolveAudioAssetPath(L"Fog.mp3");
    g_audio.musicPaths[MusicTrackIndex(MusicTrack::Night)] = ResolveAudioAssetPath(L"Night.mp3");
    g_audio.musicPaths[MusicTrackIndex(MusicTrack::Tavern)] = ResolveAudioAssetPath(L"Tavern.mp3");
    g_audio.musicPaths[MusicTrackIndex(MusicTrack::Nameless)] = ResolveAudioAssetPath(L"nameless.mp3");
    g_audio.musicPaths[MusicTrackIndex(MusicTrack::PirateDX)] = ResolveAudioAssetPath(L"PirateDX.mp3");
    g_audio.musicPaths[MusicTrackIndex(MusicTrack::PiratesLife)] = ResolveAudioAssetPath(L"PiratesLife.mp3");
    g_audio.musicPaths[MusicTrackIndex(MusicTrack::Town)] = ResolveAudioAssetPath(L"海风归处.mp3");
    g_audio.musicPaths[MusicTrackIndex(MusicTrack::Island1)] = ResolveAudioAssetPath(L"Island1.mp3");
    g_audio.musicPaths[MusicTrackIndex(MusicTrack::Island2)] = ResolveAudioAssetPath(L"Island2.mp3");
    g_audio.loadingActive = true;
    g_audio.initialized = true;
    // Start the title playlist before any procedural audio, renderer, shader or
    // world work. A clean installation may need to synthesize ambience/UI WAV
    // files and compile every shader, but music can already be heard while that
    // synchronous startup work continues.
    if (!PirateStartupInlineVideo::IsActive() && !PirateStartupInlineVideo::CancelRequested())
    {
        StartMusicTrack(CurrentMenuMusicTrack());
        UpdateMusic(0.12f);
    }
}

void ShutdownAudio()
{
    LeviathanAudio::Shutdown();
    ShipAudio::Shutdown();
    CloseAllMusicChannels();
    Tidebreak::Chime::Silence(true);
    ExplosionPcmAudio::Shutdown();
    ShutdownMusicPlaybackBackend();
    CloseAllWeatherAmbience();
    for (int i = 0; i < static_cast<int>(g_audio.explosionSfxChannels.size()); ++i)
    {
        CloseExplosionSfxChannel(i);
    }
    for (int i = 0; i < static_cast<int>(g_audio.uiSfxChannels.size()); ++i)
    {
        CloseUiSfxChannel(i);
    }
    g_audio = AudioState{};
}

void SetAudioAppActive(bool active)
{
    g_audio.appActive = active;
    if (!active)
    {
        Tidebreak::Chime::Silence();
        LeviathanAudio::Silence();
        ShipAudio::Silence();
        if (g_audio.rainOpen)
        {
            SetMciAliasAudioVolume(L"pirate_rain_loop", 0.0f, g_audio.rainVolumeSent);
        }
        if (g_audio.windOpen)
        {
            SetMciAliasAudioVolume(L"pirate_wind_loop", 0.0f, g_audio.windVolumeSent);
        }
        for (int i = 0; i < static_cast<int>(g_audio.musicChannels.size()); ++i)
        {
            SetMusicChannelVolume(i, 0.0f);
            if (g_audio.musicChannels[static_cast<size_t>(i)].open)
            {
                g_audio.musicChannels[static_cast<size_t>(i)].volume = 0.0f;
            }
        }
        for (int i = 0; i < static_cast<int>(g_audio.uiSfxChannels.size()); ++i)
        {
            CloseUiSfxChannel(i);
        }
        for (int i = 0; i < static_cast<int>(g_audio.explosionSfxChannels.size()); ++i)
        {
            CloseExplosionSfxChannel(i);
        }
    }
}

void SetAudioLoadingActive(bool active)
{
    g_audio.loadingActive = active;
    if (active)
    {
        LeviathanAudio::Silence();
        ShipAudio::Silence();
        // Keep the initialized devices across scene changes. Reset both the
        // mixer and the actual voice so the next scene fades in from silence.
        g_audio.rainVolume = g_audio.windVolume = 0.f;
        if(g_audio.rainOpen)SetMciAliasAudioVolume(L"pirate_rain_loop", 0.f, g_audio.rainVolumeSent);
        if(g_audio.windOpen)SetMciAliasAudioVolume(L"pirate_wind_loop", 0.f, g_audio.windVolumeSent);
    }
}

void UpdateAudio(float dt)
{
    if (!g_audio.initialized)
    {
        return;
    }

    UpdateWeatherAmbience(dt);
    UpdateMusic(dt);
    UpdateUiSfx(dt);
    UpdateExplosionSfx(dt);
    ShipAudio::Update(dt);
    CloudThunder::Update(dt);
}

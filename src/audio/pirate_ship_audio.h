#pragma once

// Included by pirate_audio.h after its XAudio backend, before lifecycle hooks.
namespace ShipAudio
{
constexpr uint32_t kSampleRate = 24000;
struct Voice
{
    IXAudio2SourceVoice* handle = nullptr;
    XMFLOAT3 position{};
    float gain = 0.0f;
    bool playing = false;
};
struct Pending { XMFLOAT3 position{}; float energy = 0.0f; };
struct State
{
    std::array<std::vector<int16_t>, 6> pcm;
    std::array<Voice, 2> wash;
    std::array<Voice, 4> impacts;
    std::array<Pending, 3> pending;
    std::array<float, 3> cooldown{};
    uint32_t variation = 0;
    bool attempted = false, ready = false;
};
inline State state;

inline bool Allowed()
{
    return g_audio.initialized && g_audio.appActive && !g_audio.loadingActive &&
        g_game.flow == GameFlow::Playing && g_game.scene == SceneKind::WorldMap &&
        !g_game.pauseMenuOpen && !g_game.saveMenuOpen && g_game.masterVolume > 0.001f;
}

inline void Silence()
{
    state.pending = {};
    state.cooldown = {};
    for (auto& voice : state.wash)
    {
        if (voice.handle && voice.playing) { voice.handle->SetVolume(0); voice.handle->Stop(); }
        voice.playing = false; voice.gain = 0;
    }
    for (auto& voice : state.impacts)
    {
        if (voice.handle && voice.playing)
        { voice.handle->SetVolume(0); voice.handle->Stop(); voice.handle->FlushSourceBuffers(); }
        voice.playing = false;
    }
}

inline void Shutdown()
{
    Silence();
    // Voices must be destroyed before their PCM and before the shared engine.
    for (auto& voice : state.wash) if (voice.handle) voice.handle->DestroyVoice();
    for (auto& voice : state.impacts) if (voice.handle) voice.handle->DestroyVoice();
    state = {};
}

inline std::vector<int16_t> Synthesize(int kind)
{
    const bool loop = kind < 2;
    const bool bow = kind == 2 || kind == 3;
    const float duration = loop ? 6.0f : (bow ? 1.15f : 0.82f);
    const uint32_t count = static_cast<uint32_t>(duration * kSampleRate);
    const uint32_t blend = loop ? kSampleRate / 5 : 0;
    std::vector<float> raw(count + blend);
    uint32_t rng = 0x73AB921Du + static_cast<uint32_t>(kind) * 7919u;
    float low = 0, body = 0;
    for (size_t i = 0; i < raw.size(); ++i)
    {
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        const float noise = static_cast<float>(rng >> 8) / 8388608.0f - 1.0f;
        low += (noise - low) * 0.025f;
        body += (noise - body) * 0.19f;
        const float t = static_cast<float>(i) / kSampleRate;
        float signal;
        if (loop)
        {
            const float pulse = 0.78f + 0.12f * std::sin(2 * kPi * t / duration) +
                0.10f * std::sin(2 * kPi * 7 * t / duration + kind);
            signal = (low * 0.80f + body * 0.70f + (noise - body) * 0.09f) * pulse;
        }
        else
        {
            const float attack = 1 - std::exp(-t * 90);
            const float wash = attack * std::exp(-t * (bow ? 3.8f : 5.4f));
            const float thump = std::sin(2 * kPi * (bow ? 76.0f : 114.0f) * t) *
                attack * std::exp(-t * 18) * (bow ? 0.13f : 0.06f);
            signal = (low * 1.5f + body * 1.1f + (noise - body) * 0.15f) * wash + thump;
            signal *= Clamp01((duration - t) / 0.08f);
        }
        raw[i] = std::tanh(signal * 1.4f) * 0.72f;
    }
    std::vector<int16_t> pcm(count);
    for (uint32_t i = 0; i < count; ++i)
    {
        float signal = raw[i];
        if (i < blend)
        {
            const float t = static_cast<float>(i) / blend;
            const float mix = t * t * (3 - 2 * t);
            signal = raw[count + i] * (1 - mix) + raw[i] * mix;
        }
        pcm[i] = static_cast<int16_t>(std::clamp(signal, -1.0f, 1.0f) * 32767);
    }
    return pcm;
}

inline bool Initialize()
{
    if (state.ready) return true;
    if (state.attempted || !g_audio.musicXAudioReady || !g_audio.musicEngine) return false;
    state.attempted = true;
    for (int i = 0; i < 6; ++i) state.pcm[i] = Synthesize(i);
    WAVEFORMATEX format{};
    format.wFormatTag = WAVE_FORMAT_PCM; format.nChannels = 1;
    format.nSamplesPerSec = kSampleRate; format.wBitsPerSample = 16;
    format.nBlockAlign = 2; format.nAvgBytesPerSec = kSampleRate * 2;
    const auto create = [&](Voice& voice)
    {
        if (FAILED(g_audio.musicEngine->CreateSourceVoice(&voice.handle, &format))) return false;
        voice.handle->SetVolume(0);
        return true;
    };
    for (auto& voice : state.wash) if (!create(voice)) { Shutdown(); state.attempted = true; return false; }
    for (auto& voice : state.impacts) if (!create(voice)) { Shutdown(); state.attempted = true; return false; }
    for (size_t i = 0; i < state.wash.size(); ++i)
    {
        XAUDIO2_BUFFER buffer{};
        buffer.AudioBytes = static_cast<UINT32>(state.pcm[i].size() * sizeof(int16_t));
        buffer.pAudioData = reinterpret_cast<const BYTE*>(state.pcm[i].data());
        buffer.LoopCount = XAUDIO2_LOOP_INFINITE;
        if (FAILED(state.wash[i].handle->SubmitSourceBuffer(&buffer)))
        { Shutdown(); state.attempted = true; return false; }
    }
    state.ready = true;
    return true;
}

inline void Spatialize(Voice& voice)
{
    const auto& listener = g_game.camera;
    const float dx = voice.position.x - listener.position.x, dy = voice.position.y - listener.position.y;
    const float dz = voice.position.z - listener.position.z;
    const float distance = std::sqrt(dx * dx + dy * dy + dz * dz);
    const float attenuation = (1 - SmoothStep01((distance - 24) / 36)) / (1 + distance * 0.065f);
    const auto right = ShipRight(listener.yaw);
    const float pan = std::clamp((dx * right.x + dz * right.z) / std::max(1.0f, std::hypot(dx, dz)), -1.0f, 1.0f);
    XAUDIO2_VOICE_DETAILS details{};
    g_audio.musicMasteringVoice->GetVoiceDetails(&details);
    std::vector<float> matrix(details.InputChannels, 0.0f);
    if (matrix.size() == 1) matrix[0] = 1;
    else if (matrix.size() >= 2)
    { matrix[0] = std::sqrt((1 - pan) * 0.5f); matrix[1] = std::sqrt((1 + pan) * 0.5f); }
    if (!matrix.empty()) voice.handle->SetOutputMatrix(g_audio.musicMasteringVoice, 1, details.InputChannels, matrix.data());
    const float menuGain = g_game.inventoryOpen || g_game.shopOpen ? 0.55f : 1.0f;
    voice.handle->SetVolume(voice.gain * attenuation * Clamp01(g_game.masterVolume) * menuGain);
}

inline void QueueImpact(XMFLOAT3 position, float energy, bool bow, float side)
{
    if (!Allowed()) return;
    const size_t group = bow ? 0 : (side < 0 ? 1 : 2);
    if (energy > state.pending[group].energy)
        state.pending[group] = {position, energy};
}

inline void Update(float dt)
{
    if (!Allowed()) { Silence(); return; }
    if (!Initialize()) { state.pending = {}; return; }
    const float step = std::clamp(dt, 0.0f, 0.25f);
    const auto& water = g_game.shipWaterInteraction;
    const auto forward = ShipForward(g_game.shipYaw);
    for (size_t i = 0; i < state.wash.size(); ++i)
    {
        Voice& voice = state.wash[i];
        const auto& contact = i == 0 ? water.bowLeft : water.bowRight;
        const auto& history = g_game.shipSplash.contacts[i];
        const float speed = std::max(0.0f, contact.relativeVelocity.x * forward.x + contact.relativeVelocity.z * forward.z);
        const float wet = SmoothStep01((contact.immersion + 0.025f) / 0.15f);
        const float shallow = 1 - SmoothStep01((contact.immersion - 0.04f) / 0.20f);
        const float opening = history.initialized ? SmoothStep01((-history.closingSpeed - 0.12f) / 0.80f) : 0;
        const float energy = water.valid ? wet * SmoothStep01((speed - 0.30f) / 4.5f) * (1 - shallow * opening) : 0;
        const float target = energy * 0.22f;
        voice.gain += (target - voice.gain) * (1 - std::exp(-step * (target > voice.gain ? 5.0f : 8.0f)));
        voice.position = contact.worldPosition;
        Spatialize(voice);
        if (!voice.playing) voice.playing = SUCCEEDED(voice.handle->Start());
    }
    for (auto& voice : state.impacts)
    {
        if (!voice.playing) continue;
        XAUDIO2_VOICE_STATE status{};
        voice.handle->GetState(&status, XAUDIO2_VOICE_NOSAMPLESPLAYED);
        if (status.BuffersQueued == 0) { voice.handle->Stop(); voice.playing = false; }
        else Spatialize(voice);
    }
    for (size_t group = 0; group < state.pending.size(); ++group)
    {
        state.cooldown[group] = std::max(0.0f, state.cooldown[group] - step);
        const Pending event = state.pending[group];
        state.pending[group] = {}; // no stale burst after a busy frame or pause
        if (event.energy <= 0 || state.cooldown[group] > 0) continue;
        for (auto& voice : state.impacts)
        {
            if (voice.playing) continue;
            const size_t variant = (group == 0 ? 2 : 4) + (state.variation++ & 1u);
            XAUDIO2_BUFFER buffer{};
            buffer.Flags = XAUDIO2_END_OF_STREAM;
            buffer.AudioBytes = static_cast<UINT32>(state.pcm[variant].size() * sizeof(int16_t));
            buffer.pAudioData = reinterpret_cast<const BYTE*>(state.pcm[variant].data());
            voice.position = event.position; voice.gain = 0.14f + Clamp01(event.energy) * 0.24f;
            Spatialize(voice);
            voice.handle->SetFrequencyRatio(0.97f + static_cast<float>(state.variation % 3) * 0.03f);
            if (SUCCEEDED(voice.handle->SubmitSourceBuffer(&buffer)) && SUCCEEDED(voice.handle->Start()))
            { voice.playing = true; state.cooldown[group] = group == 0 ? 0.32f : 0.24f; }
            else { voice.handle->Stop(); voice.handle->FlushSourceBuffers(); }
            break;
        }
    }
}
} // namespace ShipAudio

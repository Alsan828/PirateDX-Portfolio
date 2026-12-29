#pragma once

#include <filesystem>
#include <iomanip>

// Include after pirate_cuberig.h. The first action-pack adapter targets CubeRig;
// weighted skeletons need their own calibrated adapter, not an implicit cast.
// This module supplies visual poses only. It never moves actors or emits hits.
struct CharacterActionPack
{
    std::string id;
    std::unordered_map<std::string, std::string> clips;
};

inline bool LoadCharacterActionPack(const std::filesystem::path& path,
    CharacterActionPack& result, std::string& error)
{
    error.clear();
    std::ifstream input(path);
    std::string line;
    if (!std::getline(input, line) || line != "CHARACTER_ACTION_PACK 1")
    { error = "unsupported action pack header"; return false; }
    CharacterActionPack candidate;
    bool ended = false, targetSeen = false;
    while (std::getline(input, line))
    {
        if (line.empty()) continue;
        std::istringstream row(line);
        std::string command, extra;
        row >> command;
        if (command == "pack")
        {
            if (!candidate.id.empty() || !(row >> candidate.id) || row >> extra)
            { error = "invalid pack identity"; return false; }
        }
        else if (command == "target")
        {
            std::string target;
            if (targetSeen || !(row >> target) || target != "cuberig29" || row >> extra)
            { error = "unsupported target skeleton"; return false; }
            targetSeen = true;
        }
        else if (command == "clip")
        {
            std::string name, relative;
            if (!(row >> name >> std::quoted(relative)) || row >> extra)
            { error = "invalid action binding"; return false; }
            const std::filesystem::path asset(relative);
            if (asset.empty() || asset.has_root_path() || asset.extension() != ".cuberigclip" ||
                relative.find(':') != std::string::npos)
            { error = "invalid clip path"; return false; }
            for (const auto& part : asset)
                if (part == "..") { error = "clip path escapes pack"; return false; }
            if (!candidate.clips.emplace(name, (path.parent_path()/asset).lexically_normal().string()).second)
            { error = "duplicate action binding"; return false; }
        }
        else if (command == "endpack")
        {
            if (row >> extra) { error = "invalid endpack"; return false; }
            ended = true;
            break;
        }
        else { error = "unknown action pack command"; return false; }
    }
    if (!ended || !targetSeen || candidate.id.empty() || candidate.clips.empty())
    { error = "incomplete action pack"; return false; }
    while (std::getline(input, line))
        if (line.find_first_not_of(" \t\r") != std::string::npos)
        { error = "unexpected data after endpack"; return false; }
    result = std::move(candidate); // A failed reload preserves the active pack.
    return true;
}

template<class ReadClip>
inline const CubeRigClip* ResolveCharacterActionOriginalCpu(const CharacterActionPack& pack,
    const std::string& name, const char* explicitFallbackPath, ReadClip&& readClip)
{
    const auto found = pack.clips.find(name);
    if (found != pack.clips.end())
        if (const CubeRigClip* clip = readClip(found->second.c_str())) return clip;
    return explicitFallbackPath && *explicitFallbackPath
        ? readClip(explicitFallbackPath) : nullptr;
}

inline const CubeRigClip* ResolveCharacterAction(const CharacterActionPack& pack,
    const std::string& name, const char* explicitFallbackPath = nullptr)
{
    return ResolveCharacterActionOriginalCpu(pack, name, explicitFallbackPath,
        [](const char* path) { return GetCubeRigClip(path); });
}

inline float CharacterPoseFade(float t)
{
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

struct CharacterActionPlayer
{
    const CubeRigClip* clip = nullptr; // Runtime library owns stable clip pointers.
    double elapsed = 0;
    float fadeElapsed = 0, fadeDuration = 0;
    CubeRigPose pose = CubeRigRestPose();
    CubeRigPose fadeFrom = CubeRigRestPose();

    CharacterActionPlayer() = default;
    explicit CharacterActionPlayer(const CubeRigPose& initial) : pose(initial), fadeFrom(initial) {}

    template<class SampleClip>
    bool StartOriginalCpu(const CubeRigClip* next, SampleClip sampleClip,
        float fadeSeconds = .15f, bool restart = false)
    {
        if (!next || !next->valid || !std::isfinite(next->duration) || next->duration <= 0 ||
            !std::isfinite(fadeSeconds) || fadeSeconds < 0) return false;
        if (clip == next && !restart) return true;
        CubeRigPose initial;
        if (!sampleClip(*next, 0, initial)) return false;
        fadeFrom = pose; // Retarget an interrupted fade from the visible pose.
        fadeDuration = clip ? fadeSeconds : 0;
        fadeElapsed = 0;
        elapsed = 0;
        clip = next;
        if (fadeDuration == 0) pose = initial;
        return true;
    }

    template<class SampleClip>
    bool AdvanceOriginalCpu(float dt, SampleClip sampleClip)
    {
        if (!clip || !std::isfinite(dt) || dt < 0) return false;
        elapsed = clip->looping ? std::fmod(elapsed + dt, double(clip->duration))
            : std::min(elapsed + dt, double(clip->duration));
        CubeRigPose target;
        if (!sampleClip(*clip, static_cast<float>(elapsed), target)) return false;
        fadeElapsed = std::min(fadeDuration, fadeElapsed + dt);
        pose = fadeDuration > 0 && fadeElapsed < fadeDuration
            ? BlendCubeRigPose(fadeFrom, target, CharacterPoseFade(fadeElapsed/fadeDuration)) : target;
        return true;
    }

    bool Start(const CubeRigClip* next, float fadeSeconds = .15f, bool restart = false)
    {
        return StartOriginalCpu(next,[](const CubeRigClip& source,float time,CubeRigPose& result) {
            return SampleCubeRigClip(source,time,result);
        },fadeSeconds,restart);
    }

    bool Advance(float dt)
    {
        return AdvanceOriginalCpu(dt,[](const CubeRigClip& source,float time,CubeRigPose& result) {
            return SampleCubeRigClip(source,time,result);
        });
    }

    bool Finished() const { return clip && !clip->looping && elapsed >= clip->duration; }
};

// Per-actor transition state for externally timed gameplay poses. This keeps
// the accepted arena blend (90 ms) while removing its dependency on globals.
// Rendering the same simulation time again never advances the transition.

#include <string_view>
// Captain presentation only. Hands leave or find the belt over 200 ms.
// The ground rig can opt into shorter entry fades and continuous walk/run phase.
struct CharacterPoseTransition
{
    std::string action;
    CubeRigPose visible = CubeRigRestPose();
    CubeRigPose from = CubeRigRestPose();
    float changedAt = 0.0f;
    bool initialized = false;
    bool releaseArms = false;
    float duration = .09f;
    int attackSerial = -1;

    void Apply(CubeRigPose& pose, const char* nextAction, float simulationTime,
               bool ground=false, int currentAttack=-1)
    {
        const std::string_view next(nextAction);
        const bool attack=ground && next=="armed_attack";
        const int serial=attack?currentAttack:-1;
        if (initialized && (visible.nativeFrames!=pose.nativeFrames || simulationTime<changedAt))
            initialized=false;
        if (!initialized)
        {
            action=nextAction;
            visible=pose;
            initialized=true;
            releaseArms=false;
            changedAt=simulationTime-1.0f;
        }
        else if (action!=nextAction || serial!=attackSerial)
        {
            const auto gait=[](std::string_view a){return a=="walk" || a=="jog" || a=="run";};
            const auto armed=[](std::string_view a){return a=="armed_walk" || a=="armed_run";};
            // Walk and run share the same distance-driven cycle. Switching
            // between them must not re-freeze the moving feet for a fade.
            if(ground && ((gait(action)&&gait(next)) || (armed(action)&&armed(next)))) {
                action=nextAction;
            } else {
                releaseArms = (action=="idle" && gait(next)) || (next=="idle" && gait(action)) ||
                    (ground && ((action=="armed_idle" && armed(next)) || (next=="armed_idle" && armed(action))));
                duration=ground && next=="hit"?.037f : attack?.055f :
                    ground && next=="guard"?.064f : ground && (action=="guard" || action=="hit")?.122f:.09f;
                from=visible;
                action=nextAction;
                changedAt=simulationTime;
            }
        }
        attackSerial=serial;
        const float elapsed=std::max(0.0f,simulationTime-changedAt);
        if (releaseArms && elapsed<0.20f)
        {
            const CubeRigPose target=pose;
            if (elapsed<0.09f) pose=BlendCubeRigPose(from,target,CharacterPoseFade(elapsed/0.09f));
            const float weight=CharacterPoseFade(elapsed/0.20f);
            for (size_t i=static_cast<size_t>(CubeRigNodeId::LeftClavicle);
                 i<=static_cast<size_t>(CubeRigNodeId::RightWrist); ++i)
            {
                XMStoreFloat4(&pose.rotations[i],XMQuaternionSlerp(
                    XMLoadFloat4(&from.rotations[i]), XMLoadFloat4(&target.rotations[i]), weight));
            }
        }
        else if (elapsed<duration)
            pose=BlendCubeRigPose(from,pose,CharacterPoseFade(elapsed/duration));
        visible=pose;
    }
};

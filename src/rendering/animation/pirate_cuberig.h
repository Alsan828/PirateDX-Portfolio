#pragma once

#include <deque>
#include <unordered_map>
#include <string_view>
#include <cstring>

// Lightweight runtime for the offline-authored CUBERIG_CLIP 2 format.  This
// module is intentionally visual-only: gameplay movement, collision and hit
// timing remain owned by the existing simulation.

enum class CubeRigNodeId : uint8_t
{
    Root, Hips, Spine, Chest, Neck, Head,
    LeftClavicle, LeftShoulder, LeftElbow, LeftWrist, LeftHandSocket,
    RightClavicle, RightShoulder, RightElbow, RightWrist, RightHandSocket,
    LeftHip, LeftKnee, LeftAnkle, LeftFootSocket,
    RightHip, RightKnee, RightAnkle, RightFootSocket,
    BackSocket, WeaponGrip, WeaponTip, ShieldGrip, ShieldFront,
    Count
};

constexpr size_t kCubeRigNodeCount = static_cast<size_t>(CubeRigNodeId::Count);

struct CubeRigNodeSpec
{
    const char* name;
    int parent;
    XMFLOAT3 restPosition;
};

constexpr std::array<CubeRigNodeSpec, kCubeRigNodeCount> kCubeRigNodeSpecs{{
    {"Root", -1, {0.0f, 0.0f, 0.0f}}, {"Hips", 0, {0.0f, 1.0f, 0.0f}},
    {"Spine", 1, {0.0f, 0.18f, 0.0f}}, {"Chest", 2, {0.0f, 0.20f, 0.0f}},
    {"Neck", 3, {0.0f, 0.22f, 0.0f}}, {"Head", 4, {0.0f, 0.20f, 0.0f}},
    {"LeftClavicle", 3, {-0.30f, 0.15f, 0.02f}}, {"LeftShoulder", 6, {-0.18f, -0.03f, 0.0f}},
    {"LeftElbow", 7, {0.0f, -0.36f, 0.0f}}, {"LeftWrist", 8, {0.0f, -0.34f, 0.03f}},
    {"LeftHandSocket", 9, {0.0f, -0.08f, 0.02f}},
    {"RightClavicle", 3, {0.30f, 0.15f, 0.02f}}, {"RightShoulder", 11, {0.18f, -0.03f, 0.0f}},
    {"RightElbow", 12, {0.0f, -0.36f, 0.0f}}, {"RightWrist", 13, {0.0f, -0.34f, 0.03f}},
    {"RightHandSocket", 14, {0.0f, -0.08f, 0.02f}},
    {"LeftHip", 1, {-0.17f, -0.08f, 0.0f}}, {"LeftKnee", 16, {0.0f, -0.41f, 0.0f}},
    {"LeftAnkle", 17, {0.0f, -0.38f, 0.06f}}, {"LeftFootSocket", 18, {0.0f, -0.04f, 0.10f}},
    {"RightHip", 1, {0.17f, -0.08f, 0.0f}}, {"RightKnee", 20, {0.0f, -0.41f, 0.0f}},
    {"RightAnkle", 21, {0.0f, -0.38f, 0.06f}}, {"RightFootSocket", 22, {0.0f, -0.04f, 0.10f}},
    {"BackSocket", 3, {0.0f, -0.04f, -0.26f}}, {"WeaponGrip", 15, {0.04f, 0.0f, 0.08f}},
    {"WeaponTip", 25, {0.0f, 1.46f, 0.0f}}, {"ShieldGrip", 10, {-0.05f, 0.10f, 0.22f}},
    {"ShieldFront", 27, {0.0f, 0.0f, 0.16f}}
}};

struct CubeRigKey { float time = 0.0f; XMFLOAT3 position{}; XMFLOAT4 rotation{0, 0, 0, 1}; };
struct CubeRigTrack { std::vector<CubeRigKey> keys; };
struct CubeRigMarker { float time = 0.0f; std::string name; };
struct CubeRigClip
{
    std::string name;
    float duration = 0.0f;
    float sampleRate = 0.0f;
    bool looping = false;
    bool sharedKeyTimes = false;
    bool nativeFrames = false;
    std::array<CubeRigTrack, kCubeRigNodeCount> tracks;
    std::vector<CubeRigMarker> markers;
    bool valid = false;
    std::string error;
};
struct CubeRigPose
{
    bool nativeFrames = false;
    std::array<XMFLOAT3, kCubeRigNodeCount> positions{};
    std::array<XMFLOAT4, kCubeRigNodeCount> rotations{};
};
struct CubeRigModelPose { std::array<XMMATRIX, kCubeRigNodeCount> nodes{}; bool nativeFrames = false; };

// Only the third-person player draw owns this scope. Simulation and first
// person keep the original clip cache and original socket trajectories.
bool g_cubeRigNativeDisplayActive = false;
struct CubeRigNativeDisplayScope
{
    bool previous;
    explicit CubeRigNativeDisplayScope(bool enabled):previous(g_cubeRigNativeDisplayActive)
    { g_cubeRigNativeDisplayActive=enabled; }
    ~CubeRigNativeDisplayScope() { g_cubeRigNativeDisplayActive=previous; }
};

XMMATRIX CubeRigAnatomicalFrame(FXMVECTOR direction, FXMVECTOR secondary)
{
    const XMVECTOR x=XMVectorGetX(XMVector3LengthSq(direction))>1e-12f
        ? XMVector3Normalize(direction):XMVectorSet(0,-1,0,0);
    XMVECTOR projected=secondary-x*XMVector3Dot(x,secondary);
    if (XMVectorGetX(XMVector3LengthSq(projected))<1e-10f)
    {
        const XMVECTOR pole=std::abs(XMVectorGetZ(x))<.9f?XMVectorSet(0,0,1,0):XMVectorSet(0,1,0,0);
        projected=pole-x*XMVector3Dot(x,pole);
    }
    const XMVECTOR y=XMVector3Normalize(projected);
    return XMMATRIX(XMVectorSetW(x,0),XMVectorSetW(y,0),
        XMVectorSetW(XMVector3Normalize(XMVector3Cross(x,y)),0),XMVectorSet(0,0,0,1));
}

int CubeRigAimChild(size_t node)
{
    switch (static_cast<CubeRigNodeId>(node))
    {
    case CubeRigNodeId::LeftClavicle: case CubeRigNodeId::RightClavicle:
    case CubeRigNodeId::LeftShoulder: case CubeRigNodeId::RightShoulder:
    case CubeRigNodeId::LeftElbow: case CubeRigNodeId::RightElbow:
    case CubeRigNodeId::LeftWrist: case CubeRigNodeId::RightWrist:
    case CubeRigNodeId::LeftHip: case CubeRigNodeId::RightHip:
    case CubeRigNodeId::LeftKnee: case CubeRigNodeId::RightKnee:
    case CubeRigNodeId::LeftAnkle: case CubeRigNodeId::RightAnkle: return int(node)+1;
    default: return -1;
    }
}

XMMATRIX CubeRigCanonicalFrame(size_t child)
{
    const XMVECTOR axis=XMVector3Normalize(XMLoadFloat3(&kCubeRigNodeSpecs[child].restPosition));
    return CubeRigAnatomicalFrame(axis,std::abs(XMVectorGetZ(axis))<.95f
        ? XMVectorSet(0,0,1,0):XMVectorSet(0,1,0,0));
}

int CubeRigNodeIndex(const std::string& name)
{
    for (size_t i = 0; i < kCubeRigNodeSpecs.size(); ++i)
        if (name == kCubeRigNodeSpecs[i].name) return static_cast<int>(i);
    return -1;
}

CubeRigPose CubeRigRestPoseOriginalCpu(bool nativeFrames)
{
    CubeRigPose pose;
    pose.nativeFrames=nativeFrames;
    for (size_t i = 0; i < kCubeRigNodeCount; ++i)
    {
        pose.positions[i] = kCubeRigNodeSpecs[i].restPosition;
        pose.rotations[i] = {0, 0, 0, 1};
    }
    return pose;
}

CubeRigPose CubeRigRestPose()
{
    return CubeRigRestPoseOriginalCpu(g_cubeRigNativeDisplayActive);
}

std::string ResolveCubeRigAssetPath(const char* path)
{
    std::ifstream direct(path);
    if (direct) return path;
    char modulePath[MAX_PATH]{};
    if (GetModuleFileNameA(nullptr, modulePath, static_cast<DWORD>(std::size(modulePath))) == 0)
        return path;
    std::string directory = modulePath;
    const size_t fileSlash = directory.find_last_of("\\/");
    if (fileSlash == std::string::npos) return path;
    directory.resize(fileSlash);
    for (int depth = 0; depth < 6; ++depth)
    {
        const std::string candidate = directory + "\\" + path;
        std::ifstream stream(candidate);
        if (stream) return candidate;
        const size_t slash = directory.find_last_of("\\/");
        if (slash == std::string::npos) break;
        directory.resize(slash);
    }
    return path;
}

uint64_t g_cubeRigClipRevision = 0;

bool LoadCubeRigClipOriginalCpu(const char* path, CubeRigClip& clip, uint64_t& clipRevision)
{
    ++clipRevision;
    clip = {};
    const std::string resolvedPath = ResolveCubeRigAssetPath(path);
    std::ifstream input(resolvedPath);
    if (!input) { clip.error = std::string("cannot open ") + path; return false; }
    std::string line;
    if (!std::getline(input, line) || line != "CUBERIG_CLIP 2")
    { clip.error = "unsupported clip header"; return false; }
    int activeNode = -1;
    std::array<bool, kCubeRigNodeCount> seen{};
    while (std::getline(input, line))
    {
        if (line.empty()) continue;
        std::istringstream row(line);
        std::string command;
        row >> command;
        if (command == "clip") row >> clip.name;
        else if (command == "duration") row >> clip.duration;
        else if (command == "sampleRate") row >> clip.sampleRate;
        else if (command == "nativeFrames") { int value=0; row>>value; clip.nativeFrames=value==1; }
        else if (command == "looping") { int value = 0; row >> value; clip.looping = value != 0; }
        else if (command == "marker")
        {
            CubeRigMarker marker;
            if (!(row >> marker.time >> marker.name)) { clip.error = "invalid marker"; return false; }
            clip.markers.push_back(std::move(marker));
        }
        else if (command == "node")
        {
            std::string name; row >> name; activeNode = CubeRigNodeIndex(name);
            if (activeNode < 0 || seen[static_cast<size_t>(activeNode)])
            { clip.error = "unknown or duplicate node " + name; return false; }
            seen[static_cast<size_t>(activeNode)] = true;
        }
        else if (command == "key")
        {
            if (activeNode < 0) { clip.error = "key outside node"; return false; }
            CubeRigKey key; std::string posLabel, rotLabel;
            if (!(row >> key.time >> posLabel >> key.position.x >> key.position.y >> key.position.z >>
                rotLabel >> key.rotation.x >> key.rotation.y >> key.rotation.z >> key.rotation.w) ||
                posLabel != "pos" || rotLabel != "rot")
            { clip.error = "invalid key"; return false; }
            const CubeRigTrack& track = clip.tracks[static_cast<size_t>(activeNode)];
            const bool finitePosition = std::isfinite(key.position.x) && std::isfinite(key.position.y) && std::isfinite(key.position.z);
            const float maxPosition = std::max({std::abs(key.position.x), std::abs(key.position.y), std::abs(key.position.z)});
            if (!std::isfinite(key.time) || !finitePosition || maxPosition > 100.0f ||
                (!track.keys.empty() && key.time <= track.keys.back().time) || key.time < 0.0f || key.time > clip.duration + 0.001f)
            { clip.error = "non-finite, non-increasing or out-of-range key"; return false; }
            const float qLength = std::sqrt(key.rotation.x * key.rotation.x + key.rotation.y * key.rotation.y +
                key.rotation.z * key.rotation.z + key.rotation.w * key.rotation.w);
            if (!std::isfinite(qLength) || std::abs(qLength - 1.0f) > 0.002f)
            { clip.error = "invalid quaternion"; return false; }
            clip.tracks[static_cast<size_t>(activeNode)].keys.push_back(key);
        }
        else if (command == "endnode") activeNode = -1;
        else if (command == "endclip") break;
    }
    if (clip.name.empty() || clip.duration <= 0.0f || clip.sampleRate <= 0.0f)
    { clip.error = "missing clip metadata"; return false; }
    for (size_t i = 0; i < kCubeRigNodeCount; ++i)
        if (!seen[i] || clip.tracks[i].keys.empty())
        { clip.error = std::string("missing node ") + kCubeRigNodeSpecs[i].name; return false; }
    for (const CubeRigMarker& marker : clip.markers)
        if (marker.time < 0.0f || marker.time > clip.duration + 0.001f)
        { clip.error = "marker outside duration"; return false; }
    // Enable one bracket lookup per pose only after proving every track uses
    // exactly the same key times. Sparse/nonuniform imported tracks retain
    // their independent searches; no assumption based on sampleRate alone.
    clip.sharedKeyTimes = true;
    const auto& reference = clip.tracks[0].keys;
    for (const auto& track : clip.tracks)
    {
        if (track.keys.size() != reference.size()) { clip.sharedKeyTimes = false; break; }
        for (size_t i=0;i<reference.size();++i)
            if (track.keys[i].time != reference[i].time) { clip.sharedKeyTimes = false; break; }
        if (!clip.sharedKeyTimes) break;
    }
    clip.valid = true;
    return true;
}

bool LoadCubeRigClip(const char* path, CubeRigClip& clip)
{
    return LoadCubeRigClipOriginalCpu(path, clip, g_cubeRigClipRevision);
}

CubeRigKey InterpolateCubeRigKeys(const CubeRigKey& a, const CubeRigKey& b, float time, float alpha)
{
    CubeRigKey result;
    result.time = time;
    result.position = {a.position.x + (b.position.x - a.position.x) * alpha,
        a.position.y + (b.position.y - a.position.y) * alpha,
        a.position.z + (b.position.z - a.position.z) * alpha};
    XMStoreFloat4(&result.rotation, XMQuaternionSlerp(XMLoadFloat4(&a.rotation), XMLoadFloat4(&b.rotation), alpha));
    return result;
}

CubeRigKey SampleCubeRigTrack(const CubeRigTrack& track, float time)
{
    if (track.keys.size() == 1 || time <= track.keys.front().time) return track.keys.front();
    if (time >= track.keys.back().time) return track.keys.back();
    const auto next = std::lower_bound(track.keys.begin(), track.keys.end(), time,
        [](const CubeRigKey& key, float value) { return key.time < value; });
    const CubeRigKey& b = *next;
    const CubeRigKey& a = *(next - 1);
    const float alpha = (time - a.time) / std::max(0.000001f, b.time - a.time);
    return InterpolateCubeRigKeys(a,b,time,alpha);
}

struct NavalCubeRigSample
{
    const CubeRigClip* clip = nullptr;
    uint64_t revision = 0;
    float time = 0;
    CubeRigPose pose;
};
std::array<NavalCubeRigSample,128> g_navalCubeRigSamples;

template<class OnHit, class OnMiss>
bool SampleCubeRigClipOriginalCpu(const CubeRigClip& clip, float time, CubeRigPose& pose,
    bool nativeRestFrames, NavalCubeRigSample* samples, size_t sampleCount,
    uint64_t clipRevision, OnHit onHit, OnMiss onMiss)
{
    if (!clip.valid) { pose = CubeRigRestPoseOriginalCpu(nativeRestFrames); return false; }
    const float sampleTime = clip.looping
        ? std::fmod(std::max(0.0f, time), clip.duration)
        : std::clamp(time, 0.0f, clip.duration);
    NavalCubeRigSample* cached = nullptr;
    if (samples && sampleCount)
    {
        uint32_t timeBits;
        std::memcpy(&timeBits,&sampleTime,sizeof(timeBits));
        timeBits ^= timeBits >> 16;
        timeBits *= 0x7feb352du;
        timeBits ^= timeBits >> 15;
        const size_t hash = (reinterpret_cast<uintptr_t>(&clip) >> 4) ^ timeBits;
        cached = &samples[hash % sampleCount];
        // Exact clip/time reuse: no time quantization, pose LOD or loss of
        // attack samples. Loader revision prevents stale poses after reload.
        if (cached->clip == &clip && cached->revision == clipRevision && cached->time == sampleTime)
        {
            pose = cached->pose;
            onHit();
            return true;
        }
        onMiss();
    }
    pose = CubeRigRestPoseOriginalCpu(nativeRestFrames);
    pose.nativeFrames=clip.nativeFrames;
    size_t keyA = 0, keyB = 0;
    float sharedAlpha = 0;
    if (clip.sharedKeyTimes)
    {
        const auto& keys = clip.tracks[0].keys;
        if (keys.empty()) return false;
        if (keys.size() == 1 || sampleTime <= keys.front().time) keyA = keyB = 0;
        else if (sampleTime >= keys.back().time) keyA = keyB = keys.size()-1;
        else
        {
            const auto next = std::lower_bound(keys.begin(),keys.end(),sampleTime,
                [](const CubeRigKey& key,float value) { return key.time < value; });
            keyB = static_cast<size_t>(next-keys.begin()); keyA = keyB-1;
            sharedAlpha = (sampleTime-keys[keyA].time)/std::max(0.000001f,keys[keyB].time-keys[keyA].time);
        }
    }
    for (size_t i = 0; i < kCubeRigNodeCount; ++i)
    {
        // A valid loaded clip always has keys for every node. Keep the runtime
        // sampler fail-safe as well: malformed data or a stale caller must
        // never turn an animation problem into a null read.
        if (clip.tracks[i].keys.empty()) return false;
        const auto& keys = clip.tracks[i].keys;
        const CubeRigKey key = clip.sharedKeyTimes && keyB < keys.size() ?
            (keyA == keyB ? keys[keyA] : InterpolateCubeRigKeys(keys[keyA],keys[keyB],sampleTime,sharedAlpha)) :
            SampleCubeRigTrack(clip.tracks[i], sampleTime);
        pose.positions[i] = key.position;
        pose.rotations[i] = key.rotation;
    }
    // PirateDX simulation owns world-space movement. Mixamo locomotion clips
    // carry authored forward travel on Root; drawing it as well makes the
    // character surge through the actor and snap back at every loop boundary.
    // Preserve vertical root motion for jumps/falls, but make horizontal root
    // displacement in-place for every visual clip.
    constexpr size_t rootIndex = static_cast<size_t>(CubeRigNodeId::Root);
    pose.positions[rootIndex].x = 0.0f;
    pose.positions[rootIndex].z = 0.0f;
    if (cached) *cached = {&clip,clipRevision,sampleTime,pose};
    return true;
}

// Only the optional ActionLab display variant installs a post-sample hook.
// Simulation, the clip cache and unedited characters retain the raw pose.
struct ActionLabSource {
    int actor=-1;
    void (*edit)(const CubeRigClip&,float,CubeRigPose&)=nullptr;
};
inline thread_local ActionLabSource g_actionLabSource;
bool SampleCubeRigClip(const CubeRigClip& clip, float time, CubeRigPose& pose)
{
    const bool ok=SampleCubeRigClipOriginalCpu(clip,time,pose,g_cubeRigNativeDisplayActive,
        IsShipBattleActive() ? g_navalCubeRigSamples.data() : nullptr,g_navalCubeRigSamples.size(),
        g_cubeRigClipRevision,
        [] { if (g_navalPerformance.enabled) ++g_navalPerformance.poseHits; },
        [] { if (g_navalPerformance.enabled) ++g_navalPerformance.poseMisses; });
    if(ok && g_actionLabSource.edit)g_actionLabSource.edit(clip,time,pose);
    return ok;
}

CubeRigPose BlendCubeRigPose(const CubeRigPose& a, const CubeRigPose& b, float weight)
{
    if (a.nativeFrames!=b.nativeFrames) return b; // Never interpolate distinct frame conventions.
    CubeRigPose result;
    result.nativeFrames=a.nativeFrames && b.nativeFrames;
    const float t = std::clamp(weight, 0.0f, 1.0f);
    for (size_t i = 0; i < kCubeRigNodeCount; ++i)
    {
        result.positions[i] = {
            a.positions[i].x + (b.positions[i].x - a.positions[i].x) * t,
            a.positions[i].y + (b.positions[i].y - a.positions[i].y) * t,
            a.positions[i].z + (b.positions[i].z - a.positions[i].z) * t};
        XMStoreFloat4(
            &result.rotations[i],
            XMQuaternionSlerp(XMLoadFloat4(&a.rotations[i]), XMLoadFloat4(&b.rotations[i]), t));
    }
    return result;
}

float CubeRigMarkerTime(const CubeRigClip& clip, const char* name, float fallback)
{
    for (const CubeRigMarker& marker : clip.markers)
        if (marker.name == name) return marker.time;
    return fallback;
}

CubeRigModelPose EvaluateCubeRigModelPose(const CubeRigPose& pose)
{
    CubeRigModelPose model;
    model.nativeFrames=pose.nativeFrames;
    for (size_t i = 0; i < kCubeRigNodeCount; ++i)
    {
        const XMMATRIX local = XMMatrixRotationQuaternion(XMLoadFloat4(&pose.rotations[i])) *
            XMMatrixTranslation(pose.positions[i].x, pose.positions[i].y, pose.positions[i].z);
        const int parent = kCubeRigNodeSpecs[i].parent;
        model.nodes[i] = parent < 0 ? local : local * model.nodes[static_cast<size_t>(parent)];
    }
    return model;
}

struct CubeRigRuntimeLibrary
{
    // GetCubeRigClip returns pointers to entries. Loading another semantic in
    // the same frame must not invalidate those pointers; vector growth did so
    // when a new island/crew action crossed the current capacity.
    std::deque<std::pair<std::string, CubeRigClip>> clips;
    // Views refer to deque-owned path strings, which are never modified or
    // erased. Looking up a long asset path therefore performs no allocation.
    std::unordered_map<std::string_view, const CubeRigClip*> lookup;
};

CubeRigRuntimeLibrary g_cubeRigRuntime;

void ConvertCubeRigDisplayFallbackOriginalCpu(CubeRigClip& clip, bool nativeDisplay)
{
    // Existing, as-yet-unbound actions have no captured secondary axis. Put
    // their implied axes into the SAME canonical frame as the new clips before
    // blending, using one calibration throughout. This does not recover twist.
    // Rebuild locals at the union of authored times so sparse grip curves keep
    // their original world placement, independently of the changed limb roll.
    auto original=std::move(clip.tracks);
    clip.tracks={};
    std::vector<float> times;
    for (const auto& track:original) for (const auto& key:track.keys) times.push_back(key.time);
    std::sort(times.begin(),times.end());times.erase(std::unique(times.begin(),times.end()),times.end());
    for (float time:times)
    {
        CubeRigPose oldPose=CubeRigRestPoseOriginalCpu(nativeDisplay);
        for (size_t i=0;i<kCubeRigNodeCount;++i)
        { const auto key=SampleCubeRigTrack(original[i],time);oldPose.positions[i]=key.position;oldPose.rotations[i]=key.rotation; }
        const auto old=EvaluateCubeRigModelPose(oldPose);
        std::array<XMMATRIX,kCubeRigNodeCount> world;
        for (size_t i=0;i<kCubeRigNodeCount;++i)
        {
            const int parent=kCubeRigNodeSpecs[i].parent,child=CubeRigAimChild(i);
            world[i]=old.nodes[i];
            if (child>=0)
            {
                const XMVECTOR direction=XMVector3Normalize(old.nodes[child].r[3]-old.nodes[i].r[3]);
                const XMMATRIX canonical=CubeRigCanonicalFrame(child);
                const XMMATRIX inherited=parent<0?XMMatrixIdentity():world[parent];
                XMVECTOR second=XMVector3TransformNormal(canonical.r[1],inherited);
                if (XMVectorGetX(XMVector3LengthSq(XMVector3Cross(direction,second)))<1e-6f)
                    second=XMVector3TransformNormal(canonical.r[1],old.nodes[i]);
                world[i]=XMMatrixTranspose(canonical)*CubeRigAnatomicalFrame(direction,second);
                world[i].r[3]=old.nodes[i].r[3];
            }
            const XMMATRIX local=parent<0?world[i]:world[i]*XMMatrixInverse(nullptr,world[parent]);
            CubeRigKey key;key.time=time;XMStoreFloat3(&key.position,local.r[3]);
            XMStoreFloat4(&key.rotation,XMQuaternionNormalize(XMQuaternionRotationMatrix(local)));
            clip.tracks[i].keys.push_back(key);
        }
    }
    clip.nativeFrames=true;clip.sharedKeyTimes=true;
}

void ConvertCubeRigDisplayFallback(CubeRigClip& clip)
{
    ConvertCubeRigDisplayFallbackOriginalCpu(clip, g_cubeRigNativeDisplayActive);
}

std::string CubeRigClipCacheKeyOriginalCpu(const char* path, bool nativeDisplay)
{
    return nativeDisplay?std::string("native:")+path:std::string(path);
}

const CubeRigClip* GetCubeRigClipOriginalCpu(const char* path, CubeRigRuntimeLibrary& library,
    bool nativeDisplay, uint64_t& clipRevision)
{
    const std::string key=CubeRigClipCacheKeyOriginalCpu(path,nativeDisplay);
    const auto found = library.lookup.find(key);
    if (found != library.lookup.end()) return found->second->valid ? found->second : nullptr;
    library.clips.emplace_back(key, CubeRigClip{});
    CubeRigClip& loaded = library.clips.back().second;
    if (nativeDisplay)
    {
        // Both displays use the same project-authored tracks. The existing
        // full-frame conversion handles the retained POLYGON skeleton.
        if (LoadCubeRigClipOriginalCpu(path,loaded,clipRevision))
            ConvertCubeRigDisplayFallbackOriginalCpu(loaded,nativeDisplay);
        if (loaded.valid && !loaded.nativeFrames)
        { loaded.valid=false;loaded.error="Native companion missing full-frame marker"; }
    }
    else LoadCubeRigClipOriginalCpu(path, loaded, clipRevision);
    library.lookup.emplace(library.clips.back().first,&loaded);
    return loaded.valid ? &loaded : nullptr;
}

const CubeRigClip* GetCubeRigClip(const char* path)
{
    return GetCubeRigClipOriginalCpu(path, g_cubeRigRuntime, g_cubeRigNativeDisplayActive,
        g_cubeRigClipRevision);
}

bool EnsureCubeRigRuntimeLoaded()
{
    return GetCubeRigClip("assets/animations/piratedx/clips/common/idle.cuberigclip") &&
        GetCubeRigClip("assets/animations/piratedx/clips/common/walk.cuberigclip");
}

bool PreloadMonsterCubeRigRuntime()
{
    bool loaded = true;
    for (int value = static_cast<int>(FootUnitKind::DrownedDeckhand);
        value <= static_cast<int>(FootUnitKind::TideTouchedIslander);
        ++value)
    {
        const MonsterAnimationProfile& clips = MonsterAnimations(static_cast<FootUnitKind>(value));
        for (const char* path : {clips.idle, clips.walk, clips.run, clips.attackA, clips.attackB,
            clips.attackC, clips.hit, clips.death, clips.special})
        {
            loaded = GetCubeRigClip(path) && loaded;
        }
    }
    return loaded;
}

const CubeRigClip* CubeRigLocomotionClip(bool moving)
{
    if (moving)
    {
        return GetCubeRigClip("assets/animations/piratedx/clips/common/walk.cuberigclip");
    }
    return GetCubeRigClip("assets/animations/piratedx/clips/common/idle.cuberigclip");
}

float CubeRigSegmentPitch(const CubeRigModelPose& pose, CubeRigNodeId start, CubeRigNodeId end)
{
    XMFLOAT3 a{}, b{};
    XMStoreFloat3(&a, pose.nodes[static_cast<size_t>(start)].r[3]);
    XMStoreFloat3(&b, pose.nodes[static_cast<size_t>(end)].r[3]);
    return std::atan2(-(b.z - a.z), -(b.y - a.y));
}

bool SampleCubeRigLegacyLimbAngles(float time, bool moving, float& leftArm, float& rightArm, float& leftLeg, float& rightLeg)
{
    if (!EnsureCubeRigRuntimeLoaded()) return false;
    const CubeRigClip* clip = CubeRigLocomotionClip(moving);
    if (!clip) return false;
    CubeRigPose localPose;
    if (!SampleCubeRigClip(*clip, time, localPose)) return false;
    const CubeRigModelPose model = EvaluateCubeRigModelPose(localPose);
    leftArm = CubeRigSegmentPitch(model, CubeRigNodeId::LeftShoulder, CubeRigNodeId::LeftElbow);
    rightArm = CubeRigSegmentPitch(model, CubeRigNodeId::RightShoulder, CubeRigNodeId::RightElbow);
    leftLeg = CubeRigSegmentPitch(model, CubeRigNodeId::LeftHip, CubeRigNodeId::LeftKnee);
    rightLeg = CubeRigSegmentPitch(model, CubeRigNodeId::RightHip, CubeRigNodeId::RightKnee);
    return true;
}

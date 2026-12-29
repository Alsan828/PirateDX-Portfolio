#pragma once

#include "rendering/mesh/pirate_render_dynamic_vertices_dx11.h"

struct HumanoidSkinInfluence
{
    std::array<uint16_t, 4> bones{};
    std::array<float, 4> weights{};
};

struct HumanoidLocalPose
{
    XMFLOAT3 position{};
    XMFLOAT4 rotation{0.0f, 0.0f, 0.0f, 1.0f};
    XMFLOAT3 scale{1.0f, 1.0f, 1.0f};
};

struct HumanoidBone
{
    std::string name;
    int parent = -1;
    XMFLOAT4X4 inverseBind{};
    bool upperBody = false;
};

struct HumanoidClip
{
    std::string name;
    uint32_t frameCount = 0;
    float duration = 0.0f;
    bool loop = false;
    std::vector<HumanoidLocalPose> poses;
};

struct HumanoidRigProfile
{
    bool attempted = false;
    bool valid = false;
    CpuMesh bindMesh;
    RenderMesh bindRenderMesh;
    std::vector<HumanoidSkinInfluence> influences;
    std::vector<HumanoidBone> bones;
    std::vector<HumanoidClip> clips;
    int rightWrist = -1;
    int leftWrist = -1;
};

enum class HumanoidIkMode : uint8_t
{
    None,
    TwoHandedMelee,
    LongGun,
    Bow
};

enum class HumanoidPlaybackMode : uint8_t
{
    FullBody,
    UpperBodyOverlay
};

enum class HumanAnimationBackend : uint8_t
{
    CubeRigRigidParts,
    HumanoidWeightedSkin
};

// The weighted Quaternius skeleton does not share Mixamo's per-bone roll
// frames. Keep the complete backend available for later offline retargeting,
// but use CubeRig's proven segment-direction solver for current gameplay.
constexpr HumanAnimationBackend kHumanAnimationBackend =
    HumanAnimationBackend::CubeRigRigidParts;

HumanoidPlaybackMode HumanoidPlaybackModeForClip(const char* name)
{
    if (!name || !*name) return HumanoidPlaybackMode::FullBody;
    const bool ranged = std::strncmp(name, "pistol_", 7) == 0 ||
        std::strncmp(name, "rifle_", 6) == 0 ||
        std::strcmp(name, "gun_shoot") == 0 ||
        std::strcmp(name, "bow_idle") == 0;
    const bool carriedPose = std::strcmp(name, "idle_sword") == 0 ||
        std::strcmp(name, "idle_gun") == 0 ||
        std::strcmp(name, "idle_gun_pointing") == 0;
    const bool utility = std::strcmp(name, "consume") == 0 ||
        std::strcmp(name, "throw") == 0 ||
        std::strcmp(name, "interact") == 0 ||
        std::strcmp(name, "wave") == 0;
    return ranged || carriedPose || utility
        ? HumanoidPlaybackMode::UpperBodyOverlay
        : HumanoidPlaybackMode::FullBody;
}

struct HumanoidDynamicMeshSlot
{
    RenderMesh mesh;
    UINT vertexCapacity = 0;
};

constexpr size_t kHumanoidDynamicMeshSlots = 64;
std::array<HumanoidRigProfile, 4> g_humanoidRigProfiles;
std::array<HumanoidDynamicMeshSlot, kHumanoidDynamicMeshSlots> g_humanoidDynamicMeshPool;
size_t g_humanoidDynamicMeshCursor = 0;

template<typename T>
bool ReadHumanoidBinary(std::ifstream& input, T& value)
{
    input.read(reinterpret_cast<char*>(&value), sizeof(T));
    return static_cast<bool>(input);
}

std::string HumanoidFixedString(const char* value, size_t capacity)
{
    size_t length = 0;
    while (length < capacity && value[length] != '\0') ++length;
    return std::string(value, length);
}

const char* HumanoidProfileName(size_t profileIndex)
{
    constexpr std::array<const char*, 4> names{
        "adventurer", "farmer", "beach", "king"};
    return profileIndex < names.size() ? names[profileIndex] : names[0];
}

bool LoadHumanoidRigProfile(size_t profileIndex)
{
    if (profileIndex >= g_humanoidRigProfiles.size()) return false;
    HumanoidRigProfile& profile = g_humanoidRigProfiles[profileIndex];
    if (profile.attempted) return profile.valid;
    profile.attempted = true;

    char meshPath[224]{};
    char skinPath[224]{};
    char rigPath[224]{};
    std::snprintf(meshPath, sizeof(meshPath),
        "assets/models/characters/pmesh/%s/animations/idle/frame_00.pmesh",
        HumanoidProfileName(profileIndex));
    std::snprintf(skinPath, sizeof(skinPath),
        "assets/models/characters/pmesh/%s/humanoid.skin",
        HumanoidProfileName(profileIndex));
    std::snprintf(rigPath, sizeof(rigPath),
        "assets/models/characters/pmesh/%s/humanoid.rig",
        HumanoidProfileName(profileIndex));
    if (!LoadPmeshCpu(meshPath, profile.bindMesh)) return false;

    std::ifstream skinInput(ResolveCubeRigAssetPath(skinPath), std::ios::binary);
    std::array<char, 8> skinMagic{};
    uint32_t skinVertexCount = 0;
    skinInput.read(skinMagic.data(), static_cast<std::streamsize>(skinMagic.size()));
    if (!ReadHumanoidBinary(skinInput, skinVertexCount) ||
        skinMagic != std::array<char, 8>{{'H','U','M','S','K','N','1','\0'}} ||
        skinVertexCount != profile.bindMesh.vertices.size())
    {
        return false;
    }
    profile.influences.resize(skinVertexCount);
    for (HumanoidSkinInfluence& influence : profile.influences)
    {
        skinInput.read(reinterpret_cast<char*>(influence.bones.data()), sizeof(uint16_t) * 4);
        skinInput.read(reinterpret_cast<char*>(influence.weights.data()), sizeof(float) * 4);
    }
    if (!skinInput) return false;

    std::ifstream rigInput(ResolveCubeRigAssetPath(rigPath), std::ios::binary);
    std::array<char, 8> rigMagic{};
    uint32_t boneCount = 0;
    uint32_t clipCount = 0;
    rigInput.read(rigMagic.data(), static_cast<std::streamsize>(rigMagic.size()));
    if (!ReadHumanoidBinary(rigInput, boneCount) ||
        !ReadHumanoidBinary(rigInput, clipCount) ||
        rigMagic != std::array<char, 8>{{'H','U','M','R','I','G','1','\0'}} ||
        boneCount == 0 || boneCount > 128 || clipCount == 0 || clipCount > 96)
    {
        return false;
    }
    profile.bones.resize(boneCount);
    for (uint32_t boneIndex = 0; boneIndex < boneCount; ++boneIndex)
    {
        int32_t parent = -1;
        std::array<char, 32> name{};
        std::array<float, 16> inverseBind{};
        uint8_t upper = 0;
        std::array<char, 3> padding{};
        if (!ReadHumanoidBinary(rigInput, parent)) return false;
        rigInput.read(name.data(), static_cast<std::streamsize>(name.size()));
        rigInput.read(reinterpret_cast<char*>(inverseBind.data()), sizeof(float) * inverseBind.size());
        if (!ReadHumanoidBinary(rigInput, upper)) return false;
        rigInput.read(padding.data(), static_cast<std::streamsize>(padding.size()));
        if (!rigInput) return false;
        HumanoidBone& bone = profile.bones[boneIndex];
        bone.name = HumanoidFixedString(name.data(), name.size());
        bone.parent = parent;
        std::memcpy(&bone.inverseBind, inverseBind.data(), sizeof(bone.inverseBind));
        bone.upperBody = upper != 0;
        if (bone.name == "Wrist.R" && profile.rightWrist < 0)
            profile.rightWrist = static_cast<int>(boneIndex);
        if (bone.name == "Wrist.L" && profile.leftWrist < 0)
            profile.leftWrist = static_cast<int>(boneIndex);
        if (bone.name == "Middle1.R") profile.rightWrist = static_cast<int>(boneIndex);
        if (bone.name == "Middle1.L") profile.leftWrist = static_cast<int>(boneIndex);
    }
    profile.clips.reserve(clipCount);
    for (uint32_t clipIndex = 0; clipIndex < clipCount; ++clipIndex)
    {
        std::array<char, 32> name{};
        uint32_t frameCount = 0;
        float duration = 0.0f;
        uint8_t loop = 0;
        std::array<char, 3> padding{};
        rigInput.read(name.data(), static_cast<std::streamsize>(name.size()));
        if (!ReadHumanoidBinary(rigInput, frameCount) ||
            !ReadHumanoidBinary(rigInput, duration) ||
            !ReadHumanoidBinary(rigInput, loop)) return false;
        rigInput.read(padding.data(), static_cast<std::streamsize>(padding.size()));
        if (!rigInput || frameCount == 0 || frameCount > 256) return false;
        HumanoidClip clip;
        clip.name = HumanoidFixedString(name.data(), name.size());
        clip.frameCount = frameCount;
        clip.duration = duration;
        clip.loop = loop != 0;
        clip.poses.resize(static_cast<size_t>(frameCount) * boneCount);
        for (HumanoidLocalPose& pose : clip.poses)
        {
            rigInput.read(reinterpret_cast<char*>(&pose.position), sizeof(pose.position));
            rigInput.read(reinterpret_cast<char*>(&pose.rotation), sizeof(pose.rotation));
            rigInput.read(reinterpret_cast<char*>(&pose.scale), sizeof(pose.scale));
        }
        if (!rigInput) return false;
        profile.clips.push_back(std::move(clip));
    }
    for (const HumanoidSkinInfluence& influence : profile.influences)
        for (uint16_t bone : influence.bones)
            if (bone >= profile.bones.size()) return false;

    profile.bindRenderMesh = CreateRenderMesh(profile.bindMesh);
    profile.valid = profile.rightWrist >= 0;
    return profile.valid;
}

const HumanoidClip* FindHumanoidClip(const HumanoidRigProfile& profile, const char* name)
{
    if (!name || !*name) return nullptr;
    for (const HumanoidClip& clip : profile.clips)
        if (clip.name == name) return &clip;
    return nullptr;
}

float HumanoidClipDuration(size_t profileIndex, const char* name)
{
    if (!LoadHumanoidRigProfile(profileIndex)) return 0.0f;
    const HumanoidClip* clip = FindHumanoidClip(g_humanoidRigProfiles[profileIndex], name);
    return clip ? clip->duration : 0.0f;
}

HumanoidLocalPose BlendHumanoidLocalPose(
    const HumanoidLocalPose& a,
    const HumanoidLocalPose& b,
    float weight)
{
    weight = Clamp01(weight);
    HumanoidLocalPose result;
    XMStoreFloat3(&result.position, XMVectorLerp(
        XMLoadFloat3(&a.position), XMLoadFloat3(&b.position), weight));
    XMVECTOR qa = XMQuaternionNormalize(XMLoadFloat4(&a.rotation));
    XMVECTOR qb = XMQuaternionNormalize(XMLoadFloat4(&b.rotation));
    if (XMVectorGetX(XMVector4Dot(qa, qb)) < 0.0f) qb = XMVectorNegate(qb);
    XMStoreFloat4(&result.rotation, XMQuaternionSlerp(qa, qb, weight));
    XMStoreFloat3(&result.scale, XMVectorLerp(
        XMLoadFloat3(&a.scale), XMLoadFloat3(&b.scale), weight));
    return result;
}

HumanoidLocalPose SampleHumanoidClipBone(
    const HumanoidClip& clip,
    size_t boneCount,
    size_t boneIndex,
    float timeSeconds)
{
    float progress = timeSeconds / std::max(0.001f, clip.duration);
    if (clip.loop)
    {
        progress -= std::floor(progress);
        if (progress < 0.0f) progress += 1.0f;
    }
    else progress = Clamp01(progress);
    const float framePosition = progress * static_cast<float>(clip.frameCount - 1);
    const size_t frameA = std::min(static_cast<size_t>(framePosition), static_cast<size_t>(clip.frameCount - 1));
    const size_t frameB = clip.loop
        ? (frameA + 1) % clip.frameCount
        : std::min(frameA + 1, static_cast<size_t>(clip.frameCount - 1));
    const float blend = framePosition - std::floor(framePosition);
    return BlendHumanoidLocalPose(
        clip.poses[frameA * boneCount + boneIndex],
        clip.poses[frameB * boneCount + boneIndex],
        blend);
}

XMMATRIX HumanoidLocalMatrix(const HumanoidLocalPose& pose)
{
    return XMMatrixScaling(pose.scale.x, pose.scale.y, pose.scale.z) *
        XMMatrixRotationQuaternion(XMQuaternionNormalize(XMLoadFloat4(&pose.rotation))) *
        XMMatrixTranslation(pose.position.x, pose.position.y, pose.position.z);
}

bool EvaluateHumanoidPose(
    const HumanoidRigProfile& profile,
    const char* baseClipName,
    float baseTime,
    const char* upperClipName,
    float upperTime,
    float upperBlend,
    std::vector<HumanoidLocalPose>& locals,
    std::vector<XMMATRIX>& globals,
    std::vector<XMMATRIX>& skinMatrices)
{
    const HumanoidClip* baseClip = FindHumanoidClip(profile, baseClipName);
    const HumanoidClip* upperClip = FindHumanoidClip(profile, upperClipName);
    if (!baseClip) return false;
    locals.resize(profile.bones.size());
    globals.resize(profile.bones.size());
    skinMatrices.resize(profile.bones.size());
    for (size_t boneIndex = 0; boneIndex < profile.bones.size(); ++boneIndex)
    {
        HumanoidLocalPose local = SampleHumanoidClipBone(
            *baseClip, profile.bones.size(), boneIndex, baseTime);
        if (upperClip && profile.bones[boneIndex].upperBody)
        {
            local = BlendHumanoidLocalPose(
                local,
                SampleHumanoidClipBone(
                    *upperClip, profile.bones.size(), boneIndex, upperTime),
                upperBlend);
        }
        locals[boneIndex] = local;
        XMMATRIX global = HumanoidLocalMatrix(local);
        const int parent = profile.bones[boneIndex].parent;
        if (parent >= 0) global *= globals[static_cast<size_t>(parent)];
        globals[boneIndex] = global;
        skinMatrices[boneIndex] = XMLoadFloat4x4(&profile.bones[boneIndex].inverseBind) * global;
    }
    return true;
}

void RecomposeHumanoidPose(
    const HumanoidRigProfile& profile,
    const std::vector<HumanoidLocalPose>& locals,
    std::vector<XMMATRIX>& globals,
    std::vector<XMMATRIX>& skinMatrices)
{
    for (size_t boneIndex = 0; boneIndex < profile.bones.size(); ++boneIndex)
    {
        XMMATRIX global = HumanoidLocalMatrix(locals[boneIndex]);
        const int parent = profile.bones[boneIndex].parent;
        if (parent >= 0) global *= globals[static_cast<size_t>(parent)];
        globals[boneIndex] = global;
        skinMatrices[boneIndex] =
            XMLoadFloat4x4(&profile.bones[boneIndex].inverseBind) * global;
    }
}

int HumanoidBoneIndex(const HumanoidRigProfile& profile, const char* name)
{
    for (size_t index = 0; index < profile.bones.size(); ++index)
        if (profile.bones[index].name == name) return static_cast<int>(index);
    return -1;
}

XMVECTOR HumanoidRotationBetween(XMVECTOR from, XMVECTOR to, float weight)
{
    from = XMVector3Normalize(from);
    to = XMVector3Normalize(to);
    const float dot = std::clamp(XMVectorGetX(XMVector3Dot(from, to)), -1.0f, 1.0f);
    XMVECTOR axis = XMVector3Cross(from, to);
    const float axisLength = XMVectorGetX(XMVector3Length(axis));
    if (axisLength <= 1.0e-5f || dot > 0.9999f) return XMQuaternionIdentity();
    axis = XMVectorScale(axis, 1.0f / axisLength);
    return XMQuaternionRotationAxis(axis, std::acos(dot) * Clamp01(weight));
}

void ApplyHumanoidSupportHandIk(
    const HumanoidRigProfile& profile,
    HumanoidIkMode mode,
    float weight,
    std::vector<HumanoidLocalPose>& locals,
    std::vector<XMMATRIX>& globals,
    std::vector<XMMATRIX>& skinMatrices)
{
    if (mode == HumanoidIkMode::None || profile.rightWrist < 0 || profile.leftWrist < 0)
        return;
    const int upperArm = HumanoidBoneIndex(profile, "UpperArm.L");
    const int lowerArm = HumanoidBoneIndex(profile, "LowerArm.L");
    if (upperArm < 0 || lowerArm < 0) return;

    const XMVECTOR rightHand = globals[static_cast<size_t>(profile.rightWrist)].r[3];
    XMVECTOR offset = mode == HumanoidIkMode::TwoHandedMelee
        ? XMVectorSet(-0.20f, 0.02f, 0.08f, 0.0f)
        : (mode == HumanoidIkMode::Bow
            ? XMVectorSet(-0.34f, 0.05f, 0.17f, 0.0f)
            : XMVectorSet(-0.38f, 0.03f, 0.13f, 0.0f));
    const XMVECTOR target = XMVectorAdd(rightHand, offset);
    constexpr std::array<int, 2> iterations{{0, 1}};
    for (int unused : iterations)
    {
        (void)unused;
        for (int joint : {lowerArm, upperArm})
        {
            const int parent = profile.bones[static_cast<size_t>(joint)].parent;
            if (parent < 0) continue;
            const XMVECTOR jointPosition = globals[static_cast<size_t>(joint)].r[3];
            const XMVECTOR handPosition = globals[static_cast<size_t>(profile.leftWrist)].r[3];
            XMMATRIX inverseParent = XMMatrixInverse(
                nullptr, globals[static_cast<size_t>(parent)]);
            const XMVECTOR fromLocal = XMVector3TransformNormal(
                XMVectorSubtract(handPosition, jointPosition), inverseParent);
            const XMVECTOR toLocal = XMVector3TransformNormal(
                XMVectorSubtract(target, jointPosition), inverseParent);
            const XMVECTOR delta = HumanoidRotationBetween(
                fromLocal, toLocal, weight * 0.58f);
            XMVECTOR current = XMQuaternionNormalize(
                XMLoadFloat4(&locals[static_cast<size_t>(joint)].rotation));
            XMStoreFloat4(
                &locals[static_cast<size_t>(joint)].rotation,
                XMQuaternionNormalize(XMQuaternionMultiply(current, delta)));
            RecomposeHumanoidPose(profile, locals, globals, skinMatrices);
        }
    }
}

void BeginHumanoidSkinningFrame()
{
    g_humanoidDynamicMeshCursor = 0;
}

RenderMesh* UploadHumanoidSkinnedVertices(
    const HumanoidRigProfile& profile,
    const std::vector<Vertex>& vertices)
{
    const PirateRender::DynamicMeshVertexUpdate input{vertices.data(), vertices.size()};
    if (!input.IsValid()) return nullptr;
    if (g_humanoidDynamicMeshCursor >= g_humanoidDynamicMeshPool.size()) return nullptr;
    HumanoidDynamicMeshSlot& slot =
        g_humanoidDynamicMeshPool[g_humanoidDynamicMeshCursor++];
    const UINT vertexCount = static_cast<UINT>(vertices.size());
    if (!slot.mesh.vertexBuffer || slot.vertexCapacity < vertexCount)
    {
        D3D11_BUFFER_DESC descriptor{};
        descriptor.ByteWidth = input.ByteSize();
        descriptor.Usage = D3D11_USAGE_DYNAMIC;
        descriptor.BindFlags = D3D11_BIND_VERTEX_BUFFER;
        descriptor.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        slot.mesh.vertexBuffer.Reset();
        if (FAILED(g_renderer.device->CreateBuffer(&descriptor, nullptr, &slot.mesh.vertexBuffer)))
            return nullptr;
        slot.vertexCapacity = vertexCount;
    }
    if (FAILED(PirateRenderDX11::UploadDiscardMeshVertices(
        g_renderer.context.Get(), slot.mesh.vertexBuffer.Get(), input)))
        return nullptr;
    slot.mesh.indexBuffer = profile.bindRenderMesh.indexBuffer;
    slot.mesh.indexCount = profile.bindRenderMesh.indexCount;
    slot.mesh.localBoundsCenter = profile.bindRenderMesh.localBoundsCenter;
    slot.mesh.localBoundsMinY = profile.bindRenderMesh.localBoundsMinY;
    slot.mesh.localBoundsMaxY = profile.bindRenderMesh.localBoundsMaxY;
    slot.mesh.localBoundsRadius = profile.bindRenderMesh.localBoundsRadius;
    return &slot.mesh;
}

bool BuildHumanoidSkinnedObject(
    size_t profileIndex,
    const char* baseClip,
    float baseTime,
    const char* upperClip,
    float upperTime,
    float upperBlend,
    const XMMATRIX& actorWorld,
    Object& object,
    XMMATRIX* rightWristGlobal = nullptr,
    HumanoidIkMode ikMode = HumanoidIkMode::None,
    float ikWeight = 1.0f)
{
    if (!LoadHumanoidRigProfile(profileIndex)) return false;
    const HumanoidRigProfile& profile = g_humanoidRigProfiles[profileIndex];
    std::vector<HumanoidLocalPose> locals;
    std::vector<XMMATRIX> globals;
    std::vector<XMMATRIX> skinMatrices;
    if (!EvaluateHumanoidPose(
        profile, baseClip, baseTime, upperClip, upperTime, upperBlend,
        locals, globals, skinMatrices)) return false;
    ApplyHumanoidSupportHandIk(
        profile, ikMode, ikWeight, locals, globals, skinMatrices);

    std::vector<Vertex> vertices = profile.bindMesh.vertices;
    for (size_t vertexIndex = 0; vertexIndex < vertices.size(); ++vertexIndex)
    {
        const XMVECTOR bindPosition = XMLoadFloat3(&profile.bindMesh.vertices[vertexIndex].position);
        XMVECTOR skinned = XMVectorZero();
        const HumanoidSkinInfluence& influence = profile.influences[vertexIndex];
        for (size_t slot = 0; slot < 4; ++slot)
        {
            if (influence.weights[slot] <= 0.0f) continue;
            skinned += XMVector3TransformCoord(
                bindPosition,
                skinMatrices[influence.bones[slot]]) * influence.weights[slot];
        }
        XMStoreFloat3(&vertices[vertexIndex].position, skinned);
    }
    RenderMesh* dynamicMesh = UploadHumanoidSkinnedVertices(profile, vertices);
    if (!dynamicMesh) return false;
    object.mesh = *dynamicMesh;
    XMStoreFloat4x4(&object.worldOverride, actorWorld);
    object.useWorldOverride = true;
    if (rightWristGlobal && profile.rightWrist >= 0)
    {
        const XMMATRIX bindHand = XMMatrixInverse(
            nullptr,
            XMLoadFloat4x4(
                &profile.bones[static_cast<size_t>(profile.rightWrist)].inverseBind));
        const CubeRigModelPose cubeRest = EvaluateCubeRigModelPose(CubeRigRestPose());
        const XMMATRIX cubeRestGrip =
            cubeRest.nodes[static_cast<size_t>(CubeRigNodeId::WeaponGrip)];
        // Preserve the existing weapon coordinate convention at neutral, then
        // carry that calibration through the source hand's real translation
        // and rotation. Weapons now swing with HumanoidRig instead of merely
        // being teleported onto the animated hand.
        *rightWristGlobal = cubeRestGrip * XMMatrixInverse(nullptr, bindHand) *
            globals[static_cast<size_t>(profile.rightWrist)];
    }
    return true;
}

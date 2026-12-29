#pragma once

// A value snapshot, owned by one actor. Consumers must match scene and sample
// time; a render snapshot is diagnostic evidence, never an authoritative hit.
struct CharacterAttachmentPose
{
    XMFLOAT4X4 world{};
    float simulationTime = 0;
    uint64_t sceneEpoch = 0;
    int itemIndex = -1;
    bool valid = false;
};

inline bool SampleCharacterAttachmentWorldOriginalCpu(
    const XMMATRIX& modelGrip, const XMMATRIX& actorWorld,
    const XMMATRIX& localMount, int itemIndex, float simulationTime, XMFLOAT4X4& result)
{
    if (itemIndex < 0 || !std::isfinite(simulationTime)) return false;
    const XMMATRIX world = localMount * modelGrip * actorWorld;
    for (const auto& row : world.r)
        if (XMVector4IsNaN(row) || XMVector4IsInfinite(row)) return false;
    XMStoreFloat4x4(&result, world);
    return true;
}

inline CharacterAttachmentPose SampleCharacterAttachment(
    const XMMATRIX& modelGrip, const XMMATRIX& actorWorld,
    const XMMATRIX& localMount, int itemIndex, float simulationTime, uint64_t sceneEpoch)
{
    CharacterAttachmentPose sample;
    if (!SampleCharacterAttachmentWorldOriginalCpu(modelGrip,actorWorld,localMount,
        itemIndex,simulationTime,sample.world)) return sample;
    sample.simulationTime = simulationTime;
    sample.sceneEpoch = sceneEpoch;
    sample.itemIndex = itemIndex;
    sample.valid = true;
    return sample;
}

#pragma once
#include "pirate_town_hlod_source.h"
#include "rendering/town/geometry/pirate_town_hlod_source_policy.h"
#include "rendering/town/pirate_render_town_hlod_source_cpu77l.h"
#include <limits>
#include <string>
#include <vector>
namespace TownHlod
{
inline const bool requested=TownEnvironmentFlag(L"PIRATEDX_TOWN_HLOD",false);
inline const bool farRequested=TownEnvironmentFlag(L"PIRATEDX_TOWN_HLOD_FAR",false);
inline const bool mergeRequested=TownEnvironmentFlag(L"PIRATEDX_TOWN_HLOD_WORLD_BATCH",false);
inline uint64_t loaded=0,failed=0;
inline uint64_t farLoaded=0,farFailed=0;
struct Geometry
{
    std::vector<::Vertex> vertices;
    std::vector<AuthoredNormalTangent> basis;
    std::vector<uint32_t> indices;
};
inline bool KeepIndependent(const pirate::town::Mesh& mesh,const pirate::town::Material& material)
{
    // This replaces only the immutable instance.objects draw representation.
    // Town sourceName consumers use notice IDs; animated ship doors are a
    // different loader scope. Keep explicit future animation/interaction tags.
    return TownHlodSourcePolicy::KeepIndependent(mesh,material);
}
struct Model
{
    using MediumSourceIdentity=PirateRender::OriginalTownHlodSourceIdentityCpu77l;
    struct MediumMeshPacketIdentity
    {
        size_t ordinal = std::numeric_limits<size_t>::max();
        std::string sourcePartName;
        std::string sourceMaterialName;
        uint32_t vertexCount = 0, sourceIndexCount = 0, materialIndex = 0;
        uint64_t nameFnv64 = 0, packetFnv64 = 0, materialFnv64 = 0;
    };
    std::shared_ptr<const PirateRender::OriginalTownHlodSourceFamilyCpu77l> originalCpuSource77l;
    std::vector<RenderMesh> meshes;
    std::vector<RenderMesh> farMeshes;
    // Populated only by the successful, source-verified DX11 medium uploader,
    // in exactly meshes order. A metadata-only THLOD cannot populate it.
    std::vector<MediumMeshPacketIdentity> mediumMeshPackets;
    uint64_t verifiedOriginalSourceSignature = 0;
    MediumSourceIdentity mediumSource;
    XMFLOAT3 center{};
    float radius=0,error=0,farError=0;

    const MediumMeshPacketIdentity* FindSelectedMediumPacket(
        const RenderMesh& selected) const noexcept
    {
        if (!verifiedOriginalSourceSignature ||
            !mediumSource.VerifiedSource(verifiedOriginalSourceSignature) ||
            mediumMeshPackets.size() != meshes.size() ||
            !selected.vertexBuffer || !selected.indexBuffer ||
            !selected.authoredSurface)
            return nullptr;
        for (size_t i = 0; i < meshes.size(); ++i)
        {
            const auto& mesh = meshes[i];
            const auto& packet = mediumMeshPackets[i];
            if (packet.ordinal != i || !packet.nameFnv64 ||
                !packet.packetFnv64 || !packet.materialFnv64 ||
                packet.sourcePartName.empty() ||
                packet.vertexCount != mesh.vertexCount ||
                packet.sourceIndexCount != mesh.indexCount ||
                !mesh.authoredSurface ||
                mesh.authoredSurface->sourceName != packet.sourcePartName)
                return nullptr;
            if (mesh.vertexBuffer.Get() == selected.vertexBuffer.Get() &&
                mesh.indexBuffer.Get() == selected.indexBuffer.Get() &&
                mesh.authoredSurface.get() == selected.authoredSurface.get() &&
                mesh.vertexCount == selected.vertexCount &&
                mesh.indexCount == selected.indexCount &&
                mesh.indexFormat == selected.indexFormat &&
                selected.authoredSurface->sourceName == packet.sourcePartName)
                return &packet;
        }
        return nullptr;
    }
};
inline pirate::town::Asset Read(const std::filesystem::path& source,float& error,
    bool distantLevel=false, Model::MediumSourceIdentity* sourceIdentity=nullptr,
    const pirate::town::FrozenNearSourceEvidence* frozenSource=nullptr,uint64_t expectedSourceSignature=0)
{
    return PirateRender::ReadOriginalTownHlodAssetCpu77l(source,error,distantLevel,sourceIdentity,frozenSource,expectedSourceSignature);
}
}

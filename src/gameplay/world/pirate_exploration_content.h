#pragma once
#include "pirate_exploration_content_plan.h"
#include "rendering/scene/pirate_render_formal_exploration_original_object_cpu.h"

// Procedural content uses its own channels; adding decoration never rerolls
// coast, routes, stable sites or progression state. No inventory/reward writes.
inline void BuildExplorationIslandContent(const Island& island,WorldIslandInstance& instance)
{
    const auto plan=PirateExplorationContent::BuildPlan(
        ExplorationDescriptor(island),{island.position.x,island.position.z});
    // Cache only within this island build. Instance copies own the resources;
    // unloading an island does not leave a permanent global prop/GPU cache.
    pirate::town::TextureLibrary textures(g_renderer.device.Get());
    std::map<std::string,std::vector<RenderMesh>> library;
    for(const auto& placement:plan.placements)
    {
        auto found=library.find(placement.assetKey);
        if(found==library.end())
            found=library.emplace(placement.assetKey,LoadAuthoredMeshes(
                placement.sourcePath,nullptr,true,false,nullptr,false,&textures)).first;
        std::size_t partOrdinal=0;
        for(const auto& mesh:found->second)
        {
            if(mesh.collisionBoxes || mesh.terrainTriangles)
                throw std::runtime_error("Exploration unprepared authored loader changed its collision contract.");
            const auto collision=PirateExplorationContent::PartCollisionOriginalCpu(placement,partOrdinal);
            // This is the actual original placement/part value copy. Keep the
            // successful fresh loader pair, all material fields and ownership.
            if(!OriginalRenderMeshPairMatchesFactory(mesh))
                throw std::runtime_error("Exploration placement lost its actual fresh loader VB/IB pair.");
            Object object;object.mesh=PirateRender::CopyOriginalRenderMeshProductCpu(mesh);
            PirateRender::AssignFormalExplorationOriginalObjectCpu63(object,placement);
            if(!collision.boxes.empty())
            {
                std::vector<MeshColliderBox> colliders;
                colliders.reserve(collision.boxes.size());
                for(const auto& box:collision.boxes)
                    colliders.push_back({{box.center[0],box.center[1],box.center[2]},
                        {box.half[0],box.half[1],box.half[2]},
                        box.blocksActors,box.blocksShots,box.trigger});
                object.mesh.collisionBoxes=
                    std::make_shared<const std::vector<MeshColliderBox>>(std::move(colliders));
            }
            if(placement.resourceIndex>=0)
            {
                instance.previewObjects.push_back(std::move(object));
                instance.previewResourceIndices.push_back(placement.resourceIndex);
            }
            else instance.objects.push_back(std::move(object));
            ++partOrdinal;
        }
    }
    instance.rejectedModuleSlotCount+=plan.rejectedModuleSlotCount;
    instance.generatedModuleCount=plan.generatedModuleCount;
}

#pragma once
// Game TU only, at the original CreateEditorAwareRenderMesh definition.
// Complete original editor body and Part3/Part4 weather statement domains;
// only their existing graphics tails are supplied by the actual backend.
namespace PirateSharedWeatherOriginal85etCpu
{
template<class Backend>
typename Backend::Result CreateEditorAwareRenderMesh(Backend& backend,EditorTarget target, const CpuMesh& fallback)
{
    g_editorDefaultPrimitives[static_cast<size_t>(target)] = fallback.editablePrimitives;
    const EditorModel& model = ConstEditorModelFor(target);
    if(target==EditorTarget::Rain) {
        auto prepared=PirateRender::PrepareRenderMeshCpu(model.overridden
            ? MakeEditorPrimitiveMesh(model.primitives) : fallback);
        auto source=PirateRender::CaptureSceneHumanPartGeometryCpu(prepared);
        // Immutable original post-Prepare product retained at the real load/
        // editor rebuild. StateOnly's empty GPU handles are not geometry proof.
        OriginalWeatherRainGeometryStorage80y()=std::move(source);
        return backend.CreatePreparedRenderMesh(std::move(prepared));
    }
    if (target == EditorTarget::HitSpark)
    {
        auto prepared = PirateRender::PrepareRenderMeshCpu(model.overridden
            ? MakeEditorPrimitiveMesh(model.primitives) : fallback);
        g_footActorCueGeometryCpu[static_cast<std::size_t>(PirateRender::WorldFootActorCueKindCpu::HitSpark)] =
            PirateRender::CaptureWorldFootActorCueGeometryCpu(PirateRender::WorldFootActorCueKindCpu::HitSpark,prepared);
        return backend.CreatePreparedRenderMesh(std::move(prepared));
    }
    if(target==EditorTarget::EnemyShip) {
        auto prepared=PirateRender::PrepareRenderMeshCpu(model.overridden ? MakeEditorPrimitiveMesh(model.primitives) : fallback);
        PirateRender::StoreWorldShipSimpleGeometryCpu(PirateRender::WorldShipSimpleMeshCpu::LegacyCaptain,prepared);
        return backend.CreatePreparedRenderMesh(std::move(prepared));
    }
    if (model.overridden)
    {
        return backend.CreateRenderMesh(MakeEditorPrimitiveMesh(model.primitives));
    }
    return backend.CreateRenderMesh(fallback);
}

template<class Backend>
void RebuildSharedWeatherPart3(Backend& backend)
{
    backend.PublishRain(CreateEditorAwareRenderMesh(backend,EditorTarget::Rain, MakeWeatherRainDropMesh()));
    auto ripplePrepared80z=PirateRender::PrepareRenderMeshCpu(MakeWeatherRainRippleMesh());
    OriginalWeatherRainRippleGeometryStorage80z()=PirateRender::CaptureSceneHumanPartGeometryCpu(ripplePrepared80z);
    backend.PublishRainRipple(std::move(ripplePrepared80z));
}

template<class Backend>
void RebuildSharedWeatherPart4(Backend& backend)
{
    for (size_t kind = 0; kind < g_windVisualStrokeMeshes.size(); ++kind)
    {
        // Per-stroke opacity is now instance data.  The static topology retains
        // all local ink variation while only one GPU mesh is built per family.
        auto prepared=PirateRender::PrepareRenderMeshCpu(
            MakeWindVisualStrokeMesh(1.0f, static_cast<WindVisualStrokeKind>(kind)));
        static_assert(static_cast<size_t>(WindVisualStrokeKind::Count)==1);
        OriginalWindVisualGeometryStorage81a()=PirateRender::CaptureSceneHumanPartGeometryCpu(prepared);
        backend.PublishWind(kind,std::move(prepared));
    }
}
}

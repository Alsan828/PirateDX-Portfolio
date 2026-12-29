#pragma once

// The player lantern's original visible Object and optional first-person
// third-person-shadow Object. The owned CPU mesh is the exact editor-selected
// mesh uploaded by DX11. The caller supplies live gameplay positions, yaw and
// editor scale; this source does not cover the captain's other shadow Objects.
#include "rendering/mesh/pirate_render_mesh_cpu_bounds.h"
#include "pirate_render_original_object_scalars_cpu.h"

#include <array>
#include <cmath>
#include <optional>
#include <type_traits>
#include <utility>

namespace PirateRender
{

template<class Mesh>
struct PlayerLanternOriginalGeometryCpu
{
    PreparedRenderMeshCpu<Mesh> mesh;
};

// Matches MakeEditorPrimitiveMesh's ordered sanitize/add traversal. Both
// operations are CPU-only; StateOnly can call this with the same gameplay
// primitive helpers without constructing any RenderMesh or DX11 buffer.
template<class Mesh, class Primitives, class Sanitize, class Add>
inline Mesh BuildPlayerLanternEditorOverrideMeshCpu(
    const Primitives& primitives, Sanitize&& sanitize, Add&& add)
{
    Mesh mesh;
    for (auto primitive : primitives)
    {
        sanitize(primitive);
        add(mesh, primitive);
    }
    return mesh;
}

// The caller first records fallback.editablePrimitives in the game's editor
// defaults, as CreateEditorAwareRenderMesh did, then passes the live editor
// override. An empty override keeps CreateRenderMesh's fallback triangle.
template<class Mesh, class Primitives, class BuildOverride>
inline PlayerLanternOriginalGeometryCpu<std::decay_t<Mesh>>
BuildPlayerLanternOriginalGeometryCpu(
    Mesh&& fallback, bool overridden, const Primitives& primitives,
    BuildOverride&& buildOverride)
{
    using OwnedMesh = std::decay_t<Mesh>;
    OwnedMesh selected = overridden
        ? std::forward<BuildOverride>(buildOverride)(primitives)
        : std::forward<Mesh>(fallback);
    return {PrepareRenderMeshCpu(std::move(selected))};
}

template<class Mesh>
inline std::optional<PlayerLanternOriginalGeometryCpu<Mesh>>&
PlayerLanternOriginalGeometryStorageCpu()
{
    static std::optional<PlayerLanternOriginalGeometryCpu<Mesh>> original;
    return original;
}

struct PlayerLanternOriginalObjectCpu
{
    std::array<float, 3> position{};
    std::array<float, 3> rotation{};
    std::array<float, 3> scale{1.0f, 1.0f, 1.0f};
    RenderMeshLocalBoundsCpu localBounds{};
    bool directionalShadowDisabled = false;
    OriginalObjectMaterializationCpu41 originalObject79n;
};

inline OriginalObjectMaterializationCpu41 CapturePlayerLanternOriginalObjectCpu79n(
    const PlayerLanternOriginalObjectCpu& original)
{
    // AddPlayerLanternObject's actual fresh Object and four literal assignments.
    OriginalObjectScalarsCpu42 scalar;
    scalar.position={original.position[0],original.position[1],original.position[2]};
    scalar.rotation={original.rotation[0],original.rotation[1],original.rotation[2]};
    scalar.scale={original.scale[0],original.scale[1],original.scale[2]};
    scalar.directionalShadowDisabled=original.directionalShadowDisabled;
    return CaptureOriginalObjectMaterializationFromScalarsCpu42(scalar,false,false);
}

struct PlayerLanternOriginalFrameCpu
{
    std::optional<PlayerLanternOriginalObjectCpu> visible;
    std::optional<PlayerLanternOriginalObjectCpu> thirdPersonShadow;
};

// Call only when PlayerHasLantern() is true, at AddPlayerLanternObject's place
// in the scene traversal. `position(false)` is the visible lantern position;
// `position(true)` is evaluated only for a first-person shadow Object. The
// callbacks use the same device-free gameplay helpers as the DX11 producer.
template<class Mesh, class Position, class PlayerYaw, class RenderYaw,
    class EditorScale>
inline PlayerLanternOriginalFrameCpu EmitPlayerLanternOriginalObjectsCpu(
    const PlayerLanternOriginalGeometryCpu<Mesh>& geometry,
    bool firstPerson, bool firstPersonLantern, float timeSeconds,
    float cameraYaw, float cameraPitch,
    Position&& position, PlayerYaw&& playerYaw,
    RenderYaw&& renderYaw, EditorScale&& editorScale)
{
    const auto makeObject = [&](bool shadow, bool firstPersonGeometry)
    {
        PlayerLanternOriginalObjectCpu object;
        object.position = position(shadow);
        const float yaw = firstPersonGeometry ? cameraYaw : playerYaw();
        const float sway = std::sin(timeSeconds * 3.1f +
            object.position[0] * 0.17f + object.position[2] * 0.11f);
        object.rotation = {
            firstPersonGeometry ? cameraPitch * 0.32f - 0.10f :
                0.10f + sway * 0.05f,
            renderYaw(yaw + (firstPersonGeometry ? 0.03f : 0.08f)),
            firstPersonGeometry ? 0.14f : sway * 0.08f};
        object.scale = editorScale(firstPersonGeometry ? 0.34f : 0.24f);
        object.localBounds = geometry.mesh.localBounds;
        return object;
    };

    PlayerLanternOriginalFrameCpu frame;
    frame.visible = makeObject(false, firstPersonLantern);
    frame.visible->directionalShadowDisabled = firstPerson;
    frame.visible->originalObject79n=CapturePlayerLanternOriginalObjectCpu79n(*frame.visible);
    if (firstPerson) {
        frame.thirdPersonShadow = makeObject(true, false);
        frame.thirdPersonShadow->originalObject79n=CapturePlayerLanternOriginalObjectCpu79n(*frame.thirdPersonShadow);
    }
    return frame;
}

} // namespace PirateRender

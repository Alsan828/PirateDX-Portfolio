#pragma once

#include <array>
#include <cstdint>
#include "pirate_render_mesh_packet.h"
#include "pirate_render_authored_material_constants.h"
#include "rendering/scene/pirate_render_world_texture.h"

namespace PirateRender
{
// Values captured at one eligible authored opaque draw in a synchronous run.
// Geometry ordinal names the matching backend-local geometry pin;
// it is only meaningful inside that run. The texture leases retain their
// registry resources, while buffers, views and shaders belong to the backend.
// This is an immediate submission value, not a deferred frame/pass contract.
enum class AuthoredIndexFormat : std::uint8_t { UInt16, UInt32 };
enum class AuthoredVertexVariant : std::uint8_t { Standard, Static, Compact };
// Opaque/SharedSurface are town early-depth shaders; General is the ordinary
// authored world shader used outside that town-only path.
enum class AuthoredPixelVariant : std::uint8_t { Opaque, SharedSurface, General };

struct AuthoredOpaqueDrawPacket
{
    MeshConstants meshConstants{};              // Exact VS/PS b0 bytes.
    AuthoredMaterialConstants materialConstants{}; // Exact authored baseline b4 bytes.
    std::array<WorldTextureRef, 3> textures{};   // Base, normal, ORM leases.
    std::uint32_t indexCount = 0;
    std::uint32_t geometryOrdinal = 0;
    AuthoredIndexFormat indexFormat = AuthoredIndexFormat::UInt16;
    AuthoredVertexVariant vertexVariant = AuthoredVertexVariant::Standard;
    AuthoredPixelVariant pixelVariant = AuthoredPixelVariant::Opaque;
    // The diagnostic pixel-cost probe may bind a DX11 override after baseline
    // capture. That override remains a backend sidecar, not this authored b4.
    bool diagnosticMaterialOverrideRequested = false;
};
}

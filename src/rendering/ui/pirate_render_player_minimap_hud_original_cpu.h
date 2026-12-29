#pragma once
#include "rendering/mesh/pirate_render_mesh_cpu_bounds.h"
#include <array>
#include <cmath>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <vector>

namespace PirateRender
{
inline constexpr float kPlayerHudPiCpu = 3.1415926535f;
inline constexpr std::size_t kPlayerHudStatusMeshCountCpu = 5;
enum class OriginalPlayerHudPaletteCpu : std::uint8_t { Dark, BrassDim, Gold, Crew, Reload, GridDisabled, Enemy };
enum class OriginalPlayerHudIconCpu : std::uint8_t { Health, Stamina, Food, Water, Morale, Grapple };
enum class OriginalPlayerHudImageCpu : std::uint8_t { Player, Enemy, Ally, Shop, StatusRing };
inline constexpr const char* kOriginalPlayerHudStatusPathsCpu[5]{
    "assets/ui/hud_icons/pmesh/health.pmesh", "assets/ui/hud_icons/pmesh/stamina.pmesh",
    "assets/ui/hud_icons/pmesh/food.pmesh", "assets/ui/hud_icons/pmesh/water.pmesh",
    "assets/ui/hud_icons/pmesh/morale.pmesh"};
inline constexpr const wchar_t* kOriginalPlayerHudImagePathsCpu[5]{
    L"assets/ui/menu/minimap_player_v1.png", L"assets/ui/menu/minimap_enemy_v1.png",
    L"assets/ui/menu/minimap_ally_v1.png", L"assets/ui/menu/minimap_shop_v1.png",
    L"assets/ui/menu/ui_status_ring_v1.png"};
inline float OriginalPlayerHudClamp01Cpu(float v) { return std::clamp(v, 0.0f, 1.0f); }
inline DirectX::XMFLOAT4 OriginalPlayerHudColorCpu(OriginalPlayerHudPaletteCpu p)
{
    switch(p) {
    case OriginalPlayerHudPaletteCpu::Dark:return {.012f,.020f,.026f,1};
    case OriginalPlayerHudPaletteCpu::BrassDim:return {.48f,.32f,.12f,1};
    case OriginalPlayerHudPaletteCpu::Gold:return {.96f,.68f,.20f,1};
    case OriginalPlayerHudPaletteCpu::Crew:return {.24f,.60f,.78f,1};
    case OriginalPlayerHudPaletteCpu::Reload:return {.86f,.84f,.74f,1};
    case OriginalPlayerHudPaletteCpu::GridDisabled:return {.024f,.033f,.036f,1};
    case OriginalPlayerHudPaletteCpu::Enemy:return {.90f,.20f,.12f,1};
    default:throw std::runtime_error("Original player HUD palette is invalid.");
    }
}
struct OriginalPlayerHudStatusMeshCpu {
    std::vector<MeshVertex> vertices;
    std::vector<std::uint16_t> indices;
    RenderMeshLocalBoundsCpu bounds{};
};
struct OriginalPlayerHudRasterCpu {
    std::uint32_t width=0,height=0;
    std::vector<unsigned char> bgra;
};
struct OriginalPlayerHudResourcesCpu {
    std::array<OriginalPlayerHudStatusMeshCpu,5> meshes;
    std::array<OriginalPlayerHudRasterCpu,5> images;
    // Filled once by the complete reader before publishing shared<const>.
    // Native upload seals the actual bytes against this signature.
    std::uint64_t contentSignature=0;
};
inline std::uint64_t OriginalPlayerHudResourcesSignatureCpu(const OriginalPlayerHudResourcesCpu& source)
{
    std::uint64_t hash=14695981039346656037ull;
    const auto bytes=[&](const void* p,std::size_t n) {
        const auto* b=static_cast<const unsigned char*>(p);
        for(std::size_t i=0;i<n;++i){hash^=b[i];hash*=1099511628211ull;}
    };
    for(const auto& mesh:source.meshes) {
        if(!MeshUploadSizeFits(mesh.vertices.size(),mesh.indices.size(),MeshIndexFormat::UInt16) ||
            mesh.vertices.size()>=65535 || mesh.indices.size()%3 ||
            mesh.vertices.size()*sizeof(MeshVertex)+mesh.indices.size()*2>1024*1024)
            throw std::runtime_error("Original player HUD requires all five complete real meshes.");
        for(const auto& v:mesh.vertices) {
            const float values[]{v.position.x,v.position.y,v.position.z,v.color.x,v.color.y,v.color.z,v.color.w,
                v.uv.x,v.uv.y,v.flags.x,v.flags.y};
            for(float f:values)if(!std::isfinite(f))throw std::runtime_error("Original player HUD mesh is nonfinite.");
        }
        for(auto i:mesh.indices)if(i>=mesh.vertices.size())throw std::runtime_error("Original player HUD mesh index is invalid.");
        const auto vc=mesh.vertices.size(),ic=mesh.indices.size();
        bytes(&vc,sizeof(vc));bytes(&ic,sizeof(ic));bytes(mesh.vertices.data(),vc*sizeof(MeshVertex));
        bytes(mesh.indices.data(),ic*2);bytes(&mesh.bounds,sizeof(mesh.bounds));
    }
    std::size_t totalImageBytes=0;
    for(const auto& image:source.images) {
        const std::uint64_t size=std::uint64_t(image.width)*image.height*4;
        if(!image.width||!image.height||image.width>16384||image.height>16384||
            size>64u*1024*1024||size!=image.bgra.size()||totalImageBytes>128u*1024*1024-size)
            throw std::runtime_error("Original player HUD requires all five complete BGRA images.");
        totalImageBytes+=static_cast<std::size_t>(size);
        bytes(&image.width,sizeof(image.width));bytes(&image.height,sizeof(image.height));
        bytes(image.bgra.data(),image.bgra.size());
    }
    return hash;
}
struct OriginalPlayerHudDrawCpu {
    enum class Kind : std::uint8_t { Quad, RotatedQuad, Image, StatusMesh };
    Kind kind=Kind::Quad;
    OriginalPlayerHudPaletteCpu palette=OriginalPlayerHudPaletteCpu::Dark;
    OriginalPlayerHudImageCpu image=OriginalPlayerHudImageCpu::Player;
    std::uint32_t meshIndex=0;
    float x=0,y=0,width=0,height=0,angle=0,fade=1;
    bool physicalRotation=false;
};
struct OriginalPlayerMinimapHudFrameCpu {
    bool visible=false;
    std::uint32_t worldSeed=0,width=0,height=0;
    float simulationTime=0,daylightTime=0;
    std::shared_ptr<const OriginalPlayerHudResourcesCpu> resources;
    std::vector<OriginalPlayerHudDrawCpu> draws;
};
inline std::uint64_t OriginalPlayerMinimapHudSignatureCpu(const OriginalPlayerMinimapHudFrameCpu& frame)
{
    if(!frame.worldSeed || !frame.width || !frame.height || !std::isfinite(frame.simulationTime) ||
        !std::isfinite(frame.daylightTime) || frame.draws.size()>8192 ||
        (frame.visible && (!frame.resources || frame.draws.empty())) || (!frame.visible && !frame.draws.empty()))
        throw std::runtime_error("Original player minimap source is incomplete.");
    std::uint64_t hash=14695981039346656037ull;
    const auto bytes=[&](const void* p,std::size_t n) {
        const auto* b=static_cast<const unsigned char*>(p);
        for(std::size_t i=0;i<n;++i){hash^=b[i];hash*=1099511628211ull;}
    };
    const auto value=[&](const auto& v){bytes(&v,sizeof(v));};
    value(frame.visible);value(frame.worldSeed);value(frame.width);value(frame.height);
    value(frame.simulationTime);value(frame.daylightTime);value(frame.draws.size());
    if(frame.resources) {
        if(!frame.resources->contentSignature)throw std::runtime_error("Original player HUD catalog was not sealed.");
        value(frame.resources->contentSignature);
    }
    for(const auto& d:frame.draws) {
        if(!std::isfinite(d.x)||!std::isfinite(d.y)||!std::isfinite(d.width)||!std::isfinite(d.height)||
            !std::isfinite(d.angle)||!std::isfinite(d.fade)||d.width<=0||d.height<=0||d.fade<0||d.fade>1 ||
            static_cast<unsigned>(d.kind)>3 || static_cast<unsigned>(d.image)>4 ||
            static_cast<unsigned>(d.palette)>6 || (d.kind==OriginalPlayerHudDrawCpu::Kind::StatusMesh && d.meshIndex>=5))
            throw std::runtime_error("Original player minimap draw is invalid.");
        value(d.kind);value(d.palette);value(d.image);value(d.meshIndex);value(d.x);value(d.y);
        value(d.width);value(d.height);value(d.angle);value(d.fade);value(d.physicalRotation);
    }
    return hash;
}

// The original six geometric fallbacks, including the intentional sixth
// grapple icon (there are exactly five authored status meshes).
template<class Draw>
void ProduceOriginalPlayerHudFallbackCpu(OriginalPlayerHudIconCpu icon,Draw& draw,float centerX,float centerY,float sizeY)
{
    const float sx=draw.HudXFromY(sizeY),lineY=sizeY*.13f;
    const auto bar=[&](float x,float y,float w,float h,float angle=0.0f) {
        draw.Rotated(OriginalPlayerHudPaletteCpu::Reload,x,y,draw.HudXFromY(w),h,angle);
    };
    switch(icon) {
    case OriginalPlayerHudIconCpu::Health:
        bar(centerX,centerY,sizeY*.72f,lineY);bar(centerX,centerY,lineY,sizeY*.72f);break;
    case OriginalPlayerHudIconCpu::Stamina:
        bar(centerX-sx*.10f,centerY-sizeY*.13f,sizeY*.58f,lineY,-.85f);
        bar(centerX+sx*.10f,centerY+sizeY*.13f,sizeY*.58f,lineY,-.85f);break;
    case OriginalPlayerHudIconCpu::Food:
        bar(centerX-sx*.20f,centerY,lineY,sizeY*.70f);bar(centerX+sx*.16f,centerY+sizeY*.06f,lineY,sizeY*.56f);
        bar(centerX-sx*.30f,centerY-sizeY*.25f,lineY,sizeY*.20f);bar(centerX-sx*.10f,centerY-sizeY*.25f,lineY,sizeY*.20f);break;
    case OriginalPlayerHudIconCpu::Water:bar(centerX,centerY-sizeY*.10f,sizeY*.54f,sizeY*.54f,kPlayerHudPiCpu*.25f);break;
    case OriginalPlayerHudIconCpu::Morale:
        bar(centerX-sx*.22f,centerY,lineY,sizeY*.72f);bar(centerX+sx*.02f,centerY-sizeY*.19f,sizeY*.44f,sizeY*.30f);break;
    case OriginalPlayerHudIconCpu::Grapple:
        bar(centerX-sx*.18f,centerY-sizeY*.17f,sizeY*.46f,lineY,.74f);
        bar(centerX+sx*.04f,centerY+sizeY*.05f,sizeY*.40f,lineY,-.72f);
        bar(centerX+sx*.20f,centerY+sizeY*.22f,sizeY*.28f,lineY,.72f);
        bar(centerX-sx*.31f,centerY-sizeY*.34f,sizeY*.28f,lineY,-.72f);break;
    }
}
template<class Draw>
void ProduceOriginalPlayerHudStatusIconCpu(std::size_t iconIndex,OriginalPlayerHudIconCpu fallback,
    Draw& draw,float centerX,float centerY,float sizeY)
{
    if(iconIndex<kPlayerHudStatusMeshCountCpu && draw.HasStatusMesh(iconIndex))
        draw.StatusMesh(iconIndex,centerX-draw.HudXFromY(sizeY)*.5f,centerY-sizeY*.5f,draw.HudXFromY(sizeY),sizeY);
    else ProduceOriginalPlayerHudFallbackCpu(fallback,draw,centerX,centerY,sizeY);
}
template<class Game,class Draw>
void ProduceOriginalPlayerHudStatusCoreCpu(const Game& game,Draw& draw,std::size_t iconIndex,
    OriginalPlayerHudIconCpu fallback,float centerX,float centerY,float ratio,bool warningFlash)
{
    const float pulse=warningFlash?(.55f+.45f*std::sin(game.State().timeSeconds*18.f)):0.f;
    const auto color=warningFlash && pulse>.48f ? OriginalPlayerHudPaletteCpu::Enemy : OriginalPlayerHudPaletteCpu::Crew;
    const float width=draw.HudXFromY(.041f);
    draw.StatusBadge(iconIndex,fallback,centerX,centerY,warningFlash&&pulse>.48f);
    const float barWidth=width*.67f;
    draw.Quad(OriginalPlayerHudPaletteCpu::Dark,centerX-barWidth*.5f,centerY+.013f,barWidth,.0048f);
    if(ratio>0)draw.Quad(color,centerX-barWidth*.5f,centerY+.013f,barWidth*OriginalPlayerHudClamp01Cpu(ratio),.0048f);

}

// Lifted literally from DrawPlayerTopDownMinimap; only its graphics owner and
// function access changed. Actual IslandWalk retains the original island
// footprint/path queries; Swimming does not enter that island-only branch.
template<class Game, class Draw>
void ProduceOriginalPlayerTopDownMinimapCpu(const Game& game, Draw& draw, float centerY=.838f, bool drawPlainRim=true)
{
    constexpr float centerX = 0.080f;
    constexpr float radiusY = 0.064f;
    const float radiusX = draw.HudXFromY(radiusY);

    // A strip-built disc keeps the radar circular at every aspect ratio without
    // introducing another fullscreen texture or stencil pass.
    constexpr int stripCount = 22;
    for (int strip = 0; strip < stripCount; ++strip)
    {
        const float localY0 = -1.0f + static_cast<float>(strip) * 2.0f / static_cast<float>(stripCount);
        const float localY1 = -1.0f + static_cast<float>(strip + 1) * 2.0f / static_cast<float>(stripCount);
        const float localY = (localY0 + localY1) * 0.5f;
        const float halfWidth = std::sqrt(std::max(0.0f, 1.0f - localY * localY));
        const float height = radiusY * 2.0f / static_cast<float>(stripCount) + 0.0008f;
        draw.Quad(
            OriginalPlayerHudPaletteCpu::Dark,
            centerX - radiusX * halfWidth,
            centerY + radiusY * localY0,
            radiusX * halfWidth * 2.0f,
            height,
            0.90f);
    }
    // Backends without the engraved case keep a geometric rim.
    if (drawPlainRim)
    {
        constexpr int ringSegments = 36;
        for (int segment = 0; segment < ringSegments; ++segment)
        {
            const float angle = (static_cast<float>(segment) + 0.5f) * kPlayerHudPiCpu * 2.0f / static_cast<float>(ringSegments);
            draw.Rotated(
                OriginalPlayerHudPaletteCpu::BrassDim,
                centerX + std::cos(angle) * radiusX,
                centerY + std::sin(angle) * radiusY,
                draw.HudXFromY(0.013f),
                0.001f,
                angle + kPlayerHudPiCpu * 0.5f);
        }
    }
    constexpr float mapRange = 30.0f;
    constexpr float mapInterior = 0.86f;
    const auto mapPoint = [&](float worldX, float worldZ)
    {
        return DirectX::XMFLOAT2{
            centerX + ((worldX - game.State().captainPosition.x) / mapRange) * radiusX * mapInterior,
            centerY - ((worldZ - game.State().captainPosition.z) / mapRange) * radiusY * mapInterior};
    };

    // A coarse orthographic ground pass gives the minimap a real overhead
    // footprint without turning it into a second detailed world renderer.
    if (game.IsWorldIslandWalk())
    {
        const auto& island = game.State().islands[static_cast<size_t>(game.State().activeWorldIslandIndex)];
        constexpr int tileCount = 13;
        constexpr float tileWorldSize = mapRange * 2.0f / static_cast<float>(tileCount);
        const float tileWidth = radiusX * mapInterior * 2.0f / static_cast<float>(tileCount) + draw.HudXFromY(0.0010f);
        const float tileHeight = radiusY * mapInterior * 2.0f / static_cast<float>(tileCount) + 0.0010f;
        for (int row = 0; row < tileCount; ++row)
        {
            for (int column = 0; column < tileCount; ++column)
            {
                const float offsetX = -mapRange + (static_cast<float>(column) + 0.5f) * tileWorldSize;
                const float offsetZ = -mapRange + (static_cast<float>(row) + 0.5f) * tileWorldSize;
                const float normalizedRadius = std::sqrt(offsetX * offsetX + offsetZ * offsetZ) / mapRange;
                if (normalizedRadius > 0.94f)
                {
                    continue;
                }
                const float worldX = game.State().captainPosition.x + offsetX;
                const float worldZ = game.State().captainPosition.z + offsetZ;
                const float localX = worldX - island.position.x;
                const float localZ = worldZ - island.position.z;
                const float localDistance = std::sqrt(localX * localX + localZ * localZ);
                const float walkRadius = game.IslandTerrainWalkRadiusAtAngle(island, std::atan2(localZ, localX));
                if (localDistance > walkRadius)
                {
                    continue;
                }
                const DirectX::XMFLOAT2 point = mapPoint(worldX, worldZ);
                const float path = game.TownPathMaskAtLocal(island, localX, localZ);
                draw.Quad(
                    path > 0.20f ? OriginalPlayerHudPaletteCpu::Gold : OriginalPlayerHudPaletteCpu::Crew,
                    point.x - tileWidth * 0.5f,
                    point.y - tileHeight * 0.5f,
                    tileWidth,
                    tileHeight,
                    path > 0.20f ? 0.20f : 0.10f);
            }
        }
    }

    draw.Quad(OriginalPlayerHudPaletteCpu::GridDisabled, centerX - radiusX * 0.80f, centerY - 0.0007f, radiusX * 1.60f, 0.0014f, 0.30f);
    draw.Quad(OriginalPlayerHudPaletteCpu::GridDisabled, centerX - draw.HudXFromY(0.0007f), centerY - radiusY * 0.80f, draw.HudXFromY(0.0014f), radiusY * 1.60f, 0.30f);

    constexpr size_t kMinimapPlayerMarker = 0;
    constexpr size_t kMinimapEnemyMarker = 1;
    constexpr size_t kMinimapAllyMarker = 2;
    constexpr size_t kMinimapShopMarker = 3;

    // Generated shop markers stay upright; only their position matters.
    for (int shopIndex = 0; shopIndex < game.State().sceneShopCount; ++shopIndex)
    {
        const auto& shop = game.State().sceneShopPositions[static_cast<size_t>(shopIndex)];
        const float dx = shop.x - game.State().captainPosition.x;
        const float dz = shop.z - game.State().captainPosition.z;
        if (std::sqrt(dx * dx + dz * dz) > mapRange * mapInterior)
        {
            continue;
        }
        const DirectX::XMFLOAT2 point = mapPoint(shop.x, shop.z);
        if (draw.HasImage(static_cast<OriginalPlayerHudImageCpu>(kMinimapShopMarker)))
        {
            draw.Image(
                static_cast<OriginalPlayerHudImageCpu>(kMinimapShopMarker),
                point.x,
                point.y,
                draw.HudXFromY(0.026f),
                0.026f,
                0.0f,
                true);
        }
        else
        {
            draw.Quad(OriginalPlayerHudPaletteCpu::Gold, point.x - draw.HudXFromY(0.0060f), point.y - 0.0040f, draw.HudXFromY(0.0120f), 0.0080f);
        }
    }

    for (const auto& unit : game.State().footUnits)
    {
        if (!unit.alive) continue;
        const float dx = unit.position.x - game.State().captainPosition.x;
        const float dz = unit.position.z - game.State().captainPosition.z;
        const float distance = std::sqrt(dx * dx + dz * dz);
        if (distance > mapRange * mapInterior || distance < 0.05f) continue;
        const DirectX::XMFLOAT2 point = mapPoint(unit.position.x, unit.position.z);
        const bool hostile = game.IsHostileToCrew(unit);
        const size_t markerIndex = hostile ? kMinimapEnemyMarker : kMinimapAllyMarker;
        const float markerSize = hostile ? 0.025f : 0.023f;
        if (draw.HasImage(static_cast<OriginalPlayerHudImageCpu>(markerIndex)))
        {
            draw.Image(
                static_cast<OriginalPlayerHudImageCpu>(markerIndex),
                point.x,
                point.y,
                draw.HudXFromY(markerSize),
                markerSize,
                0.0f,
                true);
        }
        else
        {
            const auto fallback = hostile ? OriginalPlayerHudPaletteCpu::Enemy : OriginalPlayerHudPaletteCpu::Crew;
            draw.Quad(fallback, point.x - draw.HudXFromY(0.0070f) * 0.5f, point.y - 0.0035f, draw.HudXFromY(0.0070f), 0.0070f);
        }
    }

    // The minimap arrow represents the player's view direction. Keep it tied
    // to the horizontal camera yaw instead of the character model's current
    // facing, which may lag behind while strafing or looking around.
    const float playerViewYaw = game.State().camera.yaw;
    if (draw.HasImage(static_cast<OriginalPlayerHudImageCpu>(kMinimapPlayerMarker)))
    {
        draw.ImagePhysical(
            static_cast<OriginalPlayerHudImageCpu>(kMinimapPlayerMarker),
            centerX,
            centerY,
            0.034f,
            playerViewYaw,
            true);
    }
    else
    {
        const float playerArrowAngle = playerViewYaw - kPlayerHudPiCpu * 0.5f;
        draw.Rotated(OriginalPlayerHudPaletteCpu::Reload, centerX, centerY, draw.HudXFromY(0.019f), 0.0048f, playerArrowAngle);
    }


    const float health = OriginalPlayerHudClamp01Cpu(static_cast<float>(game.State().playerHealth) / std::max(1.0f, static_cast<float>(game.State().playerMaxHealth)));
    const float stamina = OriginalPlayerHudClamp01Cpu(game.State().stamina / std::max(game.PlayerMaxStamina(), 0.001f));
    const float iconY = centerY - radiusY - 0.030f;
    const float positions[5]{-0.052f, -0.026f, 0.0f, 0.026f, 0.052f};
    const float margin=draw.HudXFromY(.022f);
    const float first=centerX+positions[0]-margin;
    const float last=centerX+(game.HasPlayerGrapple()?.078f:positions[4])+margin;
    draw.StatusStrip(first,iconY-.022f,last-first,.0445f);
    const float values[5]{health, stamina, OriginalPlayerHudClamp01Cpu(game.State().playerHunger), OriginalPlayerHudClamp01Cpu(game.State().playerHydration), game.EffectivePlayerMorale()};
    const OriginalPlayerHudIconCpu fallbacks[5]{OriginalPlayerHudIconCpu::Health, OriginalPlayerHudIconCpu::Stamina, OriginalPlayerHudIconCpu::Food, OriginalPlayerHudIconCpu::Water, OriginalPlayerHudIconCpu::Morale};
    for (size_t index = 0; index < 5; ++index)
    {
        const bool healthDamageFlash = index == 0 && game.State().playerDamageFeedbackTimer > 0.0f;
        const bool staminaFlash = index == 1 && game.State().playerStaminaWarningTimer > 0.0f;
        const bool lowCore = index != 1 && values[index] < (index == 0 ? 0.30f : 0.18f);
        ProduceOriginalPlayerHudStatusCoreCpu(game, draw,index, fallbacks[index], centerX + positions[index], iconY, values[index], healthDamageFlash || staminaFlash || lowCore);
    }
    if (game.HasPlayerGrapple())
    {
        const bool grappleActive = game.State().playerGrappleActive ||
            game.State().playerGrappleFiring ||
            game.State().playerGrappleRetracting;
        const float grappleRecharge = grappleActive
            ? 1.0f
            : (game.State().playerGrappleCooldown > 0.0f
                ? 1.0f - OriginalPlayerHudClamp01Cpu(
                    game.State().playerGrappleCooldown /
                    std::max(game.State().playerGrappleCooldownMax, 0.001f))
                : 1.0f);
        ProduceOriginalPlayerHudStatusCoreCpu(game, draw,
            kPlayerHudStatusMeshCountCpu,
            OriginalPlayerHudIconCpu::Grapple,
            centerX + 0.078f,
            iconY,
            grappleRecharge,
            game.State().playerGrappleCooldownFlashTimer > 0.0f);
    }
}
} // namespace PirateRender

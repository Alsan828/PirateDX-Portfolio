#pragma once
#include "pirate_render_passive_hud_original_cpu.h"
#include <array>
#include <vector>

namespace PirateRender
{
// Both actual original InitializeMenuAssets pointer PNGs, in original enum order.
inline constexpr const wchar_t* kOriginalQuestPointerPathsCpu[2]{
    L"quest_pointer_main_v1.png", L"quest_pointer_side_v1.png"};
struct OriginalQuestPointerRasterCpu
{
    std::uint32_t width=0,height=0;
    std::vector<unsigned char> bgra;
};
struct OriginalQuestPointerResourcesCpu
{
    std::array<OriginalQuestPointerRasterCpu,2> images;
    std::uint64_t contentSignature=0;
};
inline std::uint64_t OriginalQuestPointerResourcesSignatureCpu(const OriginalQuestPointerResourcesCpu& source)
{
    std::uint64_t hash=14695981039346656037ull;
    const auto bytes=[&](const void* data,std::size_t size) {
        const auto* first=static_cast<const unsigned char*>(data);
        for(std::size_t i=0;i<size;++i){hash^=first[i];hash*=1099511628211ull;}
    };
    for(const auto& image:source.images)
    {
        const auto size=std::uint64_t(image.width)*image.height*4;
        if(!image.width||!image.height||image.width>16384||image.height>16384||
            size>64u*1024*1024||size!=image.bgra.size())
            throw std::runtime_error("Original quest pointers require both complete real BGRA images.");
        bytes(&image.width,sizeof(image.width));bytes(&image.height,sizeof(image.height));
        bytes(image.bgra.data(),image.bgra.size());
    }
    return hash;
}

// Literal original DrawQuestDestinationCompass body. Queries are the live
// original functions and const GameState; layout/selection/math/order unchanged.
template<class GameFunctions,class DrawSink>
inline void ProduceOriginalQuestDestinationCompassCpu(GameFunctions& game,DrawSink& draw)
{
    const auto& state=game.State();
    if (state.actionTestArena)
    {
        return;
    }
    const auto hint = game.ResolveCurrentQuestDestination();
    if (!hint.valid)
    {
        return;
    }

    constexpr float top = 0.004f;
    constexpr float width = 0.324f;
    constexpr float centerX = 0.500f;
    constexpr float halfHeadingRange = 75.0f;
    constexpr float horizontalInset = 0.014f;
    const float usableHalfWidth = width * 0.5f - horizontalInset;
    const float radiansToDegrees = 180.0f / game.Pi();
    float cameraHeading = state.camera.yaw * radiansToDegrees;
    cameraHeading = std::fmod(cameraHeading, 360.0f);
    if (cameraHeading < 0.0f)
    {
        cameraHeading += 360.0f;
    }
    const int baseTick = static_cast<int>(std::floor(cameraHeading / 15.0f));
    for (int tickIndex = baseTick - 6; tickIndex <= baseTick + 6; ++tickIndex)
    {
        const float tickHeading = static_cast<float>(tickIndex * 15);
        const float relativeHeading = tickHeading - cameraHeading;
        if (std::abs(relativeHeading) > halfHeadingRange + 0.01f)
        {
            continue;
        }
        const float x = centerX + relativeHeading / halfHeadingRange * usableHalfWidth;
        const int wrappedHeading = (tickIndex * 15 % 360 + 360) % 360;
        const bool major = wrappedHeading % 30 == 0;
        const float tickHeight = major ? 0.013f : 0.007f;
        draw.DrawHudQuad(
            major ? PassiveHudPaletteCpu::Reload : PassiveHudPaletteCpu::BrassDim,
            x - draw.HudXFromY(0.0008f),
            top + 0.029f,
            draw.HudXFromY(0.0016f),
            tickHeight,
            major ? 0.90f : 0.62f);
        if (major)
        {
            char headingText[8]{};
            const char* cardinal = game.CompassCardinalLabel(wrappedHeading);
            if (cardinal)
            {
                std::snprintf(headingText, sizeof(headingText), "%s", cardinal);
            }
            else
            {
                std::snprintf(headingText, sizeof(headingText), "%d", wrappedHeading);
            }
            constexpr float headingSize = 0.00138f;
            draw.DrawHudText(
                x - draw.HudTextWidth(headingText, headingSize) * 0.5f,
                top + 0.003f,
                headingText,
                headingSize,
                PassiveHudPaletteCpu::Reload);
        }
    }

    draw.DrawHudQuad(
        PassiveHudPaletteCpu::Gold,
        centerX - draw.HudXFromY(0.0011f),
        top + 0.004f,
        draw.HudXFromY(0.0022f),
        0.043f,
        0.88f);

    const XMFLOAT3 origin = game.CaptainWorldPosition();
    const float targetYaw = std::atan2(
        hint.position.x - origin.x,
        hint.position.z - origin.z);
    const float relativeTargetRadians = std::atan2(
        std::sin(targetYaw - state.camera.yaw),
        std::cos(targetYaw - state.camera.yaw));
    const float relativeTargetDegrees = relativeTargetRadians * radiansToDegrees;
    const float clampedTargetDegrees = std::clamp(
        relativeTargetDegrees,
        -halfHeadingRange,
        halfHeadingRange);
    const float markerX = centerX +
        clampedTargetDegrees / halfHeadingRange * usableHalfWidth;
    const size_t pointerIndex = static_cast<size_t>(hint.kind);
    const bool pointerTexture = draw.HasPointer(pointerIndex);
    const bool mainQuest = game.IsMainQuest(hint.kind);
    const float pointerSizeY = mainQuest ? 0.031f : 0.028f;
    if (pointerTexture)
    {
        draw.DrawMenuBackgroundLayer(
            pointerIndex,
            markerX,
            top + 0.0455f,
            draw.HudXFromY(pointerSizeY),
            pointerSizeY,
            0.0f,
            true);
    }
    else
    {
        const auto fallbackMesh = mainQuest ? PassiveHudPaletteCpu::Gold : PassiveHudPaletteCpu::Crew;
        draw.DrawHudQuad(
            fallbackMesh,
            markerX - draw.HudXFromY(0.0045f),
            top + 0.0395f,
            draw.HudXFromY(0.0090f),
            0.0090f,
            0.96f);
        draw.DrawHudQuad(
            fallbackMesh,
            markerX - draw.HudXFromY(0.0010f),
            top + 0.047f,
            draw.HudXFromY(0.0020f),
            0.0080f,
            0.92f);
    }

    const float pointerHalfWidth = draw.HudXFromY(pointerSizeY * 0.5f);
    const bool mainQuestAligned = mainQuest &&
        std::abs(markerX - centerX) <= pointerHalfWidth;
    if (mainQuestAligned)
    {
        char distanceText[16]{};
        const int distanceMeters = static_cast<int>(
            game.Length2D(origin, hint.position) + 0.5f);
        std::snprintf(distanceText, sizeof(distanceText), "%dM", std::max(0, distanceMeters));
        constexpr float destinationSize = 0.00159f;
        constexpr float distanceSize = 0.00154f;
        const float labelWidth = draw.HudTextWidth(hint.label, destinationSize);
        const float distanceWidth = draw.HudTextWidth(distanceText, distanceSize);
        const float gap = draw.HudXFromY(0.007f);
        const float textLeft = centerX - (labelWidth + gap + distanceWidth) * 0.5f;
        const float inset=draw.HudXFromY(.009f);
        draw.DrawHudQuad(PassiveHudPaletteCpu::Dark,textLeft-inset,top+.060f,
            labelWidth+gap+distanceWidth+inset*2.f,.026f,.80f);
        draw.DrawHudText(textLeft, top + 0.062f, hint.label, destinationSize, PassiveHudPaletteCpu::Gold);
        draw.DrawHudText(
            textLeft + labelWidth + gap,
            top + 0.062f,
            distanceText,
            distanceSize,
            PassiveHudPaletteCpu::Crew);
    }

}

// Entire original IsWalkMode largeEnemy block; deliberately no new alive,
// radius or alternative target-selection filter. Equal distances keep first.
template<class GameFunctions,class DrawSink>
inline void ProduceOriginalLargeEnemyHudCpu(GameFunctions& game,DrawSink& draw)
{
    const auto& state=game.State();
    const typename GameFunctions::UnitType* largeEnemy = nullptr;
    float largeEnemyDistance = 9999.0f;
    for (const typename GameFunctions::UnitType& unit : state.footUnits)
    {
        if (game.IsHostileToCrew(unit) && game.IsLargeMonsterKind(unit.kind))
        {
            const float distance = game.Length2D(state.captainPosition, unit.position);
            if (!largeEnemy || distance < largeEnemyDistance)
            {
                largeEnemy = &unit;
                largeEnemyDistance = distance;
            }
        }
    }
    if (largeEnemy)
    {
        constexpr float left=.349f, top=.102f, width=.302f;
        draw.DrawHudQuad(PassiveHudPaletteCpu::Dark,left,top,width,.067f,.79f);
        draw.DrawHudQuad(PassiveHudPaletteCpu::BrassDim,left,top,width,.0015f,.84f);
        const char* largeName = game.IsMonsterKind(largeEnemy->kind) ? game.MonsterProfile(largeEnemy->kind).name : "TROLL";
        const float largeNameSize = draw.FitHudTextPixelSize(largeName,.147f,.024f,.00150f,.00078f);
        draw.DrawHudText(left+.010f,top+.007f,largeName,largeNameSize,PassiveHudPaletteCpu::Reload);
        draw.DrawHudBar(PassiveHudPaletteCpu::Enemy,left+.010f,top+.042f,width-.020f,.006f,
            static_cast<float>(std::max(largeEnemy->health, 0)) / static_cast<float>(std::max(largeEnemy->maxHealth, 1)));
        if (static_cast<float>(largeEnemy->health) <= static_cast<float>(std::max(1, largeEnemy->maxHealth)) * 0.30f)
        {
            draw.DrawHudText(left+.164f,top+.011f,"RAGE",.00100f,PassiveHudPaletteCpu::Enemy);
        }
        const float maxPosture = largeEnemy->maxPosture > 0.0f
            ? largeEnemy->maxPosture
            : game.FootUnitPostureCapacity(*largeEnemy);
        const float posture = largeEnemy->posture >= 0.0f ? largeEnemy->posture : maxPosture;
        if (maxPosture > 0.0f && largeEnemyDistance < 9.0f)
        {
            draw.DrawHudBar(PassiveHudPaletteCpu::Gold,left+.010f,top+.054f,width-.020f,.004f,posture/maxPosture);
            if (largeEnemy->staggerTimer > 0.0f && largeEnemy->executionAvailable)
            {
                draw.DrawHudText(left+.215f,top+.011f,"WEAK POINT",.00090f,PassiveHudPaletteCpu::Gold);
            }
        }
    }
}

enum class OriginalQuestLargeSectionCpu : std::uint8_t { Compass, LargeEnemy };
struct OriginalQuestLargeHudDrawCpu : OriginalPassiveHudDrawCpu
{
    bool artwork=false;
    std::uint32_t pointer=0;
    float centerX=0,centerY=0;
};
struct OriginalQuestLargeHudFrameCpu
{
    OriginalQuestLargeSectionCpu section=OriginalQuestLargeSectionCpu::Compass;
    bool visible=false;
    std::uint32_t worldSeed=0,width=0,height=0;
    float simulationTime=0,daylightTime=0,textScale=1,typographyScale=1;
    int language=0,typography=0;
    std::shared_ptr<const OriginalQuestPointerResourcesCpu> resources;
    std::vector<OriginalQuestLargeHudDrawCpu> draws;
};
inline std::uint64_t OriginalQuestLargeHudSignatureCpu(const OriginalQuestLargeHudFrameCpu& frame)
{
    if (!frame.worldSeed || !frame.width || !frame.height || !std::isfinite(frame.simulationTime) ||
        !std::isfinite(frame.daylightTime) || !std::isfinite(frame.textScale) || frame.textScale <= 0 ||
        !std::isfinite(frame.typographyScale) || frame.typographyScale <= 0 || frame.language < 0 || frame.language > 2 ||
        frame.typography < 0 || frame.typography > 3 || frame.draws.size() > 128 || (!frame.visible && !frame.draws.empty()))
        throw std::runtime_error("Original quest/large-enemy HUD source is invalid.");
    if (frame.section != OriginalQuestLargeSectionCpu::Compass && frame.section != OriginalQuestLargeSectionCpu::LargeEnemy)
        throw std::runtime_error("Quest/large-enemy HUD section is invalid.");
    if ((frame.section == OriginalQuestLargeSectionCpu::Compass && (!frame.resources || !frame.resources->contentSignature)) ||
        (frame.section == OriginalQuestLargeSectionCpu::LargeEnemy && frame.resources))
        throw std::runtime_error("Quest/large-enemy HUD borrowed unrelated pointer resources.");
    std::uint64_t hash = 14695981039346656037ull;
    const auto bytes = [&](const void* data, std::size_t size) {
        const auto* first = static_cast<const unsigned char*>(data);
        for (std::size_t i=0; i<size; ++i) { hash ^= first[i]; hash *= 1099511628211ull; }
    };
    const auto value = [&](const auto& item) { bytes(&item, sizeof(item)); };
    value(frame.section); value(frame.resources ? frame.resources->contentSignature : 0ull);
    value(frame.visible); value(frame.worldSeed); value(frame.width); value(frame.height);
    value(frame.simulationTime); value(frame.daylightTime); value(frame.textScale); value(frame.typographyScale);
    value(frame.language); value(frame.typography); value(frame.draws.size());
    for (const auto& draw : frame.draws)
    {
        if (!std::isfinite(draw.left) || !std::isfinite(draw.top) || !std::isfinite(draw.width) || draw.width <= 0 ||
            !std::isfinite(draw.height) || draw.height <= 0 || !std::isfinite(draw.fade) || draw.fade < 0 || draw.fade > 1 ||
            !std::isfinite(draw.color.x) || !std::isfinite(draw.color.y) || !std::isfinite(draw.color.z) || !std::isfinite(draw.color.w))
            throw std::runtime_error("Original quest/large-enemy HUD draw is invalid.");
        value(draw.kind); value(draw.left); value(draw.top); value(draw.width); value(draw.height); value(draw.fade); value(draw.color);
        value(draw.english.size()); bytes(draw.english.data(), draw.english.size());
        value(draw.localized.size()); bytes(draw.localized.data(), draw.localized.size()*sizeof(wchar_t));
        value(draw.artwork); value(draw.pointer); value(draw.centerX); value(draw.centerY);
        if (draw.artwork)
        {
            if (frame.section != OriginalQuestLargeSectionCpu::Compass || !frame.resources || draw.pointer >= 2 ||
                draw.kind != OriginalPassiveHudDrawCpu::Kind::Quad || draw.ink || !draw.english.empty() || !draw.localized.empty() ||
                !std::isfinite(draw.centerX) || !std::isfinite(draw.centerY) || draw.fade != 1.0f)
                throw std::runtime_error("Quest pointer draw lost its original Main/Side source.");
        }
        else if (draw.kind == OriginalPassiveHudDrawCpu::Kind::UnicodeText)
        {
            if (!draw.ink || draw.ink->vertices.empty() || draw.ink->indices.empty() ||
                !std::isfinite(draw.ink->aspect) || draw.ink->aspect <= 0)
                throw std::runtime_error("Original quest/large-enemy HUD lost its actual GDI ink.");
            for (const auto index : draw.ink->indices) if (index >= draw.ink->vertices.size())
                throw std::runtime_error("Original quest/large-enemy HUD ink index is invalid.");
            value(draw.ink->aspect); value(draw.ink->vertices.size()); value(draw.ink->indices.size());
            bytes(draw.ink->vertices.data(), draw.ink->vertices.size()*sizeof(MeshVertex));
            bytes(draw.ink->indices.data(), draw.ink->indices.size()*sizeof(std::uint16_t));
        }
        else if (draw.ink || !draw.localized.empty() ||
            (draw.kind != OriginalPassiveHudDrawCpu::Kind::Quad && draw.kind != OriginalPassiveHudDrawCpu::Kind::BitmapText))
            throw std::runtime_error("Original quest/large-enemy HUD graphics kind is invalid.");
    }
    return hash;
}
}

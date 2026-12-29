#pragma once
#include "pirate_render_ranged_ammo_hud_original_cpu.h"
#include <cstring>
namespace PirateRender
{
enum class OriginalGuideArtworkCpu : std::uint8_t { Panel,Slot,Control };

// Complete original geometric fallback; guide callers use original Reload ink.
template<class DrawSink>
inline void ProduceOriginalGuideFallbackIconCpu(DrawSink& draw,typename DrawSink::IconType icon,
    float centerX,float centerY,float sizeY,PassiveHudPaletteCpu color)
{
    using UiIcon=typename DrawSink::IconType;

    const float sx = draw.HudXFromY(sizeY);
    const float lineY = sizeY * 0.13f;
    const float lineX = draw.HudXFromY(lineY);
    auto bar = [&](float x, float y, float w, float h, float angle = 0.0f)
    {
        draw.DrawHudQuadRotated(color, x, y, draw.HudXFromY(w), h, angle);
    };
    switch (icon)
    {
    case UiIcon::Health:
        bar(centerX, centerY, sizeY * 0.72f, lineY);
        bar(centerX, centerY, lineY, sizeY * 0.72f);
        break;
    case UiIcon::Stamina:
        bar(centerX - sx * 0.10f, centerY - sizeY * 0.13f, sizeY * 0.58f, lineY, -0.85f);
        bar(centerX + sx * 0.10f, centerY + sizeY * 0.13f, sizeY * 0.58f, lineY, -0.85f);
        break;
    case UiIcon::Food:
        bar(centerX - sx * 0.20f, centerY, lineY, sizeY * 0.70f);
        bar(centerX + sx * 0.16f, centerY + sizeY * 0.06f, lineY, sizeY * 0.56f);
        bar(centerX - sx * 0.30f, centerY - sizeY * 0.25f, lineY, sizeY * 0.20f);
        bar(centerX - sx * 0.10f, centerY - sizeY * 0.25f, lineY, sizeY * 0.20f);
        break;
    case UiIcon::Water:
        bar(centerX, centerY - sizeY * 0.10f, sizeY * 0.54f, sizeY * 0.54f, draw.Pi() * 0.25f);
        break;
    case UiIcon::Morale:
        bar(centerX - sx * 0.22f, centerY, lineY, sizeY * 0.72f);
        bar(centerX + sx * 0.02f, centerY - sizeY * 0.19f, sizeY * 0.44f, sizeY * 0.30f);
        break;
    case UiIcon::Move:
        bar(centerX, centerY, sizeY * 0.78f, lineY);
        bar(centerX, centerY, lineY, sizeY * 0.78f);
        bar(centerX - sx * 0.31f, centerY - sizeY * 0.08f, sizeY * 0.25f, lineY, -0.75f);
        bar(centerX + sx * 0.31f, centerY - sizeY * 0.08f, sizeY * 0.25f, lineY, 0.75f);
        break;
    case UiIcon::Attack:
        bar(centerX, centerY, sizeY * 0.82f, lineY, -0.72f);
        bar(centerX - sx * 0.20f, centerY + sizeY * 0.20f, sizeY * 0.42f, lineY, 0.72f);
        break;
    case UiIcon::Guard:
        draw.DrawHudQuad(color, centerX - sx * 0.34f, centerY - sizeY * 0.30f, sx * 0.68f, lineY);
        draw.DrawHudQuad(color, centerX - sx * 0.34f, centerY - sizeY * 0.30f, lineX, sizeY * 0.58f);
        draw.DrawHudQuad(color, centerX + sx * 0.34f - lineX, centerY - sizeY * 0.30f, lineX, sizeY * 0.58f);
        draw.DrawHudQuad(color, centerX - sx * 0.21f, centerY + sizeY * 0.20f, sx * 0.42f, lineY);
        break;
    case UiIcon::Thrust:
        bar(centerX - sx * 0.08f, centerY, sizeY * 0.78f, lineY);
        bar(centerX + sx * 0.31f, centerY, sizeY * 0.30f, lineY, 0.78f);
        bar(centerX + sx * 0.31f, centerY, sizeY * 0.30f, lineY, -0.78f);
        break;
    case UiIcon::Aim:
        draw.DrawHudQuad(color, centerX - sx * 0.36f, centerY - lineY * 0.5f, sx * 0.22f, lineY);
        draw.DrawHudQuad(color, centerX + sx * 0.14f, centerY - lineY * 0.5f, sx * 0.22f, lineY);
        draw.DrawHudQuad(color, centerX - lineX * 0.5f, centerY - sizeY * 0.36f, lineX, sizeY * 0.22f);
        draw.DrawHudQuad(color, centerX - lineX * 0.5f, centerY + sizeY * 0.14f, lineX, sizeY * 0.22f);
        break;
    case UiIcon::Grapple:
        // Open hook with a short rope tail. Keep it geometric so it matches
        // the restrained icon language used by the rest of the HUD.
        bar(centerX - sx * 0.18f, centerY - sizeY * 0.17f, sizeY * 0.46f, lineY, 0.74f);
        bar(centerX + sx * 0.04f, centerY + sizeY * 0.05f, sizeY * 0.40f, lineY, -0.72f);
        bar(centerX + sx * 0.20f, centerY + sizeY * 0.22f, sizeY * 0.28f, lineY, 0.72f);
        bar(centerX - sx * 0.31f, centerY - sizeY * 0.34f, sizeY * 0.28f, lineY, -0.72f);
        break;
    case UiIcon::Inventory:
        draw.DrawHudQuad(color, centerX - sx * 0.34f, centerY - sizeY * 0.24f, sx * 0.68f, sizeY * 0.56f);
        draw.DrawHudQuad(PassiveHudPaletteCpu::Dark, centerX - sx * 0.25f, centerY - sizeY * 0.15f, sx * 0.50f, sizeY * 0.38f);
        draw.DrawHudQuad(color, centerX - sx * 0.16f, centerY - sizeY * 0.38f, sx * 0.32f, lineY);
        break;
    case UiIcon::Map:
        bar(centerX - sx * 0.22f, centerY, lineY, sizeY * 0.70f, -0.18f);
        bar(centerX + sx * 0.22f, centerY, lineY, sizeY * 0.70f, -0.18f);
        bar(centerX, centerY - sizeY * 0.27f, sizeY * 0.54f, lineY, 0.18f);
        bar(centerX, centerY + sizeY * 0.27f, sizeY * 0.54f, lineY, 0.18f);
        break;
    case UiIcon::Strength:
        // Broad crossed bars read as physical force at inventory scale.
        bar(centerX, centerY, sizeY * 0.78f, lineY, -0.72f);
        bar(centerX, centerY, sizeY * 0.78f, lineY, 0.72f);
        draw.DrawHudQuad(color, centerX - sx * 0.42f, centerY - lineY, lineX, lineY * 2.0f);
        draw.DrawHudQuad(color, centerX + sx * 0.42f - lineX, centerY - lineY, lineX, lineY * 2.0f);
        break;
    case UiIcon::Vitality:
        // Compact medical cross; deliberately distinct from the circular HUD heart.
        bar(centerX, centerY, sizeY * 0.76f, lineY);
        bar(centerX, centerY, lineY, sizeY * 0.76f);
        break;
    case UiIcon::Agility:
        // Three forward chevrons communicate speed without requiring text.
        for (int i = -1; i <= 1; ++i)
        {
            const float offset = static_cast<float>(i) * sx * 0.22f;
            bar(centerX + offset, centerY - sizeY * 0.14f, sizeY * 0.34f, lineY, 0.78f);
            bar(centerX + offset, centerY + sizeY * 0.14f, sizeY * 0.34f, lineY, -0.78f);
        }
        break;
    case UiIcon::Cunning:
        // Eye/target hybrid for observation, ranged precision and weak points.
        bar(centerX, centerY - sizeY * 0.17f, sizeY * 0.68f, lineY, 0.42f);
        bar(centerX, centerY + sizeY * 0.17f, sizeY * 0.68f, lineY, -0.42f);
        draw.DrawHudQuad(color, centerX - lineX, centerY - lineY, lineX * 2.0f, lineY * 2.0f);
        break;
    case UiIcon::Luck:
        // Four-point compass star matches the nautical menu icon language.
        bar(centerX, centerY, sizeY * 0.78f, lineY);
        bar(centerX, centerY, lineY, sizeY * 0.78f);
        bar(centerX, centerY, sizeY * 0.58f, lineY * 0.72f, 0.78f);
        bar(centerX, centerY, sizeY * 0.58f, lineY * 0.72f, -0.78f);
        break;
    case UiIcon::Money:
        // Three offset coin edges: readable as a purse/wealth mark while
        // retaining the same chunky ink-stamp geometry as the attributes.
        bar(centerX - sx * 0.07f, centerY - sizeY * 0.22f, sizeY * 0.62f, lineY);
        bar(centerX + sx * 0.03f, centerY, sizeY * 0.70f, lineY);
        bar(centerX - sx * 0.07f, centerY + sizeY * 0.22f, sizeY * 0.62f, lineY);
        bar(centerX - sx * 0.34f, centerY + sizeY * 0.10f, lineY, sizeY * 0.34f);
        bar(centerX + sx * 0.30f, centerY - sizeY * 0.10f, lineY, sizeY * 0.34f);
        break;
    case UiIcon::Charisma:
        // A captain addressing the crew: diamond head, broad shoulders and a
        // small spark. This stays distinct from the luck compass-star glyph.
        bar(centerX - sx * 0.08f, centerY - sizeY * 0.24f, sizeY * 0.24f, sizeY * 0.24f, 0.78f);
        bar(centerX - sx * 0.18f, centerY + sizeY * 0.13f, sizeY * 0.40f, lineY, -0.60f);
        bar(centerX + sx * 0.04f, centerY + sizeY * 0.13f, sizeY * 0.40f, lineY, 0.60f);
        bar(centerX - sx * 0.07f, centerY + sizeY * 0.31f, sizeY * 0.56f, lineY);
        bar(centerX + sx * 0.31f, centerY - sizeY * 0.27f, sizeY * 0.24f, lineY);
        bar(centerX + sx * 0.31f, centerY - sizeY * 0.27f, lineY, sizeY * 0.24f);
        break;
    case UiIcon::Confirm:
        bar(centerX - sx * 0.17f, centerY + sizeY * 0.09f, sizeY * 0.38f, lineY, -0.72f);
        bar(centerX + sx * 0.16f, centerY - sizeY * 0.07f, sizeY * 0.62f, lineY, 0.72f);
        break;
    case UiIcon::Close:
        bar(centerX, centerY, sizeY * 0.76f, lineY, -0.78f);
        bar(centerX, centerY, sizeY * 0.76f, lineY, 0.78f);
        break;
    case UiIcon::Rotate:
        bar(centerX - sx * 0.08f, centerY - sizeY * 0.27f, sizeY * 0.54f, lineY);
        bar(centerX - sx * 0.30f, centerY, lineY, sizeY * 0.54f);
        bar(centerX + sx * 0.22f, centerY - sizeY * 0.17f, sizeY * 0.30f, lineY, 0.78f);
        bar(centerX + sx * 0.22f, centerY - sizeY * 0.17f, sizeY * 0.30f, lineY, -0.78f);
        break;
    }

}

// Complete original atlas selection and original geometric fallback.
template<class DrawSink>
inline void ProduceOriginalGuideIconCpu(DrawSink& draw,typename DrawSink::IconType icon,
    float centerX,float centerY,float sizeY)
{
    using UiIcon=typename DrawSink::IconType;

    int atlasIndex = -1;
    switch (icon)
    {
    case UiIcon::Move: atlasIndex = 0; break;
    case UiIcon::Attack: atlasIndex = 1; break;
    case UiIcon::Aim: atlasIndex = 2; break;
    case UiIcon::Guard: atlasIndex = 3; break;
    case UiIcon::Thrust: atlasIndex = 4; break;
    case UiIcon::Grapple: atlasIndex = 5; break;
    case UiIcon::Inventory: atlasIndex = 6; break;
    case UiIcon::Map: atlasIndex = 7; break;
    default: break;
    }
    if (atlasIndex < 0 || !draw.HasControlArtwork())
    {
        draw.DrawUiIcon(icon, centerX, centerY, sizeY, PassiveHudPaletteCpu::Reload);
        return;
    }

    constexpr float columns = 4.0f;
    constexpr float rows = 2.0f;
    constexpr float insetU = 0.006f;
    constexpr float insetV = 0.010f;
    const int column = atlasIndex % 4;
    const int row = atlasIndex / 4;
    const float u0 = static_cast<float>(column) / columns + insetU;
    const float u1 = static_cast<float>(column + 1) / columns - insetU;
    const float v0 = static_cast<float>(row) / rows + insetV;
    const float v1 = static_cast<float>(row + 1) / rows - insetV;
    draw.ControlArtwork(
        centerX,
        centerY,
        draw.HudXFromY(sizeY),
        sizeY,
        u0,
        v0,
        u1,
        v1);

}

template<class DrawSink>
inline float MeasureOriginalGuideTextWidthCpu(DrawSink& draw,const char* text,float pixelSize)
{
    if (draw.IsThemed())
    {
        return draw.ThemedHudTextWidth(text, pixelSize);
    }
    if (const wchar_t* localized = draw.LocalizedText(text))
    {
        float ems = 0.0f;
        for (const wchar_t* ch = localized; *ch; ++ch)
        {
            ems += *ch <= 0x7fu ? (*ch == L' ' ? 0.42f : 0.62f) : 1.0f;
        }
        return ems * pixelSize * draw.TextScale() * draw.LocalizedTypographyScale() * 7.0f * draw.HudAspectX();
    }
    const int labelLength = static_cast<int>(std::strlen(text));
    if (labelLength <= 0)
    {
        return 0.0f;
    }

    const float pixelWidth = pixelSize * draw.TextScale() * draw.HudAspectX();
    return static_cast<float>(labelLength) * pixelWidth * 6.0f - pixelWidth;
}

// Original DrawHudFrame layout and original art admission at the actual aspect.
// The complete frame path remains here even though original guide key sizes
// never reach its artwork footprint; no texture branch is removed for admission.
template<class DrawSink>
inline void ProduceOriginalGuideHudFrameCpu(DrawSink& draw,PassiveHudPaletteCpu fill,PassiveHudPaletteCpu edge,
    float left,float top,float width,float height,float borderY)
{
    const float borderX=draw.HudXFromY(borderY);
    draw.DrawHudQuad(edge,left,top,width,height);
    draw.DrawHudQuad(fill,left+borderX,top+borderY,
        std::max(0.0f,width-borderX*2.0f),std::max(0.0f,height-borderY*2.0f));
    const bool artFrameSized=height>=0.052f&&width>=draw.HudXFromY(0.090f);
    const bool panelSized=height>=0.105f&&width>=draw.HudXFromY(0.120f);
    const auto family=panelSized?OriginalAmmoArtworkCpu::Panel:OriginalAmmoArtworkCpu::Slot;
    if(artFrameSized&&draw.HasArtwork(family))
    {
        ProduceOriginalAmmoTextureFrameCpu(draw,family,left,top,width,height);
        const float accentInsetY=std::min(0.007f,height*0.14f);
        const float accentInsetX=draw.HudXFromY(accentInsetY);
        draw.DrawHudQuad(edge,left+accentInsetX,top+height-accentInsetY,
            std::max(0.0f,width-accentInsetX*2.0f),std::min(0.0022f,height*0.045f),0.72f);
    }
}

template<class DrawSink>
inline void ProduceOriginalGuideKeyCpu(DrawSink& draw,const char* key,float centerX,float centerY,float sizeY)
{
    if (!key || !key[0]) return;
    const auto drawKeycap = [&](float x, float y, float keySizeY, const char* label)
    {
        const size_t labelLength = label ? std::strlen(label) : 0u;
        const float widthScale = labelLength >= 5u ? 1.95f : (labelLength >= 3u ? 1.55f : (labelLength >= 2u ? 1.28f : 1.0f));
        const float keyWidth = draw.HudXFromY(keySizeY * widthScale);
        const float left = x - keyWidth * 0.5f;
        const float top = y - keySizeY * 0.5f;
        draw.DrawHudFrame(PassiveHudPaletteCpu::Dark, PassiveHudPaletteCpu::BrassDim, left, top, keyWidth, keySizeY, 0.0015f);
        const float textSize = labelLength >= 5u ? 0.00055f : (labelLength >= 2u ? 0.00066f : 0.00082f);
        const float textWidth = draw.HudTextWidth(label, textSize);
        draw.DrawHudText(x - textWidth * 0.5f, y - textSize * 3.5f, label, textSize, PassiveHudPaletteCpu::Reload);
    };

    if (std::strcmp(key, "WASD") == 0)
    {
        const float keySize = sizeY * 0.44f;
        const float stepX = draw.HudXFromY(keySize * 1.06f);
        const float topY = centerY - sizeY * 0.24f;
        const float bottomY = centerY + sizeY * 0.24f;
        drawKeycap(centerX, topY, keySize, "W");
        drawKeycap(centerX - stepX, bottomY, keySize, "A");
        drawKeycap(centerX, bottomY, keySize, "S");
        drawKeycap(centerX + stepX, bottomY, keySize, "D");
        return;
    }

    if (std::strcmp(key, "LMB") == 0 || std::strcmp(key, "RMB") == 0)
    {
        const float mouseWidth = draw.HudXFromY(sizeY * 0.72f);
        const float mouseHeight = sizeY;
        const float left = centerX - mouseWidth * 0.5f;
        const float top = centerY - mouseHeight * 0.5f;
        draw.DrawHudFrame(PassiveHudPaletteCpu::Dark, PassiveHudPaletteCpu::BrassDim, left, top, mouseWidth, mouseHeight, 0.0015f);
        const float insetY = 0.0032f;
        const float insetX = draw.HudXFromY(insetY);
        const bool leftButton = key[0] == 'L';
        draw.DrawHudQuad(
            PassiveHudPaletteCpu::Gold,
            left + insetX + (leftButton ? 0.0f : (mouseWidth - insetX * 2.0f) * 0.5f),
            top + insetY,
            (mouseWidth - insetX * 2.0f) * 0.5f,
            mouseHeight * 0.38f,
            0.86f);
        draw.DrawHudQuad(PassiveHudPaletteCpu::BrassDim, centerX - draw.HudXFromY(0.0008f), top + insetY,
            draw.HudXFromY(0.0016f), mouseHeight * 0.40f, 0.85f);
        draw.DrawHudQuad(PassiveHudPaletteCpu::BrassDim, centerX - draw.HudXFromY(0.0022f), top + mouseHeight * 0.48f,
            draw.HudXFromY(0.0044f), mouseHeight * 0.18f, 0.90f);
        return;
    }

    drawKeycap(centerX, centerY, sizeY * 0.72f, key);
}

template<class GameFunctions,class DrawSink>
inline void ProduceOriginalContextControlGuideCpu(GameFunctions& game,DrawSink& draw,bool cannonActive=false,bool naval=false)
{
    using UiIcon=typename GameFunctions::IconType;
    using WeaponFamily=typename GameFunctions::WeaponFamilyType;
    using ActionArenaPhase=typename GameFunctions::ArenaPhaseType;
    const auto& state=game.CurrentState();

    const bool arenaControlsVisible = state.actionTestArena &&
        (state.actionArenaPhase == ActionArenaPhase::Combat ||
         state.actionArenaPhase == ActionArenaPhase::Preparation);
    if (cannonActive || !game.IsWalkMode() ||
        (state.actionTestArena && !arenaControlsVisible) ||
        (!state.actionTestArena && state.onboarding.elapsedSeconds > 600.0f))
    {
        return;
    }

    struct ControlRow { const char* key; const char* action; UiIcon icon; };
    std::array<ControlRow,6> rows{};
    int count=0;
    rows[count++]={"WASD","MOVE",UiIcon::Move};
    rows[count++]={"LMB","ATTACK",UiIcon::Attack};
    if(game.HasPlayerRanged())rows[count++]={"RMB","AIM",UiIcon::Aim};
    else if(game.HasPlayerMelee())
    {
        const auto family=game.PlayerRenderMeleeFamily();
        const bool thrust=family==WeaponFamily::Long||family==WeaponFamily::LightBlade;
        rows[count++]={"RMB",thrust?"THRUST":"GUARD",thrust?UiIcon::Thrust:UiIcon::Guard};
    }
    if(game.HasPlayerGrapple())rows[count++]={"Q","GRAPPLE",UiIcon::Grapple};
    rows[count++]={"I","INVENTORY",UiIcon::Inventory};
    if(!state.actionTestArena)rows[count++]={"M","MAP",UiIcon::Map};

    constexpr float keySize=.030f,labelSize=.00190f,rowHeight=.039f;
    const float pad=draw.HudXFromY(.012f);
    float keyWidth=0.f,labelWidth=0.f;
    for(int i=0;i<count;++i)
    {
        keyWidth=std::max(keyWidth,draw.ControlKeyWidth(rows[i].key,keySize));
        labelWidth=std::max(labelWidth,draw.HudTextWidth(rows[i].action,labelSize));
    }
    const float iconWidth=draw.HudXFromY(.036f),width=keyWidth+labelWidth+pad*4.f+iconWidth;
    const float left=naval?.018f:.975f-width,top=naval?.365f:.133f;
    draw.GuidePlate(left,top,width,.016f+float(count)*rowHeight);
    for(int i=0;i<count;++i)
    {
        const float y=top+.008f+float(i)*rowHeight;
        draw.ActionMark(rows[i].icon,left+pad+iconWidth*.42f,y+rowHeight*.50f,.039f);
        draw.DrawControlKeyIcon(rows[i].key,left+iconWidth+2.f*pad+keyWidth*.5f,y+rowHeight*.5f,keySize);
        draw.DrawHudText(left+iconWidth+3.f*pad+keyWidth,y+.003f,rows[i].action,labelSize,PassiveHudPaletteCpu::Reload);
    }

}

struct OriginalGuideHudDrawCpu : OriginalPassiveHudDrawCpu
{
    bool artwork=false,rotated=false;
    OriginalGuideArtworkCpu family=OriginalGuideArtworkCpu::Panel;
    float centerX=0,centerY=0,angle=0,u0=0,v0=0,u1=1,v1=1;
};
struct OriginalGuideHudFrameCpu
{
    bool visible=false;
    std::uint32_t worldSeed=0,width=0,height=0;
    float simulationTime=0,daylightTime=0,textScale=1,typographyScale=1;
    int language=0,typography=0;
    unsigned artworkMask=0;
    std::vector<OriginalGuideHudDrawCpu> draws;
};
inline std::uint64_t OriginalGuideHudSignatureCpu(const OriginalGuideHudFrameCpu& frame)
{
    // Full original guide graphics: dynamic rows, original atlas/fallback, keycaps,
    // GDI or bitmap ink, original non-Debug-filtered rotated quad matrices.
    if(!frame.worldSeed||!frame.width||!frame.height||!std::isfinite(frame.simulationTime)||
        !std::isfinite(frame.daylightTime)||!std::isfinite(frame.textScale)||frame.textScale<=0||
        !std::isfinite(frame.typographyScale)||frame.typographyScale<=0||frame.language<0||frame.language>2||
        frame.typography<0||frame.typography>3||frame.artworkMask>7||frame.draws.size()>128||(!frame.visible&&!frame.draws.empty()))
        throw std::runtime_error("Original control guide HUD source is invalid.");
    std::uint64_t hash=14695981039346656037ull;
    const auto bytes=[&](const void* data,std::size_t size){
        const auto* first=static_cast<const unsigned char*>(data);
        for(std::size_t i=0;i<size;++i){hash^=first[i];hash*=1099511628211ull;}
    };
    const auto value=[&](const auto& item){bytes(&item,sizeof(item));};
    value(frame.visible);value(frame.worldSeed);value(frame.width);value(frame.height);
    value(frame.simulationTime);value(frame.daylightTime);value(frame.textScale);value(frame.typographyScale);
    value(frame.language);value(frame.typography);value(frame.artworkMask);value(frame.draws.size());
    for(const auto& draw:frame.draws)
    {
        const bool quad=draw.kind==OriginalPassiveHudDrawCpu::Kind::Quad;
        if(!std::isfinite(draw.left)||!std::isfinite(draw.top)||!std::isfinite(draw.width)||draw.width<0||
            !std::isfinite(draw.height)||draw.height<0||(!quad&&(draw.width<=0||draw.height<=0))||
            !std::isfinite(draw.fade)||draw.fade<0||draw.fade>1||!std::isfinite(draw.color.x)||
            !std::isfinite(draw.color.y)||!std::isfinite(draw.color.z)||!std::isfinite(draw.color.w))
            throw std::runtime_error("Original control guide HUD draw is invalid.");
        if(draw.artwork&&(!quad||static_cast<unsigned>(draw.family)>2||draw.width<=0||draw.height<=0||
            !std::isfinite(draw.centerX)||!std::isfinite(draw.centerY)||
            !std::isfinite(draw.u0)||!std::isfinite(draw.v0)||!std::isfinite(draw.u1)||!std::isfinite(draw.v1)||
            draw.u0<0||draw.v0<0||draw.u1>1||draw.v1>1||draw.u0>=draw.u1||draw.v0>=draw.v1||
            !(frame.artworkMask&(1u<<static_cast<unsigned>(draw.family)))))
            throw std::runtime_error("Original control guide artwork has no actual admitted family.");
        if(!std::isfinite(draw.angle)||(draw.rotated&&(!quad||draw.artwork||draw.width<=0||draw.height<=0||
            !std::isfinite(draw.centerX)||!std::isfinite(draw.centerY))))
            throw std::runtime_error("Original control guide rotated ink quad is invalid.");
        value(draw.artwork);value(draw.rotated);value(draw.family);value(draw.centerX);value(draw.centerY);value(draw.angle);
        value(draw.u0);value(draw.v0);value(draw.u1);value(draw.v1);
        value(draw.kind);value(draw.left);value(draw.top);value(draw.width);value(draw.height);value(draw.fade);value(draw.color);
        value(draw.english.size());bytes(draw.english.data(),draw.english.size());
        value(draw.localized.size());bytes(draw.localized.data(),draw.localized.size()*sizeof(wchar_t));
        if(draw.kind==OriginalPassiveHudDrawCpu::Kind::UnicodeText)
        {
            if(!draw.ink||draw.ink->vertices.empty()||draw.ink->indices.empty()||
                !std::isfinite(draw.ink->aspect)||draw.ink->aspect<=0)
                throw std::runtime_error("Original control guide HUD lost its actual GDI ink.");
            for(const auto index:draw.ink->indices)if(index>=draw.ink->vertices.size())
                throw std::runtime_error("Original control guide HUD ink index is invalid.");
            value(draw.ink->aspect);value(draw.ink->vertices.size());value(draw.ink->indices.size());
            bytes(draw.ink->vertices.data(),draw.ink->vertices.size()*sizeof(MeshVertex));
            bytes(draw.ink->indices.data(),draw.ink->indices.size()*sizeof(std::uint16_t));
        }
        else if(draw.ink||!draw.localized.empty()||(!quad&&draw.kind!=OriginalPassiveHudDrawCpu::Kind::BitmapText))
            throw std::runtime_error("Original control guide HUD graphics kind is invalid.");
    }
    return hash;
}
}

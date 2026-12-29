#pragma once
#include "pirate_render_ranged_ammo_hud_original_cpu.h"
#include "rendering/scene/pirate_render_scene_human_original_cpu.h"
#include "pirate_render_player_minimap_hud_original_cpu.h"
namespace PirateRender
{
enum class OriginalHeldPaletteCpu : std::uint8_t { Dark,Gold,Reload,Enemy,KeyActive,Panel,GridDisabled,RarityCommon,RarityUncommon,RarityRare,RarityEpic };
enum class OriginalHeldArtworkCpu : std::uint8_t { Panel,Slot,GangToken };
inline DirectX::XMFLOAT4 OriginalHeldColorCpu(OriginalHeldPaletteCpu p,bool unicode)
{
    switch(p) {
    case OriginalHeldPaletteCpu::Dark:return OriginalPassiveHudColorCpu(PassiveHudPaletteCpu::Dark,unicode);
    case OriginalHeldPaletteCpu::Gold:return OriginalPassiveHudColorCpu(PassiveHudPaletteCpu::Gold,unicode);
    case OriginalHeldPaletteCpu::Reload:return OriginalPassiveHudColorCpu(PassiveHudPaletteCpu::Reload,unicode);
    case OriginalHeldPaletteCpu::Enemy:return OriginalPassiveHudColorCpu(PassiveHudPaletteCpu::Enemy,unicode);
    default:break;
    }
    if(unicode)return {.88f,.86f,.76f,1};
    switch(p) {
    case OriginalHeldPaletteCpu::KeyActive:return {1,.72f,.24f,1};
    case OriginalHeldPaletteCpu::Panel:return {.035f,.055f,.064f,1};
    case OriginalHeldPaletteCpu::GridDisabled:return {.024f,.033f,.036f,1};
    case OriginalHeldPaletteCpu::RarityCommon:return {.58f,.62f,.62f,1};
    case OriginalHeldPaletteCpu::RarityUncommon:return {.22f,.72f,.38f,1};
    case OriginalHeldPaletteCpu::RarityRare:return {.20f,.48f,.94f,1};
    case OriginalHeldPaletteCpu::RarityEpic:return {.68f,.32f,.92f,1};
    default:throw std::runtime_error("Invalid original held-item palette.");
    }
}
struct OriginalHeldResourcesCpu
{
    // Actual shared ResolveSceneItemIconOriginalCpu reader results. Item 79 is
    // an observed missing PMESH, not an empty authored icon or a fake pair.
    std::array<std::shared_ptr<const SceneHumanPartGeometryCpu>,80> icons{};
    std::array<bool,80> observed{};
    OriginalPlayerHudRasterCpu gangToken;
    std::uint64_t contentSignature=0;
};
inline std::uint64_t OriginalHeldResourcesSignatureCpu(const OriginalHeldResourcesCpu& source)
{
    std::uint64_t hash=14695981039346656037ull;
    for(std::size_t i=0;i<80;++i) {
        const auto& p=source.icons[i];const bool present=bool(p);
        if(!source.observed[i]||present!=(i<79))throw std::runtime_error("Original held icon reader set changed its actual 79/absent identity.");
        SceneHumanHashBytesCpu(hash,&i,sizeof(i));SceneHumanHashBytesCpu(hash,&present,sizeof(present));
        if(!p)continue;
        if(!MeshUploadSizeFits(p->vertices.size(),p->indices.size(),MeshIndexFormat::UInt16)||p->indices.size()%3||
            p->vertices.size()*sizeof(MeshVertex)+p->indices.size()*2>256u*1024u)
            throw std::runtime_error("Original held icon source is partial or oversized.");
        for(const auto& v:p->vertices)
            for(float f:{v.position.x,v.position.y,v.position.z,v.color.x,v.color.y,v.color.z,v.color.w,
                v.uv.x,v.uv.y,v.flags.x,v.flags.y})
                if(!std::isfinite(f))throw std::runtime_error("Original held icon vertex is invalid.");
        for(auto index:p->indices)if(index>=p->vertices.size())throw std::runtime_error("Original held icon index is invalid.");
        std::uint64_t part=14695981039346656037ull;
        SceneHumanHashBytesCpu(part,p->vertices.data(),p->vertices.size()*sizeof(MeshVertex));
        SceneHumanHashBytesCpu(part,p->indices.data(),p->indices.size()*2);
        for(float f:{p->localBounds.center.x,p->localBounds.center.y,p->localBounds.center.z,
            p->localBounds.minY,p->localBounds.maxY,p->localBounds.radius}) {
            if(!std::isfinite(f))throw std::runtime_error("Original held icon bounds are invalid.");
            SceneHumanHashBytesCpu(part,&f,sizeof(f));
        }
        if((part?part:1)!=p->contentHash)throw std::runtime_error("Original held icon bytes changed after the actual reader.");
        SceneHumanHashBytesCpu(hash,&p->contentHash,sizeof(p->contentHash));
    }
    const auto& image=source.gangToken;const std::uint64_t bytes=std::uint64_t(image.width)*image.height*4;
    if(!image.width||!image.height||image.width>16384||image.height>16384||bytes!=image.bgra.size()||bytes>64u*1024u*1024u)
        throw std::runtime_error("Original gang-token artwork is incomplete.");
    SceneHumanHashBytesCpu(hash,&image.width,sizeof(image.width));SceneHumanHashBytesCpu(hash,&image.height,sizeof(image.height));
    SceneHumanHashBytesCpu(hash,image.bgra.data(),image.bgra.size());
    return hash?hash:1;
}
template<class GameFunctions>
inline OriginalHeldPaletteCpu OriginalHeldRarityPaletteCpu(const GameFunctions& game,int itemIndex)
{
    if (!game.IsValidItemIndex(itemIndex)) return OriginalHeldPaletteCpu::GridDisabled;
    switch (std::clamp(game.Item(itemIndex).tier, 1, 4))
    {
    case 2: return OriginalHeldPaletteCpu::RarityUncommon;
    case 3: return OriginalHeldPaletteCpu::RarityRare;
    case 4: return OriginalHeldPaletteCpu::RarityEpic;
    default: return OriginalHeldPaletteCpu::RarityCommon;
    }
}

// Original DrawHudFrame layout and original art admission at the actual aspect.
// This function is shared by both held-item sinks; other DX11 callers stay on
// their original unchanged function and native full menus remain incomplete.
template<class DrawSink>
inline void ProduceOriginalHeldHudFrameCpu(DrawSink& draw,OriginalHeldPaletteCpu fill,OriginalHeldPaletteCpu edge,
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

template<class GameFunctions,class DrawSink>
inline void ProduceOriginalHeldItemGlyphCpu(const GameFunctions& game,DrawSink& draw,int itemIndex,
    float left,float top,float width,float height,bool selected)
{
    if (!game.IsValidItemIndex(itemIndex))
    {
        draw.DrawHudText(left + width * 0.35f, top + height * 0.32f, "-", 0.0020f, selected ? OriginalHeldPaletteCpu::Gold : OriginalHeldPaletteCpu::Enemy);
        return;
    }

    if (itemIndex == game.GangTokenItemIndex() && draw.HasGangTokenArtwork())
    {
        const float fittedHeight = std::min(height, width / std::max(draw.HudAspectX(), 0.0001f));
        const float fittedWidth = draw.HudXFromY(fittedHeight);
        draw.GangTokenArtwork(
            left + width * 0.5f,
            top + height * 0.5f,
            fittedWidth,
            fittedHeight);
        return;
    }

    if (draw.HasItemIconMesh(itemIndex))
    {
        // Presentation icons are authored on a square 24x24 canvas.  Fit that
        // square inside the requested rectangle in physical screen pixels;
        // drawing it directly at width x height stretches blades, guns and
        // bows whenever a caller uses a wide inspector or a tall card.
        const float fittedHeight = std::min(height, width / std::max(draw.HudAspectX(), 0.0001f));
        const float fittedWidth = draw.HudXFromY(fittedHeight);
        draw.ItemIconMesh(
            itemIndex,
            left + (width - fittedWidth) * 0.5f,
            top + (height - fittedHeight) * 0.5f,
            fittedWidth,
            fittedHeight);
        return;
    }

    // Never silently resurrect the legacy geometric placeholder set. A broken
    // asset is deliberately obvious during development and cannot be mistaken
    // for the finished ammunition, supply, clothing, or trade-good artwork.
    draw.DrawHudFrame(
        OriginalHeldPaletteCpu::Dark,
        selected ? OriginalHeldPaletteCpu::Gold : OriginalHeldPaletteCpu::Enemy,
        left,
        top,
        width,
        height,
        0.0020f);
    draw.DrawHudText(
        left + width * 0.40f,
        top + height * 0.31f,
        "?",
        0.0018f,
        selected ? OriginalHeldPaletteCpu::Gold : OriginalHeldPaletteCpu::Enemy);
}

template<class GameFunctions>
inline bool OriginalHeldBarAdmittedCpu(const GameFunctions& game)
{
    const auto& state=game.CurrentState();
    return !((!game.IsWalkMode())||(state.inventoryOpen)||(state.pauseMenuOpen)||(state.shopOpen)||(state.saveMenuOpen));
}
// The complete original graphics body after Sanitize. This same read-only body
// is used for Close-before-submit recapture; it cannot invoke Sanitize.
template<class GameFunctions,class DrawSink>
inline void ProduceOriginalHeldItemBarGraphicsCpu(const GameFunctions& game,DrawSink& draw)
{
    using HeldItemSlot=typename GameFunctions::HeldSlotType;
    using HeldItemSlotKind=typename GameFunctions::HeldSlotKindType;
    using ItemKind=typename GameFunctions::ItemKindType;
    const auto& state=game.CurrentState();
    const float slotHeight = 0.068f;
    const float slotWidth = draw.HudXFromY(slotHeight);
    const float gap = draw.HudXFromY(.004f);
    const int heldSlotCount = game.PlayerHeldItemSlotCount();
    const float totalWidth = slotWidth * static_cast<float>(heldSlotCount) + gap * static_cast<float>(heldSlotCount - 1);
    const float left = 0.500f - totalWidth * 0.5f;
    const float top = 0.905f;

    for (int i = 0; i < heldSlotCount; ++i)
    {
        const HeldItemSlot& slot = state.heldItemSlots[static_cast<size_t>(i)];
        const bool selected = i == state.heldItemSlot;
        const float x = left + static_cast<float>(i) * (slotWidth + gap);
        const int heldItemIndex = game.HeldItemIndex(slot);
        const OriginalHeldPaletteCpu& quickBorder = selected ? OriginalHeldPaletteCpu::KeyActive : (game.IsValidItemIndex(heldItemIndex) ? game.ItemRarityBorderMesh(heldItemIndex) : OriginalHeldPaletteCpu::Reload);
        draw.QuickSlot(x,top,slotWidth,slotHeight,selected);
        const float marker=slotWidth*(selected?.66f:.21f);
        draw.DrawHudQuad(quickBorder,x+(slotWidth-marker)*.5f,top+slotHeight-.006f,marker,
            selected?.0032f:.0019f,selected?1.f:.64f);

        const float iconInsetY = 0.010f;
        const float iconInsetX = draw.HudXFromY(iconInsetY);
        if (slot.kind == HeldItemSlotKind::InventoryItem || slot.kind == HeldItemSlotKind::EquippedItem)
        {
            draw.DrawItemIconGlyph(heldItemIndex, x + iconInsetX, top + iconInsetY, slotWidth - iconInsetX * 2.0f, slotHeight - iconInsetY * 1.8f, selected);
            if (game.ItemIconShowsChargeCount(heldItemIndex))
            {
                char countText[8]{};
                std::snprintf(countText, sizeof(countText), "%d", game.HeldItemIconChargeCount(slot, heldItemIndex));
                draw.DrawHudText(
                    x + slotWidth - draw.HudXFromY(0.023f),
                    top + slotHeight - 0.024f,
                    countText,
                    0.00165f,
                    selected ? OriginalHeldPaletteCpu::Gold : OriginalHeldPaletteCpu::Reload);
            }
            if (selected && game.HeldInventoryItemKind(slot) == ItemKind::Ranged && state.playerReload > 0.0f)
            {
                const float reloadProgress = game.PlayerRangedReloadProgress();
                const float meterLeft = x + draw.HudXFromY(0.007f);
                const float meterTop = top + slotHeight - 0.008f;
                const float meterWidth = slotWidth - draw.HudXFromY(0.014f);
                draw.DrawHudQuad(OriginalHeldPaletteCpu::Reload, meterLeft, meterTop, meterWidth, 0.0040f);
                draw.DrawHudQuad(OriginalHeldPaletteCpu::Gold, meterLeft, meterTop, meterWidth * reloadProgress, 0.0040f);
            }
        }
        // The digit is the real number-row binding. It also identifies an empty slot.
        char key[8]{};
        std::snprintf(key,sizeof(key),"%d",i+1);
        if(i<9)draw.DrawHudText(x+draw.HudXFromY(.0055f),top+.002f,key,.00147f,
            selected?OriginalHeldPaletteCpu::Gold:OriginalHeldPaletteCpu::Reload);
    }
}
// The sole original once-render transaction, before the graphics body.
template<class GameFunctions,class DrawSink>
inline void ProduceOriginalHeldItemBarCpu(GameFunctions& game,DrawSink& draw)
{
    if(!OriginalHeldBarAdmittedCpu(game))return;
    game.SanitizeHeldItemSlots();
    ProduceOriginalHeldItemBarGraphicsCpu(game,draw);
}

struct OriginalHeldHudDrawCpu : OriginalPassiveHudDrawCpu
{
    bool artwork=false;
    OriginalHeldArtworkCpu family=OriginalHeldArtworkCpu::Panel;
    float centerX=0,centerY=0,u0=0,v0=0,u1=1,v1=1;
    std::uint32_t itemMesh=UINT32_MAX;
};
struct OriginalHeldHudFrameCpu
{
    bool visible=false;
    std::uint32_t worldSeed=0,width=0,height=0;
    float simulationTime=0,daylightTime=0,textScale=1,typographyScale=1;
    int language=0,typography=0;
    unsigned artworkMask=0;
    std::shared_ptr<const OriginalHeldResourcesCpu> resources;
    std::vector<OriginalHeldHudDrawCpu> draws;
};
inline std::uint64_t OriginalHeldHudSignatureCpu(const OriginalHeldHudFrameCpu& frame)
{
    // Full original held graphics: authored glyphs, tier/frame art, actual ink and reload bar.
    if(!frame.worldSeed||!frame.width||!frame.height||!std::isfinite(frame.simulationTime)||
        !std::isfinite(frame.daylightTime)||!std::isfinite(frame.textScale)||frame.textScale<=0||
        !std::isfinite(frame.typographyScale)||frame.typographyScale<=0||frame.language<0||frame.language>2||
        frame.typography<0||frame.typography>3||frame.artworkMask>7||frame.draws.size()>256||(!frame.visible&&!frame.draws.empty()))
        throw std::runtime_error("Original held-item HUD source is invalid.");
    std::uint64_t hash=14695981039346656037ull;
    const auto bytes=[&](const void* data,std::size_t size){
        const auto* first=static_cast<const unsigned char*>(data);
        for(std::size_t i=0;i<size;++i){hash^=first[i];hash*=1099511628211ull;}
    };
    const auto value=[&](const auto& item){bytes(&item,sizeof(item));};
    if(!frame.resources||!frame.resources->contentSignature)throw std::runtime_error("Held HUD has no complete original resource source.");
    value(frame.resources->contentSignature);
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
            throw std::runtime_error("Original held-item HUD draw is invalid.");
        if(draw.artwork&&(!quad||static_cast<unsigned>(draw.family)>2||draw.width<=0||draw.height<=0||
            !std::isfinite(draw.centerX)||!std::isfinite(draw.centerY)||
            !std::isfinite(draw.u0)||!std::isfinite(draw.v0)||!std::isfinite(draw.u1)||!std::isfinite(draw.v1)||
            draw.u0<0||draw.v0<0||draw.u1>1||draw.v1>1||draw.u0>=draw.u1||draw.v0>=draw.v1||
            !(frame.artworkMask&(1u<<static_cast<unsigned>(draw.family)))))
            throw std::runtime_error("Original held-item artwork has no actual admitted family.");
        if(draw.itemMesh!=UINT32_MAX&&(!quad||draw.artwork||draw.itemMesh>=80||
            !frame.resources->icons[draw.itemMesh]||draw.width<=0||draw.height<=0))
            throw std::runtime_error("Held item mesh draw lost its real original source.");
        value(draw.itemMesh);value(draw.artwork);value(draw.family);value(draw.centerX);value(draw.centerY);
        value(draw.u0);value(draw.v0);value(draw.u1);value(draw.v1);
        value(draw.kind);value(draw.left);value(draw.top);value(draw.width);value(draw.height);value(draw.fade);value(draw.color);
        value(draw.english.size());bytes(draw.english.data(),draw.english.size());
        value(draw.localized.size());bytes(draw.localized.data(),draw.localized.size()*sizeof(wchar_t));
        if(draw.kind==OriginalPassiveHudDrawCpu::Kind::UnicodeText)
        {
            if(!draw.ink||draw.ink->vertices.empty()||draw.ink->indices.empty()||
                !std::isfinite(draw.ink->aspect)||draw.ink->aspect<=0)
                throw std::runtime_error("Original held-item HUD lost its actual GDI ink.");
            for(const auto index:draw.ink->indices)if(index>=draw.ink->vertices.size())
                throw std::runtime_error("Original held-item HUD ink index is invalid.");
            value(draw.ink->aspect);value(draw.ink->vertices.size());value(draw.ink->indices.size());
            bytes(draw.ink->vertices.data(),draw.ink->vertices.size()*sizeof(MeshVertex));
            bytes(draw.ink->indices.data(),draw.ink->indices.size()*sizeof(std::uint16_t));
        }
        else if(draw.ink||!draw.localized.empty()||(!quad&&draw.kind!=OriginalPassiveHudDrawCpu::Kind::BitmapText))
            throw std::runtime_error("Original held-item HUD graphics kind is invalid.");
    }
    return hash;
}
}

#pragma once
#include "pirate_voyage_folio_cpu.h"
#include "pirate_render_held_item_hud_original_cpu.h"
#include "pirate_render_control_guide_hud_original_cpu.h"
#include "pirate_render_gameplay_hud_hierarchy_cpu.h"
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <iterator>
namespace PirateRender
{
// Literal palettes from the original shop. The first eleven entries preserve
// the shared real presentation-glyph helper, not its inventory-art identity.
enum class OriginalShopPaletteCpu : std::uint8_t {
 Dark,Gold,Reload,Enemy,KeyActive,Panel,GridDisabled,RarityCommon,RarityUncommon,RarityRare,RarityEpic,
 Crew,BrassDim,Raised,GridCell,Fade
};
inline DirectX::XMFLOAT4 OriginalShopColorCpu(OriginalShopPaletteCpu p,bool unicode)
{
    if(static_cast<unsigned>(p)<=static_cast<unsigned>(OriginalShopPaletteCpu::RarityEpic))
        return OriginalHeldColorCpu(static_cast<OriginalHeldPaletteCpu>(p),unicode);
    switch(p) {
    case OriginalShopPaletteCpu::Crew:return OriginalPassiveHudColorCpu(PassiveHudPaletteCpu::Crew,unicode);
    case OriginalShopPaletteCpu::BrassDim:return OriginalPassiveHudColorCpu(PassiveHudPaletteCpu::BrassDim,unicode);
    default:break;
    }
    if(unicode)return {.88f,.86f,.76f,1};
    switch(p) {
    case OriginalShopPaletteCpu::Raised:return {.060f,.086f,.096f,1};
    case OriginalShopPaletteCpu::GridCell:return {.082f,.108f,.112f,1};
    case OriginalShopPaletteCpu::Fade:return {0,0,0,1};
    default:throw std::runtime_error("Original shop palette is invalid.");
    }
}
template<class GameFunctions>
inline OriginalShopPaletteCpu OriginalShopRarityPaletteCpu(const GameFunctions& game,int item)
{ return static_cast<OriginalShopPaletteCpu>(OriginalHeldRarityPaletteCpu(game,item)); }

// Storage selection and drop previews share the square footprint used by hit testing.
template<class Draw, class Palette>
void DrawItemGridFrame(Draw& draw,Palette fill,Palette edge,float x,float y,float w,float h,float stroke)
{
    const float sx=draw.HudXFromY(stroke);
    draw.DrawHudQuad(edge,x,y,w,h,.83f);
    draw.DrawHudQuad(fill,x+sx,y+stroke,w-2.f*sx,h-2.f*stroke);
}

// Full original DrawHudFrame (including the eight rails / four ornaments).
template<class DrawSink,class Palette>
inline void ProduceOriginalShopHudFrameCpu(DrawSink& draw,Palette fill,Palette edge,
    float left,float top,float width,float height,float borderY)
{
    const float borderX=draw.HudXFromY(borderY);
    draw.DrawHudQuad(edge,left,top,width,height);
    draw.DrawHudQuad(fill,left+borderX,top+borderY,
        std::max(0.0f,width-borderX*2.0f),std::max(0.0f,height-borderY*2.0f));
    const bool artFrameSized=height>=0.052f&&width>=draw.HudXFromY(0.090f);
    const bool panelSized=height>=0.105f&&width>=draw.HudXFromY(0.120f);
    const auto family=panelSized?OriginalAmmoArtworkCpu::Panel:OriginalAmmoArtworkCpu::Slot;
    if(artFrameSized&&draw.HasArtwork(family)) {
        ProduceOriginalAmmoTextureFrameCpu(draw,family,left,top,width,height);
        const float accentInsetY=std::min(0.007f,height*0.14f);
        const float accentInsetX=draw.HudXFromY(accentInsetY);
        draw.DrawHudQuad(edge,left+accentInsetX,top+height-accentInsetY,
            std::max(0.0f,width-accentInsetX*2.0f),std::min(0.0022f,height*0.045f),0.72f);
    }
}
template<class DrawSink>
inline void ProduceOriginalShopCardCpu(DrawSink& draw,float left,float top,float width,float height,
    const char* title,bool enabled=true)
{
    draw.DrawHudQuad(OriginalShopPaletteCpu::Dark, left, top, width, height, 0.94f);
    const float borderY = 0.0024f;
    const float borderX = draw.HudXFromY(borderY);
    draw.DrawHudQuad(enabled ? OriginalShopPaletteCpu::BrassDim : OriginalShopPaletteCpu::GridDisabled, left + borderX, top + borderY, width - borderX * 2.0f, height - borderY * 2.0f);
    draw.DrawHudQuad(enabled ? OriginalShopPaletteCpu::Raised : OriginalShopPaletteCpu::GridDisabled, left + borderX * 2.0f, top + borderY * 2.0f, width - borderX * 4.0f, height - borderY * 4.0f);
    if (!enabled || !draw.HasArtwork(OriginalAmmoArtworkCpu::Panel))
    {
        draw.DrawHudQuad(enabled ? OriginalShopPaletteCpu::Gold : OriginalShopPaletteCpu::GridDisabled, left + borderX, top + borderY, draw.HudXFromY(0.0060f), 0.0060f, 0.72f);
        draw.DrawHudQuad(enabled ? OriginalShopPaletteCpu::Gold : OriginalShopPaletteCpu::GridDisabled, left + width - borderX - draw.HudXFromY(0.0060f), top + borderY, draw.HudXFromY(0.0060f), 0.0060f, 0.72f);
        draw.DrawHudQuad(enabled ? OriginalShopPaletteCpu::BrassDim : OriginalShopPaletteCpu::GridDisabled, left, top, draw.HudXFromY(0.0040f), height);
    }
    if (title)
    {
        draw.DrawHudText(left + draw.HudXFromY(0.014f), top + 0.012f, title, 0.00125f, enabled ? OriginalShopPaletteCpu::Gold : OriginalShopPaletteCpu::Enemy);
    }
    if (enabled)
    {
        if(draw.HasArtwork(OriginalAmmoArtworkCpu::Panel))
            ProduceOriginalAmmoTextureFrameCpu(draw,OriginalAmmoArtworkCpu::Panel,left,top,width,height);
    }
}
template<class DrawSink>
inline void ProduceOriginalShopAdventureFrameCpu(DrawSink& draw,float left,float top,float width,float height,
    OriginalShopPaletteCpu fill,OriginalShopPaletteCpu edge,bool emphasized=false)
{
    const auto baseLayout = ProduceOriginalAdventureFrameBaseCpu(
        left, top, width, height, emphasized, draw.HudAspectX(), draw.ThemeBorderY(), draw.ThemeFocusBorderY(),
        fill, edge, OriginalShopPaletteCpu::Dark,
        [&](OriginalShopPaletteCpu mesh, float x, float y, float w, float h, float alpha) {
            draw.DrawHudQuad(mesh, x, y, w, h, alpha);
        });
    const float borderY = baseLayout.borderY, borderX = baseLayout.borderX;
    const float cornerY = std::min(draw.ThemeCornerY(), height * 0.22f);
    const float cornerX = draw.HudXFromY(cornerY);

    const bool artFrameSized = height >= 0.052f && width >= draw.HudXFromY(0.090f);
    const bool panelSized = width >= draw.HudXFromY(0.120f) && height >= 0.120f;
    const auto family=panelSized?OriginalAmmoArtworkCpu::Panel:OriginalAmmoArtworkCpu::Slot;
    const bool themedFrame=artFrameSized&&draw.HasArtwork(family);
    if (artFrameSized && !themedFrame)
    {
        draw.DrawHudQuad(OriginalShopPaletteCpu::Gold, left + borderX, top + borderY, cornerX, cornerY, emphasized ? 0.95f : 0.62f);
        draw.DrawHudQuad(OriginalShopPaletteCpu::Gold, left + width - borderX - cornerX, top + borderY, cornerX, cornerY, emphasized ? 0.95f : 0.62f);
        draw.DrawHudQuad(OriginalShopPaletteCpu::Gold, left + borderX, top + height - borderY - cornerY, cornerX, cornerY, emphasized ? 0.95f : 0.62f);
        draw.DrawHudQuad(OriginalShopPaletteCpu::Gold, left + width - borderX - cornerX, top + height - borderY - cornerY, cornerX, cornerY, emphasized ? 0.95f : 0.62f);
    }
    if (themedFrame)
    {
        ProduceOriginalAmmoTextureFrameCpu(draw,family,left,top,width,height);
        if (emphasized)
        {
            const float accentInsetY = std::min(0.010f, height * 0.14f);
            const float accentInsetX = draw.HudXFromY(accentInsetY);
            draw.DrawHudQuad(
                edge,
                left + accentInsetX,
                top + height - accentInsetY,
                std::max(0.0f, width - accentInsetX * 2.0f),
                std::min(0.0026f, height * 0.045f),
                0.82f);
        }
    }
}
template<class GameFunctions,class DrawSink>
inline void ProduceOriginalShopInventoryGlyphCpu(const GameFunctions& game,DrawSink& draw,
    int itemIndex,bool rotated,float left,float top,float width,float height,bool selected)
{
    if(itemIndex==game.GangTokenItemIndex()&&draw.HasGangTokenArtwork()) {
        const float fittedHeight=std::min(height,width/std::max(draw.HudAspectX(),0.0001f));
        draw.GangTokenPhysicalRotated(left+width*0.5f,top+height*0.5f,fittedHeight,rotated);
        return;
    }
    if(game.IsValidItemIndex(itemIndex)&&draw.HasInventoryItemIconMesh(itemIndex)) {
        if(!rotated)draw.InventoryItemIconMesh(itemIndex,left,top,width,height);
        else draw.InventoryItemIconQuarterTurn(itemIndex,left+width*0.5f,top+height*0.5f,width,height);
        return;
    }
    // Exactly the original fallback, including a genuinely absent item 79.
    draw.DrawItemIconGlyph(itemIndex,left,top,width,height,selected);
}
template<class DrawSink,class Icon>
inline void ProduceOriginalShopBareControlPairCpu(DrawSink& draw,Icon action,const char* key,float x,float y,float size)
{
    draw.DrawUiIcon(action,x-draw.HudXFromY(size*0.66f),y,size*0.72f,PassiveHudPaletteCpu::Gold);
    draw.DrawControlKeyIcon(key,x+draw.HudXFromY(size*0.52f),y,size);
}
template<class GameFunctions,class DrawSink>
inline void ProduceOriginalShopItemDetailsCpu(const GameFunctions& game,DrawSink& draw,
    float left,float top,int itemIndex,bool salePrice,int charges=-1)
{
    using ItemKind=typename GameFunctions::ItemKindType;
    using ItemDef=typename GameFunctions::ItemDefType;
    using PlayerGrappleTuning=typename GameFunctions::PlayerGrappleTuningType;
    using WeaponSkillId=typename GameFunctions::WeaponSkillIdType;
    if (itemIndex < 0)
    {
        draw.DrawHudText(left, top, "EMPTY SLOT", 0.0019f, OriginalShopPaletteCpu::Enemy);
        return;
    }

    const ItemDef& item = game.Item(itemIndex);
    char line[128]{};
    draw.DrawHudText(left, top, item.name, 0.0021f, OriginalShopPaletteCpu::Gold);
    if (item.kind == ItemKind::Melee)
    {
        std::snprintf(line, sizeof(line), "MELEE POWER %d  SPEED %d", item.power, static_cast<int>(item.speed * 100.0f));
        draw.DrawHudText(left, top + 0.034f, line, 0.00175f, OriginalShopPaletteCpu::Reload);
        draw.DrawHudText(left, top + 0.064f, "STR ADDS DAMAGE AND KNOCKBACK", 0.00155f, OriginalShopPaletteCpu::Reload);
    }
    else if (item.kind == ItemKind::Ranged)
    {
        std::snprintf(line, sizeof(line), "RANGED POWER %d  SPEED %d", item.power, static_cast<int>(item.speed * 100.0f));
        draw.DrawHudText(left, top + 0.034f, line, 0.00175f, OriginalShopPaletteCpu::Reload);
        draw.DrawHudText(left, top + 0.064f, "CUN ADDS SHOT DAMAGE", 0.00155f, OriginalShopPaletteCpu::Reload);
    }
    else if (item.kind == ItemKind::Grapple)
    {
        const PlayerGrappleTuning tuning = game.BuildPlayerGrappleTuning(item);
        std::snprintf(line, sizeof(line), "%s HOOK  FORCE %d  SPEED %d  REACH %.0f", game.GrappleStyleName(item.grappleStyle), item.power, static_cast<int>(item.speed * 100.0f), tuning.range);
        draw.DrawHudText(left, top + 0.034f, line, 0.00155f, OriginalShopPaletteCpu::Reload);
        draw.DrawHudText(left, top + 0.064f, "PULLS TO ANCHOR  RELEASE KEEPS MOMENTUM", 0.00145f, OriginalShopPaletteCpu::Reload);
    }
    else if (item.kind == ItemKind::Trinket)
    {
        if (itemIndex == GameFunctions::kLanternItemIndex)
        {
            draw.DrawHudText(left, top + 0.034f, "WARM LIGHT SOURCE", 0.00175f, OriginalShopPaletteCpu::Reload);
            draw.DrawHudText(left, top + 0.064f, "EQUIP IN CHARM SLOT", 0.00155f, OriginalShopPaletteCpu::Reload);
        }
        else
        {
            std::snprintf(line, sizeof(line), "ARMOR +%d  MORALE +%d", item.armor, item.morale);
            draw.DrawHudText(left, top + 0.034f, line, 0.00175f, OriginalShopPaletteCpu::Reload);
            draw.DrawHudText(left, top + 0.064f, "PASSIVE CHARM SLOT", 0.00155f, OriginalShopPaletteCpu::Reload);
        }
    }
    else if (item.kind == ItemKind::Clothing || item.kind == ItemKind::Pocket)
    {
        std::snprintf(line, sizeof(line), "STORAGE +%d CELLS  ARMOR +%d", game.WearableStorageCells(itemIndex), item.armor);
        draw.DrawHudText(left, top + 0.034f, line, 0.00165f, OriginalShopPaletteCpu::Reload);
        draw.DrawHudText(left, top + 0.064f, game.WearableStorageShapeName(itemIndex), 0.00145f, OriginalShopPaletteCpu::Reload);
    }
    else if (item.kind == ItemKind::Book)
    {
        if (game.IsWeaponTechniqueBook(item))
        {
            const WeaponSkillId skill = game.WeaponSkillFromBook(item);
            std::snprintf(line, sizeof(line), "TEACHES %s TECHNIQUE", game.WeaponSkillName(skill));
            draw.DrawHudText(left, top + 0.034f, line, 0.00165f, OriginalShopPaletteCpu::Reload);
            std::snprintf(line, sizeof(line), "SINGLE USE  TIME %dS", static_cast<int>(item.studySeconds + 0.5f));
            draw.DrawHudText(left, top + 0.064f, line, 0.00165f, OriginalShopPaletteCpu::Reload);
            draw.DrawHudText(left, top + 0.094f,
                skill == WeaponSkillId::Cutlass ? "UNLOCKS COUNTER SLASH" :
                (skill == WeaponSkillId::Axe ? "UNLOCKS HEAVY FOLLOWUP" :
                (skill == WeaponSkillId::LightBlade ? "UNLOCKS TURNING CUT" :
                (skill == WeaponSkillId::Unarmed ? "UNLOCKS KNEE STRIKE" :
                (skill == WeaponSkillId::Bow ? "UNLOCKS EXPLOSIVE ARROW" : "UNLOCKS FIRST WEAPON FOLLOWUP")))),
                0.00145f,
                OriginalShopPaletteCpu::Gold);
            return;
        }
        std::snprintf(line, sizeof(line), "TEACHES %s", game.SkillName(item.skill));
        draw.DrawHudText(left, top + 0.034f, line, 0.00165f, OriginalShopPaletteCpu::Reload);
        std::snprintf(line, sizeof(line), "SINGLE USE  TIME %dS", static_cast<int>(item.studySeconds + 0.5f));
        draw.DrawHudText(left, top + 0.064f, line, 0.00165f, OriginalShopPaletteCpu::Reload);
        draw.DrawHudText(left, top + 0.094f, game.SkillDescription(item.skill), 0.00145f, OriginalShopPaletteCpu::Reload);
    }
    else if (item.kind == ItemKind::TradeGood)
    {
        draw.DrawHudText(left, top + 0.034f, "ISLAND TRADE GOOD", 0.00175f, OriginalShopPaletteCpu::Reload);
        draw.DrawHudText(left, top + 0.064f, "SELL AT TOWN SHOPS", 0.00155f, OriginalShopPaletteCpu::Reload);
    }
    else if (item.kind == ItemKind::Ammo)
    {
        const int rounds = charges >= 0 ? std::clamp(charges, 0, GameFunctions::kAmmoStackLimit) : GameFunctions::kAmmoStackLimit;
        std::snprintf(
            line,
            sizeof(line),
            itemIndex == GameFunctions::kArrowItemIndex ? "ARROWS %d / %d" : "ROUNDS %d / %d",
            rounds,
            GameFunctions::kAmmoStackLimit);
        draw.DrawHudText(left, top + 0.034f, line, 0.00175f, OriginalShopPaletteCpu::Reload);
        draw.DrawHudText(
            left,
            top + 0.064f,
            itemIndex == GameFunctions::kArrowItemIndex ? "USED BY HUNTING BOWS" : "USED BY PISTOLS AND FIREARMS",
            0.00145f,
            OriginalShopPaletteCpu::Reload);
    }
    else if (item.kind == ItemKind::Throwable)
    {
        const int count = charges >= 0 ? std::clamp(charges, 0, GameFunctions::kThrowableStackLimit) : GameFunctions::kThrowableStackLimit;
        std::snprintf(line, sizeof(line), "STACK %d / %d  THROW WITH LMB", count, GameFunctions::kThrowableStackLimit);
        draw.DrawHudText(left, top + 0.034f, line, 0.00155f, OriginalShopPaletteCpu::Reload);
        draw.DrawHudText(left, top + 0.064f,
            (itemIndex == GameFunctions::kFirePotItemIndex || itemIndex == GameFunctions::kFireBottleItemIndex) ? "IGNITES A PERSISTENT FIRE AREA" :
            (itemIndex == GameFunctions::kLightningBottleItemIndex ? "WIDE SHOCK BLAST  HEAVY POSTURE DAMAGE" :
            (itemIndex == GameFunctions::kPowderFlaskItemIndex ? "SMALL BLAST  HIGH FRAGMENT DAMAGE" : "STANDARD BLAST AND KNOCKBACK")),
            0.00135f, OriginalShopPaletteCpu::Reload);
    }
    else
    {
        if (std::strcmp(item.name, "BANDAGE") == 0 || itemIndex == GameFunctions::kHealthPotionItemIndex)
        {
            draw.DrawHudText(left, top + 0.034f, "HEALS THE CAPTAIN", 0.00175f, OriginalShopPaletteCpu::Reload);
        }
        else if (itemIndex == GameFunctions::kSmallExperiencePotionItemIndex ||
            itemIndex == GameFunctions::kMediumExperiencePotionItemIndex ||
            itemIndex == GameFunctions::kLargeExperiencePotionItemIndex)
        {
            draw.DrawHudText(left, top + 0.034f, "GRANTS CAPTAIN EXPERIENCE", 0.00155f, OriginalShopPaletteCpu::Reload);
        }
        else if (itemIndex == GameFunctions::kRagePotionItemIndex)
        {
            draw.DrawHudText(left, top + 0.034f, "DOUBLE ATTACK SPEED  18S", 0.00155f, OriginalShopPaletteCpu::Reload);
        }
        else if (itemIndex == GameFunctions::kToughnessPotionItemIndex)
        {
            draw.DrawHudText(left, top + 0.034f, "HALVES INCOMING DAMAGE  18S", 0.00155f, OriginalShopPaletteCpu::Reload);
        }
        else if (itemIndex == GameFunctions::kStaminaPotionItemIndex)
        {
            draw.DrawHudText(left, top + 0.034f, "NO STAMINA COSTS  20S", 0.00155f, OriginalShopPaletteCpu::Reload);
        }
        else if (itemIndex == GameFunctions::kFireScrollItemIndex || itemIndex == GameFunctions::kLightningScrollItemIndex)
        {
            draw.DrawHudText(left, top + 0.034f,
                itemIndex == GameFunctions::kFireScrollItemIndex ? "PERMANENT FLAME AFFIX  HELD MELEE" : "LIGHTNING WEAPON ENCHANT  25S",
                0.00145f,
                OriginalShopPaletteCpu::Reload);
        }
        else
        {
            std::snprintf(
                line,
                sizeof(line),
                "FOOD +%d%%  WATER +%d%%  MORALE +%d%%",
                static_cast<int>(item.hungerRestore * 100.0f + 0.5f),
                static_cast<int>(item.hydrationRestore * 100.0f + 0.5f),
                static_cast<int>(item.moraleRestore * 100.0f + 0.5f));
            draw.DrawHudText(left, top + 0.034f, line, 0.00142f, OriginalShopPaletteCpu::Reload);
        }
        const int remaining = charges >= 0 ? game.ConsumableUsesRemaining(itemIndex, charges) : std::max(1, item.maxUses);
        std::snprintf(line, sizeof(line), "USES %d / %d", remaining, std::max(1, item.maxUses));
        draw.DrawHudText(left, top + 0.064f, line, 0.00155f, OriginalShopPaletteCpu::Reload);
    }

    std::snprintf(line, sizeof(line), salePrice ? "SELL VALUE %dG" : "VALUE %dG", std::max(1, salePrice ? game.ItemSellPrice(itemIndex) : item.price));
    draw.DrawHudText(left, top + 0.094f, line, 0.00165f, OriginalShopPaletteCpu::Gold);
    std::snprintf(line, sizeof(line), "WEIGHT %.1F KG", game.ItemWeightKg(itemIndex));
    draw.DrawHudText(left, top + 0.120f, line, 0.00135f, OriginalShopPaletteCpu::Crew);
    if (salePrice && item.kind == ItemKind::TradeGood)
    {
        std::snprintf(line, sizeof(line), "LOCAL DEMAND %d%%", game.TradeGoodDemandPercent(itemIndex));
        draw.DrawHudText(left, top + 0.122f, line, 0.00155f, OriginalShopPaletteCpu::Reload);
    }
}

template<class GameFunctions,class DrawSink>
inline void ProduceOriginalShopOfferDetailsCpu(const GameFunctions& game,DrawSink& draw,
    float left,float top,const typename GameFunctions::ShopOfferType& offer)
{
    using ShopOfferType=typename GameFunctions::ShopOfferTypeType;
    const auto& state=game.CurrentState();
    char line[128]{};
    if (offer.type == ShopOfferType::CannonInstall || offer.type == ShopOfferType::RoundShot ||
        offer.type == ShopOfferType::ChainShot || offer.type == ShopOfferType::GrapeShot)
    {
        draw.DrawShopStatusLine(0,left,top,.405f,game.ThemedHudWideText(offer.label),.020f,OriginalShopPaletteCpu::Gold);
        draw.DrawShopStatusLine(1,left,top+.031f,.405f,
            game.FormatThemedHudWideText("BUY PRICE %dG",offer.price),.018f,OriginalShopPaletteCpu::Gold);
        std::wstring detail;
        if (offer.type == ShopOfferType::CannonInstall)
            detail = game.FormatThemedHudWideText("MOUNTS %d/%d - SAFE BERTH REQUIRED - AMMO SOLD SEPARATELY",
                game.MountedCannonCount(), game.ShipCannonSlotLimit());
        else
        {
            const int owned = offer.type == ShopOfferType::RoundShot ? state.ship.roundShot :
                (offer.type == ShopOfferType::ChainShot ? state.ship.chainShot : state.ship.grapeShot);
            detail = game.FormatThemedHudWideText("+%d SHOTS - ABOARD %d - DRAG TO SHIP DELIVERY", offer.amount, owned);
        }
        draw.DrawShopStatusLine(2,left,top+.061f,.405f,detail,.017f,OriginalShopPaletteCpu::Reload);
        return;
    }
    if (offer.type == ShopOfferType::Item)
    {
        draw.DrawItemDetails(left, top, offer.itemIndex, false);
        std::snprintf(line, sizeof(line), "BUY PRICE %dG", offer.price);
        draw.DrawHudText(left, top + 0.124f, line, 0.00165f, OriginalShopPaletteCpu::Gold);
        return;
    }

    using P=OriginalShopPaletteCpu;
    std::wstring name=game.ThemedHudWideText(offer.label);
    const char* note=nullptr;
    switch (offer.type)
    {
    case ShopOfferType::Food: note="CREW CAN EAT FROM BARRELS";break;
    case ShopOfferType::Rum: note="RESTORES CREW MORALE";break;
    case ShopOfferType::Fuel: note="ENGINES BURN THIS WHILE SAILING";break;
    case ShopOfferType::ShipMaterials: note="REPAIR HULLS AND BUILD ON DECK";break;
    case ShopOfferType::Repair: note="PATCHES THE SHIP NOW";break;
    default: break;
    }
    if(offer.type==ShopOfferType::ShipMaterials){
        name+=L"  "+game.FormatThemedHudWideText("SUPPLIES +%d   OWNED %d",offer.amount,state.shipMaterials);
    }else{
        if(offer.type==ShopOfferType::Repair) name+=L"  "+game.ThemedHudWideText("HULL");
        name+=L"  +"+std::to_wstring(offer.amount);
    }
    draw.DrawShopStatusLine(0,left,top,.405f,name,.020f,P::Gold);
    if(note)draw.DrawShopStatusLine(1,left,top+.031f,.405f,game.ThemedHudWideText(note),.017f,P::Reload);
    draw.DrawShopStatusLine(2,left,top+.061f,.405f,game.FormatThemedHudWideText("BUY PRICE %dG",offer.price),.018f,P::Gold);
}

template<class GameFunctions,class DrawSink>
inline void ProduceOriginalShopOverlayCpu(const GameFunctions& game,DrawSink& draw)
{
    using ItemKind=typename GameFunctions::ItemKindType;
    using ItemDef=typename GameFunctions::ItemDefType;
    using ItemGridSize=typename GameFunctions::ItemGridSizeType;
    using ShopKind=typename GameFunctions::ShopKindType;
    using ShopOffer=typename GameFunctions::ShopOfferType;
    using ShopGridPlacement=typename GameFunctions::ShopGridPlacementType;
    using ShopOfferType=typename GameFunctions::ShopOfferTypeType;
    using UiIcon=typename GameFunctions::UiIconType;
    const auto& state=game.CurrentState();
    if (!state.shopOpen)
    {
        return;
    }

    draw.DrawHudQuad(OriginalShopPaletteCpu::Fade, 0.0f, 0.0f, 1.0f, 1.0f, 0.70f);
    char line[192]{};
    using P=OriginalShopPaletteCpu;
    draw.DrawHudQuad(P::BrassDim,.107f,.181f,.745f,.0015f,.55f);
    draw.DrawHudQuad(P::BrassDim,.531f,.226f,.00086f,.619f,.38f);
    draw.DrawHudText(GameFunctions::kShopGridLeft,.072f,game.ShopName(state.activeShop),.00385f,P::Reload);
    if(state.activeShop==ShopKind::Melee&&game.IsHomePortShopContext())
        draw.DrawHudText(.420f,.085f,"GOLDENWAKE ARMORY  ALL TIER I WEAPON ROUTES",.00152f,P::Reload);
    if(state.activeShop==ShopKind::General&&state.activeShopIndex<0)
        draw.DrawUnicodeHudLineCached(GameFunctions::kShopGridLeft,.122f,game.FormatThemedHudWideText(
            "DAY %d  BUY PRICE %d%%",state.activeShopStockCycle,state.activeShopPricePercent).c_str(),.00153f,P::Reload);
    else draw.DrawHudText(GameFunctions::kShopGridLeft,.122f,state.activeShopDialogue,.00153f,P::Reload);
    draw.DrawUnicodeHudLineCached(.750f,.084f,game.FormatThemedHudWideText("GOLD %d",state.ship.gold).c_str(),.00220f,P::Gold);
    if (state.messageTimer > 0.0f)
        draw.DrawShopStatusLine(3, 0.098f, 0.156f, 0.770f,
            game.LocalizedMessageText(state.message), 0.017f, OriginalShopPaletteCpu::Gold);
    draw.DrawHudText(GameFunctions::kShopGridLeft,.198f,"SHOP STOCK",.00215f,P::Reload);
    const int shopStorage = game.ShopStorageContainer();
    const ItemGridSize shopStorageSize = game.InventoryContainerGridSize(shopStorage);
    // The back counter starts below the complete storage grid, including empty cells.
    // Drawing it before the stock and drag passes keeps a carried item in front.
    const float packBottom=GameFunctions::kShopPackTop+
        shopStorageSize.height*(GameFunctions::kShopGridCellY+GameFunctions::kShopGridGapY)-GameFunctions::kShopGridGapY;
    constexpr float counterLeft=.534f,counterWidth=.366f,counterBottom=.850f;
    const float counterTop=std::max(.429f,packBottom+.019f);
    const float counterHeight=counterBottom-counterTop;
    const float sceneWidth=std::min(counterWidth,draw.HudXFromY(counterHeight*1.8f));
    const float sceneX=counterLeft+(counterWidth-sceneWidth)*.5f;
    draw.DrawHudQuad(P::BrassDim,.579f,counterTop-.006f,.246f,.0014f,.38f);
    draw.DrawHudText(GameFunctions::kShopPackLeft,.184f,"STORAGE",.00215f,P::Reload);
    std::snprintf(line,sizeof(line),"%d X %d",shopStorageSize.width,shopStorageSize.height);
    draw.DrawHudText(0.816f,0.188f,line,0.00155f,OriginalShopPaletteCpu::Reload);
    for (int container = GameFunctions::kInventoryContainerBackpack; container <= GameFunctions::kInventoryContainerShipChest; ++container)
    {
        const bool available = game.ShopStorageContainerAvailable(container);
        const bool selected = container == shopStorage;
        const float tabLeft = 0.574f + static_cast<float>(container) * 0.060f;
        if(selected){
            PirateUi::FolioRound(draw,P::Raised,tabLeft,.218f,.055f,.044f,.012f,.66f);
            PirateUi::FolioRound(draw,P::Gold,tabLeft+.008f,.256f,.038f,.0027f,.00135f);
        }
        const char* name=game.ShopStorageContainerName(container);
        draw.DrawHudText(tabLeft+.003f,.229f,name,.00164f,selected?P::Gold:(available?P::Reload:P::BrassDim));
    }
    if (state.shopDragging && state.shopDragHoverContainer == -2)
        draw.DrawHudFrame(OriginalShopPaletteCpu::Dark, OriginalShopPaletteCpu::KeyActive, 0.094f, 0.176f, 0.430f, 0.510f, 0.0040f);
    const float cellX = draw.HudXFromY(GameFunctions::kShopGridCellY);
    const float gapX = draw.HudXFromY(GameFunctions::kShopGridGapY);
    for (int y = 0; y < GameFunctions::kShopGridRows; ++y)
        for (int x = 0; x < GameFunctions::kShopGridColumns; ++x)
            draw.DrawHudQuad(OriginalShopPaletteCpu::GridCell, GameFunctions::kShopGridLeft + x * (cellX + gapX), GameFunctions::kShopGridTop + y * (GameFunctions::kShopGridCellY + GameFunctions::kShopGridGapY), cellX, GameFunctions::kShopGridCellY);
    const std::vector<ShopOffer>& offers = game.ShopOffers(state.activeShop);
    const std::vector<ShopGridPlacement> placements = game.BuildShopGridPlacements(offers);
    for (int i = 0; i < static_cast<int>(offers.size()); ++i)
    {
        const ShopGridPlacement& p = placements[static_cast<size_t>(i)];
        const float x = GameFunctions::kShopGridLeft + p.x * (cellX + gapX);
        const float y = GameFunctions::kShopGridTop + p.y * (GameFunctions::kShopGridCellY + GameFunctions::kShopGridGapY);
        const float width = p.width * cellX + (p.width - 1) * gapX;
        const float height = p.height * GameFunctions::kShopGridCellY + (p.height - 1) * GameFunctions::kShopGridGapY;
        const bool hot = i == state.shopHoverOfferIndex || i == state.shopDragOfferIndex ||
            (state.shopHoverOfferIndex<0 && state.shopHoverInventorySlot<0 && state.shopSelectionReady && i==state.shopSelection);
        const bool soldOut = !game.ShopOfferInStock(offers[static_cast<size_t>(i)]);
        const bool lifted = state.shopDragging && i == state.shopDragOfferIndex;
        if(hot&&!lifted)
            DrawItemGridFrame(draw,P::Raised,P::KeyActive,x,y,width,height,.0025f);
        else
            draw.DrawHudQuad(soldOut?P::GridDisabled:P::Raised,x,y,width,height,lifted?.36f:.74f);
        draw.OfferFace(offers[i],x,y,width,height,false,true,soldOut,hot && !soldOut);
    }
    const ItemGridSize packSize = shopStorageSize;
    for (int y = 0; y < packSize.height; ++y)
        for (int x = 0; x < packSize.width; ++x)
            draw.DrawHudQuad(game.InventoryContainerCellActive(shopStorage, x, y) ? OriginalShopPaletteCpu::GridCell : OriginalShopPaletteCpu::GridDisabled, GameFunctions::kShopPackLeft + x * (cellX + gapX), GameFunctions::kShopPackTop + y * (GameFunctions::kShopGridCellY + GameFunctions::kShopGridGapY), cellX, GameFunctions::kShopGridCellY);
    for (int slot = 0; slot < static_cast<int>(state.inventory.size()); ++slot)
    {
        if (!game.IsValidItemIndex(state.inventory[slot]) || !game.InventorySlotMatchesShopStorage(slot)) continue;
        const ItemGridSize size = game.InventorySlotGridSize(slot);
        if (state.inventoryGridX[slot] < 0 || state.inventoryGridY[slot] < 0) continue;
        const float x = GameFunctions::kShopPackLeft + state.inventoryGridX[slot] * (cellX + gapX);
        const float y = GameFunctions::kShopPackTop + state.inventoryGridY[slot] * (GameFunctions::kShopGridCellY + GameFunctions::kShopGridGapY);
        const float width = size.width * cellX + (size.width - 1) * gapX;
        const float height = size.height * GameFunctions::kShopGridCellY + (size.height - 1) * GameFunctions::kShopGridGapY;
        const bool hot = slot == state.shopHoverInventorySlot || slot == state.shopDragInventorySlot;
        const bool lifted = state.shopDragging && slot == state.shopDragInventorySlot;
        if(hot&&!lifted)DrawItemGridFrame(draw,P::Raised,P::KeyActive,x,y,width,height,.0025f);
        else draw.DrawHudQuad(P::Raised,x,y,width,height,lifted?.36f:.74f);
        draw.DrawInventoryItemIconGlyph(
            state.inventory[slot],
            state.inventoryGridRotated[static_cast<size_t>(slot)],
            x + draw.HudXFromY(0.006f),
            y + 0.006f,
            width - draw.HudXFromY(0.012f),
            height - 0.012f,
            hot);
    }
    if (state.shopDragging && state.shopDragHoverContainer == shopStorage &&
        state.shopDragHoverX >= 0 && state.shopDragHoverY >= 0)
    {
        int itemIndex = -1;
        int sourceSlot = -1;
        if (state.shopDragFromOffer && state.shopDragOfferIndex >= 0 && state.shopDragOfferIndex < static_cast<int>(offers.size())) itemIndex = offers[static_cast<size_t>(state.shopDragOfferIndex)].itemIndex;
        else if (state.shopDragInventorySlot >= 0) { sourceSlot = state.shopDragInventorySlot; itemIndex = state.inventory[static_cast<size_t>(sourceSlot)]; }
        if (game.IsValidItemIndex(itemIndex))
        {
            ItemGridSize size = game.ItemBackpackGridSize(itemIndex);
            if (state.shopDragRotated) std::swap(size.width, size.height);
            const float x = GameFunctions::kShopPackLeft + state.shopDragHoverX * (cellX + gapX);
            const float y = GameFunctions::kShopPackTop + state.shopDragHoverY * (GameFunctions::kShopGridCellY + GameFunctions::kShopGridGapY);
            const float width = size.width * cellX + (size.width - 1) * gapX;
            const float height = size.height * GameFunctions::kShopGridCellY + (size.height - 1) * GameFunctions::kShopGridGapY;
            bool fits = false;
            if (sourceSlot >= 0)
            {
                fits = game.InventoryPlacementFitsWithRotation(sourceSlot, shopStorage,
                    state.shopDragHoverX, state.shopDragHoverY, state.shopDragRotated);
            }
            else fits = game.BackpackItemPlacementFits(itemIndex, state.shopDragRotated, state.shopDragHoverX, state.shopDragHoverY, shopStorage);
            DrawItemGridFrame(draw,P::Dark,fits?P::KeyActive:P::Enemy,x,y,width,height,state.shopDragSnapped&&fits?.0050f:.0035f);
            if (state.shopDragSnapped && fits)
                draw.DrawHudText(x + draw.HudXFromY(0.006f), y + 0.006f, "SNAP", 0.00072f, OriginalShopPaletteCpu::Gold);
        }
    }
    if (state.shopDragging)
    {
        int dragItemIndex = -1;
        ItemGridSize dragSize{2, 1};
        const ShopOffer* dragOffer = nullptr;
        if (state.shopDragFromOffer && state.shopDragOfferIndex >= 0 && state.shopDragOfferIndex < static_cast<int>(offers.size()))
        {
            const ShopOffer& offer = offers[static_cast<size_t>(state.shopDragOfferIndex)];
            dragItemIndex = offer.type == ShopOfferType::Item ? offer.itemIndex : -1;
            dragOffer = &offer;
            if (dragItemIndex >= 0) dragSize = game.ItemBackpackGridSize(dragItemIndex);
        }
        else if (state.shopDragInventorySlot >= 0)
        {
            dragItemIndex = state.inventory[static_cast<size_t>(state.shopDragInventorySlot)];
            if (game.IsValidItemIndex(dragItemIndex))
            {
                dragSize = game.ItemBackpackGridSize(dragItemIndex);
            }
        }
        if (state.shopDragRotated) std::swap(dragSize.width, dragSize.height);
        const float ghostWidth = dragSize.width * cellX + (dragSize.width - 1) * gapX;
        const float ghostHeight = dragSize.height * GameFunctions::kShopGridCellY + (dragSize.height - 1) * GameFunctions::kShopGridGapY;
        const float ghostX = state.shopDragPointerX - state.shopDragGrabX * ghostWidth;
        const float ghostY = state.shopDragPointerY - state.shopDragGrabY * ghostHeight;
        draw.DrawHudQuad(OriginalShopPaletteCpu::Dark, ghostX + draw.HudXFromY(0.005f), ghostY + 0.006f, ghostWidth, ghostHeight, 0.55f);
        DrawItemGridFrame(draw,P::Raised,game.IsValidItemIndex(dragItemIndex)?game.ItemRarityBorderMesh(dragItemIndex):P::Gold,
            ghostX,ghostY,ghostWidth,ghostHeight,.0035f);
        if (game.IsValidItemIndex(dragItemIndex))
            draw.DrawInventoryItemIconGlyph(
                dragItemIndex,
                state.shopDragRotated,
                ghostX + draw.HudXFromY(0.006f),
                ghostY + 0.006f,
                ghostWidth - draw.HudXFromY(0.012f),
                ghostHeight - 0.012f,
                true);
        else if(dragOffer)
            draw.OfferFace(*dragOffer,ghostX,ghostY,ghostWidth,ghostHeight,state.shopDragRotated,false,false,true);
    }
    const bool delivering=state.shopDragHoverContainer==-3;
    PirateUi::FolioRound(draw,delivering?P::KeyActive:P::Raised,GameFunctions::kShopDeliveryLeft,GameFunctions::kShopDeliveryTop,
        GameFunctions::kShopDeliveryWidth,GameFunctions::kShopDeliveryHeight,.017f,delivering?1.f:.62f);
    draw.DrawHudText(GameFunctions::kShopDeliveryLeft + 0.016f, GameFunctions::kShopDeliveryTop + 0.018f, "SHIP DELIVERY - DROP SUPPLIES HERE", 0.00156f, OriginalShopPaletteCpu::Gold);

    int detailItem = -1;
    bool sale = false;
    const ShopOffer* detailOffer = nullptr;
    if (state.shopHoverOfferIndex >= 0 && state.shopHoverOfferIndex < static_cast<int>(offers.size()))
    {
        detailOffer = &offers[static_cast<size_t>(state.shopHoverOfferIndex)];
        if (detailOffer->type == ShopOfferType::Item) detailItem = detailOffer->itemIndex;
    }
    else if (state.shopHoverInventorySlot >= 0)
    {
        detailItem = state.inventory[static_cast<size_t>(state.shopHoverInventorySlot)];
        sale = true;
    }
    else if (state.shopSelectionReady && state.shopSelection>=0 && state.shopSelection<static_cast<int>(offers.size()))
    {
        detailOffer=&offers[static_cast<size_t>(state.shopSelection)];
        if(detailOffer->type==ShopOfferType::Item)detailItem=detailOffer->itemIndex;
    }
    if (!state.shopDragging && detailItem<0 && !detailOffer)
    {
        PirateUi::HandbookPainting(draw,2,sceneX,counterTop,sceneWidth,counterHeight,0);
        const float merchantHeight=counterHeight*.96f;
        PirateUi::FolioIllustration(draw,0,sceneX+.005f,counterBottom-merchantHeight,
            draw.HudXFromY(merchantHeight),merchantHeight,0);
    }
    if (!state.shopDragging && detailItem>=0)
    {
        const auto& item=game.Item(detailItem);
        const float iconHeight=std::min(.162f,counterHeight*.87f);
        const float iconWidth=draw.HudXFromY(iconHeight);
        const float y=counterTop+(counterHeight-iconHeight)*.5f;
        draw.DrawItemIconGlyph(detailItem,counterLeft,y,iconWidth,iconHeight,true);
        const float labelX=counterLeft+iconWidth+.015f;
        const float labelW=counterLeft+counterWidth-labelX;
        draw.DrawShopStatusLine(0,labelX,y+.006f,labelW,game.ThemedHudWideText(item.name),.041f,P::Reload);
        const int quoted=sale?game.ItemSellPrice(detailItem):detailOffer->price;
        const std::wstring price=game.ThemedHudWideText(sale?"SELL":"BUY")+L"  "+std::to_wstring(quoted)+L" G";
        draw.DrawShopStatusLine(1,labelX,y+.064f,labelW,price,.035f,P::Gold);
        draw.DrawShopStatusLine(2,labelX,y+.121f,labelW,game.FormatThemedHudWideText("GOLD %d",state.ship.gold),.021f,P::Reload);
    }
    else if (!state.shopDragging && detailOffer)draw.DrawShopOfferDetails(counterLeft,counterTop+.015f,*detailOffer);
    if (detailItem >= 0 || detailOffer)
        draw.DrawInventoryCard(.094f,.750f,.432f,.137f, (draw.PhysicalShiftHeld()) ? "DETAILED INSPECTION" : "HOVER INFO");
    if (detailItem >= 0)
    {
        const ItemGridSize size=game.ItemBackpackGridSize(detailItem);
        const ItemDef& item=game.Item(detailItem);
        const auto word=[&](const char* key){return game.ThemedHudWideText(key);};
        
        wchar_t dimensions[96]{};
        std::swprintf(dimensions,std::size(dimensions),L"  %d × %d   %.1f kg",size.width,size.height,game.ItemWeightKg(detailItem));
        const std::wstring facts=word(game.ItemRarityName(detailItem))+L"  "+word(game.ItemKindName(item.kind))+dimensions;
        draw.DrawShopStatusLine(0,.112f,.789f,.405f,facts,.022f,P::Reload);
        if(draw.PhysicalShiftHeld()){
            wchar_t stats[320]{};
            std::swprintf(stats,std::size(stats),L"%ls %d   %ls %.2f   %ls %d   %ls %d   %ls %ls",
                word("POWER").c_str(),item.power,word("SPEED").c_str(),item.speed,word("ARMOR").c_str(),item.armor,
                word("LV").c_str(),item.tier,word("SKILL").c_str(),word(game.SkillName(item.skill)).c_str());
            draw.DrawShopStatusLine(1,.112f,.820f,.405f,stats,.017f,P::Reload);
            int equippedIndex = -1;
            if (item.kind == ItemKind::Melee) equippedIndex = state.playerEquipment.melee;
            else if (item.kind == ItemKind::Ranged) equippedIndex = state.playerEquipment.ranged;
            else if (item.kind == ItemKind::Grapple) equippedIndex = state.playerEquipment.grapple;
            else if (item.kind == ItemKind::Clothing) equippedIndex = state.playerEquipment.clothing;
            else if (item.kind == ItemKind::Trinket) equippedIndex = state.playerEquipment.trinket;
            if (game.IsValidItemIndex(equippedIndex))
            {
                const ItemDef& equipped = game.Item(equippedIndex);
                std::swprintf(stats,std::size(stats),L"%ls   %ls %+d   %ls %+.2f   %ls %+d",
                    word("EQUIPPED").c_str(),word("POWER").c_str(),item.power-equipped.power,
                    word("SPEED").c_str(),item.speed-equipped.speed,word("ARMOR").c_str(),item.armor-equipped.armor);
                draw.DrawShopStatusLine(2,.112f,.850f,.405f,stats,.016f,
                    item.power+item.armor>=equipped.power+equipped.armor?P::Crew:P::Enemy);
            }
        }
        else draw.ControlHints(.112f,.834f,.405f,.021f,{{"SHIFT","HOLD FOR FULL STATS"}});
    }
    else if (detailOffer) draw.DrawHudText(.112f,.789f,game.ShopOfferInStock(*detailOffer)?"SHOP STOCK":"SOLD OUT",.0020f,P::Reload);
    else draw.DrawHudText(0.105f, 0.806f, "HOVER AN ITEM TO INSPECT IT", 0.00182f, OriginalShopPaletteCpu::Reload);
    draw.DrawBareControlPair(UiIcon::Inventory, "LMB", 0.650f, 0.878f, 0.028f);
    draw.DrawBareControlPair(UiIcon::Rotate, "R", 0.754f, 0.878f, 0.028f);
    draw.DrawBareControlPair(UiIcon::Close, "ESC", 0.842f, 0.878f, 0.028f);
}

// Independently retained exact inventory_pmesh readers. These are NOT the
// square presentation PMESHs; item 79's actual absence is kept explicitly.
struct OriginalShopInventoryResourcesCpu
{
    std::array<std::shared_ptr<const SceneHumanPartGeometryCpu>,80> icons{};
    std::array<bool,80> observed{};
    std::uint64_t contentSignature=0;
};
inline std::uint64_t OriginalShopInventoryResourcesSignatureCpu(const OriginalShopInventoryResourcesCpu& source)
{
    std::uint64_t hash=14695981039346656037ull;
    for(std::size_t i=0;i<80;++i) {
        const auto& p=source.icons[i];const bool present=bool(p);
        if(!source.observed[i]||present!=(i<79))throw std::runtime_error("Original shop inventory icon reader set changed its actual 79/absent identity.");
        SceneHumanHashBytesCpu(hash,&i,sizeof(i));SceneHumanHashBytesCpu(hash,&present,sizeof(present));
        if(!p)continue;
        if(!MeshUploadSizeFits(p->vertices.size(),p->indices.size(),MeshIndexFormat::UInt16)||p->indices.size()%3||
            p->vertices.size()*sizeof(MeshVertex)+p->indices.size()*2>512u*1024u)
            throw std::runtime_error("Original shop inventory icon source is partial or oversized.");
        for(const auto& v:p->vertices)
            for(float f:{v.position.x,v.position.y,v.position.z,v.color.x,v.color.y,v.color.z,v.color.w,
                v.uv.x,v.uv.y,v.flags.x,v.flags.y})
                if(!std::isfinite(f))throw std::runtime_error("Original shop inventory icon vertex is invalid.");
        for(auto index:p->indices)if(index>=p->vertices.size())throw std::runtime_error("Original shop inventory icon index is invalid.");
        std::uint64_t part=14695981039346656037ull;
        SceneHumanHashBytesCpu(part,p->vertices.data(),p->vertices.size()*sizeof(MeshVertex));
        SceneHumanHashBytesCpu(part,p->indices.data(),p->indices.size()*2);
        for(float f:{p->localBounds.center.x,p->localBounds.center.y,p->localBounds.center.z,
            p->localBounds.minY,p->localBounds.maxY,p->localBounds.radius}) {
            if(!std::isfinite(f))throw std::runtime_error("Original shop inventory icon bounds are invalid.");
            SceneHumanHashBytesCpu(part,&f,sizeof(f));
        }
        if((part?part:1)!=p->contentHash)throw std::runtime_error("Original shop inventory icon bytes changed after the actual reader.");
        SceneHumanHashBytesCpu(hash,&p->contentHash,sizeof(p->contentHash));
    }
    return hash?hash:1;
}


struct OriginalShopHudDrawCpu : OriginalHeldHudDrawCpu
{
    bool inventoryMesh=false,quarterTurn=false,originalQuadWorld=false,physicalImage=false;
    float imageAngle=0;
    DirectX::XMFLOAT4X4 quadWorld{};
};
inline constexpr std::size_t kOriginalShopMaximumDrawsCpu=8192;
struct OriginalShopHudFrameCpu
{
    bool visible=false,physicalShiftHeld=false;
    std::uint64_t inputStateSignature=0; // Actual original input state after the literal stock query.
    std::uint32_t worldSeed=0,width=0,height=0;
    float simulationTime=0,daylightTime=0,textScale=1,typographyScale=1;
    int language=0,typography=0;
    unsigned artworkMask=0;
    OriginalHudHierarchyFrameCpu hierarchy;
    std::shared_ptr<const OriginalHeldResourcesCpu> resources;
    std::shared_ptr<const OriginalShopInventoryResourcesCpu> inventoryResources;
    std::vector<OriginalShopHudDrawCpu> draws;
};
inline std::uint64_t OriginalShopHudSignatureCpu(const OriginalShopHudFrameCpu& frame)
{
    // Full original held graphics: authored glyphs, tier/frame art, actual ink and reload bar.
    if(!frame.worldSeed||!frame.width||!frame.height||!std::isfinite(frame.simulationTime)||
        !std::isfinite(frame.daylightTime)||!std::isfinite(frame.textScale)||frame.textScale<=0||
        !std::isfinite(frame.typographyScale)||frame.typographyScale<=0||frame.language<0||frame.language>2||
        frame.typography<0||frame.typography>3||frame.artworkMask>7||frame.draws.size()>kOriginalShopMaximumDrawsCpu||
        (frame.visible?!frame.inputStateSignature:frame.inputStateSignature!=0)||(!frame.visible&&!frame.draws.empty()))
        throw std::runtime_error("Original held-item HUD source is invalid.");
    std::uint64_t hash=14695981039346656037ull;
    const auto bytes=[&](const void* data,std::size_t size){
        const auto* first=static_cast<const unsigned char*>(data);
        for(std::size_t i=0;i<size;++i){hash^=first[i];hash*=1099511628211ull;}
    };
    const auto value=[&](const auto& item){bytes(&item,sizeof(item));};
    if(!frame.resources||!frame.resources->contentSignature)throw std::runtime_error("Held HUD has no complete original resource source.");
    if(!frame.inventoryResources||!frame.inventoryResources->contentSignature)
        throw std::runtime_error("Shop has no retained original inventory-art reader.");
    if(frame.visible!=(frame.hierarchy.earlyOwner==OriginalHudEarlyOwnerCpu::Shop)||
        frame.width!=frame.hierarchy.width||frame.height!=frame.hierarchy.height||
        frame.worldSeed!=frame.hierarchy.worldSeed||frame.simulationTime!=frame.hierarchy.simulationTime||
        frame.daylightTime!=frame.hierarchy.daylightTime)
        throw std::runtime_error("Shop lost its original DrawHud early-return hierarchy.");
    value(frame.resources->contentSignature);value(frame.inventoryResources->contentSignature);
    value(OriginalHudHierarchySignatureCpu(frame.hierarchy));value(frame.physicalShiftHeld);value(frame.inputStateSignature);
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
            !(draw.inventoryMesh?frame.inventoryResources->icons[draw.itemMesh]:frame.resources->icons[draw.itemMesh])||draw.width<=0||draw.height<=0))
            throw std::runtime_error("Held item mesh draw lost its real original source.");
        if(!std::isfinite(draw.imageAngle)||(draw.physicalImage&&!draw.artwork)||
            (draw.inventoryMesh&&draw.itemMesh==UINT32_MAX)||(draw.quarterTurn&&!draw.inventoryMesh)||
            (draw.originalQuadWorld&&(!quad||draw.artwork||draw.itemMesh!=UINT32_MAX)))
            throw std::runtime_error("Shop draw rotation/source identity is invalid.");
        for(const auto& row:draw.quadWorld.m)for(float f:row)
            if(!std::isfinite(f))throw std::runtime_error("Shop ObjectWorld is invalid.");
        value(draw.inventoryMesh);value(draw.quarterTurn);value(draw.imageAngle);value(draw.physicalImage);
        value(draw.originalQuadWorld);value(draw.quadWorld);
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
    return hash?hash:1;
}
}

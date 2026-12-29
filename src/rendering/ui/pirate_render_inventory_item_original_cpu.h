#pragma once
#include "pirate_ui_style.h"
#include "pirate_render_shop_hud_original_cpu.h"
#include "pirate_render_inventory_chart_resources_cpu.h"
#include "pirate_render_inventory_chart_frame_cpu.h"
namespace PirateRender
{
// Complete original Item page only. Six original tabs remain displayed;
// an unprepared page is Unknown at input, not a reduced replacement menu.
enum class OriginalInventoryPaletteCpu : std::uint8_t {
 Dark,Gold,Reload,Enemy,KeyActive,Panel,GridDisabled,RarityCommon,RarityUncommon,RarityRare,RarityEpic,
 Crew,BrassDim,Raised,GridCell,Fade,Hunger,Hull
};
inline DirectX::XMFLOAT4 OriginalInventoryColorCpu(OriginalInventoryPaletteCpu p,bool unicode)
{
    if(p==OriginalInventoryPaletteCpu::Hunger)return unicode?DirectX::XMFLOAT4{0.96f,0.56f,0.28f,1.0f}:DirectX::XMFLOAT4{0.94f,0.52f,0.34f,1.0f};
    if(p==OriginalInventoryPaletteCpu::Hull)return unicode?DirectX::XMFLOAT4{0.20f,0.82f,0.48f,1.0f}:DirectX::XMFLOAT4{0.12f,0.72f,0.38f,1.0f}; // Actual original bitmap mesh and LocalizedHudColor.
    return OriginalShopColorCpu(static_cast<OriginalShopPaletteCpu>(p),unicode);
}
template<class DrawSink>
auto InventoryWideWidth(DrawSink& draw,const wchar_t* text,float size,int)
    -> decltype(draw.InventoryWideTextWidth(text,size))
{ return draw.InventoryWideTextWidth(text,size); }
template<class DrawSink>
float InventoryWideWidth(DrawSink& draw,const wchar_t* text,float size,long)
{ return draw.HudXFromY(size*10.4f*std::wcslen(text)); }
template<class DrawSink>
void DrawInventoryWideWithin(DrawSink& draw,float x,float y,float width,const wchar_t* text,float size,OriginalInventoryPaletteCpu color)
{
    const float measured=InventoryWideWidth(draw,text,size,0);
    draw.DrawUnicodeHudLineCached(x,y,text,measured>width?size*width/measured:size,color);
}
template<class Draw>
auto DrawInventoryToken(Draw& draw,int index,float x,float y,float size,int)
    -> decltype(draw.HandbookToken(index,x,y,size))
{ return draw.HandbookToken(index,x,y,size); }
template<class Draw>
bool DrawInventoryToken(Draw&,int,float,float,float,long){return false;}

template<class DrawSink>
inline void DrawVoyageRegisterHeading(DrawSink& draw,const char* title)
{
    using P=OriginalInventoryPaletteCpu;
    const float size=draw.FitHudTextPixelSize(title,.213f,.070f,.00423f,.00225f);
    draw.DrawHudText(.098f,.105f,title,size,P::Reload);
}

template<class Draw>
auto InventoryTabIndicatorX(Draw& draw,float x,int) -> decltype(draw.InventoryTabIndicatorX(x))
{ return draw.InventoryTabIndicatorX(x); }
template<class Draw>
float InventoryTabIndicatorX(Draw&,float x,long){return x;}

template<class Draw>
auto UseRegisterInk(Draw& draw,float x,float y,float w,float h,bool shade,int)
    -> decltype(draw.RegisterInk(x,y,w,h,shade))
{ return draw.RegisterInk(x,y,w,h,shade); }
template<class Draw>
bool UseRegisterInk(Draw&,float,float,float,float,bool,long){return false;}

template<class Draw>
void DrawRegisterRule(Draw& draw,float x,float y,float w)
{
    using P=OriginalInventoryPaletteCpu;
    PirateUi::FolioRound(draw,P::BrassDim,x,y,w,.0015f,.00073f,.28f);
    PirateUi::FolioRound(draw,P::Gold,x,y,draw.HudXFromY(.022f),.002f,.00098f,.57f);
}

template<class Game,class Draw>
void DrawInventoryRegister(const Game& game,Draw& draw)
{
    using P=OriginalInventoryPaletteCpu;
    using Icon=typename Game::UnifiedUiIconType;
    const auto& state=game.CurrentState();
    draw.DrawHudQuad(P::Dark,0,0,1,1,.34f);
    if (state.inventoryTab!=Game::kInventoryTabChart || state.storageChestOpen)
    {
        if (!UseRegisterInk(draw,.022f,.121f,.956f,.764f,false,0))
            PirateUi::FolioRound(draw,P::Panel,.043f,.161f,.920f,.687f,.042f,.94f);
        if (!state.storageChestOpen && state.inventoryTab==Game::kInventoryTabItems)
            UseRegisterInk(draw,.653f,.227f,.331f,.416f,true,0);
    }
    UseRegisterInk(draw,.035f,.791f,.929f,.120f,true,0);
    PirateUi::FolioRound(draw,P::BrassDim,.110f,.825f,.796f,.0018f,.00088f,.3f);
    const auto close=PirateUi::InventoryCloseRect(draw.HudXFromY(1.f));
    const bool overClose=PirateUi::LedgerControlOver(draw,close.x,close.y,close.w,close.h);
    PirateUi::FolioRound(draw,overClose?P::Gold:P::BrassDim,close.x,close.y,close.w,close.h,close.h*.49f,overClose?.16f:0.f);
    const float closeSize=.00255f;
    PirateUi::FolioButtonLabel(draw,close.x+(close.w-draw.HudTextWidth("×",closeSize))*.5f,
        close.y+close.h*.5f,"×",closeSize,overClose?P::Gold:P::Reload,0);
    if(state.storageChestOpen){
        DrawVoyageRegisterHeading(draw,"SHIP STORAGE");
        return;
    }

    struct Tab { int page; float left,width; Icon icon; const char* title; };
    const Tab tabs[]={
        {Game::kInventoryTabItems,Game::kInventoryTabItemsLeft,Game::kInventoryTabItemsWidth,Icon::Backpack,"CAPTAIN LOADOUT"},
        {Game::kInventoryTabAttributes,Game::kInventoryTabAttributesLeft,Game::kInventoryTabAttributesWidth,Icon::Captain,"CAPTAIN PROFILE"},
        {Game::kInventoryTabShip,Game::kInventoryTabShipLeft,Game::kInventoryTabShipWidth,Icon::Ship,"SHIP MANAGEMENT"},
        {Game::kInventoryTabCrew,Game::kInventoryTabCrewLeft,Game::kInventoryTabCrewWidth,Icon::Crew,"CREW ROSTER"},
        {Game::kInventoryTabChart,Game::kInventoryTabChartLeft,Game::kInventoryTabChartWidth,Icon::Chart,"SEA CHART"},
        {Game::kInventoryTabWeaponSkills,Game::kInventoryTabWeaponSkillsLeft,Game::kInventoryTabWeaponSkillsWidth,Icon::Weapons,"WEAPON MASTERY"}
    };
    const float railLeft=tabs[0].left-.005f;
    const float railWidth=tabs[5].left+tabs[5].width+.005f-railLeft;
    UseRegisterInk(draw,railLeft-.018f,Game::kInventoryTabTop-.018f,railWidth+.036f,Game::kInventoryTabHeight+.039f,true,0);
    PirateUi::FolioRound(draw,P::BrassDim,railLeft,Game::kInventoryTabTop+Game::kInventoryTabHeight-.0048f,
        railWidth,.00165f,.00082f,.35f);
    float activeCenter=tabs[0].left+tabs[0].width*.5f;
    for(const Tab& tab:tabs){
        const bool active=tab.page==state.inventoryTab;
        if(active){DrawVoyageRegisterHeading(draw,tab.title);activeCenter=tab.left+tab.width*.5f;}
        draw.DrawInventoryIconTab(tab.left,Game::kInventoryTabTop,tab.width,Game::kInventoryTabHeight,tab.icon,active);
    }
    const float marker=InventoryTabIndicatorX(draw,activeCenter,0);
    PirateUi::FolioRound(draw,P::Gold,marker-.0155f,Game::kInventoryTabTop+Game::kInventoryTabHeight-.0051f,
        .031f,.002f,.001f);
}

template<class DrawSink>
inline void ProduceOriginalInventoryInventoryRegionCpu(DrawSink& draw,float left,float top,float,float,const char* title,bool enabled=true)
{
    using P=OriginalInventoryPaletteCpu;
    if(title)draw.DrawHudText(left+draw.HudXFromY(.018f),top+.006f,title,.00210f,enabled?P::Reload:P::BrassDim);
}
template<class DrawSink>
inline void ProduceOriginalInventoryInventoryIconTabCpu(DrawSink& draw,float left,float top,float width,float height,typename DrawSink::UnifiedIcon icon,bool active)
{
    using P=OriginalInventoryPaletteCpu;
    using Icon=typename DrawSink::UnifiedIcon;
    const int token=icon==Icon::Backpack?0:icon==Icon::Captain?1:icon==Icon::Ship?2:icon==Icon::Crew?3:icon==Icon::Chart?4:5;
    constexpr const char* labels[]={"PACK","ATTRIBUTES","SHIP","CREW","CHART","SKILLS"};
    const bool hover=PirateUi::LedgerControlOver(draw,left,top,width,height);
    const bool pressed=hover&&draw.LeftHeld();
    const char* label=labels[token];
    const float size=draw.FitHudTextPixelSize(label,width-.008f,.040f,.00246f,.00132f);
    const float cx=left+width*.5f;
    const float textWidth=draw.HudTextWidth(label,size);
    const float cy=top+height*.50f+(pressed?.0011f:0.f);
    if(hover || active)
        PirateUi::FolioRound(draw,active?P::Gold:P::Crew,left+.005f,top+.010f,width-.010f,height-.018f,.025f,
            pressed?.37f:hover?.27f:.15f);
    PirateUi::FolioButtonLabel(draw,cx-textWidth*.5f,cy,label,size,active||hover?P::Gold:P::Reload,0);


}

template<class DrawSink>
inline void ProduceOriginalInventoryEquipmentPlaceholderIconCpu(DrawSink& draw,typename DrawSink::EquipmentIcon icon,float centerX,float centerY,float sizeY)
{
    constexpr int iconCount = 4;
    const int atlasIndex = static_cast<int>(icon);
    const bool texture = draw.HasEquipmentArtwork();
    if (atlasIndex < 0 || atlasIndex >= iconCount || !texture) return;

    constexpr float columns = 4.0f;
    constexpr float insetU = 1.0f / 1024.0f;
    constexpr float insetV = 1.0f / 256.0f;
    draw.InventoryAtlas(false,
        centerX,
        centerY,
        draw.HudXFromY(sizeY),
        sizeY,
        static_cast<float>(atlasIndex) / columns + insetU,
        insetV,
        static_cast<float>(atlasIndex + 1) / columns - insetU,
        1.0f - insetV);

}

template<class DrawSink>
inline void ProduceOriginalInventorySmallMenuButtonCpu(DrawSink& draw,float left,float top,float width,float height,const char* label,bool active=false,int iconIndex=-1)
{
    const bool hovered=PirateUi::LedgerControlOver(draw,left,top,width,height);
    const bool pressed=hovered && draw.LeftHeld();
    PirateUi::LedgerButtonFace(draw,left,top,width,height,active,hovered,pressed,OriginalInventoryPaletteCpu::Panel);
    const bool hasIcon = iconIndex >= 0 && draw.HasMenuArtwork();
    const float iconSize = hasIcon ? std::min(height * 0.48f, 0.021f) : 0.0f;
    const float iconSpace = hasIcon ? draw.HudXFromY(iconSize + 0.009f) : 0.0f;
    const float horizontalPadding = draw.LargeUi() ? 0.012f : 0.018f;
    const float verticalPadding = draw.LargeUi() ? 0.008f : 0.012f;
    const float desiredSize = draw.LargeUi() ? 0.00208f : 0.00192f;
    const float minimumSize = draw.LargeUi() ? 0.00108f : 0.00090f;
    float textSize = draw.FitHudTextPixelSize(label, width - draw.HudXFromY(horizontalPadding) - iconSpace, height - verticalPadding, desiredSize, minimumSize);
    if (draw.LargeUi())
    {
        // DrawHudText applies the debug readability scale, so compensate here to
        // keep the fitted label inside its button while retaining the larger target.
        textSize /= 1.16f;
    }
    const float textWidth = draw.HudTextWidth(label, textSize);
    const float groupWidth = iconSpace + textWidth;
    const float groupLeft = left + std::max(draw.HudXFromY(0.006f), (width - groupWidth) * 0.5f);
    if (hasIcon)
    {
        draw.DrawMenuAtlasIcon(iconIndex, groupLeft + draw.HudXFromY(iconSize * 0.5f), top + height * 0.5f, iconSize);
    }
    PirateUi::FolioButtonLabel(draw,groupLeft+iconSpace,top+height*.5f,label,textSize,
        active||hovered?OriginalInventoryPaletteCpu::Gold:OriginalInventoryPaletteCpu::Reload,0);

}


template<class Draw>
void DrawInventorySlotButton(Draw& draw,const PirateUi::Rect& box,bool selected,bool hover,OriginalInventoryPaletteCpu accent)
{
    using P = OriginalInventoryPaletteCpu;
    const bool pressed = hover && draw.LeftHeld();
    const float rim = selected || hover ? .0030f : .00165f;
    const float side = draw.HudXFromY(rim);
    const float top = rim + (pressed ? .0020f : 0.f);
    const float bottom = rim + (pressed ? 0.f : .0032f);
    const float radius = std::min(.009f,box.h*.21f);
    PirateUi::FolioRound(draw,hover ? P::Reload : accent,box.x,box.y,box.w,box.h,radius,
        hover || selected ? .98f : .58f);
    PirateUi::FolioRound(draw,P::Raised,box.x+side,box.y+top,box.w-2.f*side,box.h-top-bottom,radius-rim);
    PirateUi::FolioRound(draw,hover ? P::Reload : selected ? P::Gold : P::Crew,
        box.x+side,box.y+top,box.w-2.f*side,box.h-top-bottom,radius-rim,hover ? .24f : selected ? .14f : .13f);
}

template<class Game>
auto InventoryWearableBlockReason(const Game& game,int item,int equippedSlot,int)
    -> decltype(game.InventoryContainerHasItems(0),game.CanReduceHeldItemSlotsTo(game.HeldItemSlotCountForWearables(0,0,0)),
        static_cast<const wchar_t*>(nullptr))
{
    using Kind = typename Game::ItemKindType;
    using Lang = typename Game::GameLanguageType;
    const auto& worn = game.CurrentState().playerEquipment;
    int replacement = -1;
    if (equippedSlot < 0)
    {
        const auto kind = game.Item(item).kind;
        if (kind != Kind::Clothing && kind != Kind::Pocket) return nullptr;
        equippedSlot = kind == Kind::Clothing ? 0 : worn.pocketA < 0 ? 1 : 2;
        replacement = item;
    }
    if (equippedSlot > 2) return nullptr;
    const auto lang = game.Language();
    const int container = equippedSlot == 0 ? Game::kInventoryContainerClothing :
        equippedSlot == 1 ? Game::kInventoryContainerPocketA : Game::kInventoryContainerPocketB;
    if (game.IsValidItemIndex(game.PlayerEquipmentUiItemIndex(equippedSlot)) && game.InventoryContainerHasItems(container))
        return lang == Lang::English ? L"Empty the worn storage first" :
            lang == Lang::Japanese ? L"装備中の収納を空にしてください" : L"请先清空这件装备内的物品";
    const int hands = game.HeldItemSlotCountForWearables(equippedSlot == 0 ? replacement : worn.clothing,
        equippedSlot == 1 ? replacement : worn.pocketA,equippedSlot == 2 ? replacement : worn.pocketB);
    if (!game.CanReduceHeldItemSlotsTo(hands))
        return lang == Lang::English ? L"Clear the extra quick slots first" :
            lang == Lang::Japanese ? L"減る分のクイックスロットを空にしてください" : L"请先清空将移除的快捷栏";
    return nullptr;
}
template<class Game>
const wchar_t* InventoryWearableBlockReason(const Game&,int,int,long) { return nullptr; }

template<class Draw>
void DrawInventoryGridArt(Draw& draw,int item,bool rotated,const PirateUi::Rect& rect,bool selected,int count)
{
    const float insetY = .0036f;
    const float insetX = draw.HudXFromY(insetY);
    draw.DrawInventoryItemIconGlyph(item,rotated,rect.x+insetX,rect.y+insetY,
        rect.w-2.f*insetX,rect.h-2.f*insetY,selected);
    if (count >= 0)
    {
        char digits[12]{};
        std::snprintf(digits,sizeof(digits),"%d",count);
        const float size = .00125f;
        const float right = rect.x+rect.w-draw.HudXFromY(.0035f);
        draw.DrawHudText(right-draw.HudTextWidth(digits,size),rect.y+rect.h-.019f,
            digits,size,OriginalInventoryPaletteCpu::Gold);
    }
}

template<class Game,class Draw>
void DrawInventoryGridDrag(const Game& game,Draw& draw,bool lifted)
{
    using P = OriginalInventoryPaletteCpu;
    const auto& state = game.CurrentState();
    const int slot = state.inventoryDragSlot;
    const int held = state.inventoryDragHeldSlot;
    const bool fromPack = slot >= 0 && slot < static_cast<int>(state.inventory.size());
    if (!fromPack && !game.IsValidHeldItemSlotIndex(held)) return;
    const int item = state.inventoryDragSourceItem;
    if (!game.IsValidItemIndex(item)) return;

    auto size = game.ItemBackpackGridSize(item);
    if (state.inventoryDragRotated) std::swap(size.width,size.height);
    const int container = state.inventoryDragOverGrid ? state.inventoryDragContainer :
        (fromPack ? state.inventoryContainer[slot] : Game::kInventoryContainerBackpack);
    const float cellY = game.InventoryContainerUiCellY(container,draw.HudXFromY(1.f));
    const float gapY = Game::kBackpackUiGapY;
    const float stepY = cellY+gapY;
    const float stepX = draw.HudXFromY(stepY);
    const float cellX = draw.HudXFromY(cellY);
    const float width = draw.HudXFromY(size.width*stepY-gapY);
    const float height = size.height*stepY-gapY;
    const bool fits = state.inventoryDragFits;
    const P signal = fits ? P::Hull : P::Enemy;
    PirateUi::Rect target{0.f,0.f,width,height};
    if (state.inventoryDragOverGrid)
    {
        // The input resolver owns even negative top-left cells for a partial overhang.
        target.x = game.ActiveInventoryContainerUiLeft(state.inventoryDragContainer)+state.inventoryDragHoverX*stepX;
        target.y = game.ActiveInventoryContainerUiTop(state.inventoryDragContainer)+state.inventoryDragHoverY*stepY;
        for (int row=0;row<size.height;++row)
            for (int col=0;col<size.width;++col)
                draw.DrawHudQuad(signal,target.x+col*stepX,target.y+row*stepY,cellX,cellY,fits?.28f:.35f);
    }

    if (lifted)
    {
        const PirateUi::Rect iconRect{
            state.inventoryDragPointerX-state.inventoryDragGrabX*width,
            state.inventoryDragPointerY-state.inventoryDragGrabY*height,width,height};
        int count = -1;
        if (game.ItemIconShowsChargeCount(item))
            count = fromPack ? game.ItemIconChargeCount(item,state.inventoryCharges[slot])
                             : game.HeldItemIconChargeCount(state.heldItemSlots[held],item);
        DrawInventoryGridArt(draw,item,state.inventoryDragRotated,iconRect,true,count);
    }
    if (!state.inventoryDragOverGrid) return;

    // A solid outline means placeable. Broken edges keep a conflict readable
    // on top of painted equipment, including where the footprint overhangs.
    const float lineY = .0032f;
    const float lineX = draw.HudXFromY(lineY);
    const int horizontalSpans = fits ? 1 : 2*size.width;
    const int verticalSpans = fits ? 1 : 2*size.height;
    const float intervalX = width/horizontalSpans;
    const float intervalY = height/verticalSpans;
    const float gapX = fits ? 0.f : draw.HudXFromY(gapY);
    const float endGapY = fits ? 0.f : gapY;
    for (int span=0;span<horizontalSpans;++span)
    {
        const float x = target.x+span*intervalX;
        const float length = intervalX-(span+1<horizontalSpans ? gapX : 0.f);
        draw.DrawHudQuad(signal,x,target.y,length,lineY);
        draw.DrawHudQuad(signal,x,target.y+height-lineY,length,lineY);
    }
    for (int span=0;span<verticalSpans;++span)
    {
        const float y = target.y+span*intervalY;
        const float length = intervalY-(span+1<verticalSpans ? endGapY : 0.f);
        draw.DrawHudQuad(signal,target.x,y,lineX,length);
        draw.DrawHudQuad(signal,target.x+width-lineX,y,lineX,length);
    }
}

template<class GameFunctions,class DrawSink>
inline void ProduceOriginalInventoryItemOverlayCpu(const GameFunctions& game,DrawSink& draw)
{
    using EquipmentPlaceholderIcon=typename GameFunctions::EquipmentPlaceholderIconType;
    using HeldItemSlot=typename GameFunctions::HeldItemSlotType;
    using ItemGridSize=typename GameFunctions::ItemGridSizeType;
    using ShipStation=typename GameFunctions::ShipStationType;
    using ShipStationKind=typename GameFunctions::ShipStationKindType;
    using ItemDef=typename GameFunctions::ItemDefType;
    using ItemKind=typename GameFunctions::ItemKindType;
    using WeaponAffix=typename GameFunctions::WeaponAffixType;
    using GameLanguage=typename GameFunctions::GameLanguageType;
    const auto& state=game.CurrentState();
    if (!state.inventoryOpen)
    {
        return;
    }
    const bool lifted = state.inventoryDragging && state.inventoryDragMoved;
    const bool showPlacement = lifted || state.inventoryClickCarry;

    DrawInventoryRegister(game,draw);
    char line[128]{};
    wchar_t localizedLine[384]{};

    if (state.inventoryTab == GameFunctions::kInventoryTabItems)
    {
        using P = OriginalInventoryPaletteCpu;
        constexpr float equipmentLeft = .098f;
        constexpr float headingY = .224f;
        const bool picking = !showPlacement;
        if (!state.storageChestOpen)
        {
            draw.DrawHudText(GameFunctions::kPlayerEquipmentUiLeft,headingY,
                game.Language()==GameLanguage::English ? "GEAR" : "CAPTAIN GEAR",.00276f,P::Reload);
            DrawRegisterRule(draw,GameFunctions::kPlayerEquipmentUiLeft,headingY+.039f,.085f);
        }

        auto drawEmptyEquipIcon = [&](int slot, float left, float top, float width, float height)
        {
            static constexpr std::array<EquipmentPlaceholderIcon, 5> slotIcons{{
                EquipmentPlaceholderIcon::Tunic,
                EquipmentPlaceholderIcon::Pouch,
                EquipmentPlaceholderIcon::Pouch,
                EquipmentPlaceholderIcon::Grapple,
                EquipmentPlaceholderIcon::Charm}};
            const float cx = left + width * 0.5f;
            draw.DrawEquipmentPlaceholderIcon(
                slotIcons[static_cast<size_t>(std::clamp(slot, 0, 4))],
                cx,
                top + height * 0.5f,
                height * 0.94f);
        };
        const int selectedSlot = std::clamp(state.inventorySelection, 0, static_cast<int>(state.inventory.size()) - 1);
        const bool inspectingEquipment = state.inventorySelectedEquipmentSlot >= 0;
        const int selectedItem = inspectingEquipment
            ? game.PlayerEquipmentUiItemIndex(state.inventorySelectedEquipmentSlot)
            : state.inventory[static_cast<size_t>(selectedSlot)];
        const int destination = state.inventorySelectionReady && !inspectingEquipment && game.IsValidItemIndex(selectedItem)
            ? PirateUi::GearDestination(game.Item(selectedItem).kind,state.playerEquipment.pocketA < 0) : -1;
        constexpr const char* gearNames[]={"CLOTHING","POCKET A","POCKET B","GRAPPLE","TRINKET"};
        auto drawEquipSlot = [&](int slot, int itemIndex)
        {
            const float left = GameFunctions::kPlayerEquipmentUiLeft;
            const float top = GameFunctions::kPlayerEquipmentUiTop + static_cast<float>(slot) * GameFunctions::kPlayerEquipmentUiSlotStep;
            const bool active = game.IsValidItemIndex(itemIndex);
            const PirateUi::Rect box{left,top,
                GameFunctions::kPlayerEquipmentUiSlotWidth,GameFunctions::kPlayerEquipmentUiSlotHeight};
            const bool selected = active && state.inventorySelectedEquipmentSlot == slot;
            const bool linked = slot == destination;
            const bool acceptsCarry = linked && showPlacement && state.inventoryDragSlot == selectedSlot &&
                !InventoryWearableBlockReason(game,selectedItem,-1,0);
            const bool hovered = ((active && picking) || acceptsCarry) && PirateUi::LedgerControlOver(draw,box.x,box.y,box.w,box.h);
            if (active || linked)
                DrawInventorySlotButton(draw,box,selected || linked,hovered,selected || linked ? P::Gold : P::Crew);
            else
                PirateUi::FolioRound(draw,P::Dark,box.x,box.y,box.w,box.h,.021f,.58f);
            const auto slotName = game.ThemedHudWideText(gearNames[slot]);
            const float labelSize = linked ? .00208f : .00168f;
            const float labelWidth = std::min(.062f,InventoryWideWidth(draw,slotName.c_str(),labelSize,0));
            DrawInventoryWideWithin(draw,box.x-.009f-labelWidth,box.y+.024f,labelWidth,
                slotName.c_str(),labelSize,linked ? P::Gold : P::BrassDim);
            if (active)
            {
                draw.DrawItemIconGlyph(
                    itemIndex,
                    left + 0.005f,
                    top + 0.006f,
                    GameFunctions::kPlayerEquipmentUiSlotWidth - 0.010f,
                    0.043f,
                    selected || hovered);
            }
            else
            {
                drawEmptyEquipIcon(slot, left + 0.004f, top + 0.004f, GameFunctions::kPlayerEquipmentUiSlotWidth - 0.008f, 0.050f);
            }
        };
        if (!state.storageChestOpen)
        {
        drawEquipSlot(0, state.playerEquipment.clothing);
        drawEquipSlot(1, state.playerEquipment.pocketA);
        drawEquipSlot(2, state.playerEquipment.pocketB);
        drawEquipSlot(3, state.playerEquipment.grapple);
        drawEquipSlot(4, state.playerEquipment.trinket);

        if (game.IsValidItemIndex(state.playerEquipment.clothing) || game.IsValidItemIndex(state.playerEquipment.pocketA) ||
            game.IsValidItemIndex(state.playerEquipment.pocketB) || game.IsValidItemIndex(state.playerEquipment.grapple) ||
            game.IsValidItemIndex(state.playerEquipment.trinket))
        {
            const auto lang = game.Language();
            const wchar_t* hint = lang == GameLanguage::English ? L"Click gear to inspect · Double-click to remove" :
                lang == GameLanguage::Japanese ? L"装備をクリックで詳細、ダブルクリックで外す" : L"单击装备查看 · 双击卸下";
            DrawInventoryWideWithin(draw,GameFunctions::kPlayerEquipmentUiLeft,.783f,.295f,hint,.00161f,P::Reload);
        }
        const float portraitHeight = std::min(.459f,.147f / draw.HudXFromY(.5f));
        constexpr float feetY = .659f;
        UseRegisterInk(draw,.170f,feetY-.026f,.125f,.060f,true,0);
        draw.DrawCaptainPreview(.232f,feetY,portraitHeight);
        {
            const float left=.307f;
            const std::wstring name=state.captainName[0]?std::wstring(state.captainName):game.ThemedHudWideText("CAPTAIN");
            DrawInventoryWideWithin(draw,left,.301f,.105f,name.c_str(),.00290f,P::Reload);
            const std::wstring level=game.ThemedHudWideText("LEVEL")+L" "+std::to_wstring(state.playerStats.level);
            DrawInventoryWideWithin(draw,left,.360f,.106f,level.c_str(),.00200f,P::Gold);
            const std::wstring health=game.ThemedHudWideText("HP")+L"  "+std::to_wstring(state.playerHealth)+L" / "+std::to_wstring(state.playerMaxHealth);
            DrawInventoryWideWithin(draw,left,.408f,.106f,health.c_str(),.00187f,
                state.playerHealth*4 < state.playerMaxHealth ? P::Enemy : P::Reload);
        }

        draw.DrawHudText(equipmentLeft + 0.020f, 0.678f,
            game.Language()==GameLanguage::English ? "QUICK BAR" : "QUICK ACCESS", 0.00210f, P::Reload);
        const int quickSlotCount = game.PlayerHeldItemSlotCount();
        const bool compactQuickSlots = quickSlotCount > 6;
        const float quickSlotStep = compactQuickSlots ? 0.028f : 0.044f;
        const float quickSlotWidth = compactQuickSlots ? 0.024f : 0.038f;
        for (int i = 0; i < quickSlotCount; ++i)
        {
            const float x = equipmentLeft + 0.020f + static_cast<float>(i) * quickSlotStep;
            const HeldItemSlot& slot = state.heldItemSlots[static_cast<size_t>(i)];
            const bool selected = i == state.heldItemSlot;
            const bool dragTarget = showPlacement && !state.inventoryDragOverGrid &&
                state.inventoryDragHoverX == -2 && state.inventoryDragHoverY == i;
            const int heldItemIndex = game.HeldItemIndex(slot);
            const bool flameAffix = (game.HeldItemAffixes(slot) & game.WeaponAffixMask(WeaponAffix::Fire)) != 0u;
            const bool hover = picking && PirateUi::LedgerControlOver(draw,x-.003f,.710f,quickSlotStep,.060f);
            P edge = selected || flameAffix ? P::Gold : P::Crew;
            if (dragTarget && game.IsValidItemIndex(state.inventoryDragSourceItem))
            {
                const auto kind = game.Item(state.inventoryDragSourceItem).kind;
                // An occupied hand can require spare pack space. Amber marks a swap attempt.
                if (kind == ItemKind::QuestItem) edge = P::Enemy;
                else if (state.inventoryDragHeldSlot >= 0 || (!game.IsValidItemIndex(heldItemIndex) && kind != ItemKind::Grapple)) edge = P::Hull;
                else edge = P::Gold;
            }
            DrawInventorySlotButton(draw,{x,.714f,quickSlotWidth,.052f},selected || dragTarget,hover,edge);
            if (game.IsValidItemIndex(heldItemIndex) && !(lifted && state.inventoryDragHeldSlot==i))
            {
                const float iconInset = compactQuickSlots ? 0.003f : 0.006f;
                draw.DrawItemIconGlyph(heldItemIndex, x + iconInset, 0.724f, quickSlotWidth - iconInset * 2.0f, 0.030f, selected || hover);
                if (game.ItemIconShowsChargeCount(heldItemIndex))
                {
                    char countText[8]{};
                    std::snprintf(countText, sizeof(countText), "%d", game.HeldItemIconChargeCount(slot, heldItemIndex));
                    draw.DrawHudText(
                        x + quickSlotWidth - (compactQuickSlots ? 0.010f : 0.013f),
                        0.746f,
                        countText,
                        compactQuickSlots ? 0.00082f : 0.0010f,
                        selected ? OriginalInventoryPaletteCpu::Gold : OriginalInventoryPaletteCpu::Reload);
                }
            }
            char key[4]{};
            std::snprintf(key, sizeof(key), "%d", i + 1);
            if (game.IsValidItemIndex(heldItemIndex))
                draw.DrawHudText(x+.003f,.717f,key,.00128f,selected ? P::Gold : P::Reload);
            else
            {
                const float keySize = .00210f;
                PirateUi::FolioButtonLabel(draw,x+(quickSlotWidth-draw.HudTextWidth(key,keySize))*.5f,.740f,
                    key,keySize,selected ? P::Gold : P::Reload,0);
            }
        }
        }

        auto usableCells = [&](int container)
        {
            const ItemGridSize shape = game.InventoryContainerGridSize(container);
            int count = 0;
            for (int y = 0; y < shape.height; ++y)
                for (int x = 0; x < shape.width; ++x)
                    count += game.InventoryContainerCellActive(container,x,y) ? 1 : 0;
            return count;
        };
        if (!state.storageChestOpen)
        {
            int carriedCells = 0;
            for (int container = GameFunctions::kInventoryContainerBackpack; container <= GameFunctions::kInventoryContainerPocketB; ++container)
                carriedCells += usableCells(container);
            int usedCells = 0;
            for (int slot = 0; slot < static_cast<int>(state.inventory.size()); ++slot)
            {
                if (!game.IsValidItemIndex(state.inventory[slot])) continue;
                const int container = state.inventoryContainer[slot];
                if (state.inventoryGridX[slot] < 0 || state.inventoryGridY[slot] < 0) continue;
                if (container < GameFunctions::kInventoryContainerBackpack || container > GameFunctions::kInventoryContainerPocketB ||
                    !game.InventorySlotMatchesContainer(slot, container)) continue;
                const ItemGridSize size = game.InventorySlotGridSize(slot);
                usedCells += size.width * size.height;
            }
            const auto lang = game.Language();
            const float left = GameFunctions::kBackpackUiLeft;
            draw.DrawHudText(left,headingY,"BACKPACK",.00276f,P::Reload);
            DrawRegisterRule(draw,left,headingY+.039f,.14f);
            const int freeCells = std::max(0,carriedCells-usedCells);
            const wchar_t* freeFormat = lang == GameLanguage::English ? L"%d of %d cells free" :
                lang == GameLanguage::Japanese ? L"空き %d / %d マス" : L"空余 %d / %d 格";
            std::swprintf(localizedLine,std::size(localizedLine),freeFormat,freeCells,carriedCells);
            const float cellY = game.InventoryContainerUiCellY(GameFunctions::kInventoryContainerBackpack,draw.HudXFromY(1.f));
            const float gridWidth = draw.HudXFromY(8*cellY + 7*GameFunctions::kBackpackUiGapY);
            DrawInventoryWideWithin(draw,left,.269f,gridWidth,localizedLine,.00185f,freeCells ? P::Reload : P::Hunger);

            const float load = game.PlayerEncumbranceRatio();
            const auto weightColor = load >= 2.f ? P::Enemy : load >= 1.5f ? P::Hunger : load > 1.f ? P::Gold : P::Reload;
            const std::wstring weight = game.ThemedHudWideText("LOAD");
            std::swprintf(localizedLine,std::size(localizedLine),L"%ls  %.1f / %.1f kg",weight.c_str(),
                game.PlayerCarriedWeightKg(),game.PlayerCarryCapacityKg());
            const float statWidth = left - .307f - .009f;
            DrawInventoryWideWithin(draw,.307f,.463f,statWidth,localizedLine,.00172f,weightColor);
            if (game.NavalTestActive() || load > 1.f)
            {
                const char* status = game.NavalTestActive() ? "TEST - NO WEIGHT LIMIT" : load >= 2.f ? "IMMOBILE - DROP OR STORE ITEMS" :
                    load >= 1.5f ? "HEAVY - RUN DISABLED" : "OVERWEIGHT";
                const auto label = game.ThemedHudWideText(status);
                DrawInventoryWideWithin(draw,.307f,.508f,statWidth,label.c_str(),.00160f,weightColor);
            }
        }

        if (state.storageChestOpen)
        {
            const float left = game.ActiveInventoryContainerUiLeft(GameFunctions::kInventoryContainerClothing);
            draw.DrawHudText(left,headingY,"WORN STORAGE",.00276f,P::Reload);
            if (!game.IsValidItemIndex(state.playerEquipment.clothing) && !game.IsValidItemIndex(state.playerEquipment.pocketA) &&
                !game.IsValidItemIndex(state.playerEquipment.pocketB))
                draw.DrawHudText(left,.273f,"EMPTY",.00165f,P::RarityCommon);
        }
        // Input gives earlier containers priority. Paint them last so their empty cells and button hits agree.
        for (int container = GameFunctions::kInventoryContainerCount-1; container >= 0; --container)
        {
            if (!game.InventoryUiContainerVisible(container)) continue;
            const ItemGridSize containerSize = game.InventoryContainerGridSize(container);
            if (containerSize.width <= 0 || containerSize.height <= 0) continue;
            const char* containerLabel = "POCKET B";
            const char* chestTitle = nullptr;
            if (container == GameFunctions::kInventoryContainerShipChest)
            {
                const auto activeChest = std::find_if(
                    state.shipStations.begin(),
                    state.shipStations.end(),
                    [&state](const ShipStation& station)
                    {
                        return station.kind == ShipStationKind::StorageChest &&
                            station.stableId == state.activeStorageChestId;
                    });
                const bool fixed = activeChest != state.shipStations.end() && activeChest->builtIn;
                chestTitle = fixed ? "FIXED CHEST" : "SHIP CHEST";
            }
            else if (container == GameFunctions::kInventoryContainerBackpack) containerLabel = "MAIN PACK  8 X 6";
            else if (container == GameFunctions::kInventoryContainerClothing) containerLabel = "CLOTHING";
            else if (container == GameFunctions::kInventoryContainerPocketA) containerLabel = "POCKET A";
            const float containerLeft = game.ActiveInventoryContainerUiLeft(container);
            const float containerTop = game.ActiveInventoryContainerUiTop(container);
            const int drawWidth = containerSize.width;
            const int drawHeight = containerSize.height;
            const float labelTop = containerTop - .030f;
            const float cellY = game.InventoryContainerUiCellY(container,draw.HudXFromY(1.f));
            const float gapY = GameFunctions::kBackpackUiGapY;
            const float pitchY = cellY+gapY, pitchX = draw.HudXFromY(pitchY);
            const float cellX = draw.HudXFromY(cellY);
            if (state.storageChestOpen && (chestTitle || container == GameFunctions::kInventoryContainerBackpack))
            {
                draw.DrawHudText(containerLeft,headingY,chestTitle ? chestTitle : "MAIN PACK",.00276f,P::Reload);
                std::swprintf(localizedLine,std::size(localizedLine),L"%d × %d",drawWidth,drawHeight);
                DrawInventoryWideWithin(draw,containerLeft,labelTop,.14f,localizedLine,.00178f,P::Reload);
            }
            else if (container != GameFunctions::kInventoryContainerBackpack)
                draw.DrawHudText(containerLeft,labelTop,containerLabel,.00173f,P::Reload);
            const float gridW = draw.HudXFromY(drawWidth*pitchY-gapY);
            const float gridH = drawHeight*pitchY-gapY;
            if (picking) PirateUi::LedgerBlockUnder(draw,containerLeft,containerTop,gridW,gridH);
            const float recessX = draw.HudXFromY(.005f);
            PirateUi::FolioRound(draw,P::Dark,containerLeft-recessX,containerTop-.005f,
                gridW+2*recessX,gridH+.010f,.010f,.64f);
            for (int row = 0; row < drawHeight; ++row)
            {
                for (int column = 0; column < drawWidth; ++column)
                {
                    const float x = containerLeft + column*pitchX;
                    const float y = containerTop + row*pitchY;
                    const bool active = game.InventoryContainerCellActive(container, column, row);
                    if (active)
                        PirateUi::FolioRound(draw,P::Crew,x,y,cellX,cellY,.0047f,.22f);
                    else
                    {
                        // A cutout in a shaped pocket cannot receive an item.
                        const float dash = draw.HudXFromY(.012f);
                        draw.DrawHudQuad(P::RarityCommon,x+(cellX-dash)*.5f,y+cellY*.5f,
                            dash,.0024f,.43f);
                    }
                }
            }

            for (int slot = 0; slot < static_cast<int>(state.inventory.size()); ++slot)
            {
                const int itemIndex = state.inventory[static_cast<size_t>(slot)];
                if (!game.IsValidItemIndex(itemIndex)) continue;
                const ItemGridSize size = game.InventorySlotGridSize(slot);
                const int gridX = state.inventoryGridX[static_cast<size_t>(slot)];
                const int gridY = state.inventoryGridY[static_cast<size_t>(slot)];
                if (!game.InventorySlotMatchesContainer(slot,container)) continue;
                if (gridX < 0 || gridY < 0) continue;
                const float x = containerLeft + gridX*pitchX;
                const float y = containerTop + gridY*pitchY;
                const float width = draw.HudXFromY(size.width*pitchY-gapY);
                const float height = size.height*pitchY-gapY;
                if (lifted && slot == state.inventoryDragSlot) continue;
                const bool selected = state.inventorySelectedEquipmentSlot<0 && slot == state.inventorySelection;
                bool hovered = false;
                if (picking)
                {
                    const float halfY = GameFunctions::kBackpackUiGapY*.5f;
                    const float halfX = draw.HudXFromY(halfY);
                    const float l = gridX > 0 ? halfX : 0.f, r = gridX+size.width < containerSize.width ? halfX : 0.f;
                    const float t = gridY > 0 ? halfY : 0.f, b = gridY+size.height < containerSize.height ? halfY : 0.f;
                    hovered = PirateUi::LedgerControlOver(draw,x-l,y-t,width+l+r,height+t+b);
                }
                DrawInventorySlotButton(draw,{x,y,width,height},selected,hovered,selected ? P::Gold : P::Crew);
                const int count = game.ItemIconShowsChargeCount(itemIndex)
                    ? game.ItemIconChargeCount(itemIndex,state.inventoryCharges[slot]) : -1;
                DrawInventoryGridArt(draw,itemIndex,state.inventoryGridRotated[slot],{x,y,width,height},selected || hovered,count);
            }
        }

        const bool aimingDrop = state.inventoryDragHoverX == -3 && state.inventoryDragHoverY == -3;
        const bool placingItem = lifted || (state.inventoryClickCarry && (state.inventoryDragOverGrid || aimingDrop));
        if (!state.storageChestOpen && placingItem && game.IsWalkMode() && game.IsValidItemIndex(state.inventoryDragSourceItem) &&
            game.Item(state.inventoryDragSourceItem).kind != ItemKind::QuestItem)
        {
            const bool dropTarget = !state.inventoryDragOverGrid &&
                state.inventoryDragHoverX == -3 && state.inventoryDragHoverY == -3;
            const float x=GameFunctions::kInventoryWorldDropLeft,y=GameFunctions::kInventoryWorldDropTop;
            const float width=GameFunctions::kInventoryWorldDropWidth,height=GameFunctions::kInventoryWorldDropHeight;
            PirateUi::FolioButtonFace(draw,x,y,width,height,dropTarget,false,false,OriginalInventoryPaletteCpu::Panel);
            const char* label=dropTarget?"DROP":"TO WORLD";
            const float size=draw.FitHudTextPixelSize(label,width-.009f,height-.010f,.00152f,.00094f);
            draw.DrawHudText(x+(width-draw.HudTextWidth(label,size))*.5f,y+.009f,label,size,
                dropTarget?OriginalInventoryPaletteCpu::Enemy:OriginalInventoryPaletteCpu::Reload);
        }

        const uint32_t selectedAffixes = inspectingEquipment
            ? (state.inventorySelectedEquipmentSlot == 3
                ? state.playerEquipment.grappleAffixes
                : (state.inventorySelectedEquipmentSlot == 4 ? state.playerEquipment.trinketAffixes : 0u))
            : state.inventoryAffixes[static_cast<size_t>(selectedSlot)];
        if (!state.storageChestOpen)
        {
            const float left = GameFunctions::kInventoryActionLeft;
            const float top = .223f;
            constexpr float width = .235f;
            if (game.IsValidItemIndex(selectedItem))
            {
                const ItemDef& item = game.Item(selectedItem);
                const ItemKind kind = item.kind;
                const ItemGridSize shape = inspectingEquipment ? game.ItemBackpackGridSize(selectedItem) : game.InventorySlotGridSize(selectedSlot);
                const float iconW = std::min(draw.HudXFromY(.123f),.095f);
                const float nameLeft = left + iconW + draw.HudXFromY(.012f);
                const float nameWidth = left+width-nameLeft;
                draw.DrawItemIconGlyph(selectedItem,left,top,iconW,.123f,true);
                const std::wstring name = game.ThemedHudWideText(item.name);
                DrawInventoryWideWithin(draw,nameLeft,top,nameWidth,name.c_str(),.00316f,P::Reload);
                const std::wstring type = game.ThemedHudWideText(game.ItemRarityName(selectedItem)) + L" / " +
                    game.ThemedHudWideText(game.ItemKindName(kind));
                DrawInventoryWideWithin(draw,nameLeft,top+.050f,nameWidth,type.c_str(),.00162f,P::BrassDim);
                if ((selectedAffixes & game.WeaponAffixMask(WeaponAffix::Fire)) != 0u)
                {
                    const std::wstring affix = game.ThemedHudWideText("AFFIX  FLAME  +25% DAMAGE");
                    DrawInventoryWideWithin(draw,left,top+.132f,width,affix.c_str(),.00151f,P::Gold);
                }

                std::wstring properties;
                if (kind == ItemKind::Melee || kind == ItemKind::Ranged || kind == ItemKind::Grapple)
                {
                    properties = game.ThemedHudWideText("POWER") + L" " + std::to_wstring(item.power) +
                        L"  " + game.ThemedHudWideText("SPEED") + L" " + std::to_wstring(static_cast<int>(item.speed*100.f));
                }
                else if (kind == ItemKind::Clothing || kind == ItemKind::Pocket)
                {
                    properties = game.ThemedHudWideText("ARMOR") + L" +" + std::to_wstring(item.armor);
                    if (inspectingEquipment)
                    {
                        const int container = state.inventorySelectedEquipmentSlot == 0 ? GameFunctions::kInventoryContainerClothing :
                            state.inventorySelectedEquipmentSlot == 1 ? GameFunctions::kInventoryContainerPocketA : GameFunctions::kInventoryContainerPocketB;
                        properties += L"  " + game.ThemedHudWideText("STORAGE") + L" " + std::to_wstring(usableCells(container));
                    }
                }
                else if (kind == ItemKind::Trinket)
                {
                    const int worn = state.playerEquipment.trinket;
                    const bool compare = !inspectingEquipment && game.IsValidItemIndex(worn) && game.Item(worn).kind == kind;
                    auto addChange = [&](const char* stat,int change) {
                        if (!change) return;
                        if (!properties.empty()) properties += L"    ";
                        properties += game.ThemedHudWideText(stat) + (change > 0 ? L" +" : L" ") + std::to_wstring(change);
                    };
                    addChange("MORALE",item.morale - (compare ? game.Item(worn).morale : 0));
                    addChange("ARMOR",item.armor - (compare ? game.Item(worn).armor : 0));
                    if (properties.empty()) properties = game.ThemedHudWideText("SAME EQUIPMENT BONUS");
                }
                else
                {
                    const char* role = kind == ItemKind::QuestItem ? "CONTRACT PROOF" : kind == ItemKind::Book ? "READ TO LEARN" :
                        kind == ItemKind::Consumable ? "USE FROM PACK" : kind == ItemKind::TradeGood ? "CARGO ITEM" : "STACKED SUPPLY";
                    properties = game.ThemedHudWideText(role);
                }
                DrawInventoryWideWithin(draw,nameLeft,top+.081f,nameWidth,properties.c_str(),.00249f,P::Gold);
                DrawRegisterRule(draw,left,top+.159f,GameFunctions::kInventoryActionWidth);
                const std::wstring sizeLabel = game.ThemedHudWideText("SIZE");
                const std::wstring weight = game.ThemedHudWideText("WEIGHT");
                std::swprintf(localizedLine,std::size(localizedLine),L"%ls %d×%d   %ls %.1f kg",sizeLabel.c_str(),
                    shape.width,shape.height,weight.c_str(),game.ItemWeightKg(selectedItem));
                DrawInventoryWideWithin(draw,left,top+.180f,width,localizedLine,.00178f,P::BrassDim);
                const std::wstring value = kind == ItemKind::QuestItem ? game.ThemedHudWideText("NOT FOR SALE") :
                    game.ThemedHudWideText("VALUE") + L" " + std::to_wstring(item.price) + L" G";
                DrawInventoryWideWithin(draw,left,top+.212f,width,value.c_str(),.00178f,P::BrassDim);

                const bool actionable = inspectingEquipment || (kind!=ItemKind::QuestItem && kind!=ItemKind::TradeGood && kind!=ItemKind::Ammo);
                const wchar_t* blocked = inspectingEquipment || state.inventorySelectionReady
                    ? InventoryWearableBlockReason(game,selectedItem,state.inventorySelectedEquipmentSlot,0) : nullptr;
                if (blocked)
                    DrawInventoryWideWithin(draw,left,GameFunctions::kInventoryActionTop+.006f,width,blocked,.00174f,P::Reload);
                else if (actionable)
                {
                    const char* action = inspectingEquipment ? "UNEQUIP" :
                        kind == ItemKind::Consumable ? "USE" : kind == ItemKind::Book ? "READ" : "EQUIP";
                    constexpr const char* gearActions[] = {"WEAR CLOTHING","EQUIP TO POCKET A","EQUIP TO POCKET B",
                        "EQUIP TO GRAPPLE SLOT","EQUIP TO TRINKET SLOT"};
                    if (destination >= 0) action = gearActions[destination];
                    if (!inspectingEquipment && !state.inventorySelectionReady)
                    {
                        const auto language = game.Language();
                        action = language == GameLanguage::English ? "Select item" :
                            language == GameLanguage::Japanese ? "品物を選択" : "选中物品";
                    }
                    const float y = GameFunctions::kInventoryActionTop, h = GameFunctions::kInventoryActionHeight;
                    const float buttonWidth = GameFunctions::kInventoryActionWidth;
                    const bool over = PirateUi::LedgerControlOver(draw,left,y,buttonWidth,h);
                    const float shift = over && draw.LeftHeld() ? .002f : 0.f;
                    PirateUi::FolioRound(draw,P::Dark,left,y+.003f,buttonWidth,h,.020f,.63f);
                    PirateUi::FolioRound(draw,P::Gold,left,y+shift,buttonWidth,h-shift,.020f,over ? .96f : .49f);
                    if (!over)
                    {
                        const float lip = draw.HudXFromY(.0018f);
                        PirateUi::FolioRound(draw,P::Dark,left+lip,y+.0018f,buttonWidth-2*lip,h-.0036f,.018f,.43f);
                    }
                    const float size = draw.FitHudTextPixelSize(action,buttonWidth-.018f,h-.012f,.00217f,.00145f);
                    PirateUi::FolioButtonLabel(draw,left+(buttonWidth-draw.HudTextWidth(action,size))*.5f,
                        y+(h+shift)*.5f,action,size,over ? P::Dark : P::Reload,0);
                }
            }
            else
            {
                const auto lang = game.Language();
                const std::wstring hint = inspectingEquipment ?
                    (lang == GameLanguage::English ? L"Empty equipment slot" : lang == GameLanguage::Japanese ? L"装備なし" : L"此处未穿戴装备") :
                    game.ThemedHudWideText("SELECT AN ITEM IN THE GRID");
                DrawInventoryWideWithin(draw,left,top+.050f,width,hint.c_str(),.00176f,P::Reload);
            }
        }
        else
        {
            constexpr float infoLeft = 0.118f;
            constexpr float infoWidth = 0.746f;
            draw.DrawInventoryRegion(infoLeft - draw.HudXFromY(0.008f), 0.748f, infoWidth + draw.HudXFromY(0.016f), 0.072f, "CHEST CONTENTS");
            if (game.IsValidItemIndex(selectedItem))
            {
                const ItemGridSize selectedSize = game.InventorySlotGridSize(selectedSlot);
                const bool flameAffix = (selectedAffixes & game.WeaponAffixMask(WeaponAffix::Fire)) != 0u;
                std::snprintf(line, sizeof(line), "%s%s  %s  %s  %d X %d  %.1F KG  %dG", game.Item(selectedItem).name, flameAffix ? " [FLAME]" : "", game.ItemRarityName(selectedItem), game.ItemKindName(game.Item(selectedItem).kind), selectedSize.width, selectedSize.height, game.ItemWeightKg(selectedItem), game.Item(selectedItem).price);
                const float detailSize = draw.FitHudTextPixelSize(line, infoWidth - draw.HudXFromY(0.010f), 0.024f, 0.00174f, 0.00074f);
                if (game.Language() == GameLanguage::English)
                {
                    draw.DrawHudText(infoLeft, 0.790f, line, detailSize, OriginalInventoryPaletteCpu::Gold);
                }
                else
                {
                    const std::wstring name = game.ThemedHudWideText(game.Item(selectedItem).name);
                    const std::wstring rarity = game.ThemedHudWideText(game.ItemRarityName(selectedItem));
                    const std::wstring kind = game.ThemedHudWideText(game.ItemKindName(game.Item(selectedItem).kind));
                    const std::wstring sizeLabel = game.ThemedHudWideText("SIZE");
                    const std::wstring weight = game.ThemedHudWideText("WEIGHT");
                    const std::wstring value = game.ThemedHudWideText("VALUE");
                    std::swprintf(localizedLine, std::size(localizedLine), L"%ls　%ls　%ls　%ls %d×%d　%ls %.1f kg　%ls %d G",
                        name.c_str(), rarity.c_str(), kind.c_str(), sizeLabel.c_str(), selectedSize.width, selectedSize.height,
                        weight.c_str(), game.ItemWeightKg(selectedItem), value.c_str(), game.Item(selectedItem).price);
                    DrawInventoryWideWithin(draw,infoLeft,.790f,infoWidth,localizedLine,.00170f,P::Reload);
                }
            }
            else
            {
                draw.DrawHudText(infoLeft, 0.790f, "NO ITEM SELECTED", 0.00105f, OriginalInventoryPaletteCpu::GridDisabled);
            }
        }
        if (state.inventoryContextOpen)
        {
            int contextItem = -1;
            if (state.inventoryContextSlot >= 0 && state.inventoryContextSlot < static_cast<int>(state.inventory.size()))
                contextItem = state.inventory[static_cast<size_t>(state.inventoryContextSlot)];
            else if (state.inventoryContextHeldSlot >= 0 && game.IsValidHeldItemSlotIndex(state.inventoryContextHeldSlot))
                contextItem = game.HeldItemIndex(state.heldItemSlots[static_cast<size_t>(state.inventoryContextHeldSlot)]);
            else if (state.inventoryContextEquipmentSlot >= 0)
                contextItem = game.PlayerEquipmentUiItemIndex(state.inventoryContextEquipmentSlot);
            const bool heldItem = state.inventoryContextHeldSlot >= 0;
            const bool equipmentItem = state.inventoryContextEquipmentSlot >= 0;
            const bool questItem = game.IsValidItemIndex(contextItem) && game.Item(contextItem).kind == ItemKind::QuestItem;
            if (game.IsValidItemIndex(contextItem))
            {
                const ItemKind kind = game.Item(contextItem).kind;
                const bool passive = !heldItem && !equipmentItem && (questItem || kind == ItemKind::TradeGood || kind == ItemKind::Ammo);
                const bool canDrop = !equipmentItem && !questItem && game.IsWalkMode();
                const int salvage = game.ShipItemSalvageYield(state.inventoryContextSlot);
                const float left = state.inventoryContextX;
                const float top = state.inventoryContextY;
                const float width = .142f;
                const float height = salvage>0 ? .134f : canDrop ? .088f : .042f;
                // Keep each row at the same location used by the context-action handler.
                PirateUi::LedgerBlockUnder(draw,left,top,width,height);
                draw.DrawHudQuad(P::Dark,left,top,width,height);
                auto row = [&](float y,const std::wstring& label,P color,bool enabled)
                {
                    const bool hover = enabled && PirateUi::LedgerControlOver(draw,left,y,width,.042f);
                    if (enabled)
                        PirateUi::FolioButtonFace(draw,left+draw.HudXFromY(.001f),y+.001f,
                            width-draw.HudXFromY(.002f),.040f,false,hover,hover && draw.LeftHeld(),P::Panel);
                    DrawInventoryWideWithin(draw,left+.010f,y+.010f,width-.020f,label.c_str(),.00189f,
                        enabled ? color : P::RarityCommon);
                };
                const char* primary = questItem ? "QUEST ITEM" : heldItem || equipmentItem ? "UNEQUIP" :
                    passive ? "KEEP" : kind == ItemKind::Book ? "READ" : kind == ItemKind::Consumable ? "USE" : "EQUIP";
                const wchar_t* blocked = heldItem ? nullptr :
                    InventoryWearableBlockReason(game,contextItem,state.inventoryContextEquipmentSlot,0);
                if (blocked) row(top,blocked,P::RarityCommon,false);
                else row(top,game.ThemedHudWideText(primary),P::Reload,!passive);
                if (canDrop || salvage>0) row(top+.046f,game.ThemedHudWideText("DROP"),P::Enemy,canDrop);
                if (salvage>0) row(top+.092f,game.FormatThemedHudWideText("SALVAGE +%d SUPPLIES",salvage),P::Gold,true);
            }
        }
    }

    if (state.inventoryTab == GameFunctions::kInventoryTabItems)
    {
        constexpr float actionY = 0.852f;
        draw.DrawControlKeyIcon("LMB", 0.124f, actionY, 0.026f);
        if (showPlacement && state.inventoryDragOverGrid)
        {
            const bool en = game.Language()==GameLanguage::English;
            const bool ja = game.Language()==GameLanguage::Japanese;
            const wchar_t* hint = !state.inventoryDragFits ? (en?L"No room":(ja?L"ここには置けない":L"此处放不下")) :
                lifted ? (en?L"Release to place":(ja?L"離して置く":L"松开放置")) :
                                          (en?L"Click to place":(ja?L"クリックで置く":L"点击放置"));
            DrawInventoryWideWithin(draw,.146f,.841f,.118f,hint,.00163f,
                state.inventoryDragFits ? OriginalInventoryPaletteCpu::Reload : OriginalInventoryPaletteCpu::Enemy);
        }
        else draw.DrawHudText(0.146f, 0.842f, "PICK / DRAG", 0.00173f, OriginalInventoryPaletteCpu::Reload);
        draw.DrawControlKeyIcon("RMB", 0.286f, actionY, 0.026f);
        draw.DrawHudText(0.308f, 0.842f, "ACTIONS", 0.00173f, OriginalInventoryPaletteCpu::Reload);
        draw.DrawControlKeyIcon("R", 0.430f, actionY, 0.026f);
        draw.DrawHudText(0.450f, 0.842f, "ROTATE", 0.00173f, OriginalInventoryPaletteCpu::Reload);
        if (!state.storageChestOpen)
        {
            draw.DrawControlKeyIcon("TAB", 0.570f, actionY, 0.026f);
            draw.DrawHudText(0.594f, 0.844f, "SWITCH PAGE", 0.00167f, OriginalInventoryPaletteCpu::Reload);
        }
        draw.DrawControlKeyIcon("ESC", 0.748f, actionY, 0.026f);
        draw.DrawHudText(0.772f, 0.844f, "BACK", 0.00167f, OriginalInventoryPaletteCpu::Reload);
        if (lifted || (state.inventoryClickCarry && state.inventoryDragOverGrid))
            DrawInventoryGridDrag(game,draw,lifted);
    }

}

struct OriginalInventoryPreviewResourcesCpu
{
    std::array<int,4> appearance{};
    std::shared_ptr<const SceneHumanPartGeometryCpu> captain;
    std::array<OriginalPlayerHudRasterCpu,2> atlases; // Light unified, neutral equipment: actual post-load BGRA.
    std::uint64_t contentSignature=0;
};
inline std::uint64_t OriginalInventoryPreviewResourcesSignatureCpu(const OriginalInventoryPreviewResourcesCpu& source)
{
    if(!source.captain||!source.captain->contentHash||source.captain->vertices.empty()||source.captain->indices.empty()||
        !MeshUploadSizeFits(source.captain->vertices.size(),source.captain->indices.size(),MeshIndexFormat::UInt16)||
        source.captain->indices.size()%3)
        throw std::runtime_error("Inventory preview lost the complete original static captain.");
    std::uint64_t hash=14695981039346656037ull;
    const auto bytes=[&](const void* data,std::size_t size){SceneHumanHashBytesCpu(hash,data,size);};
    bytes(source.appearance.data(),sizeof(source.appearance));
    for(const auto& v:source.captain->vertices)
        for(float f:{v.position.x,v.position.y,v.position.z,v.color.x,v.color.y,v.color.z,v.color.w,v.uv.x,v.uv.y,v.flags.x,v.flags.y})
            if(!std::isfinite(f))throw std::runtime_error("Original static preview vertex is nonfinite.");
    for(auto i:source.captain->indices)if(i>=source.captain->vertices.size())
        throw std::runtime_error("Original static preview index is invalid.");
    bytes(source.captain->vertices.data(),source.captain->vertices.size()*sizeof(MeshVertex));
    bytes(source.captain->indices.data(),source.captain->indices.size()*2);
    const auto& b=source.captain->localBounds;std::uint64_t geometryHash=14695981039346656037ull;
    SceneHumanHashBytesCpu(geometryHash,source.captain->vertices.data(),source.captain->vertices.size()*sizeof(MeshVertex));
    SceneHumanHashBytesCpu(geometryHash,source.captain->indices.data(),source.captain->indices.size()*2);
    for(float f:{b.center.x,b.center.y,b.center.z,b.minY,b.maxY,b.radius}) {
        if(!std::isfinite(f))throw std::runtime_error("Inventory original captain bounds are nonfinite.");
        SceneHumanHashBytesCpu(geometryHash,&f,sizeof(f));bytes(&f,sizeof(f));
    }
    if(b.radius<0||b.minY>b.maxY||source.captain->contentHash!=(geometryHash?geometryHash:1))
        throw std::runtime_error("Inventory original complete factory geometry identity changed.");

    for(const auto& image:source.atlases) {
        const std::uint64_t n=std::uint64_t(image.width)*image.height*4;
        if(!image.width||!image.height||image.width>16384||image.height>16384||n!=image.bgra.size()||n>64u*1024u*1024u)
            throw std::runtime_error("Original inventory authored atlas is incomplete.");
        bytes(&image.width,sizeof(image.width));bytes(&image.height,sizeof(image.height));bytes(image.bgra.data(),image.bgra.size());
    }
    return hash?hash:1;
}
// Cache only published immutable previews. Changing appearance creates a new
// source; old Frames keep their exact source and full geometry/atlas seal.
inline std::uint64_t ImmutableInventoryPreviewSignatureCpu(
    const std::shared_ptr<const OriginalInventoryPreviewResourcesCpu>& source)
{
    if(!source||!source->contentSignature||!source->captain)
        throw std::runtime_error("Immutable captain preview source is missing.");
    std::uint64_t layout=14695981039346656037ull;
    const auto value=[&](const auto& item){SceneHumanHashBytesCpu(layout,&item,sizeof(item));};
    const auto& captain=*source->captain;const auto& bounds=captain.localBounds;
    value(source->contentSignature);value(source->appearance);value(source->captain.get());value(captain.contentHash);
    value(captain.vertices.data());value(captain.vertices.size());value(captain.indices.data());value(captain.indices.size());
    for(float f:{bounds.center.x,bounds.center.y,bounds.center.z,bounds.minY,bounds.maxY,bounds.radius})value(f);
    for(const auto& image:source->atlases) {
        value(image.width);value(image.height);value(image.bgra.data());value(image.bgra.size());
    }
    // Do not retain old captain/atlas sets just to cache their verification.
    struct Entry {std::weak_ptr<const OriginalInventoryPreviewResourcesCpu> source;std::uint64_t layout=0,signature=0;};
    static thread_local std::array<Entry,8> cache{};static thread_local std::size_t next=0;
    for(const auto& entry:cache)if(entry.source.lock()==source) {
        if(entry.layout!=layout)throw std::runtime_error("Published immutable captain preview storage changed.");
#if !defined(NDEBUG)
        if(OriginalInventoryPreviewResourcesSignatureCpu(*source)!=entry.signature)
            throw std::runtime_error("Debug immutable captain preview bytes changed.");
#endif
        return entry.signature;
    }
    const auto signature=OriginalInventoryPreviewResourcesSignatureCpu(*source);
    if(signature!=source->contentSignature)throw std::runtime_error("Immutable captain preview seal differs.");
    cache[next]={source,layout,signature};next=(next+1)%cache.size();return signature;
}
// An atlas command occupies its real original ordinal; preview is a real 3-D
// command BETWEEN equipment and quick slots, never a flat icon replacement.
struct OriginalInventoryAtlasDrawCpu { std::size_t ordinal=0;unsigned atlas=0; };
struct OriginalInventoryHudFrameCpu : OriginalShopHudFrameCpu
{
    std::shared_ptr<const OriginalInventoryPreviewResourcesCpu> previewResources;
    std::shared_ptr<const OriginalInventoryChartResourcesCpu> chartResources;
    std::vector<OriginalInventoryAtlasDrawCpu> atlasDraws;
    std::vector<OriginalInventoryChartMeshDrawCpu> chartMeshDraws;
    std::shared_ptr<const OriginalInventoryWeatherRasterCpu> weatherRaster;
    bool weatherView=false,weatherRasterObserved=false;
    std::size_t weatherRasterOrdinal=0;
    int originalPage=0;bool storageView=false; // Exact original selected page; no reduced Tab order.
    bool pointerObserved=false,leftPhysicalHeld=false;
    float pointerX=0,pointerY=0;
    bool previewObserved=false;
    std::size_t previewOrdinal=0;
    float previewCenterX=0,previewCenterY=0,previewScale=0;
};
inline std::uint64_t OriginalInventoryBaseDrawSignatureCpu(const OriginalShopHudFrameCpu& frame)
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
    if(frame.visible!=(frame.hierarchy.earlyOwner==OriginalHudEarlyOwnerCpu::Inventory)||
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
inline bool OriginalInventorySupportedPageCpu(int page) { return page>=0&&page<=5; } // Each full page has its original native producer/resources/consumer; individual transactions retain their separate gates.
inline std::uint64_t OriginalInventoryHudSignatureCpu(const OriginalInventoryHudFrameCpu& frame)
{
    auto hash=OriginalInventoryBaseDrawSignatureCpu(frame);
    if(!frame.previewResources||!frame.previewResources->contentSignature||
        OriginalInventoryPreviewResourcesSignatureCpu(*frame.previewResources)!=frame.previewResources->contentSignature)
        throw std::runtime_error("Inventory source has no exact original preview/atlas reader.");
    SceneHumanHashBytesCpu(hash,&frame.previewResources->contentSignature,sizeof(frame.previewResources->contentSignature));
    if(!frame.chartResources||!frame.chartResources->contentSignature||
        OriginalInventoryChartResourcesSignatureCpu(*frame.chartResources)!=frame.chartResources->contentSignature)
        throw std::runtime_error("Inventory lacks its full 10 PMESH + 2 original Chart source owner.");
    SceneHumanHashBytesCpu(hash,&frame.chartResources->contentSignature,sizeof(frame.chartResources->contentSignature));
    if(!frame.weatherRaster||!frame.weatherRaster->contentSignature||
        OriginalInventoryWeatherRasterSignatureCpu(*frame.weatherRaster)!=frame.weatherRaster->contentSignature||
        frame.weatherRaster->worldSeed!=frame.worldSeed||frame.weatherRaster->viewportWidth!=frame.width||
        frame.weatherRaster->viewportHeight!=frame.height||frame.weatherRaster->simulationTime!=frame.simulationTime||
        frame.weatherRaster->daylightTime!=frame.daylightTime)
        throw std::runtime_error("Inventory lacks its actual complete current original weather raster.");
    SceneHumanHashBytesCpu(hash,&frame.weatherRaster->contentSignature,sizeof(frame.weatherRaster->contentSignature));
    SceneHumanHashBytesCpu(hash,&frame.weatherView,sizeof(frame.weatherView));
    const bool weatherDraw=frame.visible&&frame.originalPage==2&&!frame.storageView&&frame.weatherView;
    if(weatherDraw!=frame.weatherRasterObserved||(!frame.visible&&!frame.chartMeshDraws.empty())||
        (frame.weatherRasterObserved&&frame.weatherRasterOrdinal>=frame.draws.size()))
        throw std::runtime_error("Chart original raster draw order/source was omitted.");
    SceneHumanHashBytesCpu(hash,&frame.weatherRasterObserved,sizeof(frame.weatherRasterObserved));
    SceneHumanHashBytesCpu(hash,&frame.weatherRasterOrdinal,sizeof(frame.weatherRasterOrdinal));
    std::size_t chartPrior=0;bool chartFirst=true;
    for(const auto& command:frame.chartMeshDraws) {
        if(frame.originalPage!=2||frame.storageView||command.meshOrdinal>=kInventoryChartMeshCountCpu||
            command.ordinal>=frame.draws.size()||(!chartFirst&&command.ordinal<=chartPrior))
            throw std::runtime_error("Chart complete original authored draw sequence is invalid.");
        const auto& d=frame.draws[command.ordinal];
        if(d.kind!=OriginalPassiveHudDrawCpu::Kind::Quad||!d.originalQuadWorld||d.artwork||d.itemMesh!=UINT32_MAX||
            command.ordinal==frame.weatherRasterOrdinal&&frame.weatherRasterObserved)
            throw std::runtime_error("Chart authored geometry was replaced by an image/glyph.");
        for(const auto& atlas:frame.atlasDraws)if(atlas.ordinal==command.ordinal)
            throw std::runtime_error("Chart authored geometry borrowed an unrelated inventory atlas.");
        SceneHumanHashBytesCpu(hash,&command.ordinal,sizeof(command.ordinal));
        SceneHumanHashBytesCpu(hash,&command.meshOrdinal,sizeof(command.meshOrdinal));
        chartPrior=command.ordinal;chartFirst=false;
    }
    if(frame.weatherRasterObserved) {
        const auto& d=frame.draws[frame.weatherRasterOrdinal];
        if(d.kind!=OriginalPassiveHudDrawCpu::Kind::Quad||d.originalQuadWorld||d.artwork||d.itemMesh!=UINT32_MAX||
            d.width<=0||d.height<=0||!std::isfinite(d.centerX)||!std::isfinite(d.centerY)||
            d.u0!=0||d.v0!=0||d.u1!=1||d.v1!=1||d.color.x!=1||d.color.y!=1||d.color.z!=1||d.color.w!=1)
            throw std::runtime_error("Chart current original raster packet was truncated/replaced.");
        for(const auto& atlas:frame.atlasDraws)if(atlas.ordinal==frame.weatherRasterOrdinal)
            throw std::runtime_error("Weather raster borrowed an inventory atlas.");
    }
    const bool requiresPreview=frame.visible&&frame.originalPage==0&&!frame.storageView;
    if(frame.originalPage<0||frame.originalPage>5||
        (frame.visible&&(!OriginalInventorySupportedPageCpu(frame.originalPage)||(frame.storageView&&frame.originalPage!=0)||frame.draws.empty()))||
        requiresPreview!=frame.previewObserved||(!frame.visible&&!frame.atlasDraws.empty())||
        (frame.previewObserved&&(frame.previewOrdinal>=frame.draws.size()||
            !std::isfinite(frame.previewCenterX)||!std::isfinite(frame.previewCenterY)||
            !std::isfinite(frame.previewScale)||frame.previewScale<=0)))
        throw std::runtime_error("Inventory lost its literal complete page/preview command.");
    SceneHumanHashBytesCpu(hash,&frame.originalPage,sizeof(frame.originalPage));SceneHumanHashBytesCpu(hash,&frame.storageView,sizeof(frame.storageView));
    if(!std::isfinite(frame.pointerX)||!std::isfinite(frame.pointerY))throw std::runtime_error("Inventory physical pointer source is invalid.");
    SceneHumanHashBytesCpu(hash,&frame.pointerObserved,sizeof(frame.pointerObserved));SceneHumanHashBytesCpu(hash,&frame.leftPhysicalHeld,sizeof(frame.leftPhysicalHeld));
    SceneHumanHashBytesCpu(hash,&frame.pointerX,sizeof(frame.pointerX));SceneHumanHashBytesCpu(hash,&frame.pointerY,sizeof(frame.pointerY));
    SceneHumanHashBytesCpu(hash,&frame.previewObserved,sizeof(frame.previewObserved));
    SceneHumanHashBytesCpu(hash,&frame.previewOrdinal,sizeof(frame.previewOrdinal));
    for(float f:{frame.previewCenterX,frame.previewCenterY,frame.previewScale})SceneHumanHashBytesCpu(hash,&f,sizeof(f));
    std::size_t prior=0;bool first=true;
    for(const auto& atlas:frame.atlasDraws) {
        if(atlas.atlas>1||atlas.ordinal>=frame.draws.size()||(!first&&atlas.ordinal<=prior))
            throw std::runtime_error("Inventory authored atlas command order is invalid.");
        const auto& draw=frame.draws[atlas.ordinal];
        if(draw.kind!=OriginalPassiveHudDrawCpu::Kind::Quad||draw.itemMesh!=UINT32_MAX||draw.artwork||
            draw.originalQuadWorld||draw.physicalImage||draw.width<=0||draw.height<=0||
            !std::isfinite(draw.centerX)||!std::isfinite(draw.centerY)||
            !std::isfinite(draw.u0)||!std::isfinite(draw.v0)||!std::isfinite(draw.u1)||!std::isfinite(draw.v1)||
            draw.u0<0||draw.v0<0||draw.u1>1||draw.v1>1||draw.u0>=draw.u1||draw.v0>=draw.v1)
            throw std::runtime_error("Inventory atlas has no actual center/UV packet.");
        SceneHumanHashBytesCpu(hash,&atlas.ordinal,sizeof(atlas.ordinal));SceneHumanHashBytesCpu(hash,&atlas.atlas,sizeof(atlas.atlas));
        prior=atlas.ordinal;first=false;
    }
    return hash?hash:1;
}

}

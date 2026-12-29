#pragma once
#include "pirate_ui_style.h"
// Full original BODY SEARCH and its following acquisition rows, no transactions.
#include "pirate_render_shop_hud_original_cpu.h"
namespace PirateRender
{
struct OriginalLootEntryCpu {
    int kind=0,itemIndex=-1,amount=0,charges=0;
    std::uint32_t affixes=0;bool revealed=false,taken=false;
};
struct OriginalLootMemberCpu {
    DirectX::XMFLOAT3 position{};int tier=1,entryCount=0,searchingEntry=-1;
    float searchTimer=0,searchDuration=0;bool emptied=false,crewCorpse=false,suppliesClaimed=false;
    std::array<char,24> ownerName{};std::array<OriginalLootEntryCpu,8> entries{};
};
template<class State>
inline std::vector<OriginalLootMemberCpu> CaptureOriginalLootMembersCpu(const State& state)
{
    std::vector<OriginalLootMemberCpu> members;members.reserve(state.lootContainers.size());
    for(const auto& container:state.lootContainers) {
        OriginalLootMemberCpu m;m.position=container.position;m.tier=container.tier;
        m.entryCount=container.entryCount;m.searchingEntry=container.searchingEntry;
        m.searchTimer=container.searchTimer;m.searchDuration=container.searchDuration;
        m.emptied=container.emptied;m.crewCorpse=container.crewCorpse;m.suppliesClaimed=container.suppliesClaimed;
        std::memcpy(m.ownerName.data(),container.ownerName,m.ownerName.size());
        for(std::size_t i=0;i<m.entries.size();++i) {
            const auto& e=container.entries[i];m.entries[i]={static_cast<int>(e.kind),e.itemIndex,e.amount,e.charges,e.affixes,e.revealed,e.taken};
        }
        members.push_back(std::move(m));
    }
    return members;
}
inline std::uint64_t OriginalLootMembersSignatureCpu(const std::vector<OriginalLootMemberCpu>& members)
{
    std::uint64_t hash=14695981039346656037ull;
    const auto value=[&](const auto& v){SceneHumanHashBytesCpu(hash,&v,sizeof(v));};
    value(members.size());
    for(const auto& m:members) {
        if(m.entryCount<0||m.entryCount>8||m.searchingEntry<-1||m.searchingEntry>=m.entryCount||
            !std::isfinite(m.position.x)||!std::isfinite(m.position.y)||!std::isfinite(m.position.z)||
            !std::isfinite(m.searchTimer)||!std::isfinite(m.searchDuration))
            throw std::runtime_error("Loot member list lost its original exact source.");
        value(m.position);value(m.tier);value(m.entryCount);value(m.searchingEntry);value(m.searchTimer);value(m.searchDuration);
        value(m.emptied);value(m.crewCorpse);value(m.suppliesClaimed);
        SceneHumanHashBytesCpu(hash,m.ownerName.data(),m.ownerName.size());
        for(const auto& e:m.entries){value(e.kind);value(e.itemIndex);value(e.amount);value(e.charges);value(e.affixes);value(e.revealed);value(e.taken);}
    }
    return hash?hash:1;
}
// Only the common original presentation storage is inherited, not Shop state or a Shop-ready identity.
struct OriginalLootHudFrameCpu : OriginalShopHudFrameCpu
{
    std::vector<OriginalLootMemberCpu> members;
    std::uint64_t memberSignature=0,noticesSignature=0;
    int activeContainer=-1;
};
inline std::uint64_t OriginalLootHudSignatureCpu(const OriginalLootHudFrameCpu& frame)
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
    if(frame.visible!=(frame.hierarchy.earlyOwner==OriginalHudEarlyOwnerCpu::Loot)||
        frame.width!=frame.hierarchy.width||frame.height!=frame.hierarchy.height||
        frame.worldSeed!=frame.hierarchy.worldSeed||frame.simulationTime!=frame.hierarchy.simulationTime||
        frame.daylightTime!=frame.hierarchy.daylightTime)
        throw std::runtime_error("Shop lost its original DrawHud early-return hierarchy.");
    if(frame.memberSignature!=OriginalLootMembersSignatureCpu(frame.members))
        throw std::runtime_error("Loot HUD lost its actual immutable member list.");
    value(frame.memberSignature);value(frame.noticesSignature);value(frame.activeContainer);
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
template<class Draw>
auto DrawLootCoin(Draw& draw,float x,float y,int) -> decltype(draw.DrawLootCoin(x,y),void())
{
    draw.DrawLootCoin(x,y);
}
template<class Draw>
void DrawLootCoin(Draw& draw,float x,float y,long)
{
    draw.DrawHudText(x-.020f,y-.011f,"GOLD",.0019f,OriginalShopPaletteCpu::Gold);
}

template<class GameFunctions,class DrawSink>
inline void ProduceOriginalLootContainerOverlayCpu(const GameFunctions& game,DrawSink& draw)
{
    using LootEntryKind=typename GameFunctions::LootEntryKindType;
    using AcquisitionNoticeKind=typename GameFunctions::AcquisitionNoticeKindType;
    using UiIcon=typename DrawSink::IconType;
    const auto& state=game.CurrentState();
    if (!state.lootContainerOpen || state.activeLootContainer < 0 ||
        state.activeLootContainer >= static_cast<int>(state.lootContainers.size())) return;
    const auto& container = state.lootContainers[static_cast<size_t>(state.activeLootContainer)];
    draw.DrawHudQuad(OriginalShopPaletteCpu::Fade, 0.0f, 0.0f, 1.0f, 1.0f, 0.79f);
    const std::wstring owner=game.ThemedHudWideText(container.ownerName[0]?container.ownerName:"CREW");
    const std::wstring lootTitle=container.crewCorpse?game.FormatThemedHudWideText("SEARCH %ls",owner.c_str()):game.ThemedHudWideText("BODY SEARCH");
    const int slots=std::clamp(container.entryCount,0,PirateUi::LootSlotCount);
    const int rows=std::max(1,(slots+2)/3);
    const float bottom=.495f+(rows-1)*.140f;
    draw.DrawUnicodeHudLineCached(.292f,.185f,lootTitle,.00360f,OriginalShopPaletteCpu::Reload);
    draw.DrawHudQuad(OriginalShopPaletteCpu::Gold,.292f,.242f,.404f,.0015f,.54f);
    int taken=0;
    bool unidentified=false;
    for(int i=0;i<slots;++i){
        const auto& entry=container.entries[static_cast<size_t>(i)];
        if(entry.taken)++taken;
        else if(!entry.revealed)unidentified=true;
    }
    char tally[32]{};
    std::snprintf(tally,sizeof(tally),"%d / %d",taken,slots);
    draw.DrawHudText(.646f,.195f,tally,.00234f,OriginalShopPaletteCpu::Gold);
    if (taken<slots)
        draw.DrawHudText(.292f,.267f,unidentified ? "CLICK UNKNOWN SLOTS TO SEARCH" : "CLICK IDENTIFIED LOOT TO TAKE",
                         .00195f,OriginalShopPaletteCpu::Reload);
    for (int i = 0; i < std::min(container.entryCount,PirateUi::LootSlotCount); ++i)
    {
        const auto& entry = container.entries[static_cast<size_t>(i)];
        const auto slot=PirateUi::LootSlot(i);
        const float left=slot.x,top=slot.y;
        if (entry.taken)
        {
            PirateUi::FolioRound(draw,OriginalShopPaletteCpu::Dark,left,top,slot.w,slot.h,.016f,.43f);
            draw.DrawHudText(left + 0.028f, top + 0.058f, "TAKEN", 0.00135f, OriginalShopPaletteCpu::Reload);
            continue;
        }
        if (!entry.revealed)
        {
            const bool searching = container.searchingEntry == i;
            PirateUi::FolioRound(draw,searching?OriginalShopPaletteCpu::Raised:OriginalShopPaletteCpu::GridCell,
                left,top,slot.w,slot.h,.016f,searching?1.f:.80f);
            if (searching)
            {
                const float progress = container.searchDuration > 0.0f ? game.Clamp01(container.searchTimer / container.searchDuration) : 0.0f;
                draw.DrawHudText(left+.014f,top+.036f,"SEARCHING",.00120f,OriginalShopPaletteCpu::Gold);
                draw.DrawHudQuad(OriginalShopPaletteCpu::GridDisabled,left+.014f,top+.080f,.090f,.004f);
                if(progress>0)
                    draw.DrawHudQuad(OriginalShopPaletteCpu::Gold,left+.014f,top+.080f,.090f*progress,.004f);
            }
            else
            {
                draw.DrawHudText(left+.053f,top+.043f,"?",.0026f,OriginalShopPaletteCpu::Reload);
            }
            continue;
        }
        const int itemIndex = entry.kind == LootEntryKind::Item ? entry.itemIndex : -1;
        PirateUi::FolioRound(draw,OriginalShopPaletteCpu::Raised,left,top,slot.w,slot.h,.016f,.77f);
        if (entry.kind == LootEntryKind::Gold)
        {
            DrawLootCoin(draw,left+.059f,top+.044f,0);
            draw.DrawUnicodeHudLineCached(left+0.022f,top+0.080f,
                game.FormatThemedHudWideText("%d COINS",entry.amount),0.00148f,OriginalShopPaletteCpu::Reload);
        }
        else
        {
            draw.DrawItemIconGlyph(itemIndex,left+0.020f,top+0.010f,0.078f,0.044f,false);
            draw.DrawHudWrappedTextWidth(left+0.010f,top+0.060f,game.Item(itemIndex).name,
                0.100f,2,0.021f,0.00157f,game.ItemRarityBorderMesh(itemIndex));
        }
    }
    draw.DrawBareControlPair(UiIcon::Close, "ESC", 0.682f, bottom-.019f, 0.028f);
}
template<class GameFunctions,class DrawSink>
inline void ProduceOriginalLootAcquisitionNoticesCpu(const GameFunctions& game,DrawSink& draw)
{
    using LootEntryKind=typename GameFunctions::LootEntryKindType;
    using AcquisitionNoticeKind=typename GameFunctions::AcquisitionNoticeKindType;
    using UiIcon=typename DrawSink::IconType;
    const auto& state=game.CurrentState();
    if (!game.NoticesVisible()) return;
    const auto& notices = state.acquisitionNotices;
    const size_t count = std::min(GameFunctions::VisibleNoticeRows, notices.size());
    for (size_t i = 0; i < count; ++i)
    {
        const auto& notice = notices[i];
        const char* name = notice.kind == AcquisitionNoticeKind::Gold ? "GOLD" :
            notice.kind == AcquisitionNoticeKind::Supplies ? "UNIVERSAL SUPPLIES" :
            game.Item(notice.itemIndex).name;
        const std::wstring line = game.ThemedHudWideText("YOU RECEIVED") + L" " +
            game.ThemedHudWideText(name) + L" \u00d7" + std::to_wstring(notice.quantity);
        constexpr float left=.025f, inset=.009f;
        const float maxWidth=state.lootContainerOpen?.219f:.275f;
        const float top=(state.shipBattleActive?.352f:.165f)+static_cast<float>(i)*.041f;
        constexpr float desiredSize=.00124f;
        const float textWidth = draw.UnicodeHudLineWidthCached(line, desiredSize, OriginalShopPaletteCpu::Crew);
        const bool item=notice.kind==AcquisitionNoticeKind::Item && game.IsValidItemIndex(notice.itemIndex);
        const float iconWidth=item?draw.HudXFromY(.030f):0.f;
        const float width=std::min(maxWidth,textWidth+inset*2.f+iconWidth);
        const float textSize=desiredSize*std::min(1.f,(width-inset*2.f-iconWidth)/std::max(textWidth,.0001f));
        draw.DrawHudQuad(OriginalShopPaletteCpu::Dark,left,top,width,.033f,.79f);
        draw.DrawHudQuad(OriginalShopPaletteCpu::Gold,left,top,.0014f,.033f);
        if(item)draw.DrawItemIconGlyph(notice.itemIndex,left+inset*.6f,top+.001f,iconWidth,.031f,false);
        draw.DrawUnicodeHudLineCached(left+inset+iconWidth,top+.004f,line,textSize,OriginalShopPaletteCpu::Crew);

    }
}
}

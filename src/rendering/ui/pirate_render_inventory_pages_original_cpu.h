#pragma once
#include "pirate_render_inventory_item_original_cpu.h"
namespace PirateRender
{
template<class Draw>
inline void DrawLedgerChoice(Draw& draw,float x,float y,float w,float h,const char* label,float preferredSize,bool selected,bool hovered)
{
    using P=OriginalInventoryPaletteCpu;
    PirateUi::LedgerButtonFace(draw,x,y,w,h,selected,hovered,hovered&&draw.LeftHeld(),P::Panel);
    const float pad=draw.HudXFromY(.014f);
    const float arrowWidth=draw.HudTextWidth("›",.0020f);
    const float size=draw.FitHudTextPixelSize(label,w-3.f*pad-arrowWidth,h*.76f,preferredSize,.00110f);
    PirateUi::FolioButtonLabel(draw,x+pad,y+h*.5f,label,size,selected?P::Gold:P::Reload,0);
    PirateUi::FolioButtonLabel(draw,x+w-pad-arrowWidth,y+h*.5f,"›",.0020f,selected?P::Gold:P::Crew,0);
}

template<class Draw>
inline void DrawLedgerUnavailable(Draw& draw,float x,float y,float w,float h)
{
    using P=OriginalInventoryPaletteCpu;
    constexpr float edge=.00165f;
    const float edgeX=draw.HudXFromY(edge);
    PirateUi::FolioRound(draw,P::BrassDim,x,y,w,h,.007f,.70f);
    PirateUi::FolioRound(draw,P::GridDisabled,x+edgeX,y+edge,w-2.f*edgeX,h-2.f*edge,.006f);
}

template<class GameFunctions,class DrawSink>
inline void ProduceOriginalInventoryDrawCaptainAttributeRowCpu(const GameFunctions& game,DrawSink& draw,int attribute,
    float top,
    const char* label,
    int value,
    const char* effect,
    bool focused)
{
    const auto& state=game.CurrentState();

    constexpr float left = 0.126f;
    constexpr float height = 0.040f;
    const int pending = state.pendingCaptainAttributes[static_cast<size_t>(attribute)];
    const bool canQueue = game.RemainingCaptainAttributePoints() > 0;
    const bool plusHovered = canQueue && PirateUi::LedgerControlOver(draw,.526f,top+.004f,.034f,.032f);
    const bool rowHovered = PirateUi::LedgerControlOver(draw,left,top,.386f,height);
    DrawLedgerChoice(draw,left,top,.134f,height,label,.00195f,focused,rowHovered);

    char valueText[24]{};
    if (pending > 0) std::snprintf(valueText, sizeof(valueText), "%d +%d", value, pending);
    else std::snprintf(valueText, sizeof(valueText), "%d", value);
    draw.DrawHudText(0.275f, top + 0.010f, valueText, 0.00193f,
        pending > 0 ? OriginalInventoryPaletteCpu::Gold : OriginalInventoryPaletteCpu::Reload);

    const float effectSize = draw.FitHudTextPixelSize(effect, 0.180f, 0.020f, 0.00152f, 0.00091f);
    draw.DrawHudText(0.326f, top + 0.012f, effect, effectSize, OriginalInventoryPaletteCpu::Crew);

    if (canQueue)
        PirateUi::LedgerButtonFace(draw,.526f,top+.004f,.034f,.032f,false,plusHovered,plusHovered&&draw.LeftHeld(),OriginalInventoryPaletteCpu::Panel);
    else
        DrawLedgerUnavailable(draw,.526f,top+.004f,.034f,.032f);
    const float plusSize = .00205f;
    const float plusWidth = draw.HudTextWidth("+",plusSize);
    PirateUi::FolioButtonLabel(draw,.526f+(.034f-plusWidth)*.5f,top+.020f,"+",plusSize,
        canQueue ? OriginalInventoryPaletteCpu::Reload : OriginalInventoryPaletteCpu::BrassDim,0);

}

template<class GameFunctions,class DrawSink>
inline void ProduceOriginalInventoryDrawCaptainAttributeTooltipCpu(const GameFunctions& game,DrawSink& draw,int attribute)
{
    const auto& state=game.CurrentState();

    using P=OriginalInventoryPaletteCpu;
    constexpr float left=.594f, width=.201f, adviceLeft=.806f, adviceWidth=.153f;
    const auto heading=[&](const char* label){
        draw.DrawHudText(left,.624f,label,.00277f,P::Gold);
    };
    const auto note=[&](float y,const char* text,float height) {
        const float size=draw.FitHudTextPixelSize(text,width,height,height/10.4f,.00088f);
        draw.DrawHudText(left,y,text,size,P::Reload);
    };
    const auto advice=[&](float y,const char* text) {
        const float size=draw.FitHudTextPixelSize(text,adviceWidth,.024f,.00172f,.00100f);
        draw.DrawHudText(adviceLeft,y,text,size,P::BrassDim);
    };
    std::wstring number;
    switch (attribute)
    {
    case 0:
        heading("STRENGTH");
        note(.673f,"MELEE DAMAGE +3 / PT",.022f);
        number=game.FormatThemedHudWideText("POSTURE DAMAGE %d%%",static_cast<int>(game.PlayerPostureDamageMultiplier() * 100.0f + 0.5f));
        DrawInventoryWideWithin(draw,left,.704f,width,number.c_str(),.00194f,P::Reload);
        note(.735f,"LOWERS GUARD STAMINA COST",.022f);
        number=game.FormatThemedHudWideText("CARRY %.0F KG   HP +%d",game.PlayerCarryCapacityKg(), state.playerStats.strength * 3);
        DrawInventoryWideWithin(draw,left,.766f,width,number.c_str(),.00194f,P::Reload);
        advice(.673f,"BEST FOR HEAVY ATTACKS");
        advice(.704f,"PARRY AND GUARD PRESSURE");
        break;
    case 1:
        heading("VITALITY");
        note(.673f,"MAX HP +7 / PT",.022f);
        number=game.FormatThemedHudWideText("MAX STAMINA %d%%",static_cast<int>(game.PlayerMaxStamina() * 100.0f + 0.5f));
        DrawInventoryWideWithin(draw,left,.704f,width,number.c_str(),.00194f,P::Reload);
        number=game.FormatThemedHudWideText("STAMINA RECOVERY %d%%",static_cast<int>(game.PlayerStaminaRecoveryMultiplier() * 100.0f + 0.5f));
        DrawInventoryWideWithin(draw,left,.735f,width,number.c_str(),.00194f,P::Reload);
        note(.766f,"ARMOR AND GUARD EFFICIENCY",.022f);
        advice(.673f,"BEST FOR SUSTAINED");
        advice(.704f,"DEFENSE AND ENDURANCE");
        break;
    case 2:
        heading("AGILITY");
        number=game.FormatThemedHudWideText("MOVE SPEED %d%%",static_cast<int>(game.PlayerMoveBonus() * 100.0f + 0.5f));
        DrawInventoryWideWithin(draw,left,.673f,width,number.c_str(),.00194f,P::Reload);
        number=game.FormatThemedHudWideText("MELEE START RATE %d%%",static_cast<int>(game.PlayerMeleeStartupRate() * 100.0f + 0.5f));
        DrawInventoryWideWithin(draw,left,.704f,width,number.c_str(),.00194f,P::Reload);
        number=game.FormatThemedHudWideText("DODGE DISTANCE %d%%",static_cast<int>(game.PlayerDodgeDistanceMultiplier() * 100.0f + 0.5f));
        DrawInventoryWideWithin(draw,left,.735f,width,number.c_str(),.00194f,P::Reload);
        note(.766f,"FASTER RELOAD AND AIM",.022f);
        advice(.673f,"ATTACK SPEED IS CAPPED");
        advice(.704f,"TO PRESERVE COMBAT READS");
        break;
    case 3:
        heading("CUNNING");
        note(.673f,"RANGED DAMAGE +2 / PT",.022f);
        number=game.FormatThemedHudWideText("EXECUTE DAMAGE %d%%",static_cast<int>(game.PlayerExecutionDamageMultiplier() * 100.0f + 0.5f));
        DrawInventoryWideWithin(draw,left,.704f,width,number.c_str(),.00194f,P::Reload);
        note(.735f,"BETTER FIREARM ACCURACY",.022f);
        number=game.FormatThemedHudWideText("XP GAIN %d%%",static_cast<int>(game.PlayerXpBonus() * 100.0f + 0.5f));
        DrawInventoryWideWithin(draw,left,.766f,width,number.c_str(),.00194f,P::Reload);
        advice(.673f,"BEST FOR FIREARMS");
        advice(.704f,"WEAK POINTS AND EXECUTES");
        break;
    case 4:
        heading("LUCK");
        number=game.FormatThemedHudWideText("CRIT CHANCE %d%%",static_cast<int>(game.PlayerCritChance() * 100.0f + 0.5f));
        DrawInventoryWideWithin(draw,left,.673f,width,number.c_str(),.00194f,P::Reload);
        note(.704f,"CRITICAL HITS STAY RANDOM",.022f);
        note(.735f,"BETTER LOOT AND SURVIVAL",.022f);
        note(.766f,"IMPROVES SOCIAL RESULTS",.022f);
        advice(.673f,"DOES NOT WIDEN");
        advice(.704f,"THE PERFECT PARRY WINDOW");
        break;
    }

}

template<class DrawSink>
inline void DrawLedgerAction(DrawSink& draw,float left,float top,float width,float height,const char* label,bool available)
{
    if (available) {
        draw.DrawSmallMenuButton(left,top,width,height,label,true);
        return;
    }
    using P=OriginalInventoryPaletteCpu;
    DrawLedgerUnavailable(draw,left,top,width,height);
    const float size=draw.FitHudTextPixelSize(label,width-.018f,height-.014f,.00175f,.00095f);
    PirateUi::FolioButtonLabel(draw,left+.009f,top+height*.5f,label,size,P::BrassDim,0);
}

template<class GameFunctions,class DrawSink>
inline void ProduceOriginalInventorySupportedPagesCpu(const GameFunctions& game,DrawSink& draw)
{
    using GameLanguage=typename GameFunctions::GameLanguageType;
    using WeaponSkillId=typename GameFunctions::WeaponSkillIdType;
    using WeaponSkillProgress=typename GameFunctions::WeaponSkillProgressType;
    const auto& state=game.CurrentState();
    if(!state.inventoryOpen)return;
    if(!OriginalInventorySupportedPageCpu(state.inventoryTab)||(state.storageChestOpen&&state.inventoryTab!=GameFunctions::kInventoryTabItems))
        throw std::runtime_error("Inventory page producer is not completely prepared.");
    if(state.inventoryTab==GameFunctions::kInventoryTabItems){ProduceOriginalInventoryItemOverlayCpu(game,draw);return;}

    if (!state.inventoryOpen)
    {
        return;
    }

    // Inventory is a reading-heavy screen. Keep its typography larger without
    // inflating the combat HUD or editor diagnostics.

    DrawInventoryRegister(game,draw);
    char line[128]{};
    wchar_t localizedLine[384]{};

    if (state.inventoryTab == GameFunctions::kInventoryTabAttributes)
    {
        const int pendingPoints = game.PendingCaptainAttributeTotal();
        const int remainingPoints = game.RemainingCaptainAttributePoints();
        std::wstring totals=game.ThemedHudWideText("LEVEL")+L" "+std::to_wstring(state.playerStats.level)+
            L"   "+game.ThemedHudWideText("EXP")+L" "+std::to_wstring(static_cast<int>(state.playerStats.experience))+
            L"   "+game.ThemedHudWideText("AVAILABLE")+L" "+std::to_wstring(remainingPoints);
        if(pendingPoints>0)
            totals+=L"   "+game.ThemedHudWideText("PENDING")+L" "+std::to_wstring(pendingPoints);
        DrawInventoryWideWithin(draw,.112f,.222f,.753f,totals.c_str(),.00220f,OriginalInventoryPaletteCpu::Reload);
        draw.DrawHudQuad(OriginalInventoryPaletteCpu::BrassDim,.586f,.255f,draw.HudXFromY(.0023f),.484f,.58f);
        draw.DrawHudQuad(OriginalInventoryPaletteCpu::BrassDim,.126f,.575f,.434f,.0019f,.52f);
        draw.DrawHudText(0.136f, 0.278f, "CAPTAIN ATTRIBUTES", 0.00275f, OriginalInventoryPaletteCpu::Gold);
        constexpr std::array<float, 5> statRows{0.330f, 0.378f, 0.426f, 0.474f, 0.522f};
        const int detailAttribute = std::clamp(state.captainAttributeSelection, 0, 4);
        draw.DrawCaptainAttributeRow(0, statRows[0], "STRENGTH", state.playerStats.strength, "DMG  POSTURE", detailAttribute == 0);
        draw.DrawCaptainAttributeRow(1, statRows[1], "VITALITY", state.playerStats.vitality, "HP  STAMINA", detailAttribute == 1);
        draw.DrawCaptainAttributeRow(2, statRows[2], "AGILITY", state.playerStats.agility, "SPEED  DODGE", detailAttribute == 2);
        draw.DrawCaptainAttributeRow(3, statRows[3], "CUNNING", state.playerStats.cunning, "RANGED  XP", detailAttribute == 3);
        draw.DrawCaptainAttributeRow(4, statRows[4], "LUCK", state.playerStats.luck, "CRIT  LOOT", detailAttribute == 4);
        std::snprintf(line, sizeof(line), "HP %d/%d   ARMOR %d   DODGE DIST %d%%   CRIT %d%%", state.playerHealth, state.playerMaxHealth, game.PlayerArmor(), static_cast<int>(game.PlayerDodgeDistanceMultiplier() * 100.0f), static_cast<int>(game.PlayerCritChance() * 100.0f));
        if (game.Language() == GameLanguage::English)
        {
            draw.DrawHudText(0.136f, 0.594f, line, 0.00152f, OriginalInventoryPaletteCpu::Reload);
        }
        else
        {
            const std::wstring hp = game.ThemedHudWideText("HP");
            const std::wstring armor = game.ThemedHudWideText("ARMOR");
            const std::wstring dodge = game.ThemedHudWideText("DODGE DIST");
            const std::wstring crit = game.ThemedHudWideText("CRIT");
            std::swprintf(localizedLine, std::size(localizedLine), L"%ls %d/%d　%ls %d　%ls %d%%　%ls %d%%",
                hp.c_str(), state.playerHealth, state.playerMaxHealth, armor.c_str(), game.PlayerArmor(),
                dodge.c_str(), static_cast<int>(game.PlayerDodgeDistanceMultiplier() * 100.0f),
                crit.c_str(), static_cast<int>(game.PlayerCritChance() * 100.0f));
            draw.DrawUnicodeHudLineCached(0.136f, 0.594f, localizedLine, 0.00149f, OriginalInventoryPaletteCpu::Reload);
        }
        std::snprintf(line, sizeof(line), "MOVE %d%%   XP %d%%   SOCIAL %d%%   WORK %d%%", static_cast<int>(game.PlayerMoveBonus() * 100.0f), static_cast<int>(game.PlayerXpBonus() * 100.0f), static_cast<int>(game.PlayerSocialBonus() * 100.0f), static_cast<int>(game.PlayerWorkBonus() * 100.0f));
        if (game.Language() == GameLanguage::English)
        {
            draw.DrawHudText(0.136f, 0.626f, line, 0.00152f, OriginalInventoryPaletteCpu::Reload);
        }
        else
        {
            const std::wstring move = game.ThemedHudWideText("MOVE");
            const std::wstring xp = game.ThemedHudWideText("XP");
            const std::wstring social = game.ThemedHudWideText("SOCIAL");
            const std::wstring work = game.ThemedHudWideText("WORK");
            std::swprintf(localizedLine, std::size(localizedLine), L"%ls %d%%　%ls %d%%　%ls %d%%　%ls %d%%",
                move.c_str(), static_cast<int>(game.PlayerMoveBonus() * 100.0f), xp.c_str(), static_cast<int>(game.PlayerXpBonus() * 100.0f),
                social.c_str(), static_cast<int>(game.PlayerSocialBonus() * 100.0f), work.c_str(), static_cast<int>(game.PlayerWorkBonus() * 100.0f));
            draw.DrawUnicodeHudLineCached(0.136f, 0.626f, localizedLine, 0.00149f, OriginalInventoryPaletteCpu::Reload);
        }
        DrawLedgerAction(draw,.136f,.674f,.172f,.038f,"CONFIRM",pendingPoints>0);
        if (pendingPoints>0)
            draw.DrawSmallMenuButton(.324f,.674f,.112f,.038f,"RESET",false);
        else if(remainingPoints>0){
            const char* hint="USE + TO ASSIGN A POINT";
            draw.DrawHudText(.324f,.683f,hint,draw.FitHudTextPixelSize(hint,.236f,.024f,.00165f,.00104f),
                OriginalInventoryPaletteCpu::BrassDim);
        }
        // The five vertical subjects are one painting. Keep their full common composition
        // and mark the band that corresponds to the selected attribute.
        const float artHeight=std::min(.401f,.377f/draw.HudXFromY(1.5f));
        const float artWidth=draw.HudXFromY(artHeight*1.5f);
        const float artX=.594f+(.365f-artWidth)*.5f;
        const float artY=.207f+(.401f-artHeight)*.5f;
        if(PirateUi::HandbookPainting(draw,10,artX,artY,artWidth,artHeight,0)){
            const float band=artWidth*.2f;
            PirateUi::FolioRound(draw,OriginalInventoryPaletteCpu::Gold,
                artX+band*(detailAttribute+.06f),artY+artHeight+.004f,band*.88f,.004f,.002f);
        }
        draw.DrawCaptainAttributeTooltip(detailAttribute);
    }
    else if (state.inventoryTab == GameFunctions::kInventoryTabWeaponSkills)
    {
        const int selectedIndex = std::clamp(state.weaponSkillPageSelection, 0, GameFunctions::kWeaponSkillCount - 1);
        const WeaponSkillId selectedSkill = static_cast<WeaponSkillId>(selectedIndex);
        const WeaponSkillProgress& selectedProgress = game.PlayerWeaponSkillProgress(selectedSkill);
        WeaponSkillId currentSkill = WeaponSkillId::Unarmed;
        if (game.HasPlayerMelee()) currentSkill = game.WeaponSkillForMelee(game.Item(state.playerEquipment.melee), true);
        else if (game.HasPlayerRanged()) currentSkill = game.WeaponSkillForRanged(game.Item(state.playerEquipment.ranged));

        using P=OriginalInventoryPaletteCpu;
        draw.DrawHudText(.106f,.217f,"SKILLS",.00238f,P::Gold);
        draw.DrawHudText(.106f,.252f,"READ A MANUAL, THEN TRAIN THROUGH EFFECTIVE COMBAT",
            draw.FitHudTextPixelSize("READ A MANUAL, THEN TRAIN THROUGH EFFECTIVE COMBAT",.289f,.024f,.00160f,.00104f),P::BrassDim);
        draw.DrawHudQuad(P::BrassDim,.412f,.227f,draw.HudXFromY(.0023f),.551f,.58f);
        for(int i=0;i<GameFunctions::kWeaponSkillCount;++i){
            const auto skill=static_cast<WeaponSkillId>(i);
            const auto& progress=game.PlayerWeaponSkillProgress(skill);
            const auto r=PirateUi::WeaponSkillRect(i);
            const bool selected=i==selectedIndex,current=skill==currentSkill;
            const bool hover=PirateUi::LedgerControlOver(draw,r.x,r.y,r.w,r.h);
            DrawLedgerChoice(draw,r.x+.002f,r.y+.005f,r.w-.006f,.046f,game.WeaponSkillName(skill),.00213f,selected,hover);
            std::snprintf(line,sizeof(line),"%d / %d",progress.level,GameFunctions::kWeaponSkillMaxLevel);
            draw.DrawHudText(r.x+.012f,r.y+.058f,line,.00165f,progress.level>0?P::Crew:P::Reload);
            if(current){
                const float size=draw.FitHudTextPixelSize("EQUIPPED",r.w-.072f,.020f,.00138f,.00100f);
                draw.DrawHudText(r.x+r.w-.008f-draw.HudTextWidth("EQUIPPED",size),r.y+.059f,"EQUIPPED",size,P::Gold);
            }
        }
        // Preserve both figures and the sword at the top of the training canvas.
        const float artHeight=std::min(.415f,.354f/draw.HudXFromY(1.5f));
        const float artWidth=draw.HudXFromY(artHeight*1.5f);
        const float artX=.426f+(.354f-artWidth)*.5f;
        if(!PirateUi::HandbookPainting(draw,1,artX,.207f,artWidth,artHeight,0))
            DrawInventoryToken(draw,6+selectedIndex,.603f,.410f,.140f,0);
        constexpr float skillX=.795f,skillWidth=.164f;
        const auto title=game.ThemedHudWideText(game.WeaponSkillName(selectedSkill));
        DrawInventoryWideWithin(draw,skillX,.237f,skillWidth,title.c_str(),.00305f,P::Gold);
        const std::wstring level=game.ThemedHudWideText("LEVEL")+L" "+std::to_wstring(selectedProgress.level);
        DrawInventoryWideWithin(draw,skillX,.295f,skillWidth,level.c_str(),.00202f,P::Reload);
        if(selectedProgress.level>=GameFunctions::kWeaponSkillMaxLevel)
            draw.DrawHudText(skillX,.341f,"MASTERED",.00186f,P::Crew);
        else if(selectedProgress.level>0){
            const float needed=game.WeaponSkillExperienceForNextLevel(selectedProgress.level);
            std::swprintf(localizedLine,std::size(localizedLine),L"%ls %.1f / %.1f",game.ThemedHudWideText("XP").c_str(),selectedProgress.experience,needed);
            DrawInventoryWideWithin(draw,skillX,.339f,skillWidth,localizedLine,.00169f,P::Reload);
            draw.DrawHudProgressBar(P::GridDisabled,P::Crew,skillX,.373f,skillWidth,.007f,Clamp01(selectedProgress.experience/std::max(needed,.001f)));
        }else{
            draw.DrawHudText(skillX,.340f,"UNLEARNED",.00186f,P::BrassDim);
        }
        const char* baseAction = "BASE SPECIAL - RMB";
        const char* nodes[4]{"TECHNIQUE SLOT RESERVED", "TECHNIQUE SLOT RESERVED", "TECHNIQUE SLOT RESERVED", "TECHNIQUE SLOT RESERVED"};
        switch (selectedSkill)
        {
        case WeaponSkillId::Cutlass:
            baseAction = "BASE BLOCK - HOLD RMB";
            nodes[0] = "COUNTER SLASH - HOLD RMB > LMB";
            nodes[1] = "TURNING GUARD - LMB 2 > RMB";
            nodes[2] = "SPIN FINISHER - COMBO END > LMB";
            nodes[3] = "WAVE FINISHER - COMBO END > HOLD LMB";
            break;
        case WeaponSkillId::Axe:
            baseAction = "BASE HEAVY CHOP - RMB";
            nodes[0] = "HEAVY FOLLOWUP - HEAVY HIT > LMB";
            nodes[1] = "EXECUTION CHOP - COMBO END > RMB";
            nodes[2] = "AXE UPPERCUT - LMB 2 > LMB";
            nodes[3] = "WHIRLWIND - FOLLOWUP HIT > LMB";
            break;
        case WeaponSkillId::LightBlade:
            baseAction = "BASE DOWNWARD THRUST - RMB";
            nodes[0] = "TURNING CUT - THRUST HIT > LMB";
            nodes[1] = "SIDE CUT - DOWNWARD HIT > RMB";
            nodes[2] = "PASS THROUGH - COMBO END > LMB";
            nodes[3] = "DODGE FLURRY - PERFECT DODGE > LMB";
            break;
        case WeaponSkillId::Long:
            baseAction = "BASE BRACE - HOLD RMB";
            nodes[0] = "BRACE THRUST - HOLD RMB > LMB";
            nodes[1] = "LONG SWEEP - LMB 2 > LMB";
            nodes[2] = "RETREAT THRUST - COMBO END > RMB";
            nodes[3] = "PIERCING RUSH - BRACE HIT > LMB";
            break;
        case WeaponSkillId::Unarmed:
            baseAction = "BASE SHOVE - RMB";
            nodes[0] = "KNEE STRIKE - SHOVE HIT > LMB";
            nodes[1] = "ELBOW STRIKE - LMB 2 > LMB";
            nodes[2] = "DECK THROW - COMBO END > RMB";
            nodes[3] = "BRAWLER FINISHER - STAGGERED TARGET > LMB";
            break;
        case WeaponSkillId::Handgun:
            baseAction = "BASE AIM - HOLD RMB / FIRE LMB";
            break;
        case WeaponSkillId::LongGun:
            baseAction = "BASE AIM - HOLD RMB / FIRE LMB";
            break;
        case WeaponSkillId::Bow:
            baseAction = "BASE RMB AIM / HOLD LMB ARROW";
            nodes[0] = "EXPLOSIVE ARROW - SHIFT + HOLD LMB";
            break;
        default: break;
        }
        const std::wstring separator=game.Language()==GameLanguage::English?L" - ":L"－";
        const auto maneuver=[&](const char* key,float x,float y,float span,float size,P color){
            const std::wstring label=game.ThemedHudWideText(key);
            const auto cut=label.find(separator);
            DrawInventoryWideWithin(draw,x,y,span,label.substr(0,cut).c_str(),size,color);
            if(cut!=std::wstring::npos)
                DrawInventoryWideWithin(draw,x,y+.028f,span,label.c_str()+cut+separator.size(),.00158f,P::Reload);
        };
        maneuver(baseAction,skillX,.422f,skillWidth,.00196f,P::Crew);
        constexpr int levels[]{1,4,7,10};
        for(int i=0;i<4;++i){
            const bool unlocked=selectedProgress.level>=levels[i];
            const float x=.427f+float(i%2)*.270f, y=.647f+float(i/2)*.088f;
            std::snprintf(line,sizeof(line),"%d",levels[i]);
            draw.DrawHudText(x,y,line,.00234f,unlocked?P::Crew:P::BrassDim);
            maneuver(nodes[i],x+.028f,y,.225f,.00198f,unlocked?P::Reload:P::BrassDim);
            if(!unlocked){
                const std::wstring required=game.ThemedHudWideText("REQUIRES LEVEL")+L" "+std::to_wstring(levels[i]);
                DrawInventoryWideWithin(draw,x+.028f,y+.052f,.225f,required.c_str(),.00140f,P::BrassDim);
            }
        }

    }

    draw.DrawControlKeyIcon("TAB",.116f,.841f,.027f);
    draw.DrawHudText(.140f,.826f,"SWITCH PAGE",.0016f,OriginalInventoryPaletteCpu::Reload);
    if(state.inventoryTab==GameFunctions::kInventoryTabWeaponSkills)
        draw.DrawHudText(.402f,.826f,"BASE SPECIALS NEED NO BOOK  LEVEL TECHNIQUES UNLOCK AT 1 / 4 / 7 / 10",.00146f,OriginalInventoryPaletteCpu::Crew);

}
}

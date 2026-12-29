#pragma once
#include <cwchar>
#include "gameplay/ships/pirate_ship_life_effects.h"
#include "pirate_cabin_menu_host84h_cpu.h"

inline const wchar_t* CabinMenuText(const wchar_t* english,const wchar_t* chinese)
{
    if(g_gameLanguage==GameLanguage::English)return english;
    if(g_gameLanguage==GameLanguage::SimplifiedChinese)return chinese;
    struct Entry { const wchar_t* english; const wchar_t* japanese; };
    static constexpr Entry entries[]={
        {L"Cancelled. Nothing spent.",L"取り消しました。資材は消費していません。"},
        {L"Anchored management. World paused while this menu is open.",L"停泊中の管理。この画面を開いている間、世界は停止します。"},
        {L"Safe at anchor. Closing cancels unfinished work without spending resources.",L"安全に停泊中。閉じると未完了の作業を中止します。資材は消費しません。"},
        {L"CAPTAIN'S CABIN  /  PREPARATIONS",L"船長室 / 航海の準備"},
        {L"Fish %d   Food %d   Supplies %d",L"魚 %d   食料 %d   資材 %d"},
        {L"SELECT A PERSON",L"整備する人物を選択"},
        {L"CAPTAIN",L"船長"},
        {L"CREW",L"乗組員"},
        {L"MAKE FOOD",L"調理"},
        {L"REST & MEAL",L"休息と食事"},
        {L"HP %d/%d  Fed %d%%  Morale %d%%  %ls %d%%",L"生命 %d/%d  満腹 %d%%  士気 %d%%  %ls %d%%"},
        {L"Fatigue",L"疲労"},
        {L"Stamina",L"体力"},
        {L"Select a crew member to change duty.",L"左の乗組員を選び、優先任務を変更します。"},
        {L"Duty: %ls  / change",L"優先任務：%ls / 変更"},
        {L"Melee",L"近接武器"},
        {L"Ranged",L"遠隔武器"},
        {L"Charm/book",L"装飾品・書籍"},
        {L"None",L"なし"},
        {L"Profession weapons are fixed.",L"職業ごとの武器は固定されています。"},
        {L"PREPARE A RATION",L"船の食料を作る"},
        {L"1 fish → 1 food   /   1.6 seconds",L"魚 1 → 食料 1 / 1.6 秒"},
        {L"PREPARE ONE",L"1 食分を作る"},
        {L"Uses the existing ship galley recipe and food account.",L"完成した食料は船の食料庫に追加されます。"},
        {L"MEAL  -1 FOOD",L"食事 / 食料 -1"},
        {L"REST",L"休息"},
        {L"Meal: +48% fed; uses existing food effects. 0.7 s.",L"食事：満腹 +48%。食料の効果を適用。0.7 秒。"},
        {L"Rest: -36% fatigue, +4% morale. 1.4 s.",L"休息：疲労 -36%、士気 +4%。1.4 秒。"},
        {L"Rest: +35% stamina, +8% morale. 1.4 s.",L"休息：体力 +35%、士気 +8%。1.4 秒。"},
        {L"Rest does not revive crew or replace casualty recovery.",L"休息で死亡した乗組員は復活しません。"},
        {L"CANCEL WORK",L"作業を中止"},
        {L"BACK TO CABIN  [ESC]",L"船長室に戻る [Esc]"},
        {L"CAPTAIN'S CABIN",L"船長室"},
        {L"Chart the voyage. Assign the crew. Prepare for sea.",L"海図、乗組員の任務、調理と休息 / 室内の設備を選択"},
        {L"LEAVE CABIN  [ESC]",L"甲板に戻る [Esc]"},
        {L"Food %d   Fish %d   Supplies %d",L"食料 %d   魚 %d   資材 %d"},
        {L"Preparing... Reopen the station to cancel.",L"作業中…中止するには設備を開き直してください。"},
        {L"Return to your cabin entrance.",L"自船の船長室入口に戻ってください。"},
        {L"Cabin management is unavailable during threats or naval combat.",L"危険な状況や海戦中は船長室を利用できません。"},
        {L"Resolve casualties and return your crew first.",L"先に乗組員を船へ戻してください。"},
        {L"Finish the current voyage transition or interaction first.",L"現在の航海切り替えや操作を終えてください。"},
        {L"Finish the current action first.",L"現在の動作を終えてください。"},
        {L"Stop the ship and lower the anchor first.",L"船を止めて投錨してください。"},
        {L"A crew member is still returning.",L"まだ帰船中の乗組員がいます。"},
        {L"Crew are crossing or recovering; wait for them.",L"乗組員が移動中です。帰船をお待ちください。"},
        {L"Crew roster changed.",L"乗組員名簿が変更されました。"},
        {L"This crew member needs treatment in a safe town.",L"この乗組員は安全な町での治療が必要です。"},
        {L"This crew member is away or incapacitated.",L"この乗組員は不在、または行動できません。"},
        {L"This crew member has an active body; return them first.",L"この乗組員は船外で行動中です。先に帰船させてください。"},
        {L"Requires 1 fish.",L"魚が 1 匹必要です。"},
        {L"Requires 1 food.",L"食料が 1 食必要です。"},
        {L"Already fed.",L"すでに満腹です。"},
        {L"Already rested.",L"すでに十分休んでいます。"},
        {L"In progress. Materials are spent only on completion.",L"作業中。資材は完了時に消費します。"},
        {L"Completed. Your ship and crew records are updated.",L"完了しました。船の物資と人物の状態を更新しました。"},
        {L"Resources changed. Nothing spent.",L"物資の状態が変わりました。消費はありません。"},
        {L"Crew duty updated. Profession weapons stay fixed.",L"優先任務を変更しました。職業の武器は固定です。"},
    };
    for(const auto& entry:entries)if(std::wcscmp(english,entry.english)==0)return entry.japanese;
    return english;
}
inline XMFLOAT3 CabinMenuEntrance(){return FixedShipPoint({0,1.34f,-3.18f});}
inline bool CabinMenuAtEntrance()
{
    if(!CabinMenuEnabled()||!IsWorldDeckWalk()||g_game.shipArea!=ShipArea::Deck)return false;
    const auto local=ShipVisualWorldToLocal(CaptainWorldPosition(),g_game.shipPosition,g_game.shipYaw);
    const auto target=CabinMenuEntrance();
    return local.z> -3.50f*kFixedShipAssetScale&&Length2D(local,target)<.44f&&std::abs(local.y-target.y)<.15f;
}
inline const wchar_t* CabinMenuUnavailable()
{
    if(!CabinMenuEnabled()||g_game.flow!=GameFlow::Playing||!CabinMenuAtEntrance())
        return CabinMenuText(L"Return to your cabin entrance.",L"请回到己船舱门前。");
    if(NavalRuntimeActive()||IsShipBattleActive()||HasActiveCombatThreat())
        return CabinMenuText(L"Cabin management is unavailable during threats or naval combat.",L"发现威胁或海战期间，船舱管理不可用。");
    if(HasUnresolvedCrewCasualties())
        return CabinMenuText(L"Resolve casualties and return your crew first.",L"请先处理伤亡并让人员归船。");
    if(g_game.ship.hull<=0||PirateVoyage::runtime.gameOver||PirateVoyage::runtime.shipLossPending||
        PirateVoyage::runtime.personalDeathPending||g_game.arrivalTransitionActive||
        g_game.narrative.open||g_game.questBoard.open||g_game.pauseMenuOpen||g_game.shopOpen||
        g_game.inventoryOpen||g_game.lootContainerOpen||g_game.saveMenuOpen||g_game.debugPanelOpen)
        return CabinMenuText(L"Finish the current voyage transition or interaction first.",L"请先结束当前航程切换或其他交互。");
    if(g_game.playerHealth<=0||g_game.jumpVelocity!=0||g_game.playerRepairing||
        g_game.playerGrappleActive||g_game.playerClimbingShipLadder||g_game.playerDodgeActive||
        g_game.playerMeleeTimer>0||g_game.playerRangedAnim>0||g_game.playerItemUseTimer>0||
        g_game.playerHitReactionTimer>0||g_game.playerCombatHitStopTimer>0||g_game.playerControlLockTimer>0)
        return CabinMenuText(L"Finish the current action first.",L"请先结束当前动作。");
    if(!g_game.shipAnchorDeployed||g_game.shipAnchorDrop<.8f||ShipVelocityMagnitude()>=.5f)
        return CabinMenuText(L"Stop the ship and lower the anchor first.",L"请先停船并下锚。");
    for(int i=0;i<ActiveCrewCount();++i)
        if(g_game.crewMembers[i].returningToShip)
            return CabinMenuText(L"A crew member is still returning.",L"仍有船员正在归船。");
    for(const auto& unit:g_game.footUnits)
        if(unit.team==UnitTeam::Ally&&(unit.navalGangwayCrossing||unit.followGrappleActive||
            unit.navalRecovery!=NavalRecoveryPhase::None||unit.navalFrameShip>0))
            return CabinMenuText(L"Crew are crossing or recovering; wait for them.",L"人员正在过船或回收，请等待归队。");
    return nullptr;
}
inline const wchar_t* CabinMenuCrewUnavailable(int index)
{
    if(index<0)return nullptr;
    if(index>=ActiveCrewCount())return CabinMenuText(L"Crew roster changed.",L"船员名册已变化。");
    const auto& member=g_game.crewMembers[index];
    if(member.needsTownRecovery)
        return CabinMenuText(L"This crew member needs treatment in a safe town.",L"这名船员重伤，需回安全城镇治疗。");
    if(!member.aboardShip||member.returningToShip||member.health<=0)
        return CabinMenuText(L"This crew member is away or incapacitated.",L"这名船员未在船上或已失能。");
    // A deployed body is authoritative, regardless of whether it is currently
    // alive or moving. The menu never revives or rewrites a combat actor.
    for(const auto& unit:g_game.footUnits)if(unit.team==UnitTeam::Ally&&unit.crewIndex==index)
        return CabinMenuText(L"This crew member has an active body; return them first.",L"这名船员仍在外执行行动，请先完成归船。");
    return nullptr;
}
inline float CabinMenuJobDuration(CabinMenuJob job)
{return job==CabinMenuJob::PrepareFood?1.6f:job==CabinMenuJob::Meal?.7f:1.4f;}
inline const wchar_t* CabinMenuJobUnavailable(CabinMenuJob job,int target)
{
    if(const auto* reason=CabinMenuUnavailable())return reason;
    if(const auto* reason=CabinMenuCrewUnavailable(target))return reason;
    if(job==CabinMenuJob::PrepareFood&&g_game.ship.fish<=0)return CabinMenuText(L"Requires 1 fish.",L"需要 1 条鱼。");
    if(job==CabinMenuJob::Meal)
    {
        if(g_game.ship.food<=0)return CabinMenuText(L"Requires 1 food.",L"需要 1 份食物。");
        const float hunger=target<0?g_game.playerHunger:g_game.crewMembers[target].hunger;
        if(hunger>=.995f)return CabinMenuText(L"Already fed.",L"已吃饱，无需消耗食物。");
    }
    if(job==CabinMenuJob::Rest)
    {
        const bool useful=target<0?(g_game.stamina<.995f||g_game.playerMorale<.995f):
            (g_game.crewMembers[target].fatigue>.005f||g_game.crewMembers[target].morale<.995f);
        if(!useful)return CabinMenuText(L"Already rested.",L"状态充足，无需休息。");
    }
    return nullptr;
}
inline void CloseCabinMenu()
{
    CancelCabinMenuForTransition();
    if(PirateCabinMenuOriginalCpu84h::HostWindow()){ReleaseCapture();CaptureMouse(PirateCabinMenuOriginalCpu84h::HostWindow(),
        ShouldCaptureMouseForGameplay()&&!g_game.lootContainerOpen);}
}
inline bool OpenCabinMenu()
{
    if(const auto* reason=CabinMenuUnavailable()){LogMessage(reason);return true;}
    ResetCabinMenuSession();g_cabinMenu.open=true;
    g_cabinMenu.notice=CabinMenuText(L"Safe at anchor. Closing cancels unfinished work without spending resources.",
        L"已安全停泊。关闭界面会取消未完成的操作，不扣材料。");
    StopPlayerPlanarMovement();g_game.playerNormalAttackHeld=false;
    g_game.playerRangedAiming=false;
    EndPlayerGuard();g_game.playerSpecialHeld=false;
    g_game.playerAttackInputBufferTimer=0;
    g_game.playerDodgeInputBufferTimer=0;g_game.playerGuardInputBufferTimer=0;
    g_game.playerInteractPhysicalHeld=true;g_game.playerJumpPhysicalHeld=true;
    for(auto& key:g_game.keys)key=false;
    if(PirateCabinMenuOriginalCpu84h::HostWindow()){ReleaseCapture();CaptureMouse(PirateCabinMenuOriginalCpu84h::HostWindow(),false);}
    return true;
}
inline void SelectCabinMenuFunction(int tab)
{
    if(!g_cabinMenu.open||tab<0||tab>3)return;
    ReleaseCabinChartPointer();
    if(tab==3){g_cabinMenu.view=CabinMenuView::Chart;return;}
    g_cabinMenu.tab=tab;g_cabinMenu.view=CabinMenuView::Service;
}
inline void ReturnToCabinRoom()
{
    if(!g_cabinMenu.open)return;
    ReleaseCabinChartPointer();g_cabinMenu.view=CabinMenuView::Room;
    // The one bound job may finish while viewing the room; returning never
    // starts another job, retargets the person, or commits resources early.
}
inline void StartCabinMenuJob(CabinMenuJob job)
{
    if(!g_cabinMenu.open||HasActiveCabinMenuTransaction())return;
    const int target=g_cabinMenu.crew;
    if(const auto* reason=CabinMenuJobUnavailable(job,target)){g_cabinMenu.notice=reason;return;}
    ++g_cabinMenu.serial;g_cabinMenu.target=target;g_cabinMenu.job=job;g_cabinMenu.elapsed=0;
    g_cabinMenu.notice=CabinMenuText(L"In progress. Materials are spent only on completion.",L"正在进行，完成时才扣除材料。");
}
inline void UpdateCabinMenu(float dt)
{
    if(!g_cabinMenu.open)return;
    if(const auto* reason=CabinMenuUnavailable()){LogMessage(reason);CloseCabinMenu();return;}
    StopPlayerPlanarMovement();
    if(g_cabinMenu.job==CabinMenuJob::None||!std::isfinite(dt)||dt<=0||!PirateCabinMenuOriginalCpu84h::HostWindow()||
        GetForegroundWindow()!=PirateCabinMenuOriginalCpu84h::HostWindow())return;
    const auto job=g_cabinMenu.job;const int target=g_cabinMenu.target;
    if(const auto* reason=CabinMenuJobUnavailable(job,target))
    {g_cabinMenu.notice=reason;g_cabinMenu.job=CabinMenuJob::None;return;}
    g_cabinMenu.elapsed+=std::min(dt,.10f);
    if(g_cabinMenu.elapsed<CabinMenuJobDuration(job)||g_cabinMenu.committing)return;
    g_cabinMenu.committing=true;
    const auto kind=job==CabinMenuJob::PrepareFood?ShipStationKind::Galley:
        job==CabinMenuJob::Meal?ShipStationKind::FoodBarrel:ShipStationKind::Hammock;
    const bool applied=ApplyShipLifeService(kind,target);
    g_cabinMenu.job=CabinMenuJob::None;g_cabinMenu.committing=false;g_cabinMenu.elapsed=0;
    g_cabinMenu.notice=applied?CabinMenuText(L"Completed. Your ship and crew records are updated.",L"已完成，船上物资和人员状态已更新。"):
        CabinMenuText(L"Resources changed. Nothing spent.",L"材料状态已变化，未扣除资源。");
}
inline void CabinMenuConfigureCrew(int action)
{
    if(!g_cabinMenu.open||HasActiveCabinMenuTransaction()||g_cabinMenu.crew<0)return;
    if(const auto* reason=CabinMenuUnavailable()){g_cabinMenu.notice=reason;return;}
    if(const auto* reason=CabinMenuCrewUnavailable(g_cabinMenu.crew)){g_cabinMenu.notice=reason;return;}
    if(action!=0)return;
    const int index=g_cabinMenu.crew;
    if(action==0){g_game.crewMembers[index].workPriority=NextWorkPriority(g_game.crewMembers[index].workPriority);RecalculateCrewStats();}
    g_cabinMenu.notice=CabinMenuText(L"Crew duty updated. Profession weapons stay fixed.",L"已更新船员岗位，职业武器保持固定。");
}

#include "platform/windows/pirate_window_mode.h"
#include "platform/windows/pirate_windows_resource.h"
#include "platform/windows/pirate_ui_validation_input.h"
#include "pirate_launch_resource_plan.h"
#include "platform/windows/pirate_platform_dpi.h"
#include "pirate_captain_name_input.h"
#include "platform/windows/pirate_ime_context.h"
#include "pirate_loading_screen.h"
#include "pirate_frame_clock.h"
#include "platform/windows/pirate_mouse_capture.h"
#include "platform/windows/pirate_message_pump.h"
#include "diagnostics/pirate_frame_statistics.h"
#include "gameplay/inventory/pirate_inventory_drop.h"
#include "gameplay/inventory/pirate_held_assignment.h"

// Game policy stays here; the window-mode module owns only Win32 state.
void ApplyBorderlessFullscreenWindow(HWND hwnd, bool active);

PirateIme::WindowContexts g_imeContexts;
bool g_gameImePolicyUpdating = false;
std::wstring g_imeCommittedEchoToIgnore;
PirateCaptainNameInput::Control g_captainNameInput;

PirateCaptainNameInput::FontLanguage CaptainNameFontLanguage()
{
    if (g_gameLanguage == GameLanguage::Japanese)
        return PirateCaptainNameInput::FontLanguage::Japanese;
    if (g_gameLanguage == GameLanguage::SimplifiedChinese)
        return PirateCaptainNameInput::FontLanguage::SimplifiedChinese;
    return PirateCaptainNameInput::FontLanguage::Latin;
}

void UpdateCaptainNameCompositionFromControl(const wchar_t* text)
{
    // A null notification only redraws: the native IME had no readable context.
    if (text) wcsncpy_s(g_game.captainNameComposition, text, _TRUNCATE);
    RebuildCaptainNameInputMeshes();
    if (g_renderer.hwnd) InvalidateRect(g_renderer.hwnd, nullptr, FALSE);
}

void UpdateCaptainNameFromControl(const wchar_t* text)
{
    wcsncpy_s(g_game.captainName, text, _TRUNCATE);
    g_game.captainNameComposition[0] = L'\0';
    RebuildCaptainNameInputMeshes();
    if (g_renderer.hwnd) InvalidateRect(g_renderer.hwnd, nullptr, FALSE);
}

void LayoutCaptainNameEdit(HWND parent)
{
    if (!parent) return;
    g_captainNameInput.Layout(CaptainNameFontLanguage());
}

void SyncCaptainNameEditFromGame()
{
    g_captainNameInput.SetText(g_game.captainName, LocalizedText("TYPE A NAME"));
}

HWND CaptainNameImeTarget(HWND mainWindow)
{
    return g_captainNameInput.Window() ? g_captainNameInput.Window() : mainWindow;
}

void ApplyBorderlessFullscreenWindow(HWND hwnd, bool active)
{
    if (PiratePerformanceSuite::BackgroundDiagnostic() || Quiet::HiddenTest()) return;
    if (!hwnd || PirateWindowMode::IsWindowed(hwnd)) return;
    MONITORINFO monitor{};
    monitor.cbSize = sizeof(monitor);
    if (!GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &monitor))
    {
        return;
    }
    // The captain-name field is a real child EDIT so Windows/TSF IMEs can
    // render their inline composition and candidate UI.  Excluding child
    // rectangles from the DirectX host prevents Present from covering it.
    SetWindowLongPtrW(hwnd, GWL_STYLE, static_cast<LONG_PTR>(WS_POPUP | WS_CLIPCHILDREN));
    const RECT& bounds = monitor.rcMonitor;
    SetWindowPos(
        hwnd,
        active ? HWND_TOPMOST : HWND_NOTOPMOST,
        bounds.left,
        bounds.top,
        bounds.right - bounds.left,
        bounds.bottom - bounds.top,
        SWP_FRAMECHANGED | SWP_NOOWNERZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

PirateMouseCapture::Controller g_mouseCapture;

bool MouseMovePredatesCapture()
{
    return g_mouseCapture.MovePredatesCapture();
}

// Capture was transferred by Windows. Restore gameplay cursor state without
// releasing the new owner's capture (for example another UI control).
void ForgetLostGameplayMouseCapture()
{
    g_mouseCapture.ForgetLostCapture(g_game.mouseCaptured);
}

void CaptureMouse(HWND hwnd, bool capture)
{
    // Suite input is consumed inside the simulation; it never owns the desktop pointer.
    if (PiratePerformanceSuite::Active() || (Tidebreak::enabled && PirateUiValidationInput::Enabled()) || PiratePrologue::Review() || (capture && PiratePrologue::Auto()))
    {
        g_mouseCapture.ResetPendingMoves();
        g_game.mouseCaptured = false;
        return;
    }
    g_mouseCapture.Apply(hwnd, capture, g_game.mouseCaptured, g_game.lastMouse);
}

bool WorkbenchTextInputRequested()
{
    return (g_game.debugPanelOpen || PirateGraphics::workbench.open) &&
        ImGui::GetCurrentContext() && ImGui::GetIO().WantTextInput;
}

void CloseGameIme(HWND hwnd)
{
    if (!hwnd || g_gameImePolicyUpdating) return;
    g_gameImePolicyUpdating=true; // Association/focus changes can re-enter WindowProc.
    const bool nativeEditOwnedFocus=g_captainNameInput.Window() && GetFocus()==g_captainNameInput.Window();
    if (g_captainNameInput.Window()) g_imeContexts.DetachNativeControl(g_captainNameInput.Window());
    if (WorkbenchTextInputRequested()) g_imeContexts.RestoreMainWindow(hwnd);
    else g_imeContexts.DetachMainWindow(hwnd);
    g_game.captainNameNativeEditVisible=false;
    if (g_captainNameInput.Window() && IsWindowVisible(g_captainNameInput.Window())) ShowWindow(g_captainNameInput.Window(),SW_HIDE);
    // Hiding a child does not return focus. Never take focus from another app.
    if (nativeEditOwnedFocus && GetForegroundWindow()==hwnd) SetFocus(hwnd);
    g_gameImePolicyUpdating=false;
}

void DisableGameIme(HWND hwnd)
{
    if (!hwnd)
    {
        return;
    }
    CloseGameIme(hwnd);
}

void PositionCaptainNameIme(HWND hwnd)
{
    if (!hwnd) return;
    if (g_captainNameInput.Window())
    {
        // The native edit owns a real caret. Let the selected IME position its
        // composition and candidate UI from that caret instead of overriding
        // modern TSF-backed candidate windows with legacy IMM coordinates.
        return;
    }
    RECT client{};
    GetClientRect(hwnd, &client);
    const LONG width = std::max<LONG>(client.right - client.left, 1);
    const LONG height = std::max<LONG>(client.bottom - client.top, 1);
    constexpr auto rect = PirateUi::CreationNameInput;
    const POINT inputPoint{
        static_cast<LONG>(rect.x * width),
        static_cast<LONG>(rect.y * height)};
    PirateIme::BorrowedContext contextAccess(hwnd);
    const HIMC context = contextAccess.Get();
    if (!context) return;
    COMPOSITIONFORM composition{};
    composition.dwStyle = CFS_POINT;
    composition.ptCurrentPos = inputPoint;
    ImmSetCompositionWindow(context, &composition);
    CANDIDATEFORM candidate{};
    candidate.dwIndex = 0;
    candidate.dwStyle = CFS_EXCLUDE;
    const LONG bottom = static_cast<LONG>((rect.y + rect.h) * height);
    candidate.ptCurrentPos = {inputPoint.x, bottom};
    candidate.rcArea = {inputPoint.x, inputPoint.y, static_cast<LONG>((rect.x + rect.w) * width), bottom};
    ImmSetCandidateWindow(context, &candidate);
    contextAccess.Release();
}

void EnableCaptainNameIme(HWND hwnd)
{
    if (!hwnd || g_gameImePolicyUpdating) return;
    // Delayed focus/language notifications can arrive after the flow already
    // advanced. Never allow the native child control outside the name page.
    if (g_game.flow != GameFlow::CaptainName)
    {
        g_game.captainNameNativeEditVisible = false;
        if (g_captainNameInput.Window()) ShowWindow(g_captainNameInput.Window(), SW_HIDE);
        return;
    }
    g_gameImePolicyUpdating=true;
    if (g_captainNameInput.Window()) g_imeContexts.DetachMainWindow(hwnd);
    LayoutCaptainNameEdit(hwnd);
    SyncCaptainNameEditFromGame();
    if (g_captainNameInput.Window())
    {
        SetWindowPos(
            g_captainNameInput.Window(),
            HWND_TOP,
            0,
            0,
            0,
            0,
            SWP_NOMOVE | SWP_NOSIZE | SWP_NOOWNERZORDER | SWP_SHOWWINDOW);
        g_game.captainNameNativeEditVisible = true;
    }
    const HWND target = CaptainNameImeTarget(hwnd);
    g_imeContexts.OpenNameInput(target);
    if (g_captainNameInput.Window())
    {
        SetFocus(g_captainNameInput.Window());
        RedrawWindow(
            g_captainNameInput.Window(),
            nullptr,
            nullptr,
            RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_UPDATENOW);
    }
    PositionCaptainNameIme(hwnd);
    g_gameImePolicyUpdating=false;
}

void DestroyCaptainNameInput(HWND mainWindow)
{
    // Keep policy blocked across association restoration and child destruction;
    // both can synchronously dispatch focus/input messages into the host.
    g_gameImePolicyUpdating = true;
    const auto nameInputHost = g_captainNameInput.HasOriginalProcedure()
        ? PirateIme::NameInputHost::NativeControl
        : PirateIme::NameInputHost::MainWindow;
    g_imeContexts.RestoreNativeControlBeforeDestroy(g_captainNameInput.Window());
    g_captainNameInput.Destroy();
    g_imeContexts.FinishShutdown(mainWindow, nameInputHost);
    g_gameImePolicyUpdating = false;
}

void RebuildCaptainNameText()
{
    RebuildCaptainNameInputMeshes();
    if (g_renderer.hwnd) InvalidateRect(g_renderer.hwnd, nullptr, FALSE);
}

#include "gameplay/ui/pirate_character_book_input_original_cpu83d.h"
struct OriginalCharacterNameMutationHost83d
{
    auto& State()const{return g_game;}
    void RebuildName()const{RebuildCaptainNameText();}
};

void ClearCaptainNameComposition()
{
    OriginalCharacterNameMutationHost83d game;
    PirateCharacterBookInputOriginalCpu::ClearComposition(game);
}

void AppendCaptainNameText(const wchar_t* text, size_t count)
{
    OriginalCharacterNameMutationHost83d game;
    PirateCharacterBookInputOriginalCpu::AppendName(game,text,count);
}

void BackspaceCaptainName()
{
    OriginalCharacterNameMutationHost83d game;
    PirateCharacterBookInputOriginalCpu::BackspaceName(game);
}

struct HudPoint
{
    float x = 0.0f;
    float y = 0.0f;
};

PirateLaunch::ResourcePlan g_deferredLaunchPlan{};
int g_deferredLaunchStage = 0;
bool g_menuMusicPointerDown = false;
HudPoint g_menuMusicDragOffset{};
bool g_menuMusicDragging = false;
bool g_worldMapDragging = false;
bool g_worldMapDragMoved = false;
HudPoint g_worldMapDragStart{};
HudPoint g_worldMapDragLast{};
int g_debugWeatherSliderDrag = -1;
void BeginDeferredLaunch(DeferredLaunchKind kind);
bool ProcessDeferredLaunch();
bool HitRect(const HudPoint& point, float left, float top, float width, float height);
void HandleWorldMapClick(const HudPoint& point);

#include "gameplay/ui/pirate_menu_music_input_original85v_cpu.h"
#include "gameplay/ui/pirate_menu_music_original_host85v_cpu.inl"

HudPoint MouseToHudPoint(LPARAM lParam)
{
    // DrawHud uses the full client-area viewport, so UI hit testing must use
    // the full client area as well. The presentation viewport follows the
    // allocated scene aspect; workbench world picking converts this HUD point
    // into that viewport separately.
    const float width = static_cast<float>(std::max<UINT>(g_renderer.width, 1));
    const float height = static_cast<float>(std::max<UINT>(g_renderer.height, 1));
    return {
        static_cast<float>(GET_X_LPARAM(lParam)) / width,
        static_cast<float>(GET_Y_LPARAM(lParam)) / height};
}

HudPoint ScreenMouseToHudPoint(HWND hwnd, LPARAM lParam)
{
    POINT point{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
    ScreenToClient(hwnd, &point);
    const float width = static_cast<float>(std::max<UINT>(g_renderer.width, 1));
    const float height = static_cast<float>(std::max<UINT>(g_renderer.height, 1));
    return {
        static_cast<float>(point.x) / width,
        static_cast<float>(point.y) / height};
}

void ClampWorldMapViewCenter()
{
    const float centerX = std::clamp(
        g_game.shipPosition.x + g_game.mapViewOffsetX,
        -kWorldLimit,
        kWorldLimit);
    const float centerZ = std::clamp(
        g_game.shipPosition.z + g_game.mapViewOffsetZ,
        -kWorldLimit,
        kWorldLimit);
    g_game.mapViewOffsetX = centerX - g_game.shipPosition.x;
    g_game.mapViewOffsetZ = centerZ - g_game.shipPosition.z;
}

#include "gameplay/navigation/pirate_inventory_chart_input_original_cpu.h"
PirateInventoryChartInputOriginalCpu::HostCpu NormalChartInputHostCpu()
{ return {g_renderer.hwnd,std::max<UINT>(g_renderer.width,1),std::max<UINT>(g_renderer.height,1)}; }
bool BeginWorldMapDrag(HWND hwnd, const HudPoint& point)
{
    auto host=NormalChartInputHostCpu();host.window=hwnd;
    return PirateInventoryChartInputOriginalCpu::BeginWorldMapDrag(host,point);
}

void UpdateWorldMapDrag(const HudPoint& point)
{
    PirateInventoryChartInputOriginalCpu::UpdateWorldMapDrag(NormalChartInputHostCpu(),point);
}

bool EndWorldMapDrag(const HudPoint& point)
{
    return PirateInventoryChartInputOriginalCpu::EndWorldMapDrag(NormalChartInputHostCpu(),point);
}

bool ZoomWorldMapAtPoint(const HudPoint& point, short wheelDelta)
{
    return PirateInventoryChartInputOriginalCpu::ZoomWorldMapAtPoint(NormalChartInputHostCpu(),point,wheelDelta);
}

bool HitRect(const HudPoint& point, float left, float top, float width, float height)
{
    return point.x >= left && point.x <= left + width && point.y >= top && point.y <= top + height;
}

void ToggleActionArenaInventory(HWND hwnd);



bool ShouldCaptureMouseForGameplay()
{
    if (PiratePerformanceSuite::Active()) return false;
    return g_game.flow == GameFlow::Playing &&
        !PirateColossusFormWheel::open &&
        (!PirateGraphics::flyCamera.enabled || PirateControlledCreature::OwnsPlayer()) &&
        !g_cabinMenu.open &&
        !g_game.narrative.open &&
        !g_game.questBoard.open &&
        !g_game.pauseMenuOpen &&
        !g_game.inventoryOpen &&
        !g_game.shopOpen &&
        !g_game.saveMenuOpen &&
        !g_game.debugPanelOpen &&
        !(g_game.actionTestArena &&
            (g_game.actionArenaPhase == ActionArenaPhase::RewardChoice ||
                g_game.actionArenaPhase == ActionArenaPhase::Defeat));
}

#include "gameplay/ui/pirate_menu_input_original_cpu.h"
#include "gameplay/ui/pirate_main_menu_input_original_cpu.h"
void ClosePauseMenu(HWND hwnd)
{ PirateMenuInputOriginalCpu::Close(hwnd); }

void OpenPauseMenu(HWND hwnd)
{ PirateMenuInputOriginalCpu::Open(hwnd); }

void TogglePauseMenu(HWND hwnd)
{
    if (g_game.pauseMenuOpen)
    {
        ClosePauseMenu(hwnd);
    }
    else
    {
        OpenPauseMenu(hwnd);
    }
}

bool HitWorldMapPanel(const HudPoint& point)
{
    return PirateInventoryChartInputOriginalCpu::HitWorldMapPanel(NormalChartInputHostCpu(),point);
}

void HandleWorldMapClick(const HudPoint& point);




























#include "gameplay/ui/pirate_quest_board_input_original_cpu.h"
bool HandleQuestBoardClick(const HudPoint& point)
{
    if (!g_game.questBoard.open)
    {
        return false;
    }
    if (HitRect(point, 0.884f, 0.064f, 0.046f, 0.050f))
    {
        CloseQuestBoard(true);
        return true;
    }
    for (int row = 0; row <= kSideQuestCount; ++row)
    {
        if (HitRect(
                point,
                kQuestBoardListLeft,
                kQuestBoardListTop + static_cast<float>(row) * kQuestBoardRowStep,
                kQuestBoardListWidth,
                kQuestBoardRowHeight))
        {
            g_game.questBoard.selection = row;
            PlayUiSfx(UiSfxCue::Click);
            return true;
        }
    }
    if (HitRect(
            point,
            kQuestBoardTrackLeft,
            kQuestBoardTrackTop,
            kQuestBoardButtonWidth,
            kQuestBoardButtonHeight))
    {
        ToggleSelectedQuestTracking();
        return true;
    }
    if (HitRect(
            point,
            kQuestBoardActionLeft,
            kQuestBoardActionTop,
            kQuestBoardButtonWidth,
            kQuestBoardButtonHeight))
    {
        ActivateSelectedQuestBoardEntry();
        return true;
    }
    return true;
}

void FinishCaptainNamePageTurn();
struct OriginalCharacterBookInputHost83d
{
    using Flow=GameFlow;
    HWND window=nullptr;
    auto& State()const{return g_game;}
    bool HitRect(const HudPoint& point,float x,float y,float w,float h)const{return ::HitRect(point,x,y,w,h);}
    bool TurnActive()const{return CharacterBookPageTurnActive();}
    bool ChoiceCommitted()const{return CharacterBookChoiceCommitted();}
    void CommitChoice()const{CommitCharacterBookChoice();}
    void ClearComposition()const{ClearCaptainNameComposition();}
    void CloseIme()const{CloseGameIme(window);}
    bool RequestTurn(Flow flow,void(*completion)()=nullptr)const{return RequestCharacterBookPageTurn(flow,completion);}
    static auto NameCompletion(){return FinishCaptainNamePageTurn;}
    void ResetKeys()const{ResetGameKeys();}
    void ReleasePointer()const{CaptureMouse(window,false);}
    void NewGame()const{BeginDeferredLaunch(DeferredLaunchKind::NewGame);}
    void RebuildAppearance()const{RebuildCaptainAppearanceMesh();}
};

#include "gameplay/ui/pirate_character_book_entry_original_cpu83e.h"
struct OriginalCharacterBookEntryHost83e : OriginalCharacterBookInputHost83d
{
    const wchar_t* DefaultName()const{return DefaultCaptainName();}
    void BeginAtPage(Flow flow)const{BeginCharacterBookAtPage(flow);}
    void RebuildName()const{RebuildCaptainNameText();}
    void EnableIme()const{EnableCaptainNameIme(window);}
};

void CycleCharacterAppearance(int field, int direction)
{
    OriginalCharacterBookInputHost83d game;
    PirateCharacterBookInputOriginalCpu::CycleAppearance(game,field,direction);
}

void FinishCaptainNamePageTurn()
{
    RebuildCaptainNameText();
    EnableCaptainNameIme(g_renderer.hwnd);
}



#include "diagnostics/scenes/pirate_naval_setup_input_original85dv_cpu.h"
struct OriginalNavalSetupInputHost85dvCpu
{
    void Return()const{g_game.flow=GameFlow::MainMenu;}
    void Start()const{BeginDeferredLaunch(DeferredLaunchKind::NavalTest);}
    void ResetKeys()const{ResetGameKeys();}
    void Title()const{SetWindowTitle();}
};

void HandleFlowClick(const HudPoint& point)
{
    if (PirateVoyage::runtime.showGameOver)
    {
        if (HitRect(point, 0.30f, 0.55f, 0.40f, 0.055f)) PirateVoyage::runtime.showGameOver = false;
        return;
    }
    if (g_game.flow == GameFlow::NavalTestSetup)
    {
        OriginalNavalSetupInputHost85dvCpu host;
        (void)PirateNavalSetupInputOriginal85dvCpu::Click(host,point);
        return;
    }


    if (g_game.flow == GameFlow::MainMenu)
    {
        using namespace QuietMenu;
        const int line=Hit(point.x,point.y);
        if(line<0)return;
        Select(line);
        switch(Entry(line).action){
        case Action::Gallery:Open(Page::Gallery);return;
        case Action::Settings:Open(Page::Settings,int(g_gameLanguage));return;
        case Action::Back:Return();return;
        case Action::English:SetGameLanguage(GameLanguage::English);return;
        case Action::Chinese:SetGameLanguage(GameLanguage::SimplifiedChinese);return;
        case Action::Japanese:SetGameLanguage(GameLanguage::Japanese);return;
        case Action::Music:Open(Page::Music,1);return;
        case Action::Previous:CycleMenuMusic(-1);return;
        case Action::Next:CycleMenuMusic(1);return;
        case Action::Pause:SetMenuMusicPaused(!g_audio.menuMusicPaused);return;
        case Action::Volume:g_game.musicVolume=Quiet::Clamp((point.x-VolLeft())/VolWidth());UpdateAudio(0.f);return;
        case Action::Prologue:case Action::Demo:case Action::Duel:
            PiratePrologue::Key(Entry(line).key,false);return;
        case Action::New:
        {
            OriginalCharacterBookEntryHost83e game;game.window=g_renderer.hwnd;
            PirateCharacterBookEntryOriginalCpu::Begin(game);
            break;
        }
        case Action::Naval:{static bool firstNavalDemo=true;if(firstNavalDemo){SelectNavalTestPreset(5);firstNavalDemo=false;}g_game.flow=GameFlow::NavalTestSetup;break;}
        case Action::Transform:BeginDeferredLaunch(DeferredLaunchKind::ColossusTest);break;
        case Action::Encounter:BeginDeferredLaunch(DeferredLaunchKind::ColossusEncounter);break;
        case Action::Town:BeginDeferredLaunch(DeferredLaunchKind::TownTest);break;
        case Action::Quit:PostMessageW(g_renderer.hwnd,WM_CLOSE,0,0);break;
        default:break;
        }
        return;
    }

    OriginalCharacterBookInputHost83d game;game.window=g_renderer.hwnd;
    PirateCharacterBookInputOriginalCpu::Click(game,point);
}

// Process UI requests after dispatch, before the next simulation input sample.
void ReconcileInspectionInputOwnership()
{
    static bool panelWasOpen=false,cameraWasEnabled=false;
    if(!HasDx11InputOwner())return;
    const bool explicitReturn=PirateGraphics::returnGameplayInputRequested;
    PirateGraphics::returnGameplayInputRequested=false;
    if(explicitReturn) {
        if(CloudComparison::running)CloudComparison::Cancel("Returned to gameplay controls");
        PirateGraphics::flyCamera.enabled=false;PirateGraphics::flyCamera.look=false;
        PirateGraphics::flyCamera.rawX=PirateGraphics::flyCamera.rawY=0;
        PirateGraphics::workbench.picking=false;g_game.debugPanelOpen=false;
        g_game.debugCloudDiagnosticFrozen=false;
    }
    const bool gameplayCamera=!PirateGraphics::flyCamera.enabled ||
        (PirateControlledCreature::OwnsPlayer() && !PirateGraphics::parameterComparisonHeld);
    const bool returned=explicitReturn||(panelWasOpen&&!g_game.debugPanelOpen&&gameplayCamera)||
        (cameraWasEnabled&&!PirateGraphics::flyCamera.enabled&&!g_game.debugPanelOpen);
    panelWasOpen=g_game.debugPanelOpen;cameraWasEnabled=PirateGraphics::flyCamera.enabled;
    if(!returned)return;
    PirateGraphics::AdvanceCamera(g_renderer.hwnd,0,g_game.debugPanelOpen);
    ResetGameKeys();
    if(ImGui::GetCurrentContext()){ImGui::GetIO().ClearInputKeys();ImGui::GetIO().ClearInputMouse();}
    if(Dx11GameplayWindowFocused()&&ShouldCaptureMouseForGameplay()) {
        SetFocus(g_renderer.hwnd);CaptureMouse(g_renderer.hwnd,true);
    }
}

void ToggleDebugFpsOverlay();

bool HandlePauseMenuClick(HWND hwnd, const HudPoint& point)
{
    if(g_game.pauseMenuOpen && g_game.pauseMenuTab==1){
        const int choice=QuietControls::LanguageRow{}.Hit(point.x,point.y);
        if(choice>=0){SetGameLanguage(static_cast<GameLanguage>(choice));return true;}
    }
    return PirateMenuInputOriginalCpu::PauseClick(hwnd,point);
}

void EquipItemFromInventory(int inventorySlot)
{
    if (inventorySlot < 0 || inventorySlot >= static_cast<int>(g_game.inventory.size()))
    {
        return;
    }

    const int itemIndex = g_game.inventory[static_cast<size_t>(inventorySlot)];
    if (itemIndex < 0)
    {
        LogMessage(L"Empty inventory slot.");
        return;
    }

    const ItemDef& item = Item(itemIndex);
    switch (item.kind)
    {
    case ItemKind::Melee:
        AssignInventorySlotToHeldSlot(g_game.heldItemSlot, inventorySlot, true);
        LogMessage(L"Melee weapon held.");
        break;
    case ItemKind::Ranged:
        AssignInventorySlotToHeldSlot(g_game.heldItemSlot, inventorySlot, true);
        LogMessage(L"Ranged weapon held.");
        break;
    case ItemKind::Grapple:
        if (MoveInventorySlotToEquipment(inventorySlot, g_game.playerEquipment, L"Grapple equipped."))
        {
            SanitizeHeldItemSlots();
            SyncPlayerEquipmentFromHeldItem();
        }
        break;
    case ItemKind::Trinket:
        {
            // A worn lantern occupies four cells when returned by a swap.
            // Reserve room for the outgoing charm before committing either item.
            const int worn = g_game.playerEquipment.trinket;
            if (IsValidItemIndex(worn))
            {
                const int x = g_game.inventoryGridX[inventorySlot], y = g_game.inventoryGridY[inventorySlot];
                const bool rotated = g_game.inventoryGridRotated[inventorySlot];
                g_game.inventory[inventorySlot] = worn;
                const bool fits = InventoryPlacementFits(inventorySlot,x,y) || TryPlaceInventorySlotFirstFit(inventorySlot);
                g_game.inventory[inventorySlot] = itemIndex;
                if (!fits)
                {
                    g_game.inventoryGridX[inventorySlot] = x;
                    g_game.inventoryGridY[inventorySlot] = y;
                    g_game.inventoryGridRotated[inventorySlot] = rotated;
                    LogMessage(L"Make room for the equipped trinket first.");
                    return;
                }
            }
            if (MoveInventorySlotToEquipment(inventorySlot,g_game.playerEquipment,L"Trinket equipped."))
            {
                for (auto& hand : g_game.heldItemSlots)
                    if (hand.kind == HeldItemSlotKind::InventoryItem && hand.index == inventorySlot) hand = {};
                SyncPlayerEquipmentFromHeldItem();
                g_game.inventorySelectedEquipmentSlot = 4;
            }
        }
        break;
    case ItemKind::Clothing:
        MoveInventorySlotToPlayerWearable(inventorySlot, ItemKind::Clothing, 0, L"Clothing equipped.");
        break;
    case ItemKind::Pocket:
        MoveInventorySlotToPlayerWearable(
            inventorySlot,
            ItemKind::Pocket,
            g_game.playerEquipment.pocketA < 0 ? 0 : 1,
            L"Pocket equipped.");
        break;
    case ItemKind::Ammo:
        LogMessage(L"Ammunition stays in the pack and feeds ranged weapons automatically.");
        break;
    case ItemKind::Throwable:
        AssignInventorySlotToHeldSlot(g_game.heldItemSlot, inventorySlot, true);
        LogMessage(L"Throwable readied.");
        break;
    default:
        break;
    }
}

void UnequipPlayerItem(ItemKind kind)
{
    MoveEquipmentSlotToInventory(g_game.playerEquipment, kind, L"Equipment removed.");
}

void LogHeldSlotSelection()
{
    wchar_t message[96]{};
    std::swprintf(
        message,
        std::size(message),
        L"Hand slot %d: %S.",
        std::clamp(g_game.heldItemSlot, 0, PlayerHeldItemSlotCount() - 1) + 1,
        HeldSlotLabel(CurrentHeldItemSlotConst()));
    LogMessage(message);
}

void SelectHeldSlotWithLog(int slotIndex)
{
    SelectHeldItemSlot(slotIndex);
    LogHeldSlotSelection();
}

void CycleHeldSlotWithLog(int delta)
{
    CycleHeldItemSlot(delta);
    LogHeldSlotSelection();
}

void AssignSelectedInventoryToHeldSlot(int heldSlotIndex)
{
    if (!IsValidInventorySlotIndex(g_game.inventorySelection))
    {
        return;
    }
    const int itemIndex = g_game.inventory[static_cast<size_t>(g_game.inventorySelection)];
    if (!IsValidItemIndex(itemIndex))
    {
        LogMessage(L"Empty inventory slot.");
        return;
    }
    const bool grapple = Item(itemIndex).kind == ItemKind::Grapple;
    if (AssignInventorySlotToHeldSlot(heldSlotIndex, g_game.inventorySelection, true))
    {
        LogMessage(grapple ? L"Grapple equipped in its special slot." : L"Hand slot assigned.");
    }
}


#include "gameplay/inventory/pirate_inventory_reference_use_original85bw_cpu.h"

bool UseInventorySlotItem(int inventorySlot)
{ return PiratePlayerItemUseOriginal85bwCpu::InventoryReference(inventorySlot); }

void CloseInventoryContextMenu()
{
    g_game.inventoryContextOpen = false;
    g_game.inventoryContextSlot = -1;
    g_game.inventoryContextHeldSlot = -1;
    g_game.inventoryContextEquipmentSlot = -1;
}

bool ReturnHeldSlotToBackpackOrDrop(int heldSlotIndex)
{
    if (!IsValidHeldItemSlotIndex(heldSlotIndex)) return false;
    HeldItemSlot& held = g_game.heldItemSlots[static_cast<size_t>(heldSlotIndex)];
    const int itemIndex = HeldItemIndex(held);
    if (!IsValidItemIndex(itemIndex)) return false;
    const int record = FindEmptyInventorySlot();
    if (record >= 0)
    {
        if (PirateHeldAssignment::TryReturnToBackpack(held, itemIndex,
            {g_game.inventory[static_cast<size_t>(record)],
                g_game.inventoryCharges[static_cast<size_t>(record)],
                g_game.inventoryAffixes[static_cast<size_t>(record)],
                g_game.inventoryContainer[static_cast<size_t>(record)],
                g_game.inventoryChestId[static_cast<size_t>(record)],
                g_game.inventoryGridX[static_cast<size_t>(record)],
                g_game.inventoryGridY[static_cast<size_t>(record)]},
            record, kInventoryContainerBackpack, TryPlaceInventorySlotFirstFit))
        {
            SyncPlayerEquipmentFromHeldItem();
            g_game.inventorySelection = record;
            LogMessage(L"Item returned to backpack.");
            return true;
        }
    }
    if (PirateInventoryDrop::TryDropHeld(held, itemIndex, DropItemToWorld))
    {
        SyncPlayerEquipmentFromHeldItem();
        LogMessage(L"Backpack full. Item dropped to the ground.");
        return true;
    }
    return false;
}

bool UnequipPlayerEquipmentUiSlot(int equipmentSlot)
{
    const int equippedItem = PlayerEquipmentUiItemIndex(equipmentSlot);
    if (!IsValidItemIndex(equippedItem))
    {
        LogMessage(L"Nothing equipped.");
        return false;
    }

    bool returned = false;
    switch (equipmentSlot)
    {
    case 0:
        returned = UnequipPlayerWearable(ItemKind::Clothing, 0, L"Clothing removed.");
        break;
    case 1:
        returned = UnequipPlayerWearable(ItemKind::Pocket, 0, L"Pocket A removed.");
        break;
    case 2:
        returned = UnequipPlayerWearable(ItemKind::Pocket, 1, L"Pocket B removed.");
        break;
    case 3:
    case 4:
    {
        const ItemKind kind = equipmentSlot == 3 ? ItemKind::Grapple : ItemKind::Trinket;
        const wchar_t* message = equipmentSlot == 3 ? L"Grapple removed." : L"Charm removed.";
        returned = MoveEquipmentSlotToInventory(g_game.playerEquipment, kind, message);
        if (returned)
        {
            if (equipmentSlot == 3) g_game.playerEquipment.grapple = -1;
            else g_game.playerEquipment.trinket = -1;
        }
        break;
    }
    default:
        break;
    }

    if (returned)
    {
        g_game.inventorySelectedEquipmentSlot = -1;
        g_game.inventoryEquipmentLastClickSlot = -1;
        g_game.inventoryEquipmentLastClickMs = 0;
    }
    return returned;
}

void ExecuteInventoryContextAction(bool primary)
{
    if (!g_game.inventoryContextOpen) return;
    const int slot = g_game.inventoryContextSlot;
    const int heldSlot = g_game.inventoryContextHeldSlot;
    const int equipmentSlot = g_game.inventoryContextEquipmentSlot;
    if (equipmentSlot >= 0)
    {
        if (primary) UnequipPlayerEquipmentUiSlot(equipmentSlot);
        CloseInventoryContextMenu();
        return;
    }
    if (slot >= 0 && IsValidItemIndex(g_game.inventory[static_cast<size_t>(slot)]) &&
        Item(g_game.inventory[static_cast<size_t>(slot)]).kind == ItemKind::QuestItem)
    {
        LogMessage(L"Keep this quest item until the contract is complete.");
        CloseInventoryContextMenu();
        return;
    }
    if (!primary)
    {
        if (slot >= 0 && IsValidItemIndex(g_game.inventory[static_cast<size_t>(slot)]))
        {
            if (PirateInventoryDrop::TryDropRecord({
                g_game.inventory[static_cast<size_t>(slot)],
                g_game.inventoryCharges[static_cast<size_t>(slot)],
                g_game.inventoryAffixes[static_cast<size_t>(slot)],
                g_game.inventoryGridX[static_cast<size_t>(slot)],
                g_game.inventoryGridY[static_cast<size_t>(slot)],
                g_game.inventoryGridRotated[static_cast<size_t>(slot)]}, DropItemToWorld))
            {
                LogMessage(L"Item dropped to the ground.");
            }
        }
        else if (heldSlot >= 0)
        {
            HeldItemSlot& held = g_game.heldItemSlots[static_cast<size_t>(heldSlot)];
            const int itemIndex = HeldItemIndex(held);
            if (IsValidItemIndex(itemIndex) &&
                PirateInventoryDrop::TryDropHeld(held, itemIndex, DropItemToWorld))
            {
                SyncPlayerEquipmentFromHeldItem();
                LogMessage(L"Held item dropped to the ground.");
            }
        }
        CloseInventoryContextMenu();
        return;
    }

    if (heldSlot >= 0)
    {
        ReturnHeldSlotToBackpackOrDrop(heldSlot);
        CloseInventoryContextMenu();
        return;
    }
    if (slot < 0 || !IsValidItemIndex(g_game.inventory[static_cast<size_t>(slot)]))
    {
        CloseInventoryContextMenu();
        return;
    }
    g_game.inventorySelection = slot;
    const ItemKind kind = Item(g_game.inventory[static_cast<size_t>(slot)]).kind;
    if (kind == ItemKind::Consumable || kind == ItemKind::Book) UseSelectedItem();
    else EquipItemFromInventory(slot);
    CloseInventoryContextMenu();
}


#include "gameplay/inventory/pirate_current_held_use_original85bw_cpu.h"

bool UseCurrentHeldItem()
{ if (PlayerCannonActive()) return false; return PiratePlayerItemUseOriginal85bwCpu::CurrentHeld(); }


#include "gameplay/combat/pirate_render_combat_input_original_cpu.h"

void ActivateSelectedInventoryItem()
{
    if (g_game.inventorySelection < 0 || g_game.inventorySelection >= static_cast<int>(g_game.inventory.size()))
    {
        return;
    }

    const int itemIndex = g_game.inventory[static_cast<size_t>(g_game.inventorySelection)];
    if (itemIndex < 0)
    {
        LogMessage(L"Empty inventory slot.");
        g_game.inventorySelectionReady = false;
        return;
    }
    if (!g_game.inventorySelectionReady)
    {
        g_game.inventorySelectionReady = true;
        LogMessage(L"Item selected.");
        return;
    }

    const ItemDef& item = Item(itemIndex);
    if (item.kind == ItemKind::QuestItem)
    {
        LogMessage(L"This contract proof stays in your inventory until turn-in.");
        g_game.inventorySelectionReady = false;
        return;
    }
    if (item.kind == ItemKind::Consumable || item.kind == ItemKind::Book)
    {
        UseSelectedItem();
    }
    else
    {
        EquipItemFromInventory(g_game.inventorySelection);
    }
    g_game.inventorySelectionReady = false;
}

void CancelInventoryDrag();
void CloseStorageChest(bool recaptureMouse);
void SetWeatherChartOpen(bool open);
void RotateInventoryDrag();

#include "gameplay/inventory/pirate_inventory_input_original_cpu.h"

void EndInventoryDrag();

bool TryEquipCarriedItemAt(const HudPoint& point)
{
    if (g_game.storageChestOpen || !IsValidInventorySlotIndex(g_game.inventoryDragSlot) ||
        !PirateInventoryInputOriginalCpu::DragSourceStillPresent()) return false;
    const int item = g_game.inventoryDragSourceItem;
    const int slot = PirateUi::GearDestination(Item(item).kind,g_game.playerEquipment.pocketA < 0);
    if (slot < 0 || !HitRect(point,kPlayerEquipmentUiLeft,kPlayerEquipmentUiTop + slot*kPlayerEquipmentUiSlotStep,
        kPlayerEquipmentUiSlotWidth,kPlayerEquipmentUiSlotHeight)) return false;
    CancelInventoryDrag();
    ActivateSelectedInventoryItem();
    if (PlayerEquipmentUiItemIndex(slot) == item) g_game.inventorySelectedEquipmentSlot = slot;
    return true;
}

void CloseInventoryFromUi(HWND hwnd)
{
    PirateInventoryInputOriginalCpu::CloseNormal({hwnd,g_renderer.width,g_renderer.height},
        [&](bool recapture){CaptureMouse(hwnd,recapture&&ShouldCaptureMouseForGameplay());});
}

void HandleInventoryClick(const HudPoint& point)
{
    const PirateInventoryInputOriginalCpu::HostCpu host{g_renderer.hwnd, g_renderer.width, g_renderer.height};
    if(PirateUi::InventoryCloseRect(float(host.height)/std::max(1u,host.width)).Contains(point.x,point.y)){
        CloseInventoryFromUi(host.window);
        return;
    }
    if (g_game.inventoryClickCarry)
    {
        PirateInventoryInputOriginalCpu::UpdateInventoryDrag(host, point);
        if (TryEquipCarriedItemAt(point)) return;
        if (g_game.inventoryDragOverGrid || g_game.inventoryDragHoverX == -2 || g_game.inventoryDragHoverX == -3)
        {
            EndInventoryDrag();
            return;
        }
        CancelInventoryDrag();
    }
    PirateInventoryInputOriginalCpu::HandleInventoryClick(host, point, ShowVoyageGuidance());
}

void UpdateCaptainAttributeSelectionFromPointer(const HudPoint& point)
{
    if (g_game.flow != GameFlow::Playing || !g_game.inventoryOpen ||
        g_game.inventoryTab != kInventoryTabAttributes)
    {
        return;
    }

    for (int attribute = 0; attribute < 5; ++attribute)
    {
        const float top = 0.330f + static_cast<float>(attribute) * 0.048f;
        if (HitRect(point, 0.126f, top, 0.444f, 0.040f))
        {
            // Hover owns the persistent detail focus.  Moving away from the
            // list therefore keeps the last inspected attribute instead of
            // snapping back to the last row that happened to be clicked.
            g_game.captainAttributeSelection = attribute;
            return;
        }
    }
}

void OpenInventoryContextMenu(const HudPoint& point)
{
    PirateInventoryInputOriginalCpu::OpenInventoryContextMenu({g_renderer.hwnd,g_renderer.width,g_renderer.height},point);
}

void UpdateInventoryDrag(const HudPoint& point)
{
    PirateInventoryInputOriginalCpu::UpdateInventoryDrag({g_renderer.hwnd,g_renderer.width,g_renderer.height},point);
}

void RotateInventoryDrag()
{
    if (!g_game.inventoryDragging && !g_game.inventoryClickCarry) return;
    const float oldX = g_game.inventoryDragGrabX, oldY = g_game.inventoryDragGrabY;
    const bool returningUpright = g_game.inventoryDragRotated;
    g_game.inventoryDragGrabX = returningUpright ? 1.f - oldY : oldY;
    g_game.inventoryDragGrabY = returningUpright ? oldX : 1.f - oldX;
    g_game.inventoryDragRotated = !returningUpright;
    if (g_game.inventoryDragging) g_game.inventoryDragMoved = true;
    UpdateInventoryDrag({g_game.inventoryDragPointerX, g_game.inventoryDragPointerY});
    LogMessage(g_game.inventoryDragRotated ? L"Item rotated 90 degrees." : L"Item returned to default rotation.");
}

void ClearInventoryDragState()
{
    g_game.inventoryDragging = false;
    g_game.inventoryClickCarry = false;
    g_game.inventoryDragMoved = false;
    g_game.inventoryDragOverGrid = false;
    g_game.inventoryDragFits = false;
    g_game.inventoryDragSourceItem = -1;
    g_game.inventoryDragSlot = -1;
    g_game.inventoryDragHeldSlot = -1;
    g_game.inventoryDragContainer = kInventoryContainerBackpack;
    g_game.inventoryDragRotated = false;
    g_game.inventoryDragHoverX = -1;
    g_game.inventoryDragHoverY = -1;
    g_game.inventoryDragPointerX = 0.0f;
    g_game.inventoryDragPointerY = 0.0f;
    g_game.inventoryDragGrabX = 0.5f;
    g_game.inventoryDragGrabY = 0.5f;
}

void CancelInventoryDrag();

void CloseStorageChest(bool recaptureMouse)
{
    CancelInventoryDrag();
    g_game.storageChestOpen = false;
    g_game.activeStorageChestId = 0;
    g_game.inventoryOpen = false;
    g_game.inventorySelectionReady = false;
    for (int slot = 0; slot < static_cast<int>(g_game.inventory.size()); ++slot)
    {
        if (IsValidItemIndex(g_game.inventory[static_cast<size_t>(slot)]) &&
            g_game.inventoryContainer[static_cast<size_t>(slot)] >= kInventoryContainerBackpack &&
            g_game.inventoryContainer[static_cast<size_t>(slot)] <= kInventoryContainerPocketB)
        {
            g_game.inventorySelection = slot;
            break;
        }
    }
    if (recaptureMouse && g_renderer.hwnd) CaptureMouse(g_renderer.hwnd, true);
}

void CancelInventoryDrag()
{
    const bool release = g_game.inventoryDragging && GetCapture() == g_renderer.hwnd;
    ClearInventoryDragState();
    if (release) ReleaseCapture();
}

void ToggleActionArenaInventory(HWND hwnd)
{
    if (!g_game.actionTestArena)
    {
        return;
    }

    if (g_game.inventoryOpen)
    {
        CloseInventoryContextMenu();
        if (g_game.storageChestOpen)
        {
            CloseStorageChest(false);
        }
        else
        {
            CancelInventoryDrag();
            ClearPendingCaptainAttributes();
            g_game.inventoryOpen = false;
            g_game.inventorySelectionReady = false;
        }
        ReleaseCapture();
        CaptureMouse(hwnd, ShouldCaptureMouseForGameplay());
        LogMessage(L"Arena backpack closed.");
        return;
    }

    g_game.pauseMenuOpen = false;
    g_game.shopOpen = false;
    g_game.lootContainerOpen = false;
    CloseInventoryContextMenu();
    CancelInventoryDrag();
    ClearPendingCaptainAttributes();
    EndPlayerGuard();
    EndPlayerRangedAim();
    g_game.inventoryOpen = true;
    g_game.inventorySelectionReady = false;
    g_game.inventoryTab = kInventoryTabItems;
    g_game.storageChestOpen = false;
    g_game.activeStorageChestId = 0;
    CaptureMouse(hwnd, false);
    LogMessage(L"Arena backpack opened.");
}

constexpr std::array<WPARAM, 7> kActionArenaHotkeys{
    'I', VK_F8, 'P', 'O', 'K', VK_OEM_4, VK_OEM_6};

int ActionArenaHotkeyIndex(WPARAM key)
{
    for (size_t index = 0; index < kActionArenaHotkeys.size(); ++index)
    {
        if (kActionArenaHotkeys[index] == key)
        {
            return static_cast<int>(index);
        }
    }
    return -1;
}

void SetActionArenaHotkeyPhysicalHeld(WPARAM key, bool held)
{
    const int index = ActionArenaHotkeyIndex(key);
    if (index >= 0)
    {
        g_game.actionArenaHotkeyPhysicalHeld[static_cast<size_t>(index)] = held;
    }
}

bool HandleActionArenaHotkey(
    HWND hwnd,
    WPARAM key,
    bool messageRepeated)
{
    const int hotkeyIndex = ActionArenaHotkeyIndex(key);
    if (!g_game.actionTestArena || hotkeyIndex < 0)
    {
        return false;
    }
    // WM_KEYDOWN and the physical-key fallback can observe the same press on
    // adjacent frames. Share one latch so a fallback-opened backpack is not
    // immediately closed again by the delayed window message.
    if (messageRepeated ||
        g_game.actionArenaHotkeyPhysicalHeld[static_cast<size_t>(hotkeyIndex)])
    {
        return true;
    }

    switch (key)
    {
    case 'I':
        ToggleActionArenaInventory(hwnd);
        break;
    case VK_F8:
        g_game.actionDebugVisible = !g_game.actionDebugVisible;
        LogMessage(g_game.actionDebugVisible
            ? L"Action debug on."
            : L"Action debug off.");
        break;
    case 'P':
        g_game.actionDebugPaused = !g_game.actionDebugPaused;
        LogMessage(g_game.actionDebugPaused
            ? L"Action simulation paused."
            : L"Action simulation resumed.");
        break;
    case 'O':
        if (g_game.actionDebugPaused)
        {
            g_game.actionDebugStepRequested = true;
        }
        else
        {
            LogMessage(L"Pause Action Lab before stepping.");
        }
        break;
    case 'K':
        g_game.actionDebugForcedEnemyVariant =
            g_game.actionDebugForcedEnemyVariant >= 2
            ? -1
            : g_game.actionDebugForcedEnemyVariant + 1;
        switch (g_game.actionDebugForcedEnemyVariant)
        {
        case 0: LogMessage(L"Enemy action locked to A: right-to-left."); break;
        case 1: LogMessage(L"Enemy action locked to B: left-to-right."); break;
        case 2: LogMessage(L"Enemy action locked to C: overhead."); break;
        default: LogMessage(L"Enemy action variant returned to automatic."); break;
        }
        break;
    case VK_OEM_4:
        g_game.debugTimeScale = std::max(
            0.10f, g_game.debugTimeScale - 0.25f);
        LogMessage(L"Action Lab time scale decreased.");
        break;
    case VK_OEM_6:
        g_game.debugTimeScale = std::min(
            2.0f, g_game.debugTimeScale + 0.25f);
        LogMessage(L"Action Lab time scale increased.");
        break;
    default:
        return false;
    }
    return true;
}

void ReconcileActionArenaPhysicalHotkeys(HWND hwnd)
{
    if (!g_game.actionTestArena)
    {
        g_game.actionArenaHotkeyPhysicalHeld.fill(false);
        return;
    }

    const bool windowActive = hwnd && GetForegroundWindow() == hwnd;
    for (size_t index = 0; index < kActionArenaHotkeys.size(); ++index)
    {
        const WPARAM key = kActionArenaHotkeys[index];
        const bool down = IsPhysicalKeyDown(static_cast<int>(key));
        bool& held = g_game.actionArenaHotkeyPhysicalHeld[index];
        if (windowActive && down && !held)
        {
            HandleActionArenaHotkey(hwnd, key, false);
            SetWindowTitle();
        }
        held = down;
    }
}

void EndInventoryDrag()
{
    if ((!g_game.inventoryDragging && !g_game.inventoryClickCarry) ||
        !PirateInventoryInputOriginalCpu::DragSourceStillPresent())
    {
        ClearInventoryDragState();
        return;
    }
    if (TryEquipCarriedItemAt({g_game.inventoryDragPointerX,g_game.inventoryDragPointerY})) return;
    const bool grid = g_game.inventoryDragOverGrid;
    const int slot = g_game.inventoryDragSlot;
    const int heldSlot = g_game.inventoryDragHeldSlot;
    bool committed = false;
    if ((slot >= 0 || heldSlot >= 0) && !grid && g_game.inventoryDragHoverX == -3 && g_game.inventoryDragHoverY == -3)
    {
        if (slot >= 0 && IsValidItemIndex(g_game.inventory[static_cast<size_t>(slot)]))
        {
            if (PirateInventoryDrop::TryDropDraggedRecord({
                g_game.inventory[static_cast<size_t>(slot)],
                g_game.inventoryCharges[static_cast<size_t>(slot)],
                g_game.inventoryAffixes[static_cast<size_t>(slot)],
                g_game.inventoryChestId[static_cast<size_t>(slot)],
                g_game.inventoryGridX[static_cast<size_t>(slot)],
                g_game.inventoryGridY[static_cast<size_t>(slot)],
                g_game.inventoryGridRotated[static_cast<size_t>(slot)]}, DropItemToWorld))
            {
                for (HeldItemSlot& quickSlot : g_game.heldItemSlots)
                    if (quickSlot.kind == HeldItemSlotKind::InventoryItem && quickSlot.index == slot) quickSlot = {};
                SanitizeHeldItemSlots();
                SyncPlayerEquipmentFromHeldItem();
                LogMessage(L"Item dropped to the ground.");
                committed = true;
            }
        }
        else if (heldSlot >= 0 && IsValidHeldItemSlotIndex(heldSlot))
        {
            HeldItemSlot& source = g_game.heldItemSlots[static_cast<size_t>(heldSlot)];
            const int itemIndex = HeldItemIndex(source);
            if (IsValidItemIndex(itemIndex) &&
                PirateInventoryDrop::TryDropHeld(source, itemIndex, DropItemToWorld))
            {
                SyncPlayerEquipmentFromHeldItem();
                LogMessage(L"Quick item dropped to the ground.");
                committed = true;
            }
        }
    }
    else if (heldSlot >= 0 && !grid && g_game.inventoryDragHoverX == -2 &&
        IsValidHeldItemSlotIndex(g_game.inventoryDragHoverY))
    {
        const int targetHeldSlot = g_game.inventoryDragHoverY;
        if (targetHeldSlot == heldSlot)
        {
            committed = true;
        }
        else
        {
            std::swap(
                g_game.heldItemSlots[static_cast<size_t>(heldSlot)],
                g_game.heldItemSlots[static_cast<size_t>(targetHeldSlot)]);
            g_game.heldItemSlot = targetHeldSlot;
            SyncPlayerEquipmentFromHeldItem();
            LogMessage(L"Quick slots swapped.");
            committed = true;
        }
    }
    else if (heldSlot >= 0 && grid && g_game.inventoryDragFits)
    {
        const int emptySlot = FindEmptyInventorySlot();
        if (emptySlot >= 0)
        {
            HeldItemSlot& source = g_game.heldItemSlots[static_cast<size_t>(heldSlot)];
            const size_t dest = static_cast<size_t>(emptySlot);
            g_game.inventory[dest] = source.index;
            g_game.inventoryCharges[dest] = std::max(0, source.charges);
            g_game.inventoryAffixes[dest] = source.affixes;
            g_game.inventoryGridRotated[dest] = g_game.inventoryDragRotated;
            g_game.inventoryGridX[dest] = g_game.inventoryDragHoverX;
            g_game.inventoryGridY[dest] = g_game.inventoryDragHoverY;
            g_game.inventoryContainer[dest] = g_game.inventoryDragContainer;
            g_game.inventoryChestId[dest] = g_game.inventoryDragContainer == kInventoryContainerShipChest
                ? g_game.activeStorageChestId : 0;
            source = {};
            SyncPlayerEquipmentFromHeldItem();
            g_game.inventorySelection = emptySlot;
            LogMessage(L"Quick item returned to backpack.");
            committed = true;
        }
    }
    else if (slot >= 0 && !grid && g_game.inventoryDragHoverX == -2 &&
        IsValidHeldItemSlotIndex(g_game.inventoryDragHoverY))
    {
        const int draggedItem = g_game.inventory[static_cast<size_t>(slot)];
        if (IsValidItemIndex(draggedItem) && Item(draggedItem).kind == ItemKind::Grapple)
        {
            if (MoveInventorySlotToEquipment(slot, g_game.playerEquipment, L"Grapple equipped."))
            {
                SanitizeHeldItemSlots();
                SyncPlayerEquipmentFromHeldItem();
                committed = true;
            }
        }
        else if (AssignInventorySlotToHeldSlot(g_game.inventoryDragHoverY, slot, true))
        {
            LogMessage(L"Item moved to quick slot.");
            committed = true;
        }
        else
        {
            LogMessage(L"Quick slot swap needs more backpack space.");
        }
    }
    else if (slot >= 0 && grid && g_game.inventoryDragFits)
    {
        g_game.inventoryGridRotated[static_cast<size_t>(slot)] = g_game.inventoryDragRotated;
        g_game.inventoryContainer[static_cast<size_t>(slot)] = g_game.inventoryDragContainer;
        g_game.inventoryChestId[static_cast<size_t>(slot)] = g_game.inventoryDragContainer == kInventoryContainerShipChest
            ? g_game.activeStorageChestId
            : 0;
        g_game.inventoryGridX[static_cast<size_t>(slot)] = g_game.inventoryDragHoverX;
        g_game.inventoryGridY[static_cast<size_t>(slot)] = g_game.inventoryDragHoverY;
        if (g_game.inventoryDragContainer == kInventoryContainerShipChest)
        {
            for (HeldItemSlot& quickSlot : g_game.heldItemSlots)
            {
                if (quickSlot.kind == HeldItemSlotKind::InventoryItem && quickSlot.index == slot) quickSlot = {};
            }
            SanitizeHeldItemSlots();
        }
        LogMessage(L"Backpack item moved.");
        committed = true;
    }
    if (committed || (!grid && g_game.inventoryDragHoverX == -1))
    {
        ClearInventoryDragState();
        return;
    }
    if (grid) LogMessage(L"That item does not fit there.");
    // Keep the source in its original slot. A fresh click on an empty cell can retry.
    g_game.inventoryDragging = false;
    g_game.inventoryClickCarry = true;
    UpdateInventoryDrag({g_game.inventoryDragPointerX, g_game.inventoryDragPointerY});
}

#include "gameplay/ui/pirate_shop_input_original_cpu.h"

PirateShopInputOriginalCpu::HostCpu OriginalShopDx11InputHostCpu()
{ return {g_renderer.hwnd,g_renderer.width,g_renderer.height}; }

void HandleShopClick(const HudPoint& point)
{ PirateShopInputOriginalCpu::HandleClick(OriginalShopDx11InputHostCpu(),point); }
void UpdateShopPointer(const HudPoint& point)
{ PirateShopInputOriginalCpu::UpdatePointer(OriginalShopDx11InputHostCpu(),point); }
void RotateShopDrag()
{ PirateShopInputOriginalCpu::RotateDrag(OriginalShopDx11InputHostCpu()); }
void ClearShopDragState()
{ PirateShopInputOriginalCpu::ClearDrag(); }
void EndShopDrag()
{ PirateShopInputOriginalCpu::EndDrag(); }


bool MapGridFromHudPoint(const HudPoint& point, int& gridX, int& gridZ)
{
    return PirateInventoryChartInputOriginalCpu::MapGridFromHudPoint(NormalChartInputHostCpu(),point,gridX,gridZ);
}

int MapIslandFromHudPoint(const HudPoint& point)
{
    return PirateInventoryChartInputOriginalCpu::MapIslandFromHudPoint(NormalChartInputHostCpu(),point);
}

void FrameWeatherChartWorld()
{
    PirateInventoryChartInputOriginalCpu::FrameWeatherChartWorld();
}

void SetWeatherChartOpen(bool open)
{
    PirateInventoryChartInputOriginalCpu::SetWeatherChartOpen(open);
}

void HandleWorldMapClick(const HudPoint& point)
{
    PirateInventoryChartInputOriginalCpu::HandleWorldMapClick(NormalChartInputHostCpu(),point);
}

int FindNearestUsableStation(float maxDistance)
{
    if (!IsShipDeckInteraction())
    {
        return -1;
    }
    int nearestStation = -1;
    float nearest = maxDistance;
    for (size_t i = 0; i < g_game.shipStations.size(); ++i)
    {
        const ShipStation& station = g_game.shipStations[i];
        if (!IsShipStationAvailableForCurrentHull(station) ||
            station.area != g_game.shipArea)
        {
            continue;
        }
        const XMFLOAT3 actor = IsWorldDeckWalk() ? CaptainWorldPosition() : g_game.captainPosition;
        const float distance = Length3DLocal(Sub3D(actor, ShipStationScenePosition(station)));
        if (distance < nearest)
        {
            nearest = distance;
            nearestStation = static_cast<int>(i);
        }
    }
    return nearestStation;
}

bool TryUseShipDeckStation()
{
    if (!IsShipDeckInteraction())
    {
        return false;
    }
    g_game.pendingRecruitIndex = -1;
    if (TryStartPlayerHullRepair())
    {
        return true;
    }

    const int nearestStation = FindNearestUsableStation(1.35f);
    if (nearestStation >= 0)
    {
        UseShipStation(static_cast<size_t>(nearestStation), -1);
        LogMessage(L"Station used.");
        return true;
    }
    return false;
}


void ToggleDebugPanel(HWND hwnd)
{
    if (g_game.flow != GameFlow::Playing)
    {
        return;
    }

    g_game.debugPanelOpen = !g_game.debugPanelOpen;
    if (g_game.debugPanelOpen)
    {
        if (g_game.actionTestArena)
        {
            g_game.debugPanelPage = 6;
        }
        CaptureMouse(hwnd, false);
    }
    LogMessage(g_game.debugPanelOpen ? L"Debug panel open." : L"Debug panel closed.");
}

void ToggleDebugFpsOverlay()
{
    g_game.debugFpsVisible = !g_game.debugFpsVisible;
    LogMessage(g_game.debugFpsVisible ? L"FPS debug on." : L"FPS debug off.");
}

void ToggleDebugShipSpeed10x()
{
    g_game.debugShipSpeed10x = !g_game.debugShipSpeed10x;
    LogMessage(g_game.debugShipSpeed10x ? L"Debug ship speed: 10x." : L"Debug ship speed: normal.");
}

void ToggleDebugWorldTime10x()
{
    g_game.debugWorldTime10x = !g_game.debugWorldTime10x;
    LogMessage(g_game.debugWorldTime10x
        ? L"Debug world time and weather: 10x."
        : L"Debug world time and weather: normal.");
}

void ToggleDebugCaptainInvincible()
{
    g_game.debugCaptainInvincible = !g_game.debugCaptainInvincible;
    LogMessage(g_game.debugCaptainInvincible
        ? L"Debug captain invincibility enabled."
        : L"Debug captain invincibility disabled.");
}

#if defined(_DEBUG)
int GoldenSliceCheckpointIndex(GoldenSliceCheckpoint checkpoint)
{
    return std::clamp(
        static_cast<int>(checkpoint),
        0,
        static_cast<int>(GoldenSliceCheckpoint::Count) - 1);
}

void ResetGoldenSliceDebugWorld(GoldenSliceCheckpoint checkpoint)
{
    const CharacterAppearance appearance = g_game.appearance;
    const int origin = g_game.selectedOrigin;
    const int aspiration = g_game.selectedAspiration;
    const int seaValue = g_game.selectedSeaValue;
    const int adventurePriority = g_game.selectedAdventurePriority;
    const int keepsake = g_game.selectedKeepsake;
    const int previousPrepareCount = g_game.goldenSliceDebug.prepareCount;

    GenerateWorld();
    g_game.appearance = appearance;
    g_game.selectedOrigin = origin;
    g_game.selectedAspiration = aspiration;
    g_game.selectedSeaValue = seaValue;
    g_game.selectedAdventurePriority = adventurePriority;
    g_game.selectedKeepsake = keepsake;
    g_game.flow = GameFlow::Playing;
    ApplyOrigin(origin);
    g_game.debugPanelOpen = true;
    g_game.goldenSliceDebug.preparedCheckpoint = checkpoint;
    g_game.goldenSliceDebug.prepareCount = previousPrepareCount + 1;
    g_game.goldenSliceDebug.reached[static_cast<size_t>(GoldenSliceCheckpointIndex(checkpoint))] = true;
}

int GoldenSliceIslandIndex(int gridX, int gridZ)
{
    return IslandIndexAtGrid(gridX, gridZ);
}

void PlaceGoldenSliceShipNearIsland(const Island& island, float coastOffset)
{
    g_game.shipPosition = {
        island.position.x,
        0.0f,
        island.position.z - island.radius - coastOffset};
    g_game.shipYaw = 0.0f;
    StopShipMotion();
    g_game.scene = SceneKind::WorldMap;
    g_game.mode = PlayerMode::DeckWalk;
    g_game.shipArea = ShipArea::Deck;
    g_game.captainLocal = ShipHelmLocalPosition();
    g_game.captainPosition = ShipVisualLocalToWorld(
        g_game.captainLocal,
        g_game.shipPosition,
        g_game.shipYaw);
    g_game.captainY = g_game.captainPosition.y;
    g_game.landedIslandIndex = -1;
    g_game.activeWorldIslandIndex = -1;
    g_game.playerThirdPersonCameraValid = false;
    g_game.camera.position = {
        g_game.shipPosition.x,
        10.0f,
        g_game.shipPosition.z - 20.0f};
    g_game.camera.yaw = 0.0f;
    g_game.camera.pitch = -0.20f;
    SyncShipGridFromWorldPosition();

    MarkCurrentGridVisited();
}

void PlaceGoldenSliceCaptainOnIsland(int islandIndex, const XMFLOAT3& localPosition)
{
    if (islandIndex < 0 || islandIndex >= static_cast<int>(g_game.islands.size()))
    {
        return;
    }

    Island& island = g_game.islands[static_cast<size_t>(islandIndex)];
    PlaceGoldenSliceShipNearIsland(island, 13.0f);
    island.visited = true;
    island.charted = true;
    g_game.scene = SceneKind::WorldMap;
    g_game.mode = PlayerMode::IslandWalk;
    g_game.shipArea = ShipArea::Deck;
    g_game.landedIslandIndex = islandIndex;
    g_game.activeWorldIslandIndex = islandIndex;
    g_game.firstPerson = true;
    g_townGameplayTestAutoWalk = false;
    PrepareWorldIslandInteractions(islandIndex);
    XMFLOAT3 groundedLocal = localPosition;
    groundedLocal.y = GroundY();
    g_game.captainPosition = IslandLocalToWorld(island, groundedLocal);
    g_game.captainY = g_game.captainPosition.y;
    g_game.captainYaw = 0.0f;
    g_game.jumpVelocity = 0.0f;
    g_game.playerThirdPersonCameraValid = false;
    g_game.camera.position = {
        g_game.captainPosition.x,
        g_game.captainPosition.y + 2.0f,
        g_game.captainPosition.z - 4.0f};
    g_game.camera.yaw = 0.0f;
    g_game.camera.pitch = -0.04f;
}

void PrepareGoldenSliceCheckpoint(GoldenSliceCheckpoint checkpoint)
{
    ResetGoldenSliceDebugWorld(checkpoint);

    if (checkpoint == GoldenSliceCheckpoint::HomePort)
    {
        const int islandIndex = GoldenSliceIslandIndex(kGoldenSliceHomePortGridX, kGoldenSliceHomePortGridZ);
        if (islandIndex >= 0)
        {
            PlaceGoldenSliceCaptainOnIsland(
                islandIndex,
                MakeTownLayout(g_game.islands[static_cast<size_t>(islandIndex)]).plazaCenter);
            const XMFLOAT3 guide = HomePortGuideWorldPosition();
            g_game.captainPosition = {guide.x + 2.0f, guide.y, guide.z - 0.6f};
            g_game.captainY = g_game.captainPosition.y;
        }
        LogMessage(L"Golden slice checkpoint: Goldenwake Harbor opening.");
    }
    else if (checkpoint == GoldenSliceCheckpoint::BanditIslandApproach)
    {
        const int islandIndex = GoldenSliceIslandIndex(kFirstContractIslandGridX, kFirstContractIslandGridZ);
        if (islandIndex >= 0)
        {
            g_game.firstContract.phase = FirstContractPhase::Accepted;
            PlaceGoldenSliceShipNearIsland(g_game.islands[static_cast<size_t>(islandIndex)], 14.0f);
            g_game.mapSelectedX = kFirstContractIslandGridX;
            g_game.mapSelectedZ = kFirstContractIslandGridZ;
            g_game.mapHasSelection = true;
        }
        LogMessage(L"Golden slice checkpoint: Gullhook Isle approach.");
    }
    else if (checkpoint == GoldenSliceCheckpoint::BanditCamp)
    {
        const int islandIndex = GoldenSliceIslandIndex(kFirstContractIslandGridX, kFirstContractIslandGridZ);
        if (islandIndex >= 0)
        {
            g_game.firstContract.phase = FirstContractPhase::Accepted;
            const Island& island = g_game.islands[static_cast<size_t>(islandIndex)];
            PlaceGoldenSliceCaptainOnIsland(islandIndex, {0.0f, GroundY(), -island.radius * 0.18f});
            for (const FootUnit& unit : g_game.footUnits)
            {
                if (unit.alive &&
                    unit.team == UnitTeam::Enemy &&
                    (unit.kind == FootUnitKind::Pirate || unit.kind == FootUnitKind::PirateGunner))
                {
                    g_game.captainPosition = {
                        unit.position.x + 9.0f,
                        IslandWorldHeightAt(island, unit.position.x + 9.0f, unit.position.z - 3.0f),
                        unit.position.z - 3.0f};
                    g_game.captainY = g_game.captainPosition.y;
                    break;
                }
            }
        }
        g_game.firstContract.phase = FirstContractPhase::AtBanditIsland;
        LogMessage(L"Golden slice checkpoint: Gullhook bandit encounter.");
    }
    else if (checkpoint == GoldenSliceCheckpoint::ReturnHome)
    {
        const int islandIndex = GoldenSliceIslandIndex(kGoldenSliceHomePortGridX, kGoldenSliceHomePortGridZ);
        g_game.firstContract.objectiveFlags = FirstContractBanditsDefeated | FirstContractTrophySecured;
        g_game.firstContract.phase = FirstContractPhase::ReturnToGuide;
        if (!PlayerInventoryHasItem(kGangTokenItemIndex))
        {
            AddInventoryItem(kGangTokenItemIndex);
        }
        if (islandIndex >= 0)
        {
            PlaceGoldenSliceCaptainOnIsland(
                islandIndex,
                MakeTownLayout(g_game.islands[static_cast<size_t>(islandIndex)]).plazaCenter);
            g_game.captainPosition = {
                HomePortGuideWorldPosition().x + 2.0f,
                HomePortGuideWorldPosition().y,
                HomePortGuideWorldPosition().z - 0.6f};
            g_game.captainY = g_game.captainPosition.y;
        }
        LogMessage(L"Golden slice checkpoint: return to Goldenwake for turn-in.");
    }

    g_game.goldenSliceDebug.checkpointElapsedSeconds = 0.0f;
    if (g_renderer.hwnd)
    {
        CaptureMouse(g_renderer.hwnd, false);
    }
}

void UpdateGoldenSliceDebugTracking(float dt)
{
    if (g_game.flow != GameFlow::Playing)
    {
        return;
    }

    GoldenSliceDebugState& debug = g_game.goldenSliceDebug;
    debug.runElapsedSeconds += std::max(0.0f, dt);
    debug.checkpointElapsedSeconds += std::max(0.0f, dt);

    const int homePortIndex = GoldenSliceIslandIndex(kGoldenSliceHomePortGridX, kGoldenSliceHomePortGridZ);
    if (homePortIndex >= 0 &&
        Length2D(g_game.shipPosition, g_game.islands[static_cast<size_t>(homePortIndex)].position) <
            g_game.islands[static_cast<size_t>(homePortIndex)].radius + 30.0f)
    {
        debug.reached[static_cast<size_t>(GoldenSliceCheckpoint::HomePort)] = true;
    }

    const int contractIslandIndex = GoldenSliceIslandIndex(kFirstContractIslandGridX, kFirstContractIslandGridZ);
    if (contractIslandIndex >= 0)
    {
        const Island& island = g_game.islands[static_cast<size_t>(contractIslandIndex)];
        if (Length2D(g_game.shipPosition, island.position) < island.radius + 34.0f)
        {
            debug.reached[static_cast<size_t>(GoldenSliceCheckpoint::BanditIslandApproach)] = true;
        }
        if (g_game.mode == PlayerMode::IslandWalk &&
            g_game.activeWorldIslandIndex == contractIslandIndex)
        {
            for (const FootUnit& unit : g_game.footUnits)
            {
                if (unit.alive &&
                    unit.team == UnitTeam::Enemy &&
                    (unit.kind == FootUnitKind::Pirate || unit.kind == FootUnitKind::PirateGunner) &&
                    Length2D(g_game.captainPosition, unit.position) < 18.0f)
                {
                    debug.reached[static_cast<size_t>(GoldenSliceCheckpoint::BanditCamp)] = true;
                    break;
                }
            }
        }
    }

}
#endif

void SetDebugWaterRenderLook(int look)
{
    g_game.debugWaterRenderLook = std::clamp(look, 0, kWaterRenderLookCount - 1);
    WaterStyleEvents::Synchronize();
    static constexpr const wchar_t* kWaterLookNames[] = {
        L"PHYSICAL / Natural physical",
        L"CINEMATIC / Maritime cinema",
        L"PAINTERLY / Painted adventure",
        L"GRAPHIC / Low-poly graphic",
        L"CEL / Animated ocean",
        L"WOODCUT / Ukiyo-e ocean",
        L"GHOST / Bioluminescent sea",
        L"INK WASH / Ink on paper"};
    static_assert(std::size(kWaterLookNames) == kWaterRenderLookCount);
    wchar_t message[128]{};
    std::swprintf(
        message,
        std::size(message),
        L"Ocean look: %ls.",
        kWaterLookNames[g_game.debugWaterRenderLook]);
    LogMessage(message);
}

float ClampDebugSunGlintValue(float value)
{
    return std::clamp(value, 0.0f, 3.0f);
}

float DebugSunGlintStep()
{
    return (GetKeyState(VK_SHIFT) & 0x8000) ? 0.50f : 0.10f;
}

float ClampDebugShorelineValue(float value)
{
    return std::clamp(value, 0.0f, 3.0f);
}

float DebugShorelineStep()
{
    return (GetKeyState(VK_SHIFT) & 0x8000) ? 0.50f : 0.10f;
}

float ClampDebugWindVisualDensity(float value)
{
    return std::clamp(value, kWindVisualDensityMin, kWindVisualDensityMax);
}

float ClampDebugWindVisualSpeed(float value)
{
    return std::clamp(value, kWindVisualSpeedMin, kWindVisualSpeedMax);
}

float DebugWindVisualStep()
{
    return (GetKeyState(VK_SHIFT) & 0x8000) ? 0.30f : 0.05f;
}

void AdjustDebugWindVisualDensity(float amount)
{
    g_game.debugWindVisualDensity = ClampDebugWindVisualDensity(g_game.debugWindVisualDensity + amount);
    LogMessage(L"Wind line density adjusted.");
}

void AdjustDebugWindVisualSpeed(float amount)
{
    g_game.debugWindVisualSpeed = ClampDebugWindVisualSpeed(g_game.debugWindVisualSpeed + amount);
    LogMessage(L"Wind line speed adjusted.");
}

bool CanEnableFeatherWeatherTest()
{
    return g_game.flow == GameFlow::Playing && g_game.scene == SceneKind::WorldMap && !g_townVisualLab.enabled;
}

void SetVoyagePhotoWeather(FeatherWeather::Mode mode)
{
    using Mode = FeatherWeather::Mode;
    if (mode == FeatherWeather::mode) return;
    const bool enabled = mode != Mode::Off;
    const bool wasActive = FeatherWeather::Active();
    if (enabled && !CanEnableFeatherWeatherTest()) return;
    if (enabled && !(mode == Mode::SunbreakVolume ? SunbreakVolumeDx11::Prepare() : FeatherWeatherSky::Prepare(mode)))
    {
        FeatherWeather::resourceError = true;
        return;
    }
    static decltype(g_game.debugWeatherPresetWeights) weights{}, transitionSource{};
    static float transitionAlpha = 1.0f;
    FeatherWeather::resourceError = false;
    if (FeatherWeather::ownsTrialCamera)
    {
        if (!PirateControlledCreature::OwnsPlayer())
        {
            PirateGraphics::flyCamera.enabled = false;
            PirateGraphics::flyCamera.look = false;
        }
        FeatherWeather::ownsTrialCamera = false;
    }
    FeatherWeather::mode = mode;
    ++FeatherWeather::selectionRevision;
    if (enabled && !wasActive)
    {
        FeatherWeather::savedPreset = g_game.debugWeatherPreset;
        FeatherWeather::savedManual = g_game.debugWeatherManual;
        weights = g_game.debugWeatherPresetWeights;
        transitionSource = g_game.debugWeatherPresetTransitionSource;
        transitionAlpha = g_game.debugWeatherPresetTransitionAlpha;
    }
    if (enabled)
    {
        g_game.debugWeatherManual = false;
        g_game.debugWeatherPreset = mode == Mode::SunbreakVolume ? 8 : (mode == Mode::Sunbreak ? 1 : 2);
        PirateGraphicsPresets::RefreshWeather();
    }
    else
    {
        g_game.debugWeatherPreset = FeatherWeather::savedPreset;
        g_game.debugWeatherManual = FeatherWeather::savedManual;
        g_game.debugWeatherPresetWeights = weights;
        g_game.debugWeatherPresetTransitionSource = transitionSource;
        g_game.debugWeatherPresetTransitionAlpha = transitionAlpha;
        PirateGraphicsPresets::RebuildWeatherSelection();
    }
    g_game.lightningEvents = {};
    g_game.lightningEventCharge = 0.0f;
    g_game.lightningFlashIntensity = 0.0f;
    g_game.rainImpactAnchors = {};
    g_game.rainImpactLastTime = -1.0f;
    PirateRainVisual::ResetTransient();
    PirateGraphicsPresets::ClearRenderHistory();
}

// Existing weather, scene and preset controls dismiss either photo test.
void SetFeatherWeatherTest(bool enabled)
{
    SetVoyagePhotoWeather(enabled ? FeatherWeather::Mode::Feather : FeatherWeather::Mode::Off);
}

void SetDebugWeatherPreset(int preset)
{
    if (FeatherWeather::Active()) SetFeatherWeatherTest(false);
    const int nextPreset = std::clamp(preset, 0, kDebugWeatherPresetCount - 1);
    const bool nextRainTest = nextPreset >= 10 && nextPreset <= 12;
    const bool previousRainTest = !g_game.debugWeatherManual &&
        g_game.debugWeatherPreset >= 10 && g_game.debugWeatherPreset <= 12;
    if (!g_game.weatherPresetUsesVoyageClock && !g_game.debugWeatherManual && nextPreset == g_game.debugWeatherPreset && !nextRainTest)
    {
        return;
    }
    g_game.debugWeatherPresetTransitionSource = g_game.debugWeatherPresetWeights;
    g_game.debugWeatherPresetTransitionAlpha = 0.0f;
    g_game.weatherPresetUsesVoyageClock = false;
    g_game.debugWeatherPreset = nextPreset;
    g_game.debugWeatherManual = false;
    g_game.weatherFieldUpdateAccumulator = kWeatherFieldUpdateInterval;
    g_game.weatherFieldForceImmediate = false;
    ++g_game.weatherRevision;
    if (nextRainTest || previousRainTest)
    {
        // Inspection profiles enter/leave immediately. Their uniform rain/fog
        // overrides must not blend with an unrelated spatial AUTO field.
        g_game.debugWeatherPresetWeights.fill(0.0f);
        g_game.debugWeatherPresetWeights[static_cast<size_t>(nextPreset)] = 1.0f;
        g_game.debugWeatherPresetTransitionSource = g_game.debugWeatherPresetWeights;
        g_game.debugWeatherPresetTransitionAlpha = 1.0f;
        g_game.weatherFieldForceImmediate = true;
        g_game.weatherFieldUpdateAccumulator = 0.0f;
        g_game.localEnvironment.initialized = false;
        g_game.lightningEvents = {};
        g_game.lightningEventCharge = 0.0f;
        g_game.lightningFlashIntensity = 0.0f;
        PirateRainVisual::ResetTransient();
        RebuildWeatherField();
        UpdateLocalEnvironmentState(0.0f);
        g_game.stormOcean = ResolveStormOceanParams(g_game.timeSeconds);
        CloudVolume::valid = false;
        g_renderer.cloudHistoryValid = false;
        g_renderer.cloudTemporalFrameIndex = 0;
    }
    wchar_t message[96]{};
    std::swprintf(message, std::size(message), L"Weather debug: %S.", DebugWeatherPresetName(g_game.debugWeatherPreset));
    LogMessage(message);
}

void ShiftDebugWeatherTime(float deltaSeconds)
{
    if (FeatherWeather::Active()) SetFeatherWeatherTest(false);
    g_game.debugWeatherTimeOffset += deltaSeconds;
    LogMessage(deltaSeconds < 0.0f ? L"Weather time shifted back." : L"Weather time shifted forward.");
}

void ResetDebugSunGlint()
{
    g_game.debugSunGlintEnabled = true;
    g_game.debugSunGlintIntensity = 1.0f;
    g_game.debugSunGlintPath = 1.0f;
    g_game.debugSunGlintSparkle = 1.0f;
    g_game.debugSunCrestGlint = GameState::kDefaultSunCrestGlint;
    LogMessage(L"Sun glint debug reset.");
}

float ClampDebugNightDarkness(float value)
{
    return std::clamp(value, 0.0f, 2.0f);
}

void AdjustDebugNightDarkness(float amount)
{
    g_game.debugNightDarkness = ClampDebugNightDarkness(g_game.debugNightDarkness + amount);
    LogMessage(L"Night darkness debug adjusted.");
}

void ToggleDebugPbrMaterials()
{
    g_game.debugPbrMaterialsEnabled = !g_game.debugPbrMaterialsEnabled;
    LogMessage(g_game.debugPbrMaterialsEnabled ? L"PBR material debug on." : L"PBR material debug off.");
}

void ToggleDebugMaterialWear()
{
    g_game.debugMaterialWearEnabled = !g_game.debugMaterialWearEnabled;
    LogMessage(g_game.debugMaterialWearEnabled ? L"Material wear debug on." : L"Material wear debug off.");
}

void SetDebugFogProfile(int profile)
{
    g_game.debugFogProfile = std::clamp(profile, 0, 2);
    if (DebugHeavyFogProfile())
    {
        LogMessage(L"Fog profile: heavy cloud banks.");
    }
    else if (DebugThinFogProfile())
    {
        LogMessage(L"Fog profile: thin maritime haze.");
    }
    else
    {
        LogMessage(L"Fog profile: lite.");
    }
}

void ToggleDebugFogProfile()
{
    SetDebugFogProfile((std::clamp(g_game.debugFogProfile, 0, 2) + 1) % 3);
}

void ToggleDebugVolumetricLight()
{
    g_game.debugVolumetricLightEnabled = !g_game.debugVolumetricLightEnabled;
    LogMessage(g_game.debugVolumetricLightEnabled ? L"Volumetric light debug on." : L"Volumetric light debug off.");
}

void ToggleDebugVolumetricClouds()
{
    g_game.debugVolumetricCloudsEnabled = !g_game.debugVolumetricCloudsEnabled;
    LogMessage(g_game.debugVolumetricCloudsEnabled ? L"Volumetric clouds debug on." : L"Volumetric clouds debug off.");
}

void ToggleDebugCloudTemporal()
{
    g_game.debugCloudTemporalEnabled = !g_game.debugCloudTemporalEnabled;
    g_renderer.cloudHistoryValid = false;
    g_renderer.cloudTemporalFrameIndex = 0;
    LogMessage(g_game.debugCloudTemporalEnabled
        ? L"Atmosphere temporal reprojection on."
        : L"Atmosphere temporal reprojection off.");
}

void SetDebugSunsetFxQuality(int quality)
{
    g_game.debugSunsetFxQuality = std::clamp(quality, 0, 2);
    wchar_t message[96]{};
    std::swprintf(message, std::size(message), L"Sunset FX quality: %S.", DebugSunsetFxQualityName(g_game.debugSunsetFxQuality));
    LogMessage(message);
}

void CycleDebugSunsetFxQuality()
{
    SetDebugSunsetFxQuality((DebugSunsetFxQuality() + 1) % 3);
}

void AddDebugItem()
{
    const int itemIndex = std::clamp(g_game.debugItemIndex, 0, static_cast<int>(kItems.size()) - 1);
    const int charges = Item(itemIndex).kind == ItemKind::Book
        ? 1
        : (Item(itemIndex).kind == ItemKind::Ammo ? kAmmoStackLimit :
            (Item(itemIndex).kind == ItemKind::Throwable ? kThrowableStackLimit : 0));
    if (AddInventoryItem(itemIndex, charges))
    {
        wchar_t message[96]{};
        std::swprintf(message, std::size(message), L"Debug item added: %S.", Item(itemIndex).name);
        LogMessage(message);
    }
    else
    {
        LogMessage(L"Inventory is full.");
    }
}

float* DebugWeatherSliderValue(int slider)
{
    switch (slider)
    {
    case 0: return &g_game.debugWeatherTimeOfDay;
    case 1: return &g_game.debugWeatherCloudCover;
    case 2: return &g_game.debugWeatherRain;
    case 3: return &g_game.debugWeatherFog;
    case 4: return &g_game.debugWeatherWind;
    case 5: return &g_game.debugWeatherStorm;
    default: return nullptr;
    }
}

void ApplyDebugWeatherSliders()
{
    if (FeatherWeather::Active()) SetFeatherWeatherTest(false);
    g_game.debugWeatherManual = true;
    g_game.debugWeatherPreset = 0;
    g_game.debugWeatherPresetWeights.fill(0.0f);
    g_game.debugWeatherPresetWeights[0] = 1.0f;
    g_game.debugWeatherPresetTransitionSource = g_game.debugWeatherPresetWeights;
    g_game.debugWeatherPresetTransitionAlpha = 1.0f;
    g_game.weatherFieldUpdateAccumulator = 0.0f;
    g_game.weatherFieldForceImmediate = true;
    g_game.localEnvironment.initialized = false;
    ++g_game.weatherRevision;
    // Explicit inspection edits must also work while simulation is frozen.
    // Rebuild the shared field without moving weather cells or advancing time.
    RebuildWeatherField();
    UpdateLocalEnvironmentState(0.0f);
    g_game.stormOcean = ResolveStormOceanParams(g_game.timeSeconds);
}

void SetDebugWeatherSliderFromPoint(int slider, const HudPoint& point)
{
    const bool workbenchLayout = g_game.debugPanelOpen && g_game.debugPanelPage == 2;
    const float sliderWidth = workbenchLayout ? 0.176f : 0.130f;
    const float left = workbenchLayout
        ? ((slider % 2) == 0 ? 0.050f : 0.252f)
        : ((slider % 2) == 0 ? 0.646f : 0.804f);
    float* value = DebugWeatherSliderValue(slider);
    if (!value)
    {
        return;
    }
    *value = Clamp01((point.x - left) / sliderWidth);
    ApplyDebugWeatherSliders();
}

void ResetDebugWeatherSliders()
{
    g_game.debugWeatherTimeOfDay = 0.50f;
    g_game.debugWeatherCloudCover = 0.08f;
    g_game.debugWeatherRain = 0.0f;
    g_game.debugWeatherFog = 0.03f;
    g_game.debugWeatherWind = 0.22f;
    g_game.debugWeatherStorm = 0.0f;
    g_game.debugWeatherMoisture = 0.36f;
    ApplyDebugWeatherSliders();
    LogMessage(L"Weather sliders reset.");
}


void AddDebugWearableSet()
{
    int added = 0;
    for (int itemIndex = 47; itemIndex <= 52; ++itemIndex)
    {
        if (AddInventoryItem(itemIndex, 0)) ++added;
    }
    wchar_t message[96]{};
    std::swprintf(message, std::size(message), L"Debug wearable set: %d added.", added);
    LogMessage(message);
}

void SetDebugEncumbranceRatio(float ratio)
{
    g_game.debugEncumbranceRatio = ratio > 0.0f ? std::clamp(ratio, 1.0f, 2.0f) : 0.0f;
    wchar_t message[128]{};
    if (g_game.debugEncumbranceRatio <= 0.0f)
    {
        std::swprintf(message, std::size(message), L"Load test cleared. Real carried weight: %.1f kg.", PlayerActualCarriedWeightKg());
    }
    else
    {
        std::swprintf(
            message,
            std::size(message),
            L"Load test: %.0f%% (%.1f / %.1f kg).",
            g_game.debugEncumbranceRatio * 100.0f,
            PlayerCarriedWeightKg(),
            PlayerCarryCapacityKg());
    }
    LogMessage(message);
}

void AdjustDebugCargoLots(int delta)
{
    const int before = std::max(0, g_game.ship.cargoLots);
    g_game.ship.cargoLots = std::clamp(before + delta, 0, 999);
    if (g_game.ship.cargoLots == before)
    {
        LogMessage(delta < 0 ? L"Debug cargo already empty." : L"Debug cargo at limit.");
        return;
    }

    wchar_t message[96]{};
    std::swprintf(message, std::size(message), L"Debug cargo lots: %d.", g_game.ship.cargoLots);
    LogMessage(message);
}

void AddDebugShipSupplies()
{
    g_game.ship.food += 5;
    g_game.ship.rum += 5;
    g_game.ship.fuel += 5;
    LogMessage(L"Debug food, rum, and fuel +5.");
}



#include "diagnostics/graphics/pirate_graphics_workbench_input.h"



PirateLoadingScreen::State g_startupLoading;

PirateLoadingScreen::BackgroundView LoadStartupBackground()
{
    const bool available = EnsureMenuOceanBackgroundRaster();
    return {available, g_menuOceanBackgroundRaster.width, g_menuOceanBackgroundRaster.height,
        g_menuOceanBackgroundRaster.bgra.data()};
}

void SetStartupLoadingStage(HWND hwnd, float progress, const wchar_t* stage)
{
    if(PiratePerformanceSuite::QuietBackground()){
        while(!PiratePerformanceSuite::QuietBudgetReady()){
            if(PiratePerformanceSuite::ExitRequested())throw std::runtime_error("Quiet startup cancelled or timed out");
            MSG pending{};while(PeekMessageW(&pending,nullptr,0,0,PM_REMOVE)){
                TranslateMessage(&pending);DispatchMessageW(&pending);
            }
        }
        // No loading window, startup audio or focus-affecting UI in this worker.
        g_startupLoading.progress=std::clamp(progress,0.f,1.f);g_startupLoading.stage=stage;
        WriteRuntimeDiagnostic("quiet_loading",RuntimeDiagnosticUtf8(stage?stage:L""));return;
    }
    WriteRuntimeDiagnostic("loading", RuntimeDiagnosticUtf8(stage ? stage : L""));
    g_startupLoading.progress = std::clamp(progress, 0.0f, 1.0f);
    g_startupLoading.stage = stage;
    SetWindowTextW(hwnd, L"PirateDX");
    InvalidateRect(hwnd, nullptr, FALSE);
    UpdateWindow(hwnd);
    MSG message{};
    while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
    {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    // Startup work is synchronous, so give the audio cross-fader a small
    // progress step whenever the loading screen advances. This lets the title
    // default menu music rise gently instead of appearing at full volume at once.
    UpdateAudio(0.045f);
}

#include "diagnostics/scenes/pirate_town_test_checkpoints.h"

void WriteTownGameplayTestStatus()
{
    const auto world = GoldenwakeWorldDataPath("goldenwake_walk.gwalk");
    const auto package = GoldenwakeWorldLightingPackagePath();
    ComPtr<IDXGIDevice> dxgiDevice;
    ComPtr<IDXGIAdapter> adapter;
    DXGI_ADAPTER_DESC adapterDescription{};
    char adapterName[256] = "unavailable";
    if (SUCCEEDED(g_renderer.device.As(&dxgiDevice)) &&
        SUCCEEDED(dxgiDevice->GetAdapter(&adapter)) && SUCCEEDED(adapter->GetDesc(&adapterDescription)))
        WideCharToMultiByte(CP_UTF8, 0, adapterDescription.Description, -1, adapterName, sizeof(adapterName), nullptr, nullptr);
    std::ofstream report(TownPerformanceDirectory() / "town_session.json");
    report << "{\"mode\":\"town_gameplay_test\",\"temporary_no_saves\":true"
        << ",\"formal_performance_validation_process\":" << g_townFormalPerformanceValidation
        << ",\"formal_performance_exclude_from_fps\":" << g_townFormalPerformanceValidation
        << ",\"formal_performance_uses_settings_quality\":" << g_townFormalPerformanceValidation
        << ",\"adapter\":" << std::quoted(adapterName)
        << ",\"adapter_dedicated_bytes\":" << adapterDescription.DedicatedVideoMemory
        << ",\"opaque_order\":" << (g_townOpaqueOrderEnabled ? "true" : "false")
        << ",\"early_depth\":" << (g_townEarlyDepthEnabled ? "true" : "false")
        << ",\"reflection_early_depth\":" << (g_townReflectionEarlyDepthEnabled ? "true" : "false")
        << ",\"reflection_defer_requested\":" << (TownReflectionDefer::requested ? "true" : "false")
        << ",\"reflection_defer_capture_process\":" << (TownReflectionDefer::captureRequested ? "true" : "false")
        << ",\"batch_profile\":" << pirate::town::GetTownBatchParameters().profile
        << ",\"town_shadow_quality\":" << TownShadowQuality()
        << ",\"town_shadow_requested_quality\":" << TownShadowRequestedQuality()
        << ",\"town_cloud_precision_setting\":" << g_game.townCloudPrecision
        << ",\"town_reflection_precision_setting\":" << g_game.townReflectionPrecision
        << ",\"cloud_volume_schema\":2,\"cloud_volume_test_override\":" << CloudVolume::TestOverrideActive()
        << ",\"cloud_brush_schema\":2,\"cloud_brush_enabled\":" << (CloudBrush::enabled?"true":"false")
        << ",\"cloud_brush_hash\":" << std::quoted(std::to_string(CloudBrush::Hash(*CloudBrush::layout)))
        << ",\"town_reflection_precision_test_override\":" << TownGraphicsSettings::ReflectionTestOverride()
        << ",\"town_graphics_settings_path\":" << std::quoted(TownGraphicsSettings::Path(true).generic_u8string())
        << ",\"town_shadow_quality_name\":" << std::quoted(TownShadowQualityName(TownShadowQuality()))
        << ",\"night_indirect_gain\":" << TownNightIndirectGain()
        << ",\"auto_walk\":" << (g_townGameplayTestAutoWalk ? "true" : "false")
        << ",\"checkpoint_count\":" << g_goldenwakeWorld.checkpoints.size()
        << ",\"collision_source_solids\":" << g_goldenwakeWorld.sourceSolidCount
        << ",\"collision_merged_solids\":" << g_goldenwakeWorld.boxes.size()
        << ",\"checkpoint_index\":" << g_townGameplayTestCheckpoint
        << ",\"checkpoint_name\":" << std::quoted(g_townGameplayTestCheckpoint >= 0
            ? g_goldenwakeWorld.checkpoints[static_cast<size_t>(g_townGameplayTestCheckpoint)].name : std::string{})
        << ",\"checkpoint_requested_index\":" << g_townGameplayTestCheckpointCursor
        << ",\"checkpoint_result\":" << std::quoted(g_townGameplayTestCheckpointResult)
        << ",\"captain_feet\":[" << g_game.captainPosition.x << ',' << g_game.captainPosition.y << ',' << g_game.captainPosition.z << ']'
        << ",\"player_health\":" << g_game.playerHealth
        << ",\"player_max_health\":" << g_game.playerMaxHealth
        << ",\"player_hunger\":" << g_game.playerHunger
        << ",\"player_hydration\":" << g_game.playerHydration
        << ",\"player_starvation_damage_timer\":" << g_game.playerStarvationDamageTimer
        << ",\"player_dehydration_damage_timer\":" << g_game.playerDehydrationDamageTimer
        << ",\"player_damage_feedback_timer\":" << g_game.playerDamageFeedbackTimer
        << ",\"player_damage_feedback_duration\":" << g_game.playerDamageFeedbackDuration
        << ",\"town_fog_profile_requested\":" << TownFogProfile::requested
        << ",\"town_fog_diagnostic_requested\":" << TownFogDiagnostic::requested
        << ",\"world\":" << std::quoted(std::filesystem::absolute(world).u8string())
        << ",\"lighting_package\":" << std::quoted(std::filesystem::absolute(package).u8string())
        << ",\"buildings\":" << g_goldenwakeWorld.buildings.size()+1
        << ",\"world_seed\":" << g_game.worldSeed
        << ",\"clock\":" << g_game.gameTimeSeconds
        << ",\"lighting_loaded\":" << (g_townWorldLighting.loaded ? "true" : "false")
        << ",\"lighting_active\":" << (g_townWorldLighting.active ? "true" : "false")
        << ",\"effects_enabled\":" << (g_townLighting.effectsEnabled ? "true" : "false")
        << ",\"lights\":" << g_townWorldLighting.data.gridDimensionsCounts.z
        << ",\"zones\":" << g_townWorldLighting.data.gridDimensionsCounts.w
        << ",\"world_bytes\":" << std::filesystem::file_size(world)
        << ",\"lighting_bytes\":" << std::filesystem::file_size(package);
    TownWaterQuality::WriteJson(report);
    TownReflectionOrder::WriteJson(report);
    report << "}\n";
}

void PlaceTownGameplayTestAtEntry()
{
    const auto it = std::find_if(g_game.islands.begin(), g_game.islands.end(), IsRebuiltGoldenwake);
    if (it == g_game.islands.end()) throw std::runtime_error("Town test cannot locate Goldenwake");
    const int islandIndex = static_cast<int>(it-g_game.islands.begin());
    auto& island = *it;
    island.visited = true; island.charted = true;
    g_game.shipPosition = {island.position.x,0,island.position.z-island.radius-13.f};
    g_game.shipYaw = 0; StopShipMotion(); SyncShipGridFromWorldPosition();
    g_game.scene = SceneKind::WorldMap; g_game.mode = PlayerMode::IslandWalk;
    g_game.shipArea = ShipArea::Deck;
    g_game.landedIslandIndex = islandIndex; g_game.activeWorldIslandIndex = islandIndex;
    g_game.firstPerson = true;
    g_townGameplayTestAutoWalk = false;
    PrepareWorldIslandInteractions(islandIndex);
    g_townGameplayTestCheckpoint = -1; // F8 keeps its existing placement, not a checked F4 success.
    g_townGameplayTestCheckpointCursor = -1;
    g_townGameplayTestCheckpointResult = "entry";
    for (size_t i=0;i<g_goldenwakeWorld.checkpoints.size();++i)
        if (g_goldenwakeWorld.checkpoints[i].name == "MAIN_STREET")
        { g_townGameplayTestCheckpointCursor = static_cast<int>(i); break; }
    // The MAIN_STREET checkpoint is on the checked public through lane.
    g_game.captainPosition = {island.position.x,GoldenwakeLocalHeightAt(0,0),island.position.z};
    g_game.captainY = g_game.captainPosition.y; g_game.captainYaw = 0;
    g_game.jumpVelocity = 0;
    g_game.playerThirdPersonCameraValid = false;
    g_game.camera.position = g_game.captainPosition;
    g_game.camera.position.y += kCaptainEyeHeight;
    g_game.camera.yaw = 0; g_game.camera.pitch = -0.04f;
    MarkCurrentGridVisited();
}

void StartTownGameplayTest()
{
    // BeginDeferredLaunch prepared a fresh world; no origin book or save load.
    g_navalTestActive = false;
    ApplyOrigin(0);
    g_game.flow = GameFlow::Playing;
    g_game.gameTimeSeconds = g_townGameplayTestClock;
    ResetNarrativeState();
    g_loadedWorldIslandInteractions = -1;
    PlaceTownGameplayTestAtEntry();
    if (g_goldenwakeWorld.buildings.size()+1 != 40 || !g_townWorldLighting.loaded || !g_townWorldLighting.active)
        throw std::runtime_error("Town test requires the complete matching 40-building world and lighting package");
    g_townLighting.effectsEnabled = true;
    g_game.targetWeatherBlend = TargetWeatherBlobBlend();
    g_game.currentWeatherBlend = g_game.targetWeatherBlend;
    g_game.windDirection = OceanWindDirection(GameClockSeconds());
    g_game.windStrength = Clamp01(g_game.currentWeatherBlend.wind);
    ++g_game.weatherRevision;
    RebuildCaptainAppearanceMesh();
    WriteTownGameplayTestStatus();
    if (g_renderer.hwnd) CaptureMouse(g_renderer.hwnd,true);
    LogMessage(L"Town test: F4 next checkpoint, Shift+F4 previous; F6 day, F7 night, F8 street entrance. Temporary session; no voyage saves.");
    SetWindowTitle();
}

#include "gameplay/scenes/pirate_new_voyage_world_original_cpu83f.h"
struct OriginalNewVoyageWorldHost83f
{
    using Appearance=CharacterAppearance;using Flow=GameFlow;
    GameState& State()const{return g_game;}
    void GenerateWorld(unsigned seed)const{::GenerateWorld(seed);}
};

#include "pirate_deferred_launch_original85eh_cpu.h"
void BeginDeferredLaunch(DeferredLaunchKind kind)
{
    if (FeatherWeather::Active()) SetFeatherWeatherTest(false);
    if (kind == DeferredLaunchKind::ActionTest)
        throw std::runtime_error("The arena mode has been retired.");
    struct Backend
    {
        void PrepareNavalTestWorld()const{::PrepareNavalTestWorld();}
        void PrepareColossusTestWorld()const{::PrepareColossusTestWorld();}
        void PrepareColossusEncounterWorld()const{::PrepareColossusEncounterWorld();}
        HWND Window()const{return g_renderer.hwnd;}
    } backend;
    PirateDeferredLaunchOriginal85ehCpu::BeginDeferredLaunch(backend,kind);
}

void ExecuteDeferredResourceStageDx11(const PirateLaunch::ResourceStage& stage)
{
    // These builders generate CPU meshes and create DX11 resources in one call.
    if (stage.backend == PirateLaunch::BackendDependency::None)
    {
        if (stage.category != PirateLaunch::ResourceCategory::None)
            throw std::runtime_error("Deferred launch resource stage has no graphics executor.");
        return;
    }

    switch (stage.category)
    {
    case PirateLaunch::ResourceCategory::SharedArt:
    {
        const bool reuse=SharedVoyageAssetsReusable();
        switch (stage.sharedBatch)
        {
        case PirateLaunch::SharedArtBatch::WorldAndCombat:
            if (!reuse) RebuildSharedSceneAssetsPart1();
            return;
        case PirateLaunch::SharedArtBatch::CharactersAndEffects:
            if (reuse) RefreshSharedCaptainVisual();
            else RebuildSharedSceneAssetsPart2();
            return;
        case PirateLaunch::SharedArtBatch::ShipArt:
            if (reuse) RefreshSharedCrewVisuals();
            else RebuildSharedSceneAssetsPart3();
            return;
        case PirateLaunch::SharedArtBatch::WeatherAndInterface:
            if (!reuse) RebuildSharedSceneAssetsPart4();
            return;
        default: break;
        }
        break;
    }
    case PirateLaunch::ResourceCategory::ShipScene:
        ClearBuiltSceneObjects();
        BuildShipSceneObjects();
        return;
    case PirateLaunch::ResourceCategory::WorldScene:
    {
        if (PirateTownContent::Enabled()) {
            if (!g_townLighting.constants) InitializeTownLighting();
            if (!TownBakedLighting::loaded) TownBakedLighting::Initialize();
        }
        DeferGoldenwakeBuildingModelsScopeDx11 deferModels(
            g_deferredLaunchPlan.kind == DeferredLaunchKind::NewGame &&
            !g_directGameplayStartup && !TownWorldSourceOverrideEnabled());
        BuildWorldSceneAssets();
        return;
    }
    case PirateLaunch::ResourceCategory::None:
        break;
    }
    throw std::runtime_error("Unknown deferred launch resource stage.");
}

#include "gameplay/prologue/studio_launch.h"
void CompleteDeferredCard()
{
    SetStartupLoadingStage(g_renderer.hwnd, 1.0f, L"Ready");
    g_startupLoading.active = false;
    SetAudioLoadingActive(false);
    InvalidateRect(g_renderer.hwnd, nullptr, FALSE);
}
bool ProcessDeferredLaunch()
{
    if(PiratePrologue::FirstView::done){
        if(!PiratePrologue::FirstView::Wait() && g_deferredLaunchPlan.kind==DeferredLaunchKind::None)
            CompleteDeferredCard();
        return true;
    }
    if (g_deferredLaunchPlan.kind == DeferredLaunchKind::None)
    {
        return false;
    }

    // Each expensive group gets its own pump boundary. GPU resource creation
    // remains on the render thread, avoiding D3D context races and half-built
    // gameplay state while still keeping the loading window responsive.
    if (g_deferredLaunchStage < static_cast<int>(g_deferredLaunchPlan.stages.size()))
    {
        const PirateLaunch::ResourceStage& stage =
            g_deferredLaunchPlan.stages[static_cast<size_t>(g_deferredLaunchStage++)];
        SetStartupLoadingStage(g_renderer.hwnd, stage.loadingProgress, stage.loadingText);
        ExecuteDeferredResourceStageDx11(stage);
        return true;
    }

    SetStartupLoadingStage(g_renderer.hwnd, 0.96f, L"Entering game...");
    const DeferredLaunchKind kind = g_deferredLaunchPlan.kind;
    const uint32_t worldSeed = g_deferredLaunchPlan.worldSeed;
    g_deferredLaunchPlan = {};
    g_deferredLaunchStage = 0;
    if (kind == DeferredLaunchKind::NewGame)
    {
        StartNewGame(worldSeed);
        if (PiratePrologue::Active()) PiratePrologue::Ready();
        // Direct-entry optimization sessions use the same isolated
        // graphics file as town tests, after NewGame resets state.
        if (g_directGameplaySession) TownGraphicsSettings::BeginTemporary();
        if (g_directGameplaySession && PirateTownContent::Enabled() && TownEnvironmentFlag(L"PIRATEDX_DIRECT_ENTRY_TOWN", false))
        {
            g_game.gameTimeSeconds = 12.f*3600.f; // Same daylight as the former town entry.
            g_loadedWorldIslandInteractions = -1;
            PlaceTownGameplayTestAtEntry();
            g_game.targetWeatherBlend = TargetWeatherBlobBlend();
            g_game.currentWeatherBlend = g_game.targetWeatherBlend;
            ++g_game.weatherRevision;
            SetWindowTitle();
        }
    }

    else if (kind == DeferredLaunchKind::ColossusTest ||
             kind == DeferredLaunchKind::ColossusEncounter)
    {
        StartPreparedColossusTest();
    }
    else if (kind == DeferredLaunchKind::NavalTest)
    {
        StartPreparedNavalTest();
        if (Tidebreak::enabled) Tidebreak::Start();
        if (g_windLabEnabled && g_navalTestActive) FinishWindLabLaunch();
    }
    else if (kind == DeferredLaunchKind::TownTest)
    {
        StartTownGameplayTest();
    }
    if((kind==DeferredLaunchKind::NewGame && PiratePrologue::Active() && !g_directGameplaySession) ||
       (kind==DeferredLaunchKind::NavalTest && Frame45::plan.on && Tidebreak::Active())){
        PiratePrologue::FirstView::Submit();
        if(PiratePrologue::FirstView::done)return true;
    }
    CompleteDeferredCard();
    if (g_directGameplaySession && kind == DeferredLaunchKind::NewGame &&
        TownEnvironmentFlag(L"PIRATEDX_DX11_STARTUP_SMOKE", false))
    {
        // Test only: confirm the complete DX11 new-game resource path reaches
        // Ready, then close before a hidden-window gameplay frame can block
        // unattended startup verification.
        if(TownEnvironmentFlag(L"PIRATEDX_TOWER_VERIFY_SAVED_SCENES",false))
        {
            namespace Presets=PirateGraphicsPresets;
            namespace Storage=PirateGraphicsPresets::Storage;
            for(const auto* name:{CloudBrushAlternative::Name,CloudScenes::RefinedName})
            {
                const auto file=Storage::Detail::NameFile(name);
                std::string error;
                Storage::Document document;
                Presets::Snapshot expected;
                CloudMaterial::SelectTowerCumulus(true);
                if(!Storage::Load(file,document,error,true) || !CloudScenes::Decode(document,true,expected,error) ||
                   !CloudScenes::Load(file,true,error))
                    throw std::runtime_error("Cloud scene reload "+file+": "+error);
                const auto actual=Presets::Capture();
                const bool hasHighCloud=std::any_of(document.values.begin(),document.values.end(),
                    [](const auto& item){return item.first==Presets::CirrocumulusKey;});
                const bool hasMetricAltitude=std::any_of(document.values.begin(),document.values.end(),
                    [](const auto& item){return item.first==Presets::MetricAltitudeKey;});
                if(!hasHighCloud && g_game.debugCloudCirrocumulus)
                    throw std::runtime_error("Legacy cloud scene enabled cirrocumulus: "+file);
                if(!hasMetricAltitude && g_game.debugCloudMetricAltitude)
                    throw std::runtime_error("Legacy cloud scene changed its altitude: "+file);
                if(CloudMaterial::TowerCumulus() || !Presets::SameBrush(actual,expected) ||
                   actual.brushType!=expected.brushType)
                    throw std::runtime_error("Cloud scene material or brush mismatch: "+file);
                const auto& fields=Presets::Fields();
                for(size_t i=0;i<fields.size();++i)
                    if((CloudScenes::CloudKey(fields[i].key)||CloudScenes::SkyKey(fields[i].key)) &&
                       std::abs(actual[i]-expected[i])>1e-5*std::max(1.0,std::abs(expected[i])))
                        throw std::runtime_error("Cloud scene setting mismatch: "+fields[i].key);
                WriteRuntimeDiagnostic("cloud-scene-reload",file+" material, sky and brush matched");
            }
            // Exercise both document formats in memory, including a graphics
            // preset from before this optional switch was introduced.
            std::string error;
            auto settings=Presets::Capture();
            const auto field=Presets::IndexOf(Presets::CirrocumulusKey);
            const auto altitude=Presets::IndexOf(Presets::MetricAltitudeKey);
            for(const bool enabled:{false,true})
            for(const bool physical:{false,true})
            {
                const double cells=enabled?1.0:0.0,metric=physical?1.0:0.0;
                settings.at(field)=cells;
                settings.at(altitude)=metric;
                auto graphics=Presets::ToDocument(settings,"cirrocumulus-check");
                const auto clouds=CloudScenes::Document(settings,"cirrocumulus-check");
                Presets::Snapshot decoded;
                if(!Presets::FromDocument(graphics,decoded,error) || decoded.at(field)!=cells || decoded.at(altitude)!=metric ||
                   !CloudScenes::Decode(clouds,false,decoded,error) || decoded.at(field)!=cells || decoded.at(altitude)!=metric)
                    throw std::runtime_error("Cloud shape and altitude preset round trip failed: "+error);
                if(enabled)
                {
                    graphics.values.erase(std::remove_if(graphics.values.begin(),graphics.values.end(),
                        [](const auto& item){return item.first==Presets::CirrocumulusKey;}),graphics.values.end());
                    if(!Presets::FromDocument(graphics,decoded,error) || decoded.at(field)!=0)
                        throw std::runtime_error("Legacy graphics preset enabled cirrocumulus: "+error);
                }
                auto oldClouds=clouds;
                oldClouds.values.erase(std::remove_if(oldClouds.values.begin(),oldClouds.values.end(),
                    [](const auto& item){return item.first==Presets::MetricAltitudeKey;}),oldClouds.values.end());
                if(!CloudScenes::Decode(oldClouds,true,decoded,error) || decoded.at(field)!=cells || decoded.at(altitude)!=0.0)
                    throw std::runtime_error("R2 cloud scene changed its altitude: "+error);
                graphics.values.erase(std::remove_if(graphics.values.begin(),graphics.values.end(),
                    [](const auto& item){return item.first==Presets::MetricAltitudeKey;}),graphics.values.end());
                if(!Presets::FromDocument(graphics,decoded,error) || decoded.at(altitude)!=0.0)
                    throw std::runtime_error("Legacy graphics preset changed its altitude: "+error);
            }
            WriteRuntimeDiagnostic("cloud-scene-reload","Cirrocumulus on/off and legacy presets matched");
            WriteRuntimeDiagnostic("cloud-scene-reload","Metric altitude on/off and legacy presets matched");
            const auto original=Presets::Capture();
            const auto visibility=Presets::IndexOf(Presets::CloudVisibilityKey);
            for (bool useOptimized : {true,false}) {
                Presets::SetCloudVisibilityOptimization(useOptimized);
                const auto switched=Presets::Capture();
                for (size_t i=0;i<switched.size();++i) {
                    const double wanted=i==visibility ? double(useOptimized) : original[i];
                    if (switched[i]!=wanted)
                        throw std::runtime_error("Cloud rendering shortcut changed the wrong settings");
                }
                auto graphics=Presets::ToDocument(switched,"cloud-rendering-check");
                auto clouds=CloudScenes::Document(switched,"cloud-rendering-check");
                Presets::Snapshot decoded;
                if (!Presets::FromDocument(graphics,decoded,error) || decoded.at(visibility)!=double(useOptimized) ||
                    !CloudScenes::Decode(clouds,true,decoded,error) || decoded.at(visibility)!=double(useOptimized))
                    throw std::runtime_error("Cloud rendering preset round trip failed: "+error);
                const auto missing=[](const auto& kv){return kv.first==Presets::CloudVisibilityKey;};
                graphics.values.erase(std::remove_if(graphics.values.begin(),graphics.values.end(),missing),graphics.values.end());
                clouds.values.erase(std::remove_if(clouds.values.begin(),clouds.values.end(),missing),clouds.values.end());
                if (!Presets::FromDocument(graphics,decoded,error) || decoded.at(visibility)!=0 ||
                    !CloudScenes::Decode(clouds,true,decoded,error) || decoded.at(visibility)!=0)
                    throw std::runtime_error("Older documents changed their cloud rendering path: "+error);
            }
            Presets::SetCloudVisibilityOptimization(original.at(visibility)!=0.0);
            WriteRuntimeDiagnostic("cloud-scene-reload","R4 cloud shortcut and legacy rendering matched");
            const auto fogIndex=Presets::IndexOf(Presets::MarineFogKey);
            for (const double mode : {0.0,1.0})
            {
                auto source=original;
                source.at(fogIndex)=mode;
                auto graphics=Presets::ToDocument(source,"marine-fog-check");
                auto clouds=CloudScenes::Document(source,"marine-fog-check");
                Presets::Snapshot decoded;
                if (!Presets::FromDocument(graphics,decoded,error) || decoded.at(fogIndex)!=mode ||
                    !CloudScenes::Decode(clouds,true,decoded,error) || decoded.at(fogIndex)!=mode ||
                    !CloudScenes::Decode(clouds,false,decoded,error) || decoded.at(fogIndex)!=original.at(fogIndex))
                    throw std::runtime_error("Marine fog preset round trip failed: "+error);
                for (auto* document : {&graphics,&clouds})
                {
                    auto& values=document->values;
                    values.erase(std::remove_if(values.begin(),values.end(),[](const auto& item){
                        return item.first==Presets::MarineFogKey;
                    }),values.end());
                }
                if (!Presets::FromDocument(graphics,decoded,error) || decoded.at(fogIndex)!=0.0 ||
                    !CloudScenes::Decode(clouds,true,decoded,error) || decoded.at(fogIndex)!=0.0)
                    throw std::runtime_error("Older presets changed their marine fog: "+error);
            }
            WriteRuntimeDiagnostic("cloud-scene-reload","Marine fog on/off and legacy settings matched");
        }
        WriteRuntimeDiagnostic("dx11-startup-smoke", "Ready; closing before gameplay frame");
        if (!PostMessageW(g_renderer.hwnd, WM_CLOSE, 0, 0))
            throw std::runtime_error("DX11 startup smoke could not close its own window.");
    }
    return true;
}

bool TakeTownNotice()
{
    const int selected = g_townNoticeInteraction.selected;
    if (!TownNoticeAvailable(selected)) return false;
    bool accepted = false;
    if (selected == 0)
    {
        g_game.questBoard.selection = 0;
        accepted = ActivateSelectedQuestBoardEntry();
    }
    else accepted = AcceptSideQuest(static_cast<SideQuestId>(selected-1));
    if (accepted)
    {
        g_townNoticeInteraction.taking = selected;
        g_townNoticeInteraction.takeStarted = g_game.timeSeconds;
        g_townNoticeInteraction.focused = false;
        PlayUiSfx(UiSfxCue::Click);
    }
    return accepted;
}

bool HandleNavalCommandInput(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    if(PirateControlledCreature::OwnsPlayer()) {
        // C remains the flying form's dive key, not the hidden captain's wheel.
        if(g_navalWheel.open)CloseNavalCommandWheel(false,false);
        return false;
    }
    if (g_navalWheel.open)
    {
        if (message == WM_KILLFOCUS || message == WM_CANCELMODE || (message == WM_ACTIVATEAPP && !wParam))
        { CloseNavalCommandWheel(false, false); return false; }
        if (message == WM_KEYUP && wParam == 'C')
        { CloseNavalCommandWheel(true, true); return true; }
        if (message == WM_KEYDOWN || message == WM_SYSKEYDOWN)
        {
            if (wParam == VK_ESCAPE) CloseNavalCommandWheel(false, true);
            return message == WM_KEYDOWN; // Preserve system keys such as Alt+F4.
        }
        if (message == WM_MOUSEMOVE)
        {
            const HudPoint p = MouseToHudPoint(lParam);
            g_navalWheel.hovered=NavalCommandWheelHoverCpu(p.x,p.y,
                float(g_renderer.width)/std::max(1.0f,float(g_renderer.height)));
            return true;
        }
        if (message == WM_KEYUP || message == WM_LBUTTONDOWN || message == WM_LBUTTONUP ||
            message == WM_RBUTTONDOWN || message == WM_RBUTTONUP || message == WM_MOUSEWHEEL) return true;
    }
    if (!NavalRuntimeActive() || NavalRuntimeFinished() || g_game.flow != GameFlow::Playing) return false;
    const bool modal = g_game.pauseMenuOpen || g_game.inventoryOpen || g_game.shopOpen || g_game.lootContainerOpen ||
        g_game.saveMenuOpen || g_game.narrative.open || g_game.debugPanelOpen;
    if (message == WM_KEYDOWN && !modal)
    {
        if (wParam == 'X' || wParam == 'G' || wParam == 'J' || wParam == 'Z' || wParam == 'F') return true;
        if (wParam == 'C')
        {
            if ((lParam & (1LL << 30)) != 0 || g_game.playerHealth <= 0 ||
                PirateVoyage::runtime.personalDeathPending) return true;
            OpenNavalCommandWheelCpu(g_renderCameraPosition);
            CaptureMouse(hwnd, false);
            RECT rect{};
            GetClientRect(hwnd, &rect);
            POINT center{(rect.right - rect.left) / 2, (rect.bottom - rect.top) / 2};
            ClientToScreen(hwnd, &center);
            SetCursorPos(center.x, center.y);
            return true;
        }
    }
    return false;
}

void ReleaseCabinChartPointer()
{
    if(g_worldMapDragging){g_worldMapDragging=false;g_worldMapDragMoved=false;
        if(GetCapture()==PirateCabinMenuOriginalCpu84h::HostWindow())ReleaseCapture();}
}

#include "gameplay/cabin/pirate_cabin_menu_input_original84h_cpu.h"

// Resolve naval choice keys in their established order; WindowProc refreshes the title.
bool HandleOriginalNavalChoiceKeyCpu(unsigned wParam)
{
    if (g_game.shipBattleActive && g_game.shipBattlePhase == ShipBattlePhase::Sighting)
    {
        if (wParam == '1') ResolveSeaEncounterChoice(SeaEncounterChoice::Engage);
        else if (wParam == '2') ResolveSeaEncounterChoice(SeaEncounterChoice::Evade);
        else if (wParam == '3' && g_game.seaEncounter.pending.faction == ShipEncounterFaction::Pirate) ResolveSeaEncounterChoice(SeaEncounterChoice::Prepare);
        else LogMessage(g_game.seaEncounter.pending.faction == ShipEncounterFaction::Merchant
            ? L"Choose 1 trade or 2 sail on."
            : L"Choose 1 engage, 2 evade, or 3 prepare.");
        return true;
    }
    if (IsShipBattleChoiceOpen())
    {
        if (wParam == '1')
        {
            ResolveShipBattleReward(ShipBattleReward::Destroy);
        }
        else if (wParam == '2')
        {
            ResolveShipBattleReward(ShipBattleReward::Loot);
        }

        else
        {
            LogMessage(L"Choose 1 destroy or 2 loot.");
        }
        return true;
    }
    return false;
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    if(PirateUiValidationInput::Block(message))
        return message==WM_INPUT?DefWindowProcW(hwnd,message,wParam,lParam):0;
    PerformanceLog::WindowMessage(message,wParam);
    if (Tidebreak::Active() && Tidebreak::Input(hwnd,message,wParam,lParam)) return 0;
    if (Tidebreak::InStory() && Tidebreak::StoryInput(hwnd,message,wParam,lParam)) return 0;
    if(message==WM_KEYDOWN && wParam=='L' && !g_game.debugPanelOpen &&
       ((PiratePrologue::Active() && PiratePrologue::Auto()) ||
        (g_game.pauseMenuOpen && g_game.pauseMenuTab==1))){
        if(!(lParam&(1LL<<30)))CycleGameLanguage();
        return 0;
    }
    if(message==WM_KILLFOCUS || (message==WM_ACTIVATEAPP&&!wParam) ||
       (message==WM_KEYUP&&wParam=='U'))Quiet::inspect=false;
    if(message==WM_KEYDOWN&&wParam=='U'&&g_game.flow==GameFlow::Playing&&
       !g_game.debugPanelOpen&&!UiMenuSurface()&&!PiratePrologue::Auto())Quiet::inspect=true;
    // Steering and form changes clear movement keys. Keep the presenter's
    // modifier until release or loss of focus, independent of those resets.
    if(PiratePrologue::Active()){
        if (message==WM_KILLFOCUS) PiratePrologue::story.controlDown=false;
        // Only the disposable validation profile can hold walking inputs in a
        // hidden window. Desktop input is already filtered by the QA driver.
        if ((message==WM_KEYDOWN || message==WM_KEYUP) && PiratePrologue::Review() &&
            (wParam=='W'||wParam=='A'||wParam=='S'||wParam=='D'))
            PiratePrologue::story.reviewWalk[wParam]=(message==WM_KEYDOWN);
        if ((message==WM_KEYDOWN || message==WM_KEYUP) && wParam==VK_CONTROL)
            PiratePrologue::story.controlDown=(message==WM_KEYDOWN);
    }
    if(g_game.flow==GameFlow::MainMenu && !PirateVoyage::runtime.showGameOver &&
       !PiratePerformanceSuite::Active() && !g_startupLoading.active && !g_game.debugPanelOpen &&
       !g_game.pauseMenuOpen && !g_game.saveMenuOpen && !PiratePrologue::Active()){
        using namespace QuietMenu;
        if(message==WM_MOUSEMOVE){
            const auto pointer=MouseToHudPoint(lParam);
            const int row=Hit(pointer.x,pointer.y);
            Select(row);
            if(page==Page::Music&&row==3&&(wParam&MK_LBUTTON)&&pointer.x>=VolLeft()){
                g_game.musicVolume=Quiet::Clamp((pointer.x-VolLeft())/VolWidth());UpdateAudio(0.f);
            }
        }
        if(message==WM_KEYDOWN){
            const bool repeated=(lParam&(1LL<<30))!=0;
            const bool volume=Entry(QuietMenu::index).action==Action::Volume;
            if(wParam==VK_DOWN||wParam==VK_UP){
                Select((QuietMenu::index+Count()+(wParam==VK_DOWN?1:-1))%Count());
                if(!repeated)PlayUiSfx(UiSfxCue::Click);
                return 0;
            }
            if(volume&&(wParam==VK_LEFT||wParam==VK_RIGHT)){
                g_game.musicVolume=Quiet::Clamp(g_game.musicVolume+(wParam==VK_LEFT?-.05f:.05f));UpdateAudio(0.f);
                return 0;
            }
            if(wParam==VK_ESCAPE && page!=Page::Home){if(!repeated){Return();PlayUiSfx(UiSfxCue::Back);}return 0;}
            if(wParam==VK_RETURN||wParam==VK_SPACE){
                if(!repeated&&!volume){
                    PlayUiSfx(UiSfxCue::Confirm);
                    HandleFlowClick({Left()+.001f,Y(QuietMenu::index)});
                }
                return 0;
            }
        }
    }
    if (message==WM_KEYDOWN && !PiratePerformanceSuite::Active() && !g_startupLoading.active &&
        PiratePrologue::Key(wParam,(lParam&(1LL<<30))!=0)) {
        // The message and the fallback poll must share the same physical
        // edge. A held G may not reopen the form wheel on the rescue frame.
        if(wParam=='G')g_colossusTransformationHeld=true;
        return 0;
    }
    if (HandleColossusTransformationInput(hwnd,message,wParam,lParam)) return 0;
    if (PiratePerformanceSuite::Active())
    {
        if (message == WM_CLOSE && !PiratePerformanceSuite::ExitRequested())
        {
            PiratePerformanceSuite::Cancel();
            return 0;
        }
        if (message == WM_MOUSEACTIVATE && PiratePerformanceSuite::BackgroundDiagnostic()) return MA_NOACTIVATE;
        if ((message >= WM_KEYFIRST && message <= WM_KEYLAST) ||
            (message >= WM_MOUSEFIRST && message <= WM_MOUSELAST) || message == WM_INPUT)
            return message == WM_INPUT ? DefWindowProcW(hwnd, message, wParam, lParam) : 0;
    }
    // A cannon-exit Escape owns its whole press, even after the cannon is gone.
    // A fresh non-repeat press retains normal Escape/menu behavior.
    if (message==WM_KEYDOWN && wParam==VK_ESCAPE)
    {
        if (lParam & (1LL<<30))
        {
            if (g_playerCannonEscapeExit != PlayerCannonEscapeExit::None) return 0;
        }
        else g_playerCannonEscapeExit = PlayerCannonEscapeExit::None;
    }
    if (message==WM_KEYUP && wParam==VK_ESCAPE) ReleasePlayerCannonEscapeExit();
    if (message==WM_KILLFOCUS || message==WM_CLOSE || message==WM_CANCELMODE ||
        (message==WM_ACTIVATEAPP && !wParam)) ReleasePlayerCannonEscapeExit();
    if(message==WM_KEYUP && wParam=='E')g_playerCannonInteractHeld=false;
    if (PlayerCannonActive())
    {
        if (message==WM_KILLFOCUS || message==WM_CLOSE || message==WM_CANCELMODE || (message==WM_ACTIVATEAPP && !wParam))
            ExitPlayerCannon(false);
        else if (message==WM_KEYDOWN)
        {
            if(wParam=='E' || wParam==VK_ESCAPE)
            {
                if(!(lParam&(1LL<<30)) && (wParam!='E' || !g_playerCannonInteractHeld))
                {
                    if(wParam==VK_ESCAPE)g_playerCannonEscapeExit=PlayerCannonEscapeExit::Held;
                    g_game.playerInteractPhysicalHeld=(wParam=='E');
                    g_playerCannonInteractHeld=(wParam=='E');
                    ExitPlayerCannon(true);
                }
                return 0;
            }
            if(wParam=='C' || wParam=='I' || wParam==VK_TAB || wParam==VK_F1) ExitPlayerCannon(false);
            else return 0;
        }
        else if(message==WM_LBUTTONDOWN)
        {
            const bool foregroundClick=GetForegroundWindow()==hwnd;
            if(!g_game.mouseCaptured)CaptureMouse(hwnd,true);
            // A focused click both restores capture and fires; Fire revalidates
            // the mount, cooldown and boarding safety before creating a shot.
            if(foregroundClick)FirePlayerCannon();
            return 0;
        }
        else if(message==WM_LBUTTONUP || message==WM_RBUTTONDOWN || message==WM_RBUTTONUP || message==WM_MOUSEWHEEL) return 0;
    }
    if(PerformanceAbba::HandleMessage(message,wParam))return message==WM_INPUT?DefWindowProcW(hwnd,message,wParam,lParam):0;
    if(CloudCutAabb::HandleMessage(message,wParam))return message==WM_INPUT?DefWindowProcW(hwnd,message,wParam,lParam):0;
    if (PirateWindowMode::Handle(hwnd, message, wParam, lParam, ApplyBorderlessFullscreenWindow)) return 0;
    if (PirateStartupInlineVideo::HandleLoadingInput(hwnd, message, wParam, lParam)) return 0;
    if(CloudComparison::running) {
        if(message==WM_CLOSE||message==WM_DESTROY||message==WM_KILLFOCUS||(message==WM_ACTIVATEAPP&&!wParam))CloudComparison::Cancel("Capture cancelled on focus loss");
        else if(message==WM_KEYDOWN&&(wParam==VK_ESCAPE||wParam==VK_F1)){CloudComparison::Cancel("Capture cancelled by user; partial data retained");ResetGameKeys();return 0;}
        else if(message==WM_KEYDOWN||message==WM_KEYUP||message==WM_CHAR||message==WM_MOUSEMOVE||
            message==WM_LBUTTONDOWN||message==WM_LBUTTONUP||message==WM_RBUTTONDOWN||message==WM_RBUTTONUP||
            message==WM_MBUTTONDOWN||message==WM_MBUTTONUP||message==WM_XBUTTONDOWN||message==WM_XBUTTONUP||message==WM_MOUSEWHEEL){ResetGameKeys();return 0;}
    }
    if(HandleColossusFormWheelInput(hwnd,message,wParam,lParam))return 0;
    if(HandleSkyRavagerInput(hwnd,message,wParam,lParam))return 0;
    if(HandleColossusTestInput(hwnd,message,wParam,lParam))return 0;
    // The lab's giant owns movement before the observer. Modal menus must
    // keep their ordinary confirmation/navigation keys while it is enabled.
    if((PirateGraphics::parameterComparisonHeld ||
        ((!PirateColossusTest::OwnsPlayer() || !PirateColossusTest::Control::Modal()) &&
         (!PirateSkyRavager::OwnsPlayer() || !PirateSkyRavager::Control::Modal()))) &&
        PirateGraphicsDX11::CameraMessage(hwnd,message,wParam,lParam)) { ResetGameKeys(); return 0; }
    if (PirateGraphics::WindowMessage(hwnd,message,wParam,lParam,g_game.debugPanelOpen)) return 0;
    if (g_game.debugPanelOpen && (message==WM_KEYDOWN || message==WM_SYSKEYDOWN)) {
        if (!(lParam & (1ll<<30))) HandleDebugPanelKey(wParam);
        ResetGameKeys(); return 0;
    }
    if (g_game.debugPanelOpen && (message==WM_KEYUP || message==WM_SYSKEYUP)) return 0;

    if (WorkbenchTextInputRequested() &&
        (message==WM_IME_SETCONTEXT || message==WM_IME_STARTCOMPOSITION ||
         message==WM_IME_COMPOSITION || message==WM_IME_ENDCOMPOSITION ||
         message==WM_IME_NOTIFY || message==WM_IME_REQUEST || message==WM_IME_CHAR ||
         message==WM_IME_KEYDOWN || message==WM_IME_KEYUP))
        return DefWindowProcW(hwnd,message,wParam,lParam);

    if (message == WM_KEYDOWN || message == WM_SYSKEYDOWN || message == WM_LBUTTONDOWN ||
        message == WM_RBUTTONDOWN || message == WM_MBUTTONDOWN || message == WM_XBUTTONDOWN ||
        message == WM_MOUSEWHEEL || message == WM_MOUSEHWHEEL || message == WM_KILLFOCUS ||
        message == WM_SETFOCUS || message == WM_ACTIVATEAPP || message == WM_CLOSE || message == WM_DESTROY)
        NavalHelmReplay::ManualTakeover();
    HudPoint cabinClientPoint84h{},cabinScreenPoint84h{};
    if(g_cabinMenu.open&&(message==WM_LBUTTONDOWN||message==WM_MOUSEMOVE||
        (message==WM_LBUTTONUP&&IsCabinChartOpen())))cabinClientPoint84h=MouseToHudPoint(lParam);
    if(g_cabinMenu.open&&message==WM_MOUSEWHEEL&&IsCabinChartOpen())
        cabinScreenPoint84h=ScreenMouseToHudPoint(hwnd,lParam);
    if(PirateCabinMenuInputOriginalCpu84h::HandleMessage(hwnd,message,wParam,lParam,
        cabinClientPoint84h,cabinScreenPoint84h,NormalChartInputHostCpu()))return 0;
    if (HandleNavalCommandInput(hwnd, message, wParam, lParam)) return 0;
    switch (message)
    {
    case WM_SETCURSOR:
        if(LOWORD(lParam)==HTCLIENT && LedgerPointer::Refresh(hwnd))return TRUE;
        return DefWindowProc(hwnd,message,wParam,lParam);
    case WM_PAINT:
        if (g_startupLoading.active)
        {
            if (g_renderer.startupMusicPlayerReady)
            {
                PAINTSTRUCT paint{};
                BeginPaint(hwnd, &paint);
                EndPaint(hwnd, &paint);
                RenderStartupMusicPlayer(g_startupLoading.progress);
                return 0;
            }
            PirateLoadingScreen::Paint(hwnd,g_startupLoading,LoadStartupBackground,static_cast<int>(g_gameLanguage));
            return 0;
        }
        return DefWindowProc(hwnd, message, wParam, lParam);
    case WM_ACTIVATEAPP:
        if (wParam)
        {
            ApplyBorderlessFullscreenWindow(hwnd, true);
            if (g_game.flow == GameFlow::CaptainName) EnableCaptainNameIme(hwnd);
            else DisableGameIme(hwnd);
            SetAudioAppActive(true);
        }
        else
        {
            CancelInventoryDrag();
            ApplyBorderlessFullscreenWindow(hwnd, false);
            SetAudioAppActive(false);
            ResetGameKeys();
            CaptureMouse(hwnd, false);
        }
        return 0;
    case WM_SETFOCUS:
        if (g_game.flow == GameFlow::CaptainName) EnableCaptainNameIme(hwnd);
        else DisableGameIme(hwnd);
        return 0;
    case WM_KILLFOCUS:
        if (reinterpret_cast<HWND>(wParam) == g_captainNameInput.Window())
        {
            return 0;
        }
        CancelInventoryDrag();
        ResetGameKeys();
        CloseGameIme(hwnd);
        return 0;
    case WM_CAPTURECHANGED:
        if (g_game.inventoryDragging) CancelInventoryDrag();
        return DefWindowProc(hwnd, message, wParam, lParam);
    case WM_CANCELMODE:
        CancelInventoryDrag();
        ResetGameKeys();
        CloseGameIme(hwnd);
        return 0;
    case WM_COMMAND:
    case WM_CTLCOLOREDIT:
    {
        LRESULT result = 0;
        if (g_captainNameInput.HandleParentMessage(message, wParam, lParam, result)) return result;
        return DefWindowProc(hwnd, message, wParam, lParam);
    }
    case WM_INPUTLANGCHANGE:
        if (g_game.flow == GameFlow::CaptainName)
        {
            const LRESULT result = DefWindowProc(hwnd, message, wParam, lParam);
            EnableCaptainNameIme(hwnd);
            return result;
        }
        DisableGameIme(hwnd);
        return 0;
    case WM_IME_SETCONTEXT:
        if (g_game.flow == GameFlow::CaptainName)
        {
            const LRESULT result = DefWindowProc(hwnd, message, wParam, lParam);
            PositionCaptainNameIme(hwnd);
            return result;
        }
        DisableGameIme(hwnd);
        return 0;
    case WM_CHAR:
        if (g_game.flow == GameFlow::CaptainName)
        {
            const wchar_t typed = static_cast<wchar_t>(wParam);
            if (typed == L'\b')
            {
                BackspaceCaptainName();
            }
            else if (!g_imeCommittedEchoToIgnore.empty() && g_imeCommittedEchoToIgnore.front() == typed)
            {
                g_imeCommittedEchoToIgnore.erase(g_imeCommittedEchoToIgnore.begin());
            }
            else
            {
                AppendCaptainNameText(&typed, 1);
            }
            return 0;
        }
        CloseGameIme(hwnd);
        return 0;
    case WM_IME_STARTCOMPOSITION:
        if (g_game.flow == GameFlow::CaptainName)
        {
            g_imeCommittedEchoToIgnore.clear();
            g_game.captainNameComposition[0] = L'\0';
            RebuildCaptainNameText();
            PositionCaptainNameIme(hwnd);
            return 0;
        }
        CloseGameIme(hwnd);
        return 0;
    case WM_IME_COMPOSITION:
        if (g_game.flow == GameFlow::CaptainName)
        {
            PirateIme::BorrowedContext contextAccess(hwnd);
            const HIMC context = contextAccess.Get();
            if (context)
            {
                if (lParam & GCS_RESULTSTR)
                {
                    const LONG byteCount = ImmGetCompositionStringW(context, GCS_RESULTSTR, nullptr, 0);
                    if (byteCount > 0)
                    {
                        std::vector<wchar_t> result(static_cast<size_t>(byteCount) / sizeof(wchar_t) + 1u, L'\0');
                        ImmGetCompositionStringW(context, GCS_RESULTSTR, result.data(), static_cast<DWORD>(byteCount));
                        AppendCaptainNameText(result.data(), static_cast<size_t>(byteCount) / sizeof(wchar_t));
                        g_imeCommittedEchoToIgnore.assign(
                            result.data(),
                            static_cast<size_t>(byteCount) / sizeof(wchar_t));
                    }
                    g_game.captainNameComposition[0] = L'\0';
                }
                if (lParam & GCS_COMPSTR)
                {
                    const LONG byteCount = ImmGetCompositionStringW(context, GCS_COMPSTR, nullptr, 0);
                    const size_t characterCount = byteCount > 0 ? static_cast<size_t>(byteCount) / sizeof(wchar_t) : 0u;
                    std::vector<wchar_t> composition(characterCount + 1u, L'\0');
                    if (byteCount > 0)
                    {
                        ImmGetCompositionStringW(context, GCS_COMPSTR, composition.data(), static_cast<DWORD>(byteCount));
                    }
                    wcsncpy_s(g_game.captainNameComposition, composition.data(), _TRUNCATE);
                }
                contextAccess.Release();
            }
            PositionCaptainNameIme(hwnd);
            RebuildCaptainNameText();
            return 0;
        }
        CloseGameIme(hwnd);
        return 0;
    case WM_IME_ENDCOMPOSITION:
        if (g_game.flow == GameFlow::CaptainName)
        {
            ClearCaptainNameComposition();
            return 0;
        }
        CloseGameIme(hwnd);
        return 0;
    case WM_IME_CHAR:
        if (g_game.flow == GameFlow::CaptainName)
        {
            const wchar_t typed = static_cast<wchar_t>(wParam);
            if (!g_imeCommittedEchoToIgnore.empty() && g_imeCommittedEchoToIgnore.front() == typed)
            {
                g_imeCommittedEchoToIgnore.erase(g_imeCommittedEchoToIgnore.begin());
            }
            else
            {
                AppendCaptainNameText(&typed, 1);
            }
        }
        return 0;
    case WM_IME_NOTIFY:
    case WM_IME_REQUEST:
    case WM_IME_KEYDOWN:
    case WM_IME_KEYUP:
        if (g_game.flow == GameFlow::CaptainName)
        {
            return DefWindowProc(hwnd, message, wParam, lParam);
        }
        CloseGameIme(hwnd);
        return 0;
    case WM_SYSCHAR:
        CloseGameIme(hwnd);
        return 0;
    case WM_UNICHAR:
        if (wParam == UNICODE_NOCHAR) return TRUE;
        if (g_game.flow == GameFlow::CaptainName)
        {
            if (wParam <= 0xffffu)
            {
                const wchar_t value = static_cast<wchar_t>(wParam);
                AppendCaptainNameText(&value, 1);
            }
            else if (wParam <= 0x10ffffu)
            {
                const uint32_t codepoint = static_cast<uint32_t>(wParam) - 0x10000u;
                const wchar_t pair[2]{
                    static_cast<wchar_t>(0xD800u + (codepoint >> 10u)),
                    static_cast<wchar_t>(0xDC00u + (codepoint & 0x3ffu))};
                AppendCaptainNameText(pair, 2);
            }
            return 0;
        }
        return 0;
    case WM_SIZE:
        LayoutCaptainNameEdit(hwnd);
        if (wParam != SIZE_MINIMIZED) ResizeSwapChain("WM_SIZE");
        return 0;
    case WM_DPICHANGED:
    {
        // Per-monitor-v2 processes receive physical-pixel coordinates. Apply
        // Windows' suggested rectangle so the swap chain, mouse input and
        // screen-capture bounds continue to describe the same pixels.
        const RECT* suggested = reinterpret_cast<const RECT*>(lParam);
        if (suggested)
        {
            SetWindowPos(
                hwnd,
                nullptr,
                suggested->left,
                suggested->top,
                suggested->right - suggested->left,
                suggested->bottom - suggested->top,
                SWP_NOACTIVATE | SWP_NOZORDER);
        }
        ApplyBorderlessFullscreenWindow(hwnd, GetActiveWindow() == hwnd);
        ResizeSwapChain("WM_DPICHANGED");
        return 0;
    }
    case WM_DISPLAYCHANGE:
        ApplyBorderlessFullscreenWindow(hwnd, GetActiveWindow() == hwnd);
        ResizeSwapChain("WM_DISPLAYCHANGE");
        return 0;
    case WM_LBUTTONDOWN:
    {
        if (g_goldenwakeWalkLab.enabled) { CaptureMouse(hwnd,true); return 0; }
        if (g_townVisualLab.enabled)
        {
            const int notice = TownNoticeAtClientPoint(GET_X_LPARAM(lParam),GET_Y_LPARAM(lParam));
            if (notice >= 0 && (notice == 7 || TownNoticeAvailable(notice)))
            {
                g_townNoticeInteraction.selected = notice;
                g_townNoticeInteraction.focused = true;
            }
            return 0;
        }
        const HudPoint clickPoint = MouseToHudPoint(lParam);
        const bool musicPlayerInteraction = g_game.flow != GameFlow::Playing && MenuMusicPlayerHit(clickPoint);
        const bool clickingUi = g_game.flow != GameFlow::Playing ||
            g_game.narrative.open || g_game.questBoard.open || g_game.pauseMenuOpen || g_game.shopOpen ||
            g_game.lootContainerOpen || g_game.inventoryOpen || g_game.saveMenuOpen ||
            g_game.debugPanelOpen;
        if (clickingUi && !musicPlayerInteraction)
        {
            PlayUiSfx(UiSfxCue::Click);
        }
        if (g_game.flow == GameFlow::Playing && g_game.narrative.open)
        {
            const HudPoint point = MouseToHudPoint(lParam);
            for (int i = 0; i < g_game.narrative.optionCount; ++i)
            {
                if (HitRect(point, 0.218f, 0.758f + static_cast<float>(i) * 0.054f, 0.564f, 0.044f))
                {
                    SelectNarrativeOption(i);
                    break;
                }
            }
            SetWindowTitle();
            return 0;
        }
        if (g_game.flow == GameFlow::Playing && g_game.questBoard.open)
        {
            HandleQuestBoardClick(clickPoint);
            SetWindowTitle();
            return 0;
        }

        g_game.playerNormalAttackHeld = true;
        if (HandleMenuMusicControlClick(MouseToHudPoint(lParam)))
        {
            return 0;
        }
        if (g_game.flow != GameFlow::Playing && MenuMusicPlayerHit(MouseToHudPoint(lParam)))
        {
            BeginMenuMusicPointer(hwnd, MouseToHudPoint(lParam));
            return 0;
        }
        if (g_game.pauseMenuOpen)
        {
            HandlePauseMenuClick(hwnd, MouseToHudPoint(lParam));
            SetWindowTitle();
            return 0;
        }

        if (g_game.debugPanelOpen)
        {
            HandleDebugPanelClick(MouseToHudPoint(lParam));
        }
        else if (g_game.flow != GameFlow::Playing)
        {
            HandleFlowClick(MouseToHudPoint(lParam));
        }
        else if (g_game.shopOpen)
        {
            HandleShopClick(MouseToHudPoint(lParam));
        }
        else if (g_game.lootContainerOpen)
        {
            PirateLootInputOriginalCpu::HandleClick(MouseToHudPoint(lParam));
        }
        else if (g_game.inventoryOpen)
        {
            const HudPoint point = MouseToHudPoint(lParam);
            if (BeginWorldMapDrag(hwnd, point))
            {
                return 0;
            }
            HandleInventoryClick(point);
        }
        else
        {
            OriginalGameplayCombatPointerCpu::NormalPress(g_game.mouseCaptured,[&]{CaptureMouse(hwnd,true);});
        }
        SetWindowTitle();
        return 0;
    }
    case WM_LBUTTONUP:
        g_game.playerNormalAttackHeld = false;
        if (EndWorldMapDrag(MouseToHudPoint(lParam)))
        {
            SetWindowTitle();
            return 0;
        }
        if (g_debugWeatherSliderDrag >= 0)
        {
            SetDebugWeatherSliderFromPoint(g_debugWeatherSliderDrag, MouseToHudPoint(lParam));
            g_debugWeatherSliderDrag = -1;
            ReleaseCapture();
            return 0;
        }
        OriginalGameplayCombatPointerCpu::NormalRelease();
        if (EndMenuMusicPointer(MouseToHudPoint(lParam)))
        {
            return 0;
        }

        if (g_game.flow == GameFlow::Playing && g_game.inventoryDragging)
        {
            UpdateInventoryDrag(MouseToHudPoint(lParam));
            if (g_game.inventoryDragging && g_game.inventoryDragMoved)
            {
                EndInventoryDrag();
            }
            else if (g_game.inventoryDragging)
            {
                g_game.inventoryDragging = false;
                g_game.inventoryClickCarry = true;
                UpdateInventoryDrag(MouseToHudPoint(lParam));
            }
            if (GetCapture() == hwnd) ReleaseCapture();
            SetWindowTitle();
            return 0;
        }
        if (g_game.flow == GameFlow::Playing && (g_game.shopDragging || g_game.shopDragPending))
        {
            if (g_game.shopDragging) EndShopDrag();
            else ClearShopDragState();
            ReleaseCapture();
            SetWindowTitle();
            return 0;
        }
        return 0;
    case WM_MBUTTONDOWN:

        return DefWindowProc(hwnd, message, wParam, lParam);
    case WM_MBUTTONUP:

        return DefWindowProc(hwnd, message, wParam, lParam);
    case WM_RBUTTONDOWN:
        if (g_game.flow == GameFlow::Playing && (g_game.narrative.open || g_game.questBoard.open))
        {
            return 0;
        }

        g_game.playerSpecialHeld = true;

        if (g_game.flow == GameFlow::Playing && g_game.inventoryOpen && g_game.inventoryTab == kInventoryTabItems)
        {
            CancelInventoryDrag();
            OpenInventoryContextMenu(MouseToHudPoint(lParam));
            SetWindowTitle();
            return 0;
        }
        if (g_game.flow == GameFlow::Playing && IsInventoryChartTabOpen())
        {
            g_game.mapHasSelection = false;
            ReleaseCapture();
            LogMessage(L"Chart selection cleared.");
        }
        else if ((g_game.flow == GameFlow::Playing) && (!g_game.narrative.open) && (!g_game.pauseMenuOpen) && (!g_game.shopOpen) && (!g_game.lootContainerOpen) && (!g_game.inventoryOpen) && (!g_game.saveMenuOpen))
        {
            OriginalGameplayCombatPointerCpu::SpecialPress(g_game.mouseCaptured,[&]{CaptureMouse(hwnd,true);});
        }
        SetWindowTitle();
        return 0;
    case WM_RBUTTONUP:
        g_game.playerSpecialHeld = false;

        if (g_game.flow == GameFlow::Playing)
        {
            OriginalGameplayCombatPointerCpu::SpecialRelease();
            return 0;
        }
        return DefWindowProc(hwnd, message, wParam, lParam);
    case WM_SYSKEYDOWN:
        // F10 is delivered as a system key even without Alt. Route that one
        // key through game input; preserve normal Windows Alt shortcuts.
        if (wParam != VK_F10 || (static_cast<uintptr_t>(lParam) & (uintptr_t{1} << 29u)) != 0)
            return DefWindowProc(hwnd, message, wParam, lParam);
        [[fallthrough]];
    case WM_KEYDOWN:
    {
        const bool keyWasDown = wParam < std::size(g_game.keys) && g_game.keys[wParam];
        const bool keyMessageRepeated =
            (static_cast<uintptr_t>(lParam) & (uintptr_t{1} << 30u)) != 0;
        const CharacterInstanceLabInputTrace characterLabInput(wParam,keyWasDown,keyMessageRepeated);
        SetGameKey(wParam, true);
        if (g_windLabEnabled && g_navalTestActive && g_game.flow == GameFlow::Playing &&
            (wParam == VK_ESCAPE || (wParam >= VK_F5 && wParam <= VK_F10)))
        {
            // Always consume reserved keys, including auto-repeat. Otherwise
            // holding F8 could fall through to the normal encounter shortcut.
            if (!keyWasDown && !keyMessageRepeated)
            {
                if (wParam == VK_ESCAPE) DestroyWindow(hwnd);
                else if (wParam == VK_F5) ToggleWindLabView();
                else if (wParam <= VK_F8) SetWindLabCase(static_cast<int>(wParam - VK_F6));
                else if (wParam == VK_F9)
                {
                    g_game.debugWindVisualsEnabled = !g_game.debugWindVisualsEnabled;
                    ResetWindVisualRuntime(g_game.timeSeconds);
                }
                else g_game.debugWindVisualAnimationPaused = !g_game.debugWindVisualAnimationPaused;
            }
            return 0;
        }
        if (PolygonInstanceLabEnabled() &&
            (g_game.actionTestArena || g_game.flow == GameFlow::MainMenu) &&
            (wParam == VK_F4 || wParam == VK_F9 || wParam == VK_F11 || wParam == VK_F12))
        {
            if (!keyMessageRepeated)
            {
                if (wParam == VK_F12)
                {
                    if (g_game.actionTestArena)
                    {
                        ResetPolygonArenaBodyPoses();
                        g_arenaCharacterPoseBlend = {};
                        g_game.actionTestArena = false;
                        g_game.pauseMenuOpen = false;
                        g_game.flow = GameFlow::MainMenu;
                    }
                    else
                    {
                        g_polygonInstanceLabFault = 0;
                        g_polygonInstanceLabEquipment = 1;
                        StartCharacterInstanceLab(20260921u);
                        g_polygonArenaSelection = 1;
                    }
                    ResetGameKeys();
                    CaptureMouse(hwnd,false);
                }
                else if (g_game.actionTestArena)
                {
                    if (wParam == VK_F4)
                        g_polygonInstanceLabEquipment = (g_polygonInstanceLabEquipment+1)%3;
                    else if (wParam == VK_F9)
                    {
                        g_game.actionDebugPaused = !g_game.actionDebugPaused;
                        g_game.actionDebugStepRequested = false;
                    }
                    else
                    {
                        g_polygonInstanceLabFault = (g_polygonInstanceLabFault+1)%3;
                        g_polygonArenaSelection = 1;
                        ResetPolygonArenaBodyPoses();
                    }
                    LogMessage(L"CHARACTER LAB: F4 equipment; F9 pause; F11 resource fault; F12 leave/reenter.");
                }
                SetWindowTitle();
            }
            return 0;
        }
        if (g_townWorldLightLab.enabled)
        {
            if (!keyWasDown && !keyMessageRepeated)
            {
                if (wParam=='6' || wParam=='N') g_townVisualLab.night=!g_townVisualLab.night;
                if (wParam=='7') g_game.debugFireBloomEnabled=!g_game.debugFireBloomEnabled;
                if (wParam=='8' || wParam=='L') g_townLighting.effectsEnabled=!g_townLighting.effectsEnabled;
                if (wParam=='K')
                {
                    g_game.debugSceneShadowsEnabled=!g_game.debugSceneShadowsEnabled;
                    LogMessage(g_game.debugSceneShadowsEnabled
                        ? L"Town model diagnostic: directional shadows on."
                        : L"Town model diagnostic: directional shadows off (not an acceptance setting).");
                }
                if (wParam==VK_ESCAPE) DestroyWindow(hwnd);
            }
            return 0;
        }
        if (g_goldenwakeWalkLab.enabled)
        {
            if (!keyWasDown && !keyMessageRepeated)
            {
                if (wParam>='1' && wParam<='5') GoldenwakeLabCheckpoint(static_cast<size_t>(wParam-'1'));
                if (wParam==VK_OEM_4) GoldenwakeLabCheckpoint((g_goldenwakeWalkLab.checkpoint+g_goldenwakeWalkLab.checkpoints.size()-1)%g_goldenwakeWalkLab.checkpoints.size());
                if (wParam==VK_OEM_6) GoldenwakeLabCheckpoint(g_goldenwakeWalkLab.checkpoint+1);
                if (wParam=='R') GoldenwakeLabCheckpoint(g_goldenwakeWalkLab.checkpoint);
                if (wParam==VK_TAB) CaptureMouse(hwnd,!g_game.mouseCaptured);
                if (wParam==VK_ESCAPE) DestroyWindow(hwnd);
            }
            return 0;
        }
        if (g_townVisualLab.enabled)
        {
            if (!keyWasDown && !keyMessageRepeated)
            {
                if (wParam == '9') g_gameLanguage = static_cast<GameLanguage>((static_cast<int>(g_gameLanguage) + 1) % 3);
                if (g_townVisualLab.view == 3)
                {
                    int& selected = g_townNoticeInteraction.selected;
                    if (wParam == VK_LEFT) selected = (selected + 7) % 8;
                    if (wParam == VK_RIGHT) selected = (selected + 1) % 8;
                    if (wParam == VK_UP || wParam == VK_DOWN) selected = (selected + 4) % 8;
                    if (wParam == VK_ESCAPE && g_townNoticeInteraction.focused)
                    { g_townNoticeInteraction.focused = false; return 0; }
                    if (wParam == '0') g_townNoticeInteraction.focused = !g_townNoticeInteraction.focused;
                    if (wParam == 'E' || wParam == VK_RETURN)
                    {
                        if (g_townNoticeInteraction.focused) TakeTownNotice();
                        else if (selected == 7 || TownNoticeAvailable(selected)) g_townNoticeInteraction.focused = true;
                    }
                }
                if (wParam >= '1' && wParam <= '5') g_townVisualLab.view = static_cast<int>(wParam - '1');
                if (wParam == 'N' || wParam == '6') g_townVisualLab.night = !g_townVisualLab.night;
                if (wParam == '7') g_game.debugFireBloomEnabled = !g_game.debugFireBloomEnabled;
                if (wParam == 'L' || wParam == '8') g_townLighting.effectsEnabled = !g_townLighting.effectsEnabled;
                if (wParam == VK_ESCAPE) DestroyWindow(hwnd);
            }
            return 0;
        }
        if (wParam == 'E') g_game.playerInteractPhysicalHeld = true;
        if (wParam == VK_SPACE) g_game.playerJumpPhysicalHeld = true;
        const bool keyboardUi = g_game.flow != GameFlow::Playing ||
            g_game.narrative.open || g_game.questBoard.open || g_game.pauseMenuOpen || g_game.shopOpen ||
            g_game.lootContainerOpen || g_game.inventoryOpen || g_game.saveMenuOpen ||
            g_game.debugPanelOpen;
        if (g_townGameplayTestActive && g_game.flow == GameFlow::Playing && !keyboardUi &&
            !g_game.keys[VK_CONTROL] && !g_game.keys[VK_SHIFT] && !g_game.keys[VK_MENU])
        {
            if (wParam == VK_PRIOR && TownReflectionOrder::CanToggle())
            {
                if (!keyWasDown && !keyMessageRepeated)
                    TownReflectionOrder::desired = !TownReflectionOrder::desired;
                return 0;
            }
            if (wParam == VK_NEXT && TownGwalkStaticVertex::CanToggle())
            {
                if (!keyWasDown && !keyMessageRepeated)
                    TownGwalkStaticVertex::runtimeDesired = !TownGwalkStaticVertex::runtimeDesired;
                return 0;
            }
            if (wParam == VK_HOME)
            {
                if (!keyWasDown && !keyMessageRepeated)
                    g_townGameplayTestHudDetails = !g_townGameplayTestHudDetails;
                return 0;
            }
            if (wParam == VK_END && TownStaticVertex::CanToggle())
            {
                if (!keyWasDown && !keyMessageRepeated)
                    TownStaticVertex::runtimeDesired = !TownStaticVertex::runtimeDesired;
                return 0;
            }
            if (wParam == VK_DELETE && TownShadowXYCull::CanToggle())
            {
                if (!keyWasDown && !keyMessageRepeated)
                    TownShadowXYCull::runtimeDesired = !TownShadowXYCull::runtimeDesired;
                return 0;
            }
            if (wParam == VK_F3 && TownShadowPositionCapture::requested)
            {
                if (!keyWasDown && !keyMessageRepeated) TownShadowPositionCapture::RequestArm();
                return 0;
            }
            if (wParam == VK_F3 && TownShadowXYCull::captureRequested)
            {
                if (!keyWasDown && !keyMessageRepeated) TownShadowXYCapture::RequestArm();
                return 0;
            }
            if (wParam == VK_F3 && TownReflectionDefer::captureRequested)
            {
                if (!keyWasDown && !keyMessageRepeated) TownReflectionDeferCapture::RequestArm();
                return 0;
            }
            if (wParam == VK_INSERT && TownSceneResolution::CanToggle())
            {
                if (!keyWasDown && !keyMessageRepeated)
                    TownSceneResolution::ToggleRequest();
                return 0;
            }
        }
        if (!keyboardUi && IsShipBattleActive() && wParam == VK_F10 &&
            !g_game.keys[VK_CONTROL] && !g_game.keys[VK_SHIFT])
        {
            if (!keyWasDown && !keyMessageRepeated)
            {
                g_game.navalHudHidden = !g_game.navalHudHidden;
                if (g_game.navalHudHidden && g_navalWheel.open)
                    CloseNavalCommandWheel(false, false);
            }
            return 0;
        }
        if ((!keyboardUi) && (!keyWasDown) && (!keyMessageRepeated) && (wParam == VK_F11) && (g_game.keys[VK_CONTROL]))
        {
            if (g_game.keys[VK_SHIFT] && g_townPreview.enabled)
            {
                g_townLighting.effectsEnabled = !g_townLighting.effectsEnabled;
                LogMessage(g_townLighting.effectsEnabled
                    ? L"Tavern lighting and roof shelter ON."
                    : L"Tavern lighting and roof shelter OFF (A/B). Geometry stays visible.");
            }
            else ToggleTownAssetPreview();
            return 0;
        }
        // Use the message transition and message-queue modifier state, not
        // the realtime key cache, which may already contain this press.
        if (!keyWasDown && keyboardUi)
        {
            if (wParam == VK_ESCAPE)
            {
                PlayUiSfx(UiSfxCue::Back);
            }
            else if (wParam == VK_RETURN ||
                (wParam == VK_SPACE && g_game.flow != GameFlow::CaptainName))
            {
                PlayUiSfx(UiSfxCue::Confirm);
            }
        }
        if (g_game.flow != GameFlow::CaptainName &&
            (wParam == VK_SHIFT || wParam == VK_LSHIFT || wParam == VK_RSHIFT))
        {
            DisableGameIme(hwnd);
        }
        if (wParam == VK_F1)
        {
            ToggleDebugPanel(hwnd);
            ResetGameKeys();
            SetWindowTitle();
            return 0;
        }
        if (wParam == VK_F2)
        {
            ToggleDebugFpsOverlay();
            ResetGameKeys();
            SetWindowTitle();
            return 0;
        }


        if (g_game.actionTestArena && wParam==VK_F6 &&
            !g_game.inventoryOpen && !g_game.pauseMenuOpen)
        {
            if (!keyMessageRepeated) CycleArenaCharacterBody();
            SetWindowTitle();
            return 0;
        }
        // Arena controls have priority over the general F1 debug workbench.
        // Otherwise P/O/K/F8/[ ] are consumed as weather/item debug commands
        // whenever the Action Lab panel is visible.
        if (HandleActionArenaHotkey(hwnd, wParam, keyMessageRepeated))
        {
            SetActionArenaHotkeyPhysicalHeld(wParam, true);
            SetWindowTitle();
            return 0;
        }
        // Explicit pipeline diagnosis owns F3, even while waiting/out of scope.


        if (TownPipelineStatistics::requested && wParam == VK_F3)
        {
            if (!keyWasDown && !keyMessageRepeated) TownPipelineStatistics::RequestArm();
            return 0; // Do not trigger cloud capture or collision-debug toggles.
        }
        // Validation F3 precedes the panel's collision-debug shortcut too.

        if (HandleDebugPanelKey(wParam))
        {
            ResetGameKeys();
            SetWindowTitle();
            return 0;
        }

        if (g_game.questBoard.open)
        {
            PirateQuestBoardInputOriginalCpu::Key(static_cast<unsigned>(wParam),keyMessageRepeated);
            return 0;
        }
        if (g_game.narrative.open)
        {
            if (wParam == VK_ESCAPE)
            {
                CloseNarrative(true);
            }
            else if (wParam == VK_UP || wParam == 'W')
            {
                MoveNarrativeSelection(-1);
            }
            else if (wParam == VK_DOWN || wParam == 'S')
            {
                MoveNarrativeSelection(1);
            }
            else if (!keyMessageRepeated && wParam >= '1' && wParam <= '3')
            {
                SelectNarrativeOption(static_cast<int>(wParam - '1'));
            }
            else if (!keyMessageRepeated &&
                g_game.narrative.confirmationInputArmed &&
                (wParam == VK_RETURN || wParam == VK_SPACE || wParam == 'E'))
            {
                g_game.narrative.confirmationInputArmed = false;
                SelectNarrativeOption(g_game.narrative.selection);
            }
            ResetGameKeys();
            SetWindowTitle();
            return 0;
        }
        if (g_game.pauseMenuOpen)
        {
            PirateMenuInputOriginalCpu::PauseKey(hwnd,unsigned(wParam));
            return 0;
        }
        if (PirateVoyage::runtime.showGameOver)
        {
            if (wParam == VK_RETURN || wParam == VK_ESCAPE) PirateVoyage::runtime.showGameOver = false;
            ResetGameKeys();
            return 0;
        }
        if (g_game.flow != GameFlow::Playing)
        {
            if (g_game.flow == GameFlow::NavalTestSetup)
            {
                OriginalNavalSetupInputHost85dvCpu host;
                (void)PirateNavalSetupInputOriginal85dvCpu::Key(host,unsigned(wParam),keyMessageRepeated);
                return 0;
            }
            if (CharacterBookPageTurnActive())
            {
                return 0;
            }
            if (CharacterBookPageIndex(g_game.flow) >= 0)
            {
                OriginalCharacterBookInputHost83d game;game.window=hwnd;
                PirateCharacterBookInputOriginalCpu::Key(game,static_cast<unsigned>(wParam));
            }
            else if (wParam == 'E' && g_game.flow == GameFlow::MainMenu)
            {
                g_game.flow = GameFlow::NavalTestSetup;
            }
            else if (kShowTownTestMenuEntry && wParam == 'G' && g_game.flow == GameFlow::MainMenu)
            {
                BeginDeferredLaunch(DeferredLaunchKind::TownTest);
            }
            else if (wParam == 'L' && !keyMessageRepeated && g_game.flow == GameFlow::MainMenu)
            {
                BeginDeferredLaunch(DeferredLaunchKind::ColossusTest);
            }
            return 0;
        }
        if (HandleOriginalNavalChoiceKeyCpu(static_cast<unsigned>(wParam)))
        {
            SetWindowTitle();
            return 0;
        }
        // Town-only diagnostic A/B; never move the player or write settings.
        if (wParam == 'B' && !keyboardUi && g_game.keys[VK_CONTROL] && g_game.keys[VK_SHIFT] &&
            !g_game.keys[VK_MENU] && TownQualityAppliesToCurrentGoldenwake() && !g_game.pauseMenuOpen)
        {
            if (!keyWasDown && !keyMessageRepeated)
                TownBakedLighting::mode=TownBakedLighting::mode==0?1:0;
            return 0;
        }
        if (wParam == 'M' && !keyboardUi && g_game.keys[VK_CONTROL] && g_game.keys[VK_SHIFT] &&
            !g_game.keys[VK_MENU] && g_townGameplayTestActive && !g_game.pauseMenuOpen)
        {
            if (!keyWasDown && !keyMessageRepeated) TownBakedLighting::mode=TownBakedLighting::mode==2?1:2;
            return 0;
        }
        if (wParam == 'G' && !keyboardUi &&
            g_game.keys[VK_CONTROL] && g_game.keys[VK_SHIFT] && !g_game.keys[VK_MENU] &&
            TownQualityAppliesToCurrentGoldenwake() && !g_game.pauseMenuOpen)
        {
            // Consume repeats too, so holding the shortcut cannot issue a crew order.
            if (!keyWasDown && !keyMessageRepeated)
                WaterOccludedPixel::requested = !WaterOccludedPixel::requested;
            return 0;
        }
        if (g_directGameplaySession && g_directDiagnosticViews && !keyboardUi &&
            (wParam == VK_F4 || wParam == VK_F6 || wParam == VK_F7 || wParam == VK_F8 || wParam == VK_F11))
        {
            if (!keyWasDown && !keyMessageRepeated)
            {
                if (wParam == VK_F4) StepTownGameplayTestCheckpoint((GetKeyState(VK_SHIFT) & 0x8000) != 0);
                else if (wParam == VK_F8) PlaceTownGameplayTestAtEntry();
                else if (wParam == VK_F11)
                {
                    g_game.camera.yaw = std::remainder(g_game.camera.yaw + XM_PIDIV2, XM_2PI);
                    g_game.captainYaw = g_game.camera.yaw;
                }
                else g_game.gameTimeSeconds = (wParam == VK_F6 ? 12.f : 22.f)*3600.f;
                SetWindowTitle();
            }
            return 0;
        }
        if (g_townGameplayTestActive && (wParam == VK_F4 || wParam == VK_F6 || wParam == VK_F7 || wParam == VK_F8 || wParam == VK_F9 || wParam == VK_F10 || wParam == VK_F11 || wParam == VK_F12))
        {
            if (!keyWasDown && !keyMessageRepeated)
            {
                if (wParam == VK_F4) StepTownGameplayTestCheckpoint((GetKeyState(VK_SHIFT) & 0x8000) != 0);
                else if (wParam == VK_F10)
                {
                    constexpr float levels[] = {1.0f, 3.5f, 8.0f, 16.0f, 24.0f, 32.0f, 64.0f, 96.0f, 128.0f};
                    const float current = TownNightIndirectGain();
                    g_townGameplayTestNightGain = levels[0];
                    for (float level : levels) if (level > current + 0.01f) { g_townGameplayTestNightGain = level; break; }
                }
                else if (wParam == VK_F12)
                {
                    if (!TownGraphicsSettings::CanEdit()) return 0;
                    if (g_townFormalPerformanceValidation || TownShadowEnvironmentQuality() < 0)
                    {
                        g_game.townQuality = (TownShadowRequestedQuality() + 1) % 3;
                        g_townGameplayTestShadowQuality = -1;
                        TownGraphicsSettings::Save();
                    }
                    else g_townGameplayTestShadowQuality = (TownShadowRequestedQuality() + 1) % 3;
                }
                else if (wParam == VK_F11)
                {
                    g_townGameplayTestAutoWalk = false;
                    g_game.camera.yaw = std::remainder(g_game.camera.yaw + XM_PIDIV2, XM_2PI);
                    g_game.captainYaw = g_game.camera.yaw;
                }
                else if (wParam == VK_F9) g_townGameplayTestAutoWalk = !g_townGameplayTestAutoWalk;
                else if (wParam == VK_F8) PlaceTownGameplayTestAtEntry();
                else g_townGameplayTestClock = (wParam == VK_F6 ? 12.f : 22.f)*3600.f;
                g_game.gameTimeSeconds = g_townGameplayTestClock;
                WriteTownGameplayTestStatus();
            }
            return 0;
        }
        if (wParam == VK_F7 && g_game.actionTestArena)
        {
            ResetCharacterInstanceLab();
        }
        else if (wParam == VK_F8 && g_game.mode == PlayerMode::ShipSteering && !IsShipBattleActive())
        {
            ShipEncounterSpec debugEncounter;
            debugEncounter.seed = g_game.worldSeed ^ 0x51B47E2Du;
            debugEncounter.tier = std::clamp(TierFromGrid(g_game.mapShipX, g_game.mapShipZ), 1, 4);
            debugEncounter.enemyCount = debugEncounter.tier >= 3 ? 2 : 1;
            debugEncounter.forced = true;
            BeginShipEncounter(debugEncounter);
        }
        else if (wParam == 'H' && g_game.actionTestArena && !keyWasDown)
        {
            if ((GetKeyState(VK_SHIFT) & 0x8000) != 0)
            {
                // Deterministic death-pose regression control. Normal gameplay
                // still reaches this state exclusively through DamagePlayer.
                ClearPlayerMeleeAction();
                g_game.playerHealth = 0;
                g_game.playerHitReactionTimer = g_game.playerHitReactionDuration;
                g_game.playerDeathAnimTimer = 0.0f;
                LogMessage(L"Action test lethal hit.");
            }
            else
            {
                const XMFLOAT3 forward = ShipForward(g_game.captainYaw);
                DamagePlayer(
                    8,
                    {g_game.captainPosition.x + forward.x,
                        g_game.captainPosition.y,
                        g_game.captainPosition.z + forward.z},
                    0.0f,
                    true);
            }
        }
        else if (wParam == VK_ESCAPE)
        {
            if (g_game.lootContainerOpen)
            {
                CloseLootContainer(true);
            }
            else if (g_game.shopOpen)
            {
                CloseShop(true);
            }
            else if (g_game.inventoryOpen)
            {
                CloseInventoryFromUi(hwnd);
            }
            else
            {
                OpenPauseMenu(hwnd);
            }
        }
        else if (wParam == 'I')
        {
            PirateInventoryInputOriginalCpu::ToggleNormal({hwnd,g_renderer.width,g_renderer.height},
                [&](bool recapture){CaptureMouse(hwnd,recapture&&ShouldCaptureMouseForGameplay());});
        }
        else if (g_game.shopOpen)
        {
            if (wParam == 'R' && g_game.shopDragging) RotateShopDrag();
        }
        else if (g_game.inventoryOpen)
        {
            PirateInventoryInputOriginalCpu::HandleKeyboard(unsigned(wParam),keyMessageRepeated,
                (GetKeyState(VK_SHIFT)&0x8000)!=0,[](int){return true;});
        }
        else if (wParam >= '1' && wParam <= '9' &&
            static_cast<int>(wParam - '1') < PlayerHeldItemSlotCount() && IsWalkMode())
        {
            SelectHeldSlotWithLog(static_cast<int>(wParam - '1'));
        }
        else if (wParam == 'M' && !g_game.actionTestArena)
        {
            PirateInventoryChartInputOriginalCpu::OpenNormal(NormalChartInputHostCpu(),[&](bool capture){CaptureMouse(hwnd,capture);});
        }
        else if (wParam == 'V')
        {
            if (g_game.mode == PlayerMode::ShipSteering)
            {
                g_game.shipTopDownCamera = !g_game.shipTopDownCamera;
                g_game.cameraDesiredInitialized = false;
                LogMessage(g_game.shipTopDownCamera ? L"Top-down sailing camera." : L"Sailing chase camera.");
            }
            else if (IsWalkMode())
            {
                g_game.firstPerson = !g_game.firstPerson;
                LogMessage(g_game.firstPerson ? L"First person camera." : L"Third person camera.");
            }
        }
        else if (wParam == 'C')
        {
            ToggleCrewFollowMode();
        }
        else if (wParam == 'X')
        {
            CycleCrewCommandSquad();
        }
        else if (wParam == 'G')
        {
            SetCrewGuardZoneHere();
        }
        else if (wParam == 'J')
        {
            OrderCrewBoarding();
        }
        else if (wParam == 'Q' && (IsWalkMode() || (IsShipBattleActive() && g_game.mode == PlayerMode::ShipSteering)))
        {
            if (!keyWasDown)
            {
                TryUsePlayerGrapple();
            }
        }
        else if (wParam == VK_F3)
        {
            g_game.debugCollision = !g_game.debugCollision;
            LogMessage(g_game.debugCollision ? L"Collision debug on." : L"Collision debug off.");
        }
        else if (wParam == VK_TAB)
        {
            if (g_game.mode == PlayerMode::ShipSteering)
            {
                EnterDeckWalk();
            }
            else if (IsShipBattleActive() && IsWorldDeckWalk())
            {
                EnterShipSteering();
            }
        }
        else if (wParam == 'E')
        {
            if (!keyMessageRepeated)
            {
                PressSelectedWalkInteraction();
            }
        }
        else if (wParam == 'R' && IsShipBattleActive())
        {
            if (!keyWasDown)
            {
                LogMessage(L"Cannon crew handles reloads.");
            }
        }
        else if (wParam == 'T')
        {
            if (!IsWalkMode() && !IsShipBattleActive()) TryTrain();
        }
        else if (wParam == 'H')
        {
            if (!IsWalkMode())
            {
                TryRepair();
            }
        }
        else if (wParam == 'Z' && IsShipBattleActive())
        {
            if (!keyWasDown)
            {
                CycleFireDoctrine();
            }
        }
        else if (wParam == 'F')
        {
            if (IsShipBattleActive())
            {
                if (!keyWasDown)
                {
                    ToggleHoldFire();
                }
            }
            else if (!IsWalkMode())
            {
                TryUse();
            }
        }
        else if (wParam == VK_SPACE && !keyMessageRepeated)
        {
            // Space is a one-shot action. Use the message transition bit,
            // rather than the cached key state, because real-time physical-key
            // reconciliation may already observe the press before WM_KEYDOWN.
            TryPlayerJump();
        }
        else if ((wParam == VK_CONTROL || wParam == VK_LCONTROL || wParam == VK_RCONTROL) && !keyWasDown)
        {
            RequestPlayerDodge();
        }
        SetWindowTitle();
        return 0;
    }
    case WM_SYSKEYUP:
        if (wParam != VK_F10 || (static_cast<uintptr_t>(lParam) & (uintptr_t{1} << 29u)) != 0)
            return DefWindowProc(hwnd, message, wParam, lParam);
        [[fallthrough]];
    case WM_KEYUP:
        SetGameKey(wParam, false);
        SetActionArenaHotkeyPhysicalHeld(wParam, false);
        PirateQuestBoardInputOriginalCpu::Release(static_cast<unsigned>(wParam));
        if (g_game.narrative.open &&
            (wParam == 'E' || wParam == VK_SPACE || wParam == VK_RETURN))
        {
            g_game.narrative.confirmationInputArmed = true;
        }
        if (wParam == 'E')
        {
            g_game.playerInteractPhysicalHeld = false;
            ReleaseSailHoldInteraction();
        }
        if (wParam == VK_SPACE) g_game.playerJumpPhysicalHeld = false;
        if (wParam == 'Q' &&
            g_game.flow == GameFlow::Playing &&
            (IsWalkMode() || (IsShipBattleActive() && g_game.mode == PlayerMode::ShipSteering)) &&
            (g_game.playerGrappleActive || g_game.playerGrappleFiring))
        {
            ReleasePlayerGrapple();
            SetWindowTitle();
            return 0;
        }
        return 0;
    case WM_MOUSEWHEEL:
        if (PlayerCannonActive()) return 0;
        if (g_game.questBoard.open)
        {
            PirateQuestBoardInputOriginalCpu::Wheel(GET_WHEEL_DELTA_WPARAM(wParam));
            return 0;
        }
        if (g_game.debugPanelOpen)
        {
            const float wheelSteps = static_cast<float>(GET_WHEEL_DELTA_WPARAM(wParam)) / static_cast<float>(WHEEL_DELTA);
            g_game.debugPanelScroll = std::clamp(g_game.debugPanelScroll - wheelSteps * 0.090f, 0.0f, 0.76f);
            return 0;
        }

        if (ZoomWorldMapAtPoint(
                ScreenMouseToHudPoint(hwnd, lParam),
                GET_WHEEL_DELTA_WPARAM(wParam)))
        {
            SetWindowTitle();
            return 0;
        }
        if (g_game.mode == PlayerMode::ShipSteering && ShouldCaptureMouseForGameplay() &&
            !g_game.lootContainerOpen && !g_game.arrivalTransitionActive && !PirateControlledCreature::OwnsPlayer())
        {
            const float wheelSteps=static_cast<float>(GET_WHEEL_DELTA_WPARAM(wParam))/static_cast<float>(WHEEL_DELTA);
            if (g_game.shipTopDownCamera)
            {
                g_game.shipTopDownCameraDistance = std::clamp(g_game.shipTopDownCameraDistance - wheelSteps * 4.0f, 16.0f, 86.0f);
                g_game.cameraDesiredInitialized = false;
            }
            else if (OwnShipIsWarship())
                g_game.warshipChaseCameraDistance=std::clamp(g_game.warshipChaseCameraDistance-wheelSteps*1.5f,18.0f,36.0f);
            else
                g_game.shipChaseZoom=PirateCameraZoom::WheelScale(g_game.shipChaseZoom, wheelSteps, 0.65f, 3.0f);
            SetWindowTitle();
            return 0;
        }
        if ((g_game.flow == GameFlow::Playing) && (IsWalkMode()) && (!g_game.shopOpen) && (!g_game.narrative.open) && (!g_game.inventoryOpen) && (!g_game.pauseMenuOpen) && (!g_game.saveMenuOpen))
        {
            const int delta = GET_WHEEL_DELTA_WPARAM(wParam);
            CycleHeldSlotWithLog(delta > 0 ? -1 : 1);
            SetWindowTitle();
            return 0;
        }
        return DefWindowProc(hwnd, message, wParam, lParam);
    case WM_MOUSEMOVE:
        if (g_menuMusicDragging)
        {
            UpdateMenuMusicPointer(hwnd, MouseToHudPoint(lParam));
            return 0;
        }
        if (g_worldMapDragging)
        {
            UpdateWorldMapDrag(MouseToHudPoint(lParam));
            return 0;
        }
        if (g_debugWeatherSliderDrag >= 0)
        {
            SetDebugWeatherSliderFromPoint(g_debugWeatherSliderDrag, MouseToHudPoint(lParam));
            return 0;
        }

        if (g_game.flow == GameFlow::Playing && g_game.inventoryOpen &&
            (g_game.inventoryDragging || g_game.inventoryClickCarry))
        {
            UpdateInventoryDrag(MouseToHudPoint(lParam));
            return 0;
        }
        if (g_game.flow == GameFlow::Playing && g_game.shopOpen)
        {
            UpdateShopPointer(MouseToHudPoint(lParam));
            return 0;
        }
        if (g_game.flow == GameFlow::Playing && g_game.inventoryOpen &&
            g_game.inventoryTab == kInventoryTabAttributes)
        {
            UpdateCaptainAttributeSelectionFromPointer(MouseToHudPoint(lParam));
            return 0;
        }
        if ((g_game.flow == GameFlow::Playing) && (g_game.mouseCaptured) && (!g_game.narrative.open) && (!g_game.pauseMenuOpen) && (!g_game.debugPanelOpen) && (!g_game.shopOpen) && (!g_game.lootContainerOpen) && (!g_game.inventoryOpen) && (!g_game.saveMenuOpen))
        {
            if (MouseMovePredatesCapture()) return 0;
            POINT current{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            ClientToScreen(hwnd, &current);
            const float sensitivity = std::clamp(g_game.mouseSensitivity, 0.45f, 2.0f);
            const float dx = static_cast<float>(current.x - g_game.lastMouse.x) * sensitivity;
            const float dy = static_cast<float>(current.y - g_game.lastMouse.y) * sensitivity;
            if (Tidebreak::Playable()) Tidebreak::Look(dx,dy);
            else if (PlayerCannonActive()) PlayerCannonLook(dx,dy);
            else
            {
            g_game.firstPersonLookSwayYaw = std::clamp(g_game.firstPersonLookSwayYaw + dx * 0.0011f, -0.10f, 0.10f);
            g_game.firstPersonLookSwayPitch = std::clamp(g_game.firstPersonLookSwayPitch - dy * 0.00085f, -0.075f, 0.075f);
            if (g_game.mode == PlayerMode::ShipSteering && g_game.shipTopDownCamera)
            {
                g_game.camera.yaw = WrapAngle(g_game.camera.yaw + dx * 0.0025f);
                (void)dy;
                g_game.camera.pitch = -1.18f;
            }
            else
            {
                g_game.camera.yaw = WrapAngle(g_game.camera.yaw + dx * 0.0025f);
                g_game.camera.pitch = std::clamp(g_game.camera.pitch - dy * 0.0025f, -kCameraPitchLimit, kCameraPitchLimit);
            }
            }

            PirateMouseCapture::Controller::Recenter(hwnd, g_game.lastMouse);
        }
        return 0;
    case WM_DESTROY:
    {
        DestroyCaptainNameInput(hwnd);
        PostQuitMessage(0);
        return 0;
    }
    default:
        return DefWindowProc(hwnd, message, wParam, lParam);
    }
}


// Frame feedback and clocks for the main game loop.
struct SharedGameFrameTiming
{
    float frameDt = 0.0f;
    float simulationDt = 0.0f;
};

SharedGameFrameTiming AdvanceSharedGameFrameTiming(float elapsedSeconds, float displaySeconds, bool reportFrame)
{
    const float elapsed = std::max(elapsedSeconds, 0.0f);
    SharedGameFrameTiming timing{};
    timing.frameDt = (CloudComparison::running||PerformanceAbba::running||CloudCutAabb::running||NearWaterOpt::visualFreeze) ? 0.0f : std::min(elapsed, 0.05f);
    timing.simulationDt = std::min(
        timing.frameDt * std::clamp(g_game.debugTimeScale, 0.10f, 4.0f), 0.12f);
    g_game.combatFeedbackClock += timing.frameDt;
    if (g_game.combatHitStopTimer > 0.0f)
        g_game.combatHitStopTimer = std::max(
            0.0f, g_game.combatHitStopTimer - timing.frameDt);
    PirateCameraImpulse::Advance(g_game.cameraImpulse, timing.frameDt);
    const float viewSwayDecay = std::exp(-timing.frameDt * 11.5f);
    g_game.firstPersonLookSwayYaw *= viewSwayDecay;
    g_game.firstPersonLookSwayPitch *= viewSwayDecay;
    if (g_game.actionTestArena && g_game.actionDebugPaused)
    {
        timing.simulationDt = g_game.actionDebugStepRequested ? (1.0f / 60.0f) : 0.0f;
        g_game.actionDebugStepRequested = false;
    }
    // Several simulation ticks can precede one image on a slow display.
    // Meter only presented frames, with the full observed interval.
    if(!reportFrame)return timing;
    const float frameMs = displaySeconds * 1000.0f;
    g_game.debugFrameTimeMs = frameMs;
    PirateGraphics::workbench.SetScope(static_cast<int>(g_game.flow)*100+static_cast<int>(g_game.scene));
    PirateGraphics::workbench.history.Push(frameMs);
    PirateFrameStatistics::Advance({
        g_game.debugFps,
        g_game.debugAverageFrameTimeMs,
        g_game.debugFrameTimeMaxMs,
        g_game.debugFpsSampleTime,
        g_game.debugFrameTimeSampleMaxMs,
        g_game.debugFpsSampleFrames}, displaySeconds, frameMs);
    return timing;
}

// The world simulation clock advances before the DX11 lab/aboard daylight
// overrides. Keep daylight separate so those scenes retain their exact order
// while ordinary sailing follows the same clock policy.
float AdvanceSharedWorldSimulationClock(float worldSimulationDt)
{
    g_game.timeSeconds += worldSimulationDt;
    return worldSimulationDt * (g_game.debugWorldTime10x ? 10.0f : 1.0f);
}

void AdvanceSharedWorldDaylightClock(float worldTimeDt)
{
    if (!PirateGraphics::workbench.freezeDaylight)
        g_game.gameTimeSeconds += worldTimeDt * kGameSecondsPerRealSecond;
}

// Run gameplay systems in the established order after the caller resolves
// lab, menu and scene policy.
struct SharedGameSimulationPlan
{
    float frameDt = 0.0f;
    float simulationDt = 0.0f;
    float worldSimulationDt = 0.0f;
    bool replayHelm = false;
    bool updateCabin = false;
    bool updateWorld = false;
    bool recordNavalVoyage = false;
    bool navalVoyageRequiresEnemy = false;
    bool updateProgression = false;
};

void AdvanceSharedGameSimulation(const SharedGameSimulationPlan& plan)
{
    PerformanceLog::CpuScope inputCpu(PerformanceLog::CpuStage::EntryInput);
    if(HasDx11InputOwner()) {
        PirateGraphics::helmConsumedThisFrame=false;
        PirateGraphics::helmDt=plan.worldSimulationDt;
        PirateGraphics::helmThrottle=PirateGraphics::helmRudder=0;
        PirateGraphics::helmGameKeys=PirateGraphics::helmPhysicalKeys=0;
        const int keys[5]={'W','A','S','D',VK_SPACE};
        for(unsigned i=0;i<5;++i) {
            if(!PiratePerformanceSuite::Active()&&Dx11GameplayWindowFocused()&&(GetAsyncKeyState(keys[i])&0x8000)!=0)
                PirateGraphics::helmPhysicalKeys|=1u<<i;
        }
        PirateGraphics::helmDriveBlock=g_cabinMenu.open?"cabin menu":
            g_navalWheel.open?"naval command wheel":
            g_game.arrivalTransitionActive?"arrival transition":
            !plan.updateWorld||plan.worldSimulationDt<=0?"world simulation paused":
            g_game.mode!=PlayerMode::ShipSteering?"captain is not at helm":"helm update not consumed";
    }
    inputCpu.Finish();
    const auto updateStart = std::chrono::steady_clock::now();
    if (plan.replayHelm) NavalHelmReplay::Frame();
    if (plan.updateCabin) UpdateCabinMenu(plan.simulationDt);
    else if (plan.updateWorld) UpdateGame(plan.worldSimulationDt);
    const auto updateEnd = std::chrono::steady_clock::now();
    PerformanceLog::CpuRange(PerformanceLog::CpuStage::Simulation,updateStart,updateEnd);
    PerformanceLog::CpuScope progressionCpu(PerformanceLog::CpuStage::Progression);
    if (plan.recordNavalVoyage &&
        (!plan.navalVoyageRequiresEnemy || !g_game.enemyShips.empty()))
        RecordNavalVoyageFrame(plan.frameDt);
    if (plan.updateProgression && !PiratePrologue::Active())
    {
        UpdateOnboardingRuntime(plan.worldSimulationDt);
        UpdateFirstContractRuntime(plan.worldSimulationDt);
        UpdateSideQuestRuntime(plan.worldSimulationDt);
    }
    g_game.debugSysUpdateGameCpuMs =
        std::chrono::duration<float, std::milli>(updateEnd - updateStart).count();
}


#include "diagnostics/pirate_ui_validation.h"

int RunAutomaticPerformanceFocusHelper(HINSTANCE instance)
{
    return PerformanceAbbaFocus::RunIfRequested(instance);
}

int PreparePerformanceSuiteCommandLine()
{
    int count = 0;
    LPWSTR* arguments = CommandLineToArgvW(GetCommandLineW(), &count);
    if (!arguments) return -1;
    struct ArgumentsLifetime { LPWSTR* value; ~ArgumentsLifetime() { LocalFree(value); } } lifetime{arguments};
    std::filesystem::path request;
    try
    {
        for(int i=1;i<count;++i)
            if(std::wcscmp(arguments[i],L"--save-cloud-scenes")==0)
            {
                std::string error;return CloudScenes::SaveExamples(error)?2:-1;
            }
            else if(std::wcscmp(arguments[i],L"--save-cloud-alternative-one")==0)
            {
                std::string file,error;
                return CloudBrushAlternative::Save(false,file,error)?2:-1;
            }
        for (int i = 1; i < count; ++i)
        {
            if (std::wcscmp(arguments[i], L"--performance-suite") != 0) continue;
            if (!request.empty() || i + 1 >= count)
                throw std::runtime_error("Expected one --performance-suite request path.");
            request = arguments[++i];
        }
        if (request.empty()) return 0;
        InitializeRuntimeDiagnostics();
        if (!PiratePerformanceSuite::LoadRequest(request))
            throw std::runtime_error("Performance suite request was rejected.");
        return 1;
    }
    catch (const std::exception& error)
    {
        WriteRuntimeDiagnostic("suite-request-rejected", error.what());
        PiratePerformanceSuite::Fail(error.what());
        return -1;
    }
}

// Shared normal/error exit order: stop encounters, stop and drain model work,
// then stop audio. Window input teardown remains at WM_DESTROY.
void ShutdownGameServices()
{
    EndColossusTest();
    ResetWorldModelStreamingDx11();
    PirateAuthoredStreaming::DrainForShutdown();
    TownLoadObservation::Stop();
    ShutdownAudio();
}

namespace
{
HWND CreateApplicationWindow(HINSTANCE instance)
{
    const wchar_t className[] = L"PirateDXWindow";
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    const auto iconResource = MAKEINTRESOURCEW(IDI_PIRATEDX_APP);
    wc.hIcon = LoadIconW(instance, iconResource);
    if (!wc.hIcon) wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wc.hIconSm = static_cast<HICON>(LoadImageW(instance, iconResource, IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED));
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.lpszClassName = className;
    RegisterClassExW(&wc);

    const DWORD windowStyle = (PiratePerformanceSuite::QuietBackground()||Quiet::HiddenTest())?WS_POPUP:FixedWindowStyle();
    const RECT desired = PiratePerformanceSuite::QuietBackground()?RECT{0,0,1920,1080}:FullscreenWindowRect();
    HWND hwnd = CreateWindowExW(
        (PiratePerformanceSuite::BackgroundDiagnostic()||Quiet::HiddenTest()) ? WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW : 0,
        className,
        L"PirateDX",
        windowStyle,
        desired.left,
        desired.top,
        desired.right - desired.left,
        desired.bottom - desired.top,
        nullptr,
        nullptr,
        instance,
        nullptr);
    return hwnd;
}

void InitializeApplicationInput(HINSTANCE instance, HWND hwnd)
{
    if(PiratePerformanceSuite::QuietBackground())return;
    if(!g_captainNameInput.Create(instance, hwnd, CaptainNameFontLanguage(),
        {UpdateCaptainNameCompositionFromControl, UpdateCaptainNameFromControl, ApplyBorderlessFullscreenWindow}))
    {
        wchar_t diagnostic[120]{};
        std::swprintf(diagnostic,std::size(diagnostic),L"[name-input] Native EDIT unavailable, Win32 error %lu; host IME fallback active.",GetLastError());
        LogMessage(diagnostic);
    }
    // Own the input context explicitly. Modern Chinese/Japanese IMEs may
    // otherwise leave a borderless raw-input window without an HIMC.
    g_imeContexts.AttachOwned(CaptainNameImeTarget(hwnd));
}

void ShowStartupLoadingWindow(HWND hwnd, int showCommand)
{
    g_startupLoading.active = true;
    InitializeGameLanguage();
    if (PiratePerformanceSuite::QuietBackground()||Quiet::HiddenTest())
    {
        // Keep the owned HWND hidden throughout its entire lifetime.
    }
    else if (PiratePerformanceSuite::BackgroundDiagnostic())
        SetWindowPos(hwnd, HWND_BOTTOM, 0, 0, 0, 0,
            SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    else
    {
        ShowWindow(hwnd, showCommand);
        ApplyBorderlessFullscreenWindow(hwnd, true);
    }
    UpdateWindow(hwnd);
    DisableGameIme(hwnd);
    g_renderer.hwnd = hwnd;
    RECT startupClient{};
    GetClientRect(hwnd, &startupClient);
    g_renderer.width = static_cast<UINT>(std::max<LONG>(startupClient.right - startupClient.left, 1));
    g_renderer.height = static_cast<UINT>(std::max<LONG>(startupClient.bottom - startupClient.top, 1));
    if (!PiratePerformanceSuite::Active()) PirateStartupInlineVideo::AttachLoadingWindow(hwnd, showCommand);
}

void LoadStartupResources(HWND hwnd)
{
    // A hidden validation profile has no audio device, from the first
    // title note through shutdown. Leave normal player settings alone.
    const bool silent=PiratePerformanceSuite::QuietBackground() || Quiet::HiddenTest();
    if(!silent)InitializeAudio();
    else if(Quiet::HiddenTest())WriteRuntimeDiagnostic("audio","silent validation");
    SetAudioLoadingActive(true);
    SetStartupLoadingStage(hwnd, 0.03f, L"Music ready - preparing player...");
    InitializeD3D(hwnd);
    SetStartupLoadingStage(hwnd, 0.58f, L"Preparing weather audio...");
    if(!silent)InitializeGeneratedAudioAssets();
    SetStartupLoadingStage(hwnd, 0.61f, L"Preparing world data...");
    GenerateWorld();
    SetStartupLoadingStage(hwnd, 0.65f, L"Loading graphics settings...");
    if (PirateTownContent::Enabled()) TownGraphicsSettings::Initialize();
    SetStartupLoadingStage(hwnd, 0.69f, L"Preparing menus...");
    ClearBuiltSceneObjects();
    SetStartupLoadingStage(hwnd, 0.88f, L"Finalizing audio...");
    SetWindowTitle();

    SetStartupLoadingStage(hwnd, 1.0f, L"Ready");
}

enum class StartupCompletion
{
    Ready,
    Cancelled,
    Fatal
};

StartupCompletion FinishStartupPresentation(HWND hwnd)
{
    if (!PiratePerformanceSuite::Active() && !PirateStartupInlineVideo::FinishLoading(hwnd))
    {
        ShutdownAudio();
        if (!PirateStartupInlineVideo::ReleaseLoadingWindow(hwnd))
        {
            WriteRuntimeDiagnostic("fatal", "Startup movie teardown timed out; application exiting.");
            return StartupCompletion::Fatal;
        }
        if (IsWindow(hwnd)) DestroyWindow(hwnd);
        return StartupCompletion::Cancelled;
    }
    ResetMainMenuIntro();
    g_startupLoading.active = false;
    SetAudioLoadingActive(false);
    return StartupCompletion::Ready;
}

void SelectStartupScene(HWND hwnd)
{
    WriteRuntimeDiagnostic("atmosphere", CloudMaterial::ModelName(CloudMaterial::Resolve()));
    wchar_t townLabOption[8]{};
    wchar_t walkLabOption[8]{};
    if (PiratePerformanceSuite::Active())
    {
        PiratePerformanceSuite::StartScenario();
    }
    else if (TownWorldLightLabEnvironment(L"PIRATEDX_TIDEBREAK") == L"1")
    {
        const bool aerial=TownWorldLightLabEnvironment(L"PIRATEDX_SEALIGHT_OBSERVE")==L"1" &&
                          TownWorldLightLabEnvironment(L"PIRATEDX_SEALIGHT_VIEW")==L"2";
        Tidebreak::Launch(!aerial && TownWorldLightLabEnvironment(L"PIRATEDX_SEALIGHT_STORM")==L"1");
    }
    else if (TownWorldLightLabEnvironment(L"PIRATEDX_TOWN_GAMEPLAY_TEST") == L"1")
    {
        BeginDeferredLaunch(DeferredLaunchKind::TownTest);
    }
    else if (TownWorldLightLabEnvironment(L"PIRATEDX_NAVAL_BOARDING_SETUP") == L"1")
    {
        // The general ship-battle entry starts with guns and ammunition.
        // The dedicated boarding-only configuration remains selectable via B.
        SelectNavalTestPreset(0);
        g_game.flow = GameFlow::NavalTestSetup;
        CaptureMouse(hwnd, false);
    }
    else if (TownWorldLightLabEnvironment(L"PIRATEDX_WIND_LAB") == L"1")
    {
        g_windLabEnabled = true;
        g_navalTestConfig = NavalTestConfig{};
        g_navalTestConfig.enemyCount = 0;
        g_navalTestConfig.invulnerable = 1;
        g_navalTestConfig.crewCount = 0;
        g_navalTestConfig.cannonPairs = 0;
        g_navalTestConfig.enemyWindMage = 0;
        g_navalTestConfig.weather = 1;
        g_navalTestConfig.seed = 2109;
        BeginDeferredLaunch(DeferredLaunchKind::NavalTest);
    }
    else if (NavalConnectionLabRequested())
    {
        g_navalTestConfig = NavalTestConfig{};
        g_navalTestConfig.crewCount = 0;
        g_navalTestConfig.enemyCount = 1;
        g_navalTestConfig.enemyGuards = 0;
        g_navalTestConfig.enemyCannons = 0;
        g_navalTestConfig.enemyWindMage = 0;
        BeginDeferredLaunch(DeferredLaunchKind::NavalTest);
    }
    else if (PolygonInstanceLabEnabled())
    {
        EnsureSharedSceneAssets();
        StartCharacterInstanceLab(20260921u);
        g_polygonArenaSelection=1;
        CaptureMouse(hwnd,false);
        LogMessage(L"CHARACTER LAB: F4 equipment, F6 body, F7 reset, F9 pause, F11 fault, F12 leave/reenter, V camera.");
    }
    else if (TownWorldLightLabEnvironment(L"PIRATEDX_TOWN_WORLD_LIGHT_LAB")==L"1")
    {
        g_townVisualLab.enabled=true;
        EnsureSharedSceneAssets();
        ClearBuiltSceneObjects();
        InitializeTownWorldLightLab();
        CaptureMouse(hwnd,false);
        LogMessage(L"TOWN WORLD LIGHT LAB: fixed source-model camera; 6 day/night, 7 bloom, 8 lighting, Esc exit. Saves and narrative disabled.");
    }
    else if (GetEnvironmentVariableW(L"PIRATEDX_GOLDENWAKE_WALK_LAB",walkLabOption,8) && walkLabOption[0]==L'1')
    {
        EnsureSharedSceneAssets();
        ClearBuiltSceneObjects();
        g_game.flow=GameFlow::Playing;
        g_game.scene=SceneKind::WorldMap;
        g_game.mode=PlayerMode::IslandWalk;
        g_game.activeWorldIslandIndex=0;
        g_game.firstPerson=true;
        g_game.captainPosition={0,1,0};
        InitializeGoldenwakeWalkLab();
        CaptureMouse(hwnd,true);
        LogMessage(L"GOLDENWAKE WALK LAB: WASD/mouse, 1-5 checkpoints, [ ] passages, R reset, Tab cursor, Esc exit. Saves disabled.");
    }
    else if (GetEnvironmentVariableW(L"PIRATEDX_TOWN_LAB", townLabOption, 8) && townLabOption[0] == L'1')
    {
        EnsureSharedSceneAssets();
        g_game.flow = GameFlow::Playing;
        g_game.scene = SceneKind::WorldMap;
        g_game.mode = PlayerMode::IslandWalk;
        g_game.activeWorldIslandIndex = 0;
        g_game.firstPerson = true;
        g_game.captainPosition = {0,1,0};
        g_game.captainYaw = 0;
        ToggleTownAssetPreview();
        if (!g_townPreview.enabled) throw std::runtime_error("Town visual lab failed to load tavern");
        g_townPreview.position = g_townLighting.position = {0,1,0};
        g_townVisualLab.enabled = true;
        g_waterObjects.clear();
        CaptureMouse(hwnd, false);
        LogMessage(L"TOWN LAB: 1-5 views, 6 day/night, 7 bloom, 8 lighting, Esc exit. Saving disabled.");
    }
    else if (TownWorldLightLabEnvironment(L"PIRATEDX_GULLHOOK_REEL") == L"1")
    {
        // Opt-in presentation only. Esc returns to the menu, not another
        // launch. Preserve the normal menu, profiles and temporary voyage.
        PiratePrologue::Launch(true);
    }
    else if (g_directGameplayStartup)
    {
        g_directGameplaySession = true;
        BeginDeferredLaunch(DeferredLaunchKind::NewGame);
    }
    InvalidateRect(hwnd, nullptr, FALSE);
    UpdateWindow(hwnd);
}

} // namespace

int RunApplication(HINSTANCE instance, int showCommand)
{
    struct ApplicationGraphicsLifetime
    {
        ~ApplicationGraphicsLifetime()
        {
            PirateSkyRavager::Vision::Release();
            PirateColossusWater::Release();
            PirateGraphicsDX11::Shutdown();
        }
    } graphicsLifetime;
    InitializeRuntimeDiagnostics();
    try
    {
        // Set DPI awareness before creating any HWND. The manifest is the
        // primary declaration; this dynamic call also covers local/debug
        // launches where an IDE or compatibility setting bypasses it.
        PiratePlatform::InitializeDpiAwareness();

#if defined(_DEBUG)
        if (!PirateInventory::RunInventoryModelSelfTests())
        {
            throw std::runtime_error("Inventory model self-test failed.");
        }
#endif

        HWND hwnd = CreateApplicationWindow(instance);
        if (!hwnd)
        {
            return -1;
        }
        InitializeApplicationInput(instance, hwnd);
        ShowStartupLoadingWindow(hwnd, showCommand);
        LoadStartupResources(hwnd);
        switch (FinishStartupPresentation(hwnd))
        {
        case StartupCompletion::Cancelled:
            return 0;
        case StartupCompletion::Fatal:
            return -1;
        case StartupCompletion::Ready:
            break;
        }
        SelectStartupScene(hwnd);

        PirateFrameClock::Clock frameClock;
        for (;;)
        {
            // Reconcile purpose before dispatch: gameplay gets ordinary keys;
            // only the native name field or an active ImGui text field gets IME.
            if (g_game.flow != GameFlow::CaptainName) CloseGameIme(hwnd);
            PerformanceLog::CpuScope messageCpu(PerformanceLog::CpuStage::Messages);
            const auto messageResult = PirateMessagePump::DispatchPendingMessages();
            messageCpu.Finish();
            if (messageResult == PirateMessagePump::Result::Quit) break;
            if(!PiratePerformanceSuite::QuietBudgetReady()){
                if(PiratePerformanceSuite::ExitRequested())break;
                frameClock.Reset();continue;
            }

            PerformanceLog::CpuScope entryCpu(PerformanceLog::CpuStage::EntryInput);
            if (Tidebreak::restart) Tidebreak::Launch(Tidebreak::storm);
            if (ProcessDeferredLaunch())
            {
                frameClock.Reset();
                continue;
            }
            if (g_game.flow == GameFlow::MainMenu)
            {
                if (PiratePrologue::Active()) PiratePrologue::Finish();
                if (FeatherWeather::Active()) SetFeatherWeatherTest(false);
                EndColossusTest();
                EndTownGameplayTest();
                if (g_directGameplaySession)
                {
                    BeginDeferredLaunch(DeferredLaunchKind::NewGame);
                    frameClock.Reset();
                    continue;
                }
            }
            if (!g_navalTestActive) g_navalConnectionLabHeld = false;

            if(!Tidebreak::Running()) PollColossusTransformationInput(hwnd); // After queued focus/modal/key messages.

            // Mirror the E/Space reliability path for Action Lab commands.
            // This runs after message dispatch, so a delivered WM_KEYDOWN has
            // already armed its latch and cannot be applied twice.
            if (!PiratePerformanceSuite::Active())
            {
                ReconcileActionArenaPhysicalHotkeys(g_renderer.hwnd);
                ReconcileInspectionInputOwnership();
            }
            PiratePerformanceSuite::BeforeSimulation();
            if (PiratePerformanceSuite::ExitRequested()) break;
            entryCpu.Finish();

            const auto frameSample = frameClock.Tick();
            const auto now = frameSample.timestamp;
            static const bool reviewStep=PiratePrologue::Review() && TownEnvironmentFlag(L"PIRATEDX_PROLOGUE_FIXED_STEP",false);
            // Full-rate capture of the 60 Hz character tracks in the review profile.
            static const bool motionProof=reviewStep && TownEnvironmentFlag(L"PIRATEDX_STUDIO_PLATES",false)
                && TownEnvironmentFlag(L"PIRATEDX_STUDIO_TAKE60",false);
            float dt = motionProof ? 1.f/60.f : (reviewStep && PiratePrologue::Auto() ? 1.f/30.f : PiratePerformanceSuite::QuietSimulationDelta(frameSample.elapsedSeconds));

            // Optional hidden, isolated replay. Nothing is read/written during play.
            // The validation directory is populated by the first UI tick.
            // Hold from the first simulation tick, including that startup frame.
            static const bool fixedReplay=Quiet::HiddenTest() &&
                TownWorldLightLabEnvironment(L"PIRATEDX_TIDEBREAK_REEL")==L"1" &&
                TownWorldLightLabEnvironment(L"PIRATEDX_SEALIGHT_FIXED_REPLAY")==L"1";
            static const bool timedViews=Quiet::HiddenTest() &&
                TownWorldLightLabEnvironment(L"PIRATEDX_TIDEBREAK_STATS")==L"1" &&
                TownWorldLightLabEnvironment(L"PIRATEDX_SEALIGHT_TIMED_VIEWS")==L"1";
            if((fixedReplay||timedViews) && Tidebreak::enabled)dt=0.f;
            if(Tidebreak::Active() && !PirateUiValidation::directory.empty()){
                const auto& dir=PirateUiValidation::directory;
                static const bool record=TownWorldLightLabEnvironment(L"PIRATEDX_TIDEBREAK_REEL")==L"1";
                static const bool sample=TownWorldLightLabEnvironment(L"PIRATEDX_TIDEBREAK_STATS")==L"1";
                if(record){
                    // Only when explicitly requested by hidden backbuffer QA.
                    // Loading, DX shader setup and driver stalls must not pick
                    // the wave phase of the first comparison frame.
                    if(fixedReplay) {
                        static UINT primed=0;
                        dt=0.f;
                        PirateUiValidation::nextPoll=0;
                        if(primed<18 && std::filesystem::exists(dir/L"lead-in.txt")) {
                            dt=1.f/24.f;
                            ++primed;
                        } else if(primed==18) {
                            // The final warm-up tick has already rendered. Do not
                            // let the first request double as its capture. Hold
                            // the renderer too, so a late poll cannot replay a
                            // zero-duration draw into the temporal histories.
                            {std::ofstream ready(dir/L"at-sea.txt");ready<<primed;}
                            const auto until=GetTickCount64()+8000;
                            while(!std::filesystem::exists(dir/L"stepping.txt") && GetTickCount64()<until)
                                Sleep(2);
                            ++primed;
                        }
                    }
                    const auto waitUntil=GetTickCount64()+3500;
                    const auto frame=dir/L"frame-request.txt",run=dir/L"stepping.txt";
                    while(!std::filesystem::exists(frame) && std::filesystem::exists(run) && GetTickCount64()<waitUntil)
                        Sleep(2);
                    Tidebreak::frameStep=std::filesystem::exists(run) && std::filesystem::exists(frame);
                    if(Tidebreak::frameStep){
                        dt=1.f/24.f;
                        PirateUiValidation::nextPoll=0;
                        if(fixedReplay) {
                            static std::ofstream clock(dir/L"sea-steps.csv");
                            clock.precision(10);
                            clock<<Tidebreak::duel.time<<','<<g_game.timeSeconds<<','<<g_game.gameTimeSeconds
                                 <<','<<g_game.shipPosition.x<<','<<g_game.shipPosition.z<<','<<g_game.shipYaw
                                 <<','<<Tidebreak::duel.view<<'\n';
                            if(Tidebreak::duel.observing) {
                                // Separate witness for the hidden fixed-step camera test.
                                // These values describe the last completed camera update.
                                static std::ofstream lens(dir/L"sea-observer.csv");
                                const auto& d=Tidebreak::duel;
                                const auto& rig=d.observer;
                                lens.precision(10);
                                lens<<d.time<<','<<rig.last<<','<<rig.mode<<','<<rig.heading
                                    <<','<<d.look<<','<<d.tilt<<','<<d.zoom<<','<<rig.roll
                                    <<','<<d.eye.x<<','<<d.eye.y<<','<<d.eye.z<<'\n';
                            }
                        }
                    }
                }
                if(sample && !record && !Tidebreak::duel.paused){
                    if(timedViews){
                        // Only for equivalent GPU workloads. Normal timing
                        // measurements stay on the real, unstepped clock.
                        static UINT step=0;
                        dt=1.f/24.f;
                        if(step==144 || step==288 || step==432) {
                            const WPARAM k='3'+step/144;
                            Tidebreak::Input(hwnd,WM_KEYDOWN,k,0);
                            Tidebreak::Input(hwnd,WM_KEYUP,k,0);
                        }
                        ++step;
                    }
                    static std::ofstream samples(dir/L"cadence.csv");
                    const auto& d=Tidebreak::duel;
                    samples<<d.time<<','<<d.result<<','<<d.view<<','<<Tidebreak::storm<<','
                           <<1000*frameSample.elapsedSeconds<<','<<g_game.debugShipWaterGpuMs<<','
                           <<g_game.debugFireGpuMs<<','<<d.speed<<','<<g_game.shipSpeed<<','<<SceneRenderHeight();
                    for(auto pass:{OceanGpuPass::FrameTotal,OceanGpuPass::OceanNear,OceanGpuPass::OceanFar,
                                   OceanGpuPass::Reflection,OceanGpuPass::WaterParticles,OceanGpuPass::CloudPipeline,
                                   OceanGpuPass::Shadow,OceanGpuPass::TransparentEffects,OceanGpuPass::Opaque,OceanGpuPass::Wake,
                                   OceanGpuPass::CloudVolumeDensitySun,OceanGpuPass::CloudVolumeTemporal,
                                   OceanGpuPass::AtmosphereRaymarch,OceanGpuPass::AtmosphereComposite,
                                   OceanGpuPass::CrestSprayUpdate,OceanGpuPass::CrestSprayDraw,
                                   OceanGpuPass::WaterProbe,OceanGpuPass::RainAirborne}){
                        const auto& timer=g_game.debugOceanGpuPassTimings[static_cast<size_t>(pass)];
                        samples<<','<<(timer.hasTiming&&timer.executed?timer.ms:0.f);
                    }
                    samples<<'\n';
                }
            }

            // Opt-in isolated review only. Keep physics at 30 Hz; draw one frame
            // after each group. This route measures simulation time, not FPS.
            static const bool denseReview=reviewStep && TownEnvironmentFlag(L"PIRATEDX_PROLOGUE_DENSE",false);
            const int chapterBefore=PiratePrologue::Stage();
            static const bool meteredReview=reviewStep && TownEnvironmentFlag(L"PIRATEDX_STUDIO_PLATES",false);
            const bool denseWindow=denseReview && (meteredReview || chapterBefore==5 || chapterBefore==8 ||
                  (chapterBefore==7 && PiratePrologue::Elapsed()<17.f) ||
                  chapterBefore==6);
            // The reel uses the same small steps as playback on a fast
            // display. Limit work after a stall and never accumulate a debt
            // over loading, minimize, menu or chapter changes. Keep manual
            // input, paused views and all fixed-clock captures independent.
            const float displayDelta=dt;
            const bool paceReel=!reviewStep && dt>.05f && std::isfinite(dt) &&
                PiratePrologue::Auto() && PiratePrologue::story.started &&
                g_game.flow==GameFlow::Playing && !PiratePrologue::Blocked() &&
                !PiratePerformanceSuite::Active() && !IsIconic(hwnd) &&
                !g_game.debugCloudDiagnosticFrozen && !PirateGraphics::parameterComparisonHeld &&
                !CloudComparison::running && !PerformanceAbba::running && !CloudCutAabb::running &&
                !NearWaterOpt::visualFreeze && !g_navalConnectionLabHeld;
            int steps=reviewStep && PiratePrologue::Auto() && !denseWindow ? 6 : 1;
            if(paceReel){
                const float span=std::min(displayDelta,.3f);
                steps=std::clamp(int(std::ceil(30.f*span)),2,9);
                dt=span/float(steps);
            }
            g_studioMeasureSea=PiratePrologue::Marine::Inspect();
            if(g_studioMeasureSea){
                g_simulationPerformanceObservation.creatureMs={};
                g_simulationPerformanceObservation.seaContactCounts={};
            }
            const auto reviewStart=std::chrono::steady_clock::now();
            for (int sample = 0; sample < steps; ++sample)
            {
                PerformanceLog::CpuScope clockWeatherCpu(PerformanceLog::CpuStage::ClockWeather);
                if(!paceReel || sample==0)PirateGraphicsPresets::Tick();
                const auto timing=AdvanceSharedGameFrameTiming(dt,displayDelta,!paceReel || sample==0);
                const float frameDt = timing.frameDt;
                const float simulationDt = PirateSkyRavager::Control::AdvanceImpactFrame(timing.simulationDt,frameDt);
                // The title and character-creation screens reuse the already built
                // world scene, but they must not advance that world's simulation,
                // weather, daylight, or animation clocks in the background.
                const bool cloudDiagnosticFrozen = (Tidebreak::Active() && Tidebreak::duel.paused) ||
                    (Tidebreak::InStory() && (Tidebreak::duel.help || g_game.pauseMenuOpen)) ||
                    PirateGraphics::parameterComparisonHeld || CloudComparison::running || g_navalConnectionLabHeld || (g_game.debugCloudDiagnosticFrozen &&
                    g_game.flow == GameFlow::Playing && !g_townVisualLab.enabled);
                // Cabin menus skip simulation, so cancel a windup before that early gate.
                if (g_cabinMenu.open) ClearPlayerThrowAction();
                const bool cabinMenuFrozen=g_cabinMenu.open;
                const float worldSimulationDt = g_game.flow == GameFlow::Playing && !cloudDiagnosticFrozen &&
                    !cabinMenuFrozen && !PirateColossusFormWheel::open ? simulationDt : 0.0f;
                // Cabin/diagnostic pauses can skip the NPC update altogether. Stop
                // its real audio clock here, before this frame reaches UpdateAudio.
                if(PirateColossusTest::RuntimeEnabled() &&
                    (worldSimulationDt<=0 || PirateColossusTest::Control::UiModal() || GetForegroundWindow()!=hwnd)) {
                    LeviathanAudio::Silence();
                    PirateColossusTest::Encounter::Suspend();
                }
                const float worldTimeDt = AdvanceSharedWorldSimulationClock(worldSimulationDt);
                if (g_townVisualLab.enabled)
                {
                    if (g_townWorldLightLab.enabled) UpdateTownWorldLightLabView();
                    g_game.gameTimeSeconds = (g_townVisualLab.night ? 22.0f : 12.0f)*3600.0f;
                    XMFLOAT3 townLabTarget;
                    if (g_townWorldLightLab.enabled)
                    {
                        TownWorldLightLabCamera(g_game.camera.position,townLabTarget);
                        g_game.captainPosition=g_game.camera.position;
                    }
                    else if (g_goldenwakeWalkLab.enabled) UpdateGoldenwakeWalkLab(worldSimulationDt);
                    else
                    {
                        TownNoticeLabCamera(g_game.camera.position, townLabTarget);
                        g_game.captainPosition = g_game.camera.position;
                    }
                }
                else if (TownAboardEnvironment::Active()) TownAboardEnvironment::Prepare();
                else if (g_townGameplayTestActive) g_game.gameTimeSeconds = g_townGameplayTestClock;
                else AdvanceSharedWorldDaylightClock(worldTimeDt);
                clockWeatherCpu.Finish();
                AdvanceSharedGameSimulation({
                    frameDt, simulationDt, worldSimulationDt,
                    !cabinMenuFrozen, cabinMenuFrozen,
                    !g_townVisualLab.enabled && !cloudDiagnosticFrozen,
                    true, false,
                    !g_townVisualLab.enabled && !cloudDiagnosticFrozen &&
                        !g_townGameplayTestActive && !cabinMenuFrozen &&
                        !g_cabinMenu.open});
    #if defined(_DEBUG)
                UpdateGoldenSliceDebugTracking(worldSimulationDt);
    #endif
                if (PiratePrologue::Active()) PiratePrologue::Tick(worldSimulationDt);
                {
                    PerformanceLog::CpuScope audioCpu(PerformanceLog::CpuStage::Audio);
                    if(!PiratePerformanceSuite::QuietBackground() && !Quiet::HiddenTest())UpdateAudio(frameDt);
                }
                {
                    PerformanceLog::CpuScope streamingCpu(PerformanceLog::CpuStage::Streaming);
                    if(!paceReel || sample==0)TickWorldModelStreamingDx11(displayDelta);
                }
                if (g_startupLoading.active) break;
                if(paceReel && (!PiratePrologue::Auto() || !PiratePrologue::story.started ||
                   PiratePrologue::Blocked() || g_game.flow!=GameFlow::Playing))break;
            }
            if (g_startupLoading.active) { frameClock.Reset(); continue; }
            const auto renderStart = std::chrono::steady_clock::now();
            Render(g_game.timeSeconds);
            const auto renderEnd = std::chrono::steady_clock::now();
            PerformanceLog::CpuRange(PerformanceLog::CpuStage::RenderPresent,renderStart,renderEnd);
            g_game.debugSysRenderCpuMs = std::chrono::duration<float, std::milli>(renderEnd - renderStart).count();
            PerformanceLog::EndCpuFrame(renderEnd);
            // Optional isolated frame capture. Preserve the clock, weather, present mode and
            // input. The performance file stays next to this review's private profile.
            static const bool studioTiming=PiratePrologue::Review() && TownEnvironmentFlag(L"PIRATEDX_STUDIO_TIMINGS",false);
            if(studioTiming && PiratePrologue::Active()){
                static std::ofstream csv=[](){
                    std::ofstream f(PiratePrologue::Marine::Profile()/L"animation.csv");
                    f<<"chapter,elapsed,total,interval,game,draw,present,rebuild,scene,reflect,water,post,performers,people,detail,middle,wide,triangles,gpuLongest,delta,steps,preRender,gpuOpaque,gpuSea,gpuCloud,gpuAtmosphere,gpuShadow,gpuFrame,channels,nearSea,farSea,crest,waterCopy,reflectGpu,wakeGpu,density,temporal,composite,mainSky,probe,interaction,spray,transparent,width,height,grid,ps,hs,ds,indexCount,alt,flow,stepsWater,quality,swell,wake,focus,look";
                    for(const auto* k:kCreatureCpuNames)f<<','<<k;
                    for(const auto* k:kSeaContactCounterNames)f<<",n_"<<k;
                    f<<'\n';
                    return f;
                }();
                auto& st=GullhookArt::Studio::cost;
                auto& data=g_game;
                double gpu=0.;
                for(const auto& pass:data.debugOceanGpuPassTimings)gpu=std::max(gpu,double(pass.lastMeasuredMs));
                const auto timing=[&](OceanGpuPass pass){return data.debugOceanGpuPassTimings[size_t(pass)].lastMeasuredMs;};
                csv<<PiratePrologue::Stage()<<','<<PiratePrologue::Elapsed()<<','<<PiratePrologue::Total()
                    <<','<<frameSample.elapsedSeconds*1000.<<','<<data.debugSysUpdateGameCpuMs<<','<<data.debugSysRenderCpuMs
                    <<','<<data.debugPassPresentCpuMs<<','<<data.debugPassRebuildCpuMs<<','<<data.debugPassSceneCpuMs
                    <<','<<data.debugPassReflectCpuMs<<','<<data.debugPassWaterCpuMs<<','<<data.debugPassPostCpuMs
                    <<','<<st.ms<<','<<st.actors<<','<<st.lens[0]<<','<<st.lens[1]<<','<<st.lens[2]<<','<<st.triangles
                    <<','<<gpu<<','<<dt*1000.<<','<<steps<<','<<std::chrono::duration<double,std::milli>(renderStart-reviewStart).count()
                    <<','<<timing(OceanGpuPass::Opaque)<<','<<timing(OceanGpuPass::Ocean)<<','<<timing(OceanGpuPass::CloudPipeline)
                    <<','<<timing(OceanGpuPass::AtmosphereRaymarch)<<','<<timing(OceanGpuPass::Shadow)<<','<<timing(OceanGpuPass::FrameTotal)
                    <<','<<int(PirateAtmosphereCut::Read().count);
                PiratePrologue::Marine::cue.grid=CloudVolume::divisor;
                PiratePrologue::Marine::Log(csv);
                for(const auto v:g_simulationPerformanceObservation.creatureMs)csv<<','<<v;
                for(const auto v:g_simulationPerformanceObservation.seaContactCounts)csv<<','<<v;
                csv<<'\n';
                static int last=-1;
                if(last!=PiratePrologue::Stage()){csv.flush();last=PiratePrologue::Stage();}
            }
            if(reviewStep && PiratePrologue::Auto() && chapterBefore==PiratePrologue::Stage()) {
                static std::ofstream trace=[](){
                    wchar_t dir[2048]{};
                    GetEnvironmentVariableW(L"PIRATEDX_UI_VALIDATION_DIRECTORY",dir,2048);
                    return std::ofstream(std::filesystem::path(dir)/L"stage.csv");
                }();
                const auto& g=g_game;
                trace<<chapterBefore<<','<<PiratePrologue::Elapsed()<<','<<steps<<','
                     <<std::chrono::duration<double,std::milli>(renderStart-reviewStart).count()
                     <<','<<g.debugSysRenderCpuMs<<','<<g.debugSysUpdateGameCpuMs<<','<<g.debugPassRebuildCpuMs
                     <<','<<g.debugPassSceneCpuMs<<','<<g.debugPassReflectCpuMs<<','<<g.debugPassWaterCpuMs
                     <<','<<g.debugPassShorelineCpuMs<<','<<g.debugPassPostCpuMs<<','<<g.debugPassPresentCpuMs;
                for(const auto& gpu:g.debugOceanGpuPassTimings)trace<<','<<gpu.lastMeasuredMs;
                trace<<'\n';
                if(chapterBefore==5 || chapterBefore==8)trace.flush();
            }
            PiratePerformanceSuite::AfterFrame();
            PirateUiValidation::Tick(hwnd);
            if (PiratePerformanceSuite::ExitRequested()) break;
            PerformanceAbba::AfterCpuFrame();
            CloudCutAabb::AfterCpuFrame();
            PerformanceLog::CpuScope tailCpu(PerformanceLog::CpuStage::PreviousTail);
            RecordWindLabSample();

            static float titleTimer = 0.0f;
            titleTimer += displayDelta;
            if (titleTimer > 0.25f)
            {
                titleTimer = 0.0f;
                SetWindowTitle();
            }
            if (g_townWorldLightLab.enabled)
            {
                // Fixed-camera inspection shares the GPU with offline model
                // renders. Limit only this lab's submissions, retaining every
                // High-quality effect and the normal game's frame pacing.
                const auto elapsed = std::chrono::steady_clock::now() - now;
                const double remainingMs = 1000.0 / 30.0 -
                    std::chrono::duration<double, std::milli>(elapsed).count();
                if (remainingMs > 0.0) Sleep(static_cast<DWORD>(std::ceil(remainingMs)));
            }
            else if(Frame45::plan.on && !PirateGraphics::workbench.dx11VerticalSync){
                Frame45::Pace(now);
            }
        }
    }
    catch (const std::exception& ex)
    {
        WriteRuntimeDiagnostic("fatal", ex.what());
        ShutdownGameServices();
        {
            std::ofstream fatalLog(PiratePerformanceSuite::FailureLogPath(), std::ios::out | std::ios::trunc);
            if (fatalLog)
            {
                fatalLog << ex.what() << '\n';
            }
        }
        const std::string error = std::string(ex.what()) + "\n\nRuntime log: " + RuntimeDiagnosticPath().u8string();
        if (PiratePerformanceSuite::Active()) PiratePerformanceSuite::Fail(ex.what());
        else if(!PiratePrologue::Review()) MessageBoxA(nullptr, error.c_str(), "PirateDX fatal error", MB_OK | MB_ICONERROR);
        return PiratePerformanceSuite::Active() ? PiratePerformanceSuite::ExitCode() : -1;
    }

    ShutdownGameServices();
    WriteRuntimeDiagnostic("exit", "normal shutdown");
    if (PiratePerformanceSuite::Active() && IsWindow(g_renderer.hwnd)) DestroyWindow(g_renderer.hwnd);
    return PiratePerformanceSuite::Active() ? PiratePerformanceSuite::ExitCode() : 0;
}

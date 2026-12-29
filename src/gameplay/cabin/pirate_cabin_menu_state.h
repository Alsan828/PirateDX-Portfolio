#pragma once
// Runtime UI only. No parallel crew, inventory, ship interior or save format.
enum class CabinMenuJob { None, PrepareFood, Meal, Rest };
enum class CabinMenuView { Room, Service, Chart };
struct CabinMenuSession
{
    bool open=false,committing=false;
    CabinMenuView view=CabinMenuView::Room;
    float pointerX=-1,pointerY=-1;
    int tab=0,crew=-1,target=-1; // -1 is the captain; all others are real roster indices.
    CabinMenuJob job=CabinMenuJob::None;
    float elapsed=0;
    uint64_t serial=0;
    std::wstring notice;
};
inline CabinMenuSession g_cabinMenu;
inline bool g_cabinMenuEscapeHeld=false;
inline std::array<bool,256> g_cabinMenuReleaseKeys{};
inline bool IsCabinChartOpen(){return g_cabinMenu.open&&g_cabinMenu.view==CabinMenuView::Chart;}
void ReleaseCabinChartPointer();
inline bool HasActiveCabinMenuTransaction(){return g_cabinMenu.job!=CabinMenuJob::None||g_cabinMenu.committing;}
inline bool CabinMenuEnabled()
{
    return true; // Approved normal cabin interaction.
}
inline void ResetCabinMenuSession()
{
    const auto next=g_cabinMenu.serial+1;const bool committing=g_cabinMenu.committing;
    g_cabinMenu={};g_cabinMenu.serial=next;g_cabinMenu.committing=committing;
}
// A transition owns its next scene and cursor mode. Cancel without recapturing
// the mouse or applying any unfinished effect to the departing world/person.
inline void CancelCabinMenuForTransition()
{
    if(!g_cabinMenu.open&&!HasActiveCabinMenuTransaction())return;
    ReleaseCabinChartPointer();
    ResetCabinMenuSession();
    g_game.playerNormalAttackHeld=false;g_game.playerSpecialHeld=false;
    g_game.playerInteractPhysicalHeld=true;g_game.playerJumpPhysicalHeld=true;
    for(int key=0;key<256;++key)
    {g_game.keys[key]=false;g_cabinMenuReleaseKeys[key]=(GetAsyncKeyState(key)&0x8000)!=0;}
}
inline bool CabinMenuAtEntrance();
inline bool OpenCabinMenu();
inline void CloseCabinMenu();
inline void UpdateCabinMenu(float);
inline void SelectCabinMenuFunction(int tab);
inline void ReturnToCabinRoom();
void StopPlayerPlanarMovement();
bool ShouldCaptureMouseForGameplay();

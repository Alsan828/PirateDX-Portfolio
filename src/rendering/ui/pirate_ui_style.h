#pragma once
#include <algorithm>
#include "pirate_terminal_theme_cpu.h"

// Full-client normalized rectangles shared by input and drawing. Scene render
// resolution and the letterboxed world viewport are deliberately irrelevant.
namespace PirateUi
{
struct Rect {
    float x,y,w,h;
    bool Contains(float px,float py) const noexcept
    { return px>=x && py>=y && px<=x+w && py<=y+h; }
};
inline Rect InventoryCloseRect(float aspectX) noexcept
{
    const float width=.048f*aspectX;
    return {.946f-width*.5f,.1105f,width,.048f};
}
template<class Kind>
constexpr int GearDestination(Kind kind,bool pocketAEmpty) noexcept
{
    switch (kind)
    {
    case Kind::Clothing: return 0;
    case Kind::Pocket: return pocketAEmpty ? 1 : 2;
    case Kind::Grapple: return 3;
    case Kind::Trinket: return 4;
    default: return -1;
    }
}
inline Rect LootSlot(int index) noexcept
{ return {.292f+(index%3)*.142f,.330f+(index/3)*.140f,.118f,.118f}; }
constexpr int LootSlotCount=8;
enum class MainAction { NewVoyage,Transform,Encounter,Naval,Town,English,Chinese,Japanese,Quit };
constexpr Rect CreationNameInput{.058f,.246f,.279f,.052f};
constexpr Rect CreationBack{.047f,.912f,.119f,.058f};
constexpr Rect CreationNext{.789f,.908f,.167f,.064f};
inline Rect CreationAppearanceRow(int field) noexcept
{ return {.047f,field<2?.326f+float(field)*.154f:.647f+float(field-2)*.104f,.301f,field<2?.144f:.089f}; }
inline Rect CreationHeadChoice(int field,int choice) noexcept
{ return {.051f+float(choice)*.075f,CreationAppearanceRow(field).y+.051f,.068f,.082f}; }
inline Rect CreationSwatch(int field,int color) noexcept
{ return {.056f+float(color)*.059f,CreationAppearanceRow(field).y+.046f,.052f,.036f}; }
inline Rect CrewStoryCard(int index) noexcept
{ return {.046f,.274f+float(index)*.131f,.301f,.103f}; }
inline Rect MainMenuRect(MainAction action,float offset=0,float lowerLift=.026f) noexcept
{
    (void)lowerLift;
    constexpr Rect rectangles[]={
        {.590f,.320f,.344f,.100f},{.590f,.483f,.344f,.055f},{.590f,.543f,.344f,.055f},
        {.590f,.603f,.344f,.055f},{.590f,.663f,.344f,.055f},
        {.590f,.798f,.108f,.045f},{.708f,.798f,.108f,.045f},{.826f,.798f,.108f,.045f},
        {.590f,.864f,.344f,.044f}};
    Rect r=rectangles[static_cast<unsigned>(action)];r.x+=offset;
    return r;
}
inline float PausePackRow(bool naval) noexcept { return naval ? .422f : .286f; }
inline float PauseExitRow(bool naval) noexcept { return naval ? .490f : .354f; }

inline Rect CrewRowRect(int index) noexcept
{ return {.308f,.275f+float(index)*.053f,.171f,.050f}; }

inline Rect WeaponSkillRect(int index) noexcept
{ return {.104f+float(index%2)*.149f,.280f+float(index/2)*.127f,.142f,.117f}; }

inline Rect CrewStatRect(int index) noexcept
{ return {.512f,.476f+float(index)*.034f,.340f,.029f}; }

// Port is up, bow is right. Input and ink use equal world units on both axes.
template<class Bounds>
inline Rect DeckPlanRect(const Bounds& deck,float hudAspect) noexcept
{
    const float spanX=std::max(.01f,deck.maxX-deck.minX);
    const float spanZ=std::max(.01f,deck.maxZ-deck.minZ);
    const float scale=std::min(.350f/(spanZ*hudAspect),.181f/spanX);
    const float w=spanZ*scale*hudAspect,h=spanX*scale;
    return {.319f-w*.5f,.614f-h*.5f,w,h};
}

enum class Surface { Auto, Menu, Hud };
inline Surface surface=Surface::Auto;
struct Scope {
    Surface previous;
    explicit Scope(Surface value):previous(surface){surface=value;}
    ~Scope(){surface=previous;}
};
}

#pragma once

// Visual event history only: no collision, wave queries, damage or save data.
// Included inside G after the game state. Keep cannon and body pools separate
// so frequent articulated-body contacts cannot evict a cannon splash.
namespace WaterStyleEvents
{
constexpr size_t kPerKind = 64, kGpuPerKind = 12;
struct Event { XMFLOAT2 position{}; float radius=0, born=0, strength=0; };
inline std::array<std::array<Event,kPerKind>,2> events{};
inline std::array<size_t,2> next{};
constexpr size_t kInkStampsPerKind=16;
struct InkStamp
{
    XMFLOAT2 position{}, direction{};
    float radius=0, halfLength=0, born=0, strength=0;
};
// Drops and stern strokes have separate quotas from cannon and body contacts.
inline std::array<std::array<InkStamp,kPerKind>,2> inkStamps{};
inline std::array<size_t,2> inkNext{};
inline XMFLOAT2 sternAnchor{};
inline float sternLastSample=-1;
inline float nextInkDropTime=0;
inline float lastTime=-1;
inline int lastScene=-1;
inline uint32_t lastSeed=0;
inline int lastLook=-1;
inline bool UsesEvents(int look)
{
    return look==static_cast<int>(WaterRenderLook::Ghost) ||
        look==static_cast<int>(WaterRenderLook::InkWash);
}
inline bool Synchronize()
{
    const bool active=UsesEvents(g_game.debugWaterRenderLook) &&
        g_game.flow==GameFlow::Playing &&
        (g_game.scene==SceneKind::WorldMap || g_game.scene==SceneKind::ShipDeck);
    const int look=active?g_game.debugWaterRenderLook:-1;
    const float now=g_game.timeSeconds;
    const int scene=static_cast<int>(g_game.scene);
    if(look!=lastLook || !std::isfinite(now) || now<lastTime || scene!=lastScene || g_game.worldSeed!=lastSeed) {
        events={}; next={};
        inkStamps={}; inkNext={}; sternLastSample=-1; nextInkDropTime=0;
    }
    lastLook=look;
    lastTime=now; lastScene=scene; lastSeed=g_game.worldSeed;
    return active && std::isfinite(now);
}
inline bool InkActive()
{
    return g_game.debugWaterRenderLook==static_cast<int>(WaterRenderLook::InkWash);
}
inline void AddInkDrop(const XMFLOAT3& position,float size,float strength)
{
    if(!InkActive() || !Synchronize() || !std::isfinite(position.x) || !std::isfinite(position.z) ||
        !std::isfinite(size) || !std::isfinite(strength) || size<=0 || strength<=0)return;
    // Admit scattered actual contacts so one burst cannot erase earlier dots.
    if(g_game.timeSeconds<nextInkDropTime)return;
    nextInkDropTime=g_game.timeSeconds+.18f;
    inkStamps[0][inkNext[0]++ % kPerKind]={{position.x,position.z},{},
        std::clamp(size,.13f,.50f),0,g_game.timeSeconds,std::clamp(strength,.25f,1.0f)};
}
inline void AddInkStern(const XMFLOAT3& position,float halfWidth,float strength,float born)
{
    if(!InkActive() || !Synchronize() || !std::isfinite(position.x) || !std::isfinite(position.z) ||
        !std::isfinite(halfWidth) || !std::isfinite(strength) || !std::isfinite(born))return;
    const XMFLOAT2 center{position.x,position.z};
    const float dx=center.x-sternAnchor.x, dz=center.y-sternAnchor.y;
    const float distance=std::hypot(dx,dz);
    // Reset the pen after pauses in wake emission or discontinuous movement.
    const bool newStroke=sternLastSample<0 || born<sternLastSample ||
        born-sternLastSample>.55f || distance>12.0f;
    sternLastSample=born;
    if(newStroke) {
        sternAnchor=center;
        return;
    }
    if(distance<4.8f)return;
    inkStamps[1][inkNext[1]++ % kPerKind]={
        {(center.x+sternAnchor.x)*.5f,(center.y+sternAnchor.y)*.5f},{dx/distance,dz/distance},
        std::clamp(halfWidth*.46f,.42f,1.5f),distance*.5f,born,std::clamp(strength,.32f,.88f)};
    sternAnchor=center;
}
inline void Add(const XMFLOAT3& position,float radius,float strength,bool bodyExit)
{
    if(!Synchronize() || !std::isfinite(position.x) || !std::isfinite(position.z) ||
        !std::isfinite(radius) || !std::isfinite(strength) || radius<=0 || strength<=0)return;
    const size_t kind=bodyExit?1:0;
    events[kind][next[kind]++ % kPerKind]={{position.x,position.z},
        std::clamp(radius,.25f,24.f),g_game.timeSeconds,std::clamp(strength,.1f,2.f)};
}
}

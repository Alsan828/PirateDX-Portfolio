#pragma once
#include <type_traits>
#include <utility>
// Include after the real NavalConnection/global declaration; default wrappers
// retain original helper call points, short circuits and endpoint attempts.
bool NavalConnectionTargetValid();
XMFLOAT3 NavalConnectionDeckPoint(bool);
void NavalConnectionEnds(XMFLOAT3&,XMFLOAT3&);
float NavalConnectionWidth();
bool NavalGangwayOpen();
bool NavalGangwayCoordinates(const XMFLOAT3&,float&,float&);
XMFLOAT3 NavalGangwayPoint(float,float);
struct NavalGangwayDefaultSourcesCpu
{
    bool RuntimeActive() const {return NavalRuntimeActive();}
    int ConnectionEnemy() const {return g_navalConnection.enemy;}
    float ConnectionSide() const {return g_navalConnection.side;}
    NavalConnectionPhase Phase() const {return g_navalConnection.phase;}
    bool EnemyDeckEnabled(int i) const
    {return NavalEnemyDeckEnabled(g_game.enemyShips[static_cast<size_t>(i)]);}
    bool TargetValid() const {return NavalConnectionTargetValid();}
    bool Open() const {return NavalGangwayOpen();}
    bool LocalSupport(const XMFLOAT3& p,float maxY,float& y) const
    {return FixedShipLocalSupport(p,maxY,y);}
    ShipHullKind HullKind(bool enemy) const
    {return enemy ? NavalShipHullKind(g_navalConnection.enemy+1) : g_ownShipHullKind;}
    bool LocalSupport(bool enemy,const XMFLOAT3& p,float maxY,float& y) const
    {return ShipHullLocalSupport(HullKind(enemy),p,maxY,y);}
    XMFLOAT3 DeckPoint(bool enemy) const {return NavalConnectionDeckPoint(enemy);}
    XMMATRIX OwnWorldMatrix() const
    {return ShipVisualWorldMatrix(g_game.shipPosition,g_game.shipYaw);}
    XMMATRIX EnemyWorldMatrix() const
    {return NavalEnemyWorldMatrix(g_game.enemyShips[static_cast<size_t>(g_navalConnection.enemy)]);}
    void Ends(XMFLOAT3& a,XMFLOAT3& b) const {NavalConnectionEnds(a,b);}
    float Width() const {return NavalConnectionWidth();}
    bool Coordinates(const XMFLOAT3& p,float& t,float& lateral) const
    {return NavalGangwayCoordinates(p,t,lateral);}
    XMFLOAT3 Point(float t,float lateral) const {return NavalGangwayPoint(t,lateral);}
};
template<class Sources>
bool NavalConnectionTargetValidOriginalCpu(const Sources& sources)
{
    return sources.RuntimeActive() && sources.ConnectionEnemy() >= 0 && sources.ConnectionEnemy() < kMaxShipBattleEnemyShips &&
        sources.EnemyDeckEnabled(sources.ConnectionEnemy());
}
template<class Sources,class=void>
struct NavalGangwayHasHullSourceCpu:std::false_type{};
template<class Sources>
struct NavalGangwayHasHullSourceCpu<Sources,std::void_t<decltype(std::declval<Sources>().HullKind(false))>>:std::true_type{};

template<class Sources>
XMFLOAT3 NavalConnectionDeckPointOriginalCpu(const Sources& sources, bool enemy)
{
    if constexpr(NavalGangwayHasHullSourceCpu<Sources>::value) {
        const auto kind=sources.HullKind(enemy);
        const int side=sources.ConnectionSide()*(enemy?-1.0f:1.0f)<0 ? -1 : 1;
        XMFLOAT3 point=ShipHullPoint(kind,ShipHullBoardingDeck(kind,side));
        sources.LocalSupport(enemy,point,point.y+0.3f,point.y);
        point.y+=0.025f;
        return point;
    }
    auto source = pirate::fixed_ship::kBoardingDeck;
    source.x *= sources.ConnectionSide() * (enemy ? -1.0f : 1.0f);
    XMFLOAT3 point = FixedShipPoint(source);
    sources.LocalSupport(point, point.y + 0.3f, point.y);
    point.y += 0.025f;
    return point;
}

template<class Sources>
void NavalConnectionEndsOriginalCpu(const Sources& sources, XMFLOAT3& a, XMFLOAT3& b)
{
    a = NavalTransformPoint(sources.DeckPoint(false), sources.OwnWorldMatrix());
    b = NavalTransformPoint(sources.DeckPoint(true),
        sources.EnemyWorldMatrix());
}

template<class Sources>
bool NavalGangwayOpenOriginalCpu(const Sources& sources)
{
    return sources.TargetValid() && sources.Phase() == NavalConnectionPhase::Open;
}

template<class Sources>
bool NavalGangwayCoordinatesOriginalCpu(const Sources& sources, const XMFLOAT3& point, float& t, float& lateral)
{
    if (!sources.Open()) return false;
    XMFLOAT3 a, b; sources.Ends(a, b);
    const float dx = b.x-a.x, dz = b.z-a.z, lengthSq = dx*dx+dz*dz;
    if (lengthSq < 0.01f) return false;
    t = ((point.x-a.x)*dx+(point.z-a.z)*dz)/lengthSq;
    lateral = ((point.x-a.x)*dz-(point.z-a.z)*dx)/std::sqrt(lengthSq);
    return t >= 0.0f && t <= 1.0f && std::abs(lateral) <= sources.Width()*0.5f;
}

template<class Sources>
XMFLOAT3 NavalGangwayPointOriginalCpu(const Sources& sources, float t, float lateral)
{
    XMFLOAT3 a, b; sources.Ends(a, b);
    const float dx=b.x-a.x, dz=b.z-a.z, length=std::max(0.01f, std::sqrt(dx*dx+dz*dz));
    return {a.x+dx*t+dz/length*lateral, a.y+(b.y-a.y)*t, a.z+dz*t-dx/length*lateral};
}

template<class Sources>
bool NavalGangwaySupportOriginalCpu(const Sources& sources, const XMFLOAT3& point, float maxY, float& y)
{
    float t=0.0f, lateral=0.0f;
    if (!sources.Coordinates(point,t,lateral)) return false;
    y=sources.Point(t,lateral).y;
    return y<=maxY && point.y>=y-0.18f;
}

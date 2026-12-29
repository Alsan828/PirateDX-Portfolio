#pragma once

#include "pirate_render_naval_hud_original_cpu.h"
#include "pirate_voyage_hud_ink_dx11.h"

// One synchronous original producer. The actual game/functions below are read
// at this call; the sink supplies only backend-free palette/text/quad emission.
// No copied GameState or native-only battle formatter is maintained.
namespace NavalHud
{
using Palette=PirateRender::OriginalNavalHudPaletteCpu;
template<class DrawSink> class OriginalProducerCpu
{
    DrawSink& draw;
    static constexpr float margin=0.018f;
    float HudAspectX() const {return draw.Aspect();}
    float HudXFromY(float value) const {return value*HudAspectX();}
    float Width() const {return g_navalWheel.open ? std::min(.239f,.5f-HudXFromY(.36f)-2*margin) : std::min(.254f,HudXFromY(.402f));}
    float Padding() const {return HudXFromY(0.014f);}
    void Begin() {draw.Begin();}
    void Text(float x,float y,float width,const std::wstring& text,Palette color,float height=0.018f)
    {draw.Text(x,y,width,text,color,height);}
    void Text(float x,float y,float width,const char* label,Palette color,float height=0.018f)
    {Text(x,y,width,ThemedHudWideText(label),color,height);}
public:
    explicit OriginalProducerCpu(DrawSink& sink):draw(sink) {}
void Card(float x, float y, float width, float height, Palette accent)
{
    draw.Face(x,y,width,height,accent);
}

void Meter(float x, float y, float width, float ratio, Palette color)
{
    draw.ProgressBar(Palette::GridDisabled, color, x, y, width, .008f, Clamp01(ratio));
}

void Row(float x, float y, float width, const char* label, const std::wstring& value,
    Palette color = Palette::Reload)
{
    Text(x, y, width * 0.44f, label, Palette::Reload);
    Text(x + width * 0.47f, y, width * 0.53f, value, color);
}

void OwnShip(bool showOrders=false)
{
    const float x = margin, w = Width(), p = Padding(), inner = w - p * 2.f;
    const float hull = Clamp01(float(g_game.ship.hull) / std::max(1, MaxHull()));
    const Palette hullColor = hull < .30f ? Palette::Enemy : Palette::Hull;
    Card(x,.666f,w,showOrders?.321f:.174f,hullColor);
    if(showOrders)
        draw.Quad(Palette::BrassDim,x+p,.840f,inner,.0012f,.46f);
    const float crest=HudXFromY(.035f);
    draw.Mark(SaltwakeHud::Mark::Ship,x+p+crest*.50f,.694f,.057f);
    Text(x+p+crest+HudXFromY(.007f),.678f,inner*.52f,"YOUR SHIP",Palette::Gold,.023f);
    Text(x+p+inner*.66f,.683f,inner*.34f,ShipBattlePhaseName(g_game.shipBattlePhase),Palette::Reload,.018f);
    Row(x+p,.716f,inner,"HULL",FormatThemedHudWideText("%d / %d",std::max(0,g_game.ship.hull),MaxHull()),hullColor);
    Meter(x+p,.745f,inner,hull,hullColor);
    Row(x+p,.761f,inner,"RIGGING",FormatThemedHudWideText("%d%%",
        int(Clamp01(g_game.playerRigging/std::max(1.f,g_game.playerMaxRigging))*100.f)),Palette::Crew);
    Text(x+p,.797f,inner,FormatThemedHudWideText("FLOOD %d%%   LEAKS %d",
        int(Clamp01(g_game.playerFlooding)*100.f),ActiveHullDamageSpotCount()),
        g_game.playerFlooding>.10f || ActiveHullDamageSpotCount()>0 ? Palette::Enemy : Palette::Reload,.017f);
}

void Batteries(float top)
{
    const float w=Width(),x=1.f-margin-w,p=Padding(),inner=w-2.f*p;
    draw.Mark(SaltwakeHud::Mark::Cannon,x+p+HudXFromY(.020f),top+.028f,.053f);
    Text(x+p+HudXFromY(.049f),top+.011f,inner-HudXFromY(.049f),"BATTERIES",Palette::Gold,.023f);
    int row = 0;
    const bool hasAmmo = g_game.ship.roundShot + g_game.ship.chainShot + g_game.ship.grapeShot > 0;
    for (const BroadsideSide side : {BroadsideSide::Port, BroadsideSide::Starboard})
    {
        const int mounted = MountedCannonCountForSide(side);
        const int staffed = NavalRuntimeActive() ? NavalStaffedCannonCount(side) : ActiveCannonCrewCount(side);
        const BroadsideRuntime& broadside = side == BroadsideSide::Port ? g_game.portBroadside : g_game.starboardBroadside;
        const int ready = hasAmmo ? (NavalRuntimeActive() ? NavalReadyCannonCount(side)
            : (broadside.reload <= 0.05f ? mounted : 0)) : 0;
        const bool unstaffed = NavalRuntimeActive() && staffed == 0;
        const float y = top+.051f + static_cast<float>(row++) * .034f;
        Text(x + p, y, inner * 0.38f, BroadsideSideName(side), Palette::Reload);
        Text(x + p + inner * 0.40f, y, inner * 0.60f,
            mounted == 0 ? ThemedHudWideText("NO CANNONS") :
            (!hasAmmo ? ThemedHudWideText("NO AMMO") : (unstaffed ? ThemedHudWideText("CREW NOT AT GUNS") :
            FormatThemedHudWideText("READY %d / %d", ready, mounted))),
            mounted > 0 && (!hasAmmo || unstaffed) ? Palette::Enemy : (ready > 0 ? Palette::Hull : Palette::Gold));
    }
    // Keep localized ammunition labels independent of the live counts.
    const float ammoW = inner / 3.0f;
    const char* ammoLabels[]{"ROUND SHOT", "CHAIN SHOT", "GRAPE SHOT"};
    const int stocks[]{g_game.ship.roundShot, g_game.ship.chainShot, g_game.ship.grapeShot};
    for (int i = 0; i < 3; ++i)
    {
        const float ax = x + p + static_cast<float>(i) * ammoW;
        Text(ax, top+.119f, ammoW * 0.94f, ammoLabels[i], Palette::Reload, 0.017f);
        Text(ax, top+.141f, ammoW * 0.94f, std::to_wstring(stocks[i]),
            stocks[i] > 0 ? Palette::Gold : Palette::Enemy, 0.023f);
    }
}

void Enemies(bool compact = false)
{
    const float w = compact ? std::min(0.200f, HudXFromY(0.300f)) : Width();
    const float x = 1.0f - margin - w, p = Padding(), inner = w - p * 2.0f;
    float y = 0.080f;
    for (int i = 0; i < kMaxShipBattleEnemyShips; ++i)
    {
        const ShipBattleEnemyShip* enemy = ActiveShipBattleEnemy(i, g_game);
        if (!enemy) continue;
        const bool sinking = IsShipBattleEnemySinking(*enemy);
        const bool focused = NavalRuntimeActive() && g_navalCommand.focusTarget == i;
        Palette color = sinking || enemy->surrendered ? Palette::Reload : Palette::Enemy;
        if (compact)
        {
            // Creature combat needs a target's health and distance, not its crew or rigging.
            Card(x, y, w, 0.058f, focused ? Palette::Gold : color);
            Text(x + p, y + 0.010f, inner * 0.44f,
                FormatThemedHudWideText(focused ? "TARGET SHIP %d" : "ENEMY SHIP %d", i + 1),
                focused ? Palette::Gold : Palette::Reload, 0.016f);
            Text(x + p + inner * 0.47f, y + 0.010f, inner * 0.31f,
                FormatThemedHudWideText("%d / %d", std::max(0, enemy->hull), std::max(1, enemy->maxHull)),
                color, 0.016f);
            Text(x + p + inner * 0.82f, y + 0.010f, inner * 0.18f,
                FormatThemedHudWideText("%d m", static_cast<int>(ShipBattleEnemyDistance(*enemy) + 0.5f)),
                Palette::Reload, 0.016f);
            Meter(x + p, y + 0.042f, inner,
                static_cast<float>(std::max(0, enemy->hull)) / std::max(1, enemy->maxHull), color);
            y += 0.070f;
            continue;
        }
        draw.Quad(focused?Palette::Gold:color,x+HudXFromY(.0045f),y+.016f,HudXFromY(.0025f),.024f);
        draw.Mark(SaltwakeHud::Mark::Hostile,x+p+HudXFromY(.015f),y+.025f,.048f);
        Text(x+p+HudXFromY(.038f),y+.013f,inner*.60f-HudXFromY(.038f),
            FormatThemedHudWideText(focused ? "TARGET SHIP %d" : "ENEMY SHIP %d", i + 1),
            focused ? Palette::Gold : Palette::Reload, 0.020f);
        Text(x + p + inner * 0.67f, y + 0.014f, inner * 0.33f,
            FormatThemedHudWideText("%d m", static_cast<int>(ShipBattleEnemyDistance(*enemy) + 0.5f)), Palette::Reload);
        Text(x + p, y + 0.043f, inner * 0.50f,
            sinking ? "SINKING" : (enemy->surrendered ? "SURRENDERED" :
            (enemy->cannons > 0 ? "ARMED BOARDER" : "UNARMED BOARDER")), color);
        Text(x + p + inner * 0.54f, y + 0.043f, inner * 0.46f,
            FormatThemedHudWideText("%d / %d", std::max(0, enemy->hull), std::max(1, enemy->maxHull)), color);
        Meter(x + p, y + 0.071f, inner,
            static_cast<float>(std::max(0, enemy->hull)) / std::max(1, enemy->maxHull), color);
        const char* mageStatus = NavalRuntimeActive() ? NavalWindMageStatus(i) : nullptr;
        Text(x + p, y + 0.090f, inner, mageStatus ? ThemedHudWideText(mageStatus) :
            FormatThemedHudWideText("RIG %d%%   MORALE %d%%",
                static_cast<int>(Clamp01(enemy->rigging / std::max(1.0f, enemy->maxRigging)) * 100.0f),
                static_cast<int>(Clamp01(enemy->morale) * 100.0f)), Palette::Reload, 0.016f);
        draw.Quad(Palette::BrassDim,x+p,y+.120f,inner,.0012f,.46f);
        y += 0.126f;
    }
}

void Orders()
{
    const float x = margin, w = Width(), p = Padding(), inner = w - 2.0f * p;
    if (PlayerCannonActive())
    {
        draw.ControlHints(x+p,.870f,inner,.026f,{{"LMB","FIRE"},{"","MOUSE AIM"}});
        draw.ControlHints(x+p,.904f,inner,.024f,{{"E/ESC","LEAVE GUN"},{"C","ORDERS"}});
        const ShipStation* station=PlayerCannonStation();
        const float cooldown=station ? station->cannonCooldownRemaining : 0.0f;
        Text(x+p,.925f,inner,PlayerCannonProtectedTarget()?"SAFETY: BOARDING / FRIENDLIES":
            (g_game.ship.roundShot<=0?"NO ROUND SHOT":
            (cooldown>0.0f?"COOLDOWN":
            (OwnShipIsWarship() && station && !station->cannonLoaded?"LOADING":"READY"))),Palette::Crew,.017f);
        Text(x+p,.955f,inner,FormatThemedHudWideText("ROUND %d / %.1fs",g_game.ship.roundShot,cooldown),Palette::Reload,.017f);
    }
    else if (NavalRuntimeActive())
    {
        const int deckShip = g_navalCaptainLocation.supportedShip - 1;
        const bool onEnemyDeck = deckShip >= 0 && deckShip < kMaxShipBattleEnemyShips;
        draw.ControlHints(x+p,.870f,inner,.026f,{{"C","HOLD FOR ORDERS"}});
        Text(x + p, .894f, inner, kNavalOrderLabels[static_cast<int>(g_navalCommand.intent)], Palette::Reload);
        Text(x + p, .925f, inner, onEnemyDeck ? "FRIENDLY CANNONS HOLD" : NavalControlLabel(), Palette::Crew, .017f);
        if (onEnemyDeck)
        {
            int guards = 0;
            for (const FootUnit& unit : g_game.footUnits)
                if (unit.team == UnitTeam::Enemy && unit.alive && unit.hostile && unit.navalHomeShip == deckShip + 1) ++guards;
            Text(x + p, .955f, inner, FormatThemedHudWideText("ENEMY DECK %d / GUARDS %d", deckShip + 1, guards),
                Palette::Reload, .017f);
        }
        else Text(x + p, .955f, inner, NavalCaptainPlaceLabel(), Palette::Reload, .017f);
    }
    else
    {
        Text(x + p, .860f, inner, FireDoctrineName(g_game.fireDoctrine), Palette::Gold, .019f);
        draw.ControlHints(x+p,.904f,inner,.024f,{{"Z","DOCTRINE"},{"F","HOLD FIRE"}});
        draw.ControlHints(x+p,.935f,inner,.024f,{{"J","BOARD"},{"TAB","DECK / HELM"}});
        Text(x + p, .955f, inner, g_game.playerGrappleCooldown <= 0.05f ? "GRAPPLE READY" : "GRAPPLE RECOVERING",
            Palette::Crew, .017f);
    }
}

void Alert()
{
    float grapple = g_game.shipBattleFeedback.enemyGrappleProgress;
    for (int i = 0; i < kMaxShipBattleEnemyShips; ++i)
        if (const ShipBattleEnemyShip* enemy = ActiveShipBattleEnemy(i, g_game))
            if (!IsShipBattleEnemySinking(*enemy) && enemy->role == EnemyShipRole::Assault)
                grapple = std::max(grapple, Clamp01(enemy->grappleTimer / 2.6f));
    const int fire = static_cast<int>(Clamp01(g_game.shipBattleFirePressure / 4.0f) * 100.0f);
    bool crossing = false;
    for (const FootUnit& unit : g_game.footUnits)
        crossing |= unit.alive && unit.health > 0 && unit.team == UnitTeam::Enemy && unit.navalGangwayCrossing;
    float hostileWind = 0.0f;
    const FootUnit* windMage = StrongestNavalWindMage(hostileWind);
    const char* warning = nullptr;
    if (g_game.shipGrounded) warning = "GROUNDED - REVERSE TOWARD DEEP WATER";
    else if (g_game.shipBattleFeedback.collisionWarning > 0.35f) warning = "BRACE FOR IMPACT";
    else if (g_game.shipBattleFeedback.boarderCount > 0) warning = "ENEMY BOARDERS ON DECK";
    else if (crossing) warning = "ENEMIES CROSSING THE GANGWAY";
    else if (g_game.shipBattleArrowWarning > 0.0f) warning = "INCOMING ARROWS - TAKE COVER";
    else if (grapple > 0.05f) warning = "ENEMY GRAPPLING - BREAK AWAY";
    else if (windMage && hostileWind > 0.05f) warning = "HOSTILE WIND / SHOOT THE MAGE OR LEAVE 60 m";
    else if (fire > 0) warning = "FIRE ON DECK";
    else if (g_game.playerFlooding > 0.10f) warning = "TAKING ON WATER";
    else if (g_game.ship.hull < MaxHull() * 0.3f) warning = "HULL CRITICAL - REPAIR NOW";
    else if (g_game.shipGroundingAmount > 0.16f) warning = "SHALLOW WATER";
    if (!warning) return;
    const float w = std::min(0.44f, HudXFromY(0.64f)), x = 0.5f - w * 0.5f, p = Padding();
    Card(x, 0.071f, w, 0.067f, Palette::Enemy);
    Text(x + p, 0.082f, w - 2.0f * p, warning, Palette::Enemy, 0.021f);
    Text(x + p, 0.113f, w - 2.0f * p,
        FormatThemedHudWideText("FIRE %d%%   BOARDERS %d   GRAPPLE %d%%", fire,
            g_game.shipBattleFeedback.boarderCount, static_cast<int>(Clamp01(grapple) * 100.0f)),
        Palette::Reload, 0.015f);
}

void CrewDetails()
{
    const int count = std::min(ActiveCrewCount(), static_cast<int>(g_navalCrewTasks.size()));
    const float w = Width(), x = 1.0f - margin - w, p = Padding(), inner = w - 2.0f * p;
    Card(x, 0.080f, w, 0.120f + static_cast<float>(std::max(1, count)) * 0.056f, Palette::Gold);
    Text(x + p, 0.094f, inner, "CREW STATIONS", Palette::Gold, 0.022f);
    Text(x + p, 0.130f, inner, FormatThemedHudWideText("SUPPLIES %d   LEAKS %d",
        g_game.shipMaterials, ActiveHullDamageSpotCount()), Palette::Reload);
    Text(x + p, 0.160f, inner, NavalRepairStatusLabel(),
        g_navalRepairStatus == NavalRepairStatus::NoMaterials || g_navalRepairStatus == NavalRepairStatus::NoPath ||
        g_navalRepairStatus == NavalRepairStatus::NoWorker ? Palette::Enemy : Palette::Crew, 0.016f);
    if (count == 0) Text(x + p, 0.209f, inner, "NO CREW ABOARD", Palette::Reload);
    for (int i = 0; i < count; ++i)
    {
        const CrewMember& member = g_game.crewMembers[static_cast<size_t>(i)];
        const NavalCrewTask& task = g_navalCrewTasks[static_cast<size_t>(i)];
        const float y = 0.202f + static_cast<float>(i) * 0.056f;
        const FootUnit* actor = NavalCrewActor(i);
        const bool alive = member.health > 0 && actor && actor->alive && actor->crewLifeState == CrewCombatLifeState::Active;
        Palette color = alive ? Palette::Reload : Palette::Enemy;
        Text(x + p, y, inner * 0.62f, ThemedHudWideText(member.name), color);
        Text(x + p + inner * 0.66f, y, inner * 0.34f,
            FormatThemedHudWideText("%d / %d", std::max(0, member.health), member.maxHealth), color, 0.016f);
        std::wstring taskLabel = ThemedHudWideText(alive ? (actor && NavalCrewAssignedDefence(*actor) ? "DEFENDING DECK" : NavalCrewTaskLabel(i)) : "UNAVAILABLE");
        if (alive && g_navalTestRunConfig.diagnostics)
        {
            if (task.stationId != 0)
                taskLabel = FormatThemedHudWideText("%ls / GUN %llu", taskLabel.c_str(),
                    static_cast<unsigned long long>(task.stationId));
            else if (task.repairSpot >= 0)
                taskLabel = FormatThemedHudWideText("%ls / PATCH %d", taskLabel.c_str(), task.repairSpot + 1);
        }
        Text(x + p, y + 0.023f, inner * 0.70f, taskLabel,
            alive && task.state == NavalCrewTaskState::Blocked ? Palette::Enemy : color, 0.015f);
        if (alive && (task.state == NavalCrewTaskState::Loading || task.state == NavalCrewTaskState::Repairing))
        {
            const float duration = task.state == NavalCrewTaskState::Loading ? 3.0f : std::max(0.001f, task.workDuration);
            Meter(x + p + inner * 0.73f, y + 0.030f, inner * 0.27f, task.workSeconds / duration, Palette::Gold);
        }
    }
}

void TacticalDetails()
{
    OwnShip();
    const float x = margin, w = Width(), p = Padding(), inner = w - p * 2.0f;
    Card(x, 0.405f, w, 0.203f, Palette::Crew);
    Text(x + p, 0.419f, inner, "SAILING CONDITIONS", Palette::Gold, 0.020f);
    const WeatherState weather = WeatherStateAtTime(GameClockSeconds());
    const float degrees = std::atan2(g_game.windDirection.x, g_game.windDirection.y) * 57.2958f;
    Text(x + p, 0.455f, inner, FormatThemedHudWideText("WIND %03d DEG   %d%%",
        static_cast<int>(std::fmod(degrees + 360.0f, 360.0f)),
        static_cast<int>(std::max(weather.wind, g_game.windStrength) * 100.0f)), Palette::Reload);
    Text(x + p, 0.485f, inner, FormatThemedHudWideText("GUST %d%%   FATIGUE %d%%",
        static_cast<int>(g_game.windGust * 100.0f), static_cast<int>(Clamp01(g_game.cannonCrewFatigue) * 100.0f)), Palette::Reload);
    Text(x + p, 0.515f, inner, NavalCaptainPlaceLabel(), Palette::Crew, 0.016f);
    Text(x + p, 0.543f, inner, NavalControlLabel(), Palette::Reload, 0.016f);
    Text(x + p, 0.575f, inner, FormatThemedHudWideText("RELATIVE SPEED %.1f", g_game.shipBattleFeedback.nearestRelativeSpeed),
        Palette::Reload, 0.016f);
}

void CommandWheel()
{
    if (!g_navalWheel.open) return;
    Begin();
    draw.Quad(Palette::Fade, 0.0f, 0.0f, 1.0f, 1.0f,.68f);
    TacticalDetails();
    CrewDetails();
    draw.OrderDial();
    const float headingWidth = std::min(.48f,HudXFromY(.76f));
    draw.Center(.50f,.037f,headingWidth,ThemedHudWideText("CAPTAIN'S ORDERS"),Palette::Gold,.037f,true);
    for (int i=0;i<5;++i)
    {
        const float angle=float(i)*XM_2PI/5.f;
        const float cx=.50f+HudXFromY(std::sin(angle)*.220f);
        const float cy=.50f-std::cos(angle)*.220f;
        const bool enabled=(i!=1 && i!=4) || NavalTargetValid(g_navalWheel.target);
        const bool hovered=enabled && g_navalWheel.hovered==i;
        const float labelWidth=HudXFromY(i==0?.254f:.216f);
        draw.Center(cx,cy-.005f,labelWidth,ThemedHudWideText(kNavalOrderLabels[i]),
            enabled?(hovered?Palette::Gold:Palette::Reload):Palette::BrassDim,.025f,true);
        if(!enabled)
            draw.Center(cx,cy+.032f,labelWidth,ThemedHudWideText("NO TARGET"),Palette::BrassDim,.016f);
    }
    const auto target=NavalTargetValid(g_navalWheel.target) ?
        FormatThemedHudWideText("TARGET SHIP %d",g_navalWheel.target+1) :
        ThemedHudWideText("LOOK AT AN ENEMY SHIP TO TARGET");
    draw.Center(.50f,.094f,headingWidth,target,Palette::Reload,.019f,false);
    const bool validHover=g_navalWheel.hovered>=0 && ((g_navalWheel.hovered!=1&&g_navalWheel.hovered!=4)||
        NavalTargetValid(g_navalWheel.target));
    if(validHover)
        draw.ControlHints(.50f-headingWidth*.5f,.896f,headingWidth,.027f,{{"C","RELEASE TO ORDER"}},true);
    else
        draw.Center(.50f,.883f,headingWidth,ThemedHudWideText("POINT TO SELECT"),Palette::Gold,.023f,true);
    draw.ControlHints(.50f-headingWidth*.5f,.939f,headingWidth,.024f,{{"ESC","CANCEL OR POINT TO CENTER"}},true);

}

void ShipBattleOverlay()
{
    static float entered=-1.f,lastTime=-1.f;
    if (!IsShipBattleActive()){entered=-1.f;return;}
    if(g_navalWheel.open)return;
    if(entered<0.f || lastTime>g_game.timeSeconds)entered=Quiet::Now();
    lastTime=g_game.timeSeconds;
    Begin();
    const float p = Padding();
    if(PirateControlledCreature::OwnsPlayer()) {
        if(Quiet::inspect)Enemies(true);
        if((g_navalTestActive && g_navalTestStage!=NavalTestStage::Battle) ||
            g_game.shipBattlePhase==ShipBattlePhase::VictoryChoice) {
            const float w=std::min(.44f,HudXFromY(.66f)),x=.5f-w*.5f;
            Card(x,.075f,w,.087f,Palette::Gold);
            Text(x+p,.088f,w-2*p,"VICTORY",Palette::Gold,.024f);
            Text(x+p,.129f,w-2*p,"G: CHANGE FORM TO COMPLETE RETURN",Palette::Reload,.020f);
        }
        return;
    }
    if (g_game.shipBattlePhase == ShipBattlePhase::Sighting)
    {
        const bool merchant = g_game.seaEncounter.pending.faction == ShipEncounterFaction::Merchant;
        const float w = std::min(0.44f, HudXFromY(0.66f)), x = 0.5f - w * 0.5f;
        Card(x, 0.075f, w, 0.118f, merchant ? Palette::Crew : Palette::Enemy);
        Text(x + p, 0.088f, w - 2.0f * p,
            merchant ? "MERCHANT SAILS SIGHTED" : (g_game.seaEncounter.pending.namedCaptainIndex >= 0
                ? "NAMED CAPTAIN SIGHTED" : "PIRATE SAILS SIGHTED"), Palette::Gold, 0.023f);
        Text(x + p, 0.124f, w - 2.0f * p, FormatThemedHudWideText("TIER %d   DECIDE IN %d s",
            g_game.seaEncounter.pending.tier, static_cast<int>(std::ceil(std::max(0.0f,
                g_game.seaEncounter.sightingDuration - g_game.seaEncounter.sightingTimer)))), Palette::Reload);
        Text(x + p, 0.161f, w - 2.0f * p,
            merchant ? "1 TRADE   2 SAIL ON" : "1 ENGAGE   2 EVADE   3 PREPARE", Palette::Gold, 0.020f);
        return;
    }
    const bool returningFromTest=g_navalTestActive && g_navalTestStage!=NavalTestStage::Battle;
    const bool showOrders=returningFromTest || g_game.shipBattlePhase!=ShipBattlePhase::VictoryChoice || g_navalVoyageActive;
    const bool details=Quiet::inspect||PlayerCannonActive()||g_navalBoardingCheckGuide;
    if(!details && g_game.shipBattlePhase==ShipBattlePhase::Combat){
        const float age=Quiet::Now()-entered;
        const float alpha=Quiet::Ease(age/.45f)*(1-Quiet::Ease((age-4.3f)/.9f));
        if(alpha>.005f){
            Quiet::Halo(.5f,.108f,.56f,.19f,Quiet::Dim(Quiet::Depth,.69f*alpha));
            Quiet::Type(.5f,.108f,Quiet::L10(L"Hold C   Orders         Hold U   Battle status",
                L"按住 C   下达指令         按住 U   查看战况",L"C 長押し   指示         U 長押し   戦況"),
                .0205f,Quiet::Dim(Quiet::Pearl,alpha),.60f,.5f,.03f,true);
        }
    }
    if(details){
    OwnShip(showOrders);
    int ships=0;
    for(int i=0;i<kMaxShipBattleEnemyShips;++i)if(ActiveShipBattleEnemy(i,g_game))++ships;
    const float batteryTop=.082f+float(ships)*.126f;
    Card(1.f-margin-Width(),.080f,Width(),batteryTop+.187f-.080f,Palette::Gold);
    Enemies();
    Batteries(batteryTop);
    draw.ControlHints(margin+p,.334f,Width()-2.0f*p,.021f,{{"F10","HIDE / SHOW UI"}});
    if (g_navalTestActive && g_navalBoardingCheckGuide && g_navalTestStage == NavalTestStage::Battle)
    {
        int alliedAway = 0, enemyAboard = 0;
        for (const FootUnit& unit : g_game.footUnits)
        {
            if (!unit.alive || unit.health <= 0) continue;
            alliedAway += unit.team == UnitTeam::Ally && unit.navalFrameShip > 0;
            enemyAboard += unit.team == UnitTeam::Enemy && unit.navalFrameShip == 0;
        }
        const float x = margin+p, w = Width()-2.0f*p;
        Text(x,0.578f,w,"HOLD C > BOARD SHIP > RELEASE C",Palette::Gold,0.015f);
        Text(x,0.602f,w,"KEEP BOTH GANGWAY ENDS CLEAR",Palette::Crew,0.015f);
        Text(x,0.626f,w,FormatThemedHudWideText("ON ENEMY DECK: %d / ENEMIES ABOARD: %d",alliedAway,enemyAboard),Palette::Crew,0.015f);
        Text(x,0.650f,w,"C > WITHDRAW: RECALL BOARDERS",Palette::Reload,0.015f);
    }
    }
    if (returningFromTest)
    {
        if(details)Orders();
        const float w = std::min(0.44f, HudXFromY(0.66f)), x = 0.5f - w * 0.5f;
        Card(x, 0.075f, w, 0.112f, Palette::Gold);
        const bool returning = g_navalTestStage == NavalTestStage::Returning;
        const bool sinking = g_navalTestStage == NavalTestStage::WatchingSink;
        Text(x + p, 0.088f, w - 2.0f * p,
            returning ? "VICTORY / RETURN ABOARD" : (sinking ? "VICTORY / SHIPS SINKING" : "VICTORY / CAST OFF"), Palette::Gold, 0.024f);
        int waiting = 0;
        for (const FootUnit& unit : g_game.footUnits)
            if (unit.team == UnitTeam::Ally && unit.navalHomeShip == 0 && unit.crewLifeState != CrewCombatLifeState::Dead &&
                (!NavalCrewOnHomeDeck(unit) || NavalActorRecovering(unit))) ++waiting;
        Text(x + p, 0.127f, w - 2.0f * p,
            returning ? FormatThemedHudWideText("CREW STILL RETURNING: %d", waiting) :
                ThemedHudWideText(sinking ? "WAIT FOR THE WRECKS TO SUBMERGE" : "CLEAR THE SHIPS / SAIL OUT 12 m"), Palette::Reload, 0.019f);
        Text(x + p, 0.158f, w - 2.0f * p,
            returning ? "USE THE GANGWAY OR A LADDER TO RETURN" : (sinking ? "CREW HOLDING POSITION" : NavalControlLabel()), Palette::Crew, 0.016f);
        return;
    }
    if (showOrders && details) Orders();
    if (g_game.shipBattlePhase == ShipBattlePhase::VictoryChoice ||
        (g_game.shipBattlePhase == ShipBattlePhase::Boarding && !HasShipBattleEnemiesAlive()))
    {
        const bool victory = g_game.shipBattlePhase == ShipBattlePhase::VictoryChoice;
        const float w = std::min(0.44f, HudXFromY(0.66f)), x = 0.5f - w * 0.5f;
        Card(x, 0.075f, w, 0.087f, Palette::Gold);
        Text(x + p, 0.088f, w - 2.0f * p, victory ? "VICTORY" : "SECURE THE ENEMY SHIP", Palette::Gold, 0.024f);
        Text(x + p, 0.129f, w - 2.0f * p,
            victory ? (g_game.shipBattleScuttling ? "SHIPS SINKING / WAIT FOR SUBMERSION" :
                (IsShipBattleChoiceOpen() ? "1 SINK   2 LOOT" : "RETURN ABOARD / CAST OFF TO SETTLE")) : "CROSS TO ENEMY HELM AND PRESS E TO SECURE", Palette::Reload, 0.020f);
    }
    else Alert();
}


};

const RenderMesh& MeshDx11(Palette palette)
{
    switch(palette) {
    case Palette::Dark:return g_hudDarkMesh;
    case Palette::BrassDim:return g_hudBrassDimMesh;
    case Palette::Gold:return g_hudGoldMesh;
    case Palette::Reload:return g_hudReloadMesh;
    case Palette::Enemy:return g_hudEnemyMesh;
    case Palette::Crew:return g_hudCrewMesh;
    case Palette::Hull:return g_hudHullMesh;
    case Palette::Panel:return g_hudPanelMesh;
    case Palette::GridDisabled:return g_hudGridDisabledMesh;
    case Palette::Fade:return g_hudFadeMesh;
    }
    throw std::runtime_error("Original naval HUD palette is invalid.");
}

// Preserve the original 128 reusable DX11 glyph slots and language refresh.
// These resources are used only by the unchanged DX11 draw wrapper.
std::array<LocalizedWideHudMeshEntry,128> textSlots;
std::array<GameLanguage,128> slotLanguages{};
struct DrawSinkDx11
{
    void ControlHints(float x,float y,float w,float h,std::initializer_list<PirateControlHint> hints,bool centered=false) const
    { ::DrawControlHints(x,y,w,h,hints,centered); }
    std::size_t nextTextSlot=0;
    float Aspect() const {return HudAspectX();}
    void Begin() {nextTextSlot=0;}
    void Quad(Palette palette,float x,float y,float w,float h,float fade=1) const
    {DrawHudQuad(MeshDx11(palette),x,y,w,h,fade);}
    void Face(float x,float y,float w,float h,Palette accent) const
    {
        const float c=x+w*.5f;
        if(h>.15f){
            if(!g_navalWheel.open)
                Quiet::Halo(c,y+h*.5f,w*2.7f,h*2.6f,Quiet::Dim(Quiet::Depth,.98f));
            Quiet::Rule(x+w*.045f,y,w*.91f,Quiet::Dim(Quiet::Gold,.44f));
        }else{
            Quiet::Halo(c,y+h*.5f,w*1.95f,h*2.64f,Quiet::Dim(Quiet::Depth,.83f));
            if(accent==Palette::Enemy)Quiet::Rule(c-.034f,y,.068f,Quiet::Dim(Quiet::Rust,.85f));
        }
    }
    void Mark(SaltwakeHud::Mark mark,float x,float y,float h) const {SaltwakeHud::Emblem(mark,x,y,h);}
    void OrderDial() const {
        using namespace Quiet;
        Halo(.5f,.5f,X(1.18f),1.18f,Dim(Depth,.71f));
        Rose(.322f,.80f);
        Star(.5f,.50f,.044f,Gold);
        static Motion focus[5];
        for(int k=0;k<5;k++){
            const float a=float(k)*XM_2PI/5;
            const bool ready=(k!=1&&k!=4)||NavalTargetValid(g_navalWheel.target);
            const float glow=focus[k].To(ready&&k==g_navalWheel.hovered?1.f:0.f,.155f);
            const float r=.322f-.010f*glow;
            Star(.5f+X(sinf(a)*r),.50f-cosf(a)*r,.021f+.031f*glow,Dim(Mix(Gold,Pearl,glow),ready?1:.38f));
            if(glow>0)Halo(.5f+X(sinf(a)*.22f),.50f-cosf(a)*.22f,X(.33f),.22f,Dim(Gold,.16f*glow));
        }
    }
    XMFLOAT4 Ink(Palette ink) const
    {
        switch(ink)
        {
        case Palette::Enemy:return SaltwakeHud::textAlarm;
        case Palette::BrassDim:return SaltwakeHud::textMuted;
        case Palette::Crew:case Palette::Hull:return SaltwakeHud::textSea;
        default:return SaltwakeHud::textBone;
        }
    }
    void Center(float x,float y,float width,const std::wstring& text,Palette ink,float height,bool display=false) const
    {
        Quiet::Type(x,y+height*.48f,Quiet::Title(text),height,ink==Palette::Gold?Quiet::Gold:Ink(ink),width,.5f,display?.075f:.028f,true);
    }
    void ProgressBar(Palette track,Palette fill,float x,float y,float w,float h,float value) const
    {
        const auto pigment=fill==Palette::Enemy?SaltwakeHud::Pigment::Coral:
            (fill==Palette::Gold?SaltwakeHud::Pigment::Gold:SaltwakeHud::Pigment::Tide);
        SaltwakeHud::Gauge(pigment,MeshDx11(track),MeshDx11(fill),x,y,w,h,value);
    }
    void Text(float x,float y,float width,const std::wstring& text,Palette palette,float height)
    {
        if(text.empty()||width<=0)return;
        Quiet::Type(x,y+height*.57f,Quiet::Title(text),height*g_hudTextScale,palette==Palette::Gold?Quiet::Gold:Ink(palette),width,0,0,true);
}
};
} // namespace NavalHud

void DrawNavalCommandWheel()
{
    NavalHud::DrawSinkDx11 draw;
    NavalHud::OriginalProducerCpu<NavalHud::DrawSinkDx11>(draw).CommandWheel();
}
void DrawShipBattleOverlay()
{
    NavalHud::DrawSinkDx11 draw;
    NavalHud::OriginalProducerCpu<NavalHud::DrawSinkDx11>(draw).ShipBattleOverlay();
}

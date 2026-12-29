#pragma once

// NB-0: isolated sessions; NB-1 main-deck jobs use pirate_naval_crew.h.
struct NavalTestField
{
    const char* label;
    int NavalTestConfig::* value;
    int minimum;
    int maximum;
    int step;
};

constexpr NavalTestField kNavalTestFields[]{
    {"LOADOUT", &NavalTestConfig::loadout, 0, 2, 1},
    {"CAPTAIN HEALTH %", &NavalTestConfig::playerHealth, 10, 100, 10},
    {"DECK SPAWN", &NavalTestConfig::spawn, 0, 2, 1},
    {"CREW COUNT", &NavalTestConfig::crewCount, 0, 10, 1},
    {"CREW HEALTH %", &NavalTestConfig::crewHealth, 10, 100, 10},
    {"WORK PREFERENCE", &NavalTestConfig::crewRoles, 0, 2, 1},
    {"PLAYER HULL %", &NavalTestConfig::hull, 10, 100, 10},
    {"PLAYER RIGGING %", &NavalTestConfig::rigging, 10, 100, 10},
    {"CANNONS PER SIDE", &NavalTestConfig::cannonPairs, 0, 19, 1},
    {"EACH SHOT TYPE", &NavalTestConfig::ammunition, 0, 300, 10},
    {"REPAIR MATERIALS", &NavalTestConfig::materials, 0, 100, 5},
    {"ENEMY SHIPS", &NavalTestConfig::enemyCount, 0, kMaxShipBattleEnemyShips, 1},
    {"ENEMY TIER", &NavalTestConfig::enemyTier, 1, 4, 1},
    {"BOARDING STYLE", &NavalTestConfig::enemyTactic, 0, 2, 1},
    {"ENEMY HULL %", &NavalTestConfig::enemyHull, 10, 100, 10},
    {"ENEMY CANNONS", &NavalTestConfig::enemyCannons, -1, 19, 1},
    {"FIXED SEED", &NavalTestConfig::seed, 1, 9999, 1},
    {"OPENING DISTANCE", &NavalTestConfig::distance, 40, 160, 10},
    {"ENEMY SIDE", &NavalTestConfig::side, 0, 1, 1},
    {"SHIP HEADING", &NavalTestConfig::heading, 0, 3, 1},
    {"WEATHER PRESET", &NavalTestConfig::weather, 1, kDebugWeatherPresetCount - 1, 1},
    {"PLAYER / HULL GOD MODE", &NavalTestConfig::invulnerable, 0, 1, 1},
    {"INFINITE SHIP SUPPLIES", &NavalTestConfig::infiniteSupplies, 0, 1, 1},
    {"CREW DIAGNOSTICS", &NavalTestConfig::diagnostics, 0, 1, 1},
    {"GUARDS PER SHIP", &NavalTestConfig::enemyGuards, 0, 6, 1},
    {"BOARDING ASSIST", &NavalTestConfig::boardingAssist, 0, 1, 1},
    {"ENEMY RIGGING %", &NavalTestConfig::enemyRigging, 10, 100, 10},
    {"OVERBOARD CREW", &NavalTestConfig::overboardCrew, 0, 10, 1},
    {"WIND MAGE PER SHIP", &NavalTestConfig::enemyWindMage, 0, 1, 1},
    {"PLAYER SHIP", &NavalTestConfig::playerShipKind, 0, 1, 1},
    {"ENEMY SHIP", &NavalTestConfig::enemyShipKind, 0, 1, 1},
};
constexpr int kNavalTestPageCount = (static_cast<int>(std::size(kNavalTestFields)) + 7) / 8;
int NavalTestPageRows() { return std::min(8, static_cast<int>(std::size(kNavalTestFields)) - g_navalTestPage * 8); }
void SetNavalTestPage(int page)
{
    g_navalTestPage = page % kNavalTestPageCount;
    g_navalTestSelection = std::min(g_navalTestSelection, NavalTestPageRows() - 1);
}
constexpr const char* kNavalTestPresetNames[]{"BASIC DUEL", "CREW CHECK", "STORM PAIR", "REPAIR CHECK", "BOARDING [B]", "WARSHIPS [W]"};
constexpr float kNavalTestPresetWidth = 0.100f;
float NavalTestPresetX(int index) { return 0.18f + static_cast<float>(index) * 0.110f; }
bool g_navalWarshipDemoHelmStart = false; // Visible warship preset uses the ordinary helm camera.
bool g_navalBoardingCheckGuide = false; // Presentation only, never changes combat rules.

void SanitizeNavalTestConfig(NavalTestConfig& config)
{
    config.initialBreaches = std::clamp(config.initialBreaches, 0, kHullDamageSpotCount);
    for (const NavalTestField& field : kNavalTestFields)
        config.*(field.value) = std::clamp(config.*(field.value), field.minimum, field.maximum);
    config.overboardCrew = std::min(config.overboardCrew, config.crewCount);
    config.cannonPairs = std::min(config.cannonPairs, config.playerShipKind ? 19 : 2);
    config.enemyCannons = std::min(config.enemyCannons, config.enemyShipKind ? 19 : 4);
    if (config.spawn == 2 && config.enemyCount == 0) config.enemyCount = 1;
}

void AdjustNavalTestField(int index, int direction)
{
    if (index < 0 || index >= static_cast<int>(std::size(kNavalTestFields))) return;
    const NavalTestField& field = kNavalTestFields[index];
    int& value = g_navalTestConfig.*(field.value);
    value = std::clamp(value + direction * field.step, field.minimum, field.maximum);
    if (index == 29) g_navalTestConfig.cannonPairs = value ? 19 : 2;
    if (index == 30) g_navalTestConfig.enemyCannons = value ? 19 : -1;
    SanitizeNavalTestConfig(g_navalTestConfig);
    if (g_navalTestConfig.spawn == 2 && g_navalTestConfig.enemyCount == 0)
    {
        if (index == 2) g_navalTestConfig.enemyCount = 1;
        else g_navalTestConfig.spawn = 0;
    }
}

const char* NavalTestFieldValue(int index)
{
    const int value = g_navalTestConfig.*(kNavalTestFields[index].value);
    if (index == 29 || index == 30) return value ? "WARSHIP (38 GUNS)" : "ADVENTURER";
    if (index == 0)
    {
        constexpr const char* names[]{"SABER AND PISTOL", "DAGGER AND PISTOL", "UNARMED"};
        return names[value];
    }
    if (index == 2) return value == 2 ? "ENEMY DECK" : (value == 0 ? "MAIN DECK" : "HELM DECK");
    if (index == 5)
    {
        constexpr const char* names[]{"MIXED DUTIES", "GUNNERS", "AUTO"};
        return names[value];
    }
    if (index == 13)
    {
        constexpr const char* names[]{"RAIDER", "STEADY", "RUSHER"};
        return names[value];
    }
    if (index == 15 && value < 0) return "MIXED / ARMED + UNARMED";
    if (index == 18) return value == 0 ? "PORT" : "STARBOARD";
    if (index == 20) return DebugWeatherPresetName(value);
    if ((index >= 21 && index <= 23) || index == 25 || index == 28) return value ? "ON" : "OFF";
    static char number[32];
    std::snprintf(number, sizeof(number), "%d", index == 19 ? value * 90 : value);
    return number;
}

void SelectNavalTestPreset(int preset)
{
    g_navalTestConfig = NavalTestConfig{};
    g_navalBoardingCheckGuide = preset == 4;
    g_navalWarshipDemoHelmStart = preset == 5;
    if (preset == 1)
    {
        g_navalTestConfig.enemyCount = 0;
        g_navalTestConfig.diagnostics = 1;
    }
    else if (preset == 2)
    {
        g_navalTestConfig.enemyCount = 2;
        g_navalTestConfig.enemyTier = 2;
        g_navalTestConfig.weather = 6;
    }
    else if (preset == 3)
    {
        g_navalTestConfig.enemyCount = 0;
        g_navalTestConfig.hull = 60;
        g_navalTestConfig.initialBreaches = kHullDamageSpotCount;
        g_navalTestConfig.diagnostics = 1;
    }
    else if(preset==5)
    {
        g_navalTestConfig.playerShipKind=g_navalTestConfig.enemyShipKind=1;
        g_navalTestConfig.cannonPairs=g_navalTestConfig.enemyCannons=18;
        g_navalTestConfig.crewCount=10;g_navalTestConfig.enemyGuards=6;
        g_navalTestConfig.enemyCount=1;g_navalTestConfig.enemyTier=2;
        g_navalTestConfig.ammunition=120;g_navalTestConfig.materials=60;
        g_navalTestConfig.distance=40;g_navalTestConfig.seed=2109;
        g_navalTestConfig.spawn=1;g_navalTestConfig.diagnostics=0;
        g_navalTestConfig.invulnerable=g_navalTestConfig.infiniteSupplies=0;
        g_navalTestPage=g_navalTestSelection=0;
    }
    else if (preset == 4)
    {
        // Ordinary separated ships, with cannon fire disabled by visible setup
        // values so the user can observe the existing physical boarding chain.
        g_navalTestConfig.crewCount = 6;
        g_navalTestConfig.crewRoles = 2;
        g_navalTestConfig.enemyCount = 1;
        g_navalTestConfig.enemyGuards = 3;
        g_navalTestConfig.enemyTactic = static_cast<int>(EnemyShipTactic::Raider);
        g_navalTestConfig.cannonPairs = g_navalTestConfig.enemyCannons = 0;
        g_navalTestConfig.ammunition = 0;
        g_navalTestConfig.distance = 40;
        g_navalTestConfig.spawn = 0;
        g_navalTestConfig.invulnerable = g_navalTestConfig.infiniteSupplies = 0;
        g_navalTestConfig.diagnostics = 1;
        g_navalTestPage = g_navalTestSelection = 0;
        WriteRuntimeDiagnostic("boarding_setup", "revision=boarding-test-20260924 preset=4 user_start_required=1");
    }
}

XMFLOAT3 NavalTestDeckPoint(float sourceX, float sourceZ)
{
    XMFLOAT3 local = FixedShipPoint({sourceX, 1.6f, sourceZ});
    FixedShipLocalSupport(local, (OwnShipIsWarship() ? 5.8f : 2.0f) * kFixedShipAssetScale, local.y);
    return local;
}

#include "pirate_naval_test_original85dw_cpu.h"
struct OriginalNavalTestDx11Backend85dwCpu
{
    void GenerateWorld(std::uint32_t seed)const{::GenerateWorld(seed);}
    void StartPendingShipEncounter(ShipBattlePhase phase)const{::StartPendingShipEncounter(phase);}
    void RebuildShipDeckColliders()const{::RebuildShipDeckColliders();}
    void AddWorldShipDeckColliders()const{::AddWorldShipDeckColliders();}
    void CapturePointer(bool capture)const{::CaptureMouse(g_renderer.hwnd,capture);}
    void SetWindowTitle()const{::SetWindowTitle();}
};
void PrepareNavalTestWorld()
{
    EndNavalColossusForms();
    OriginalNavalTestDx11Backend85dwCpu backend;
    PirateNavalTestOriginal85dwCpu::PrepareNavalTestWorld(backend);
}

void StartPreparedNavalTest()
{
    // The direct menu entry bypasses the voyage's appearance setup. Prepare
    // the same authored action bindings before first-person throw sampling.
    PrepareCaptainAppearanceRuntime();
    OriginalNavalTestDx11Backend85dwCpu backend;
    PirateNavalTestOriginal85dwCpu::StartPreparedNavalTest(backend);
    PrepareNavalColossusForms();
    if(g_navalWarshipDemoHelmStart&&g_navalTestRunConfig.spawn==1&&g_navalTestRunConfig.playerShipKind==1)EnterShipSteering();
}

#include "pirate_naval_test_exit_original85ec_cpu.h"
void FinishNavalTest(const wchar_t* message)
{
    if (!g_navalTestActive || g_navalTestFinished) return;
    EndNavalColossusForms();
    struct Backend {void CapturePointer(bool capture)const{CaptureMouse(g_renderer.hwnd,capture);}} backend;
    PirateNavalTestExitOriginal85ecCpu::FinishNavalTest(backend,message);
}

bool NavalSurvivorsReturned()
{
    if(PirateControlledCreature::OwnsPlayer())return false;
    if (g_navalCaptainLocation.supportedShip != 0 || g_game.jumpVelocity != 0.0f ||
        g_game.playerClimbingShipLadder || g_game.playerGrappleActive) return false;
    for (const FootUnit& unit : g_game.footUnits)
    {
        if (unit.team != UnitTeam::Ally || unit.navalHomeShip != 0 || unit.crewLifeState == CrewCombatLifeState::Dead) continue;
        if (!NavalCrewOnHomeDeck(unit) || NavalActorRecovering(unit)) return false;
    }
    return true;
}

void BeginNavalTestReturn()
{
    if (!g_navalTestActive || g_navalTestFinished || g_navalTestStage != NavalTestStage::Battle) return;
    g_navalTestStage = NavalTestStage::Returning;
    g_game.shipBattlePhase = ShipBattlePhase::VictoryChoice;
    g_game.shipBattleWon = true;
    for (ShipBattleEnemyShip& enemy : g_game.enemyShips)
    {
        if (!enemy.active || IsShipBattleEnemySinking(enemy)) continue;
        enemy.surrendered = true;
        enemy.worldVelocity = enemy.velocity = {};
        enemy.reload = 999.0f;
    }
    for (FootUnit& unit : g_game.footUnits)
        if (unit.team == UnitTeam::Enemy) unit.hostile = false;
    g_navalCommand.focusTarget = -1;
    g_navalCommand.intent = NavalSailingIntent::Withdraw;
    g_navalCommand.pickupWaiting = false;
    g_navalCommand.withdrawalYaw = g_game.shipYaw;
    // Preserve the gangway and the physical crew, including anyone in water.
    g_navalConnection.releaseRequested = false;
    LogMessage(L"Enemy defeated. Return aboard; the crew will cast off once everyone is back.");
}

void UpdateNavalTestReturn(float dt)
{
    if (g_navalTestStage == NavalTestStage::Battle || dt <= 0.0f) return;
    UpdateNavalCaptainLocation();
    const bool returned = NavalSurvivorsReturned();
    if (!returned)
    {
        g_navalTestStage = NavalTestStage::Returning;
        g_navalDisengageStableTime = 0.0f;
        g_navalCommand.intent = NavalSailingIntent::Withdraw;
        g_navalConnection.releaseRequested = false;
        // If the captain arrived by grapple or ladder, create a real pickup
        // connection to that deck rather than teleporting them back at victory.
        const int target = g_game.playerClimbingShipLadder ? g_game.playerBoardShipTarget - 1 :
            g_navalCaptainLocation.supportedShip - 1;
        if (target >= 0 && target < kMaxShipBattleEnemyShips &&
            (g_navalConnection.phase == NavalConnectionPhase::None || !NavalConnectionTargetValid()))
            StartNavalConnectionToShip(target);
        return;
    }
    if (g_navalTestStage == NavalTestStage::WatchingSink)
    {
        bool finished = true;
        for (const ShipBattleEnemyShip& enemy : g_game.enemyShips)
            if (enemy.active && !NavalEnemyFullySubmerged(enemy)) finished = false;
        if (finished) FinishNavalTest(L"Naval test won: everyone aboard, enemy ships fully sunk.");
        return;
    }
    if (g_navalTestStage == NavalTestStage::Returning)
    {
        g_navalTestStage = NavalTestStage::Disengaging;
        g_navalDisengageStart = g_game.shipPosition;
        g_navalDisengageStableTime = 0.0f;
        g_navalCommand.intent = NavalSailingIntent::Withdraw;
        // Sail along the existing berth heading, not sideways through a hull.
        g_navalCommand.withdrawalYaw = g_game.shipYaw;
        LogMessage(L"Everyone aboard. Casting off and leaving the battle area.");
    }
    g_navalConnection.releaseRequested = true;
    bool clear = g_navalConnection.phase == NavalConnectionPhase::None &&
        Length2D(g_game.shipPosition, g_navalDisengageStart) >= 12.0f;
    for (const ShipBattleEnemyShip& enemy : g_game.enemyShips)
        if (enemy.active && Length2D(g_game.shipPosition, enemy.worldPosition) < 18.0f) clear = false;
    g_navalDisengageStableTime = clear ? g_navalDisengageStableTime + dt : 0.0f;
    if (g_navalDisengageStableTime >= 1.0f)
    {
        g_navalTestStage = NavalTestStage::WatchingSink;
        for (ShipBattleEnemyShip& enemy : g_game.enemyShips)
        {
            if (!enemy.active || IsShipBattleEnemySinking(enemy)) continue;
            const XMFLOAT3 blast = NavalTransformPoint(FixedShipPoint({0.0f, 1.4f, 0.0f}), NavalEnemyWorldMatrix(enemy));
            SinkShipBattleEnemy(enemy, ShipVisualWorldToLocal(blast, g_game.shipPosition, g_game.shipYaw));
        }
        LogMessage(L"Clear of the blast. Scuttling captured ships; watch them go under.");
    }
}

void UpdateNavalTestSession(float dt)
{
    if (g_navalTestFinished) return;
    if (g_navalTestRunConfig.infiniteSupplies)
    {
        g_game.ship.roundShot = g_game.ship.chainShot = g_game.ship.grapeShot = 9999;
        g_game.shipMaterials = 9999;
    }
    if (g_navalTestRunConfig.invulnerable)
    {
        g_game.playerHealth = g_game.playerMaxHealth;
        g_game.ship.hull = MaxHull();
    }
    if (g_game.playerHealth <= 0 || g_game.ship.hull <= 0)
        FinishNavalTest(L"Naval test defeated. Restart or change setup.");
    else if (!g_game.pauseMenuOpen && !g_navalWheel.open)
    {
        if (g_game.shipBattlePhase == ShipBattlePhase::VictoryChoice && g_navalTestStage == NavalTestStage::Battle)
            BeginNavalTestReturn();
        UpdateNavalTestReturn(dt);
    }
}

void LeaveNavalTest(bool returnToSetup)
{
    EndNavalColossusForms();
    struct Backend
    {
        void GenerateWorld(uint32_t seed)const {::GenerateWorld(seed);}
        void RebuildShipDeckColliders()const {::RebuildShipDeckColliders();}
        void CapturePointer(bool capture)const {CaptureMouse(g_renderer.hwnd,capture);}
    } backend;
    PirateNavalTestExitOriginal85ecCpu::LeaveNavalTest(backend,returnToSetup);
}

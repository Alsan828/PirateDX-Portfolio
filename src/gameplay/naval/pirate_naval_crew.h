#pragma once
inline int g_navalDeckNavigationShip=0;
inline ShipHullKind NavalDeckNavigationHullKind() {return NavalShipHullKind(g_navalDeckNavigationShip);}
#include "pirate_naval_obstacle_cache.h"

// NB-1: main-deck posts. FootUnit owns health and the local pose;
// CrewMember/deckCrewPositions are mirrors for menus, never a second actor.
enum class NavalCrewTaskState { Moving, Loading, Ready, Repairing, Helming, Mooring, Guarding, Blocked, Fighting, Unavailable };
struct NavalCrewTask
{
    uint64_t stationId = 0; // Same ID domain as ShipStation; zero means no post.
    int repairSpot = -1;
    bool helm = false;
    bool boarding = false;
    uint64_t repairRevision = 0;
    float workDuration = 3.0f;
    XMFLOAT3 target{};
    NavalCrewTaskState state = NavalCrewTaskState::Moving;
    float workSeconds = 0.0f;
    float retrySeconds = 0.0f;
    float stalledSeconds = 0.0f;
    std::vector<XMFLOAT3> path;
};
std::array<NavalCrewTask, 10> g_navalCrewTasks;
std::array<bool, 10> g_navalCrewDefenders{};
std::array<XMFLOAT3, 10> g_navalGuardPoints;
struct NavalDeckNode { XMFLOAT3 point{}; bool valid = false; std::vector<int> links; };
std::vector<NavalDeckNode> g_navalDeckNodes;
struct NavalDeckPathTree { int start = -1; std::vector<int> parent; };
std::array<NavalDeckPathTree,16> g_navalDeckPathTrees;
size_t g_navalDeckPathTreeNext = 0;
struct NavalDeckNavigationStorage
{
    std::vector<NavalDeckNode> nodes;
    std::array<NavalDeckPathTree,16> trees;
    size_t next=0;
    ShipHullKind hullKind=ShipHullKind::Adventurer;
};
std::array<NavalDeckNavigationStorage,kMaxShipBattleEnemyShips+1> g_navalDeckNavigationStorage;
enum class NavalRepairStatus { Idle, Working, NoMaterials, PlayerWorking, NoWorker, NoPath };
NavalRepairStatus g_navalRepairStatus = NavalRepairStatus::Idle;
float g_navalRepairDispatchTimer = 0.0f;
float g_navalHelmDispatchTimer = 0.0f;
constexpr float kNavalCrewStepHeight = 0.17f;

float NavalCrewPathRetryDelay(int crewIndex)
{
    // Spread retries after a shared blockage; successful movement, combat and
    // first-time orders still update immediately. At most 0.225s extra delay.
    return 1.0f + 0.025f * static_cast<float>(std::clamp(crewIndex,0,9));
}

bool NavalCrewAssignedDefence(const FootUnit& unit)
{
    return NavalRuntimeActive() && unit.crewIndex >= 0 && unit.crewIndex < ActiveCrewCount() &&
        g_navalCrewDefenders[static_cast<size_t>(unit.crewIndex)];
}

void AssignNavalDeckDefenders()
{
    const auto previous = g_navalCrewDefenders;
    g_navalCrewDefenders = {};
    int threats = 0;
    for (const FootUnit& enemy : g_game.footUnits)
        if (enemy.team == UnitTeam::Enemy && enemy.alive && enemy.health > 0 && enemy.hostile && enemy.navalFrameShip == 0)
            ++threats;
    int available = 0;
    bool helmReserved = g_game.mode == PlayerMode::ShipSteering;
    for (const FootUnit& unit : g_game.footUnits)
        if (unit.team == UnitTeam::Ally && unit.alive && unit.health > 0 && unit.crewIndex >= 0 &&
            unit.crewIndex < ActiveCrewCount() && unit.crewLifeState == CrewCombatLifeState::Active && NavalCrewOnHomeDeck(unit) && unit.navalBoardingDestination < 0)
        {
            const NavalCrewTask& task = g_navalCrewTasks[static_cast<size_t>(unit.crewIndex)];
            helmReserved |= task.helm;
            if (!task.helm && !task.boarding) ++available;
        }
    const int defenders = std::min(std::min(2, threats), std::max(0, available - (helmReserved ? 0 : 1)));
    for (int slot = 0; slot < defenders; ++slot)
    {
        int best = -1;
        float score = 1e30f;
        for (const FootUnit& unit : g_game.footUnits)
        {
            if (unit.team != UnitTeam::Ally || !unit.alive || unit.health <= 0 || unit.crewIndex < 0 ||
                unit.crewIndex >= ActiveCrewCount() || unit.crewLifeState != CrewCombatLifeState::Active ||
                !NavalCrewOnHomeDeck(unit) || NavalActorRecovering(unit) || unit.navalBoardingDestination >= 0) continue;
            const int i = unit.crewIndex;
            const NavalCrewTask& task = g_navalCrewTasks[static_cast<size_t>(i)];
            if (g_navalCrewDefenders[static_cast<size_t>(i)] || task.helm || task.boarding) continue;
            float distance = 1e30f;
            for (const FootUnit& enemy : g_game.footUnits)
                if (enemy.team == UnitTeam::Enemy && enemy.alive && enemy.health > 0 && enemy.hostile && enemy.navalFrameShip == 0)
                    distance = std::min(distance, Length2D(unit.position, enemy.position));
            const float candidate = distance + (task.repairSpot >= 0 ? 8.0f : task.stationId != 0 ? 4.0f : 0.0f) -
                (previous[static_cast<size_t>(i)] ? 3.0f : 0.0f);
            if (candidate < score) { score = candidate; best = i; }
        }
        if (best >= 0) g_navalCrewDefenders[static_cast<size_t>(best)] = true;
    }
}

bool NavalCrewOwnsMovement(const FootUnit& unit)
{
    return NavalRuntimeActive() && !NavalRuntimeFinished() &&
        !NavalCrewMotionInterrupted(unit) && NavalCrewOnHomeDeck(unit) && unit.navalBoardingDestination < 0 &&
        (g_navalVoyageActive || g_game.crewCommand == CrewCommand::Hold) &&
        !NavalCrewAssignedDefence(unit) && !NavalHomeDeckThreatened(unit);
}

FootUnit* NavalCrewActor(int index)
{
    for (FootUnit& unit : g_game.footUnits)
        if (unit.team == UnitTeam::Ally && unit.crewIndex == index) return &unit;
    return nullptr;
}

// Check feet, head clearance and a circular footprint against the very same
// ship-local obstacles used by the player. No world-space ocean height here.
bool NavalDeckWalkable(XMFLOAT3& point)
{
    const float expectedY = point.y;
    const ShipHullKind kind=NavalDeckNavigationHullKind();
    if (!ShipHullLocalSupport(kind,point, point.y + kNavalCrewStepHeight, point.y)) return false;
    if (expectedY < 9.0f && std::abs(point.y - expectedY) > kNavalCrewStepHeight) return false;
    // A capsule overlaps two narrow authored treads. Allow that footprint
    // overhang only in the stair lanes; its center still climbs one step.
    const float sourceX = std::abs(point.x) / kFixedShipAssetScale;
    const float sourceZ = point.z / kFixedShipAssetScale;
    const bool onStairs = kind==ShipHullKind::Warship ?
        (sourceX>=1.1f && sourceX<=3.5f && sourceZ>=-12.2f && sourceZ<=-4.0f) :
        (sourceX >= 1.0f && sourceX <= 2.3f && sourceZ >= -3.85f && sourceZ <= -0.65f);
    const float footprintStep = kNavalCrewStepHeight * (onStairs ? 2.0f : 1.0f);
    constexpr float radius = kCrewCapsuleRadius + 0.025f;
    for (const XMFLOAT2 offset : {XMFLOAT2{radius, 0}, XMFLOAT2{-radius, 0},
            XMFLOAT2{0, radius}, XMFLOAT2{0, -radius}})
    {
        XMFLOAT3 edge{point.x + offset.x, point.y, point.z + offset.y};
        float y = point.y;
        if (!ShipHullLocalSupport(kind,edge, point.y + footprintStep, y) || std::abs(y - point.y) > footprintStep) return false;
    }
    for (size_t obstacle : g_navalDeckObstacles.Candidates(point))
    {
        const auto& entry = g_navalDeckObstacles.entries[obstacle];
        const WorldShipLocalCollider& box = entry.box;
        if (!box.blocksActors || box.trigger || box.center.y + box.half.y <= point.y + footprintStep ||
            box.center.y - box.half.y >= point.y + kCrewCapsuleHeight) continue;
        const float dx = point.x - box.center.x, dz = point.z - box.center.z;
        const float x = dx * entry.cosine - dz * entry.sine;
        const float z = dx * entry.sine + dz * entry.cosine;
        const float outsideX = std::max(0.0f, std::abs(x) - box.half.x);
        const float outsideZ = std::max(0.0f, std::abs(z) - box.half.z);
        if (outsideX * outsideX + outsideZ * outsideZ < radius * radius) return false;
    }
    return true;
}

bool NavalDeckSegmentClear(const XMFLOAT3& from, const XMFLOAT3& to)
{
    const int steps = std::max(1, static_cast<int>(std::ceil(Length2D(from, to) / 0.06f)));
    for (int i = 0; i <= steps; ++i)
    {
        const float t = static_cast<float>(i) / static_cast<float>(steps);
        XMFLOAT3 p{from.x + (to.x - from.x) * t, from.y + (to.y - from.y) * t, from.z + (to.z - from.z) * t};
        if (!NavalDeckWalkable(p)) return false;
    }
    return true;
}

void BuildNavalDeckNavigationGraph()
{
    for (auto& tree : g_navalDeckPathTrees) { tree.start = -1; tree.parent.clear(); }
    g_navalDeckPathTreeNext = 0;
    // Upper deck and actual stair treads share the same support graph.
    const bool large=NavalDeckNavigationHullKind()==ShipHullKind::Warship;
    const int width=large ? 43 : 21,depth=large ? 137 : 49;
    const float startX=large ? -4.2f : -2.0f,startZ=large ? -13.0f : -5.6f;
    g_navalDeckNodes.assign(width * depth, {});
    for (int z = 0; z < depth; ++z)
        for (int x = 0; x < width; ++x)
        {
            NavalDeckNode& node = g_navalDeckNodes[static_cast<size_t>(z * width + x)];
            node.point = FixedShipPoint({startX + x * 0.2f, 20.0f, startZ + z * 0.2f});
            node.valid = NavalDeckWalkable(node.point);
        }
    for (int z = 0; z < depth; ++z)
        for (int x = 0; x < width; ++x)
        {
            const int index = z * width + x;
            NavalDeckNode& node = g_navalDeckNodes[static_cast<size_t>(index)];
            if (!node.valid) continue;
            for (int next : {x + 1 < width ? index + 1 : -1, z + 1 < depth ? index + width : -1})
            {
                if (next < 0) continue;
                NavalDeckNode& neighbor = g_navalDeckNodes[static_cast<size_t>(next)];
                if (!neighbor.valid || std::abs(node.point.y - neighbor.point.y) > kNavalCrewStepHeight ||
                    !NavalDeckSegmentClear(node.point, neighbor.point)) continue;
                node.links.push_back(next);
                neighbor.links.push_back(index);
            }
        }
    g_navalDeckNavigationStorage[static_cast<size_t>(g_navalDeckNavigationShip)].hullKind=NavalDeckNavigationHullKind();
}

void SelectNavalDeckNavigationShip(int ship)
{
    ship=std::clamp(ship,0,kMaxShipBattleEnemyShips);
    if(ship!=g_navalDeckNavigationShip) {
        auto& previous=g_navalDeckNavigationStorage[static_cast<size_t>(g_navalDeckNavigationShip)];
        previous.nodes.swap(g_navalDeckNodes);previous.trees.swap(g_navalDeckPathTrees);
        std::swap(previous.next,g_navalDeckPathTreeNext);
        g_navalDeckNavigationShip=ship;
        auto& current=g_navalDeckNavigationStorage[static_cast<size_t>(ship)];
        current.nodes.swap(g_navalDeckNodes);current.trees.swap(g_navalDeckPathTrees);
        std::swap(current.next,g_navalDeckPathTreeNext);
    }
    if(g_navalDeckNodes.empty() ||
        g_navalDeckNavigationStorage[static_cast<size_t>(ship)].hullKind!=NavalDeckNavigationHullKind())
        BuildNavalDeckNavigationGraph();
}
struct NavalDeckNavigationScope
{
    int previous=g_navalDeckNavigationShip;
    explicit NavalDeckNavigationScope(int ship){SelectNavalDeckNavigationShip(ship);}
    ~NavalDeckNavigationScope(){SelectNavalDeckNavigationShip(previous);}
};

void ResetNavalCrewTasks(bool acceptLegacyDeckPlane = false)
{
    SelectNavalDeckNavigationShip(0);
    for(auto& storage:g_navalDeckNavigationStorage)storage={};
    BuildNavalDeckNavigationGraph();
    g_navalCrewTasks = {};
    g_navalCrewDefenders = {};
    g_navalRepairStatus = NavalRepairStatus::Idle;
    g_navalRepairDispatchTimer = 0.0f;
    g_navalHelmDispatchTimer = 0.0f;
    // Placement is allowed only at session creation. Choose supported free
    // points rather than starting a crew member inside a mast or cannon.
    const auto chooseFreePoint = [acceptLegacyDeckPlane](const XMFLOAT3& desired, const std::vector<XMFLOAT3>& occupied)
    {
        XMFLOAT3 result = desired;
        float best = 1000.0f;
        for (const NavalDeckNode& node : g_navalDeckNodes)
        {
            if (!node.valid || std::abs(node.point.y - desired.y) > kNavalCrewStepHeight) continue;
            bool free = true;
            for (const XMFLOAT3& other : occupied)
                if (Length2D(node.point, other) < 2.0f * kCrewCapsuleRadius + 0.06f) { free = false; break; }
            const float distance = Length2D(node.point, desired);
            if (free && distance < best) { result = node.point; best = distance; }
        }
        // Normal sailing still stores some crew on the old flat deck plane.
        // Only at session creation, recover a missing height match by selecting
        // an actual clear support node. Phase changes never run this placement.
        if (best == 1000.0f && (acceptLegacyDeckPlane || OwnShipIsWarship()))
        {
            for (const NavalDeckNode& node : g_navalDeckNodes)
            {
                if (!node.valid) continue;
                bool free = true;
                for (const XMFLOAT3& other : occupied)
                    if (Length2D(node.point, other) < 2.0f * kCrewCapsuleRadius + 0.06f) { free = false; break; }
                const float distance = Length2D(node.point, desired) + std::abs(node.point.y - desired.y);
                if (free && distance < best) { result = node.point; best = distance; }
            }
        }
        return result;
    };
    std::vector<XMFLOAT3> spawnPoints;
    std::vector<XMFLOAT3> guardPoints;
    for (const ShipStation& station : g_game.shipStations)
        if (station.kind == ShipStationKind::Cannon)
            guardPoints.push_back(NavalCannonWorkingPoint(station));
    for (int i = 0; i < ActiveCrewCount(); ++i)
    {
        FootUnit* unit = NavalCrewActor(i);
        if (unit)
        {
            unit->navalDeckLocal = chooseFreePoint(unit->navalDeckLocal, spawnPoints);
            spawnPoints.push_back(unit->navalDeckLocal);
        }
        XMFLOAT3 desired = FixedShipPoint({i % 2 ? 0.85f : -0.85f, OwnShipIsWarship()?20.0f:1.3f, 0.9f + (i / 2) * 0.7f});
        if(OwnShipIsWarship())ShipHullLocalSupport(g_ownShipHullKind,desired,desired.y,desired.y);
        g_navalGuardPoints[static_cast<size_t>(i)] = chooseFreePoint(desired, guardPoints);
        guardPoints.push_back(g_navalGuardPoints[static_cast<size_t>(i)]);
    }
}

int NavalClosestDeckNode(const XMFLOAT3& point)
{
    // Visit candidates nearest-first. The old grid-order scan repeatedly
    // traced long deck segments before reaching the closest usable node.
    struct Candidate { float distance; int index; };
    static std::vector<Candidate> candidates;
    candidates.clear(); // Queries are synchronous and do not recurse.
    candidates.reserve(g_navalDeckNodes.size());
    for (int i=0;i<static_cast<int>(g_navalDeckNodes.size());++i)
    {
        const NavalDeckNode& node=g_navalDeckNodes[static_cast<size_t>(i)];
        if (!node.valid) continue;
        const float distance=Length2D(point,node.point)+std::abs(point.y-node.point.y);
        if (distance<1000.0f) candidates.push_back({distance,i});
    }
    const auto farther = [](const Candidate& a,const Candidate& b)
    { return a.distance!=b.distance ? a.distance>b.distance : a.index>b.index; };
    // Linear heap construction, then visit only as many nearest candidates as
    // needed. The distance/index ordering is identical to the old full sort.
    std::make_heap(candidates.begin(),candidates.end(),farther);
    while (!candidates.empty())
    {
        const int index = candidates.front().index;
        if (NavalDeckSegmentClear(point,g_navalDeckNodes[static_cast<size_t>(index)].point)) return index;
        std::pop_heap(candidates.begin(),candidates.end(),farther);
        candidates.pop_back();
    }
    return -1;
}

const std::vector<int>& NavalDeckParentsFrom(int start)
{
    static std::vector<int> invalid;
    if (start < 0 || start >= static_cast<int>(g_navalDeckNodes.size()))
    { invalid.assign(g_navalDeckNodes.size(),-1); return invalid; }
    for (const auto& tree : g_navalDeckPathTrees)
        if (tree.start == start)
        {
            if (g_navalPerformance.enabled) ++g_navalPerformance.pathTreeHits;
            return tree.parent;
        }
    // Graph links are immutable between ResetNavalCrewTasks calls. Cache the
    // exact BFS parents (including link-order ties), not actor/occupancy state.
    auto& tree = g_navalDeckPathTrees[g_navalDeckPathTreeNext++ % g_navalDeckPathTrees.size()];
    tree.start = start;
    auto& parent = tree.parent;
    parent.assign(g_navalDeckNodes.size(),-1);
    static std::vector<int> queue;
    queue.clear(); queue.reserve(g_navalDeckNodes.size()); queue.push_back(start);
    if (g_navalPerformance.enabled) ++g_navalPerformance.pathTreeBuilds;
    parent[static_cast<size_t>(start)] = start;
    for (size_t head = 0; head < queue.size(); ++head)
        for (int next : g_navalDeckNodes[static_cast<size_t>(queue[head])].links)
            if (parent[static_cast<size_t>(next)] < 0)
            {
                parent[static_cast<size_t>(next)] = queue[head];
                queue.push_back(next);
            }
    return parent;
}

bool SetNavalCrewNodePath(NavalCrewTask& task, const std::vector<int>& parent, int start, int end)
{
    if (start < 0 || end < 0 || parent[static_cast<size_t>(end)] < 0) return false;
    task.path.clear();
    task.path.push_back(task.target);
    for (int node = end;; node = parent[static_cast<size_t>(node)])
    {
        task.path.push_back(g_navalDeckNodes[static_cast<size_t>(node)].point);
        if (node == start) break;
    }
    // Stack order: consume back(), beginning at the start node.
    return true;
}

bool PlanNavalCrewPath(NavalCrewTask& task, const XMFLOAT3& from)
{
    NavalPerformanceTimer timer(g_navalPerformance.pathMs);
    if (g_navalPerformance.enabled) ++g_navalPerformance.pathQueries;
    task.path.clear();
    if (NavalDeckSegmentClear(from, task.target)) { task.path.push_back(task.target); return true; }
    const int start = NavalClosestDeckNode(from), end = NavalClosestDeckNode(task.target);
    return SetNavalCrewNodePath(task, NavalDeckParentsFrom(start), start, end);
}

bool PlanNavalRepairTask(int crewIndex, int spot, NavalCrewTask& result)
{
    NavalPerformanceTimer timer(g_navalPerformance.pathMs);
    if (g_navalPerformance.enabled) ++g_navalPerformance.pathQueries;
    const FootUnit* unit = NavalCrewActor(crewIndex);
    if (!unit) return false;
    const XMFLOAT3 access = HullDamageSpotLocal(spot);
    const int start = NavalClosestDeckNode(unit->navalDeckLocal);
    if (start < 0) return false;
    const std::vector<int>& parent = NavalDeckParentsFrom(start);
    int bestNode = -1;
    float bestScore = 1e30f;
    for (int i = 0; i < static_cast<int>(g_navalDeckNodes.size()); ++i)
    {
        const NavalDeckNode& node = g_navalDeckNodes[static_cast<size_t>(i)];
        if (parent[static_cast<size_t>(i)] < 0 || !node.valid || Length2D(node.point, access) > 0.55f || std::abs(node.point.y - access.y) > 0.15f) continue;
        bool occupied = false;
        for (int other = 0; other < ActiveCrewCount(); ++other)
        {
            const NavalCrewTask& task = g_navalCrewTasks[static_cast<size_t>(other)];
            if (other != crewIndex && (task.stationId != 0 || task.repairSpot >= 0) &&
                Length2D(node.point, task.target) < 2.0f * kCrewCapsuleRadius + 0.04f) { occupied = true; break; }
        }
        const float score = Length2D(node.point, access) + 0.2f * Length2D(node.point, unit->navalDeckLocal);
        if (!occupied && score < bestScore) { bestNode = i; bestScore = score; }
    }
    // Route to a supported service point near the access marker, not to an
    // underwater hole or a marker embedded in a newly placed cannon.
    if (bestNode < 0) return false;
    result = {};
    result.repairSpot = spot;
    result.repairRevision = g_game.shipRepairRevision[static_cast<size_t>(spot)];
    result.workDuration = std::max(1.6f, 4.0f - 0.12f * CrewSkillLevel(g_game.crewMembers[static_cast<size_t>(crewIndex)], SkillKind::Repair));
    result.target = g_navalDeckNodes[static_cast<size_t>(bestNode)].point;
    return SetNavalCrewNodePath(result, parent, start, bestNode);
}

void AssignNavalRepairTask(float dt)
{
    g_navalRepairDispatchTimer = std::max(0.0f, g_navalRepairDispatchTimer - dt);
    for (const NavalCrewTask& task : g_navalCrewTasks)
        if (task.repairSpot >= 0) { g_navalRepairStatus = NavalRepairStatus::Working; return; }
    if (g_navalRepairStatus == NavalRepairStatus::Working) g_navalRepairStatus = NavalRepairStatus::Idle;
    if (g_navalRepairDispatchTimer > 0.0f) return;
    g_navalRepairDispatchTimer = 0.75f;
    bool needed = false, affordable = false, playerOwns = false, eligible = false;
    const bool urgent = ActiveHullDamageSpotCount() > 0 || g_game.ship.hull * 2 < MaxHull() || ActiveCrewCount() == 1;
    // One repairer at a time: stop the more serious bottom leaks before deck
    // leaks and routine hull maintenance. Reserve work, not materials.
    for (int spot : {2, 3, 0, 1})
    {
        if (!ShipRepairNeeded(spot)) continue;
        needed = true;
        if (g_game.playerRepairing && g_game.playerRepairSpot == spot) { playerOwns = true; continue; }
        if (g_game.shipMaterials < ShipRepairCost(spot)) continue;
        affordable = true;
        for (int preference = 0; preference < 3; ++preference)
            for (int i = 0; i < ActiveCrewCount(); ++i)
            {
                FootUnit* unit = NavalCrewActor(i);
                NavalCrewTask& current = g_navalCrewTasks[static_cast<size_t>(i)];
                if (!unit || !NavalCrewOwnsMovement(*unit) || current.helm || (current.boarding && !urgent)) continue;
                if (preference == 0 && (g_game.crewMembers[static_cast<size_t>(i)].workPriority != CrewWorkPriority::Repair ||
                    (current.helm && !urgent))) continue;
                if (preference == 1 && (current.stationId != 0 || current.helm)) continue;
                if (preference == 2 && !urgent) continue;
                eligible = true;
                NavalCrewTask candidate;
                if (!PlanNavalRepairTask(i, spot, candidate)) continue;
                current = std::move(candidate); // Releases any previous cannon.
                g_navalRepairStatus = NavalRepairStatus::Working;
                return;
            }
    }
    g_navalRepairStatus = !needed ? NavalRepairStatus::Idle :
        (!affordable ? (playerOwns ? NavalRepairStatus::PlayerWorking : NavalRepairStatus::NoMaterials) :
        (eligible ? NavalRepairStatus::NoPath : NavalRepairStatus::NoWorker));
}

void AssignNavalHelmTask(float dt)
{
    g_navalHelmDispatchTimer = std::max(0.0f, g_navalHelmDispatchTimer - dt);
    if (g_game.mode == PlayerMode::ShipSteering) return;
    for (const NavalCrewTask& task : g_navalCrewTasks) if (task.helm) return;
    if (g_navalHelmDispatchTimer > 0.0f) return;
    g_navalHelmDispatchTimer = 0.75f;
    // Prefer an idle hand, then borrow a gunner. Choose the shortest actual
    // reachable route; a preference for repair must not monopolize the helm.
    for (int preference = 0; preference < 2; ++preference)
    {
        int chosen = -1;
        float bestDistance = 1e30f;
        NavalCrewTask bestTask;
        for (int i = 0; i < ActiveCrewCount(); ++i)
        {
            FootUnit* unit = NavalCrewActor(i);
            const NavalCrewTask& task = g_navalCrewTasks[static_cast<size_t>(i)];
            if (!unit || !NavalCrewOwnsMovement(*unit) || task.repairSpot >= 0 || task.boarding || task.retrySeconds > 0.0f ||
                (preference == 0 && task.stationId != 0)) continue;
            NavalCrewTask candidate;
            candidate.helm = true;
            candidate.target = ShipHelmLocalPosition();
            if (!NavalDeckWalkable(candidate.target) || !PlanNavalCrewPath(candidate, unit->navalDeckLocal)) continue;
            float distance = 0.0f;
            XMFLOAT3 previous = unit->navalDeckLocal;
            for (auto point = candidate.path.rbegin(); point != candidate.path.rend(); ++point)
            { distance += Length2D(previous, *point); previous = *point; }
            if (distance < bestDistance)
            { bestDistance = distance; chosen = i; bestTask = std::move(candidate); }
        }
        if (chosen >= 0)
        { g_navalCrewTasks[static_cast<size_t>(chosen)] = std::move(bestTask); return; }
    }
}

bool NavalHelmStaffed()
{
    for (int i = 0; i < ActiveCrewCount(); ++i)
    {
        const NavalCrewTask& task = g_navalCrewTasks[static_cast<size_t>(i)];
        const FootUnit* unit = NavalCrewActor(i);
        if (task.helm && task.state == NavalCrewTaskState::Helming && unit && NavalCrewOwnsMovement(*unit) &&
            Length2D(unit->navalDeckLocal, task.target) < 0.08f && std::abs(unit->navalDeckLocal.y - task.target.y) < 0.08f) return true;
    }
    return false;
}

void AssignNavalLineHandler(float dt)
{
    if (g_navalConnection.phase == NavalConnectionPhase::None || !NavalConnectionTargetValid()) return;
    for (const NavalCrewTask& task : g_navalCrewTasks) if (task.boarding) return;
    g_navalConnection.handRetry = std::max(0.0f, g_navalConnection.handRetry - dt);
    if (g_navalConnection.handRetry > 0.0f) return;
    g_navalConnection.handRetry = 0.75f;
    for (int preference = 0; preference < 2; ++preference)
        for (int i = 0; i < ActiveCrewCount(); ++i)
        {
            FootUnit* unit = NavalCrewActor(i);
            NavalCrewTask& task = g_navalCrewTasks[static_cast<size_t>(i)];
            if (!unit || !NavalCrewOwnsMovement(*unit) || task.helm || task.repairSpot >= 0 ||
                (preference == 0 && task.stationId != 0)) continue;
            NavalCrewTask candidate;
            candidate.boarding = true;
            candidate.target = NavalConnectionDeckPoint(false);
            candidate.target.x -= g_navalConnection.side * 0.40f;
            candidate.target.z -= 0.80f * kFixedShipAssetScale;
            if (!NavalDeckWalkable(candidate.target) || !PlanNavalCrewPath(candidate, unit->navalDeckLocal)) continue;
            task = std::move(candidate);
            return;
        }
}

void UpdateNavalCrewJobs(float dt)
{
    NavalPerformanceTimer timer(g_navalPerformance.crewMs);
    if (!NavalRuntimeActive() || NavalRuntimeFinished()) return;
    AssignNavalDeckDefenders();
    g_navalConnection.handStaffed = false;
    for (int i = 0; i < ActiveCrewCount(); ++i)
    {
        FootUnit* unit = NavalCrewActor(i);
        NavalCrewTask& task = g_navalCrewTasks[static_cast<size_t>(i)];
        if (!unit || !NavalCrewOwnsMovement(*unit))
        {
            task = {};
            task.state = unit && unit->alive && unit->health > 0 ? NavalCrewTaskState::Fighting : NavalCrewTaskState::Unavailable;
        }
        else if (task.boarding && (g_navalConnection.phase == NavalConnectionPhase::None || !NavalConnectionTargetValid())) task = {};
        else if (task.helm && g_game.mode == PlayerMode::ShipSteering) task = {};
        else if (OwnShipIsWarship() && task.stationId!=0) {
            const auto station=std::find_if(g_game.shipStations.begin(),g_game.shipStations.end(),
                [&](const ShipStation& candidate){return candidate.stableId==task.stationId;});
            if(station==g_game.shipStations.end() || station->cannonLoaded ||
                PlayerCannonOwns(task.stationId))task={};
        }
        else if (task.repairSpot >= 0 &&
            (!ShipRepairNeeded(task.repairSpot) || g_game.shipMaterials < ShipRepairCost(task.repairSpot) ||
             task.repairRevision != g_game.shipRepairRevision[static_cast<size_t>(task.repairSpot)] ||
             (g_game.playerRepairing && g_game.playerRepairSpot == task.repairSpot)))
        {
            task = {};
            g_navalRepairDispatchTimer = 0.0f;
        }
    }
    AssignNavalHelmTask(dt);
    AssignNavalRepairTask(dt);
    AssignNavalLineHandler(dt);
    // Retain living workers' reservations; fill vacancies with preferred gunners
    // first, then free crew. One identity may hold only one physical cannon.
    for (int preference = 0; preference < 2; ++preference)
        for (int i = 0; i < ActiveCrewCount(); ++i)
        {
            FootUnit* unit = NavalCrewActor(i);
            NavalCrewTask& task = g_navalCrewTasks[static_cast<size_t>(i)];
            if (!unit || !NavalCrewOwnsMovement(*unit) || task.stationId != 0 || task.repairSpot >= 0 || task.helm || task.boarding || task.retrySeconds > 0.0f ||
                (preference == 0 && g_game.crewMembers[static_cast<size_t>(i)].workPriority != CrewWorkPriority::Cannon)) continue;
            std::vector<ShipStation*> cannonStations;
            for(auto& station:g_game.shipStations)cannonStations.push_back(&station);
            if(OwnShipIsWarship())std::stable_sort(cannonStations.begin(),cannonStations.end(),
                [&](const ShipStation* a,const ShipStation* b) {
                    return Length2D(unit->navalDeckLocal,a->position)<Length2D(unit->navalDeckLocal,b->position);
                });
            for (ShipStation* selected : cannonStations)
            {
                ShipStation& station=*selected;
                if (station.kind != ShipStationKind::Cannon || !IsShipStationAvailableForCurrentHull(station) ||
                    PlayerCannonOwns(station.stableId) || (OwnShipIsWarship() && station.cannonLoaded)) continue;
                bool reserved = false;
                for (const NavalCrewTask& other : g_navalCrewTasks) reserved |= other.stationId == station.stableId;
                if (reserved) continue;
                XMFLOAT3 target = NavalCannonWorkingPoint(station);
                if (!NavalDeckWalkable(target)) continue;
                bool workPointOccupied = false;
                for (const NavalCrewTask& other : g_navalCrewTasks)
                    if (other.repairSpot >= 0 && Length2D(other.target, target) < 2.0f * kCrewCapsuleRadius + 0.04f)
                        workPointOccupied = true;
                if (workPointOccupied) continue;
                NavalCrewTask candidate;
                candidate.stationId = station.stableId;
                candidate.target = target;
                if (!PlanNavalCrewPath(candidate, unit->navalDeckLocal)) { task.retrySeconds = NavalCrewPathRetryDelay(i); continue; }
                if (station.manualCannonHandOff && !OwnShipIsWarship())
                { candidate.workSeconds=std::clamp(3.0f-station.cannonCooldownRemaining,0.0f,3.0f); station.manualCannonHandOff=false; }
                if(OwnShipIsWarship())station.manualCannonHandOff=false;
                task = std::move(candidate);
                break;
            }
        }
    for (int i = 0; i < ActiveCrewCount(); ++i)
    {
        FootUnit* unit = NavalCrewActor(i);
        if (!unit || !NavalCrewOwnsMovement(*unit)) continue;
        FixedShipLocalSupport(unit->navalDeckLocal, unit->navalDeckLocal.y + kNavalCrewStepHeight, unit->navalDeckLocal.y);
        NavalCrewTask& task = g_navalCrewTasks[static_cast<size_t>(i)];
        if (task.stationId == 0 && task.repairSpot < 0 && !task.helm && !task.boarding)
        {
            task.target = g_navalGuardPoints[static_cast<size_t>(i)];
        }
        unit->moving = false;
        task.retrySeconds = std::max(0.0f, task.retrySeconds - dt);
        if (Length2D(unit->navalDeckLocal, task.target) > 0.035f || std::abs(unit->navalDeckLocal.y - task.target.y) > 0.08f)
        {
            task.state = NavalCrewTaskState::Moving;
            if (task.path.empty() && task.retrySeconds <= 0.0f && !PlanNavalCrewPath(task, unit->navalDeckLocal))
                task.retrySeconds = NavalCrewPathRetryDelay(i);
            if (task.path.empty()) task.state = NavalCrewTaskState::Blocked;
            else
            {
                const XMFLOAT3 next = task.path.back();
                const float distance = Length2D(unit->navalDeckLocal, next);
                const float step = std::min(distance, dt * 0.65f * kCharacterGroundMoveScale);
                const XMFLOAT3 direction = Direction2D(unit->navalDeckLocal, next);
                XMFLOAT3 moved{unit->navalDeckLocal.x + direction.x * step, unit->navalDeckLocal.y, unit->navalDeckLocal.z + direction.z * step};
                if (NavalDeckSegmentClear(unit->navalDeckLocal, moved) && NavalDeckWalkable(moved))
                {
                    unit->navalDeckLocal = moved;
                    unit->moving = step > 0.001f;
                    if (unit->moving) unit->navalDeckYaw = std::atan2(direction.x, direction.z);
                    unit->moveAnim += step * 8.0f;
                    if (distance <= step + 0.005f) task.path.pop_back();
                }
                else { task.path.clear(); task.retrySeconds = NavalCrewPathRetryDelay(i); task.state = NavalCrewTaskState::Blocked; }
            }
        }
        else
        {
            task.path.clear();
            if (task.helm)
            {
                unit->navalDeckYaw = 0.0f;
                task.state = NavalCrewTaskState::Helming;
            }
            else if (task.boarding)
            {
                unit->navalDeckYaw = g_navalConnection.side * XM_PIDIV2;
                task.state = NavalCrewTaskState::Mooring;
                g_navalConnection.handStaffed = true;
            }
            else if (task.repairSpot >= 0)
            {
                const XMFLOAT3 access = HullDamageSpotLocal(task.repairSpot);
                // Final range/revision validation is independent of path state.
                if (Length3DLocal(Sub3D(unit->navalDeckLocal, access)) > 0.65f)
                { task = {}; g_navalRepairDispatchTimer = 0.0f; }
                else
                {
                    unit->navalDeckYaw = std::atan2(access.x - unit->navalDeckLocal.x, access.z - unit->navalDeckLocal.z);
                    task.state = NavalCrewTaskState::Repairing;
                    task.workSeconds += dt;
                    if (task.workSeconds >= task.workDuration)
                    {
                        TryCommitShipHullRepair(task.repairSpot,
                            CrewSkillLevel(g_game.crewMembers[static_cast<size_t>(i)], SkillKind::Repair), task.repairRevision);
                        task = {};
                        g_navalRepairDispatchTimer = 0.0f;
                    }
                }
            }
            else if (task.stationId != 0)
            {
                unit->navalDeckYaw = task.target.x < 0.0f ? -XM_PIDIV2 : XM_PIDIV2;
                task.workSeconds = std::min(3.0f, task.workSeconds + dt);
                task.state = task.workSeconds >= 3.0f ? NavalCrewTaskState::Ready : NavalCrewTaskState::Loading;
                if(OwnShipIsWarship() && task.state==NavalCrewTaskState::Ready) {
                    for(ShipStation& station:g_game.shipStations)
                        if(station.stableId==task.stationId && !PlayerCannonOwns(station.stableId)) {
                            station.cannonLoaded=true;
                            station.manualCannonHandOff=false;
                            break;
                        }
                    // The load belongs to the physical gun. The same sailor
                    // now walks to another unloaded station on a later update.
                    task={};
                }
            }
            else task.state = NavalCrewTaskState::Guarding;
        }
        if (task.helm)
        {
            task.stalledSeconds = task.state == NavalCrewTaskState::Blocked ? task.stalledSeconds + dt : 0.0f;
            if (task.stalledSeconds >= 3.0f)
            {
                task = {};
                task.retrySeconds = 3.0f;
                g_navalHelmDispatchTimer = 0.0f;
            }
        }
        PublishNavalActorPose(*unit);
        CrewMember& member = g_game.crewMembers[static_cast<size_t>(i)];
        member.health = std::clamp(unit->health, 0, member.maxHealth);
        member.deckMoving = unit->moving;
        member.deckYaw = unit->navalDeckYaw;
        member.deckMoveAnim = unit->moveAnim;
        g_game.deckCrewPositions[static_cast<size_t>(i)] = unit->navalDeckLocal;
    }
}

bool NavalCannonReady(uint64_t stationId)
{
    if (stationId == 0 || PlayerCannonOwns(stationId)) return false;
    if(OwnShipIsWarship()) {
        for(const ShipStation& station:g_game.shipStations)
            if(station.stableId==stationId && station.kind==ShipStationKind::Cannon &&
                IsShipStationAvailableForCurrentHull(station))
                return station.cannonLoaded && station.cannonCooldownRemaining<=0.0f;
        return false;
    }
    for (const ShipStation& station : g_game.shipStations)
        if (station.stableId == stationId && station.cannonCooldownRemaining > 0.0f) return false;
    for (int i = 0; i < ActiveCrewCount(); ++i)
    {
        const NavalCrewTask& task = g_navalCrewTasks[static_cast<size_t>(i)];
        FootUnit* unit = NavalCrewActor(i);
        if (task.stationId == stationId && task.state == NavalCrewTaskState::Ready && unit &&
            NavalCrewOwnsMovement(*unit) && Length2D(unit->navalDeckLocal, task.target) <= 0.04f) return true;
    }
    return false;
}
int NavalStaffedCannonCount(BroadsideSide side)
{
    int count = 0;
    if(OwnShipIsWarship())
        for(const ShipStation& station:g_game.shipStations)
            if(IsShipStationAvailableForCurrentHull(station) && CannonMatchesBroadside(station,side) &&
                NavalCannonReady(station.stableId))++count;
    for (int i = 0; i < ActiveCrewCount(); ++i)
    {
        const NavalCrewTask& task = g_navalCrewTasks[static_cast<size_t>(i)];
        const FootUnit* unit = NavalCrewActor(i);
        if (task.stationId == 0 || task.repairSpot >= 0 || !unit || !NavalCrewOwnsMovement(*unit) ||
            Length2D(unit->navalDeckLocal, task.target) > 0.04f ||
            (task.state != NavalCrewTaskState::Loading && task.state != NavalCrewTaskState::Ready)) continue;
        for (const ShipStation& station : g_game.shipStations)
            if (station.stableId == task.stationId && IsShipStationAvailableForCurrentHull(station) && CannonMatchesBroadside(station, side))
            { ++count; break; }
    }
    return count;
}
int NavalReadyCannonCount(BroadsideSide side)
{
    int count = 0;
    for (const ShipStation& station : g_game.shipStations)
        if (IsShipStationAvailableForCurrentHull(station) && CannonMatchesBroadside(station, side) &&
            NavalCannonReady(station.stableId)) ++count;
    return count;
}
void ConsumeNavalCannonLoad(uint64_t stationId)
{
    if (stationId == 0) return;
    // AI has committed a shot: taking the mount cannot grant an extra manual shot.
    for (ShipStation& station : g_game.shipStations)
        if (station.stableId == stationId) {
            station.cannonCooldownRemaining = 3.0f;
            if(OwnShipIsWarship())station.cannonLoaded=false;
        }
    for (NavalCrewTask& task : g_navalCrewTasks)
        if (task.stationId == stationId) { task.workSeconds = 0.0f; task.state = NavalCrewTaskState::Loading; }
}

const char* NavalCrewTaskLabel(int index)
{
    const FootUnit* actor = NavalCrewActor(index);
    if (actor && actor->alive && actor->health > 0 && NavalActorRecovering(*actor))
        return actor->navalRecovery == NavalRecoveryPhase::Climbing ? "CLIMBING ABOARD" : "SWIMMING TO LADDER";
    const NavalCrewTask& task = g_navalCrewTasks[static_cast<size_t>(index)];
    switch (task.state)
    {
    case NavalCrewTaskState::Moving: return task.helm ? "TO HELM" : (task.repairSpot >= 0 ? "TO REPAIR" : (task.stationId == 0 ? "TO GUARD" : "TO CANNON"));
    case NavalCrewTaskState::Mooring: return "HANDLING LINES";
    case NavalCrewTaskState::Helming: return "AT HELM";
    case NavalCrewTaskState::Repairing: return "PATCHING";
    case NavalCrewTaskState::Loading: return "LOADING";
    case NavalCrewTaskState::Ready: return g_game.ship.roundShot + g_game.ship.chainShot + g_game.ship.grapeShot <= 0 ? "NO AMMO" : "GUN READY";
    case NavalCrewTaskState::Guarding: return "ON GUARD";
    case NavalCrewTaskState::Blocked: return "PATH BLOCKED";
    case NavalCrewTaskState::Fighting: return "COMBAT / ORDER";
    default: return "UNAVAILABLE";
    }
}

const char* NavalRepairStatusLabel()
{
    switch (g_navalRepairStatus)
    {
    case NavalRepairStatus::Working: return "REPAIR IN PROGRESS";
    case NavalRepairStatus::NoMaterials: return "REPAIR: NO SUPPLIES";
    case NavalRepairStatus::PlayerWorking: return "REPAIR: CAPTAIN WORKING";
    case NavalRepairStatus::NoWorker: return "REPAIR: NO FREE CREW";
    case NavalRepairStatus::NoPath: return "REPAIR: NO ACCESS";
    default: return "HULL MAINTENANCE IDLE";
    }
}

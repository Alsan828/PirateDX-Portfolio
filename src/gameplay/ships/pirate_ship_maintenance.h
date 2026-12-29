#pragma once

void LogMessage(const wchar_t* message);

// Shared ship resources, persistent damage and deck buildings. No hull grid.
constexpr int kShipMaterialLimit=99999;
constexpr int kShipBuildingLimit=6;
constexpr int kShipChestCost=8;

inline bool ShipBreachVisible(int spot)
{
    return spot >= 0 && spot < kHullDamageSpotCount &&
        g_game.shipBreaches[spot];
}

void AddShipMaterials(int amount)
{
    g_game.shipMaterials=std::clamp(g_game.shipMaterials+std::clamp(amount,0,kShipMaterialLimit),0,kShipMaterialLimit);
}

bool ShipRepairNeeded(int spot)
{
    return spot>=0 && spot<kHullDamageSpotCount &&
        (g_game.shipBreaches[spot] || (spot==0 && ActiveHullDamageSpotCount()==0 && g_game.ship.hull<MaxHull()));
}

int ShipRepairCost(int spot) { return spot>=2?3:2; }

bool TryCommitShipHullRepair(int spot, int repairSkill, uint64_t expectedRevision)
{
    if (!ShipRepairNeeded(spot) || g_game.ship.hull <= 0 ||
        g_game.shipRepairRevision[static_cast<size_t>(spot)] != expectedRevision ||
        g_game.shipMaterials < ShipRepairCost(spot)) return false;
    // Revalidate, spend and apply together. No timer/animation may imply success.
    g_game.shipMaterials -= ShipRepairCost(spot);
    g_game.shipBreaches[static_cast<size_t>(spot)] = false;
    ++g_game.shipRepairRevision[static_cast<size_t>(spot)];
    if (ActiveHullDamageSpotCount() == 0)
    {
        g_game.shipLeakAccumulator = 0.0f;
        g_game.playerFlooding = 0.0f;
    }
    g_game.ship.hull = std::min(MaxHull(), g_game.ship.hull + 12 + std::clamp(repairSkill, 0, 8));
    g_game.effects.push_back({HullDamageSpotScenePosition(spot), Color(0.12f,0.72f,0.38f),0.0f,0.8f,1.8f});
    LogMessage(L"Hull patched. Supplies consumed; leak sealed.");
    return true;
}

float ShipBreachSpeedScale()
{
    float penalty=0.0f;
    for (int i=0;i<kHullDamageSpotCount;++i)
        if (g_game.shipBreaches[i]) penalty+=i>=2?0.12f:0.08f;
    return std::max(0.60f,1.0f-penalty);
}

float ShipBreachLeakRate()
{
    float rate=0.0f;
    for (int i=0;i<kHullDamageSpotCount;++i)
        if (g_game.shipBreaches[i]) rate+=i>=2?0.10f:0.05f;
    return rate;
}

XMFLOAT3 ShipBreachSurfaceLocal(int spot)
{
    if (spot<2) return HullDamageSpotLocal(spot);
    const float z=(spot==2?-0.85f:1.25f)*kFixedShipAssetScale;
    const float y=-0.35f*kFixedShipAssetScale;
    const float side=spot==2?-1.0f:1.0f;
    return {side*(FixedShipHullHalfWidthAtHeight(z,y)+0.008f),y,z};
}

void RegisterShipBreach(int damage,const XMFLOAT3& localPosition)
{
    if (damage<=0) return;
    g_game.shipDamageStress=std::min(100,g_game.shipDamageStress+damage);
    if (g_game.shipDamageStress<4) return;
    g_game.shipDamageStress=0;
    int best=-1;
    float bestDistance=1e30f;
    const bool bottom=localPosition.y<0.5f*kFixedShipAssetScale;
    for (int i=0;i<kHullDamageSpotCount;++i)
    {
        if (g_game.shipBreaches[i]) continue;
        const XMFLOAT3 p=ShipBreachSurfaceLocal(i);
        const float dx=p.x-localPosition.x,dy=p.y-localPosition.y,dz=p.z-localPosition.z;
        const float score=dx*dx+dy*dy+dz*dz+((i>=2)!=bottom?100.0f:0.0f);
        if (score<bestDistance) { best=i; bestDistance=score; }
    }
    if (best<0) return;
    g_game.shipBreaches[best]=true;
    ++g_game.shipRepairRevision[static_cast<size_t>(best)];
    LogMessage(best>=2 ? L"Bottom breach! Speed reduced; hull is leaking. Repair at the marked deck access."
        : L"Deck breached! Speed reduced; hull damage will continue until patched.");
}

void UpdateShipMaintenance(float dt)
{
    if (dt<=0 || g_game.flow!=GameFlow::Playing || g_game.pauseMenuOpen || g_game.saveMenuOpen ||
        g_game.inventoryOpen || g_game.shopOpen || g_game.lootContainerOpen || g_game.narrative.open ||
        g_game.scene!=SceneKind::WorldMap || g_game.shipBattlePhase==ShipBattlePhase::VictoryChoice) return;
    g_game.shipImpactCooldown=std::max(0.0f,g_game.shipImpactCooldown-dt);
    // Sample weather at the ship, including when the captain is walking elsewhere.
    const WeatherFieldSample field=SampleWeatherFieldCpu({g_game.shipPosition.x,g_game.shipPosition.z});
    const float storm=Clamp01(field.convection*field.instability);
    const bool underway=ShipVelocityMagnitude()>1.2f && g_game.shipAnchorDrop<0.5f;
    if (underway && storm>0.55f)
        g_game.shipStormStress+=dt*SmoothStep01((storm-0.55f)/0.40f);
    else g_game.shipStormStress=std::max(0.0f,g_game.shipStormStress-dt*0.5f);
    if (g_game.shipStormStress>=25.0f)
    {
        g_game.shipStormStress=0.0f;
        const bool deck=ActiveHullDamageSpotCount()%2==0;
        ApplyPlayerShipHullDamage(5,deck?HullDamageSpotLocal(0):ShipBreachSurfaceLocal(3));
    }
    // Leakage must not call the impact entry point and manufacture new breaches.
    g_game.shipLeakAccumulator+=dt*ShipBreachLeakRate();
    const int lost=static_cast<int>(g_game.shipLeakAccumulator);
    if (lost>0)
    {
        g_game.shipLeakAccumulator-=static_cast<float>(lost);
        g_game.ship.hull=std::max(0,g_game.ship.hull-lost);
    }
}

// Dimensions match MakeStorageChestMesh at scale 0.5, including its lid/lock.
bool ShipChestLocationAllowed(const XMFLOAT3& p,const std::vector<ShipStation>& buildings)
{
    if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) return false;
    // Keep a continuous central passage and keep the narrow bow clear.
    if (std::abs(p.x)<0.60f || p.z>3.95f*kFixedShipAssetScale) return false;
    constexpr float halfX=0.38f, halfZ=0.29f;
    for (int x=-1;x<=1;++x) for (int z=-1;z<=1;++z)
    {
        XMFLOAT3 q{p.x+x*halfX,p.y,p.z+z*halfZ};
        float height=0.0f;
        if (!FixedShipLocalSupport(q,p.y+0.06f,height) || std::abs(height-p.y)>0.04f) return false;
    }
    for (const auto& box:ShipHullObstacles(g_ownShipHullKind))
    {
        const XMFLOAT3 center=FixedShipPoint(box.center),half=FixedShipPoint(box.half);
        if (p.y+0.36f<center.y-half.y || p.y>center.y+half.y+0.015f) continue;
        const float c=std::cos(box.yaw),s=std::sin(box.yaw),dx=p.x-center.x,dz=p.z-center.z;
        const float bx=std::abs(c*dx-s*dz),bz=std::abs(s*dx+c*dz);
        if (bx<half.x+std::abs(c)*halfX+std::abs(s)*halfZ+0.04f &&
            bz<half.z+std::abs(s)*halfX+std::abs(c)*halfZ+0.04f) return false;
    }
    if (Length2D(p,ShipHelmLocalPosition())<0.95f) return false;
    for (int side:{-1,1})
    {
        XMFLOAT3 ladder=ShipHullPoint(g_ownShipHullKind,ShipHullBoardingTop(g_ownShipHullKind,1));
        ladder.x=static_cast<float>(side)*(std::abs(ladder.x)-0.30f);
        if (Length2D(p,ladder)<0.70f) return false;
    }
    for (int i=0;i<kHullDamageSpotCount;++i)
        if (Length2D(p,HullDamageSpotLocal(i))<0.52f) return false;
    for (const ShipStation& other:buildings)
        if (std::abs(other.position.y-p.y)<0.4f && std::abs(other.position.x-p.x)<0.88f &&
            std::abs(other.position.z-p.z)<0.75f) return false;
    return true;
}

bool ShipBuildingWorkAllowed()
{
    return g_game.scene==SceneKind::WorldMap && g_game.mode==PlayerMode::DeckWalk &&
        !IsShipBattleActive() && ShipVelocityMagnitude()<0.5f && g_game.shipAnchorDrop>0.8f;
}

void SelectShipBuildingPosition(float x,float z)
{
    g_game.shipBuildSelected=true;
    g_game.shipBuildPosition={x,-100.0f,z};
    float y=0.0f;
    if (FixedShipLocalSupport({x,0.0f,z},100.0f,y)) g_game.shipBuildPosition.y=y;
}

bool ShipBuildSelectionValid()
{
    if (!g_game.shipBuildSelected || !ShipBuildingWorkAllowed() ||
        g_game.shipMaterials<kShipChestCost || CountShipStations(ShipStationKind::StorageChest)>=kShipBuildingLimit ||
        !ShipChestLocationAllowed(g_game.shipBuildPosition,g_game.shipStations)) return false;
    // No spawning solid furniture around the captain or an existing crew member.
    if (Length2D(g_game.captainLocal,g_game.shipBuildPosition)<0.75f) return false;
    for (int i=0;i<ActiveCrewCount();++i)
        if (g_game.crewMembers[i].aboardShip && Length2D(g_game.deckCrewPositions[i],g_game.shipBuildPosition)<0.65f) return false;
    return true;
}

void BuildSelectedShipChest()
{
    if (!ShipBuildingWorkAllowed())
    { LogMessage(L"Drop anchor, stop the ship and stand on deck to build."); return; }
    if (g_game.shipMaterials<kShipChestCost)
    { LogMessage(L"Building a chest requires 8 universal supplies."); return; }
    if (!ShipBuildSelectionValid())
    { LogMessage(L"Choose clear, flat deck space. Keep stairs, ladders, repair points and people clear."); return; }
    ShipStation chest;
    chest.stableId=g_game.nextShipStationId++;
    chest.kind=ShipStationKind::StorageChest;
    chest.position=g_game.shipBuildPosition;
    g_game.shipStations.push_back(chest);
    g_game.shipMaterials-=kShipChestCost;
    g_game.shipBuildSelected=false;
    AddWorldShipDeckColliders();
    LogMessage(L"Storage chest built. Walk over and press E to store items.");
}

int SelectedShipChestIndex()
{
    if (!g_game.shipBuildSelected) return -1;
    for (int i=0;i<static_cast<int>(g_game.shipStations.size());++i)
        if (g_game.shipStations[i].kind==ShipStationKind::StorageChest && !g_game.shipStations[i].builtIn &&
            Length2D(g_game.shipStations[i].position,g_game.shipBuildPosition)<0.40f) return i;
    return -1;
}

void DismantleSelectedShipChest()
{
    if (!ShipBuildingWorkAllowed())
    { LogMessage(L"Drop anchor and stand on deck before dismantling a chest."); return; }
    const int index=SelectedShipChestIndex();
    if (index<0) { LogMessage(L"Select a chest on the deck overview first."); return; }
    const uint64_t id=g_game.shipStations[index].stableId;
    if (StorageChestHasItems(id))
    { LogMessage(L"Empty this chest before dismantling it."); return; }
    g_game.shipStations.erase(g_game.shipStations.begin()+index);
    AddShipMaterials(kShipChestCost/2);
    if (g_game.activeStorageChestId==id) { g_game.activeStorageChestId=0; g_game.storageChestOpen=false; }
    if (g_game.shopStorageChestId==id) g_game.shopStorageChestId=0;
    g_game.shipBuildSelected=false;
    AddWorldShipDeckColliders();
    LogMessage(L"Chest dismantled. Recovered 4 universal supplies.");
}

int ShipItemSalvageYield(int slot)
{
    if (slot<0 || slot>=static_cast<int>(g_game.inventory.size()) || !IsValidItemIndex(g_game.inventory[slot])) return 0;
    const ItemDef& item=Item(g_game.inventory[slot]);
    // Consumables, ammunition and quest goods are not salvageable equipment.
    if (item.kind!=ItemKind::Melee && item.kind!=ItemKind::Ranged && item.kind!=ItemKind::Grapple &&
        item.kind!=ItemKind::Trinket && item.kind!=ItemKind::Clothing) return 0;
    for (const HeldItemSlot& held:g_game.heldItemSlots)
        if (held.kind==HeldItemSlotKind::InventoryItem && held.index==slot) return 0;
    return std::clamp(item.price/30,1,6);
}

void SalvageShipSuppliesFromItem(int slot)
{
    const int amount=ShipItemSalvageYield(slot);
    if (amount<=0) return;
    if (g_game.shipMaterials>kShipMaterialLimit-amount)
    { LogMessage(L"Universal supplies are full."); return; }
    g_game.inventory[slot]=-1;
    g_game.inventoryCharges[slot]=0;
    g_game.inventoryAffixes[slot]=0u;
    g_game.inventoryGridX[slot]=g_game.inventoryGridY[slot]=-20;
    g_game.inventoryGridRotated[slot]=false;
    g_game.inventoryContainer[slot]=kInventoryContainerBackpack;
    g_game.inventoryChestId[slot]=0;
    g_game.inventorySelectionReady=false;
    AddShipMaterials(amount);
    LogMessage(L"Equipment dismantled into universal supplies.");
}

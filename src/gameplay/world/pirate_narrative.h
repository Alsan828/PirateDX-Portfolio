bool IsNarrativeOpen()
{
    return g_game.narrative.open;
}

void SetNarrativeLine(const char* speaker, const char* text)
{
    std::snprintf(g_game.narrative.speaker, sizeof(g_game.narrative.speaker), "%s", speaker ? speaker : "");
    std::snprintf(g_game.narrative.text, sizeof(g_game.narrative.text), "%s", text ? text : "");
}

void ClearNarrativeOptions()
{
    g_game.narrative.options = {};
    g_game.narrative.optionCount = 0;
    g_game.narrative.selection = 0;
}

void AddNarrativeOption(const char* text, NarrativeAction action)
{
    if (g_game.narrative.optionCount >= static_cast<int>(g_game.narrative.options.size()))
    {
        return;
    }

    NarrativeOption& option = g_game.narrative.options[static_cast<size_t>(g_game.narrative.optionCount++)];
    std::snprintf(option.text, sizeof(option.text), "%s", text ? text : "");
    option.action = action;
}

void ResetNarrativeState()
{
    g_game.narrative = NarrativeState{};
}

void PrepareNarrativeInputMode()
{
    CancelCabinMenuForTransition();
    g_game.narrative.confirmationInputArmed =
        !IsPhysicalKeyDown('E') &&
        !IsPhysicalKeyDown(VK_SPACE) &&
        !IsPhysicalKeyDown(VK_RETURN);
    g_game.playerNormalAttackHeld = false;
    g_game.playerSpecialHeld = false;
    g_game.playerRangedAiming = false;
    g_game.playerGuardActive = false;
    g_game.playerParryWindowTimer = 0.0f;
    g_game.playerBowCharging = false;
    g_game.playerBowExplosiveCharging = false;
    ResetGameKeys();
}

void CloseNarrative(bool recaptureMouse)
{
    ResetNarrativeState();
    if (recaptureMouse && g_renderer.hwnd)
    {
        CaptureMouse(g_renderer.hwnd, true);
    }
}

XMFLOAT3 CrewNarrativePosition(int crewIndex)
{
    if (crewIndex < 0 || crewIndex >= ActiveCrewCount())
    {
        return g_game.captainPosition;
    }

    if (FootUnit* unit = FindAllyForCrew(crewIndex))
    {
        return unit->position;
    }

    const XMFLOAT3 local = g_game.deckCrewPositions[static_cast<size_t>(crewIndex)];
    if (g_game.scene == SceneKind::WorldMap)
    {
        return ShipVisualLocalToWorld(local, g_game.shipPosition, g_game.shipYaw);
    }
    return local;
}

bool CrewAvailableForNarrative(int crewIndex)
{
    if (crewIndex < 0 || crewIndex >= ActiveCrewCount())
    {
        return false;
    }

    const CrewMember& member = g_game.crewMembers[static_cast<size_t>(crewIndex)];
    if (member.health <= 0 || member.returningToShip)
    {
        return false;
    }
    if (FindAllyForCrew(crewIndex))
    {
        return true;
    }
    if (!member.aboardShip)
    {
        return false;
    }
    if (g_game.scene == SceneKind::WorldMap || g_game.scene == SceneKind::ShipDeck)
    {
        return g_game.deckCrewAreas[static_cast<size_t>(crewIndex)] == g_game.shipArea;
    }
    return false;
}

int FindNearestCrewForNarrative(float maxDistance)
{
    if (!IsWalkMode() || IsWorldSwimming() || IsShipBattleActive() || HasAliveLandingEnemy())
    {
        return -1;
    }

    const XMFLOAT3 actor = CaptainWorldPosition();
    int nearestCrew = -1;
    float nearestDistance = maxDistance;
    for (int i = 0; i < ActiveCrewCount(); ++i)
    {
        if (!CrewAvailableForNarrative(i))
        {
            continue;
        }
        const float distance = Length2D(actor, CrewNarrativePosition(i));
        if (distance < nearestDistance)
        {
            nearestDistance = distance;
            nearestCrew = i;
        }
    }
    return nearestCrew;
}

void BuildCrewGreeting(int crewIndex)
{
    const CrewMember& member = g_game.crewMembers[static_cast<size_t>(crewIndex)];
    char line[192]{};
    if (member.hunger < 0.22f)
    {
        std::snprintf(line, sizeof(line), "CAPTAIN, WE NEED FOOD SOON. %s", member.bio[0] ? member.bio : "THE CREW IS WATCHING THE STORES");
    }
    else if (member.morale < 0.30f)
    {
        std::snprintf(line, sizeof(line), "ROUGH WATER AND QUIET MEN, CAPTAIN. %s", member.bio[0] ? member.bio : "A GOOD WIN WOULD HELP");
    }
    else if (member.fatigue > 0.72f)
    {
        std::snprintf(line, sizeof(line), "I AM STILL ON MY FEET, CAPTAIN. GIVE ME A QUIET WATCH AFTER THIS.");
    }
    else
    {
        std::snprintf(line, sizeof(line), "AYE, CAPTAIN. %s.", member.bio[0] ? member.bio : "READY FOR THE NEXT ORDER");
    }
    SetNarrativeLine(member.name[0] ? member.name : "CREW MATE", line);
    ClearNarrativeOptions();
    AddNarrativeOption("HOW ARE YOU HOLDING UP", NarrativeAction::AskCrewStatus);
    AddNarrativeOption("WHAT ARE YOU WORKING ON", NarrativeAction::AskCrewWork);
    AddNarrativeOption("THAT IS ALL", NarrativeAction::Close);
}

bool BeginCrewNarrative(int crewIndex)
{
    if (!CrewAvailableForNarrative(crewIndex))
    {
        return false;
    }

    ResetNarrativeState();
    g_game.narrative.open = true;
    g_game.narrative.speakerKind = NarrativeSpeakerKind::Crew;
    g_game.narrative.subjectIndex = crewIndex;
    BuildCrewGreeting(crewIndex);
    PrepareNarrativeInputMode();
    if (g_renderer.hwnd)
    {
        CaptureMouse(g_renderer.hwnd, false);
    }
    return true;
}

bool BeginNearestCrewNarrative()
{
    const int crewIndex = FindNearestCrewForNarrative(1.85f);
    return crewIndex >= 0 && BeginCrewNarrative(crewIndex);
}

void BuildMerchantNarrative(int shopIndex)
{
    const ShopKind shop = g_game.sceneShopKinds[static_cast<size_t>(shopIndex)];
    char speaker[32]{};
    std::snprintf(speaker, sizeof(speaker), "%s KEEPER", ShopName(shop));
    if (!IsShopOpenNow(shop))
    {
        SetNarrativeLine(speaker, "SORRY, CAPTAIN. WE ARE CLOSED. COME BACK BETWEEN EIGHT AND TWENTY HUNDRED.");
        ClearNarrativeOptions();
        AddNarrativeOption("I WILL RETURN LATER", NarrativeAction::Close);
        return;
    }

    const uint32_t seed = SceneShopSeed(shopIndex, shop);
    const int variant = static_cast<int>(MixShopSeed(seed ^ 0x8F2A1u) % 3u);
    const char* line = variant == 0
        ? "WELCOME, CAPTAIN. COIN TALKS CLEARLY IN THIS PORT."
        : (variant == 1 ? "FAIR WIND TO YOU. LOOKING TO TRADE?" : "STEP CLOSER, CAPTAIN. I MAY HAVE WHAT YOUR VOYAGE NEEDS.");
    SetNarrativeLine(speaker, line);
    ClearNarrativeOptions();
    AddNarrativeOption("I WANT TO SEE YOUR GOODS", NarrativeAction::OpenShop);
    AddNarrativeOption("NOT RIGHT NOW", NarrativeAction::Close);
}

bool BeginMerchantNarrative(int shopIndex)
{
    if (shopIndex < 0 || shopIndex >= g_game.sceneShopCount)
    {
        return false;
    }

    ResetNarrativeState();
    g_game.narrative.open = true;
    g_game.narrative.speakerKind = NarrativeSpeakerKind::Merchant;
    g_game.narrative.subjectIndex = shopIndex;
    BuildMerchantNarrative(shopIndex);
    PrepareNarrativeInputMode();
    if (g_renderer.hwnd)
    {
        CaptureMouse(g_renderer.hwnd, false);
    }
    return true;
}



void BuildHomePortNoticeBoardNarrative()
{
    ClearNarrativeOptions();
    switch (g_game.firstContract.phase)
    {
    case FirstContractPhase::Offered:
        SetNarrativeLine(
            "GOLDENWAKE NOTICE BOARD",
            "BOUNTY: GULLHOOK BANDIT CLEANUP. A SMALL BANDIT CREW IS ROAMING THE ISLAND. ELIMINATE ALL OF THEM AND RETURN WITH THEIR GANG TOKEN. REWARD: 180 GOLD.");
        AddNarrativeOption("ACCEPT THE BANDIT CONTRACT", NarrativeAction::AcceptFirstContract);
        AddNarrativeOption("LEAVE THE NOTICE POSTED", NarrativeAction::Close);
        break;
    case FirstContractPhase::Accepted:
    case FirstContractPhase::AtBanditIsland:
        SetNarrativeLine(
            "GOLDENWAKE NOTICE BOARD",
            "TAKEN: GULLHOOK BANDIT CLEANUP. THE CONTRACT HOLDER MUST CLEAR THE WHOLE CREW AND RETURN WITH THEIR GANG TOKEN.");
        AddNarrativeOption("RETURN TO THE JOB", NarrativeAction::Close);
        break;
    case FirstContractPhase::TrophyRecovered:
    case FirstContractPhase::ReturnToGuide:
        SetNarrativeLine(
            "GOLDENWAKE NOTICE BOARD",
            "PROOF RECOVERED: CLAIM PAYMENT AT THE GOLDENWAKE NOTICE BOARD.");
        AddNarrativeOption("STEP AWAY", NarrativeAction::Close);
        break;
    case FirstContractPhase::Completed:
    default:
        SetNarrativeLine(
            "GOLDENWAKE NOTICE BOARD",
            "SETTLED: THE GULLHOOK BANDIT BOUNTY HAS BEEN PAID. NO OTHER CONTRACTS ARE POSTED YET.");
        AddNarrativeOption("STEP AWAY", NarrativeAction::Close);
        break;
    }
}

bool BeginHomePortNoticeBoardNarrative()
{
    if (!HomePortNoticeBoardIsAvailable() ||
        Length2D(g_game.captainPosition, HomePortNoticeBoardWorldPosition()) > 2.7f)
    {
        return false;
}

    g_game.onboarding.objectiveFlags |= OnboardingNoticeBoardRead;
    ResetNarrativeState();
    g_game.questBoard.open = true;
    // The board is normally opened with E. Do not let that same physical
    // press immediately activate the remembered row and close the board.
    g_game.questBoard.confirmationInputArmed =
        !IsPhysicalKeyDown('E') &&
        !IsPhysicalKeyDown(VK_SPACE) &&
        !IsPhysicalKeyDown(VK_RETURN);
    g_game.questBoard.selection = std::clamp(
        g_game.questBoard.selection,
        0,
        kSideQuestCount);
    ResetGameKeys();
    g_game.playerNormalAttackHeld = false;
    g_game.playerSpecialHeld = false;
    if (g_renderer.hwnd)
    {
        CaptureMouse(g_renderer.hwnd, false);
    }
    return true;
}

bool HarborCourierDispatcherIsAvailable()
{
    const bool portWorkUnlocked = g_game.firstContract.phase != FirstContractPhase::Offered ||
        g_game.onboarding.phase == OnboardingPhase::NoticeBoard ||
        g_game.onboarding.phase == OnboardingPhase::ContractReady;
    return HomePortContractWorkIsAvailable() &&
        portWorkUnlocked;
}

XMFLOAT3 HarborCourierDispatcherWorldPosition()
{
    const int islandIndex = IslandIndexAtGrid(
        kGoldenSliceHomePortGridX,
        kGoldenSliceHomePortGridZ);
    if (islandIndex < 0 || islandIndex >= static_cast<int>(g_game.islands.size()))
    {
        return g_game.captainPosition;
    }
    const Island& island = g_game.islands[static_cast<size_t>(islandIndex)];
    if (IsRebuiltGoldenwake(island)) return GoldenwakeWorldPoint(island,2.5f,-35.f);
    const IslandTownLayout layout = MakeTownLayout(island);
    XMFLOAT3 local = layout.plazaCenter;
    local.x -= std::min(6.0f, layout.plazaHalf.x * 0.58f);
    local.z -= std::min(2.8f, layout.plazaHalf.y * 0.32f);
    local.y = GroundY();
    return IslandLocalToWorld(island, local);
}

void BuildHarborCourierDispatcherNarrative()
{
    const SideQuestRuntime& standard = g_game.questBoard.sideQuests[
        static_cast<size_t>(SideQuestId::TownCourier)];
    const SideQuestRuntime& priority = g_game.questBoard.sideQuests[
        static_cast<size_t>(SideQuestId::PriorityCourier)];
    const int availableCount =
        (standard.status == SideQuestStatus::Available ? 1 : 0) +
        (priority.status == SideQuestStatus::Available ? 1 : 0);
    const bool hasAvailable = availableCount > 0;
    const bool allSettled = standard.status == SideQuestStatus::Completed &&
        priority.status == SideQuestStatus::Completed;
    SetNarrativeLine(
        "HARBOR DISPATCHER",
        hasAvailable
            ? (availableCount == 2
                ? "I HAVE TWO OUTBOUND MANIFESTS. ONE IS ROUTINE PORT MAIL. THE OTHER IS A LOCKED PRIORITY CHEST--NO QUESTIONS, NO DELAYS."
                : "ONE OUTBOUND MANIFEST REMAINS. SIGN FOR IT IF YOU HAVE ROOM FOR ANOTHER DELIVERY.")
            : (allSettled
                ? "BOTH MANIFESTS ARE SETTLED. I WILL SEND WORD WHEN ANOTHER SHIPMENT IS READY."
                : "YOUR CURRENT MANIFESTS ARE ALREADY SIGNED OUT. FINISH THE DELIVERIES BEFORE I POST MORE WORK."));
    ClearNarrativeOptions();
    if (standard.status == SideQuestStatus::Available)
    {
        AddNarrativeOption("TAKE THE ROUTINE PARCEL", NarrativeAction::AcceptStandardCourier);
    }
    if (priority.status == SideQuestStatus::Available)
    {
        AddNarrativeOption("TAKE THE LOCKED PRIORITY CHEST", NarrativeAction::AcceptPriorityCourier);
    }
    AddNarrativeOption("NOT RIGHT NOW", NarrativeAction::Close);
}

bool BeginHarborCourierDispatcherNarrative()
{
    if (!HarborCourierDispatcherIsAvailable() ||
        Length2D(g_game.captainPosition, HarborCourierDispatcherWorldPosition()) > 2.5f)
    {
        return false;
}
    ResetNarrativeState();
    g_game.narrative.open = true;
    g_game.narrative.speakerKind = NarrativeSpeakerKind::Merchant;
    g_game.narrative.subjectIndex = -2;
    BuildHarborCourierDispatcherNarrative();
    PrepareNarrativeInputMode();
    if (g_renderer.hwnd)
    {
        CaptureMouse(g_renderer.hwnd, false);
    }
    return true;
}

int CarriedExactItemCount(int itemIndex)
{
    int count = 0;
    for (size_t slot = 0; slot < g_game.inventory.size(); ++slot)
    {
        if (g_game.inventory[slot] == itemIndex &&
            g_game.inventoryContainer[slot] >= kInventoryContainerBackpack &&
            g_game.inventoryContainer[slot] <= kInventoryContainerPocketB)
        {
            ++count;
        }
    }
    for (const HeldItemSlot& slot : g_game.heldItemSlots)
    {
        if (slot.kind == HeldItemSlotKind::EquippedItem && slot.index == itemIndex)
        {
            ++count;
        }
    }
    return count;
}

bool ConsumeCarriedExactItems(int itemIndex, int amount)
{
    if (CarriedExactItemCount(itemIndex) < amount)
    {
        return false;
    }
    int remaining = amount;
    for (size_t slot = 0; slot < g_game.inventory.size() && remaining > 0; ++slot)
    {
        if (g_game.inventory[slot] != itemIndex ||
            g_game.inventoryContainer[slot] < kInventoryContainerBackpack ||
            g_game.inventoryContainer[slot] > kInventoryContainerPocketB)
        {
            continue;
        }
        g_game.inventory[slot] = -1;
        g_game.inventoryCharges[slot] = 0;
        g_game.inventoryAffixes[slot] = 0u;
        g_game.inventoryGridX[slot] = -20;
        g_game.inventoryGridY[slot] = -20;
        g_game.inventoryGridRotated[slot] = false;
        --remaining;
    }
    for (HeldItemSlot& slot : g_game.heldItemSlots)
    {
        if (remaining > 0 &&
            slot.kind == HeldItemSlotKind::EquippedItem &&
            slot.index == itemIndex)
        {
            slot = {};
            --remaining;
        }
    }
    SyncPlayerEquipmentFromHeldItem();
    return remaining == 0;
}

void RefreshCollectionSideQuest(SideQuestId id, int itemIndex)
{
    SideQuestRuntime& runtime =
        g_game.questBoard.sideQuests[static_cast<size_t>(id)];
    if (runtime.status != SideQuestStatus::Active &&
        runtime.status != SideQuestStatus::ReadyToTurnIn)
    {
        return;
    }
    const SideQuestDefinition& definition = SideQuestDef(id);
    runtime.progress = std::min(
        CarriedExactItemCount(itemIndex),
        definition.requiredProgress);
    runtime.status = runtime.progress >= definition.requiredProgress
        ? SideQuestStatus::ReadyToTurnIn
        : SideQuestStatus::Active;
}

void CloseQuestBoard(bool restoreMouse)
{
    g_game.questBoard.open = false;
    g_game.questBoard.confirmationInputArmed = true;
    if (restoreMouse && g_renderer.hwnd)
    {
        CaptureMouse(g_renderer.hwnd, ShouldCaptureMouseForGameplay());
    }
}

void RewardCompletedSideQuest(SideQuestId id)
{
    SideQuestRuntime& runtime =
        g_game.questBoard.sideQuests[static_cast<size_t>(id)];
    const SideQuestDefinition& definition = SideQuestDef(id);
    const int distanceBonus = IsCourierSideQuest(id)
        ? std::max(0, runtime.stars - 1) * 45
        : 0;
    g_game.ship.gold += definition.rewardGold + distanceBonus;
    GainExperience(static_cast<float>(
        definition.rewardExperience + distanceBonus / 2));
    runtime.status = SideQuestStatus::Completed;
    if (g_game.questBoard.trackedSideQuest == static_cast<int>(id))
    {
        g_game.questBoard.trackedSideQuest = -1;
        g_game.firstContract.destinationHintEnabled = true;
    }
    PlayUiSfx(UiSfxCue::Coin);
    LogMessage(L"Side contract complete. Reward received.");
}

bool AcceptSideQuest(SideQuestId id)
{
    SideQuestRuntime& runtime =
        g_game.questBoard.sideQuests[static_cast<size_t>(id)];
    if (runtime.status != SideQuestStatus::Available)
    {
        return false;
    }
    runtime.status = SideQuestStatus::Active;
    runtime.progress = 0;
    runtime.deliveryDistanceSailed = 0.0f;
    runtime.deliveryEncounterTriggered = false;
    if (id == SideQuestId::VerdantFog)
    {
        runtime.localWeatherStrength = 1.0f;
        runtime.localWeatherDissipating = false;
    }
    g_game.questBoard.trackedSideQuest = static_cast<int>(id);
    g_game.firstContract.destinationHintEnabled = false;
    const int islandIndex = IslandIndexAtGrid(
        runtime.targetGridX,
        runtime.targetGridZ);
    if (islandIndex >= 0)
    {
        g_game.islands[static_cast<size_t>(islandIndex)].charted = true;
        g_game.mapSelectedX = runtime.targetGridX;
        g_game.mapSelectedZ = runtime.targetGridZ;
        g_game.mapHasSelection = true;
    }
    RefreshCollectionSideQuest(SideQuestId::CoconutOrder, kCoconutItemIndex);
    LogMessage(L"Side contract accepted and marked on the chart.");
    return true;
}

bool ConsumeFirstContractTrophy();

bool CompleteFirstContractAtBoard()
{
    auto& contract=g_game.firstContract;
    if (!HomePortNoticeBoardIsAvailable() ||
        Length2D(g_game.captainPosition,HomePortNoticeBoardWorldPosition())>2.7f ||
        contract.rewardClaimed ||
        (contract.phase!=FirstContractPhase::ReturnToGuide && contract.phase!=FirstContractPhase::TrophyRecovered)) return false;
    if (!ConsumeFirstContractTrophy())
    {
        LogMessage(L"The gang token must be in your inventory to finish the contract.");
        return false;
    }
    contract.rewardClaimed=true; contract.phase=FirstContractPhase::Completed; contract.completionDisplayTimer=3.f;
    g_game.ship.gold+=180; g_game.ship.infamy+=10; GainExperience(80.f);
    LogMessage(L"First contract completed: 180 gold, 10 infamy, 80 experience.");
    return true;
}

bool ActivateSelectedQuestBoardEntry()
{
    const int selection = std::clamp(
        g_game.questBoard.selection,
        0,
        kSideQuestCount);
    if (selection == 0)
    {
        if (CompleteFirstContractAtBoard()) return true;
        if (g_game.firstContract.phase != FirstContractPhase::Offered)
        {
            return false;
        }
        g_game.onboarding.phase = OnboardingPhase::ContractReady;
        g_game.firstContract.phase = FirstContractPhase::Accepted;
        g_game.firstContract.destinationHintEnabled = true;
        g_game.questBoard.trackedSideQuest = -1;
        g_game.mapSelectedX = kFirstContractIslandGridX;
        g_game.mapSelectedZ = kFirstContractIslandGridZ;
        g_game.mapHasSelection = true;
        LogMessage(L"Main contract accepted: sail north to Gullhook Isle.");
        return true;
    }

    const SideQuestId id = static_cast<SideQuestId>(selection - 1);
    SideQuestRuntime& runtime =
        g_game.questBoard.sideQuests[static_cast<size_t>(id)];
    if (runtime.status == SideQuestStatus::Available)
    {
        if (IsCourierSideQuest(id))
        {
            CloseQuestBoard(true);
            LogMessage(L"Courier manifests are issued by the harbor dispatcher in the plaza.");
            return true;
        }
        return AcceptSideQuest(id);
    }
    RefreshCollectionSideQuest(SideQuestId::CoconutOrder, kCoconutItemIndex);
    if (runtime.status != SideQuestStatus::ReadyToTurnIn)
    {
        return false;
    }
    if (id == SideQuestId::CoconutOrder &&
        !ConsumeCarriedExactItems(kCoconutItemIndex, SideQuestDef(id).requiredProgress))
    {
        return false;
    }
    if (IsCourierSideQuest(id))
    {
        return false;
    }
    RewardCompletedSideQuest(id);
    return true;
}

void ToggleSelectedQuestTracking()
{
    const int selection = std::clamp(
        g_game.questBoard.selection,
        0,
        kSideQuestCount);
    if (selection == 0)
    {
        g_game.questBoard.trackedSideQuest = -1;
        g_game.firstContract.destinationHintEnabled =
            !g_game.firstContract.destinationHintEnabled;
        return;
    }
    const int sideIndex = selection - 1;
    const SideQuestRuntime& runtime =
        g_game.questBoard.sideQuests[static_cast<size_t>(sideIndex)];
    if (runtime.status != SideQuestStatus::Active &&
        runtime.status != SideQuestStatus::ReadyToTurnIn)
    {
        return;
    }
    if (g_game.questBoard.trackedSideQuest == sideIndex)
    {
        g_game.questBoard.trackedSideQuest = -1;
        g_game.firstContract.destinationHintEnabled = true;
    }
    else
    {
        g_game.questBoard.trackedSideQuest = sideIndex;
        g_game.firstContract.destinationHintEnabled = false;
    }
}

void NotifySideQuestUnitDefeated(const FootUnit& unit)
{
    if (unit.sideQuestId < 0 || unit.sideQuestId >= kSideQuestCount)
    {
        return;
    }
    const SideQuestId id = static_cast<SideQuestId>(unit.sideQuestId);
    SideQuestRuntime& runtime =
        g_game.questBoard.sideQuests[static_cast<size_t>(id)];
    if (runtime.status != SideQuestStatus::Active)
    {
        return;
    }
    const SideQuestDefinition& definition = SideQuestDef(id);
    if (id == SideQuestId::VerdantFog && unit.kind == FootUnitKind::SeaWitch)
    {
        runtime.localWeatherDissipating = true;
    }
    runtime.progress = std::min(runtime.progress + 1, definition.requiredProgress);
    if (runtime.progress >= definition.requiredProgress)
    {
        runtime.status = SideQuestStatus::ReadyToTurnIn;
        LogMessage(L"Side contract objective complete. Return to the notice board.");
    }
}

bool QuestCourierContactIsAvailable(SideQuestId id)
{
    if (!IsCourierSideQuest(id))
    {
        return false;
    }
    const SideQuestRuntime& runtime =
        g_game.questBoard.sideQuests[static_cast<size_t>(id)];
    if (runtime.status != SideQuestStatus::Active)
    {
        return false;
    }
    const int islandIndex = IslandIndexAtGrid(
        runtime.targetGridX,
        runtime.targetGridZ);
    return islandIndex >= 0 &&
        g_game.activeWorldIslandIndex == islandIndex &&
        IsIslandInteractionScene();
}

XMFLOAT3 QuestCourierContactWorldPosition(SideQuestId id)
{
    if (!IsCourierSideQuest(id))
    {
        return {};
    }
    const SideQuestRuntime& runtime =
        g_game.questBoard.sideQuests[static_cast<size_t>(id)];
    const int islandIndex = IslandIndexAtGrid(
        runtime.targetGridX,
        runtime.targetGridZ);
    if (islandIndex < 0)
    {
        return {};
    }
    const Island& island = g_game.islands[static_cast<size_t>(islandIndex)];
    const IslandTownLayout layout = MakeTownLayout(island);
    XMFLOAT3 local = layout.plazaCenter;
    const float side = id == SideQuestId::PriorityCourier ? 1.0f : -1.0f;
    local.x += side * std::min(4.2f, layout.plazaHalf.x * 0.40f);
    local.z += std::min(2.8f, layout.plazaHalf.y * 0.32f);
    local.y = GroundY();
    XMFLOAT3 position = IslandLocalToWorld(island, local);
    position.y = SceneVisualGroundY(position);
    return position;
}

bool CompleteCourierDelivery(SideQuestId id)
{
    if (!IsCourierSideQuest(id) ||
        !QuestCourierContactIsAvailable(id) ||
        Length2D(g_game.captainPosition, QuestCourierContactWorldPosition(id)) > 2.4f)
    {
        return false;
}
    SideQuestRuntime& runtime =
        g_game.questBoard.sideQuests[static_cast<size_t>(id)];
    if (id == SideQuestId::PriorityCourier && !runtime.deliveryEncounterTriggered)
    {
        LogMessage(L"The priority manifest has not cleared its open-sea checkpoint.");
        return false;
    }
    runtime.progress = 1;
    runtime.status = SideQuestStatus::ReadyToTurnIn;
    RewardCompletedSideQuest(id);
    LogMessage(id == SideQuestId::PriorityCourier
        ? L"Locked priority cargo delivered to the harbor contact."
        : L"Parcel delivered to the harbor contact.");
    return true;
}

void UpdateSideQuestRuntime(float dt)
{
    RefreshCollectionSideQuest(SideQuestId::CoconutOrder, kCoconutItemIndex);

    SideQuestRuntime& priorityCourier = g_game.questBoard.sideQuests[
        static_cast<size_t>(SideQuestId::PriorityCourier)];
    if (priorityCourier.status == SideQuestStatus::Active &&
        !priorityCourier.deliveryEncounterTriggered &&
        dt > 0.0f &&
        g_game.flow == GameFlow::Playing &&
        g_game.scene == SceneKind::WorldMap &&
        g_game.mode == PlayerMode::ShipSteering &&
        !g_game.shipBattleActive)
    {
        const float sailed = std::max(
            Length2D(g_game.previousShipPosition, g_game.shipPosition),
            ShipVelocityMagnitude() * dt);
        if (sailed > 0.001f && ShipVelocityMagnitude() >= 1.0f)
        {
            priorityCourier.deliveryDistanceSailed += sailed;
        }
        bool outsideTownSafety = true;
        for (const Island& island : g_game.islands)
        {
            if (island.kind == IslandKind::Town &&
                Length2D(island.position, g_game.shipPosition) <= 300.0f)
            {
                outsideTownSafety = false;
                break;
            }
        }
        if (priorityCourier.deliveryDistanceSailed >= 320.0f &&
            outsideTownSafety &&
            !g_game.inventoryOpen &&
            !g_game.narrative.open &&
            !g_game.questBoard.open &&
            !g_game.pauseMenuOpen)
        {
            ShipEncounterSpec spec;
            spec.seed = g_game.worldSeed ^
                ((g_game.seaEncounter.encounterSerial + 1u) * 0x9E3779B9u) ^
                0xC46F6A91u;
            spec.tier = std::clamp(std::max(3, priorityCourier.stars), 3, 4);
            spec.enemyCount = priorityCourier.stars >= 5 ? 2 : 1;
            spec.openingDistance = 88.0f;
            spec.forced = true;
            spec.faction = ShipEncounterFaction::Pirate;
            priorityCourier.deliveryEncounterTriggered = true;
            BeginShipEncounter(spec);
            LogMessage(L"Pirates have identified the priority cargo and are closing fast.");
        }
    }

    if (g_game.weatherBlobCount <= 0)
    {
        InitializeWeatherBlobs();
    }

    const auto releaseQuestWeather = [](int blobIndex)
    {
        if (blobIndex < 0 || blobIndex >= g_game.weatherBlobCount)
        {
            return;
        }
        WeatherBlob& blob = g_game.weatherBlobs[static_cast<size_t>(blobIndex)];
        if (!blob.questAnchored)
        {
            return;
        }
        blob.questAnchored = false;
        blob.matureIntensity = blob.type == WeatherBlobType::StormCloud
            ? WeatherBlobIntensityProfile{1.0f, 0.78f, 0.82f, 0.34f, 0.92f, 1.0f, 1.0f}
            : WeatherBlobIntensityProfile{0.08f, 0.16f, 0.06f, 0.92f, 0.30f, 0.0f, 0.04f};
        RecycleWeatherBlobLifecycle(blob, blobIndex);
    };

    const auto updateQuestWeather = [&releaseQuestWeather, dt](
        SideQuestId id,
        int blobIndex,
        WeatherBlobType type,
        float radius,
        float innerRadius,
        float dissipationSeconds)
    {
        SideQuestRuntime& runtime =
            g_game.questBoard.sideQuests[static_cast<size_t>(id)];
        if (runtime.status == SideQuestStatus::Available)
        {
            runtime.localWeatherStrength = 0.0f;
            runtime.localWeatherDissipating = false;
            releaseQuestWeather(blobIndex);
            return;
        }
        if (runtime.status == SideQuestStatus::ReadyToTurnIn ||
            runtime.status == SideQuestStatus::Completed)
        {
            runtime.localWeatherDissipating = true;
        }
        if (!runtime.localWeatherDissipating)
        {
            runtime.localWeatherStrength = 1.0f;
        }
        else
        {
            runtime.localWeatherStrength = std::max(
                0.0f,
                runtime.localWeatherStrength -
                    std::max(dt, 0.0f) / std::max(dissipationSeconds, 1.0f));
        }

        if (runtime.localWeatherStrength <= 0.0001f ||
            blobIndex < 0 || blobIndex >= g_game.weatherBlobCount)
        {
            runtime.localWeatherStrength = 0.0f;
            releaseQuestWeather(blobIndex);
            return;
        }
        const int islandIndex = IslandIndexAtGrid(
            runtime.targetGridX,
            runtime.targetGridZ);
        if (islandIndex < 0)
        {
            releaseQuestWeather(blobIndex);
            return;
        }

        const Island& island = g_game.islands[static_cast<size_t>(islandIndex)];
        WeatherBlob& blob = g_game.weatherBlobs[static_cast<size_t>(blobIndex)];
        blob.questAnchored = true;
        blob.type = type;
        blob.center = {island.position.x, island.position.z};
        blob.velocity = {0.0f, 0.0f};
        blob.windDirection = {0.72f, 0.69f};
        blob.radius = radius;
        blob.innerRadius = innerRadius;
        blob.matureRadius = radius;
        blob.matureInnerRatio = innerRadius / std::max(radius, 1.0f);
        blob.lifecycleWeight = Clamp01(runtime.localWeatherStrength);
        blob.lifecyclePhase = runtime.localWeatherDissipating
            ? WeatherBlobLifecyclePhase::Decay
            : WeatherBlobLifecyclePhase::Mature;
        blob.lifecyclePhase01 = runtime.localWeatherDissipating
            ? 1.0f - blob.lifecycleWeight
            : 0.5f;
        blob.boundaryBreakup = 1.0f + (1.0f - blob.lifecycleWeight) * 0.55f;

        if (type == WeatherBlobType::StormCloud)
        {
            blob.rain = 1.0f;
            blob.wind = 1.0f;
            blob.wave = 1.0f;
            blob.fog = 0.34f;
            blob.cloudDarkness = 1.0f;
            blob.lightning = 1.0f;
            blob.storm = 1.0f;
            blob.matureIntensity = {1.0f, 1.0f, 1.0f, 0.34f, 1.0f, 1.0f, 1.0f};
        }
        else
        {
            blob.rain = 0.02f;
            blob.wind = 0.08f;
            blob.wave = 0.05f;
            blob.fog = 1.0f;
            blob.cloudDarkness = 0.58f;
            blob.lightning = 0.0f;
            blob.storm = 0.0f;
            blob.matureIntensity = {0.02f, 0.08f, 0.05f, 1.0f, 0.58f, 0.0f, 0.0f};
        }
    };

    updateQuestWeather(
        SideQuestId::VerdantFog,
        kVerdantQuestWeatherBlobIndex,
        WeatherBlobType::FogBank,
        480.0f,
        245.0f,
        60.0f);
}

void SpawnFirstContractTrophyPickup(const XMFLOAT3& position)
{
    if ((g_game.firstContract.objectiveFlags & FirstContractTrophySecured) != 0)
    {
        return;
    }
    for (const ScenePickup& pickup : g_game.scenePickups)
    {
        if (!pickup.collected && pickup.kind == PickupKind::QuestItem)
        {
            return;
        }
    }
    ScenePickup trophy;
    trophy.kind = PickupKind::QuestItem;
    trophy.itemIndex = kGangTokenItemIndex;
    trophy.position = position;
    trophy.position.y = GroundY();
    trophy.pickupLockTimer = 0.35f;
    g_game.scenePickups.push_back(trophy);
}

void NotifyFirstContractBanditDefeated(const XMFLOAT3& proofPosition)
{
    // In the prologue, proof is recovered at the shrine, not on the body.
    if (PiratePrologue::Active()) return;
    if (g_game.firstContract.phase != FirstContractPhase::Accepted &&
        g_game.firstContract.phase != FirstContractPhase::AtBanditIsland)
    {
        return;
    }

    if (!IsWorldIslandWalk() ||
        g_game.activeWorldIslandIndex < 0 ||
        g_game.activeWorldIslandIndex >= static_cast<int>(g_game.islands.size()))
    {
        return;
    }
    const Island& island = g_game.islands[static_cast<size_t>(g_game.activeWorldIslandIndex)];
    if (island.gridX != kFirstContractIslandGridX || island.gridZ != kFirstContractIslandGridZ)
    {
        return;
    }

    int banditsRemaining = 0;
    for (const FootUnit& unit : g_game.footUnits)
    {
        if (unit.alive &&
            unit.team == UnitTeam::Enemy &&
            (unit.kind == FootUnitKind::Pirate || unit.kind == FootUnitKind::PirateGunner))
        {
            ++banditsRemaining;
        }
    }
    if (banditsRemaining > 0)
    {
        wchar_t line[96]{};
        swprintf_s(line, LocalizedMessageText(L"Bandit down. %d remain in the crew."), banditsRemaining);
        LogMessage(line);
        return;
    }

    g_game.firstContract.objectiveFlags |= FirstContractBanditsDefeated;
    SpawnFirstContractTrophyPickup(proofPosition);
    LogMessage(L"Bandit crew eliminated. Their gang token dropped nearby.");
}

bool SecureFirstContractTrophy()
{
    if ((g_game.firstContract.objectiveFlags & FirstContractBanditsDefeated) == 0)
    {
        return false;
    }
    if ((g_game.firstContract.objectiveFlags & FirstContractTrophySecured) != 0)
    {
        return PlayerInventoryHasItem(kGangTokenItemIndex);
    }
    if (!PiratePickupNotifications::CollectItem(kGangTokenItemIndex, -1, 0u))
    {
        LogMessage(L"The gang token needs an empty 2 x 2 space in your backpack.");
        return false;
    }
    g_game.firstContract.objectiveFlags |= FirstContractTrophySecured;
    g_game.firstContract.phase = FirstContractPhase::TrophyRecovered;
    g_game.mapSelectedX = kGoldenSliceHomePortGridX;
    g_game.mapSelectedZ = kGoldenSliceHomePortGridZ;
    g_game.mapHasSelection = true;
    LogMessage(L"Gang token packed. Return it to the Goldenwake tavern notice board.");
    return true;
}

bool ConsumeFirstContractTrophy()
{
    const int slot = FindInventorySlotForExactItem(kGangTokenItemIndex);
    if (slot < 0) return false;
    const size_t index = static_cast<size_t>(slot);
    g_game.inventory[index] = -1;
    g_game.inventoryCharges[index] = 0;
    g_game.inventoryAffixes[index] = 0u;
    g_game.inventoryContainer[index] = kInventoryContainerBackpack;
    g_game.inventoryChestId[index] = 0;
    g_game.inventoryGridX[index] = -20;
    g_game.inventoryGridY[index] = -20;
    g_game.inventoryGridRotated[index] = false;
    if (g_game.inventorySelection == slot) g_game.inventorySelection = -1;
    for (HeldItemSlot& held : g_game.heldItemSlots)
    {
        if (held.kind == HeldItemSlotKind::InventoryItem && held.index == slot) held = {};
    }
    return true;
}









bool IsOnboardingMaraSparring()
{
    return false; // Retained observation ABI only.
}







void UpdateOnboardingRuntime(float dt)
{
    if (g_navalTestActive || dt <= 0.0f) return;
    auto& arrival = g_game.onboarding;
    if (HomePortContractWorkIsAvailable() && arrival.phase == OnboardingPhase::SeaApproach)
    {
        arrival.phase = OnboardingPhase::NoticeBoard;
        g_game.lastSafeTownIslandIndex = g_game.activeWorldIslandIndex;
        LogMessage(L"Goldenwake Harbor reached. Check the tavern notice board for work.");
    }
}

void UpdateFirstContractRuntime(float dt)
{
    if (PiratePrologue::Active()) return;
    if (g_navalTestActive) return;
    FirstContractRuntime& contract = g_game.firstContract;
    const float frameSeconds = std::max(0.0f, dt);
    contract.elapsedSeconds += frameSeconds;
    if (contract.phase == FirstContractPhase::Completed)
    {
        contract.completionDisplayTimer = std::max(
            0.0f,
            contract.completionDisplayTimer - frameSeconds);
    }

    if (contract.phase == FirstContractPhase::Accepted)
    {
        const bool aboardRaft = g_game.scene == SceneKind::WorldMap &&
            (g_game.mode == PlayerMode::DeckWalk || g_game.mode == PlayerMode::ShipSteering) &&
            g_game.activeWorldIslandIndex < 0;
        if (aboardRaft && (contract.objectiveFlags & FirstContractRaftBoarded) == 0)
        {
            contract.objectiveFlags |= FirstContractRaftBoarded;
            LogMessage(L"Back aboard the raft. Walk to the stern and take the helm.");
        }
        if (g_game.mode == PlayerMode::ShipSteering &&
            (contract.objectiveFlags & FirstContractHelmTaken) == 0)
        {
            contract.objectiveFlags |= FirstContractRaftBoarded | FirstContractHelmTaken;
            LogMessage(L"At the raft helm. Press M to open the sea chart.");
        }
        if ((contract.objectiveFlags & FirstContractHelmTaken) != 0 &&
            IsInventoryChartTabOpen() &&
            (contract.objectiveFlags & FirstContractChartOpened) == 0)
        {
            contract.objectiveFlags |= FirstContractChartOpened;
            LogMessage(L"Gullhook bandit camp confirmed on the chart. Close the chart and sail north.");
        }

        const int contractIslandIndex = IslandIndexAtGrid(kFirstContractIslandGridX, kFirstContractIslandGridZ);
        const bool b2CoastNearby = contractIslandIndex >= 0 &&
            g_game.autoLoadedWorldIslandIndex == contractIslandIndex;
        if (b2CoastNearby &&
            (contract.objectiveFlags & FirstContractB2CoastReached) == 0)
        {
            contract.objectiveFlags |= FirstContractB2CoastReached;
            LogMessage(L"Gullhook coast ahead. Release W and hold S to slow the raft.");
        }
        if (b2CoastNearby &&
            ShipVelocityMagnitude() <= kDockingMaxSpeed &&
            (contract.objectiveFlags & FirstContractB2RaftStopped) == 0)
        {
            contract.objectiveFlags |= FirstContractB2RaftStopped;
            LogMessage(L"Raft slow enough to land. Press Tab to leave the helm.");
        }
        if ((contract.objectiveFlags & FirstContractB2RaftStopped) != 0 &&
            b2CoastNearby &&
            g_game.mode != PlayerMode::ShipSteering &&
            (contract.objectiveFlags & FirstContractB2HelmLeft) == 0)
        {
            contract.objectiveFlags |= FirstContractB2HelmLeft;
            LogMessage(L"Helm released. Cross the starboard ramp and walk onto Gullhook Isle.");
        }
    }

    if ((contract.objectiveFlags & FirstContractTrophySecured) != 0 &&
        contract.phase != FirstContractPhase::Completed)
    {
        const bool aboardReturnRaft = g_game.scene == SceneKind::WorldMap &&
            (g_game.mode == PlayerMode::DeckWalk || g_game.mode == PlayerMode::ShipSteering) &&
            g_game.activeWorldIslandIndex < 0;
        if (aboardReturnRaft &&
            (contract.objectiveFlags & FirstContractReturnRaftBoarded) == 0)
        {
            contract.objectiveFlags |= FirstContractReturnRaftBoarded;
            LogMessage(L"Gang token aboard. Take the helm and prepare to return to Goldenwake Harbor.");
        }
        if (g_game.mode == PlayerMode::ShipSteering &&
            (contract.objectiveFlags & FirstContractReturnHelmTaken) == 0)
        {
            contract.objectiveFlags |=
                FirstContractReturnRaftBoarded | FirstContractReturnHelmTaken;
            LogMessage(L"At the helm. Press M to confirm the Goldenwake turn-in marker.");
        }
        if ((contract.objectiveFlags & FirstContractReturnHelmTaken) != 0 &&
            IsInventoryChartTabOpen() &&
            (contract.objectiveFlags & FirstContractReturnChartOpened) == 0)
        {
            contract.objectiveFlags |= FirstContractReturnChartOpened;
            LogMessage(L"Goldenwake return marker confirmed. Close the chart and sail south.");
        }

        const int homeIslandIndex = IslandIndexAtGrid(
            kGoldenSliceHomePortGridX,
            kGoldenSliceHomePortGridZ);
        const bool b1CoastNearby = homeIslandIndex >= 0 &&
            g_game.autoLoadedWorldIslandIndex == homeIslandIndex;
        if (b1CoastNearby &&
            (contract.objectiveFlags & FirstContractB1CoastReached) == 0)
        {
            contract.objectiveFlags |= FirstContractB1CoastReached;
            LogMessage(L"Goldenwake Harbor ahead. Slow the raft before landing.");
        }
        if (b1CoastNearby &&
            ShipVelocityMagnitude() <= kDockingMaxSpeed &&
            (contract.objectiveFlags & FirstContractB1RaftStopped) == 0)
        {
            contract.objectiveFlags |= FirstContractB1RaftStopped;
            LogMessage(L"Raft slow enough. Press Tab to leave the helm and go ashore.");
        }
        if ((contract.objectiveFlags & FirstContractB1RaftStopped) != 0 &&
            b1CoastNearby &&
            g_game.mode != PlayerMode::ShipSteering &&
            (contract.objectiveFlags & FirstContractB1HelmLeft) == 0)
        {
            contract.objectiveFlags |= FirstContractB1HelmLeft;
            LogMessage(L"Go ashore and deliver the gang token at the tavern notice board.");
        }

        contract.phase = HomePortContractWorkIsAvailable()
            ? FirstContractPhase::ReturnToGuide
            : FirstContractPhase::TrophyRecovered;
        return;
    }

    if ((contract.phase == FirstContractPhase::Accepted ||
            contract.phase == FirstContractPhase::AtBanditIsland) &&
        IsWorldIslandWalk() &&
        g_game.activeWorldIslandIndex >= 0 &&
        g_game.activeWorldIslandIndex < static_cast<int>(g_game.islands.size()))
    {
        const Island& island = g_game.islands[static_cast<size_t>(g_game.activeWorldIslandIndex)];
        contract.phase = island.gridX == kFirstContractIslandGridX &&
                island.gridZ == kFirstContractIslandGridZ
            ? FirstContractPhase::AtBanditIsland
            : FirstContractPhase::Accepted;
    }
}

void SelectNarrativeOption(int optionIndex)
{
    if (!IsNarrativeOpen() || optionIndex < 0 || optionIndex >= g_game.narrative.optionCount)
    {
        return;
    }

    g_game.narrative.selection = optionIndex;
    const NarrativeAction action = g_game.narrative.options[static_cast<size_t>(optionIndex)].action;
    const NarrativeSpeakerKind speakerKind = g_game.narrative.speakerKind;
    const int subjectIndex = g_game.narrative.subjectIndex;
    switch (action)
    {
    case NarrativeAction::AcceptFirstContract:
        if (speakerKind == NarrativeSpeakerKind::NoticeBoard &&
            g_game.firstContract.phase == FirstContractPhase::Offered)
        {
            g_game.onboarding.phase = OnboardingPhase::ContractReady;
            g_game.firstContract.phase = FirstContractPhase::Accepted;
            g_game.mapSelectedX = kFirstContractIslandGridX;
            g_game.mapSelectedZ = kFirstContractIslandGridZ;
            g_game.mapHasSelection = true;
            LogMessage(L"Notice board contract accepted: sail north to Gullhook Isle and eliminate the roaming bandits.");
            CloseNarrative(true);
        }
        break;
    case NarrativeAction::AcceptStandardCourier:
        if (speakerKind == NarrativeSpeakerKind::Merchant &&
            subjectIndex == -2 &&
            AcceptSideQuest(SideQuestId::TownCourier))
        {
            BuildHarborCourierDispatcherNarrative();
            LogMessage(L"Routine harbor parcel signed out. Deliver it to the marked contact.");
        }
        break;
    case NarrativeAction::AcceptPriorityCourier:
        if (speakerKind == NarrativeSpeakerKind::Merchant &&
            subjectIndex == -2 &&
            AcceptSideQuest(SideQuestId::PriorityCourier))
        {
            BuildHarborCourierDispatcherNarrative();
            LogMessage(L"Locked priority chest signed out. The distant contact is marked on the chart.");
        }
        break;
    case NarrativeAction::OpenShop:
        CloseNarrative(false);
        OpenShop(subjectIndex);
        if (!g_game.shopOpen && g_renderer.hwnd)
        {
            CaptureMouse(g_renderer.hwnd, true);
        }
        break;
    case NarrativeAction::AskCrewStatus:
        if (speakerKind == NarrativeSpeakerKind::Crew && subjectIndex >= 0 && subjectIndex < ActiveCrewCount())
        {
            const CrewMember& member = g_game.crewMembers[static_cast<size_t>(subjectIndex)];
            char line[192]{};
            std::snprintf(line, sizeof(line), "HEALTH %d OF %d. HUNGER %d PERCENT. MORALE %d PERCENT. FATIGUE %d PERCENT.",
                member.health,
                member.maxHealth,
                static_cast<int>(Clamp01(member.hunger) * 100.0f + 0.5f),
                static_cast<int>(Clamp01(member.morale) * 100.0f + 0.5f),
                static_cast<int>(Clamp01(member.fatigue) * 100.0f + 0.5f));
            SetNarrativeLine(member.name[0] ? member.name : "CREW MATE", line);
            ClearNarrativeOptions();
            AddNarrativeOption("BACK", NarrativeAction::None);
            AddNarrativeOption("THAT IS ALL", NarrativeAction::Close);
            g_game.narrative.stage = 1;
        }
        break;
    case NarrativeAction::AskCrewWork:
        if (speakerKind == NarrativeSpeakerKind::Crew && subjectIndex >= 0 && subjectIndex < ActiveCrewCount())
        {
            const CrewMember& member = g_game.crewMembers[static_cast<size_t>(subjectIndex)];
            char line[192]{};
            std::snprintf(line, sizeof(line), "MY CURRENT DUTY IS %s. I WILL KEEP AT IT UNTIL YOU CHANGE THE ROSTER ORDER.", WorkPriorityName(member.workPriority));
            SetNarrativeLine(member.name[0] ? member.name : "CREW MATE", line);
            ClearNarrativeOptions();
            AddNarrativeOption("BACK", NarrativeAction::None);
            AddNarrativeOption("THAT IS ALL", NarrativeAction::Close);
            g_game.narrative.stage = 1;
        }
        break;
    case NarrativeAction::None:
        if (speakerKind == NarrativeSpeakerKind::Crew && subjectIndex >= 0 && subjectIndex < ActiveCrewCount())
        {
            g_game.narrative.stage = 0;
            BuildCrewGreeting(subjectIndex);
        }
        break;
    case NarrativeAction::Close:
    default:
        CloseNarrative(true);
        break;
    }
}

void MoveNarrativeSelection(int delta)
{
    if (!IsNarrativeOpen() || g_game.narrative.optionCount <= 0)
    {
        return;
    }
    const int count = g_game.narrative.optionCount;
    g_game.narrative.selection = (g_game.narrative.selection + delta + count) % count;
}

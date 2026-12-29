#pragma once

XMFLOAT3 ProgressionPlayerWorldPosition()
{
    if (g_game.scene == SceneKind::ShipDeck)
        return ShipVisualLocalToWorld(g_game.captainPosition, g_game.shipPosition, g_game.shipYaw);
    return CaptainWorldPosition();
}

XMFLOAT3 DeathDropVisualPosition(int index)
{
    const auto& bag = g_game.deathDropBags.at(static_cast<size_t>(index));
    XMFLOAT3 world{bag.x, bag.y, bag.z};
    if (bag.floating) world.y = PlayerWaterSurfaceY(world) + 0.12f;
    return g_game.scene == SceneKind::ShipDeck
        ? ShipVisualWorldToLocal(world, g_game.shipPosition, g_game.shipYaw) : world;
}

void CapturePersonalDeathDrop()
{
    if (PirateVoyage::runtime.personalDeathPending || PirateSave::IsTemporaryVoyage() ||
        g_game.playerHealth > 0 || g_game.ship.hull <= 0) return;
    CancelCabinMenuForTransition();
    PirateProgression::DeathDropBag bag;
    bag.id = g_game.nextDeathDropId;
    bag.worldSeed = g_game.worldSeed;
    const auto position = ProgressionPlayerWorldPosition();
    bag.x = position.x; bag.y = position.y; bag.z = position.z;
    bag.floating = g_game.scene == SceneKind::ShipDeck || g_game.mode != PlayerMode::IslandWalk;
    if (g_game.scene == SceneKind::WorldMap && g_game.mode == PlayerMode::DeckWalk &&
        !CaptainHasOwnShipDeckSupport() && ActiveWorldTerrainIslandAt(position, 0.0f) >= 0)
        bag.floating = false;
    if (!bag.floating) bag.y = SceneVisualGroundY(position);
    auto quick = g_game.heldItemSlots;
    std::array<bool, kInventoryRecordCount> protectedRecords{};
    int protectedSlots = 0;
    for (size_t i = 0; i < quick.size(); ++i)
    {
        auto& slot = quick[i];
        if (slot.kind == HeldItemSlotKind::InventoryItem)
        {
            if (!IsValidInventorySlotIndex(slot.index) ||
                !IsValidItemIndex(g_game.inventory[static_cast<size_t>(slot.index)]) ||
                g_game.inventoryContainer[static_cast<size_t>(slot.index)] == kInventoryContainerShipChest ||
                protectedRecords[static_cast<size_t>(slot.index)]) slot = {};
            else
            {
                const size_t record = static_cast<size_t>(slot.index);
                protectedRecords[record] = true;
                slot = {HeldItemSlotKind::EquippedItem, g_game.inventory[record],
                    g_game.inventoryCharges[record], g_game.inventoryAffixes[record]};
            }
        }
        if (slot.kind != HeldItemSlotKind::Empty) protectedSlots = static_cast<int>(i) + 1;
    }
    for (size_t i = 0; i < g_game.inventory.size(); ++i)
        if (g_game.inventoryContainer[i] != kInventoryContainerShipChest && !protectedRecords[i] &&
            IsValidItemIndex(g_game.inventory[i]))
            bag.entries.push_back({g_game.inventory[i], g_game.inventoryCharges[i], g_game.inventoryAffixes[i]});
    const auto addEquipment = [&](int item, uint32_t affixes)
    {
        if (!IsValidItemIndex(item)) return;
        bag.entries.push_back({item, DefaultItemCharges(item), affixes});
    };
    const auto equipment = g_game.playerEquipment;
    addEquipment(equipment.clothing, 0);
    addEquipment(equipment.pocketA, 0);
    addEquipment(equipment.pocketB, 0);
    addEquipment(equipment.grapple, equipment.grappleAffixes);
    addEquipment(equipment.trinket, equipment.trinketAffixes);
    // Allocate the persistent owner before removing anything. Weapon equipment
    // fields are quickbar mirrors, not additional physical possessions.
    if (!bag.entries.empty())
    {
        g_game.deathDropBags.push_back(std::move(bag));
        ++g_game.nextDeathDropId;
    }
    g_game.heldItemSlots = quick;
    g_game.deathProtectedQuickSlots = protectedSlots;
    for (size_t i = 0; i < g_game.inventory.size(); ++i)
    {
        if (g_game.inventoryContainer[i] == kInventoryContainerShipChest) continue;
        g_game.inventory[i] = -1;
        g_game.inventoryCharges[i] = 0;
        g_game.inventoryAffixes[i] = 0;
        g_game.inventoryGridX[i] = g_game.inventoryGridY[i] = -1;
        g_game.inventoryGridRotated[i] = false;
        g_game.inventoryContainer[i] = kInventoryContainerBackpack;
        g_game.inventoryChestId[i] = 0;
    }
    g_game.playerEquipment = {};
    SyncPlayerEquipmentFromHeldItem();
    PirateVoyage::runtime.personalDeathPending = true;
    PirateVoyage::runtime.personalDeathElapsed = 0.0f;
    CloseNavalCommandWheel(false, false);
    g_game.inventoryOpen = g_game.shopOpen = g_game.lootContainerOpen = false;
    g_game.inventoryDragging = g_game.shopDragging = g_game.shopDragPending = false;
    g_game.studyingInventorySlot = -1;
    g_game.studyTimer = g_game.studyDuration = 0.0f;
    g_game.arrivalTransitionActive = false;
    ClearPlayerMeleeAction();
    ClearPlayerItemUseAction();
    EndPlayerRangedAim();
    EndPlayerGuard();
    StopPlayerHullRepair();
    g_game.playerGrappleActive = g_game.playerGrappleFiring = g_game.playerGrappleRetracting = false;
    g_game.playerGrappleHasAnchor = g_game.playerGrapplePullsTarget = false;
    g_game.playerGrappleVelocity = g_game.playerKnockbackVelocity = {};
    g_game.playerClimbingShipLadder = false;
    g_game.townLadder = {};
    g_game.playerDodgeActive = false;
    std::fill(std::begin(g_game.keys), std::end(g_game.keys), false);
    LogMessage(L"Your quickbar is safe. Other carried items remain where you fell.");
}

bool CollectDeathDropBag(int index)
{
    if (g_game.playerHealth <= 0 || !IsWalkMode() || index < 0 ||
        index >= static_cast<int>(g_game.deathDropBags.size())) return false;
    auto& bag = g_game.deathDropBags[static_cast<size_t>(index)];
    const auto player = ProgressionPlayerWorldPosition();
    const XMFLOAT3 location{bag.x, bag.floating ? PlayerWaterSurfaceY({bag.x, bag.y, bag.z}) : bag.y, bag.z};
    if (bag.worldSeed != g_game.worldSeed || Length2D(player, location) > 2.6f ||
        std::abs(player.y - location.y) > 3.0f) return false;
    bool picked = false;
    for (auto entry = bag.entries.begin(); entry != bag.entries.end();)
    {
        // One entry transfers atomically. Full bags retain all entries that do
        // not fit, so repeatedly pressing interact never destroys possessions.
        if (PiratePickupNotifications::CollectItem(entry->itemIndex, entry->charges, entry->affixes))
        { entry = bag.entries.erase(entry); picked = true; }
        else ++entry;
    }
    if (bag.entries.empty())
    {
        g_game.deathDropBags.erase(g_game.deathDropBags.begin() + index);
        LogMessage(L"Recovered all belongings.");
    }
    else LogMessage(picked ? L"Some belongings recovered. Make room for the rest." : L"Make room to recover these belongings.");
    return picked;
}

void BeginShipSunkGameOver()
{
    auto& voyage = PirateVoyage::runtime;
    if (voyage.gameOver) return;
    CancelCabinMenuForTransition();
    if (g_navalVoyageActive)
        ConsumeEncounterResolved(CurrentFormalNavalOutcome(PirateProgression::EncounterOutcome::PlayerShipSunk));
    voyage.gameOver = true;
    voyage.showGameOver = true;
    voyage.shipLossPending = true;
    StopShipMotion();
    g_game.flow = GameFlow::MainMenu; // freeze all world and narrative clocks
    std::fill(std::begin(g_game.keys), std::end(g_game.keys), false);
    g_game.pauseMenuOpen = false;
    g_game.inventoryOpen = false;
    g_game.shopOpen = false;
    g_game.lootContainerOpen = false;
    g_game.saveMenuOpen = false;
    g_game.questBoard.open = false;
    g_game.debugPanelOpen = false;
    g_game.inventoryDragging = false;
    g_game.shopDragging = false;
    g_game.shopDragPending = false;
    ResetNarrativeState();
    if (g_renderer.hwnd) CaptureMouse(g_renderer.hwnd, false);
    LogMessage(L"Your ship sank. Return to the main menu and start a new voyage.");
    // No save, loot, repair, reward or scene reconstruction here.
}

// Closed legacy UI query; no departure file is inspected.
bool DepartureSaveExists() { return false; }

// Implemented by the naval-owned casualty adapter, before this runtime header.
bool ResolveNavalCrewForRecovery();

bool RecoverPlayerAfterPersonalDeath()
{
    if (g_game.ship.hull <= 0 || PirateVoyage::runtime.shipLossPending) return false;
    if (IsShipBattleActive())
    {
        if (!ResolveNavalCrewForRecovery()) return false;
        if (!EndShipBattleToMap(L"The crew recovered you. Your belongings remain at the fall site.", true))
            return false;
    }
    // Land companions retain their existing physical actors and casualty
    // state. Marking them aboard here would duplicate them at ship stations.
    StopShipMotion();
    g_game.captainLocal = ShipHelmLocalPosition();
    g_game.captainY = g_game.captainLocal.y;
    const XMFLOAT3 deckPosition = CaptainWorldPositionFromShipLocal();
    CompleteWorldShipBoarding(deckPosition);
    g_game.playerHealth = std::max(1, g_game.playerMaxHealth);
    g_game.stamina = 1.0f;
    g_game.playerDeathAnimTimer = 0.0f;
    g_game.playerDamageFeedbackTimer = g_game.playerHitReactionTimer = 0.0f;
    g_game.playerControlLockTimer = g_game.playerSlowTimer = 0.0f;
    g_game.playerKnockbackVelocity = {};
    g_game.playerDodgeInvulnerableTimer = 2.0f;
    g_game.playerJumpAnimationActive = false;
    g_game.playerJumpBufferTimer = g_game.playerCoyoteTimer = 0.0f;
    g_game.playerWasAirborne = false;
    g_arenaCharacterPoseBlend = {};
    g_game.playerPeakFallSpeed = g_game.playerAirborneTimer = 0.0f;
    g_game.pauseMenuOpen = g_game.saveMenuOpen = g_game.questBoard.open = false;
    ResetNarrativeState();
    SyncPlayerEquipmentFromHeldItem();
    PirateVoyage::runtime.personalDeathPending = false;
    PirateVoyage::runtime.personalDeathElapsed = 0.0f;
    if (g_renderer.hwnd) CaptureMouse(g_renderer.hwnd, true);
    LogMessage(L"Recovered aboard. No levels or gold lost. Return to collect your belongings.");
    return true;
}

void FinishVoyageProgressionStep(float dt)
{
    if (PirateVoyage::runtime.gameOver) return;
    PirateProgression::FailureFacts facts;
    facts.temporarySession = PirateSave::IsTemporaryVoyage();
    facts.playing = g_game.flow == GameFlow::Playing;
    facts.shipSunk = PirateVoyage::runtime.shipLossPending || g_game.ship.hull <= 0;
    facts.playerDead = PirateVoyage::runtime.personalDeathPending || g_game.playerHealth <= 0;
    const auto action = PirateProgression::ChooseFailure(facts);
    if (action == PirateProgression::FailureAction::ShipSunkGameOver)
    {
        BeginShipSunkGameOver();
        return;
    }
    if (action == PirateProgression::FailureAction::RecoverPlayerWithDrop)
    {
        // Derived stat gains or an unrelated heal cannot bypass a committed
        // death transition and strand its pending transaction.
        if (PirateVoyage::runtime.personalDeathPending) g_game.playerHealth = 0;
        CapturePersonalDeathDrop();
        if (!g_game.pauseMenuOpen && !(g_navalVoyageActive && g_navalWheel.open))
            PirateVoyage::runtime.personalDeathElapsed += std::max(0.0f, dt);
        if (PirateVoyage::runtime.personalDeathElapsed >= 1.2f) RecoverPlayerAfterPersonalDeath();
    }
}

void UpdateGame(float dt)
{
    if(g_cabinMenu.open){UpdateCabinMenu(dt);return;}
    if (PirateSave::IsTemporaryVoyage())
    {
        UpdateGameSimulation(dt);
        return;
    }
    if (PirateVoyage::runtime.gameOver) return;
    FinishVoyageProgressionStep();
    if (PirateVoyage::runtime.gameOver) return;
    UpdateGameSimulation(dt);
    FinishVoyageProgressionStep(dt);
}

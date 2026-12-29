#pragma once
#include "pirate_reward_ledger.h"

bool ConsumeEncounterResolved(const PirateProgression::EncounterResolved& event)
{
    using namespace PirateProgression;
    auto& progress = g_game.progression;
    if (event.temporarySession || PirateSave::IsTemporaryVoyage() || event.voyage != progress.id ||
        event.voyage == 0 || event.encounter == 0 || event.encounter > g_game.seaEncounter.encounterSerial ||
        event.place.worldSeed != g_game.worldSeed || event.place.generationVersion != 0 ||
        event.place.island != 0 || event.place.site != 0 ||
        static_cast<unsigned>(event.outcome) > static_cast<unsigned>(EncounterOutcome::Cancelled)) return false;
    const auto prior = std::find_if(progress.encounters.begin(), progress.encounters.end(),
        [&](const EncounterResolved& entry) { return entry.encounter == event.encounter; });
    if (prior != progress.encounters.end()) return prior->outcome == event.outcome && prior->place == event.place;
    if (!g_navalVoyageActive || event.encounter != g_formalNavalEncounterId ||
        progress.encounters.size() >= kMaxEncounterRecords) return false;
    if (event.outcome == EncounterOutcome::PlayerShipSunk &&
        g_game.ship.hull > 0 && !PirateVoyage::runtime.shipLossPending) return false;
    if (event.outcome == EncounterOutcome::Cancelled &&
        (g_game.ship.hull <= 0 || (g_game.playerHealth > 0 && !PirateVoyage::runtime.personalDeathPending))) return false;
    if ((event.outcome == EncounterOutcome::Retreated || event.outcome == EncounterOutcome::Victory) &&
        !CanCompleteFormalNavalSession()) return false;
    if (event.outcome == EncounterOutcome::Victory)
    {
        if (!g_game.shipBattleWon || !g_game.shipBattleScuttling) return false;
        const RewardKey key{progress.id, event.encounter, kNavalSpoilsReward};
        if (!std::any_of(progress.claimed.begin(), progress.claimed.end(),
            [&](const RewardKey& claim) { return SameReward(claim, key); })) return false;
    }
    progress.encounters.push_back(event);
    return true;
}

bool ApplyNavalVictoryReward(ShipBattleReward reward, int& itemsTaken)
{
    using namespace PirateProgression;
    itemsTaken = 0;
    if (g_game.flow != GameFlow::Playing || !g_navalVoyageActive || !g_game.shipBattleWon ||
        !IsShipBattleChoiceOpen() || !CanCompleteFormalNavalSession() ||
        g_formalNavalEncounterId == 0 || g_formalNavalEncounterId != g_game.seaEncounter.encounterSerial ||
        (reward != ShipBattleReward::Destroy && reward != ShipBattleReward::Loot)) return false;
    // Temporary play still uses the real return/cleanup flow, but never
    // commits voyage rewards or durable claim/outcome records.
    if (PirateSave::IsTemporaryVoyage()) return true;
    auto& progress = g_game.progression;
    const RewardKey key{progress.id, g_formalNavalEncounterId, kNavalSpoilsReward};
    // A terminal encounter cannot be reopened to claim unearned spoils.
    if (std::any_of(progress.encounters.begin(), progress.encounters.end(),
        [&](const EncounterResolved& event) { return event.encounter == key.source; })) return false;
    if (progress.claimed.size() >= kMaxEncounterRecords || progress.encounters.size() >= kMaxEncounterRecords)
        return false;
    // Reserve both durable records before any reward mutation; final departure
    // can then record the terminal outcome without allocating.
    progress.encounters.reserve(progress.encounters.size() + 1);
    const auto result = ClaimInstalledEquipment(progress.claimed, progress.id, key, [&]()
    {
        const int tier = std::clamp(g_game.enemyShipTier, 1, 4);
        const bool destroy = reward == ShipBattleReward::Destroy;
        const int gold = destroy ? 32 + tier * 28 : 12 + tier * 14;
        const int infamy = destroy ? 6 + tier * 2 : 4 + tier;
        g_game.ship.gold = static_cast<int>(std::min<int64_t>(INT_MAX, static_cast<int64_t>(g_game.ship.gold) + gold));
        g_game.ship.infamy = static_cast<int>(std::min<int64_t>(INT_MAX, static_cast<int64_t>(g_game.ship.infamy) + infamy));
        if (destroy)
        {
            const int item = ItemIndexForTier(ItemKind::TradeGood, tier, 0);
            itemsTaken = item >= 0 && AddInventoryItem(item, 0) ? 1 : 0;
            GainExperience(8.0f + static_cast<float>(tier) * 3.0f);
        }
        else
        {
            AddShipMaterials(4 + tier * 2);
            for (int i = 0; i < 1 + tier / 2; ++i)
            {
                const XMFLOAT3 salt{g_game.enemyShipPosition.x + i * 0.73f, g_game.enemyShipPosition.y,
                    g_game.enemyShipPosition.z + tier * 0.41f};
                const int item = RollLootItemIndex(tier, salt, static_cast<float>(i) + g_game.shipBattleTimer);
                if (item >= 0 && AddInventoryItem(item, Item(item).kind == ItemKind::Book ? 1 : 0)) ++itemsTaken;
            }
            GainExperience(7.0f + static_cast<float>(tier) * 2.0f);
        }
        const int captain = g_game.seaEncounter.pending.namedCaptainIndex;
        if (captain >= 0 && captain < static_cast<int>(g_game.namedCaptains.size()))
        {
            g_game.namedCaptains[static_cast<size_t>(captain)].defeated = true;
            g_game.namedCaptains[static_cast<size_t>(captain)].unlocked = false;
        }
        else if (g_game.ordinaryShipVictories < INT_MAX) ++g_game.ordinaryShipVictories;
        const int pirate = g_game.activePirateGridIndex;
        if (pirate >= 0 && pirate < static_cast<int>(g_game.pirateGrids.size()))
            g_game.pirateGrids[static_cast<size_t>(pirate)].defeated = true;
        return true;
    });
    return result == AcquisitionResult::Acquired || result == AcquisitionResult::AlreadyClaimed;
}

bool ShipyardRefitAllowed()
{
    if (!g_game.shopOpen || g_game.activeShop != ShopKind::Shipyard ||
        !IsActiveWorldIslandTown() || ShipVelocityMagnitude() > 0.5f) return false;
    auto safety = PirateSave::CurrentSaveSafety();
    // The current delivery drag is the purchase itself, not a competing
    // transaction. Every other save/transition/threat blocker still applies.
    safety.interactionTransaction = HasActiveCabinMenuTransaction() || IsNarrativeOpen() || g_game.playerItemUseActive ||
        g_game.playerRepairing || g_game.inventoryDragging;
    if (PirateProgression::CheckSave(safety) != PirateProgression::SaveBlock::None) return false;
    const int islandIndex = g_game.activeWorldIslandIndex;
    if (islandIndex < 0 || islandIndex >= static_cast<int>(g_game.islands.size())) return false;
    const Island& island = g_game.islands[static_cast<size_t>(islandIndex)];
    return Length2D(g_game.shipPosition, island.position) <= island.radius + 80.0f;
}

bool BuyNavalShipyardOffer(const ShopOffer& offer)
{
    if (!IsNavalShipyardOffer(offer.type) || !ShipyardRefitAllowed())
    {
        LogMessage(L"Moor your ship safely near this town before refitting.");
        return false;
    }
    // Prices and quantities come from the current shop, not a stale dragged
    // offer or a caller-supplied discount.
    const auto current = BuildShopOffers(ShopKind::Shipyard);
    const auto canonical = std::find_if(current.begin(), current.end(), [&](const ShopOffer& entry)
    { return entry.type == offer.type && entry.price == offer.price && entry.amount == offer.amount; });
    if (canonical == current.end()) return false;
    NavalCannonInstallResult mountResult = NavalCannonInstallResult::Ready;
    const auto result = PirateProgression::PurchaseInstalledEquipment(g_game.ship.gold, offer.price, [&]()
    {
        if (offer.type == ShopOfferType::CannonInstall)
        {
            mountResult = TryInstallNavalCannon();
            return mountResult == NavalCannonInstallResult::Installed;
        }
        int& ammo = offer.type == ShopOfferType::RoundShot ? g_game.ship.roundShot :
            (offer.type == ShopOfferType::ChainShot ? g_game.ship.chainShot : g_game.ship.grapeShot);
        if (ammo < 0 || ammo > kShipyardAmmoLimit - offer.amount) return false;
        ammo += offer.amount;
        return true;
    });
    if (result != PirateProgression::AcquisitionResult::Acquired)
    {
        if (result == PirateProgression::AcquisitionResult::InsufficientGold) LogMessage(L"Not enough gold.");
        else if (mountResult == NavalCannonInstallResult::NoClearMount) LogMessage(L"Clear a cannon mount on deck. No gold spent.");
        else LogMessage(L"No capacity for that ship upgrade or ammunition. No gold spent.");
        return false;
    }
    LogMessage(offer.type == ShopOfferType::CannonInstall ?
        L"Cannon installed. Buy ammunition here before departure." : L"Ammunition delivered aboard.");
    PlayUiSfx(UiSfxCue::Coin);
    return true;
}

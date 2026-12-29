#pragma once
// Observation of the five real inventory Drop callers. No gameplay admission,
// GPU receipt, save field, effect replay, allocation or expired-event ledger.
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <DirectXMath.h>

namespace PirateInventoryDropTransactionOriginalCpu
{
enum class PathCpu : std::uint8_t
{ SelectionInventory,SelectionHeld,ContextInventory,ContextHeld,HeldBackpackFallback,DragInventory,DragHeld };
inline int IntentCpu(PathCpu path) noexcept
{
    switch(path) {
    case PathCpu::SelectionInventory:case PathCpu::SelectionHeld:return 0;
    case PathCpu::ContextInventory:case PathCpu::ContextHeld:case PathCpu::HeldBackpackFallback:return 1;
    case PathCpu::DragInventory:case PathCpu::DragHeld:return 2;
    }
    return -1;
}
struct RecordCpu
{
    bool bound=false,rotated=false;
    int itemIndex=-1,charges=0,gridX=0,gridY=0,container=0;
    std::uint32_t affixes=0;std::uint64_t chestId=0;
};
struct HeldCpu
{ bool bound=false;int kind=0,index=-1,charges=0;std::uint32_t affixes=0; };
template<class Game>
inline RecordCpu RecordFromLiveCpu(const Game& game,int slot) noexcept
{
    RecordCpu out;
    if(slot<0 || std::size_t(slot)>=game.inventory.size())return out;
    const auto i=std::size_t(slot);out.bound=true;out.itemIndex=game.inventory[i];
    out.charges=game.inventoryCharges[i];out.affixes=game.inventoryAffixes[i];
    out.gridX=game.inventoryGridX[i];out.gridY=game.inventoryGridY[i];
    out.rotated=game.inventoryGridRotated[i];out.container=game.inventoryContainer[i];out.chestId=game.inventoryChestId[i];
    return out;
}
template<class Game>
inline HeldCpu HeldFromLiveCpu(const Game& game,int slot) noexcept
{
    HeldCpu out;
    if(slot<0 || std::size_t(slot)>=game.heldItemSlots.size())return out;
    const auto& held=game.heldItemSlots[std::size_t(slot)];out.bound=true;
    out.kind=int(held.kind);out.index=held.index;out.charges=held.charges;out.affixes=held.affixes;return out;
}
inline bool SameRecordCpu(const RecordCpu& a,const RecordCpu& b) noexcept
{
    return a.bound==b.bound && a.rotated==b.rotated && a.itemIndex==b.itemIndex && a.charges==b.charges &&
        a.gridX==b.gridX && a.gridY==b.gridY && a.container==b.container && a.affixes==b.affixes && a.chestId==b.chestId;
}
inline void HashBytesCpu(std::uint64_t& hash,const void* bytes,std::size_t count) noexcept
{
    const auto* begin=static_cast<const unsigned char*>(bytes);
    for(std::size_t i=0;i<count;++i){hash^=begin[i];hash*=1099511628211ull;}
}
template<class Game>
inline std::uint64_t InventoryStorageSignatureCpu(const Game& game) noexcept
{
    std::uint64_t hash=14695981039346656037ull;
    const auto add=[&](const auto& v){HashBytesCpu(hash,&v,sizeof(v));};
    for(const auto& v:game.inventory)add(v);for(const auto& v:game.inventoryCharges)add(v);
    for(const auto& v:game.inventoryAffixes)add(v);for(const auto& v:game.inventoryGridX)add(v);
    for(const auto& v:game.inventoryGridY)add(v);for(const auto& v:game.inventoryGridRotated)add(v);
    for(const auto& v:game.inventoryContainer)add(v);for(const auto& v:game.inventoryChestId)add(v);
    for(const auto& h:game.heldItemSlots){add(h.kind);add(h.index);add(h.charges);add(h.affixes);}
    add(game.heldItemSlot);add(game.playerEquipment.melee);add(game.playerEquipment.ranged);
    add(game.playerEquipment.meleeAffixes);add(game.playerEquipment.rangedAffixes);
    return hash?hash:1; // All original storage/quick-slot fields, not a capacity decision.
}
struct SourceCpu
{
    bool captured=false,selectedSourceMatches=false,firstPerson=false;
    PathCpu path=PathCpu::SelectionInventory;
    int inventorySlot=-1,heldSlot=-1,resolvedInventorySlot=-1,itemIndex=-1,rawCharges=0;
    std::uint32_t affixes=0,worldSeed=0,islandSeed=0;
    std::uint64_t characterSceneEpoch=0,interactionSourceEpoch=0,inventoryStorageSignature=0;
    int scene=-1,mode=-1,islandIndex=-1;
    float simulationTimeSeconds=0,gameClockSeconds=0,cameraYaw=0;
    DirectX::XMFLOAT3 captainPosition{};
    std::size_t pickupCountBefore=0,effectCountBefore=0;
    RecordCpu recordBefore;HeldCpu heldBefore;
};
inline std::uint64_t SourceSignatureCpu(const SourceCpu& source,bool exactCaller=true) noexcept
{
    if(!source.captured || !source.selectedSourceMatches || !source.inventoryStorageSignature ||
        (source.inventorySlot<0)==(source.heldSlot<0) || source.itemIndex<0 || IntentCpu(source.path)<0 ||
        !std::isfinite(source.simulationTimeSeconds) || !std::isfinite(source.gameClockSeconds) ||
        !std::isfinite(source.cameraYaw) || !std::isfinite(source.captainPosition.x) ||
        !std::isfinite(source.captainPosition.y) || !std::isfinite(source.captainPosition.z))return 0;
    std::uint64_t hash=14695981039346656037ull;
    const auto add=[&](const auto& v){HashBytesCpu(hash,&v,sizeof(v));};
    if(exactCaller)add(source.path);else {const int intent=IntentCpu(source.path);add(intent);}
    add(source.inventorySlot);add(source.heldSlot);add(source.resolvedInventorySlot);
    add(source.itemIndex);add(source.rawCharges);add(source.affixes);
    add(source.worldSeed);add(source.islandSeed);add(source.characterSceneEpoch);add(source.interactionSourceEpoch);
    add(source.inventoryStorageSignature);add(source.scene);add(source.mode);add(source.islandIndex);add(source.firstPerson);
    add(source.simulationTimeSeconds);add(source.gameClockSeconds);add(source.cameraYaw);
    add(source.captainPosition.x);add(source.captainPosition.y);add(source.captainPosition.z);
    add(source.pickupCountBefore);add(source.effectCountBefore);
    const auto& r=source.recordBefore;add(r.bound);add(r.rotated);add(r.itemIndex);add(r.charges);
    add(r.gridX);add(r.gridY);add(r.container);add(r.affixes);add(r.chestId);
    const auto& h=source.heldBefore;add(h.bound);add(h.kind);add(h.index);add(h.charges);add(h.affixes);
    return hash?hash:1;
}
struct OccurrenceCpu
{
    SourceCpu source;
    std::uint64_t attemptId=0,successfulDropSerial=0,inventoryStorageAfterRemoval=0;
    bool callerRemovalObserved=false;
    RecordCpu recordAfter;HeldCpu heldAfter;
};
inline std::uint64_t OccurrenceSignatureCpu(const OccurrenceCpu& occurrence) noexcept
{
    const auto sourceSignature=SourceSignatureCpu(occurrence.source);
    if(!sourceSignature || !occurrence.attemptId || !occurrence.successfulDropSerial ||
        !occurrence.callerRemovalObserved || !occurrence.inventoryStorageAfterRemoval)return 0;
    std::uint64_t hash=sourceSignature;
    const auto add=[&](const auto& v){HashBytesCpu(hash,&v,sizeof(v));};
    add(occurrence.attemptId);add(occurrence.successfulDropSerial);add(occurrence.callerRemovalObserved);
    add(occurrence.inventoryStorageAfterRemoval);
    const auto& r=occurrence.recordAfter;add(r.bound);add(r.rotated);add(r.itemIndex);add(r.charges);
    add(r.gridX);add(r.gridY);add(r.container);add(r.affixes);add(r.chestId);
    const auto& h=occurrence.heldAfter;add(h.bound);add(h.kind);add(h.index);add(h.charges);add(h.affixes);
    return hash?hash:1;
}
struct AttemptCpu
{
    SourceCpu source;
    std::uint64_t attemptId=0,successfulDropSerial=0;
    bool invoked=false,originalSucceeded=false,removalObserved=false;
};
struct CollectionCpu
{
    bool succeeded=false;
    std::uint64_t successfulDropSerial=0,inventoryBefore=0,inventoryAfter=0;
    std::size_t pickupOrdinalAtCollection=0;
    float simulationTimeSeconds=0,gameClockSeconds=0,pickupLockTimer=0;
    DirectX::XMFLOAT3 captainPosition{};
};
inline std::uint64_t CollectionSignatureCpu(const CollectionCpu& collection) noexcept
{
    if(!collection.succeeded)return 0;
    std::uint64_t hash=14695981039346656037ull;
    const auto add=[&](const auto& v){HashBytesCpu(hash,&v,sizeof(v));};
    add(collection.succeeded);add(collection.successfulDropSerial);add(collection.inventoryBefore);add(collection.inventoryAfter);
    add(collection.pickupOrdinalAtCollection);add(collection.simulationTimeSeconds);add(collection.gameClockSeconds);
    add(collection.pickupLockTimer);add(collection.captainPosition.x);add(collection.captainPosition.y);add(collection.captainPosition.z);
    return hash?hash:1;
}
} // namespace PirateInventoryDropTransactionOriginalCpu

#pragma once
#include "pirate_leviathan_contact.h"

// Transient ownership only. The captain remains in the ordinary DeckWalk
// state; neither the ship-local coordinate nor an enemy-ship slot owns a rider.
namespace PirateLeviathanRider
{
using Contact=PirateLeviathanContact::Contact;
struct Attachment
{
    bool valid=false;
    int part=-1;
    std::uint64_t generation=0;
    XMFLOAT3 local{},before{},velocity{};
};
inline Attachment rider{},hook{};
struct RelativeSweep
{
    bool valid=false;
    std::uint64_t generation=0;
    XMFLOAT3 feet{};
    std::array<XMFLOAT3,PirateLeviathanContact::PartCount> local{};
    std::array<bool,PirateLeviathanContact::PartCount> mapped{};
};
inline RelativeSweep relativeSweep{};
void Reset();
inline void ClearHook(){hook={};}
bool Ground(const XMFLOAT3& feet,float maxY,Contact& result);
bool Supported(float tolerance=.14f);
bool OwnsVisual();
void Detach(bool inheritVelocity=false);
void Validate();
bool SyncSupport();
void MoveHorizontal(const XMFLOAT3& delta);
void ResolveMotion(const XMFLOAT3& previous,XMFLOAT3& desired);
bool TryLand(const XMFLOAT3& previous,const XMFLOAT3& desired,bool fromMovingSupport=false);
void CaptureBeforePose();
void CarryAfterPose(float dt);
void SetHook(const Contact& hit);
bool RefreshHook(XMFLOAT3& anchor);
}

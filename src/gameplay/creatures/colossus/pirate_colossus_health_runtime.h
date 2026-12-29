#pragma once

// Damage commits cannot replace a scene or invalidate the projectile vector.
// The next accepted simulation dispatch handles the reversible form release.
namespace PirateColossusHealth
{
inline bool ApplyCannonHit(const PiratePlayerColossusContact::Contact& contact,int rawDamage,CannonAmmoKind)
{
    using ContactForm=PiratePlayerColossusContact::Form;
    if(!sessionReady || g_game.flow!=GameFlow::Playing || g_game.scene!=SceneKind::WorldMap ||
        !PiratePlayerColossusContact::Active() || !contact.valid || rawDamage<=0 ||
        contact.form!=PiratePlayerColossusContact::CurrentForm() ||
        contact.generation!=PiratePlayerColossusContact::Generation())return false;
    const auto kind=contact.form==ContactForm::Leviathan?Kind::Leviathan:
        contact.form==ContactForm::SkyRavager?Kind::SkyRavager:Kind::None;
    if(kind==Kind::None || kind!=CurrentKind())return false;
    auto& body=For(kind);
    if(g_navalTestActive && g_navalTestRunConfig.invulnerable) {
        body.lastDamage=0;return true;
    }
    body.lastDamage=std::min(std::max(0,body.health),rawDamage);
    body.health-=body.lastDamage;
    if(body.lastDamage>0 && contact.part>=0){
        const bool sky=kind==Kind::SkyRavager;
        const auto slot=static_cast<size_t>(contact.part);
        namespace Air=PirateSkyRavager::Model;
        namespace SeaModel=PirateColossusTest::Model;
        if(sky && slot<=Air::PartCount){
            const bool jaw=slot==Air::PartCount;
            Nightwatch::Reaction::Touch(true,contact,PirateSkyRavagerBaseModel::kPartBindOrigins[jaw?1:slot],
                jaw?Air::jawWorld:Air::world[slot],float(body.lastDamage));
        }else if(!sky && slot<SeaModel::PartCount)
            Nightwatch::Reaction::Touch(false,contact,PirateLeviathanBaseModel::kPartBindOrigins[slot],
                SeaModel::world[slot],float(body.lastDamage));
    }
    if(body.hits<(std::numeric_limits<std::uint64_t>::max)())++body.hits;
    if(body.health<=0)pendingDefeat=kind;
    return true;
}
}

bool FindColossusCannonLandContact(const XMFLOAT3& from,const XMFLOAT3& to,
    float& fraction,XMFLOAT3& point,XMFLOAT3& normal)
{
    namespace Sea=PirateColossusTest;
    if(!Sea::RuntimeEnabled() || !Sea::BeamCollision::Detail::ready ||
        !Sea::Model::Finite(from) || !Sea::Model::Finite(to))return false;
    const auto delta=Sea::Model::Sub(to,from);
    const float span=std::sqrt(Sea::Model::Dot(delta,delta));
    if(!std::isfinite(span) || span<=.0001f)return false;
    const auto direction=Sea::Model::Mul(delta,1/span);
    float distance=span;
    if(!Sea::BeamCollision::LandHit(from,direction,distance,normal))return false;
    fraction=std::clamp(distance/span,0.0f,1.0f);
    point=Sea::Model::Add(from,Sea::Model::Mul(delta,fraction));
    return Sea::Model::Finite(point) && Sea::Model::Finite(normal);
}

void BeginPlayerColossusContactFrame(float dt)
{
    // Accepted captain steps clear inactive form history before a queued F1
    // request can re-enter a creature later in this same simulation dispatch.
    if(!std::isfinite(dt) || dt<=0 || !PirateColossusTest::RuntimeEnabled() ||
        PirateColossusTest::Control::UiModal() || PirateSkyRavager::Control::UiModal())return;
    PiratePlayerColossusContact::BeginFrame();
}

void ResolvePlayerColossusDefeat()
{
    using namespace PirateColossusHealth;
    if(!DefeatPending() || g_game.flow!=GameFlow::Playing ||
        PirateColossusTest::Control::UiModal() || PirateSkyRavager::Control::UiModal())return;
    const auto defeated=pendingDefeat;pendingDefeat=Kind::None;
    if(defeated!=CurrentKind())return;
    CloseColossusFormWheel(false);
    if(PirateSkyRavager::OwnsPlayer())LeaveSkyRavagerForm();
    else if(PirateColossusTest::OwnsPlayer())PirateColossusTest::Control::ReturnToShip();
    PirateColossusTest::BeamCollision::ClearTargets();
    ResetGameKeys();SetWindowTitle();
    LogMessage(PirateColossusFormWheel::Text(
        L"Colossus defeated. Returned to captain. Restart the test to restore this form.",
        L"巨像血量耗尽，已解除变身。重新开始测试后，该形态的血量恢复。",
        L"巨像の体力が尽き、船長に戻りました。テストの再開で体力が回復します。"));
}

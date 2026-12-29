#pragma once

// Sea/sky player forms borrow the naval world's accepted step. They must never
// stop the real ship, advance wave history, AI, or projectiles a second time.
// Include after both player-form implementations.
void UpdateNavalColossusPlayer(float dt)
{
    // In the prologue, flight continues after the battle has been settled.
    const bool awakening=PiratePrologue::Active() && PiratePrologue::Stage()>=7;
    if(!PirateColossusTest::navalForms || (!awakening && (!g_navalTestActive || g_navalTestFinished)) ||
        g_game.flow!=GameFlow::Playing || g_game.scene!=SceneKind::WorldMap ||
        !std::isfinite(dt) || dt<=0)return;
    if(PirateSkyRavager::OwnsPlayer()) {
        // Deliver the director's input in the flight tick that consumes it.
        // Background presentation can suspend held keys between frames.
        if(awakening && PiratePrologue::Stage()==8 && (PiratePrologue::Auto() || PiratePrologue::story.sunAt>=0))
            PiratePrologue::Blockade::Rise(dt);
        PirateSkyRavager::Control::Advance(dt);
    } else if(PirateColossusTest::OwnsPlayer()) {
        PirateColossusTest::Control::Advance(dt);
        UpdateColossusPlayerAudio(dt);
    }
}

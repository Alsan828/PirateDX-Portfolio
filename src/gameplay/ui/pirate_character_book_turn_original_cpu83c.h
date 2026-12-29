#pragma once
#include <stdexcept>

namespace PirateRender
{
// Mechanical extraction of the complete original timer/reset/callback body.
// Host only supplies the actual backend's callback and original state refs.
template<class Host>
inline void UpdateOriginalCharacterBookTurn83c(Host& game)
{
    if (game.Stage() == Host::StageKind::CaptureOld ||
        game.Stage() == Host::StageKind::CaptureTarget)
    {
        return;
    }
    if (game.Stage() == Host::StageKind::Animate)
    {
        const float elapsed = static_cast<float>(game.TickCount() - game.StartTick()) * 0.001f;
        if (elapsed >= Host::kDurationSeconds)
        {
            const typename Host::FlowKind completedFlow = game.PendingFlow();
            void (*completion)() = game.Completion();
            game.Stage() = Host::StageKind::None;
            game.StartTick() = 0;
            game.PendingFlow() = Host::FlowKind::MainMenu;
            game.Completion() = nullptr;
            game.Flow() = completedFlow;
            game.LastPage() = game.PageIndex(completedFlow);
            if (completion) game.Complete(completion);
        }
        return;
    }
    const int page = game.PageIndex(game.Flow());
    if (page < 0)
    {
        game.LastPage() = -1;
        game.Stage() = Host::StageKind::None;
        game.StartTick() = 0;
        return;
    }
    if (game.LastPage() < 0)
    {
        game.LastPage() = page;
        return;
    }
    // Direct entries establish a page without fabricating a turn. Normal
    // navigation is requested explicitly so the old content remains visible
    // during the chapter dissolve.
    game.LastPage() = page;
}

template<class Host>
inline void AdvanceOriginalCharacterBookCapture83c(Host& game)
{
    if(game.Stage()==Host::StageKind::CaptureOld) {
        game.Flow()=game.PendingFlow();
        game.Stage()=Host::StageKind::CaptureTarget;return;
    }
    if(game.Stage()==Host::StageKind::CaptureTarget) {
        game.Stage()=Host::StageKind::Animate;game.StartTick()=game.TickCount();return;
    }
    throw std::runtime_error("Original book capture advancement has no actual captured phase.");
}
}

#pragma once

inline void UpdateShipSoftLadders();
namespace TownLadderDeferredUpdate
{
inline const bool requested = TownEnvironmentFlag(L"PIRATEDX_TOWN_LADDER_DEFER_UPDATE", false);
inline bool Scope();
inline bool pending = false;
inline uint64_t scheduled = 0, drawUpdates = 0, updateQueries = 0, matchedDraws = 0;

// Defer only visual VB/basis uploads. Wetness history, ladder pose queries,
// gameplay collision, and the existing conservative bounds stay live.
inline void Schedule()
{
    if (requested && Scope() && !g_shipAsset.ladders.empty())
    {
        pending = g_shipAsset.ladderPoseTime != g_game.timeSeconds;
        if (pending) ++scheduled;
        return;
    }
    pending = false;
    UpdateShipSoftLadders();
}
inline void BeforeDraw(const RenderMesh& mesh)
{
    if (!requested || (!pending && g_shipAsset.ladderPoseTime == g_game.timeSeconds)) return;
    if (!pending && !Scope()) return;
    const auto* source = mesh.authoredSurface.get();
    if (!source || source->sourceName.rfind("ladder_", 0) != 0) return;
    ++updateQueries;
    // Names only narrow the lookup; the actual owned dynamic VB is decisive.
    for (const auto& ladder : g_shipAsset.ladders)
    {
        if (mesh.vertexBuffer.Get() != ladder.mesh.vertexBuffer.Get()) continue;
        ++matchedDraws;
        const bool changes = g_shipAsset.ladderPoseTime != g_game.timeSeconds;
        UpdateShipSoftLadders();
        pending = false;
        if (changes) ++drawUpdates;
        return;
    }
}
inline void WriteCsvHeader(std::ostream& out)
{
    out << ",town_ladder_defer_requested,town_ladder_defer_scope,town_ladder_defer_pending"
        ",town_ladder_defer_scheduled_total,town_ladder_defer_draw_updates_total"
        ",town_ladder_defer_lookup_queries_total,town_ladder_defer_matched_draws_total";
}
inline void WriteCsv(std::ostream& out)
{
    out << ',' << requested << ',' << (requested && Scope()) << ',' << pending
        << ',' << scheduled << ',' << drawUpdates << ',' << updateQueries << ',' << matchedDraws;
}
}

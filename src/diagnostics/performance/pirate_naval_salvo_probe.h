#pragma once

#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <locale>
#include <stdexcept>
#include <vector>

namespace NavalSalvoProbe
{
enum class Stage { Sweep, Impact, Audio, Update, Air, Bubble, FanCache, Count };
using Clock = std::chrono::steady_clock;
struct Step
{
    std::uint64_t source = 0, scanned = 0, cacheHits = 0, cacheMisses = 0;
    unsigned launched = 0, waterHits = 0, shipHits = 0, air = 0, bubbles = 0, heights = 0;
    unsigned audioCalls = 0, merged = 0, skipped = 0, pending = 0, liveGroups = 0;
    std::size_t particles = 0, history = 0;
    std::array<double, static_cast<std::size_t>(Stage::Count)> ms{};
};
inline bool enabled = false;
inline Step current{};
inline std::vector<Step> steps;
inline std::size_t dropped = 0;
inline unsigned launches = 0, waterHits = 0, shipHits = 0;
inline void Start()
{
    steps.reserve(8000);
    enabled = true;
}
struct Scope
{
    Stage stage;
    bool active;
    Clock::time_point start;
    explicit Scope(Stage value, bool condition = true)
        : stage(value), active(enabled && condition), start(active ? Clock::now() : Clock::time_point{}) {}
    ~Scope()
    {
        if (active) current.ms[static_cast<std::size_t>(stage)] +=
            std::chrono::duration<double,std::milli>(Clock::now()-start).count();
    }
};
inline void Publish(std::uint64_t source, std::size_t particles, std::size_t history,
    unsigned pending, unsigned liveGroups, unsigned merged, unsigned skipped)
{
    if (!enabled) return;
    if (steps.size() == 8000) { ++dropped; return; }
    current.source=source;current.particles=particles;current.history=history;
    current.pending=pending;current.liveGroups=liveGroups;current.merged=merged;current.skipped=skipped;
    steps.push_back(current);
}
template<class Hash> void Write(std::ostream& out, const std::filesystem::path& output, Hash hash)
{
    const auto directory=output/"salvo36";
    if (!std::filesystem::create_directory(directory)) throw std::runtime_error("Salvo output already exists");
    const auto path=directory/"steps.csv";
    std::ofstream file(path,std::ios::binary);
    file.exceptions(std::ios::badbit|std::ios::failbit);
    file.imbue(std::locale::classic());
    file<<std::setprecision(12)
        <<"source_frame,launched,water_hits,ship_hits,air_updates,bubble_updates,height_queries,cache_hits,cache_misses,history_visits,audio_calls,live_particles,history_particles,ripple_pending,ripple_live,ripple_merged,ripple_skipped,sweep_ms,impact_ms,impact_audio_ms,update_ms,air_ms,bubble_ms,fan_cache_ms\n";
    for (const auto& r:steps)
    {
        file<<r.source<<','<<r.launched<<','<<r.waterHits<<','<<r.shipHits<<','<<r.air<<','<<r.bubbles<<','<<r.heights
            <<','<<r.cacheHits<<','<<r.cacheMisses<<','<<r.scanned<<','<<r.audioCalls<<','<<r.particles<<','<<r.history
            <<','<<r.pending<<','<<r.liveGroups<<','<<r.merged<<','<<r.skipped;
        for (double ms:r.ms) file<<','<<ms;
        file<<'\n';
    }
    file.close();
    out<<"{\"scope\":\"36_mounts_scripted_open_water_aim_original_flight_and_contact\",\"launches\":"<<launches
       <<",\"water_hits\":"<<waterHits<<",\"ship_hits\":"<<shipHits<<",\"rows\":"<<steps.size()
       <<",\"dropped\":"<<dropped<<",\"file\":\"salvo36/steps.csv\",\"sha256\":"<<std::quoted(hash(path))<<'}';
}
}

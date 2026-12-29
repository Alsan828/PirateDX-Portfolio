#pragma once

namespace ShipDeckWater
{
constexpr int kColumns = 9, kRows = 17, kCells = kColumns * kRows;
struct Flight
{
    XMFLOAT3 start{}, end{}; // world-space launch and ballistic landing points
    XMFLOAT4X4 birthOrientation{};
    float age = 0, duration = 0.6f, energy = 0, side = 1;
};
struct Film
{
    XMFLOAT3 position{};
    XMFLOAT2 velocity{};
    float age = 0, energy = 0;
};
struct Probe { float depth = 0, cooldown = 0; bool armed = false; };
struct Runoff
{
    XMFLOAT3 local{}, previousWorld{};
    float amount = 0, cooldown = 0;
    unsigned sequence = 0;
    bool initialized = false, exposed = false;
};
struct Drip
{
    XMFLOAT3 position{}, velocity{};
    float age = 0, width = 0.018f, side = 1;
    bool secondary = false;
};
struct ReturnRipple
{
    XMFLOAT3 position{};
    float age = 0, strength = 0, phase = 0;
};
struct State
{
    // Source units: grid(minX,minZ,stepX,stepZ), cells(film,wet,height,valid).
    XMFLOAT4 grid{};
    std::array<XMFLOAT4, kCells> cells{};
    std::array<Probe, 14> probes{};
    std::vector<Flight> flights;
    std::vector<Film> films;
    std::array<Runoff, 14> runoff{};
    std::vector<Drip> drips;
    std::vector<ReturnRipple> returnRipples;
    std::vector<RenderMesh> returnRippleMeshes; // reusable buffers, released by Reset
    XMFLOAT3 previousPosition{};
    XMFLOAT4X4 previousWorld{};
    float previousTime = 0;
    bool initialized = false;
};
inline State state;
inline void Reset() { state = {}; }
}

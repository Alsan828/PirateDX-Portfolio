#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include "rendering/atmosphere/pirate_cloud_altitude.h"
#include "rendering/water/pirate_ocean_interaction_v2_shader.h"

namespace OceanInteractionV2
{
inline constexpr UINT Resolution = 256;
inline constexpr float WidthMetres = 64.0f;
inline constexpr float Metre = PirateCloudAltitude::WorldUnitsPerMetre;
inline constexpr float Width = WidthMetres * Metre;
inline constexpr float Cell = Width / Resolution;
inline constexpr float MaxCourant = 0.65f; // five-point 2-D stencil requires <= 1/sqrt(2)
inline constexpr float SpeedMetresPerSecond = 6.0f;
inline constexpr int MaxImpulseCount = 8;
// At the slowest supported rate the wave travels more than four full domain
// widths in this interval. Last two seconds taper any long residual smoothly.
inline constexpr double QuietLifetime = 60.0;

struct StepConstants
{
    int offsetX = 0, offsetZ = 0, integrate = 0, impulseCount = 0;
    float cornerX = 0, cornerZ = 0, cellWidth = Cell, dt = 0;
    float accelerationDt = 0, velocityDecay = 0, padding[2]{};
    std::array<XMFLOAT4,MaxImpulseCount> impulses{}, sweeps{};
};
static_assert(sizeof(StepConstants) == 48 + 32 * MaxImpulseCount);

struct Surface
{
    ComPtr<ID3D11ShaderResourceView> input;
    ComPtr<ID3D11UnorderedAccessView> output;
};
struct Resources
{
    std::array<Surface,2> fields;
    Surface display;
    ComPtr<ID3D11ComputeShader> step;
    ComPtr<ID3D11ComputeShader> prepare;
    ComPtr<ID3D11Buffer> constants;
    ID3D11Device* owner = nullptr; // held by child resources
};
inline Resources gpu;
inline std::array<XMFLOAT4,MaxImpulseCount> queued{};
inline std::array<XMFLOAT4,MaxImpulseCount> queuedSweeps{};
struct WetAnchor { XMFLOAT2 position{}; double time = -1; };
inline std::array<WetAnchor,2> wetAnchors{};
inline bool trackingWake = false;
inline XMFLOAT2 wakeCentre{}, previousShip{};
inline int queuedCount = 0;
inline XMFLOAT4 domain{};
inline double cornerCellX = 0, cornerCellZ = 0, remainder = 0;
inline double quietTime = 0;
inline float lastTime = 0;
inline bool clockValid = false, hasWave = false;
inline unsigned current = 0;

inline ID3D11ShaderResourceView* View()
{
    return hasWave && domain.w > 0 ? gpu.fields[current].input.Get() : nullptr;
}
inline XMFLOAT4 Domain() { return domain; }
// Simulation runs before drawing. Use the latest known camera eligibility
// even if the visible domain is at rest and has never allocated textures.
inline bool AcceptsShipInput() { return domain.z > 0; }

inline void Reset()
{
    trackingWake = false;
    wetAnchors = {};
    hasWave = clockValid = false;
    domain = {};
    remainder = 0;
    quietTime = 0;
    queuedCount = 0;
}

// The near-water draw scope owns its graphics-stage SRV bindings. Call
// Update/Release outside that scope, once per world frame on the render thread.
inline void Release()
{
    Reset();
    gpu = {};
    current = 0;
}

inline bool AddImpulse(XMFLOAT2 worldXZ, float radiusMetres, float heightMetres)
{
    if (!std::isfinite(worldXZ.x) || !std::isfinite(worldXZ.y) ||
        !std::isfinite(radiusMetres) || !std::isfinite(heightMetres) ||
        radiusMetres <= 0 || heightMetres == 0 || queuedCount == MaxImpulseCount)
        return false;
    const float radiusWorld = std::clamp(radiusMetres * Metre, Cell, Width / 2);
    const float heightWorld = std::clamp(heightMetres, -2.0f, 2.0f) * Metre;
    queuedSweeps[queuedCount] = {};
    queued[queuedCount++] = {worldXZ.x, worldXZ.y, 1.0f / radiusWorld, heightWorld};
    return true;
}

// Sweep consecutive wet samples with one source slot per end of the hull.
inline bool AddSweptShipImpulse(XMFLOAT2 point,float radius,float height,int end,double time)
{
    if (!AddImpulse(point,radius,height)) return false;
    auto& anchor = wetAnchors[end];
    auto& pulse = queued[queuedCount-1];
    const float dx=(anchor.position.x-point.x)*pulse.z, dz=(anchor.position.y-point.y)*pulse.z;
    const float length2=dx*dx+dz*dz;
    const double gap=time-anchor.time;
    if (trackingWake && anchor.time>=0 && gap>0 && gap<0.30 && length2>.0001f && length2<=36.f) {
        queuedSweeps[queuedCount-1]={dx,dz,1.f/length2,0};
        // The disk integral of (1-r^2)^3 is pi/4. Its line integral is 32/35.
        pulse.w /= 1.f + (128.f/(35.f*3.14159265f))*std::sqrt(length2);
    }
    anchor={point,time};
    return true;
}

// Follow the measured path. Exact exponential response to a linearly moving
// input keeps the lag independent of render cadence during steady motion.
inline XMFLOAT2 FollowWake(XMFLOAT2 ship,double elapsed,bool follow)
{
    if (!follow) {
        if (trackingWake) wetAnchors={};
        trackingWake=false;
        return ship;
    }
    const float dx=ship.x-previousShip.x, dz=ship.y-previousShip.y;
    const bool movedWhilePaused=elapsed==0 && (dx!=0 || dz!=0);
    if (!trackingWake || movedWhilePaused || dx*dx+dz*dz>Width*Width*.25f) {
        wetAnchors={};
        wakeCentre=ship;
    } else if (elapsed>0) {
        constexpr double lagSeconds=1.6;
        const double u=elapsed/lagSeconds, response=-std::expm1(-u);
        const float memory=static_cast<float>(1-response), travel=static_cast<float>(response/u);
        float lagX=(previousShip.x-wakeCentre.x)*memory+dx*travel;
        float lagZ=(previousShip.y-wakeCentre.y)*memory+dz*travel;
        const float length=std::hypot(lagX,lagZ);
        const float scale=length>12*Metre ? 12*Metre/length : 1.f;
        wakeCentre={ship.x-lagX*scale,ship.y-lagZ*scale};
    }
    previousShip=ship;
    trackingWake=follow;
    return wakeCentre;
}

// Reject remote contacts before they can occupy a source slot or wake the GPU.
// The previous draw publishes the visible domain for the next simulation tick.
inline bool AddVisibleContact(XMFLOAT2 position, float radiusMetres, float heightMetres)
{
    if (domain.z <= 0) return false;
    const float dx = position.x - std::clamp(position.x,domain.x,domain.x+Width);
    const float dz = position.y - std::clamp(position.y,domain.y,domain.y+Width);
    const float radius = radiusMetres*Metre;
    if (dx*dx + dz*dz >= radius*radius) return false;
    return AddImpulse(position,radiusMetres,heightMetres);
}

inline bool AddImpactContact(XMFLOAT2 position, float radiusMetres, float heightMetres)
{
    if (!AddVisibleContact(position,radiusMetres,heightMetres)) return false;
    // A negative reciprocal radius selects a volume-balanced primary impact.
    queued[queuedCount-1].z *= -1.f;
    return true;
}

inline bool AddDropletReturn(XMFLOAT2 position,float width,float intensity)
{
    // Secondary droplets must leave space for hull and primary contacts.
    if (!std::isfinite(width) || width<=0 || !std::isfinite(intensity) || intensity<=0 ||
        queuedCount>=MaxImpulseCount-3) return false;
    return AddVisibleContact(position,std::clamp(width/Metre*.45f,.4f,2.2f),-.045f*std::min(1.f,intensity));
}

inline void EnsureResources()
{
    auto* device = g_renderer.device.Get();
    if (gpu.owner == device && gpu.step) return;
    Resources fresh{};
    D3D11_TEXTURE2D_DESC td{};
    td.Width = td.Height = Resolution;
    td.ArraySize = td.MipLevels = td.SampleDesc.Count = 1;
    td.Format = DXGI_FORMAT_R32G32_FLOAT;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS;
    const auto createSurface=[&](Surface& field) {
        ComPtr<ID3D11Texture2D> texture;
        ThrowIfFailed(device->CreateTexture2D(&td,nullptr,&texture), "Ocean interaction state texture");
        ThrowIfFailed(device->CreateShaderResourceView(texture.Get(),nullptr,&field.input), "Ocean interaction SRV");
        ThrowIfFailed(device->CreateUnorderedAccessView(texture.Get(),nullptr,&field.output), "Ocean interaction UAV");
    };
    for (auto& field : fresh.fields) createSurface(field);
    UINT support=0;
    constexpr UINT required=D3D11_FORMAT_SUPPORT_TEXTURE2D | D3D11_FORMAT_SUPPORT_SHADER_SAMPLE |
                            D3D11_FORMAT_SUPPORT_TYPED_UNORDERED_ACCESS_VIEW;
    td.Format=SUCCEEDED(device->CheckFormatSupport(DXGI_FORMAT_R16G16B16A16_FLOAT,&support)) &&
              (support&required)==required ? DXGI_FORMAT_R16G16B16A16_FLOAT : DXGI_FORMAT_R32G32B32A32_FLOAT;
    createSurface(fresh.display);
    const auto code = CompileShader(kOceanInteractionStepShader, "CSOceanInteractionStep", "cs_5_0");
    ThrowIfFailed(device->CreateComputeShader(code->GetBufferPointer(),code->GetBufferSize(),nullptr,&fresh.step),
        "Ocean interaction CS");
    const auto pack=CompileShader(kOceanInteractionSurfaceShader,"CSOceanInteractionSurface","cs_5_0");
    ThrowIfFailed(device->CreateComputeShader(pack->GetBufferPointer(),pack->GetBufferSize(),nullptr,&fresh.prepare),
        "Ocean interaction display CS");
    D3D11_BUFFER_DESC bd{};
    bd.ByteWidth = sizeof(StepConstants);
    bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    ThrowIfFailed(device->CreateBuffer(&bd,nullptr,&fresh.constants), "Ocean interaction constants");
    fresh.owner = device;
    gpu = std::move(fresh);
}

// Only touch the four CS bindings used by the solver. Release our views on
// every dispatch before reversing the ping-pong direction. No Map/GetData.
struct ComputeScope
{
    ID3D11DeviceContext* c;
    ComPtr<ID3D11ComputeShader> shader;
    ComPtr<ID3D11Buffer> cb;
    ComPtr<ID3D11ShaderResourceView> srv;
    ComPtr<ID3D11UnorderedAccessView> uav;
    explicit ComputeScope(ID3D11DeviceContext* context) : c(context)
    {
        c->CSGetShader(&shader,nullptr,nullptr);
        c->CSGetConstantBuffers(0,1,&cb);
        c->CSGetShaderResources(0,1,&srv);
        c->CSGetUnorderedAccessViews(0,1,&uav);
        c->CSSetShader(gpu.step.Get(),nullptr,0);
        c->CSSetConstantBuffers(0,1,gpu.constants.GetAddressOf());
    }
    ~ComputeScope()
    {
        c->CSSetShader(shader.Get(),nullptr,0);
        c->CSSetConstantBuffers(0,1,cb.GetAddressOf());
        c->CSSetShaderResources(0,1,srv.GetAddressOf());
        c->CSSetUnorderedAccessViews(0,1,uav.GetAddressOf(),nullptr);
    }
    void Write(Surface& destination)
    {
        c->CSSetShaderResources(0,1,gpu.fields[current].input.GetAddressOf());
        c->CSSetUnorderedAccessViews(0,1,destination.output.GetAddressOf(),nullptr);
        c->Dispatch((Resolution + 7)/8,(Resolution + 7)/8,1);
        ID3D11ShaderResourceView* noInput = nullptr;
        ID3D11UnorderedAccessView* noOutput = nullptr;
        c->CSSetUnorderedAccessViews(0,1,&noOutput,nullptr);
        c->CSSetShaderResources(0,1,&noInput);
    }
    void SetStep(const StepConstants& step)
    {
        c->UpdateSubresource(gpu.constants.Get(),0,nullptr,&step,0,0);
    }
    void Dispatch()
    {
        Write(gpu.fields[1-current]);
        current = 1-current;
    }
    void PrepareSurface() {
        c->CSSetShader(gpu.prepare.Get(),nullptr,0);
        Write(gpu.display);
    }
};

inline bool Update(bool enabled, float simulationTime, XMFLOAT2 shipXZ, float viewWeight, int hz, bool followWake = false)
{
    if (!enabled || !g_renderer.device || !g_renderer.context ||
        !std::isfinite(simulationTime) || !std::isfinite(shipXZ.x) ||
        !std::isfinite(shipXZ.y) || !std::isfinite(viewWeight)) {
        Reset();
        return false;
    }
    if (gpu.owner && gpu.owner != g_renderer.device.Get()) Release();
    double elapsed = clockValid ? static_cast<double>(simulationTime) - lastTime : 0.0;
    constexpr double MaxCatchupSeconds = 0.5;
    if (clockValid && (elapsed < 0 || elapsed + remainder > MaxCatchupSeconds)) {
        Reset();
        elapsed = 0;
    }
    if (viewWeight <= 0) {
        // Keep the last visible clock for short occlusions. A long absence
        // expires all history; returning never revives a frozen wave packet.
        domain = {};
        trackingWake = false;
        wetAnchors = {};
        queuedCount = 0;
        return false;
    }
    clockValid = true;
    lastTime = simulationTime;
    const int tickRate = std::clamp(hz, 30, 120);
    const double fixedStep = 1.0 / tickRate;
    remainder += elapsed;
    constexpr double TimeTolerance = 1e-7;
    int ticks = static_cast<int>(std::floor((remainder + TimeTolerance) / fixedStep));
    if (hasWave || queuedCount) ticks = std::min(ticks,8);
    remainder = std::max(0.0,remainder - ticks * fixedStep);

    // Integer coordinates in a common, world-anchored lattice. Fractional
    // movement never resamples history. Offset has the sign dst -> old source.
    const XMFLOAT2 centre=FollowWake(shipXZ,elapsed,followWake);
    const double nextX = std::floor(static_cast<double>(centre.x) / Cell) - Resolution / 2;
    const double nextZ = std::floor(static_cast<double>(centre.y) / Cell) - Resolution / 2;
    const auto scroll = [](double cells) {
        return static_cast<int>(std::clamp(cells,-double(Resolution),double(Resolution)));
    };
    StepConstants step{};
    step.offsetX = hasWave ? scroll(nextX - cornerCellX) : 0;
    step.offsetZ = hasWave ? scroll(nextZ - cornerCellZ) : 0;
    cornerCellX = nextX;
    cornerCellZ = nextZ;
    step.cornerX = static_cast<float>(cornerCellX * Cell);
    step.cornerZ = static_cast<float>(cornerCellZ * Cell);
    domain = {step.cornerX,step.cornerZ,1.0f/Width,0.0f};
    if (!hasWave && (!queuedCount || !ticks)) return false;
    if (ticks) quietTime = queuedCount ? (ticks-1)*fixedStep : quietTime + ticks*fixedStep;
    if (quietTime >= QuietLifetime) {
        hasWave = false;
        return false;
    }

    EnsureResources();
    auto* c = g_renderer.context.Get();
    if (!hasWave) {
        const float zero[4]{};
        c->ClearUnorderedAccessViewFloat(gpu.fields[current].output.Get(),zero);
    }
    hasWave = true;
    const float residualFade = static_cast<float>(std::clamp((QuietLifetime-quietTime)/2.0,0.0,1.0));
    domain.w = std::min(1.0f,viewWeight) * residualFade;
    if (!ticks && !step.offsetX && !step.offsetZ) return false;
    ComputeScope scope(c);
    if (!ticks) {
        scope.SetStep(step);
        scope.Dispatch(); // copy-only reprojection while the clock is paused
        scope.PrepareSurface();
        return true;
    }
    step.integrate = 1;
    step.dt = static_cast<float>(fixedStep);
    const float courant = std::min(MaxCourant,SpeedMetresPerSecond * Metre * step.dt / Cell);
    step.accelerationDt = courant * courant / step.dt;
    step.velocityDecay = std::exp(-0.9f * step.dt);
    step.impulseCount = queuedCount;
    step.impulses = queued;
    step.sweeps = queuedSweeps;
    scope.SetStep(step);
    scope.Dispatch();
    if (ticks > 1 && (step.offsetX || step.offsetZ || step.impulseCount)) {
        // Only the first substep scrolls the domain or injects new impulses.
        step.offsetX = step.offsetZ = step.impulseCount = 0;
        scope.SetStep(step);
    }
    for (int i=1; i<ticks; ++i) scope.Dispatch();
    queuedCount = 0;
    scope.PrepareSurface();
    return true;
}
}

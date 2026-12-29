#pragma once

// Optional forms borrow the existing naval test world, battle and loadout.
// This header is included after both form implementations and unit helpers.
void EndNavalColossusForms()
{
    using namespace PirateColossusTest;
    if(!navalForms)return;
    PirateColossusHealth::EndSession();
    ResetColossusTestUnits();
    CloseColossusFormWheel(false);
    ShutdownSkyRavagerForm();
    Control::Shutdown();
    BeamCollision::Clear();
    BeamRender::Clear();WaterRender::Clear();
    Contacts::Clear();Navigation::Clear();Model::Clear();
    PirateAtmosphereCut::Reset();
    seabedMesh={};inspectSeabed=false;viewReady=false;
    navalForms=false;
}

void PrepareNavalColossusForms()
{
    using namespace PirateColossusTest;
    const bool awakening=PiratePrologue::Active() && PiratePrologue::Stage()>=7;
    if((!awakening && (!g_navalTestActive || g_navalTestFinished)) || g_game.flow!=GameFlow::Playing ||
        g_game.scene!=SceneKind::WorldMap)return;
    EndNavalColossusForms();
    navalForms=true;
    try {
        seabedConfig={};seabedConfig.worldSeed=g_game.worldSeed;
        Model::navalFloorOrigin={g_game.shipPosition.x,0,g_game.shipPosition.z};
        // A local deep-water foundation; it never replaces generated islands
        // and is not a movement boundary. Actual island support remains above.
        auto& floor=Model::floorSource;floor={};
        constexpr int cells=16;
        constexpr float halfExtent=2000;
        for(int z=0;z<=cells;++z)for(int x=0;x<=cells;++x) {
            const float px=-halfExtent+2*halfExtent*x/cells;
            const float pz=-halfExtent+2*halfExtent*z/cells;
            const float y=PirateColossusSeabed::DeepHeightAt(seabedConfig,
                px+Model::navalFloorOrigin.x,pz+Model::navalFloorOrigin.z);
            floor.vertices.push_back({{px,y,pz},{.08f,.12f,.14f,1},{float(x)/cells,float(z)/cells},{0,0}});
        }
        for(int z=0;z<cells;++z)for(int x=0;x<cells;++x) {
            const auto a=static_cast<std::uint16_t>(z*(cells+1)+x);
            const auto b=static_cast<std::uint16_t>(a+cells+1);
            for(const auto v:std::array<std::uint16_t,6>{{a,b,static_cast<std::uint16_t>(a+1),
                static_cast<std::uint16_t>(a+1),b,static_cast<std::uint16_t>(b+1)}})floor.indices.push_back(v);
        }
        CpuMesh gpu;gpu.vertices=floor.vertices;gpu.indices=floor.indices;
        seabedMesh=CreateRenderMesh(std::move(gpu));
        Model::Initialize(false);Navigation::Initialize();
        if(!BeamCollision::InitializeNaval())throw std::runtime_error("Naval leviathan collision sources could not be prepared.");
        WaterRender::Initialize();BeamRender::Initialize();
        if(!BeamRender::ready)throw std::runtime_error("Naval leviathan beam meshes could not be prepared.");
        Control::InitializeNavalSession();
        PrepareSkyRavagerForm();
        PirateColossusHealth::ResetSession();
        if(!awakening)LogMessage(L"Naval test: G selects Captain, Leviathan or Sky Ravager.");
    } catch(...) {EndNavalColossusForms();throw;}
}

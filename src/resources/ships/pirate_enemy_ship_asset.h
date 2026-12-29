#pragma once

#include "rendering/scene/pirate_render_worldmap_world_ship_selection_cpu.h"
#include "rendering/scene/pirate_render_pirate_sail_texture_cpu.h"

inline std::vector<RenderMesh> g_enemyAuthoredShipMeshes;
inline std::vector<RenderMesh> g_enemyAuthoredWarshipMeshes;
inline RenderMesh g_enemyShipOrnaments;

#include "rendering/scene/pirate_shared_enemy_attachment_original85ex_cpu.h"
inline RenderMesh CreateEnemyShipAttachmentRenderMeshCpu(PirateRender::EnemyShipAttachmentMeshCpu kind,CpuMesh mesh)
{
    struct Backend
    {
        using Result=RenderMesh;
        Result CreateRenderMesh(CpuMesh&& mesh,bool packet=false){return ::CreateRenderMesh(std::move(mesh),packet);}
    } backend;
    return PirateSharedEnemyAttachmentOriginal85exCpu::CreateEnemyShipAttachmentRenderMeshCpu(backend,kind,std::move(mesh));
}

inline CpuMesh MakeEnemyShipOrnamentsMeshCpu()
{
    CpuMesh ornaments;
    const XMFLOAT3 bone = Color(0.80f, 0.74f, 0.58f), black = Color(0.045f, 0.035f, 0.035f);
    // Bow trophy and stern red pennants sit outside all deck routes.
    AddVisualSpherePrimitive(ornaments, {0.0f, 1.9f, 7.08f}, {0.34f, 0.39f, 0.19f}, bone);
    for (float side : {-1.0f, 1.0f})
    {
        AddVisualSpherePrimitive(ornaments, {side * 0.13f, 1.98f, 7.245f}, {0.085f, 0.105f, 0.032f}, black);
        AddBox(ornaments, {side * 1.65f, 3.02f, -6.33f}, {0.22f, 0.65f, 0.025f},
            Color(0.40f, 0.035f, 0.025f), 1.0f, false, false, false);
        for (float z : {-5.45f, -4.90f})
            AddVisualSpherePrimitive(ornaments, {side * 2.12f, 3.74f, z}, {0.10f, 0.15f, 0.10f}, bone);
    }
    AddBox(ornaments, {0.0f, 1.62f, 7.20f}, {0.22f, 0.09f, 0.055f}, bone, 1.0f, false, false, false);
    ornaments.collisionBoxes.clear();
    return ornaments;
}

// Crimson canvas with a split sun and gilded hem. Local to the duel rival.
inline std::vector<uint32_t> TidebreakSunCloth(){
    constexpr int n=PirateRender::kPirateSailTextureSizeCpu;
    std::vector<uint32_t> out(n*n);
    for(int y=0;y<n;++y)for(int x=0;x<n;++x){
        const float u=(x+.5f)*2.f/n-1,v=(y+.5f)*2.f/n-1;
        const float a=std::atan2(v,u),r=std::sqrt(u*u+v*v),edge=std::max(std::abs(u),std::abs(v));
        const float weave=std::sin(210*u)*3+std::sin(v*147)*2+std::cos(u*18)*9;
        const bool gilt=(edge>.88f && edge<.908f)||(edge>.93f && edge<.943f) ||
           (r>.30f && r<.33f) || (r>.38f && r<.40f+.24f*std::pow(std::abs(std::cos(a*6)),6.f)) ||
           (r<.245f && std::abs(u+v*.5f)>.036f);
        int red=gilt?255:int(203+weave-edge*33),green=gilt?201:int(47+weave),blue=gilt?108:int(36+weave);
        out[y*n+x]=0xff000000u|uint32_t(red|(green<<8)|(blue<<16));
    }
    return out;
}
inline ComPtr<ID3D11ShaderResourceView> UploadDuelCloth(const std::vector<uint32_t>& pixels)
{
    constexpr UINT size = PirateRender::kPirateSailTextureSizeCpu;
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = desc.Height = size;
    desc.MipLevels = 0; desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
    desc.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
    ComPtr<ID3D11Texture2D> texture;
    ThrowIfFailed(g_renderer.device->CreateTexture2D(&desc, nullptr, &texture), "Pirate sail texture failed");
    g_renderer.context->UpdateSubresource(texture.Get(), 0, nullptr, pixels.data(), size * static_cast<UINT>(sizeof(uint32_t)), 0);
    ComPtr<ID3D11ShaderResourceView> view;
    ThrowIfFailed(g_renderer.device->CreateShaderResourceView(texture.Get(), nullptr, &view), "Pirate sail view failed");
    g_renderer.context->GenerateMips(view.Get());
    return view;
}

#include "gameplay/tidebreak/cloth.h"

inline ComPtr<ID3D11ShaderResourceView> CreatePirateSailTexture(bool rival=false)
{
    return UploadDuelCloth(rival?TidebreakSunCloth():PirateRender::MakePirateSailTopPixelsCpu());
}

inline void LoadEnemyShipAsset(ShipHullKind hullKind=ShipHullKind::Adventurer)
{
    auto& target=hullKind==ShipHullKind::Warship ? g_enemyAuthoredWarshipMeshes : g_enemyAuthoredShipMeshes;
    if (!target.empty()) return;
    LoadShipAsset();
    const bool duelShip=hullKind==ShipHullKind::Warship && (Tidebreak::enabled || GetEnvironmentVariableW(L"PIRATEDX_TIDEBREAK",nullptr,0)>1);
    const auto sailTexture = CreatePirateSailTexture(duelShip);
    if(duelShip)Tidebreak::Cloth::Prepare();
    // Enemy climbing follows the authored rest curve, so retain independent
    // rest buffers instead of copying the captain's deforming ladder buffers.
    const auto prepareRig=hullKind==ShipHullKind::Warship ?
        +[](RenderMesh& mesh,const std::vector<Vertex>& vertices,const std::vector<AuthoredNormalTangent>& basis) {
            ShipStormRig::Prepare(mesh,vertices,basis,ShipHullKind::Warship);
        } : +[](RenderMesh& mesh,const std::vector<Vertex>& vertices,const std::vector<AuthoredNormalTangent>& basis) {
            ShipStormRig::Prepare(mesh,vertices,basis,ShipHullKind::Adventurer);
        };
    const auto restMeshes = LoadAuthoredMeshes(std::filesystem::u8path(ResolveCubeRigAssetPath(
        hullKind==ShipHullKind::Warship ? "assets/models/ships/warship_p0/runtime/warship_armed.ptown" :
            "assets/models/ships/adventurer_p0/runtime/adventurer_unarmed.ptown")),nullptr,true,false,prepareRig);
    for (const RenderMesh& source : restMeshes)
    {
        RenderMesh mesh = source;
        auto surface = std::make_shared<AuthoredMeshSurface>(*source.authoredSurface);
        // Player damage, deck water and lamps must not be projected onto enemies.
        surface->shipBreachCutout = false;
        surface->shipTimberWeathering = false;
        surface->emission = {};
        if ((duelShip || hullKind==ShipHullKind::Adventurer) && surface->sourceName.rfind("sail_", 0) == 0)
        {
            surface->worldTextures[0] = {};
            surface->textures[0] = sailTexture;
        }
        mesh.authoredSurface = std::move(surface);
        target.push_back(std::move(mesh));
    }
    if(hullKind==ShipHullKind::Adventurer)
        g_enemyShipOrnaments = CreateEnemyShipAttachmentRenderMeshCpu(
            PirateRender::EnemyShipAttachmentMeshCpu::Ornaments,MakeEnemyShipOrnamentsMeshCpu());
}

inline std::shared_ptr<const PirateRender::SceneHumanPartGeometryCpu> ResolveEnemyShipAttachmentGeometryCpu(
    PirateRender::EnemyShipAttachmentMeshCpu kind)
{
    auto& source=PirateRender::EnemyShipAttachmentGeometryStorageCpu().at(std::size_t(kind));
    if(!source) {
        if(g_renderer.device)throw std::runtime_error("Enemy ship attachment has no retained DX11 upload source.");
        using Kind=PirateRender::EnemyShipAttachmentMeshCpu;
        CpuMesh mesh=kind==Kind::Ornaments ? MakeEnemyShipOrnamentsMeshCpu() :
            (kind==Kind::Carriage ? MakeNavalCannonCarriageMesh() : MakeNavalCannonBarrelMesh());
        PirateRender::StoreEnemyShipAttachmentGeometryCpu(kind,PirateRender::PrepareRenderMeshCpu(std::move(mesh)));
    }
    return source;
}

inline void AddEnemyAuthoredShip(const ShipBattleEnemyShip& enemy,
    const PirateRender::WorldShipAuthoredPoseCpu& pose,
    const PirateRender::EnemyShipAttachmentSourceCpu& attachments)
{
    if (NavalEnemyFullySubmerged(enemy)) return;
    if(pose.assetScale!=kFixedShipAssetScale || pose.hullKind!=enemy.hullKind)
        throw std::runtime_error("Enemy authored ship lost its original asset scale.");
    const XMMATRIX hullWorld = XMLoadFloat4x4(&pose.hullWorld);
    const auto rigWind=ShipStormRig::Resolve(enemy.worldPosition,enemy.worldVelocity,hullWorld,1.0f,.82f,10.0f+enemy.bobSeed);
    int owner=-2;
    for (int i=0;i<kMaxShipBattleEnemyShips;++i)
        if (ActiveShipBattleEnemy(i) == &enemy) { owner=i; break; }
    const bool large=PiratePrologue::Active() ? (PiratePrologue::Stage()>=7 || Tidebreak::crossing.phase==Tidebreak::Passage::Flag) : enemy.hullKind==ShipHullKind::Warship;
    if(Nightwatch::Ship(large?Nightwatch::Asset::Rex:Nightwatch::Asset::Interceptor,hullWorld,
                        std::max(1,owner+1),enemy.bobSeed))return;
    LoadEnemyShipAsset(enemy.hullKind);
    const auto boarding = ShipBoardingRenderState(owner >= 0 ? owner+1 : -1);
    const auto& meshes=enemy.hullKind==ShipHullKind::Warship ? g_enemyAuthoredWarshipMeshes : g_enemyAuthoredShipMeshes;
    for (const RenderMesh& mesh : meshes)
    {
        if (!PirateRender::FixedShipBoardingPartVisible(mesh.authoredSurface->sourceName,boarding)) continue;
        Object object;
        object.mesh = mesh;
        object.scale = {kFixedShipAssetScale, kFixedShipAssetScale, kFixedShipAssetScale};
        // Enemy sails stay open; never read the captain's sail/rudder controls.
        XMStoreFloat4x4(&object.worldOverride,
            PirateRender::FixedShipRigMotionForSource(mesh.authoredSurface->sourceName,
                {.82f,0.0f,1.0f,g_game.timeSeconds,g_game.windGust,boarding,enemy.hullKind})*hullWorld);
        object.useWorldOverride = true;
        auto shipObject=PirateRender::MaterializeOriginalObjectCpu41(object,
            PirateRender::BuildEnemyShipOverrideOriginalObjectCpu47(object.scale,object.worldOverride,
                bool(mesh.authoredSurface),mesh.authoredSurface && mesh.authoredSurface->thinGlass));
        shipObject.mesh.stormRig=rigWind;
        if(Tidebreak::Active() && owner==0)Tidebreak::Cloth::Apply(shipObject.mesh,1);
        g_dynamicObjects.push_back(std::move(shipObject));
    }
    PirateRender::EnemyShipAttachmentSignatureCpu(attachments,owner,enemy.cannons,
        pose.assetScale,pose.ownerWorld,pose.hullWorld,enemy.hullKind==ShipHullKind::Warship);
    for(const auto& original:attachments.objects) {
        using Kind=PirateRender::EnemyShipAttachmentMeshCpu;
        Object object;
        object.mesh=original.kind==Kind::Ornaments ? g_enemyShipOrnaments :
            (original.kind==Kind::Carriage ? g_navalCannonCarriageMesh : g_navalCannonBarrelMesh);
        if(original.geometry!=PirateRender::EnemyShipAttachmentGeometryStorageCpu()[std::size_t(original.kind)])
            throw std::runtime_error("Enemy ship attachment lost its actual upload source.");
        g_dynamicObjects.push_back(PirateRender::MaterializeOriginalObjectCpu41(object,original.materialization47));
    }
}

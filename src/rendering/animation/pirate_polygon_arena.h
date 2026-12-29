#pragma once
#include "pirate_polygon_skin.h"
#include "pirate_character_attachment.h"

// Existing weapon calibration lives in the scene module included after us.
XMMATRIX CubeRigRangedWeaponLocalMount(RangedWeaponFamily family, float weaponScale);

// Immutable source data and GPU index/texture resources are shared. Mutable
// pose streams and hand clocks belong to each actor, even with the same body.
struct PolygonArenaAsset
{
    PolygonSkinAsset source;
    ComPtr<ID3D11Buffer> indexBuffer;
    ComPtr<ID3D11Device> device;
    uint64_t revision = 0;
    bool ready = false;
};
struct PolygonBodyInstance
{
    PolygonBodyInstance() = default;
    PolygonBodyInstance(const PolygonBodyInstance&) = delete;
    PolygonBodyInstance& operator=(const PolygonBodyInstance&) = delete;
    PolygonBodyInstance(PolygonBodyInstance&&) noexcept = default;
    PolygonBodyInstance& operator=(PolygonBodyInstance&&) noexcept = default;
    PolygonSkinPose pose;
    CharacterAttachmentPose equipmentPose;
    RenderMesh mesh;
    std::shared_ptr<AuthoredMeshSurface> surface;
    ComPtr<ID3D11Device> device;
    size_t assetIndex = SIZE_MAX;
    uint64_t revision = 0;
};
std::array<PolygonArenaAsset, 4> g_polygonArenaAssets;
std::array<PolygonBodyInstance, 4> g_polygonArenaPlayerBodies;
PolygonBodyInstance g_polygonArenaComparisonBody;
std::string g_polygonInstanceLabError;
uint64_t g_polygonInstanceLabResetSerial = 0;
uint64_t g_polygonCharacterSceneEpoch = 0;
int g_polygonInstanceLabEquipment = 1; // 0 empty, 1 cutlass, 2 pistol; visual only.
int g_polygonInstanceLabFault = 0; // 0 normal, 1 missing body, 2 missing comparison clip.
ComPtr<ID3D11ShaderResourceView> g_polygonArenaAlbedo;
ComPtr<ID3D11Device> g_polygonArenaAlbedoDevice;
int g_polygonArenaSelection = 0; // 0 original, 1 rogue, 2 peasant; arena only.
std::string g_polygonArenaError;
constexpr const char* kPolygonArenaIds[]{"polygon_male_rouge_01", "polygon_male_peasant_01",
    "polygon_female_peasant_01", "polygon_male_baird_01"};

bool PolygonInstanceLabEnabled()
{
    static const bool enabled=[]
    {
        wchar_t value[8]{};
        return GetEnvironmentVariableW(L"PIRATEDX_CHARACTER_INSTANCE_LAB",value,8)==1 && value[0]==L'1';
    }();
    return enabled;
}

void InvalidatePolygonRenderedAttachments()
{
    for (auto& instance : g_polygonArenaPlayerBodies) instance.equipmentPose = {};
    g_polygonArenaComparisonBody.equipmentPose = {};
}

void ResetPolygonArenaBodyPoses()
{
    ++g_polygonCharacterSceneEpoch;
    for (auto& instance:g_polygonArenaPlayerBodies)
    { instance.pose={}; instance.equipmentPose={}; }
    g_polygonArenaComparisonBody.pose={};
    g_polygonArenaComparisonBody.equipmentPose={};
    g_polygonInstanceLabError.clear();
    g_polygonArenaError.clear();
    if (PolygonInstanceLabEnabled()) ++g_polygonInstanceLabResetSerial;
}

// Input acceptance evidence belongs only to the explicit isolated lab. Scope
// exit records the state after any of WindowProc's early-return handlers.
struct CharacterInstanceLabInputTrace
{
    bool enabled;
    WPARAM key;
    bool wasDown, repeated, firstPersonBefore;
    int bodyBefore;
    uint64_t resetBefore;
    CharacterInstanceLabInputTrace(WPARAM input, bool priorDown, bool repeat)
        : enabled(PolygonInstanceLabEnabled() &&
              (g_game.actionTestArena || g_game.flow == GameFlow::MainMenu)), key(input),
          wasDown(priorDown), repeated(repeat), firstPersonBefore(g_game.firstPerson),
          bodyBefore(g_polygonArenaSelection), resetBefore(g_polygonInstanceLabResetSerial) {}
    ~CharacterInstanceLabInputTrace()
    {
        if (!enabled) return;
        std::ofstream output("character_instance_input.log",std::ios::app);
        output << "time=" << g_game.timeSeconds << " key=" << key
            << " wasDown=" << wasDown << " repeat=" << repeated
            << " firstPerson=" << firstPersonBefore << "->" << g_game.firstPerson
            << " body=" << bodyBefore << "->" << g_polygonArenaSelection
            << " reset=" << resetBefore << "->" << g_polygonInstanceLabResetSerial
            << " epoch=" << g_polygonCharacterSceneEpoch
            << " arena=" << g_game.actionTestArena
            << " equipment=" << g_polygonInstanceLabEquipment << " fault=" << g_polygonInstanceLabFault
            << " simPaused=" << g_game.actionDebugPaused
            << " lastRenderedEquipment=" << g_polygonArenaComparisonBody.equipmentPose.itemIndex
            << " lastRenderedValid=" << g_polygonArenaComparisonBody.equipmentPose.valid
            << " lastRenderedTime=" << g_polygonArenaComparisonBody.equipmentPose.simulationTime
            << " lastRenderedEpoch=" << g_polygonArenaComparisonBody.equipmentPose.sceneEpoch
            << " inventory=" << g_game.inventoryOpen << " pause=" << g_game.pauseMenuOpen
            << " narrative=" << g_game.narrative.open << " debug=" << g_game.debugPanelOpen << '\n';
        output.flush();
        if (!output)
        {
            static bool reported = false;
            if (!reported)
            {
                reported = true;
                OutputDebugStringA("CHARACTER LAB: input trace could not be written.\n");
                LogMessage(L"CHARACTER LAB: input trace could not be written.");
            }
        }
    }
};

std::string PolygonArenaSkinPathCpu(size_t index)
{
    if (index >= g_polygonArenaAssets.size()) throw std::runtime_error("Polygon original index is invalid");
    const std::string base = "assets/models/characters/polygon_fantasy/arena_r1/";
    const std::string bodyBase = index < 2 ? base : "character_revision_models/";
    return PolygonInstanceLabEnabled() && g_polygonInstanceLabFault == 1
        ? "assets/character_instance_lab_missing/body.pskin"
        : bodyBase+kPolygonArenaIds[index]+"/body.pskin";
}
PolygonSkinAsset ReadPolygonArenaSkinAtOriginalPathCpu(const std::string& bodyPath)
{
    pirate::town::Reader reader(ResolveCubeRigAssetPath(bodyPath.c_str()), 16*1024*1024);
    return ReadPolygonSkinAsset(reader);
}

PolygonSkinAsset ReadPolygonArenaSkinCpu(size_t index)
{
    return ReadPolygonArenaSkinAtOriginalPathCpu(PolygonArenaSkinPathCpu(index));
}
auto& PolygonArenaSkinOriginalSourcesCpu()
{
    static std::array<std::shared_ptr<const PolygonSkinAsset>,4> sources;
    return sources;
}
std::shared_ptr<const PolygonSkinAsset> ResolvePolygonArenaSkinOriginalCpu(size_t index)
{
    auto& sources = PolygonArenaSkinOriginalSourcesCpu();
    if (index >= sources.size()) throw std::runtime_error("Polygon original index is invalid");
    // The original loader deliberately bypasses a ready asset for this fault.
    // Never conceal that missing-body request behind a prior cached source.
    if (PolygonInstanceLabEnabled() && g_polygonInstanceLabFault == 1)
    {
        if (g_renderer.device) throw std::runtime_error("Polygon fault has no retained DX11 upload original");
        return std::make_shared<const PolygonSkinAsset>(ReadPolygonArenaSkinCpu(index));
    }
    auto& source = sources[index];
    if (!source)
    {
        if (g_renderer.device) throw std::runtime_error("Polygon DX11 upload original is absent");
        source = std::make_shared<const PolygonSkinAsset>(ReadPolygonArenaSkinCpu(index));
    }
    return source;
}
bool LoadPolygonArenaAsset(size_t index)
{
    if (index >= g_polygonArenaAssets.size()) return false;
    auto& current = g_polygonArenaAssets[index];
    const bool missingBody = PolygonInstanceLabEnabled() && g_polygonInstanceLabFault == 1;
    if (!missingBody && current.ready && current.device.Get() == g_renderer.device.Get()) return true;
    try
    {
        PolygonArenaAsset asset;
        asset.source = ReadPolygonArenaSkinCpu(index);
        if (!g_polygonArenaAlbedo || g_polygonArenaAlbedoDevice.Get()!=g_renderer.device.Get())
        {
            g_polygonArenaAlbedo=pirate::town::LoadTexture(g_renderer.device.Get(),
                ResolveCubeRigAssetPath(PirateRender::kWorldCaptainPolygonAlbedoPathCpu),0);
            g_polygonArenaAlbedoDevice=g_renderer.device;
        }
        D3D11_BUFFER_DESC ib{};
        ib.ByteWidth=static_cast<UINT>(asset.source.indices.size()*sizeof(uint16_t));
        ib.Usage=D3D11_USAGE_IMMUTABLE;ib.BindFlags=D3D11_BIND_INDEX_BUFFER;
        D3D11_SUBRESOURCE_DATA data{};data.pSysMem=asset.source.indices.data();
        ThrowIfFailed(g_renderer.device->CreateBuffer(&ib,&data,&asset.indexBuffer),"Polygon index upload failed");
        asset.device=g_renderer.device;asset.ready=true;asset.revision=current.revision+1;
        PolygonArenaSkinOriginalSourcesCpu()[index] = std::make_shared<const PolygonSkinAsset>(asset.source);
        current=std::move(asset);g_polygonArenaError.clear();return true;
    }
    catch (const std::exception& e) { g_polygonArenaError=e.what(); return false; }
}

bool PreparePolygonBodyInstance(PolygonBodyInstance& instance, size_t index)
{
    if (!LoadPolygonArenaAsset(index)) return false;
    const auto& asset=g_polygonArenaAssets[index];
    if (instance.assetIndex==index && instance.revision==asset.revision &&
        instance.device.Get()==g_renderer.device.Get()) return true;
    try
    {
        PolygonBodyInstance candidate;
        candidate.surface=std::make_shared<AuthoredMeshSurface>();
        candidate.surface->textures[0]=g_polygonArenaAlbedo;
        candidate.surface->surface=PirateRender::WorldCaptainPolygonOriginalSurfaceCpu();
        candidate.surface->sourceName=kPolygonArenaIds[index];
        auto dynamicBuffer=[&](UINT bytes, ComPtr<ID3D11Buffer>& output)
        {
            D3D11_BUFFER_DESC d{};d.ByteWidth=bytes;d.Usage=D3D11_USAGE_DYNAMIC;
            d.BindFlags=D3D11_BIND_VERTEX_BUFFER;d.CPUAccessFlags=D3D11_CPU_ACCESS_WRITE;
            ThrowIfFailed(g_renderer.device->CreateBuffer(&d,nullptr,&output),"Polygon dynamic buffer creation failed");
        };
        const UINT vc=static_cast<UINT>(asset.source.bind.size());
        dynamicBuffer(vc*sizeof(Vertex),candidate.mesh.vertexBuffer);
        dynamicBuffer(vc*sizeof(AuthoredNormalTangent),candidate.surface->normalTangentBuffer);
        candidate.mesh.indexBuffer=asset.indexBuffer;
        candidate.mesh.vertexCount=vc;
        candidate.mesh.indexCount=static_cast<UINT>(asset.source.indices.size());
        candidate.mesh.indexFormat=DXGI_FORMAT_R16_UINT;
        candidate.mesh.authoredSurface=candidate.surface;
        candidate.device=g_renderer.device;candidate.assetIndex=index;candidate.revision=asset.revision;
        instance=std::move(candidate);return true;
    }
    catch (const std::exception& e) { g_polygonArenaError=e.what(); return false; }
}

bool AddPolygonBodyInstance(PolygonBodyInstance& instance, size_t index,
    const CubeRigModelPose& cube, const XMMATRIX& world, float simulationTime,
    XMMATRIX* rightGrip, bool groundBody, float soleAllowance, bool fistPose,
    std::vector<Object>& output = g_dynamicObjects)
{
    instance.equipmentPose = {};
    if (!PreparePolygonBodyInstance(instance,index)) return false;
    EvaluatePolygonSkinPose(g_polygonArenaAssets[index].source,instance.pose,cube,
        simulationTime,groundBody,soleAllowance,fistPose);
    auto& pose=instance.pose;
    auto upload=[&](ID3D11Buffer* buffer,const void* data,size_t bytes)
    {
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (FAILED(g_renderer.context->Map(buffer,0,D3D11_MAP_WRITE_DISCARD,0,&mapped))) return false;
        std::memcpy(mapped.pData,data,bytes);g_renderer.context->Unmap(buffer,0);return true;
    };
    if (!upload(instance.mesh.vertexBuffer.Get(),pose.vertices.data(),pose.vertices.size()*sizeof(Vertex)) ||
        !upload(instance.surface->normalTangentBuffer.Get(),pose.basis.data(),pose.basis.size()*sizeof(AuthoredNormalTangent)))
    {g_polygonArenaError="Polygon pose upload failed";return false;}
    const auto& low=pose.boundsLow;const auto& high=pose.boundsHigh;
    instance.mesh.localBoundsCenter={(low.x+high.x)*.5f,(low.y+high.y)*.5f,(low.z+high.z)*.5f};
    instance.mesh.localBoundsMinY=low.y;instance.mesh.localBoundsMaxY=high.y;
    instance.mesh.localBoundsRadius=std::sqrt((high.x-low.x)*(high.x-low.x)+(high.y-low.y)*(high.y-low.y)+(high.z-low.z)*(high.z-low.z))*.5f;
    Object body;body.mesh=instance.mesh;
    body=PirateRender::MaterializeOriginalObjectCpu41(std::move(body),
        PirateRender::CaptureWorldCaptainPolygonObjectCpu79l(world));
    output.push_back(std::move(body));
    if (rightGrip) *rightGrip=pose.rightGrip;
    return true;
}

bool AddPolygonLabEquipment(PolygonBodyInstance& instance, const XMMATRIX& actorWorld)
{
    instance.equipmentPose = {};
    if (g_polygonInstanceLabEquipment == 0) return true;
    int itemIndex = -1;
    for (size_t i = 0; i < std::size(kItems); ++i)
    {
        const auto& item = Item(static_cast<int>(i));
        if ((g_polygonInstanceLabEquipment == 1 && item.kind == ItemKind::Melee &&
                MeleeWeaponFamily(item,true) == WeaponFamily::Cutlass) ||
            (g_polygonInstanceLabEquipment == 2 && item.kind == ItemKind::Ranged &&
                RangedFamily(item) == RangedWeaponFamily::Pistol))
        { itemIndex = static_cast<int>(i); break; }
    }
    if (itemIndex < 0) return false;
    Object equipment;
    equipment.mesh = g_polygonInstanceLabEquipment == 1
        ? MeleeDisplayMeshForItem(itemIndex) : RangedDisplayMeshForItem(itemIndex);
    if (!equipment.mesh.vertexBuffer || !equipment.mesh.indexCount) return false;
    const XMMATRIX mount = g_polygonInstanceLabEquipment == 1
        ? XMMatrixScaling(1.18f,1.18f,1.18f)
        : CubeRigRangedWeaponLocalMount(RangedWeaponFamily::Pistol,0.72f);
    instance.equipmentPose = SampleCharacterAttachment(instance.pose.rightGrip,actorWorld,mount,
        itemIndex,g_game.timeSeconds,g_polygonCharacterSceneEpoch);
    if (!instance.equipmentPose.valid) return false;
    equipment.useWorldOverride = true;
    equipment.worldOverride = instance.equipmentPose.world;
    g_dynamicObjects.push_back(std::move(equipment));
    return true;
}

int PolygonPlayerRequestedSelectionCpu(bool shadowOnly)
{
    // The captain uses the project-authored block body in every normal scene,
    // including first-person shadows. Imported bodies remain in the explicit
    // historical instance lab only; character actions do not select a skin.
    if (!PolygonInstanceLabEnabled() || !g_game.actionTestArena) return 0;
    if (g_game.firstPerson && !shadowOnly) return 0;
    return g_polygonArenaSelection;
}
bool AddPolygonPlayerBody(const CubeRigModelPose& cube, const XMMATRIX& world, XMMATRIX* rightGrip,
    bool groundBody, float soleAllowance, bool fistPose,
    std::vector<Object>& output = g_dynamicObjects, bool shadowOnly = false)
{
    if(PirateControlledCreature::OwnsPlayer())return true;
    if (PolygonInstanceLabEnabled()) g_polygonArenaComparisonBody.equipmentPose = {};
    const int selection = PolygonPlayerRequestedSelectionCpu(shadowOnly);
    if (selection<=0) return false;
    const size_t index=static_cast<size_t>(selection-1);
    if (index < g_polygonArenaPlayerBodies.size() && AddPolygonBodyInstance(
        g_polygonArenaPlayerBodies[index],index,cube,world,g_game.timeSeconds,
        rightGrip,groundBody,soleAllowance,fistPose,output))
    {
        // Explicit isolated scene only: a second actor shares the selected
        // source asset but owns pose and upload buffers. It is not a combatant.
        if (!shadowOnly && PolygonInstanceLabEnabled() && g_game.actionTestArena)
        {
            CubeRigPose local=CubeRigRestPose();
            const char* path=g_polygonInstanceLabFault == 2
                ? "assets/character_instance_lab_missing/walk.cuberigclip"
                : ArenaCharacterClipPath("walk",nullptr);
            const CubeRigClip* clip=path?GetCubeRigClip(path):nullptr;
            if (!clip || !SampleCubeRigClip(*clip,g_game.timeSeconds+.37f,local))
            {
                if (g_polygonInstanceLabError.empty())
                    LogMessage(L"CHARACTER LAB FAILED: comparison walk unavailable.");
                g_polygonInstanceLabError="Comparison walk unavailable";
                return true; // The player remains usable; lab acceptance fails.
            }
            XMMATRIX comparisonWorld=world;
            comparisonWorld.r[3]+=XMVectorSet(1.25f,0,0,0);
            if (!AddPolygonBodyInstance(g_polygonArenaComparisonBody,index,EvaluateCubeRigModelPose(local),
                comparisonWorld,g_game.timeSeconds,nullptr,true,soleAllowance,!fistPose))
            {
                if (g_polygonInstanceLabError.empty())
                    LogMessage(L"CHARACTER LAB FAILED: comparison body unavailable.");
                g_polygonInstanceLabError=g_polygonArenaError;
                OutputDebugStringA(("Polygon instance lab: "+g_polygonArenaError+"\n").c_str());
            }
            else if (!AddPolygonLabEquipment(g_polygonArenaComparisonBody,comparisonWorld))
            {
                if (g_polygonInstanceLabError.empty())
                    LogMessage(L"CHARACTER LAB FAILED: comparison equipment unavailable.");
                g_polygonInstanceLabError="Comparison equipment unavailable";
            }
        }
        return true;
    }
    OutputDebugStringA(("Polygon arena body failed: "+g_polygonArenaError+"\n").c_str());
    LogMessage(L"Character unavailable. Original character restored.");
    if (g_game.actionTestArena) g_polygonArenaSelection=0;
    return false;
}

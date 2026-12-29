#pragma once

// Fixed-camera full-town lighting inspection. Reuses the hard save/simulation
// guards of the original visual lab and never loads a personal save.
struct TownWorldLightLab
{
    bool enabled=false;
    int materialDiagnostic=0;
    std::string building;
    XMFLOAT3 eye{},target{};
    std::vector<Object> objects;
    std::filesystem::path viewFile;
    std::filesystem::file_time_type viewStamp{};
    std::chrono::steady_clock::time_point nextViewRead{};
};
inline TownWorldLightLab g_townWorldLightLab;

inline std::wstring TownWorldLightLabEnvironment(const wchar_t* name)
{
    const DWORD size=GetEnvironmentVariableW(name,nullptr,0);
    if (!size)return {};
    std::wstring value(size,L'\0');
    const DWORD copied=GetEnvironmentVariableW(name,value.data(),size);
    if (!copied || copied>=size)throw std::runtime_error("Town lighting lab environment changed while reading");
    value.resize(copied);return value;
}
inline XMFLOAT3 TownWorldLightLabVector(const wchar_t* name,const wchar_t* defaultValue)
{
    auto value=TownWorldLightLabEnvironment(name);
    if(value.empty())value=defaultValue;
    std::replace(value.begin(),value.end(),L',',L' ');
    std::wistringstream input(value);input.imbue(std::locale::classic());
    XMFLOAT3 result{};std::wstring extra;
    if(!(input>>result.x>>result.y>>result.z) || (input>>extra))
        throw std::runtime_error("Town lighting lab vector requires three source XYZ values");
    pirate::town::RequireFinite(result.x);pirate::town::RequireFinite(result.y);pirate::town::RequireFinite(result.z);
    return result;
}
inline void TownWorldLightLabCamera(XMFLOAT3& eye,XMFLOAT3& target)
{
    eye=g_townWorldLightLab.eye;target=g_townWorldLightLab.target;
}
inline void ApplyTownWorldLightLabCamera(const std::string& building,XMFLOAT3 sourceEye,XMFLOAT3 sourceTarget)
{
    for(float v:{sourceEye.x,sourceEye.y,sourceEye.z,sourceTarget.x,sourceTarget.y,sourceTarget.z})pirate::town::RequireFinite(v);
    auto& lab=g_townWorldLightLab;
    const auto& island=g_game.islands.at(static_cast<size_t>(g_game.activeWorldIslandIndex));
    XMFLOAT3 position{};float yaw=0,scale=kTownPreviewScale;
    if(building=="P1") { position=g_goldenwakeWorld.tavernPosition;yaw=g_goldenwakeWorld.tavernYaw; }
    else
    {
        const auto it=std::find_if(g_goldenwakeWorld.buildings.begin(),g_goldenwakeWorld.buildings.end(),
            [&](const GoldenwakeWorldBuilding& b){return b.id==building;});
        if(it==g_goldenwakeWorld.buildings.end())throw std::runtime_error("Lighting lab building not in this world: "+building);
        position=it->position;yaw=it->yaw;scale=it->scale;
    }
    const XMMATRIX transform=XMMatrixScaling(scale,scale,scale)*XMMatrixRotationY(yaw)*
        XMMatrixTranslation(island.position.x+position.x,position.y,island.position.z+position.z);
    const auto convert=[&](XMFLOAT3 source)
    {
        const XMFLOAT3 engine{source.x,source.z,source.y};XMFLOAT3 result;
        XMStoreFloat3(&result,XMVector3TransformCoord(XMLoadFloat3(&engine),transform));return result;
    };
    const auto eye=convert(sourceEye),target=convert(sourceTarget);
    const float dx=target.x-eye.x,dy=target.y-eye.y,dz=target.z-eye.z;
    if(dx*dx+dz*dz<.000001f)throw std::runtime_error("Lighting lab camera cannot look vertically or at itself");
    lab.building=building;lab.eye=eye;lab.target=target;
    g_game.playerThirdPersonCameraValid = false;
    g_game.camera.position=eye;g_game.camera.yaw=std::atan2(dx,dz);g_game.camera.pitch=std::atan2(dy,std::sqrt(dx*dx+dz*dz));
    g_game.captainPosition=eye;g_game.captainYaw=g_game.camera.yaw;
}
inline void UpdateTownWorldLightLabView()
{
    auto& lab=g_townWorldLightLab;
    const auto now=std::chrono::steady_clock::now();
    if(lab.viewFile.empty() || now<lab.nextViewRead)return;
    lab.nextViewRead=now+std::chrono::milliseconds(250);
    const auto stamp=std::filesystem::last_write_time(lab.viewFile);
    if(stamp==lab.viewStamp)return;
    std::ifstream input(lab.viewFile);input.imbue(std::locale::classic());
    std::string building,extra;XMFLOAT3 eye{},target{};int night=0,lights=0,bloom=0;
    if(!(input>>building>>eye.x>>eye.y>>eye.z>>target.x>>target.y>>target.z>>night>>lights>>bloom) ||
        (input>>extra) || night<0 || night>1 || lights<0 || lights>1 || bloom<0 || bloom>1)
        throw std::runtime_error("Invalid lighting lab view file; expected building, eye XYZ, target XYZ, night/lights/bloom 0 or 1");
    ApplyTownWorldLightLabCamera(building,eye,target);
    // Optional sidecar leaves the stable camera request format unchanged.
    lab.materialDiagnostic=0;
    const auto diagnosticPath=std::filesystem::path(lab.viewFile.wstring()+L".material.txt");
    if(std::filesystem::exists(diagnosticPath))
    {
        std::ifstream diagnostic(diagnosticPath);
        if(!(diagnostic>>lab.materialDiagnostic) || (diagnostic>>extra) || lab.materialDiagnostic<0 || lab.materialDiagnostic>9)
            throw std::runtime_error("Town material diagnostic must be 0..8");
    }
    g_townVisualLab.night=night!=0;g_townLighting.effectsEnabled=lights!=0;g_game.debugFireBloomEnabled=bloom!=0;
    lab.viewStamp=stamp;
}
inline void InitializeTownWorldLightLab()
{
    g_townVisualLab.enabled=true;g_townVisualLab.view=0;
    const auto night=TownWorldLightLabEnvironment(L"PIRATEDX_TOWN_WORLD_LIGHT_NIGHT");
    if(!night.empty() && night!=L"0" && night!=L"1")throw std::runtime_error("Town lighting lab NIGHT must be 0 or 1");
    g_townVisualLab.night=night==L"1";
    g_game.gameTimeSeconds=(g_townVisualLab.night?22.f:12.f)*3600.f;
    auto building=TownWorldLightLabEnvironment(L"PIRATEDX_TOWN_WORLD_LIGHT_BUILDING");
    if(building.empty())building=L"GW08";
    if(std::any_of(building.begin(),building.end(),[](wchar_t c){return c<32 || c>126;}))
        throw std::runtime_error("Town lighting lab requires an ASCII building ID");
    auto& lab = g_townWorldLightLab;
    lab.building.resize(building.size());
    std::transform(building.begin(), building.end(), lab.building.begin(),
        [](wchar_t character) { return static_cast<char>(character); });
    const auto islandIt=std::find_if(g_game.islands.begin(),g_game.islands.end(),IsRebuiltGoldenwake);
    if(islandIt==g_game.islands.end())throw std::runtime_error("Town lighting lab cannot locate Goldenwake");
    const int islandIndex=static_cast<int>(islandIt-g_game.islands.begin());
    const auto& island=*islandIt;
    g_game.flow=GameFlow::Playing;g_game.scene=SceneKind::WorldMap;g_game.mode=PlayerMode::IslandWalk;
    g_game.activeWorldIslandIndex=islandIndex;g_game.firstPerson=true;
    for(auto& streamed:g_worldIslandInstances)streamed.streamed=false;
    WorldIslandInstance instance;instance.islandIndex=islandIndex;
    BuildGoldenwakeWorldAssets(island,instance);lab.objects=std::move(instance.objects);
    ActivateGoldenwakeWorldTavern(island,islandIndex);
    // The lab exercises the same world resource load and activation as streaming.
    ApplyTownWorldLightLabCamera(lab.building,
        TownWorldLightLabVector(L"PIRATEDX_TOWN_WORLD_LIGHT_EYE",L"0,-8,1.65"),
        TownWorldLightLabVector(L"PIRATEDX_TOWN_WORLD_LIGHT_TARGET",L"0,0,1.65"));
    lab.viewFile=TownWorldLightLabEnvironment(L"PIRATEDX_TOWN_WORLD_LIGHT_VIEW_FILE");
    UpdateTownWorldLightLabView();
    g_dynamicObjects.clear(); g_playerShadowObjects.clear();g_waterObjects.clear();lab.enabled=true;
}
inline void AddTownWorldLightLabObjects()
{
    // The inspection scene is immutable; submit the same object set each frame.
    if(g_dynamicObjects.empty())g_dynamicObjects=g_townWorldLightLab.objects;
}

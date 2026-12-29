#pragma once
#include "rendering/town/pirate_render_town_notice_raster_cpu.h"

// Ink is a tiny alpha-cutout surface above each paper's flat content rectangle.
// Fonts are rasterized only when language or quest state changes, never per frame.
using TownNoticeAnchor=PirateRender::TownNoticeAnchorCpu;
struct TownNoticeRuntime
{
    std::vector<TownNoticeAnchor> anchors;
    std::vector<RenderMesh> meshes;
    std::array<int, 2 + kSideQuestCount * 5> key{};
    uint32_t worldSeed = 0;
    uint64_t anchorSignature=0,anchorModelSignature=0;
    std::shared_ptr<const PirateRender::TownNoticeInkSourceCpu> originalCpuInk;
};
inline TownNoticeRuntime g_townNotices;

struct TownNoticeInteraction
{
    int selected = 0;
    bool focused = false;
    int taking = -1;
    float takeStarted = 0;
};
inline TownNoticeInteraction g_townNoticeInteraction;

inline void TownNoticeLabCamera(XMFLOAT3& eye, XMFLOAT3& target)
{
    eye = TownLabEye(); target = TownLabTarget();
    if (g_townVisualLab.view != 3 || !g_townNoticeInteraction.focused || g_townNotices.anchors.empty()) return;
    const auto& a = g_townNotices.anchors[g_townNoticeInteraction.selected];
    target = {a.center.x*kTownPreviewScale, a.center.y*kTownPreviewScale+1, a.center.z*kTownPreviewScale};
    eye = {target.x-.62f*kTownPreviewScale, target.y, target.z};
}

inline int TownNoticeAtClientPoint(int x, int y)
{
    if (!g_townVisualLab.enabled || g_townVisualLab.view != 3 || g_townNotices.anchors.empty()) return -1;
    XMFLOAT3 eye, target; TownNoticeLabCamera(eye, target);
    const XMMATRIX view = XMMatrixLookAtLH(XMLoadFloat3(&eye),XMLoadFloat3(&target),XMVectorSet(0,1,0,0));
    const XMMATRIX projection = XMMatrixPerspectiveFovLH(XMConvertToRadians(72.0f),
        static_cast<float>(g_renderer.width)/g_renderer.height,.025f,100);
    const XMMATRIX building = XMMatrixScaling(kTownPreviewScale,kTownPreviewScale,kTownPreviewScale)*XMMatrixTranslation(0,1,0);
    XMFLOAT3 nearPoint, farPoint;
    XMStoreFloat3(&nearPoint, XMVector3Unproject(XMVectorSet(static_cast<float>(x),static_cast<float>(y),0,1),
        0,0,static_cast<float>(g_renderer.width),static_cast<float>(g_renderer.height),0,1,projection,view,building));
    XMStoreFloat3(&farPoint, XMVector3Unproject(XMVectorSet(static_cast<float>(x),static_cast<float>(y),1,1),
        0,0,static_cast<float>(g_renderer.width),static_cast<float>(g_renderer.height),0,1,projection,view,building));
    const float dx = farPoint.x-nearPoint.x;
    if (std::fabs(dx)<.00001f) return -1;
    for (int i=0;i<8;++i)
    {
        const auto& a=g_townNotices.anchors[i];
        const float t=(a.center.x-nearPoint.x)/dx;
        if (t<0) continue;
        const XMFLOAT3 delta{0,nearPoint.y+(farPoint.y-nearPoint.y)*t-a.center.y,
            nearPoint.z+(farPoint.z-nearPoint.z)*t-a.center.z};
        const float r=delta.y*a.right.y+delta.z*a.right.z, u=delta.y*a.up.y+delta.z*a.up.z;
        if (std::fabs(r)<a.width/.64f*.5f && std::fabs(u)<a.height/.52f*.5f) return i;
    }
    return -1;
}

inline bool TownNoticeAvailable(int index)
{
    return index == 0 ? g_game.firstContract.phase == FirstContractPhase::Offered :
        (index > 0 && index <= kSideQuestCount &&
            g_game.questBoard.sideQuests[index-1].status == SideQuestStatus::Available);
}

inline int TownNoticePartIndex(const RenderMesh& mesh)
{
    if (!mesh.authoredSurface) return -1;
    return PirateRender::TownNoticePartIndexCpu(mesh.authoredSurface->sourceName);
}

inline PirateRender::GoldenwakeNoticeFrameState CaptureTownNoticeMotionCpu()
{
    PirateRender::GoldenwakeNoticeFrameState state;
    state.captured=true;
    for(int i=0;i<8;++i)state.available[std::size_t(i)]=TownNoticeAvailable(i);
    state.gameTimeSeconds=g_game.timeSeconds;state.takingSlot=g_townNoticeInteraction.taking;
    state.takingStartedSeconds=g_townNoticeInteraction.takeStarted;
    state.noticeVisualLabView=g_townVisualLab.enabled && g_townVisualLab.view==3;
    state.selectedSlot=g_townNoticeInteraction.selected;
    return state;
}

inline bool TownNoticePartWorld(int index, const XMMATRIX& building, XMMATRIX& result)
{
    return PirateRender::TownNoticePartWorldCpu(CaptureTownNoticeMotionCpu(),index,building,result);
}

inline std::wstring TownNoticeText(const char* text)
{
    if (const wchar_t* translated = LocalizedText(text)) return translated;
    const int size = MultiByteToWideChar(CP_UTF8, 0, text, -1, nullptr, 0);
    if (size <= 1) return {};
    std::wstring result(size, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text, -1, result.data(), size);
    result.pop_back();
    return result;
}

using TownNoticeCopy=PirateRender::TownNoticeCopyCpu;
inline TownNoticeCopy TownNoticeCopyFor(int index)
{
    TownNoticeCopy copy;
    if (index == 7)
    {
        copy.title = TownNoticeText("PORT INFORMATION");
        copy.objective = TownNoticeText("TAKE A NOTICE TO ACCEPT A CONTRACT. FOLLOW ITS MARKER ON YOUR CHART.");
        copy.destination = TownNoticeText("GOLDENWAKE HARBOR PLAZA");
        copy.status = TownNoticeText("PORT INFORMATION");
        return copy;
    }
    const char* title = "FIRST CONTRACT";
    const char* objective = "CLEAR THE GULLHOOK BANDIT CAMP AND RETURN THEIR TOKEN TO MARA.";
    const char* target = "GULLHOOK ISLE";
    const char* status = g_game.firstContract.phase == FirstContractPhase::Completed ? "COMPLETED" :
        (g_game.firstContract.phase == FirstContractPhase::Offered ? "QUEST AVAILABLE" : "QUEST ACTIVE");
    int gold = 180, xp = 80;
    if (index > 0)
    {
        const SideQuestId id = static_cast<SideQuestId>(index - 1);
        const auto& definition = SideQuestDef(id);
        const auto& runtime = g_game.questBoard.sideQuests[index - 1];
        title = definition.title;
        objective = definition.objective;
        status = SideQuestStatusName(runtime.status);
        const int island = IslandIndexAtGrid(runtime.targetGridX, runtime.targetGridZ);
        target = island >= 0 ? IslandDisplayName(g_game.islands[island]) : "UNKNOWN WATERS";
        const int bonus = (id == SideQuestId::TownCourier || id == SideQuestId::PriorityCourier)
            ? std::max(0, runtime.stars - 1) * 45 : 0;
        gold = definition.rewardGold + bonus;
        xp = definition.rewardExperience + bonus / 2;
    }
    copy.title = TownNoticeText(title);
    copy.objective = TownNoticeText(objective);
    copy.destination = TownNoticeText(target);
    copy.status = TownNoticeText(status);
    wchar_t reward[96]{};
    const std::wstring format = TownNoticeText("%d GOLD / %d XP");
    swprintf_s(reward, format.c_str(), gold, xp);
    copy.reward = reward;
    return copy;
}

inline ComPtr<ID3D11ShaderResourceView> MakeTownNoticeInk(const PirateRender::TownNoticeRgbaCpu& ink)
{
    constexpr int size=512;
    if(ink.pixels.size()!=size*size*4 || !ink.requiresSrgbMipGeneration)
        throw std::runtime_error("Incomplete original town ink texture");
    const auto& rgba=ink.pixels;
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = desc.Height = size;
    desc.ArraySize = 1; desc.MipLevels = 0;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    desc.SampleDesc.Count = 1; desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
    desc.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
    ComPtr<ID3D11Texture2D> texture;
    ComPtr<ID3D11ShaderResourceView> view;
    ThrowIfFailed(g_renderer.device->CreateTexture2D(&desc, nullptr, &texture), "Town notice texture failed");
    g_renderer.context->UpdateSubresource(texture.Get(), 0, nullptr, rgba.data(), size * 4, 0);
    ThrowIfFailed(g_renderer.device->CreateShaderResourceView(texture.Get(), nullptr, &view), "Town notice view failed");
    g_renderer.context->GenerateMips(view.Get());
    return view;
}

inline std::array<int,32> TownNoticeOriginalCacheKeyCpu()
{
    static_assert(kSideQuestCount==6);
    std::array<int,32> key{};
    key[0]=static_cast<int>(g_gameLanguage);key[1]=static_cast<int>(g_game.firstContract.phase);
    for(int i=0;i<kSideQuestCount;++i) {
        const auto& q=g_game.questBoard.sideQuests[i];
        key[2+i*5]=static_cast<int>(q.status);key[3+i*5]=q.progress;key[4+i*5]=q.stars;
        key[5+i*5]=q.targetGridX;key[6+i*5]=q.targetGridZ;
    }
    return key;
}

inline const std::vector<TownNoticeAnchor>& EnsureTownNoticeOriginalAnchorsCpu()
{
    if(g_townNotices.anchors.empty()) {
        pirate::town::Reader reader(TownAssetResourcePath(L".ptnotice"));
        reader.header("PTNOTE01");
        if(reader.count(8)!=8 || reader.scalar<uint64_t>()!=g_townLighting.sourceSignature)
            throw std::runtime_error("Town notice anchors do not match the current model");
        std::vector<TownNoticeAnchor> anchors;
        for(int i=0;i<8;++i) {
            float v[11];for(auto& value:v){value=reader.scalar<float>();pirate::town::RequireFinite(value);}
            if(v[9]<=0 || v[10]<=0)throw std::runtime_error("Invalid notice rectangle");
            anchors.push_back({{v[0],v[1],v[2]},{v[3],v[4],v[5]},{v[6],v[7],v[8]},v[9],v[10]});
        }
        reader.finish();
        PirateRender::TownNoticeDetailCpu::Hash anchorHash;
        const auto& bytes=reader.sourceBytes();anchorHash.Bytes(bytes.data(),bytes.size());
        g_townNotices.anchorSignature=anchorHash.value?anchorHash.value:1;
        g_townNotices.anchorModelSignature=g_townLighting.sourceSignature;
        g_townNotices.anchors=std::move(anchors);
    }
    if(g_townNotices.anchors.size()!=8 || !g_townNotices.anchorSignature ||
        g_townNotices.anchorModelSignature!=g_townLighting.sourceSignature)
        throw std::runtime_error("Retained town notice anchors belong to another model");
    return g_townNotices.anchors;
}

inline std::shared_ptr<const PirateRender::TownNoticeInkSourceCpu> EnsureTownNoticeOriginalInkCpu()
{
    const auto key=TownNoticeOriginalCacheKeyCpu();
    const auto& current=g_townNotices.originalCpuInk;
    if(current && current->key==key && current->worldSeed==g_game.worldSeed &&
        current->modelSignature==g_townLighting.sourceSignature)return current;
    EnsureTownNoticeOriginalAnchorsCpu();
    auto source=std::make_shared<PirateRender::TownNoticeInkSourceCpu>();
    source->worldSeed=g_game.worldSeed;source->key=key;
    source->modelSignature=g_townLighting.sourceSignature;source->anchorSignature=g_townNotices.anchorSignature;
    const wchar_t* face=g_gameLanguage==GameLanguage::English?L"Palatino Linotype":
        (g_gameLanguage==GameLanguage::Japanese?L"Yu Mincho":L"SimSun");
    for(std::size_t i=0;i<8;++i) {
        source->anchors[i]=g_townNotices.anchors[i];
        source->copies[i]=TownNoticeCopyFor(int(i));
        source->meshes[i]=PirateRender::BuildTownNoticeInkMeshCpu(source->anchors[i]);
        source->textures[i]=PirateRender::RasterizeTownNoticeInkCpu(source->copies[i],face);
    }
    source->contentHash=PirateRender::TownNoticeInkSignatureCpu(*source);
    g_townNotices.originalCpuInk=std::move(source);return g_townNotices.originalCpuInk;
}

inline void UpdateTownNoticeMeshes()
{
    const auto key=TownNoticeOriginalCacheKeyCpu();
    if(!g_townNotices.meshes.empty() && key==g_townNotices.key && g_townNotices.worldSeed==g_game.worldSeed)return;
    const auto source=EnsureTownNoticeOriginalInkCpu();
    std::vector<RenderMesh> meshes;
    for(std::size_t i=0;i<8;++i) {
        const auto& original=source->meshes[i];
        CpuMesh cpu;cpu.vertices=original.vertices;cpu.indices=original.indices;
        RenderMesh mesh=CreateRenderMesh(std::move(cpu));
        if(std::memcmp(&mesh.localBoundsCenter,&original.bounds.center,sizeof(mesh.localBoundsCenter)) ||
            mesh.localBoundsRadius!=original.bounds.radius || mesh.localBoundsMinY!=original.bounds.minY ||
            mesh.localBoundsMaxY!=original.bounds.maxY)
            throw std::runtime_error("Town ink differs from its original CPU sphere");
        auto surface=std::make_shared<AuthoredMeshSurface>();
        surface->textures[0]=MakeTownNoticeInk(source->textures[i]);
        surface->physicalLighting=true;surface->surface={1,0,0,.18f};
        surface->emission={0,0,0,1}; // Still included in Prepare, excluded from shadow draw.
        D3D11_BUFFER_DESC desc{};desc.ByteWidth=sizeof(original.basis);desc.Usage=D3D11_USAGE_IMMUTABLE;
        desc.BindFlags=D3D11_BIND_VERTEX_BUFFER;
        D3D11_SUBRESOURCE_DATA data{};data.pSysMem=original.basis.data();
        ThrowIfFailed(g_renderer.device->CreateBuffer(&desc,&data,&surface->normalTangentBuffer),"Town ink basis failed");
        mesh.authoredSurface=std::move(surface);meshes.push_back(std::move(mesh));
    }
    g_townNotices.meshes=std::move(meshes);g_townNotices.key=key;g_townNotices.worldSeed=g_game.worldSeed;
}

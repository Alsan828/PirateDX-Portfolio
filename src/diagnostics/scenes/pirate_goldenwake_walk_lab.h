#pragma once

// GI-2A opt-in inspection scene. Uses the current actor capsule and exported
// visible triangles for support. No overworld, narrative, ship or save updates.
struct GoldenwakeWalkCheckpoint { std::string name; XMFLOAT3 feet{}; };
struct GoldenwakeWalkLab
{
    bool enabled = false;
    std::vector<RenderMesh> meshes;
    std::vector<GoldenwakeWalkCheckpoint> checkpoints;
    size_t checkpoint = 0;
    XMFLOAT3 feet{};
    const char* movement = "READY";
};
inline GoldenwakeWalkLab g_goldenwakeWalkLab;
inline bool GoldenwakeLabClearCapsule(const XMFLOAT3& p);

inline bool GoldenwakeLabSupport(const XMFLOAT3& feet, float maxY, float& height)
{
    const float offset = kCaptainCapsuleRadius * .58f;
    const XMFLOAT3 offsets[] = {{0,0,0},{offset,0,0},{-offset,0,0},{0,0,offset},{0,0,-offset}};
    int hits = 0;
    float low = 1e20f, high = -1e20f;
    bool centre = false;
    for (size_t i = 0; i < std::size(offsets); ++i)
    {
        XMFLOAT3 p{feet.x + offsets[i].x, feet.y, feet.z + offsets[i].z};
        // Collider box tops must not invent support absent from the mesh.
        const auto query = QueryIslandSurfaceDown(p, .001f, maxY,
            IslandSurfaceQueryMask::Walkable, 0, false);
        if (!query.hit.hit) continue;
        ++hits;
        low = std::min(low, query.hit.position.y);
        high = std::max(high, query.hit.position.y);
        if (i == 0) { centre = true; height = query.hit.position.y; }
    }
    return centre && hits >= 3 && high-low <= kWorldIslandMaxFootHeightDelta;
}

inline void GoldenwakeLabCheckpoint(size_t index)
{
    if (g_goldenwakeWalkLab.checkpoints.empty()) return;
    index %= g_goldenwakeWalkLab.checkpoints.size();
    const auto& point = g_goldenwakeWalkLab.checkpoints[index];
    float height = point.feet.y;
    if (!GoldenwakeLabSupport(point.feet, point.feet.y + .15f, height) || std::abs(height-point.feet.y) > .6f)
    {
        g_goldenwakeWalkLab.movement = "CHECKPOINT HAS NO SUPPORT";
        return;
    }
    if (!GoldenwakeLabClearCapsule({point.feet.x,height,point.feet.z}))
    {
        g_goldenwakeWalkLab.movement = "CHECKPOINT BLOCKED";
        return;
    }
    g_goldenwakeWalkLab.checkpoint = index;
    g_goldenwakeWalkLab.feet = {point.feet.x,height,point.feet.z};
    g_game.camera.yaw = point.name.rfind("P_",0) == 0 ? XM_PIDIV2 : 0;
    g_game.camera.pitch = 0;
    g_goldenwakeWalkLab.movement = "READY";
}

inline void InitializeGoldenwakeWalkLab()
{
    pirate::town::Reader reader(std::filesystem::u8path(ResolveCubeRigAssetPath(
        "assets/models/town_kit/goldenwake_island_rebuild/walk_lab/goldenwake_walk.gwalk")));
    reader.header("GWALK001");
    const uint32_t meshes = reader.count(4096), triangles = reader.count(2000000);
    const uint32_t boxes = reader.count(20000), points = reader.count(128);
    if (!meshes || !triangles || !points) throw std::runtime_error("Empty Goldenwake walk bundle");
    auto scalar = [&]() { const float v = reader.scalar<float>(); pirate::town::RequireFinite(v); return v; };
    auto xyz = [&]() -> XMFLOAT3 { const float x=scalar(), y=scalar(), z=scalar(); return {x,y,z}; };
    const XMFLOAT3 tavernPosition = xyz();
    const float tavernYaw = scalar(), tavernScale = scalar();
    const uint64_t tavernSignature = reader.scalar<uint64_t>();
    if (std::abs(tavernScale-kTownPreviewScale) > .00001f)
        throw std::runtime_error("Goldenwake and tavern scale mismatch; re-export approved bundle");
    GoldenwakeWalkLab pending;
    pending.meshes.reserve(meshes);
    for (uint32_t i=0; i<meshes; ++i)
    {
        reader.string();
        const uint32_t count = reader.count(65535);
        if (!count || count%3) throw std::runtime_error("Invalid Goldenwake triangle chunk");
        CpuMesh cpu; cpu.vertices.reserve(count); cpu.indices.reserve(count);
        for (uint32_t j=0; j<count; ++j)
        {
            Vertex v{}; v.position=xyz();
            const float r=scalar(), g=scalar(), b=scalar(); v.color={r,g,b,1};
            cpu.vertices.push_back(v); cpu.indices.push_back(static_cast<uint16_t>(j));
        }
        pending.meshes.push_back(CreateRenderMesh(std::move(cpu)));
    }
    ClearSceneCollision();
    g_sceneTerrainTriangles.reserve(triangles);
    for (uint32_t i=0; i<triangles; ++i)
    {
        const XMFLOAT3 a=xyz(), b=xyz(), c=xyz();
        AddSceneTerrainTriangle(a,b,c);
    }
    for (uint32_t i=0; i<boxes; ++i)
    {
        reader.string(); const XMFLOAT3 lo=xyz(), hi=xyz();
        if (lo.x>=hi.x || lo.y>=hi.y || lo.z>=hi.z) throw std::runtime_error("Invalid Goldenwake solid bounds");
        AddSceneBoxCollider({(lo.x+hi.x)*.5f,(lo.y+hi.y)*.5f,(lo.z+hi.z)*.5f},
            (hi.x-lo.x)*.5f,(hi.z-lo.z)*.5f,0,false,-1,(hi.y-lo.y)*.5f,true);
    }
    for (uint32_t i=0; i<points; ++i)
    {
        GoldenwakeWalkCheckpoint p; p.name=reader.string(); p.feet=xyz();
        pending.checkpoints.push_back(std::move(p));
    }
    reader.finish();
    // Keep the approved textured tavern and its existing fire/lighting bundle.
    // Everything else has its scale already baked into GWALK001 coordinates.
    g_townPreview.worldInstance=false;
    g_townPreview.enabled=false;
    ToggleTownAssetPreview();
    if (!g_townPreview.enabled) throw std::runtime_error("Goldenwake lab could not load approved tavern");
    if (g_townLighting.sourceSignature!=tavernSignature)
        throw std::runtime_error("Goldenwake collision and tavern visual revisions differ; re-export walk bundle");
    g_townPreview.position=g_townLighting.position=tavernPosition;
    g_townPreview.yaw=g_townLighting.yaw=tavernYaw;
    pending.enabled=true;
    g_goldenwakeWalkLab=std::move(pending);
    g_townVisualLab.enabled=true; // Existing hard save guards and isolated rendering.
    g_townVisualLab.night=false;
    GoldenwakeLabCheckpoint(0);
    if (std::string(g_goldenwakeWalkLab.movement)!="READY")
        throw std::runtime_error("Goldenwake initial checkpoint is not walkable");
}

inline void GoldenwakeLabCamera(XMFLOAT3& eye, XMFLOAT3& target)
{
    eye=g_goldenwakeWalkLab.feet;
    eye.y += 1.65f*kTownPreviewScale;
    const float yaw=g_game.camera.yaw, pitch=g_game.camera.pitch;
    target={eye.x+std::sin(yaw)*std::cos(pitch),eye.y+std::sin(pitch),eye.z+std::cos(yaw)*std::cos(pitch)};
}

inline bool GoldenwakeLabClearCapsule(const XMFLOAT3& p)
{
    for (const SceneCollider& box : g_sceneColliders)
    {
        if (!box.blocksActors || box.trigger) continue;
        if (p.y >= box.centerY+box.halfY-.025f || p.y+kCaptainCapsuleHeight <= box.centerY-box.halfY) continue;
        if (SceneBoxCapsuleOverlapXZ(box,p,kCaptainCapsuleRadius,nullptr)) return false;
    }
    return true;
}

inline void UpdateGoldenwakeWalkLab(float dt)
{
    if (GetActiveWindow()!=g_renderer.hwnd) return;
    g_game.camera.yaw += ((g_game.keys[VK_RIGHT]?1.f:0.f)-(g_game.keys[VK_LEFT]?1.f:0.f))*dt*1.5f;
    g_game.camera.pitch=std::clamp(g_game.camera.pitch+
        ((g_game.keys[VK_UP]?1.f:0.f)-(g_game.keys[VK_DOWN]?1.f:0.f))*dt,-kCameraPitchLimit,kCameraPitchLimit);
    float forward=(g_game.keys['W']?1.f:0.f)-(g_game.keys['S']?1.f:0.f);
    float right=(g_game.keys['D']?1.f:0.f)-(g_game.keys['A']?1.f:0.f);
    const float length=std::sqrt(forward*forward+right*right);
    if (length > 0)
    {
        const float speed=g_game.keys[VK_SHIFT]?1.7f:.9f;
        forward*=speed*dt/length; right*=speed*dt/length;
        const float yaw=g_game.camera.yaw;
        const float dx=std::sin(yaw)*forward+std::cos(yaw)*right;
        const float dz=std::cos(yaw)*forward-std::sin(yaw)*right;
        const int steps=std::max(1,static_cast<int>(std::ceil(std::sqrt(dx*dx+dz*dz)/.05f)));
        for (int i=0; i<steps; ++i)
        {
            const XMFLOAT3 old=g_goldenwakeWalkLab.feet;
            auto attempt=[&](float x,float z)
            {
                XMFLOAT3 p{old.x+x,old.y,old.z+z};float height=old.y;
                if (!GoldenwakeLabSupport(p,old.y+.10f,height) || height<old.y-.20f || height<.02f) return false;
                p.y=height;
                if (!GoldenwakeLabClearCapsule(p)) return false;
                g_goldenwakeWalkLab.feet=p;return true;
            };
            const float x=dx/steps,z=dz/steps;
            const bool moved=attempt(x,z) || (std::abs(x)>.000001f && attempt(x,0)) || (std::abs(z)>.000001f && attempt(0,z));
            g_goldenwakeWalkLab.movement=moved?"WALKING":"BLOCKED / EDGE / STEP";
        }
    }
    g_game.captainPosition=g_goldenwakeWalkLab.feet;
    g_game.captainYaw=g_game.camera.yaw;
    XMFLOAT3 target;GoldenwakeLabCamera(g_game.camera.position,target);
}

inline void AddGoldenwakeWalkLabObjects()
{
    for (const RenderMesh& mesh : g_goldenwakeWalkLab.meshes)
    {
        Object object;object.mesh=mesh;g_dynamicObjects.push_back(std::move(object));
    }
}

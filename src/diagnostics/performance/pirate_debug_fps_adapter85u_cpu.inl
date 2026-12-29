// Actual game TU only, after actual DrawAdoptedOptimizationStatus and its original namespace includes.
struct OriginalDebugFpsGameFunctions85uCpu final
{
    using IslandType=Island;using WorldIslandType=WorldIslandInstance;using IslandSizeType=IslandSizeKind;
    using DebugGpuTimingType=DebugGpuPassTiming;using GpuPassType=OceanGpuPass;
    const auto& CurrentState() const {return g_game;}
    const auto& CurrentRendererMetrics() const {return g_renderer;}
    const auto& WorldIslands() const {return g_worldIslandInstances;}
    const auto& IslandBaselines() const {return kIslandBaselineSamples;}
    const auto& GoldenwakeWorld() const {return g_goldenwakeWorld;}
    const auto& NavalPerformance() const {return g_navalPerformance;}
    auto Typography()const{return g_hudTypographyTheme;}
    auto DefaultTypography()const{return HudTypographyTheme::Default;}
    auto OceanQualityLow()const{return kOceanQualityLow;}
    auto OceanQualityMedium()const{return kOceanQualityMedium;}
    auto OceanQualityHigh()const{return kOceanQualityHigh;}
    auto RenderWidth()const{return kRenderWidth;}auto RenderHeight()const{return kRenderHeight;}
    auto IslandBaselineSampleIndex(int x,int z)const{return ::IslandBaselineSampleIndex(x,z);}
    auto IslandPrefabName(IslandPrefabKind k)const{return ::IslandPrefabName(k);}
    auto IslandEcosystemName(IslandEcosystem k)const{return ::IslandEcosystemName(k);}
    auto BuildIslandTraversalLayout(const Island& i)const{return ::BuildIslandTraversalLayout(i);}
    auto WaterOccludedPixelHudStatus()const{return ::WaterOccludedPixelHudStatus();}
    auto TownSeaViewGoldenwakeOptimizationScope()const{return ::TownSeaViewGoldenwakeOptimizationScope();}
    auto TownReflectionEarlyDepthActive()const{return ::TownReflectionEarlyDepthActive();}
    auto GoldenwakeIndexReuseRequested()const{return ::GoldenwakeIndexReuseRequested();}
    auto IsShipBattleActive()const{return ::IsShipBattleActive();}
    auto TownWaterQualityName(int q)const{return TownWaterQuality::Name(q);}
    auto TownWaterActiveQuality()const{return TownWaterQuality::ActiveQuality();}
    struct TownBakedLightingView {
        auto Hud()const{return TownBakedLighting::Hud();}
        const decltype(TownBakedLighting::chartCount)& chartCount;
        const decltype(TownBakedLighting::textureBytes)& textureBytes;
    };
    TownBakedLightingView TownBakedLightingMetrics()const{return {TownBakedLighting::chartCount,TownBakedLighting::textureBytes};}
    struct ShipWakeRenderView {
        const decltype(ShipWakeRender::resources)& resources;
    };
    ShipWakeRenderView ShipWakeRenderMetrics()const{return {ShipWakeRender::resources};}
    struct TownStaticVertexView {
        const decltype(TownStaticVertex::draws)& draws;
        const decltype(TownStaticVertex::enabled)& enabled;
    };
    TownStaticVertexView TownStaticVertexMetrics()const{return {TownStaticVertex::draws, TownStaticVertex::enabled};}
    struct TownGwalkStaticVertexView {
        const decltype(TownGwalkStaticVertex::counts)& counts;
        const decltype(TownGwalkStaticVertex::enabled)& enabled;
    };
    TownGwalkStaticVertexView TownGwalkStaticVertexMetrics()const{return {TownGwalkStaticVertex::counts, TownGwalkStaticVertex::enabled};}
    struct TownCompactVertexView {
        const decltype(TownCompactVertex::counts)& counts;
        const decltype(TownCompactVertex::enabled)& enabled;
        const decltype(TownCompactVertex::loads)& loads;
        const decltype(TownCompactVertex::reason)& reason;
    };
    TownCompactVertexView TownCompactVertexMetrics()const{return {TownCompactVertex::counts, TownCompactVertex::enabled, TownCompactVertex::loads, TownCompactVertex::reason};}
    struct ReflectionBudgetView {
        const decltype(ReflectionBudget::active)& active;
        const decltype(ReflectionBudget::requested)& requested;
        const decltype(ReflectionBudget::assetsLoaded)& assetsLoaded;
        const decltype(ReflectionBudget::assetsFailed)& assetsFailed;
        const decltype(ReflectionBudget::fallbacks)& fallbacks;
    };
    ReflectionBudgetView ReflectionBudgetMetrics()const{return {ReflectionBudget::active,ReflectionBudget::requested,ReflectionBudget::assetsLoaded,ReflectionBudget::assetsFailed,ReflectionBudget::fallbacks};}
    struct TownHlodView {
        const decltype(TownHlod::counts)& counts;
        const decltype(TownHlod::mergeActive)& mergeActive;
        const decltype(TownHlod::shadowClipCulled)& shadowClipCulled;
        const decltype(TownHlod::failed)& failed;
        const decltype(TownHlod::farFailed)& farFailed;
        const decltype(TownHlod::mergeFailures)& mergeFailures;
    };
    TownHlodView TownHlodMetrics()const{return {TownHlod::counts,TownHlod::mergeActive,TownHlod::shadowClipCulled,TownHlod::failed,TownHlod::farFailed,TownHlod::mergeFailures};}
    struct ShipLadderGpuView {
        const decltype(ShipLadderGpu::requested)& requested;
        const decltype(ShipLadderGpu::totalCpuMs)& totalCpuMs;
        const decltype(ShipLadderGpu::verticesUpdated)& verticesUpdated;
    };
    ShipLadderGpuView ShipLadderGpuMetrics()const{return {ShipLadderGpu::requested,ShipLadderGpu::totalCpuMs,ShipLadderGpu::verticesUpdated};}
};
struct OriginalDebugFpsDrawDx11Cpu85u final
{
    const RenderMesh& Mesh(PirateRender::OriginalDebugFpsPalette85uCpu p)const
    {
        using P=PirateRender::OriginalDebugFpsPalette85uCpu;
        switch(p){case P::Dark:return g_hudDarkMesh;case P::Gold:return g_hudGoldMesh;
            case P::Crew:return g_hudCrewMesh;case P::Reload:return g_hudReloadMesh;case P::Enemy:return g_hudEnemyMesh;}
        throw std::runtime_error("Original FPS85u DX11 palette invalid.");
    }
    void SetBatchActive(bool active)const{g_debugFpsQuadBatch.active=active;}
    void Flush()const{g_debugFpsQuadBatch.Flush();}
    void DrawHudQuad(PirateRender::OriginalDebugFpsPalette85uCpu p,float x,float y,float w,float h)const
    {::DrawHudQuad(Mesh(p),x,y,w,h);}
    void DrawHudText(float x,float y,const char* text,float size,PirateRender::OriginalDebugFpsPalette85uCpu p)const
    {::DrawHudText(x,y,text,size,Mesh(p));}
};


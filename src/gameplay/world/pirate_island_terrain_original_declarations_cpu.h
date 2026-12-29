#pragma once
// Declarations occur before the ORIGINAL wrappers; definitions after all real types.
struct IslandGenerationProfile;
struct IslandCoastSample;
inline float GoldenwakeCoastRadius(float angle);
inline float GoldenwakeLocalHeightAt(float x,float z);
inline bool IslandOmittedForOceanInspection(const Island& island);
struct IslandTerrainDefaultSourcesCpu
{
    float TownEditorTemplateChoice() const {return ::TownEditorTemplateChoice();}
    float TownEditorHeightScale() const {return ::TownEditorHeightScale();}
    float TownEditorRoadScale() const {return ::TownEditorRoadScale();}
    float TownEditorPlazaScale() const {return ::TownEditorPlazaScale();}
    float TownEditorShopSpreadScale() const {return ::TownEditorShopSpreadScale();}
    float TownEditorChestDistanceScale() const {return ::TownEditorChestDistanceScale();}
    float WildEditorHeightScale() const {return ::WildEditorHeightScale();}
    float GoldenwakeCoastRadius(float angle) const {return ::GoldenwakeCoastRadius(angle);}
    float GoldenwakeLocalHeightAt(float x,float z) const {return ::GoldenwakeLocalHeightAt(x,z);}
    SceneKind Scene() const {return g_game.scene;}
    const std::vector<Island>& Rows() const {return g_game.islands;}
    bool Omitted(const Island& island) const {return ::IslandOmittedForOceanInspection(island);}
};
template<class Sources>
IslandPrefabKind TownPrefabForSeedOriginalTerrainCpu(const Sources& sources, uint32_t seed, TownSize size);
template<class Sources, class TerrainIsland>
IslandPrefabKind ResolvedTownPrefabKindOriginalTerrainCpu(const Sources& sources, const TerrainIsland& island);
template<class Sources, class TerrainIsland>
float TownLayoutScaleForIslandOriginalTerrainCpu(const Sources& sources, const TerrainIsland& island);
template<class Sources>
void ScaleTownLayoutOriginalTerrainCpu(const Sources& sources, IslandTownLayout& layout, float scale);
template<class Sources, class TerrainIsland>
IslandTownLayout MakeTownLayoutOriginalTerrainCpu(const Sources& sources, const TerrainIsland& island);
template<class Sources, class TerrainIsland>
float TownPathMaskAtLocalOriginalTerrainCpu(const Sources& sources, const TerrainIsland& island, float localX, float localZ);
template<class Sources, class TerrainIsland>
float TownShopFoundationMaskAtLocalOriginalTerrainCpu(const Sources& sources, const TerrainIsland& island, float localX, float localZ);
template<class Sources, class TerrainIsland>
float IslandHeightAmplitudeOriginalTerrainCpu(const Sources& sources, const TerrainIsland& island);
template<class Sources, class TerrainIsland>
IslandGenerationProfile BuildIslandGenerationProfileOriginalTerrainCpu(const Sources& sources, const TerrainIsland& island);
template<class Sources, class TerrainIsland>
float IslandTerrainOutlineAtAngleOriginalTerrainCpu(const Sources& sources, const TerrainIsland& island, float angle);
template<class Sources, class TerrainIsland>
IslandCoastSample SampleIslandCoastAtAngleOriginalTerrainCpu(const Sources& sources, const TerrainIsland& island, float angle);
template<class Sources, class TerrainIsland>
float HomePortMovementTestSlopeLiftOriginalTerrainCpu(const Sources& sources, const TerrainIsland& island, float localX, float localZ);
template<class Sources, class TerrainIsland>
float IslandLocalHeightAtOriginalTerrainCpu(const Sources& sources, const TerrainIsland& island, float localX, float localZ);
template<class Sources, class TerrainIsland>
float IslandWorldHeightAtOriginalTerrainCpu(const Sources& sources, const TerrainIsland& island, float worldX, float worldZ);
template<class Sources>
inline float WorldIslandWetAtOriginalTerrainCpu(const Sources& sources, XMFLOAT2 p);

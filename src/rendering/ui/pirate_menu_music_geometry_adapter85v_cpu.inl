// Proposed common geometry adapter, after the complete original CpuMesh,
// AddDiscRing and Color definitions. Include only the separate CPU disc recipe
// at this early point, NOT the drawing header's shop/HUD include closure.
// Never calls project producers in a check.
struct OriginalMenuMusicGeometry85vCpu
{
    XMFLOAT3 Color(float r,float g,float b) const { return ::Color(r,g,b); }
    void AddDiscRing(CpuMesh& mesh,float innerRadius,float outerRadius,
        const XMFLOAT3& innerColor,float innerAlpha,const XMFLOAT3& outerColor,
        float outerAlpha,int segments) const
    { ::AddDiscRing(mesh,innerRadius,outerRadius,innerColor,innerAlpha,outerColor,outerAlpha,segments); }
};

// Proposed replacement of ONLY the original three-ring block in
// BuildMenuSceneAssets. The original real DX11 publication happens once:
// OriginalMenuMusicGeometry85vCpu geometry;
// g_menuMusicDiscMesh = CreateRenderMesh(
//     PirateRender::BuildOriginalMenuMusicDisc85vCpu<CpuMesh>(geometry));
//
// Native startup must independently PrepareRenderMeshCpu of this same recipe,
// retain its actual DEFAULT/UPLOAD pair and real queue/fence until completion.
// The presence of this adapter is not completed startup or visible input.

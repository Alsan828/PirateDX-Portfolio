#include "resources/props/generated/pirate_weapon_palette.generated.h"
#include "pirate_render_mesh_upload_dx11.h"
#include "pirate_render_mesh_cpu_bounds.h"
#include "pirate_render_dynamic_vertices_dx11.h"
#include "rendering/scene/pirate_render_world_sea_mesh_source.h"
#include "rendering/effects/pirate_render_weapon_trail_mesh_cpu.h"
#include "rendering/effects/pirate_render_weapon_lightning_mesh_cpu.h"

void ThrowIfFailed(HRESULT hr, const char* message)
{
    if (FAILED(hr))
    {
        throw std::runtime_error(message);
    }
}

void AddQuad(CpuMesh& mesh, const XMFLOAT3& a, const XMFLOAT3& b, const XMFLOAT3& c, const XMFLOAT3& d, const XMFLOAT3& color, float alpha = 1.0f)
{
    const uint16_t base = static_cast<uint16_t>(mesh.vertices.size());
    const XMFLOAT4 color4{color.x, color.y, color.z, alpha};
    mesh.vertices.push_back({a, color4});
    mesh.vertices.push_back({b, color4});
    mesh.vertices.push_back({c, color4});
    mesh.vertices.push_back({d, color4});
    mesh.indices.push_back(base + 0);
    mesh.indices.push_back(base + 1);
    mesh.indices.push_back(base + 2);
    mesh.indices.push_back(base + 0);
    mesh.indices.push_back(base + 2);
    mesh.indices.push_back(base + 3);
}

void AddUvQuad(CpuMesh& mesh, const XMFLOAT3& a, const XMFLOAT3& b, const XMFLOAT3& c, const XMFLOAT3& d, const XMFLOAT3& color, float alpha, const XMFLOAT2& uvMin, const XMFLOAT2& uvMax)
{
    const uint16_t base = static_cast<uint16_t>(mesh.vertices.size());
    const XMFLOAT4 color4{color.x, color.y, color.z, alpha};
    mesh.vertices.push_back({a, color4, {uvMin.x, uvMax.y}});
    mesh.vertices.push_back({b, color4, {uvMax.x, uvMax.y}});
    mesh.vertices.push_back({c, color4, {uvMax.x, uvMin.y}});
    mesh.vertices.push_back({d, color4, {uvMin.x, uvMin.y}});
    mesh.indices.push_back(base + 0);
    mesh.indices.push_back(base + 1);
    mesh.indices.push_back(base + 2);
    mesh.indices.push_back(base + 0);
    mesh.indices.push_back(base + 2);
    mesh.indices.push_back(base + 3);
}

void AddTriangle(CpuMesh& mesh, const XMFLOAT3& a, const XMFLOAT3& b, const XMFLOAT3& c, const XMFLOAT3& color, float alpha = 1.0f)
{
    const uint16_t base = static_cast<uint16_t>(mesh.vertices.size());
    const XMFLOAT4 color4{color.x, color.y, color.z, alpha};
    mesh.vertices.push_back({a, color4});
    mesh.vertices.push_back({b, color4});
    mesh.vertices.push_back({c, color4});
    mesh.indices.push_back(base + 0);
    mesh.indices.push_back(base + 1);
    mesh.indices.push_back(base + 2);
}

void AddSailPanel(
    CpuMesh& mesh,
    const XMFLOAT3& center,
    float halfWidth,
    float halfHeight,
    const XMFLOAT3& color,
    float alpha = 1.0f,
    int segmentsX = 18,
    int segmentsY = 14)
{
    segmentsX = std::max(2, segmentsX);
    segmentsY = std::max(2, segmentsY);
    const uint16_t base = static_cast<uint16_t>(mesh.vertices.size());
    const XMFLOAT2 sailFlag{1.0f, halfHeight};
    for (int y = 0; y <= segmentsY; ++y)
    {
        const float v = static_cast<float>(y) / static_cast<float>(segmentsY);
        const float yy = center.y + (v - 0.5f) * halfHeight * 2.0f;
        for (int x = 0; x <= segmentsX; ++x)
        {
            const float u = static_cast<float>(x) / static_cast<float>(segmentsX);
            const float xx = center.x + (u - 0.5f) * halfWidth * 2.0f;
            const float weave = ((x + y) & 1) == 0 ? 1.0f : 0.965f;
            const XMFLOAT4 color4{
                std::min(color.x * weave, 1.0f),
                std::min(color.y * weave, 1.0f),
                std::min(color.z * weave, 1.0f),
                alpha};
            mesh.vertices.push_back({{xx, yy, center.z}, color4, {u, v}, sailFlag});
        }
    }

    const int stride = segmentsX + 1;
    for (int y = 0; y < segmentsY; ++y)
    {
        for (int x = 0; x < segmentsX; ++x)
        {
            const uint16_t i0 = static_cast<uint16_t>(base + y * stride + x);
            const uint16_t i1 = static_cast<uint16_t>(i0 + 1);
            const uint16_t i2 = static_cast<uint16_t>(i0 + stride);
            const uint16_t i3 = static_cast<uint16_t>(i2 + 1);
            mesh.indices.push_back(i0);
            mesh.indices.push_back(i1);
            mesh.indices.push_back(i3);
            mesh.indices.push_back(i0);
            mesh.indices.push_back(i3);
            mesh.indices.push_back(i2);
            mesh.indices.push_back(i3);
            mesh.indices.push_back(i1);
            mesh.indices.push_back(i0);
            mesh.indices.push_back(i2);
            mesh.indices.push_back(i3);
            mesh.indices.push_back(i0);
        }
    }
}

void AddDiscRing(
    CpuMesh& mesh,
    float innerRadius,
    float outerRadius,
    const XMFLOAT3& innerColor,
    float innerAlpha,
    const XMFLOAT3& outerColor,
    float outerAlpha,
    int segments = 64)
{
    segments = std::max(8, segments);
    const uint16_t base = static_cast<uint16_t>(mesh.vertices.size());
    for (int i = 0; i <= segments; ++i)
    {
        const float angle = (static_cast<float>(i) / static_cast<float>(segments)) * XM_2PI;
        const float x = std::cos(angle);
        const float y = std::sin(angle);
        mesh.vertices.push_back({{x * innerRadius, y * innerRadius, 0.0f}, {innerColor.x, innerColor.y, innerColor.z, innerAlpha}});
        mesh.vertices.push_back({{x * outerRadius, y * outerRadius, 0.0f}, {outerColor.x, outerColor.y, outerColor.z, outerAlpha}});
    }

    for (int i = 0; i < segments; ++i)
    {
        const uint16_t innerA = static_cast<uint16_t>(base + i * 2);
        const uint16_t outerA = static_cast<uint16_t>(innerA + 1);
        const uint16_t innerB = static_cast<uint16_t>(base + (i + 1) * 2);
        const uint16_t outerB = static_cast<uint16_t>(innerB + 1);
        mesh.indices.push_back(innerA);
        mesh.indices.push_back(outerA);
        mesh.indices.push_back(outerB);
        mesh.indices.push_back(innerA);
        mesh.indices.push_back(outerB);
        mesh.indices.push_back(innerB);
    }
}

void AddEllipseRing(
    CpuMesh& mesh,
    const XMFLOAT3& center,
    const XMFLOAT2& innerRadius,
    const XMFLOAT2& outerRadius,
    const XMFLOAT3& innerColor,
    float innerAlpha,
    const XMFLOAT3& outerColor,
    float outerAlpha,
    int segments = 32)
{
    segments = std::max(8, segments);
    const uint16_t base = static_cast<uint16_t>(mesh.vertices.size());
    for (int i = 0; i <= segments; ++i)
    {
        const float angle = (static_cast<float>(i) / static_cast<float>(segments)) * XM_2PI;
        const float x = std::cos(angle);
        const float y = std::sin(angle);
        mesh.vertices.push_back({{center.x + x * innerRadius.x, center.y + y * innerRadius.y, center.z}, {innerColor.x, innerColor.y, innerColor.z, innerAlpha}});
        mesh.vertices.push_back({{center.x + x * outerRadius.x, center.y + y * outerRadius.y, center.z}, {outerColor.x, outerColor.y, outerColor.z, outerAlpha}});
    }

    for (int i = 0; i < segments; ++i)
    {
        const uint16_t innerA = static_cast<uint16_t>(base + i * 2);
        const uint16_t outerA = static_cast<uint16_t>(innerA + 1);
        const uint16_t innerB = static_cast<uint16_t>(base + (i + 1) * 2);
        const uint16_t outerB = static_cast<uint16_t>(innerB + 1);
        mesh.indices.push_back(innerA);
        mesh.indices.push_back(outerA);
        mesh.indices.push_back(outerB);
        mesh.indices.push_back(innerA);
        mesh.indices.push_back(outerB);
        mesh.indices.push_back(innerB);
    }
}

XMFLOAT3 TransformPrimitivePoint(const XMFLOAT3& local, const EditorPrimitive& primitive)
{
    const XMVECTOR point = XMLoadFloat3(&local);
    const XMMATRIX transform =
        XMMatrixScaling(primitive.half.x, primitive.half.y, primitive.half.z) *
        XMMatrixRotationRollPitchYaw(primitive.rotation.x, primitive.rotation.y, primitive.rotation.z) *
        XMMatrixTranslation(primitive.position.x, primitive.position.y, primitive.position.z);
    XMFLOAT3 result{};
    XMStoreFloat3(&result, XMVector3Transform(point, transform));
    return result;
}

void AddBox(
    CpuMesh& mesh,
    XMFLOAT3 center,
    XMFLOAT3 half,
    XMFLOAT3 color,
    float alpha = 1.0f,
    bool blocksActors = true,
    bool collisionEnabled = true,
    bool blocksShots = true,
    bool trigger = false)
{
    const bool hasCollision = collisionEnabled || blocksActors || blocksShots;
    if (hasCollision)
    {
        mesh.collisionBoxes.push_back({center, half, blocksActors, blocksShots, trigger});
    }
    EditorPrimitive primitive;
    primitive.shape = EditorPrimitiveShape::Box;
    primitive.position = center;
    primitive.half = half;
    primitive.color = color;
    primitive.alpha = alpha;
    primitive.blocksActors = blocksActors;
    primitive.collisionEnabled = hasCollision;
    primitive.blocksShots = blocksShots;
    primitive.trigger = trigger;
    mesh.editablePrimitives.push_back(primitive);

    const float x0 = center.x - half.x;
    const float x1 = center.x + half.x;
    const float y0 = center.y - half.y;
    const float y1 = center.y + half.y;
    const float z0 = center.z - half.z;
    const float z1 = center.z + half.z;

    const XMFLOAT3 cTop = Color(std::min(color.x + 0.08f, 1.0f), std::min(color.y + 0.08f, 1.0f), std::min(color.z + 0.08f, 1.0f));
    const XMFLOAT3 cSide = color;
    const XMFLOAT3 cDark = Color(color.x * 0.72f, color.y * 0.72f, color.z * 0.72f);

    AddQuad(mesh, {x0, y1, z0}, {x1, y1, z0}, {x1, y1, z1}, {x0, y1, z1}, cTop, alpha);
    AddQuad(mesh, {x0, y0, z1}, {x1, y0, z1}, {x1, y0, z0}, {x0, y0, z0}, cDark, alpha);
    AddQuad(mesh, {x0, y0, z0}, {x1, y0, z0}, {x1, y1, z0}, {x0, y1, z0}, cSide, alpha);
    AddQuad(mesh, {x1, y0, z0}, {x1, y0, z1}, {x1, y1, z1}, {x1, y1, z0}, cDark, alpha);
    AddQuad(mesh, {x1, y0, z1}, {x0, y0, z1}, {x0, y1, z1}, {x1, y1, z1}, cSide, alpha);
    AddQuad(mesh, {x0, y0, z1}, {x0, y0, z0}, {x0, y1, z0}, {x0, y1, z1}, cDark, alpha);
}

void AddEditorBox(CpuMesh& mesh, const EditorPrimitive& primitive)
{
    if (!primitive.collisionEnabled && !primitive.blocksActors && !primitive.blocksShots)
    {
        // Visual-only primitive.
    }
    else
    {
        mesh.collisionBoxes.push_back({primitive.position, primitive.half, primitive.blocksActors, primitive.blocksShots, primitive.trigger});
    }

    const XMFLOAT3 cTop = Color(std::min(primitive.color.x + 0.08f, 1.0f), std::min(primitive.color.y + 0.08f, 1.0f), std::min(primitive.color.z + 0.08f, 1.0f));
    const XMFLOAT3 cSide = primitive.color;
    const XMFLOAT3 cDark = Color(primitive.color.x * 0.72f, primitive.color.y * 0.72f, primitive.color.z * 0.72f);

    const XMFLOAT3 p000 = TransformPrimitivePoint({-1.0f, -1.0f, -1.0f}, primitive);
    const XMFLOAT3 p100 = TransformPrimitivePoint({1.0f, -1.0f, -1.0f}, primitive);
    const XMFLOAT3 p110 = TransformPrimitivePoint({1.0f, 1.0f, -1.0f}, primitive);
    const XMFLOAT3 p010 = TransformPrimitivePoint({-1.0f, 1.0f, -1.0f}, primitive);
    const XMFLOAT3 p001 = TransformPrimitivePoint({-1.0f, -1.0f, 1.0f}, primitive);
    const XMFLOAT3 p101 = TransformPrimitivePoint({1.0f, -1.0f, 1.0f}, primitive);
    const XMFLOAT3 p111 = TransformPrimitivePoint({1.0f, 1.0f, 1.0f}, primitive);
    const XMFLOAT3 p011 = TransformPrimitivePoint({-1.0f, 1.0f, 1.0f}, primitive);

    AddQuad(mesh, p010, p110, p111, p011, cTop, primitive.alpha);
    AddQuad(mesh, p001, p101, p100, p000, cDark, primitive.alpha);
    AddQuad(mesh, p000, p100, p110, p010, cSide, primitive.alpha);
    AddQuad(mesh, p100, p101, p111, p110, cDark, primitive.alpha);
    AddQuad(mesh, p101, p001, p011, p111, cSide, primitive.alpha);
    AddQuad(mesh, p001, p000, p010, p011, cDark, primitive.alpha);
}

void AddEditorTriangle(CpuMesh& mesh, const EditorPrimitive& primitive)
{
    const XMFLOAT3 top = TransformPrimitivePoint({0.0f, 1.0f, 0.0f}, primitive);
    const XMFLOAT3 a = TransformPrimitivePoint({-1.0f, -1.0f, -1.0f}, primitive);
    const XMFLOAT3 b = TransformPrimitivePoint({1.0f, -1.0f, -1.0f}, primitive);
    const XMFLOAT3 c = TransformPrimitivePoint({1.0f, -1.0f, 1.0f}, primitive);
    const XMFLOAT3 d = TransformPrimitivePoint({-1.0f, -1.0f, 1.0f}, primitive);
    const XMFLOAT3 side = primitive.color;
    const XMFLOAT3 dark = Color(primitive.color.x * 0.72f, primitive.color.y * 0.72f, primitive.color.z * 0.72f);
    AddTriangle(mesh, top, a, b, side, primitive.alpha);
    AddTriangle(mesh, top, b, c, Color(std::min(side.x + 0.08f, 1.0f), std::min(side.y + 0.08f, 1.0f), std::min(side.z + 0.08f, 1.0f)), primitive.alpha);
    AddTriangle(mesh, top, c, d, side, primitive.alpha);
    AddTriangle(mesh, top, d, a, dark, primitive.alpha);
    AddQuad(mesh, a, d, c, b, dark, primitive.alpha);
}

void AddEditorSphere(CpuMesh& mesh, const EditorPrimitive& primitive)
{
    constexpr int rings = 6;
    constexpr int slices = 10;
    const uint16_t base = static_cast<uint16_t>(mesh.vertices.size());
    const XMFLOAT4 color{primitive.color.x, primitive.color.y, primitive.color.z, primitive.alpha};
    for (int ring = 0; ring <= rings; ++ring)
    {
        const float v = static_cast<float>(ring) / static_cast<float>(rings);
        const float phi = -XM_PIDIV2 + v * XM_PI;
        const float y = std::sin(phi);
        const float radius = std::cos(phi);
        for (int slice = 0; slice <= slices; ++slice)
        {
            const float u = static_cast<float>(slice) / static_cast<float>(slices);
            const float theta = u * XM_2PI;
            const XMFLOAT3 local{std::cos(theta) * radius, y, std::sin(theta) * radius};
            XMFLOAT3 position = TransformPrimitivePoint(local, primitive);
            XMFLOAT4 shaded = color;
            const float shade = 0.76f + v * 0.24f;
            shaded.x *= shade;
            shaded.y *= shade;
            shaded.z *= shade;
            mesh.vertices.push_back({position, shaded});
        }
    }

    for (int ring = 0; ring < rings; ++ring)
    {
        for (int slice = 0; slice < slices; ++slice)
        {
            const uint16_t a = static_cast<uint16_t>(base + ring * (slices + 1) + slice);
            const uint16_t b = static_cast<uint16_t>(a + 1);
            const uint16_t c = static_cast<uint16_t>(a + slices + 2);
            const uint16_t d = static_cast<uint16_t>(a + slices + 1);
            mesh.indices.push_back(a);
            mesh.indices.push_back(b);
            mesh.indices.push_back(c);
            mesh.indices.push_back(a);
            mesh.indices.push_back(c);
            mesh.indices.push_back(d);
        }
    }
}

void AddEditorPrimitiveToMesh(CpuMesh& mesh, const EditorPrimitive& primitive)
{
    switch (primitive.shape)
    {
    case EditorPrimitiveShape::Triangle:
        AddEditorTriangle(mesh, primitive);
        break;
    case EditorPrimitiveShape::Sphere:
        AddEditorSphere(mesh, primitive);
        break;
    case EditorPrimitiveShape::Box:
    default:
        AddEditorBox(mesh, primitive);
        break;
    }
    mesh.editablePrimitives.push_back(primitive);
}

CpuMesh MakeBoxMesh(XMFLOAT3 half, XMFLOAT3 color)
{
    CpuMesh mesh;
    AddBox(mesh, {0.0f, 0.0f, 0.0f}, half, color);
    return mesh;
}

CpuMesh MakeWireBoxMesh(XMFLOAT3 color)
{
    CpuMesh mesh;
    constexpr float half = 0.5f;
    constexpr float edge = 0.020f;

    for (float y : {-half, half})
    {
        for (float z : {-half, half})
        {
            AddBox(mesh, {0.0f, y, z}, {half, edge, edge}, color);
        }
    }

    for (float y : {-half, half})
    {
        for (float x : {-half, half})
        {
            AddBox(mesh, {x, y, 0.0f}, {edge, edge, half}, color);
        }
    }

    for (float x : {-half, half})
    {
        for (float z : {-half, half})
        {
            AddBox(mesh, {x, 0.0f, z}, {edge, half, edge}, color);
        }
    }

    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeWireCapsuleMesh(XMFLOAT3 color)
{
    CpuMesh mesh;
    constexpr int segments = 24;
    constexpr float edge = 0.014f;
    constexpr float radius = 0.5f;
    constexpr float halfHeight = 0.5f;

    for (int i = 0; i < segments; ++i)
    {
        const float a0 = static_cast<float>(i) / static_cast<float>(segments) * XM_2PI;
        const float a1 = static_cast<float>(i + 1) / static_cast<float>(segments) * XM_2PI;
        const float mid = (a0 + a1) * 0.5f;
        const float length = radius * (a1 - a0) * 0.5f;
        for (float y : {-halfHeight, halfHeight})
        {
            EditorPrimitive segment;
            segment.position = {std::cos(mid) * radius, y, std::sin(mid) * radius};
            segment.half = {length, edge, edge};
            segment.rotation.y = -mid;
            segment.color = color;
            segment.blocksActors = false;
            segment.collisionEnabled = false;
            segment.blocksShots = false;
            AddEditorBox(mesh, segment);
        }
    }

    for (int i = 0; i < 8; ++i)
    {
        const float angle = static_cast<float>(i) / 8.0f * XM_2PI;
        EditorPrimitive side;
        side.position = {std::cos(angle) * radius, 0.0f, std::sin(angle) * radius};
        side.half = {edge, halfHeight, edge};
        side.color = color;
        side.blocksActors = false;
        side.collisionEnabled = false;
        side.blocksShots = false;
        AddEditorBox(mesh, side);
    }

    mesh.collisionBoxes.clear();
    mesh.editablePrimitives.clear();
    return mesh;
}

#include "rendering/water/pirate_prologue_surf.h"

CpuMesh MakeIslandShorelineMesh(const Island& island)
{
    // Island mesh jobs run off-thread. Select by the immutable voyage snapshot,
    // never by the live stage (which can change while this is being built).
    if (PirateGullhook::IsCove(island))
        return PiratePrologueSurf::MakeRibbon(island);
    CpuMesh mesh;
    constexpr int alongSegments = 96;
    constexpr int crossSegments = 12;
    const float seaward = kShorelineDecalSeawardWidth;
    const float landward = kShorelineDecalLandwardWidth;
    const float totalCross = seaward + landward;

    for (int cross = 0; cross <= crossSegments; ++cross)
    {
        const float v = static_cast<float>(cross) / static_cast<float>(crossSegments);
        const float crossMeters = -seaward + v * totalCross;
        for (int along = 0; along <= alongSegments; ++along)
        {
            const float u = static_cast<float>(along) / static_cast<float>(alongSegments);
            const float angle = u * XM_2PI;
            const IslandCoastSample coast = SampleIslandCoastAtAngle(island, angle);
            // Shoreline shader convention: negative cross is seaward and
            // positive cross is landward. Radial distance moves oppositely.
            const float sampleRadius = std::max(0.25f, coast.waterlineRadius - crossMeters);
            const float x = std::cos(angle) * sampleRadius;
            const float z = std::sin(angle) * sampleRadius;
            const float terrainY = IslandLocalHeightAt(island, x, z);
            const float seaT = Clamp01(-crossMeters / std::max(seaward, 0.01f));
            const float y = crossMeters < 0.0f
                ? 0.035f + (-0.20f - 0.035f) * seaT
                : terrainY + 0.035f;
            mesh.vertices.push_back({
                {x, y, z},
                {u, v, 1.0f, 1.0f}});
        }
    }

    const int vertsPerRow = alongSegments + 1;
    for (int cross = 0; cross < crossSegments; ++cross)
    {
        for (int along = 0; along < alongSegments; ++along)
        {
            const uint16_t a = static_cast<uint16_t>(cross * vertsPerRow + along);
            const uint16_t b = static_cast<uint16_t>(a + 1);
            const uint16_t c = static_cast<uint16_t>(a + vertsPerRow + 1);
            const uint16_t d = static_cast<uint16_t>(a + vertsPerRow);
            mesh.indices.push_back(a);
            mesh.indices.push_back(b);
            mesh.indices.push_back(c);
            mesh.indices.push_back(a);
            mesh.indices.push_back(c);
            mesh.indices.push_back(d);
        }
    }
    return mesh;
}


CpuMesh MakeSeaMesh(float halfSize, uint32_t seed)
{
    (void)seed;
    CpuMesh mesh;
    constexpr int cells = kSeaMeshCells;
    constexpr int verticesPerSide = cells + 1;
    const float step = (halfSize * 2.0f) / static_cast<float>(cells);

    for (int z = 0; z < verticesPerSide; ++z)
    {
        for (int x = 0; x < verticesPerSide; ++x)
        {
            const float px = -halfSize + static_cast<float>(x) * step;
            const float pz = -halfSize + static_cast<float>(z) * step;
            mesh.vertices.push_back({
                {px, -0.08f, pz},
                XMFLOAT4{0.025f, 0.19f, 0.32f, 1.0f}});
        }
    }

    for (int z = 0; z < cells; ++z)
    {
        for (int x = 0; x < cells; ++x)
        {
            const uint16_t a = static_cast<uint16_t>(z * verticesPerSide + x);
            const uint16_t b = static_cast<uint16_t>(a + 1);
            const uint16_t c = static_cast<uint16_t>(a + verticesPerSide + 1);
            const uint16_t d = static_cast<uint16_t>(a + verticesPerSide);
            mesh.indices.push_back(a);
            mesh.indices.push_back(b);
            mesh.indices.push_back(c);
            mesh.indices.push_back(a);
            mesh.indices.push_back(c);
            mesh.indices.push_back(d);
        }
    }

    return mesh;
}

CpuMesh MakeWorldSeaMesh(float halfSize, uint32_t seed)
{
    (void)seed;
    static_assert(kWorldSeaMeshCells == PirateRender::kFormalWorldSeaMeshCells);
    static_assert(kWorldSeaMeshHalfSize == PirateRender::kFormalWorldSeaMeshHalfSize);
    auto source = PirateRender::BuildWorldSeaMeshSource<kWorldSeaMeshCells>(halfSize);
    CpuMesh mesh;
    mesh.vertices = std::move(source.vertices);
    mesh.indices = std::move(source.indices);
    return mesh;
}

CpuMesh MakeOuterSeaMesh(float halfSize, uint32_t seed)
{
    CpuMesh mesh;
    constexpr int cells = kOuterSeaMeshCells;
    constexpr int verticesPerSide = cells + 1;
    const float step = (halfSize * 2.0f) / static_cast<float>(cells);

    for (int z = 0; z < verticesPerSide; ++z)
    {
        for (int x = 0; x < verticesPerSide; ++x)
        {
            const float px = -halfSize + static_cast<float>(x) * step;
            const float pz = -halfSize + static_cast<float>(z) * step;
            const float bands = std::sin(px * 0.010f + pz * 0.018f) * 0.5f + std::cos(pz * 0.014f - px * 0.006f) * 0.5f;
            const float shade = RandomRange(seed, -0.018f, 0.018f) + bands * 0.010f;
            mesh.vertices.push_back({
                {px, -0.16f, pz},
                XMFLOAT4{
                    std::clamp(0.018f + shade * 0.65f, 0.0f, 1.0f),
                    std::clamp(0.145f + shade * 0.75f, 0.0f, 1.0f),
                    std::clamp(0.265f + shade, 0.0f, 1.0f),
                    1.0f}});
        }
    }

    for (int z = 0; z < cells; ++z)
    {
        for (int x = 0; x < cells; ++x)
        {
            const uint16_t a = static_cast<uint16_t>(z * verticesPerSide + x);
            const uint16_t b = static_cast<uint16_t>(a + 1);
            const uint16_t c = static_cast<uint16_t>(a + verticesPerSide + 1);
            const uint16_t d = static_cast<uint16_t>(a + verticesPerSide);
            mesh.indices.push_back(a);
            mesh.indices.push_back(b);
            mesh.indices.push_back(c);
            mesh.indices.push_back(a);
            mesh.indices.push_back(c);
            mesh.indices.push_back(d);
        }
    }

    return mesh;
}

template<int shorelineSegments,int rings>
CpuMesh MakeIslandMeshResolution(const Island& island)
{
    CpuMesh mesh;
    constexpr int coreSegments = 24;
    uint32_t seed = island.seed ^ 0x81A4C927u;
    const float radius = island.radius;
    const IslandEcosystemProfile ecosystem = IslandEcosystemProfileFor(island.ecosystem);
    const bool gullhook = PirateGullhook::IsCove(island);
    const bool generatedSmallCove = !gullhook &&
        island.gridX == kFirstContractIslandGridX &&
        island.gridZ == kFirstContractIslandGridZ &&
        BuildIslandGenerationProfile(island).archetype ==
            IslandGenerationArchetype::SmallCove;
    const IslandTraversalLayout traversalLayout =
        generatedSmallCove
            ? BuildIslandTraversalLayout(island)
            : IslandTraversalLayout{};

    std::array<float, shorelineSegments> ring{};
    for (int i = 0; i < shorelineSegments; ++i)
    {
        const float angle = (static_cast<float>(i) / shorelineSegments) * XM_2PI;
        ring[i] = SampleIslandCoastAtAngle(island, angle).seabedRadius;
    }

    // The island core deliberately starts with a low segment count, then
    // transitions 24 -> 48 -> 96. A 96-way centre fan creates needle-thin
    // triangles: it reads as a sunburst and makes collision queries fragile at
    // their shared edges.
    const float centerY = IslandLocalHeightAt(island, 0.0f, 0.0f);
    const XMFLOAT3 centerColor = gullhook ? PirateGullhook::Ground(0.f,centerY,0.f,radius) : centerY > radius * 0.13f
        ? ecosystem.inlandHigh
        : ecosystem.inlandLow;
    const uint16_t centerVertex = static_cast<uint16_t>(mesh.vertices.size());
    mesh.vertices.push_back({{0.0f, centerY, 0.0f}, {centerColor.x, centerColor.y, centerColor.z, 1.0f}});

    std::array<int, rings> ringSegmentCounts{};
    ringSegmentCounts[0] = coreSegments;
    ringSegmentCounts[1] = coreSegments * 2;
    for (int r = 2; r < rings; ++r)
    {
        ringSegmentCounts[r] = gullhook && r < 5 ? 96 : shorelineSegments;
    }

    std::array<std::array<uint16_t, shorelineSegments>, rings> vertices{};
    for (int r = 0; r < rings; ++r)
    {
        const int segmentCount = ringSegmentCounts[r];
        const float t = static_cast<float>(r + 1) / static_cast<float>(rings);
        // Concentrate vertices around the waterline while still covering the
        // island interior and the submerged shelf.
        const float ringScale = t < 0.72f
            ? (t / 0.72f) * (1.0f / 1.32f)
            : (1.0f / 1.32f) + ((t - 0.72f) / 0.28f) * (1.0f - 1.0f / 1.32f);
        for (int i = 0; i < segmentCount; ++i)
        {
            const float angle = (static_cast<float>(i) / segmentCount) * XM_2PI;
            const float coastRadius = SampleIslandCoastAtAngle(island, angle).seabedRadius;
            const float x = std::cos(angle) * coastRadius * ringScale;
            const float z = std::sin(angle) * coastRadius * ringScale;
            const float y = IslandLocalHeightAt(island, x, z);
            const float edgeDistance = std::sqrt(x * x + z * z) /
                std::max(0.25f, SampleIslandCoastAtAngle(island, angle).waterlineRadius);
            XMFLOAT3 color = LerpColor(
                ecosystem.inlandLow,
                ecosystem.inlandMid,
                RandomRange(seed, 0.12f, 0.72f));
            if (edgeDistance > 1.0f)
            {
                const float depthT = SmoothStep01((edgeDistance - 1.0f) / 0.30f);
                color = LerpColor(ecosystem.submerged, ecosystem.foundation, depthT);
            }
            else if (edgeDistance > 0.76f || island.sizeKind == IslandSizeKind::Small)
            {
                color = ecosystem.beach;
            }
            else if (y > radius * 0.13f)
            {
                color = ecosystem.inlandHigh;
            }
            else if (edgeDistance > 0.58f)
            {
                color = ecosystem.inlandMid;
            }
            else if (island.sizeKind == IslandSizeKind::Large && y > radius * 0.07f)
            {
                color = LerpColor(ecosystem.inlandLow, ecosystem.inlandHigh, 0.44f);
            }
            if (island.kind == IslandKind::Town)
            {
                const float pathMask = TownPathMaskAtLocal(island, x, z);
                if (pathMask > 0.001f)
                {
                    const XMFLOAT3 pathColor = Color(0.58f, 0.46f, 0.24f);
                    color = LerpColor(color, pathColor, pathMask * 0.92f);
                }
            }
            else if (generatedSmallCove && edgeDistance < 0.90f)
            {
                const XMFLOAT3 localPoint{x, y, z};
                const float pathDistance =
                    DistanceToIslandMainPath(traversalLayout, localPoint);
                const float pathMask = 1.0f - SmoothStep01(
                    (pathDistance - traversalLayout.pathHalfWidth * 0.55f) /
                    std::max(0.25f, traversalLayout.pathHalfWidth * 0.70f));
                color = LerpColor(
                    color,
                    Color(0.57f, 0.46f, 0.27f),
                    pathMask * 0.54f);
            }
            // Suppress per-vertex palette noise around the pole vertex. Color
            // differences there otherwise amplify even healthy triangles into
            // the radial artifact shown in the island test.
            const float coreBlend = 1.0f - SmoothStep01(edgeDistance / 0.30f);
            color = LerpColor(color, centerColor, coreBlend * 0.92f);

            vertices[r][i] = static_cast<uint16_t>(mesh.vertices.size());
            if (IsFormalExplorationIsland(island) && edgeDistance < .90f)
            {
                color=PirateExploration::RouteKeepout(ExplorationDescriptor(island),{x,z},0.f)
                    ? Color(.57f,.46f,.27f) : ecosystem.inlandLow;
            }
            if (gullhook)
                color = PirateGullhook::Ground(x,y,z,(1.f-edgeDistance)*coastRadius/1.32f);
            mesh.vertices.push_back({{x, y, z}, XMFLOAT4{color.x, color.y, color.z, 1.0f}});
        }
    }

    const auto addTerrainTriangle = [&mesh](uint16_t a, uint16_t b, uint16_t c)
    {
        mesh.indices.push_back(a);
        mesh.indices.push_back(b);
        mesh.indices.push_back(c);
        mesh.terrainTriangles.push_back({
            mesh.vertices[a].position,
            mesh.vertices[b].position,
            mesh.vertices[c].position});
    };

    for (int i = 0; i < ringSegmentCounts[0]; ++i)
    {
        const int next = (i + 1) % ringSegmentCounts[0];
        mesh.indices.push_back(centerVertex);
        mesh.indices.push_back(vertices[0][i]);
        mesh.indices.push_back(vertices[0][next]);
        mesh.terrainTriangles.push_back({
            mesh.vertices[centerVertex].position,
            mesh.vertices[vertices[0][i]].position,
            mesh.vertices[vertices[0][next]].position});
    }

    for (int r = 0; r < rings - 1; ++r)
    {
        const int innerCount = ringSegmentCounts[r];
        const int outerCount = ringSegmentCounts[r + 1];
        if (outerCount == innerCount)
        {
            for (int i = 0; i < innerCount; ++i)
            {
                const int next = (i + 1) % innerCount;
                const uint16_t a = vertices[r][i];
                const uint16_t b = vertices[r + 1][i];
                const uint16_t c = vertices[r + 1][next];
                const uint16_t d = vertices[r][next];
                addTerrainTriangle(a, b, c);
                addTerrainTriangle(a, c, d);
            }
        }
        else
        {
            // Each inner edge spans two outer edges. Three consistently wound
            // triangles close the transition without cracks or duplicated
            // vertices.
            for (int i = 0; i < innerCount; ++i)
            {
                const int innerNext = (i + 1) % innerCount;
                const int outer0 = i * 2;
                const int outer1 = (outer0 + 1) % outerCount;
                const int outer2 = (outer0 + 2) % outerCount;
                addTerrainTriangle(vertices[r][i], vertices[r + 1][outer0], vertices[r + 1][outer1]);
                addTerrainTriangle(vertices[r][i], vertices[r + 1][outer1], vertices[r][innerNext]);
                addTerrainTriangle(vertices[r][innerNext], vertices[r + 1][outer1], vertices[r + 1][outer2]);
            }
        }
    }

    if (gullhook)
    {
        // The island uses an otherwise unused UV pair for the slope of the
        // continuous heightfield. Keep the collision mesh unmodified.
        for(auto& v:mesh.vertices) {
            const float x=v.position.x, z=v.position.z;
            const float coast=SampleIslandCoastAtAngle(island,std::atan2(z,x)).waterlineRadius;
            const float d=coast-std::hypot(x,z);
            v.flags={-75.f,d};
            const auto h=[&](float u,float w){return IslandLocalHeightAt(island,u,w);};
            if(v.position.y> -5.f)
                v.uv={(h(x-.56f,z)-h(x+.56f,z))/1.12f,(h(x,z-.56f)-h(x,z+.56f))/1.12f};
        }
        // A vertical side wall becomes a hard band under refraction. Extend
        // the visible shelf into water deep enough to absorb the last row.
        // This outer apron is visual only, outside the walkable terrain.
        auto previous=vertices[rings-1];
        for(int row=1;row<=8;++row)
        {
            std::array<uint16_t,shorelineSegments> current{};
            const float t=row/8.f;
            for(int i=0;i<shorelineSegments;++i)
            {
                const float a=XM_2PI*i/shorelineSegments;
                // End the shallow ledge sooner without moving the coast.
                const float reach=ring[i]+(10.f+1.7f*std::sin(9.f*a)+2.f*std::sin(4.f*a))*t;
                const float rim=-mesh.vertices[vertices[rings-1][i]].position.y;
                const float depth=rim+(std::max(74.f,rim+24.f)-rim)*t;
                const auto tint=PirateGullhook::Submerged(std::cos(a)*reach,std::sin(a)*reach,depth,{});
                current[i]=static_cast<uint16_t>(mesh.vertices.size());
                mesh.vertices.push_back({{std::cos(a)*reach,-depth,std::sin(a)*reach},{tint.x,tint.y,tint.z,1.f},{},{-75.f,-30.f}});
            }
            for(int i=0;i<shorelineSegments;++i)
            {
                const int j=(i+1)%shorelineSegments;
                mesh.indices.insert(mesh.indices.end(),{previous[i],current[i],current[j],previous[i],current[j],previous[j]});
            }
            previous=current;
        }
        return mesh;
    }

    const float foundationY = -std::max(2.4f, radius * 0.060f);
    std::array<uint16_t, shorelineSegments> foundationVertices{};
    for (int i = 0; i < shorelineSegments; ++i)
    {
        const float angle = (static_cast<float>(i) / shorelineSegments) * XM_2PI;
        const float x = std::cos(angle) * ring[i];
        const float z = std::sin(angle) * ring[i];
        const XMFLOAT3 sideColor = island.sizeKind == IslandSizeKind::Small
            ? LerpColor(ecosystem.beach, ecosystem.foundation, 0.42f)
            : ecosystem.foundation;
        foundationVertices[i] = static_cast<uint16_t>(mesh.vertices.size());
        mesh.vertices.push_back({{x, foundationY, z}, {sideColor.x, sideColor.y, sideColor.z, 1.0f}});
    }

    const int outerRing = rings - 1;
    for (int i = 0; i < shorelineSegments; ++i)
    {
        const int next = (i + 1) % shorelineSegments;
        mesh.indices.push_back(vertices[outerRing][i]);
        mesh.indices.push_back(foundationVertices[i]);
        mesh.indices.push_back(foundationVertices[next]);
        mesh.indices.push_back(vertices[outerRing][i]);
        mesh.indices.push_back(foundationVertices[next]);
        mesh.indices.push_back(vertices[outerRing][next]);
    }

    if (!gullhook && island.sizeKind == IslandSizeKind::Large)
    {
        AddBox(mesh, {radius * 0.14f, IslandLocalHeightAt(island, radius * 0.14f, -radius * 0.10f) + radius * 0.030f, -radius * 0.10f}, {radius * 0.16f, radius * 0.030f, radius * 0.12f}, ecosystem.inlandMid, 1.0f, false, false, false);
        AddBox(mesh, {-radius * 0.20f, IslandLocalHeightAt(island, -radius * 0.20f, radius * 0.10f) + radius * 0.026f, radius * 0.10f}, {radius * 0.13f, radius * 0.026f, radius * 0.10f}, ecosystem.inlandLow, 1.0f, false, false, false);
    }

    return mesh;
}

float ShipwreckVegetationKeepoutAtLocal(const Island& island, float localX, float localZ)
{
    if (!IsShipwreckSliceIsland(island))
    {
        return 0.0f;
    }

    const XMFLOAT3 wreck = ShipwreckWreckLocal(island);
    const float dx = localX - wreck.x;
    const float dz = localZ - wreck.z;
    const float distance = std::sqrt(dx * dx + dz * dz);
    // Keep the palm placement exclusion around the wreck hull.
    return Clamp01(1.0f - SmoothStep01((distance - 4.2f) / 2.6f));
}

CpuMesh MakeIslandMesh(const Island& island)
{
    if (PirateGullhook::IsCove(island)) return MakeIslandMeshResolution<192,75>(island);
    return IsFormalExplorationIsland(island)?MakeIslandMeshResolution<192,64>(island):MakeIslandMeshResolution<96,28>(island);
}

CpuMesh MakeShipMesh(bool captain)
{
    CpuMesh mesh;
    const XMFLOAT3 hull = captain ? Color(0.38f, 0.04f, 0.04f) : Color(0.34f, 0.17f, 0.08f);
    const XMFLOAT3 deck = captain ? Color(0.55f, 0.18f, 0.08f) : Color(0.58f, 0.36f, 0.17f);
    const XMFLOAT3 rail = captain ? Color(0.18f, 0.03f, 0.03f) : Color(0.18f, 0.09f, 0.04f);
    const XMFLOAT3 sail = captain ? Color(0.80f, 0.10f, 0.08f) : Color(0.92f, 0.86f, 0.67f);
    const XMFLOAT3 mast = Color(0.24f, 0.12f, 0.05f);

    AddBox(mesh, {0.0f, 0.50f, -0.3f}, {2.25f, 0.42f, 4.6f}, hull);
    AddBox(mesh, {0.0f, 0.75f, 4.55f}, {1.15f, 0.36f, 0.8f}, hull);
    AddBox(mesh, {0.0f, 0.70f, -5.0f}, {1.55f, 0.34f, 0.65f}, hull);
    AddBox(mesh, {0.0f, 1.06f, -0.45f}, {1.85f, 0.18f, 3.75f}, deck);
    AddBox(mesh, {-2.15f, 1.22f, -0.45f}, {0.12f, 0.32f, 3.45f}, rail, 1.0f, true, true);
    AddBox(mesh, {2.15f, 1.22f, -0.45f}, {0.12f, 0.32f, 3.45f}, rail, 1.0f, true, true);
    AddBox(mesh, {0.0f, 1.35f, -4.15f}, {1.55f, 0.18f, 0.14f}, rail, 1.0f, true, true);

    AddBox(mesh, {0.0f, 3.05f, -0.75f}, {0.12f, 2.15f, 0.12f}, mast);
    AddBox(mesh, {0.0f, 4.10f, -0.85f}, {2.15f, 0.10f, 0.08f}, mast);
    AddBox(mesh, {0.0f, 3.35f, -1.08f}, {1.9f, 0.92f, 0.045f}, sail);
    AddBox(mesh, {0.0f, 2.55f, 1.8f}, {0.09f, 1.25f, 0.09f}, mast);
    AddBox(mesh, {0.0f, 3.05f, 1.65f}, {1.25f, 0.08f, 0.06f}, mast);
    AddBox(mesh, {0.0f, 2.78f, 1.38f}, {1.15f, 0.55f, 0.04f}, sail);

    for (float z : {-2.45f, -0.8f, 0.85f, 2.5f})
    {
        AddBox(mesh, {-2.35f, 1.15f, z}, {0.24f, 0.18f, 0.24f}, Color(0.04f, 0.035f, 0.03f));
        AddBox(mesh, {2.35f, 1.15f, z}, {0.24f, 0.18f, 0.24f}, Color(0.04f, 0.035f, 0.03f));
    }
    return mesh;
}

CpuMesh MakeShipFactionFlagMesh(ShipEncounterFaction faction)
{
    CpuMesh mesh;
    const bool pirate = faction == ShipEncounterFaction::Pirate;
    const XMFLOAT3 cloth = pirate ? Color(0.075f, 0.055f, 0.045f) : Color(0.12f, 0.42f, 0.68f);
    const XMFLOAT3 mark = pirate ? Color(0.82f, 0.12f, 0.08f) : Color(0.95f, 0.72f, 0.18f);
    AddBox(mesh, {0.72f, 5.08f, -0.82f}, {0.72f, 0.46f, 0.055f}, cloth, 1.0f, false, false, false);
    AddBox(mesh, {0.78f, 5.08f, -0.89f}, pirate ? XMFLOAT3{0.20f, 0.08f, 0.025f} : XMFLOAT3{0.08f, 0.25f, 0.025f}, mark, 1.0f, false, false, false);
    if (!pirate)
    {
        AddBox(mesh, {0.78f, 5.08f, -0.89f}, {0.25f, 0.07f, 0.026f}, mark, 1.0f, false, false, false);
    }
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeDistantEnemyShipMesh()
{
    CpuMesh mesh;
    const XMFLOAT3 hull = Color(0.15f, 0.035f, 0.030f);
    const XMFLOAT3 upperHull = Color(0.27f, 0.065f, 0.045f);
    const XMFLOAT3 sail = Color(0.52f, 0.12f, 0.085f);
    const XMFLOAT3 mast = Color(0.13f, 0.060f, 0.028f);

    // Broad masses only: hull, raised bow/stern, two sails and their spars.
    // Thin rails and cannon cubes disappear before they can shimmer at range.
    AddBox(mesh, {0.0f, 0.54f, -0.30f}, {2.28f, 0.48f, 4.72f}, hull);
    AddBox(mesh, {0.0f, 0.82f, 4.38f}, {1.22f, 0.38f, 0.88f}, upperHull);
    AddBox(mesh, {0.0f, 0.80f, -4.72f}, {1.62f, 0.36f, 0.78f}, upperHull);
    AddBox(mesh, {0.0f, 3.08f, -0.78f}, {0.15f, 2.22f, 0.15f}, mast);
    AddBox(mesh, {0.0f, 4.10f, -0.82f}, {2.18f, 0.13f, 0.10f}, mast);
    AddBox(mesh, {0.0f, 3.34f, -1.04f}, {1.94f, 0.96f, 0.075f}, sail);
    AddBox(mesh, {0.0f, 2.62f, 1.72f}, {0.12f, 1.34f, 0.12f}, mast);
    AddBox(mesh, {0.0f, 2.86f, 1.42f}, {1.20f, 0.62f, 0.065f}, sail);
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeDistantShipContactMesh()
{
    CpuMesh mesh;
    AddQuad(
        mesh,
        {-1.0f, 0.0f, -1.0f},
        {1.0f, 0.0f, -1.0f},
        {1.0f, 0.0f, 1.0f},
        {-1.0f, 0.0f, 1.0f},
        Color(0.015f, 0.035f, 0.042f),
        0.30f);
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeShipwreckLandmarkMesh()
{
    CpuMesh mesh;
    const XMFLOAT3 darkWood = Color(0.18f, 0.075f, 0.028f);
    const XMFLOAT3 wood = Color(0.34f, 0.15f, 0.050f);
    const XMFLOAT3 wornWood = Color(0.46f, 0.25f, 0.095f);
    const XMFLOAT3 tornSail = Color(0.52f, 0.47f, 0.34f);

    const auto addVisualBox = [&](XMFLOAT3 position, XMFLOAT3 half, XMFLOAT3 rotation, XMFLOAT3 color)
    {
        EditorPrimitive primitive;
        primitive.shape = EditorPrimitiveShape::Box;
        primitive.position = position;
        primitive.half = half;
        primitive.rotation = rotation;
        primitive.color = color;
        primitive.blocksActors = false;
        primitive.collisionEnabled = false;
        primitive.blocksShots = false;
        AddEditorBox(mesh, primitive);
    };

    // A split hull creates a wide mid-distance mass while the leaning broken
    // mast remains readable from the sea at the current native render resolution.
    addVisualBox({-1.65f, 0.55f, 0.10f}, {2.25f, 0.52f, 0.82f}, {0.04f, -0.18f, -0.08f}, darkWood);
    addVisualBox({1.75f, 0.48f, -0.20f}, {1.75f, 0.43f, 0.72f}, {-0.05f, 0.20f, 0.12f}, wood);
    addVisualBox({-0.25f, 1.08f, 0.02f}, {3.35f, 0.12f, 0.68f}, {0.02f, 0.03f, -0.03f}, wornWood);
    addVisualBox({-1.55f, 1.28f, -0.70f}, {0.12f, 0.42f, 2.05f}, {0.12f, -0.12f, -0.10f}, darkWood);
    addVisualBox({1.48f, 1.18f, 0.72f}, {0.11f, 0.34f, 1.65f}, {-0.10f, 0.14f, 0.08f}, darkWood);

    addVisualBox({-0.55f, 5.25f, 0.05f}, {0.20f, 4.45f, 0.20f}, {0.0f, 0.0f, -0.24f}, darkWood);
    addVisualBox({0.34f, 7.42f, 0.02f}, {2.45f, 0.12f, 0.12f}, {0.0f, 0.0f, -0.24f}, wornWood);
    addVisualBox({-0.12f, 5.75f, 0.12f}, {1.55f, 1.28f, 0.055f}, {0.0f, 0.0f, -0.20f}, tornSail);
    addVisualBox({1.42f, 6.42f, 0.10f}, {0.52f, 0.58f, 0.060f}, {0.0f, 0.0f, -0.38f}, Color(0.38f, 0.34f, 0.25f));
    addVisualBox({-2.05f, 2.35f, 0.15f}, {0.13f, 1.65f, 0.13f}, {0.0f, 0.0f, 0.62f}, darkWood);
    return mesh;
}

CpuMesh MakeShipwreckBeachDebrisMesh()
{
    CpuMesh mesh;
    const XMFLOAT3 plank = Color(0.42f, 0.22f, 0.075f);
    const XMFLOAT3 dark = Color(0.20f, 0.09f, 0.030f);
    const auto addVisualBox = [&](XMFLOAT3 position, XMFLOAT3 half, XMFLOAT3 rotation, XMFLOAT3 color)
    {
        EditorPrimitive primitive;
        primitive.shape = EditorPrimitiveShape::Box;
        primitive.position = position;
        primitive.half = half;
        primitive.rotation = rotation;
        primitive.color = color;
        primitive.blocksActors = false;
        primitive.collisionEnabled = false;
        primitive.blocksShots = false;
        AddEditorBox(mesh, primitive);
    };
    addVisualBox({-0.55f, 0.10f, 0.00f}, {1.55f, 0.08f, 0.18f}, {0.02f, 0.42f, 0.08f}, plank);
    addVisualBox({0.72f, 0.08f, 0.46f}, {1.18f, 0.07f, 0.14f}, {-0.03f, -0.28f, -0.05f}, dark);
    addVisualBox({0.08f, 0.34f, -0.26f}, {0.10f, 0.42f, 0.10f}, {0.0f, 0.0f, 0.72f}, plank);
    addVisualBox({-0.18f, 0.05f, 0.72f}, {0.52f, 0.05f, 0.08f}, {0.0f, -0.68f, 0.0f}, Color(0.56f, 0.33f, 0.12f));
    return mesh;
}

CpuMesh MakeShipwreckCampSignalMesh()
{
    CpuMesh mesh;
    const XMFLOAT3 pole = Color(0.24f, 0.11f, 0.035f);
    const XMFLOAT3 flag = Color(0.52f, 0.075f, 0.035f);
    AddBox(mesh, {0.0f, 2.20f, 0.0f}, {0.09f, 2.20f, 0.09f}, pole, 1.0f, false, false, false);
    AddBox(mesh, {0.82f, 3.48f, 0.0f}, {0.82f, 0.52f, 0.055f}, flag, 1.0f, false, false, false);
    AddBox(mesh, {1.42f, 3.18f, 0.015f}, {0.22f, 0.18f, 0.060f}, Color(0.30f, 0.035f, 0.025f), 1.0f, false, false, false);
    AddBox(mesh, {-0.38f, 0.10f, 0.0f}, {0.52f, 0.08f, 0.11f}, Color(0.38f, 0.18f, 0.055f), 1.0f, false, false, false);
    AddBox(mesh, {0.38f, 0.10f, 0.0f}, {0.52f, 0.08f, 0.11f}, Color(0.28f, 0.12f, 0.038f), 1.0f, false, false, false);
    return mesh;
}

CpuMesh MakeTreasureMesh()
{
    CpuMesh mesh;
    AddBox(mesh, {0.0f, 0.35f, 0.0f}, {0.75f, 0.35f, 0.55f}, Color(0.42f, 0.22f, 0.08f));
    AddBox(mesh, {0.0f, 0.82f, 0.0f}, {0.82f, 0.12f, 0.62f}, Color(0.86f, 0.65f, 0.12f));
    AddBox(mesh, {0.0f, 0.52f, -0.58f}, {0.16f, 0.25f, 0.08f}, Color(0.93f, 0.78f, 0.18f));
    return mesh;
}

CpuMesh MakeTownPathPatchMesh(float halfX, float halfZ, XMFLOAT3 color)
{
    CpuMesh mesh;
    AddBox(mesh, {0.0f, 0.018f, 0.0f}, {halfX, 0.018f, halfZ}, color, 1.0f, false, true, false);
    return mesh;
}

CpuMesh MakeHomePortMarketDressingMesh()
{
    CpuMesh mesh;
    constexpr float kTownPropScale = 0.78f * kIslandHumanScaleMetric;
    const XMFLOAT3 darkWood = Color(0.20f, 0.085f, 0.030f);
    const XMFLOAT3 brass = Color(0.88f, 0.62f, 0.14f);
    const auto box = [&](XMFLOAT3 center, XMFLOAT3 half, XMFLOAT3 color)
    {
        // Keep authored plaza positions while calibrating props to character scale.
        center.y *= kTownPropScale;
        half.x *= kTownPropScale;
        half.y *= kTownPropScale;
        half.z *= kTownPropScale;
        AddBox(mesh, center, half, color, 1.0f, false, false, false);
    };
    const auto lampPost = [&](float x, float z)
    {
        box({x, 1.45f, z}, {0.07f, 1.45f, 0.07f}, darkWood);
        box({x, 2.62f, z}, {0.23f, 0.30f, 0.23f}, brass);
        box({x, 2.62f, z - 0.01f}, {0.15f, 0.20f, 0.15f}, Color(1.0f, 0.76f, 0.26f));
    };

    lampPost(-8.4f, -0.2f);
    lampPost(8.4f, -0.2f);
    lampPost(-8.4f, 9.0f);
    lampPost(8.4f, 9.0f);

    return mesh;
}

XMFLOAT3 ShopAccentColor(ShopKind kind)
{
    switch (kind)
    {
    case ShopKind::Melee: return Color(0.72f, 0.18f, 0.12f);
    case ShopKind::Ranged: return Color(0.18f, 0.34f, 0.72f);
    case ShopKind::Tavern: return Color(0.72f, 0.44f, 0.10f);
    case ShopKind::General: return Color(0.16f, 0.58f, 0.32f);
    case ShopKind::Shipyard: return Color(0.42f, 0.30f, 0.18f);
    case ShopKind::Food: return Color(0.74f, 0.64f, 0.18f);
    case ShopKind::Trinket: return Color(0.56f, 0.34f, 0.82f);
    case ShopKind::Bookstore: return Color(0.46f, 0.40f, 0.24f);
    default: return Color(0.65f, 0.65f, 0.60f);
    }
}

CpuMesh MakeShopMesh(ShopKind kind)
{
    CpuMesh mesh;
    const XMFLOAT3 accent = ShopAccentColor(kind);
    const XMFLOAT3 planks = Color(0.30f, 0.16f, 0.08f);
    AddBox(mesh, {0.0f, 0.05f, 0.0f}, {2.50f, 0.05f, 1.32f}, Color(0.22f, 0.11f, 0.05f), 1.0f, false, true);
    AddBox(mesh, {-2.55f, 0.88f, 0.0f}, {0.16f, 0.88f, 1.35f}, planks);
    AddBox(mesh, {2.55f, 0.88f, 0.0f}, {0.16f, 0.88f, 1.35f}, planks);
    AddBox(mesh, {0.0f, 0.88f, 1.35f}, {2.55f, 0.88f, 0.16f}, planks);
    AddBox(mesh, {-2.08f, 0.88f, -1.35f}, {0.46f, 0.88f, 0.16f}, planks);
    AddBox(mesh, {2.08f, 0.88f, -1.35f}, {0.46f, 0.88f, 0.16f}, planks);
    AddBox(mesh, {0.0f, 1.86f, 0.0f}, {2.86f, 0.12f, 1.62f}, Color(0.50f, 0.24f, 0.09f), 1.0f, true, true);
    AddBox(mesh, {0.0f, 2.17f, -1.08f}, {1.02f, 0.22f, 0.12f}, accent);
    AddBox(mesh, {-1.12f, 1.04f, -1.42f}, {0.24f, 0.34f, 0.08f}, accent);
    AddBox(mesh, {1.18f, 1.04f, -1.42f}, {0.26f, 0.30f, 0.08f}, accent);
    AddBox(mesh, {0.0f, 0.28f, 0.72f}, {0.54f, 0.24f, 0.18f}, Color(accent.x * 0.78f, accent.y * 0.78f, accent.z * 0.78f));
    AddBox(mesh, {0.0f, 0.55f, 0.72f}, {0.62f, 0.06f, 0.22f}, accent);
    return mesh;
}

CpuMesh MakeCoinMarkerMesh()
{
    CpuMesh mesh;
    AddBox(mesh, {0.0f, 0.0f, 0.0f}, {0.40f, 0.40f, 0.06f}, Color(0.95f, 0.72f, 0.14f));
    AddBox(mesh, {0.0f, 0.0f, 0.07f}, {0.24f, 0.24f, 0.04f}, Color(1.0f, 0.88f, 0.32f));
    AddBox(mesh, {0.0f, 0.0f, 0.12f}, {0.045f, 0.28f, 0.04f}, Color(0.38f, 0.22f, 0.04f));
    AddBox(mesh, {0.0f, -0.16f, 0.12f}, {0.18f, 0.035f, 0.04f}, Color(0.38f, 0.22f, 0.04f));
    AddBox(mesh, {0.0f, 0.16f, 0.12f}, {0.18f, 0.035f, 0.04f}, Color(0.38f, 0.22f, 0.04f));
    return mesh;
}

CpuMesh MakeItemPickupMesh()
{
    CpuMesh mesh;
    AddBox(mesh, {0.0f, 0.20f, 0.0f}, {0.34f, 0.20f, 0.28f}, Color(0.24f, 0.13f, 0.06f));
    AddBox(mesh, {0.0f, 0.43f, 0.0f}, {0.38f, 0.055f, 0.31f}, Color(0.58f, 0.36f, 0.14f));
    AddBox(mesh, {0.0f, 0.23f, -0.29f}, {0.08f, 0.16f, 0.035f}, Color(0.92f, 0.70f, 0.18f));
    return mesh;
}

CpuMesh MakeFoodPickupMesh()
{
    CpuMesh mesh;
    AddBox(mesh, {0.0f, 0.16f, 0.0f}, {0.42f, 0.16f, 0.32f}, Color(0.34f, 0.18f, 0.07f));
    AddBox(mesh, {-0.20f, 0.42f, -0.06f}, {0.16f, 0.14f, 0.16f}, Color(0.78f, 0.28f, 0.10f));
    AddBox(mesh, {0.08f, 0.44f, 0.05f}, {0.18f, 0.12f, 0.18f}, Color(0.88f, 0.66f, 0.20f));
    AddBox(mesh, {0.27f, 0.40f, -0.02f}, {0.12f, 0.13f, 0.13f}, Color(0.22f, 0.58f, 0.18f));
    return mesh;
}

CpuMesh MakeTradeGoodPickupMesh()
{
    CpuMesh mesh;
    AddBox(mesh, {0.0f, 0.18f, 0.0f}, {0.32f, 0.18f, 0.28f}, Color(0.50f, 0.38f, 0.18f));
    AddBox(mesh, {0.0f, 0.40f, 0.0f}, {0.24f, 0.12f, 0.22f}, Color(0.73f, 0.60f, 0.30f));
    AddBox(mesh, {-0.22f, 0.48f, -0.18f}, {0.10f, 0.12f, 0.04f}, Color(0.16f, 0.54f, 0.22f));
    AddBox(mesh, {0.20f, 0.47f, 0.17f}, {0.11f, 0.10f, 0.04f}, Color(0.70f, 0.16f, 0.44f));
    return mesh;
}

CpuMesh MakeCrabMesh()
{
    CpuMesh mesh;
    AddBox(mesh, {0.0f, 0.18f, 0.0f}, {0.28f, 0.13f, 0.20f}, Color(0.72f, 0.18f, 0.10f));
    AddBox(mesh, {-0.38f, 0.18f, -0.03f}, {0.12f, 0.08f, 0.10f}, Color(0.90f, 0.28f, 0.12f));
    AddBox(mesh, {0.38f, 0.18f, -0.03f}, {0.12f, 0.08f, 0.10f}, Color(0.90f, 0.28f, 0.12f));
    for (int side = -1; side <= 1; side += 2)
    {
        AddBox(mesh, {static_cast<float>(side) * 0.24f, 0.07f, -0.20f}, {0.18f, 0.035f, 0.045f}, Color(0.45f, 0.08f, 0.05f));
        AddBox(mesh, {static_cast<float>(side) * 0.24f, 0.07f, 0.00f}, {0.20f, 0.035f, 0.045f}, Color(0.45f, 0.08f, 0.05f));
        AddBox(mesh, {static_cast<float>(side) * 0.24f, 0.07f, 0.20f}, {0.18f, 0.035f, 0.045f}, Color(0.45f, 0.08f, 0.05f));
    }
    AddBox(mesh, {-0.08f, 0.30f, -0.16f}, {0.035f, 0.035f, 0.035f}, Color(0.04f, 0.025f, 0.02f));
    AddBox(mesh, {0.08f, 0.30f, -0.16f}, {0.035f, 0.035f, 0.035f}, Color(0.04f, 0.025f, 0.02f));
    return mesh;
}

CpuMesh MakeSeabirdMesh()
{
    CpuMesh mesh;
    AddBox(mesh, {0.0f, 0.26f, 0.0f}, {0.20f, 0.13f, 0.14f}, Color(0.92f, 0.92f, 0.86f));
    AddBox(mesh, {0.0f, 0.40f, -0.14f}, {0.11f, 0.10f, 0.10f}, Color(0.96f, 0.96f, 0.90f));
    AddBox(mesh, {0.0f, 0.39f, -0.27f}, {0.045f, 0.035f, 0.080f}, Color(0.95f, 0.65f, 0.14f));
    AddBox(mesh, {-0.28f, 0.26f, 0.02f}, {0.22f, 0.035f, 0.12f}, Color(0.82f, 0.82f, 0.78f));
    AddBox(mesh, {0.28f, 0.26f, 0.02f}, {0.22f, 0.035f, 0.12f}, Color(0.82f, 0.82f, 0.78f));
    AddBox(mesh, {-0.08f, 0.08f, 0.05f}, {0.030f, 0.095f, 0.030f}, Color(0.95f, 0.65f, 0.14f));
    AddBox(mesh, {0.08f, 0.08f, 0.05f}, {0.030f, 0.095f, 0.030f}, Color(0.95f, 0.65f, 0.14f));
    return mesh;
}

CpuMesh MakeWeaponRackMesh()
{
    CpuMesh mesh;
    const XMFLOAT3 frame = Color(0.24f, 0.12f, 0.05f);
    AddBox(mesh, {0.0f, 0.42f, 0.0f}, {1.05f, 0.08f, 0.10f}, frame);
    AddBox(mesh, {0.0f, 0.92f, 0.0f}, {1.05f, 0.08f, 0.10f}, frame);
    AddBox(mesh, {-0.92f, 0.54f, 0.0f}, {0.08f, 0.54f, 0.08f}, frame);
    AddBox(mesh, {0.92f, 0.54f, 0.0f}, {0.08f, 0.54f, 0.08f}, frame);
    return mesh;
}

void AddVisualBox(CpuMesh& mesh, XMFLOAT3 center, XMFLOAT3 half, XMFLOAT3 color, float alpha = 1.0f)
{
    AddBox(mesh, center, half, color, alpha, false, false, false);
}

void AddVisualTrianglePrimitive(CpuMesh& mesh, XMFLOAT3 center, XMFLOAT3 half, XMFLOAT3 rotation, XMFLOAT3 color, float alpha = 1.0f)
{
    EditorPrimitive primitive;
    primitive.shape = EditorPrimitiveShape::Triangle;
    primitive.position = center;
    primitive.half = half;
    primitive.rotation = rotation;
    primitive.color = color;
    primitive.alpha = alpha;
    primitive.blocksActors = false;
    primitive.collisionEnabled = false;
    primitive.blocksShots = false;
    AddEditorPrimitiveToMesh(mesh, primitive);
}

void AddVisualSpherePrimitive(CpuMesh& mesh, XMFLOAT3 center, XMFLOAT3 half, XMFLOAT3 color, float alpha = 1.0f)
{
    EditorPrimitive primitive;
    primitive.shape = EditorPrimitiveShape::Sphere;
    primitive.position = center;
    primitive.half = half;
    primitive.color = color;
    primitive.alpha = alpha;
    primitive.blocksActors = false;
    primitive.collisionEnabled = false;
    primitive.blocksShots = false;
    AddEditorPrimitiveToMesh(mesh, primitive);
}

CpuMesh MakeLanternMesh()
{
    CpuMesh mesh;
    const XMFLOAT3 frame = Color(0.16f, 0.10f, 0.045f);
    const XMFLOAT3 brass = Color(0.86f, 0.62f, 0.18f);
    const XMFLOAT3 glass = Color(1.0f, 0.80f, 0.34f);
    const XMFLOAT3 glow = Color(1.0f, 0.58f, 0.12f);
    AddVisualBox(mesh, {0.0f, 0.06f, 0.0f}, {0.24f, 0.055f, 0.24f}, frame);
    AddVisualBox(mesh, {0.0f, 0.57f, 0.0f}, {0.26f, 0.055f, 0.26f}, frame);
    AddVisualBox(mesh, {0.0f, 0.67f, 0.0f}, {0.18f, 0.045f, 0.18f}, brass);
    AddVisualTrianglePrimitive(mesh, {0.0f, 0.78f, 0.0f}, {0.22f, 0.13f, 0.22f}, {0.0f, 0.0f, 0.0f}, brass);

    AddVisualBox(mesh, {-0.22f, 0.32f, -0.22f}, {0.035f, 0.30f, 0.035f}, frame);
    AddVisualBox(mesh, {0.22f, 0.32f, -0.22f}, {0.035f, 0.30f, 0.035f}, frame);
    AddVisualBox(mesh, {-0.22f, 0.32f, 0.22f}, {0.035f, 0.30f, 0.035f}, frame);
    AddVisualBox(mesh, {0.22f, 0.32f, 0.22f}, {0.035f, 0.30f, 0.035f}, frame);
    AddVisualBox(mesh, {0.0f, 0.34f, -0.245f}, {0.16f, 0.20f, 0.018f}, glass, 0.52f);
    AddVisualBox(mesh, {0.0f, 0.34f, 0.245f}, {0.16f, 0.20f, 0.018f}, glass, 0.52f);
    AddVisualBox(mesh, {-0.245f, 0.34f, 0.0f}, {0.018f, 0.20f, 0.16f}, glass, 0.52f);
    AddVisualBox(mesh, {0.245f, 0.34f, 0.0f}, {0.018f, 0.20f, 0.16f}, glass, 0.52f);
    AddVisualSpherePrimitive(mesh, {0.0f, 0.31f, 0.0f}, {0.13f, 0.18f, 0.13f}, glow, 0.78f);
    AddVisualBox(mesh, {0.0f, 0.22f, 0.0f}, {0.045f, 0.11f, 0.045f}, Color(0.10f, 0.055f, 0.025f));

    AddVisualBox(mesh, {-0.13f, 0.93f, 0.0f}, {0.035f, 0.18f, 0.030f}, frame);
    AddVisualBox(mesh, {0.13f, 0.93f, 0.0f}, {0.035f, 0.18f, 0.030f}, frame);
    AddVisualBox(mesh, {0.0f, 1.08f, 0.0f}, {0.16f, 0.035f, 0.030f}, frame);
    return mesh;
}

bool ItemNameHas(const ItemDef& item, const char* token)
{
    return std::strstr(item.name, token) != nullptr;
}

void AddWeaponGrip(CpuMesh& mesh, float y, float halfY, float halfX = 0.060f)
{
    AddVisualBox(mesh, {0.0f, y, 0.0f}, {halfX, halfY, 0.055f}, WeaponArt::leather());
    AddVisualBox(mesh, {0.0f, y + halfY + 0.025f, 0.0f}, {halfX * 1.45f, 0.030f, 0.065f}, WeaponArt::brass());
}

void MarkReflectiveBladeVertices(CpuMesh& mesh, size_t firstVertex)
{
    // Must match REFLECTIVE_BLADE_FLAG in convert_weapon_models.py and the
    // BladeReflectionMask threshold in the shared mesh shader.
    constexpr float kReflectiveBladeFlag = 8.0f;
    for (size_t i = firstVertex; i < mesh.vertices.size(); ++i)
    {
        mesh.vertices[i].flags.y = kReflectiveBladeFlag;
    }
}

void AddCutlassBlade(CpuMesh& mesh, float length, float width, XMFLOAT3 bladeColor)
{
    const size_t firstBladeVertex = mesh.vertices.size();
    AddVisualBox(mesh, {0.00f, 0.38f + length * 0.33f, 0.0f}, {width, length * 0.36f, 0.032f}, bladeColor);
    AddVisualBox(mesh, {0.05f, 0.45f + length * 0.72f, 0.0f}, {width * 0.86f, length * 0.22f, 0.028f}, bladeColor);
    AddVisualTrianglePrimitive(mesh, {0.10f, 0.44f + length * 0.98f, 0.0f}, {width * 1.14f, length * 0.12f, 0.045f}, {0.0f, 0.0f, -0.10f}, bladeColor);
    MarkReflectiveBladeVertices(mesh, firstBladeVertex);
}

CpuMesh MakeMeleeWeaponMesh(const ItemDef& item)
{
    CpuMesh mesh;
    const float tier = static_cast<float>(std::clamp(item.tier, 0, 4));
    const XMFLOAT3 blade = tier >= 4.0f ? WeaponArt::steel_edge() : WeaponArt::steel();
    const XMFLOAT3 darkMetal = WeaponArt::iron();
    const XMFLOAT3 gold = WeaponArt::brass();
    const WeaponFamily family = MeleeWeaponFamily(item, item.kind == ItemKind::Melee);

    if (ItemNameHas(item, "STICK"))
    {
        AddVisualBox(mesh, {0.0f, 0.54f, 0.0f}, {0.060f, 0.58f, 0.055f}, WeaponArt::oak_light());
        AddVisualBox(mesh, {0.03f, 1.03f, 0.0f}, {0.075f, 0.10f, 0.060f}, WeaponArt::oak());
        AddVisualBox(mesh, {-0.02f, 0.18f, 0.0f}, {0.080f, 0.11f, 0.060f}, WeaponArt::leather());
        return mesh;
    }

    if (ItemNameHas(item, "AXE"))
    {
        AddWeaponGrip(mesh, 0.32f, 0.36f, 0.055f);
        AddVisualBox(mesh, {0.0f, 0.82f, 0.0f}, {0.065f, 0.18f, 0.052f}, darkMetal);
        AddVisualBox(mesh, {-0.18f, 0.90f, 0.0f}, {0.18f, 0.16f, 0.045f}, blade);
        AddVisualTrianglePrimitive(mesh, {-0.35f, 0.90f, 0.0f}, {0.11f, 0.18f, 0.05f}, {0.0f, 0.0f, XM_PIDIV2}, blade);
        AddVisualBox(mesh, {0.16f, 0.78f, 0.0f}, {0.09f, 0.10f, 0.042f}, blade);
        return mesh;
    }

    if (family == WeaponFamily::Long)
    {
        const bool harpoon = ItemNameHas(item, "HARPOON");
        const bool pike = ItemNameHas(item, "PIKE");
        const float shaftLength = harpoon ? 1.18f : (pike ? 1.05f : 0.92f);
        AddVisualBox(mesh, {0.0f, 0.50f + shaftLength * 0.28f, 0.0f}, {0.036f, shaftLength * 0.56f, 0.036f}, WeaponArt::oak());
        AddVisualBox(mesh, {0.0f, 1.10f + shaftLength * 0.28f, 0.0f}, {0.055f, 0.040f, 0.055f}, darkMetal);
        AddVisualTrianglePrimitive(mesh, {0.0f, 1.22f + shaftLength * 0.30f, 0.0f}, {harpoon ? 0.13f : 0.10f, harpoon ? 0.26f : 0.19f, 0.055f}, {0.0f, 0.0f, 0.0f}, blade);
        if (harpoon)
        {
            AddVisualTrianglePrimitive(mesh, {-0.12f, 1.22f + shaftLength * 0.28f, 0.0f}, {0.09f, 0.13f, 0.045f}, {0.0f, 0.0f, 0.52f}, blade);
            AddVisualBox(mesh, {0.13f, 1.08f + shaftLength * 0.25f, 0.0f}, {0.08f, 0.035f, 0.035f}, darkMetal);
        }
        return mesh;
    }

    if (family == WeaponFamily::LightBlade)
    {
        const bool dueling = ItemNameHas(item, "DUELING");
        const float bladeLength = dueling ? 0.72f : 0.54f;
        const float bladeWidth = dueling ? 0.030f : 0.044f;
        AddWeaponGrip(mesh, 0.16f, 0.15f, 0.055f);
        AddVisualBox(mesh, {0.0f, 0.34f, 0.0f}, {dueling ? 0.19f : 0.12f, 0.035f, 0.055f}, gold);
        const size_t firstBladeVertex = mesh.vertices.size();
        AddVisualBox(mesh, {0.0f, 0.37f + bladeLength * 0.43f, 0.0f}, {bladeWidth, bladeLength * 0.43f, 0.028f}, blade);
        AddVisualTrianglePrimitive(mesh, {0.0f, 0.37f + bladeLength * 0.88f, 0.0f}, {bladeWidth * 1.25f, bladeLength * 0.11f, 0.035f}, {0.0f, 0.0f, 0.0f}, blade);
        MarkReflectiveBladeVertices(mesh, firstBladeVertex);
        if (dueling)
        {
            AddVisualBox(mesh, {-0.12f, 0.41f, 0.0f}, {0.025f, 0.10f, 0.026f}, gold);
            AddVisualBox(mesh, {0.12f, 0.41f, 0.0f}, {0.025f, 0.10f, 0.026f}, gold);
        }
        return mesh;
    }

    const bool king = ItemNameHas(item, "KINGS");
    const bool saber = ItemNameHas(item, "SABER");
    const float bladeLength = king ? 0.96f : (saber ? 0.86f : 0.76f);
    const float bladeWidth = king ? 0.070f : (saber ? 0.060f : 0.055f);
    AddWeaponGrip(mesh, 0.14f, 0.16f, 0.060f);
    AddVisualBox(mesh, {0.0f, 0.34f, 0.0f}, {0.19f, 0.040f, 0.062f}, king ? gold : WeaponArt::brass());
    AddCutlassBlade(mesh, bladeLength, bladeWidth, blade);
    AddVisualBox(mesh, {-0.14f, 0.45f, 0.0f}, {0.025f, 0.12f, 0.030f}, gold);
    if (king)
    {
        AddVisualBox(mesh, {0.0f, 0.86f, 0.034f}, {0.020f, 0.34f, 0.012f}, WeaponArt::teal());
        AddVisualBox(mesh, {0.13f, 0.34f, 0.0f}, {0.035f, 0.035f, 0.076f}, WeaponArt::ruby());
    }
    return mesh;
}

CpuMesh MakeRangedWeaponMesh(const ItemDef& item, bool includeBowString = true)
{
    CpuMesh mesh;
    const bool bow = ItemNameHas(item, "BOW");
    const bool pistol = ItemNameHas(item, "PISTOL");
    const bool musket = ItemNameHas(item, "MUSKET");
    const bool carbine = ItemNameHas(item, "CARBINE");
    const bool dragon = ItemNameHas(item, "DRAGON");
    const XMFLOAT3 wood = WeaponArt::oak();
    const XMFLOAT3 warmWood = WeaponArt::oak_light();
    const XMFLOAT3 metal = dragon ? WeaponArt::iron() : WeaponArt::iron_dark();
    const XMFLOAT3 brass = WeaponArt::brass();
    if (bow)
    {
        const XMFLOAT3 bowWood = WeaponArt::oak();
        const XMFLOAT3 bowTip = WeaponArt::brass();
        const XMFLOAT3 string = WeaponArt::rope();
        AddVisualBox(mesh, {0.0f, 0.40f, 0.0f}, {0.055f, 0.17f, 0.045f}, warmWood);
        AddVisualTrianglePrimitive(mesh, {0.0f, 0.70f, 0.0f}, {0.055f, 0.31f, 0.040f}, {0.0f, 0.0f, -0.24f}, bowWood);
        AddVisualTrianglePrimitive(mesh, {0.0f, 0.10f, 0.0f}, {0.055f, 0.31f, 0.040f}, {0.0f, 0.0f, 0.24f}, bowWood);
        AddVisualBox(mesh, {-0.145f, 0.98f, 0.0f}, {0.030f, 0.075f, 0.034f}, bowTip);
        AddVisualBox(mesh, {-0.145f, -0.18f, 0.0f}, {0.030f, 0.075f, 0.034f}, bowTip);
        // The first-person viewmodel renders the drawn string separately.
        // This neutral world/inventory string must still terminate inside the
        // two tip caps: the old x offset and short half-length left it floating
        // beside the bow and ending halfway down the limbs.
        if (includeBowString)
        {
            AddVisualBox(mesh, {-0.145f, 0.40f, 0.0f}, {0.006f, 0.655f, 0.006f}, string, 0.42f);
        }
        return mesh;
    }
    const float barrelLength = dragon ? 0.94f : (musket ? 1.06f : (carbine ? 0.86f : 0.54f));
    const float stockLength = pistol ? 0.28f : (carbine ? 0.42f : 0.52f);
    const float barrelHalf = dragon ? 0.060f : (pistol ? 0.042f : 0.036f);

    AddVisualBox(mesh, {-stockLength * 0.55f, 0.30f, 0.0f}, {stockLength, 0.065f, 0.060f}, wood);
    AddVisualBox(mesh, {-stockLength * 1.02f, 0.20f, 0.0f}, {pistol ? 0.12f : 0.18f, 0.13f, 0.055f}, wood);
    AddVisualBox(mesh, {-0.08f, 0.38f, 0.0f}, {0.18f, 0.050f, 0.055f}, warmWood);
    AddVisualBox(mesh, {0.34f + barrelLength * 0.42f, 0.41f, 0.0f}, {barrelLength * 0.50f, barrelHalf, barrelHalf}, metal);
    AddVisualBox(mesh, {0.08f, 0.34f, 0.0f}, {0.065f, 0.11f, 0.026f}, brass);
    AddVisualBox(mesh, {0.02f, 0.22f, 0.0f}, {0.035f, 0.09f, 0.023f}, metal);

    if (dragon)
    {
        AddVisualBox(mesh, {0.92f, 0.41f, 0.0f}, {0.11f, 0.082f, 0.082f}, brass);
        AddVisualTrianglePrimitive(mesh, {1.12f, 0.41f, 0.0f}, {0.16f, 0.09f, 0.09f}, {0.0f, 0.0f, -XM_PIDIV2}, WeaponArt::brass_edge());
        AddVisualSpherePrimitive(mesh, {0.28f, 0.48f, 0.0f}, {0.070f, 0.070f, 0.070f}, WeaponArt::brass());
    }
    else if (musket)
    {
        AddVisualBox(mesh, {0.80f, 0.48f, 0.0f}, {0.18f, 0.018f, 0.018f}, brass);
        AddVisualBox(mesh, {0.10f, 0.49f, 0.0f}, {0.05f, 0.07f, 0.020f}, metal);
    }
    else if (carbine)
    {
        AddVisualBox(mesh, {0.52f, 0.49f, 0.0f}, {0.13f, 0.018f, 0.018f}, brass);
        AddVisualBox(mesh, {-0.32f, 0.36f, 0.0f}, {0.12f, 0.035f, 0.066f}, brass);
    }
    else if (pistol)
    {
        AddVisualBox(mesh, {0.32f, 0.49f, 0.0f}, {0.10f, 0.016f, 0.016f}, brass);
        AddVisualBox(mesh, {-0.18f, 0.16f, 0.0f}, {0.070f, 0.12f, 0.050f}, wood);
    }

    return mesh;
}

void AddFirstPersonBowLimbSegment(
    CpuMesh& mesh,
    const XMFLOAT2& a,
    const XMFLOAT2& b,
    float halfWidth,
    float halfDepth,
    const XMFLOAT3& color)
{
    const float dx = b.x - a.x;
    const float dy = b.y - a.y;
    const float length = std::sqrt(dx * dx + dy * dy);
    if (length <= 0.0001f)
    {
        return;
    }
    const float nx = -dy / length * halfWidth;
    const float ny = dx / length * halfWidth;
    const XMFLOAT3 aLeft{a.x + nx, a.y + ny, -halfDepth};
    const XMFLOAT3 aRight{a.x - nx, a.y - ny, -halfDepth};
    const XMFLOAT3 bLeft{b.x + nx, b.y + ny, -halfDepth};
    const XMFLOAT3 bRight{b.x - nx, b.y - ny, -halfDepth};
    const XMFLOAT3 aLeftBack{a.x + nx, a.y + ny, halfDepth};
    const XMFLOAT3 aRightBack{a.x - nx, a.y - ny, halfDepth};
    const XMFLOAT3 bLeftBack{b.x + nx, b.y + ny, halfDepth};
    const XMFLOAT3 bRightBack{b.x - nx, b.y - ny, halfDepth};
    const XMFLOAT3 light = Color(
        std::min(1.0f, color.x + 0.055f),
        std::min(1.0f, color.y + 0.038f),
        std::min(1.0f, color.z + 0.020f));
    const XMFLOAT3 dark = Color(color.x * 0.68f, color.y * 0.68f, color.z * 0.68f);
    AddQuad(mesh, aLeft, bLeft, bRight, aRight, color);
    AddQuad(mesh, aRightBack, bRightBack, bLeftBack, aLeftBack, light);
    AddQuad(mesh, aLeftBack, bLeftBack, bLeft, aLeft, light);
    AddQuad(mesh, aRight, bRight, bRightBack, aRightBack, dark);
    AddQuad(mesh, aLeftBack, aLeft, aRight, aRightBack, dark);
    AddQuad(mesh, bLeft, bLeftBack, bRightBack, bRight, color);
}

CpuMesh MakeFirstPersonBowMesh()
{
    CpuMesh mesh;
    const XMFLOAT3 darkWood = WeaponArt::oak();
    const XMFLOAT3 warmWood = WeaponArt::oak_light();
    const XMFLOAT3 wrap = WeaponArt::leather();
    const XMFLOAT3 nock = WeaponArt::brass();

    // A narrow, continuous recurve viewed almost edge-on, matching the FPS
    // reference. The world/inventory bow deliberately keeps its chunkier
    // silhouette; only the near-camera viewmodel needs this thin geometry.
    constexpr std::array<XMFLOAT2, 5> upper{{
        {0.0f, 0.40f}, {-0.018f, 0.57f}, {-0.060f, 0.77f},
        {-0.118f, 0.96f}, {-0.170f, 1.12f}}};
    constexpr std::array<XMFLOAT2, 5> lower{{
        {0.0f, 0.40f}, {-0.018f, 0.23f}, {-0.060f, 0.03f},
        {-0.118f, -0.16f}, {-0.170f, -0.32f}}};
    for (size_t i = 0; i + 1 < upper.size(); ++i)
    {
        const float taper = static_cast<float>(i) / static_cast<float>(upper.size() - 1);
        AddFirstPersonBowLimbSegment(mesh, upper[i], upper[i + 1], 0.024f - taper * 0.008f, 0.020f, darkWood);
        AddFirstPersonBowLimbSegment(mesh, lower[i], lower[i + 1], 0.024f - taper * 0.008f, 0.020f, darkWood);
    }
    AddVisualBox(mesh, {0.010f, 0.40f, 0.0f}, {0.036f, 0.145f, 0.028f}, warmWood);
    AddVisualBox(mesh, {0.012f, 0.40f, 0.0f}, {0.041f, 0.060f, 0.033f}, wrap);
    AddVisualBox(mesh, {-0.170f, 1.12f, 0.0f}, {0.014f, 0.022f, 0.018f}, nock);
    AddVisualBox(mesh, {-0.170f, -0.32f, 0.0f}, {0.014f, 0.022f, 0.018f}, nock);
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeMeleeDisplayMesh()
{
    return MakeMeleeWeaponMesh(kItems[1]);
}

CpuMesh MakeRangedDisplayMesh()
{
    return MakeRangedWeaponMesh(kItems[2]);
}

CpuMesh MakeTavernTableMesh()
{
    CpuMesh mesh;
    AddBox(mesh, {0.0f, 0.46f, 0.0f}, {0.82f, 0.10f, 0.46f}, Color(0.34f, 0.17f, 0.07f));
    AddBox(mesh, {-0.55f, 0.22f, -0.28f}, {0.08f, 0.22f, 0.08f}, Color(0.20f, 0.10f, 0.04f));
    AddBox(mesh, {0.55f, 0.22f, -0.28f}, {0.08f, 0.22f, 0.08f}, Color(0.20f, 0.10f, 0.04f));
    AddBox(mesh, {-0.55f, 0.22f, 0.28f}, {0.08f, 0.22f, 0.08f}, Color(0.20f, 0.10f, 0.04f));
    AddBox(mesh, {0.55f, 0.22f, 0.28f}, {0.08f, 0.22f, 0.08f}, Color(0.20f, 0.10f, 0.04f));
    AddBox(mesh, {-0.25f, 0.64f, 0.0f}, {0.11f, 0.14f, 0.11f}, Color(0.62f, 0.18f, 0.10f));
    return mesh;
}

CpuMesh MakeMusicStageMesh()
{
    CpuMesh mesh;
    AddBox(mesh, {0.0f, 0.10f, 0.0f}, {1.10f, 0.10f, 0.56f}, Color(0.22f, 0.10f, 0.04f));
    AddBox(mesh, {-0.76f, 0.56f, 0.0f}, {0.06f, 0.46f, 0.06f}, Color(0.12f, 0.07f, 0.035f));
    AddBox(mesh, {-0.54f, 0.92f, 0.0f}, {0.32f, 0.04f, 0.04f}, Color(0.82f, 0.65f, 0.22f));
    AddBox(mesh, {0.48f, 0.58f, 0.0f}, {0.08f, 0.52f, 0.08f}, Color(0.20f, 0.10f, 0.04f));
    AddBox(mesh, {0.48f, 1.12f, 0.0f}, {0.32f, 0.08f, 0.20f}, Color(0.06f, 0.05f, 0.045f));
    return mesh;
}


CpuMesh MakeMarkerMesh(XMFLOAT3 color)
{
    CpuMesh mesh;
    AddBox(mesh, {0.0f, 0.0f, 0.0f}, {0.1f, 1.6f, 0.1f}, color);
    AddBox(mesh, {0.0f, 1.6f, 0.0f}, {0.65f, 0.1f, 0.65f}, color);
    return mesh;
}

CpuMesh MakeTrollCoreMesh(XMFLOAT3 coat)
{
    CpuMesh mesh;
    const XMFLOAT3 skin = Color(0.42f, 0.33f, 0.22f);
    const XMFLOAT3 belt = Color(0.18f, 0.12f, 0.075f);
    AddBox(mesh, {0.0f, 0.55f, 0.0f}, {0.25f, 0.37f, 0.18f}, coat);
    AddBox(mesh, {0.0f, 0.36f, 0.0f}, {0.27f, 0.075f, 0.19f}, belt);
    AddBox(mesh, {0.0f, 0.98f, 0.0f}, {0.17f, 0.16f, 0.16f}, skin);
    return mesh;
}

#include "generated/comic_captain.h"

void AppendVoyageFigurePart(CpuMesh& mesh, unsigned part, const CharacterAppearance& appearance,
    float scale = 1.0f, XMFLOAT3 offset = {})
{
    using namespace VoyageFigure;
    const Span span = parts[part];
    const auto base = static_cast<uint16_t>(mesh.vertices.size());
    const auto shirt = dyes[std::clamp(appearance.shirt, 0, 4)];
    const auto pants = dyes[std::clamp(appearance.pants, 0, 4)];
    mesh.vertices.reserve(mesh.vertices.size() + span.count);
    mesh.indices.reserve(mesh.indices.size() + span.size);
    for (unsigned i = span.first; i < span.first + span.count; ++i)
    {
        const Point& v = points[i];
        const auto rgb = v.pigment == 0 ? shirt : v.pigment == 1 ? pants : colors[v.pigment];
        const float tone = v.tone / (160.0f * 255.0f);
        const float unit = scale / 10000.0f;
        mesh.vertices.push_back({{v.x * unit + offset.x, v.y * unit + offset.y, v.z * unit + offset.z},
            {rgb[0] * tone, rgb[1] * tone, rgb[2] * tone, 1.0f}});
    }
    for (unsigned i = span.index; i < span.index + span.size; ++i)
        mesh.indices.push_back(static_cast<uint16_t>(base + triangles[i]));
}

#include "pirate_captain_view_hand.h"

CpuMesh MakeFirstPersonCaptainArmMesh(const CharacterAppearance& appearance)
{
    CpuMesh mesh;
    AppendVoyageFigurePart(mesh, 5, appearance, .91f, {0,-.001f,-.018f});
    AppendVoyageFigurePart(mesh, 6, appearance, .91f, {0,-.267f,.009f});
    return mesh;
}

CpuMesh MakeCubeRigCharacterPartMesh(int part, const CharacterAppearance& appearance)
{
    CpuMesh mesh;
    if (part < 0 || part >= 10) return mesh;
    AppendVoyageFigurePart(mesh, static_cast<unsigned>(part), appearance);
    if (part == 3)
    {
        AppendVoyageFigurePart(mesh, 10 + std::clamp(appearance.hat, 0, 3), appearance);
        AppendVoyageFigurePart(mesh, 14 + std::clamp(appearance.beard, 0, 3), appearance);
    }
    return mesh;
}

CpuMesh MakeMonsterCubeRigPartMesh(FootUnitKind kind, int part)
{
    CpuMesh mesh;
    const bool drowned = kind == FootUnitKind::DrownedDeckhand;
    const bool crawler = kind == FootUnitKind::BilgeCrawler;
    const bool mutant = kind == FootUnitKind::TideMutant;
    const bool ogre = kind == FootUnitKind::AnchorOgre;
    const bool witch = kind == FootUnitKind::SeaWitch;
    const MonsterVisualProfile& visual = MonsterVisuals(kind);
    const XMFLOAT3 skin = visual.skin;
    const XMFLOAT3 cloth = visual.cloth;
    const XMFLOAT3 dark = witch ? Color(0.035f, 0.06f, 0.11f) : Color(0.055f, 0.045f, 0.035f);
    const float bulk = visual.bodyBulk;
    switch (part)
    {
    case 0:
        AddBox(mesh, {0.0f, 0.05f, 0.0f}, {0.19f * bulk, 0.11f, 0.14f * bulk}, cloth);
        break;
    case 1:
        AddBox(mesh, {crawler ? 0.03f : 0.0f, 0.10f, crawler ? 0.09f : 0.0f}, {0.19f * bulk, 0.12f, 0.145f * bulk}, cloth);
        if (drowned) AddBox(mesh, {0.13f, 0.11f, 0.15f}, {0.055f, 0.09f, 0.025f}, Color(0.40f, 0.58f, 0.48f));
        break;
    case 2:
        AddBox(mesh, {0.0f, crawler ? 0.06f : 0.10f, crawler ? 0.12f : 0.0f}, {0.29f * bulk, crawler ? 0.11f : 0.15f, 0.17f * bulk}, ogre ? skin : cloth);
        if (mutant || ogre)
        {
            AddBox(mesh, {-0.25f * bulk, 0.24f, -0.02f}, {0.06f, 0.15f, 0.06f}, Color(0.70f, 0.72f, 0.50f));
            AddBox(mesh, {0.25f * bulk, 0.24f, -0.02f}, {0.06f, 0.15f, 0.06f}, Color(0.70f, 0.72f, 0.50f));
        }
        if (ogre) AddBox(mesh, {0.0f, 0.15f, -0.19f}, {0.38f, 0.13f, 0.055f}, Color(0.24f, 0.27f, 0.22f));
        break;
    case 3:
        AddBox(mesh, {crawler ? 0.05f : 0.0f, crawler ? 0.02f : 0.095f, crawler ? 0.10f : 0.0f},
            {0.15f * (ogre ? 1.30f : 1.0f), 0.16f * (crawler ? 0.82f : 1.0f), 0.15f * (crawler ? 1.22f : 1.0f)}, skin);
        AddBox(mesh, {-0.060f, 0.13f, 0.145f}, {0.026f, 0.026f, 0.020f}, witch ? Color(0.10f, 0.92f, 0.92f) : Color(0.84f, 0.88f, 0.42f));
        AddBox(mesh, {0.060f, 0.13f, 0.145f}, {0.026f, 0.026f, 0.020f}, witch ? Color(0.10f, 0.92f, 0.92f) : Color(0.84f, 0.88f, 0.42f));
        if (witch)
        {
            AddBox(mesh, {0.0f, 0.20f, -0.035f}, {0.23f, 0.19f, 0.20f}, cloth);
            AddBox(mesh, {0.0f, 0.40f, -0.08f}, {0.12f, 0.16f, 0.12f}, dark);
        }
        else if (ogre)
            AddBox(mesh, {0.0f, 0.30f, -0.02f}, {0.25f, 0.055f, 0.20f}, Color(0.20f, 0.22f, 0.16f));
        break;
    case 4:
        AddBox(mesh, {0.0f, -0.18f, 0.0f}, {0.080f * bulk, 0.18f * (crawler ? 1.25f : 1.0f), 0.064f * bulk}, mutant || ogre ? skin : cloth);
        break;
    case 5:
        AddBox(mesh, {drowned ? 0.018f : 0.0f, -0.17f, crawler ? 0.06f : 0.015f}, {0.068f * bulk, 0.17f * (crawler ? 1.35f : 1.0f), 0.058f * bulk}, skin);
        if (drowned) AddBox(mesh, {0.0f, -0.30f, 0.02f}, {0.085f, 0.04f, 0.075f}, Color(0.12f, 0.30f, 0.28f));
        break;
    case 6:
        AddBox(mesh, {0.0f, -0.045f, crawler ? 0.05f : 0.015f}, {0.075f * bulk, 0.075f, 0.065f * bulk}, witch ? Color(0.08f, 0.78f, 0.76f) : skin);
        if (crawler) AddBox(mesh, {0.0f, -0.08f, 0.12f}, {0.11f, 0.035f, 0.08f}, Color(0.53f, 0.58f, 0.35f));
        break;
    case 7:
        AddBox(mesh, {0.0f, -0.205f, crawler ? 0.035f : 0.0f}, {0.085f * bulk, 0.205f * (crawler ? 0.72f : 1.0f), 0.075f * bulk}, cloth);
        break;
    case 8:
        AddBox(mesh, {0.0f, -0.19f, crawler ? 0.07f : 0.03f}, {0.075f * bulk, 0.19f * (crawler ? 0.72f : 1.0f), 0.070f * bulk}, skin);
        break;
    case 9:
        AddBox(mesh, {0.0f, -0.025f, crawler ? 0.16f : 0.10f}, {0.095f * bulk, 0.060f, 0.16f * (crawler ? 1.18f : 1.0f)}, dark);
        break;
    default: break;
    }
    return mesh;
}

CpuMesh MakeStaticMonsterCubeRigMesh(FootUnitKind kind)
{
    CpuMesh combined;
    const CubeRigModelPose pose = EvaluateCubeRigModelPose(CubeRigRestPose());
    const auto appendPart = [&](int partIndex, CubeRigNodeId node)
    {
        CpuMesh part = MakeMonsterCubeRigPartMesh(kind, partIndex);
        const uint16_t baseVertex = static_cast<uint16_t>(combined.vertices.size());
        const XMMATRIX transform = pose.nodes[static_cast<size_t>(node)];
        for (Vertex vertex : part.vertices)
        {
            XMStoreFloat3(&vertex.position, XMVector3TransformCoord(XMLoadFloat3(&vertex.position), transform));
            combined.vertices.push_back(vertex);
        }
        for (uint16_t index : part.indices) combined.indices.push_back(static_cast<uint16_t>(baseVertex + index));
    };
    appendPart(0, CubeRigNodeId::Hips);
    appendPart(1, CubeRigNodeId::Spine);
    appendPart(2, CubeRigNodeId::Chest);
    appendPart(3, CubeRigNodeId::Head);
    for (CubeRigNodeId node : {CubeRigNodeId::LeftShoulder, CubeRigNodeId::RightShoulder}) appendPart(4, node);
    for (CubeRigNodeId node : {CubeRigNodeId::LeftElbow, CubeRigNodeId::RightElbow}) appendPart(5, node);
    for (CubeRigNodeId node : {CubeRigNodeId::LeftWrist, CubeRigNodeId::RightWrist}) appendPart(6, node);
    for (CubeRigNodeId node : {CubeRigNodeId::LeftHip, CubeRigNodeId::RightHip}) appendPart(7, node);
    for (CubeRigNodeId node : {CubeRigNodeId::LeftKnee, CubeRigNodeId::RightKnee}) appendPart(8, node);
    for (CubeRigNodeId node : {CubeRigNodeId::LeftAnkle, CubeRigNodeId::RightAnkle}) appendPart(9, node);
    return combined;
}

CpuMesh MakeAnchorBladeMesh()
{
    CpuMesh mesh;
    const XMFLOAT3 iron = Color(0.20f, 0.25f, 0.25f);
    const XMFLOAT3 edge = Color(0.48f, 0.58f, 0.58f);
    AddBox(mesh, {0.0f, 0.0f, 0.72f}, {0.095f, 0.095f, 0.78f}, Color(0.14f, 0.10f, 0.07f));
    AddBox(mesh, {0.0f, 0.0f, 1.48f}, {0.16f, 0.12f, 0.28f}, iron);
    AddBox(mesh, {-0.28f, 0.0f, 1.64f}, {0.31f, 0.13f, 0.10f}, edge);
    AddBox(mesh, {0.28f, 0.0f, 1.64f}, {0.31f, 0.13f, 0.10f}, edge);
    AddBox(mesh, {-0.52f, 0.0f, 1.51f}, {0.10f, 0.13f, 0.25f}, edge);
    AddBox(mesh, {0.52f, 0.0f, 1.51f}, {0.10f, 0.13f, 0.25f}, edge);
    return mesh;
}

CpuMesh MakeMonsterSpellMesh()
{
    CpuMesh mesh;
    AddBox(mesh, {0.0f, 0.0f, 0.0f}, {0.16f, 0.16f, 0.16f}, Color(0.08f, 0.92f, 0.90f));
    AddBox(mesh, {0.0f, 0.0f, 0.0f}, {0.27f, 0.055f, 0.055f}, Color(0.40f, 0.20f, 0.82f));
    AddBox(mesh, {0.0f, 0.0f, 0.0f}, {0.055f, 0.27f, 0.055f}, Color(0.40f, 0.20f, 0.82f));
    return mesh;
}

CpuMesh MakeMonsterTidePoolMesh()
{
    CpuMesh mesh;
    AddBox(mesh, {0.0f, 0.015f, 0.0f}, {1.0f, 0.025f, 1.0f}, Color(0.04f, 0.33f, 0.38f));
    AddBox(mesh, {0.0f, 0.035f, 0.0f}, {0.72f, 0.018f, 0.72f}, Color(0.16f, 0.64f, 0.62f));
    return mesh;
}

CpuMesh MakeStaticCubeRigCharacterMeshOriginalCpu(const CharacterAppearance& appearance,
    const CubeRigModelPose& pose)
{
    CpuMesh combined;
    const auto appendPart = [&](int partIndex, CubeRigNodeId node)
    {
        CpuMesh part = MakeCubeRigCharacterPartMesh(partIndex, appearance);
        const uint16_t baseVertex = static_cast<uint16_t>(combined.vertices.size());
        const XMMATRIX transform = pose.nodes[static_cast<size_t>(node)];
        for (Vertex vertex : part.vertices)
        {
            XMStoreFloat3(&vertex.position, XMVector3TransformCoord(XMLoadFloat3(&vertex.position), transform));
            combined.vertices.push_back(vertex);
        }
        for (uint16_t index : part.indices)
            combined.indices.push_back(static_cast<uint16_t>(baseVertex + index));
    };
    appendPart(0, CubeRigNodeId::Hips);
    appendPart(1, CubeRigNodeId::Spine);
    appendPart(2, CubeRigNodeId::Chest);
    appendPart(3, CubeRigNodeId::Head);
    for (CubeRigNodeId node : {CubeRigNodeId::LeftShoulder, CubeRigNodeId::RightShoulder}) appendPart(4, node);
    for (CubeRigNodeId node : {CubeRigNodeId::LeftElbow, CubeRigNodeId::RightElbow}) appendPart(5, node);
    for (CubeRigNodeId node : {CubeRigNodeId::LeftWrist, CubeRigNodeId::RightWrist}) appendPart(6, node);
    for (CubeRigNodeId node : {CubeRigNodeId::LeftHip, CubeRigNodeId::RightHip}) appendPart(7, node);
    for (CubeRigNodeId node : {CubeRigNodeId::LeftKnee, CubeRigNodeId::RightKnee}) appendPart(8, node);
    for (CubeRigNodeId node : {CubeRigNodeId::LeftAnkle, CubeRigNodeId::RightAnkle}) appendPart(9, node);
    combined.collisionBoxes.clear();
    combined.terrainTriangles.clear();
    combined.editablePrimitives.clear();
    return combined;
}

CpuMesh MakeStaticCubeRigCharacterMesh(const CharacterAppearance& appearance)
{
    return MakeStaticCubeRigCharacterMeshOriginalCpu(appearance,EvaluateCubeRigModelPose(CubeRigRestPose()));
}


CpuMesh MakeShipLadderMesh()
{
    CpuMesh mesh;
    const XMFLOAT3 railWood = Color(0.50f, 0.30f, 0.13f);
    const XMFLOAT3 rungWood = Color(0.66f, 0.42f, 0.18f);
    const XMFLOAT3 darkWood = Color(0.29f, 0.15f, 0.055f);
    const XMFLOAT3 highlightWood = Color(0.76f, 0.54f, 0.25f);
    const float halfHeight = ShipSideLadderHalfHeight();
    const float frontZ = -0.012f;

    AddBox(mesh, {-0.31f, 0.0f, frontZ}, {0.045f, halfHeight, 0.018f}, railWood, 1.0f, false, false, false);
    AddBox(mesh, {0.31f, 0.0f, frontZ}, {0.045f, halfHeight, 0.018f}, railWood, 1.0f, false, false, false);
    AddBox(mesh, {-0.31f, 0.0f, -0.041f}, {0.024f, halfHeight * 0.94f, 0.014f}, darkWood, 1.0f, false, false, false);
    AddBox(mesh, {0.31f, 0.0f, -0.041f}, {0.024f, halfHeight * 0.94f, 0.014f}, darkWood, 1.0f, false, false, false);

    constexpr int rungCount = 6;
    for (int i = 0; i < rungCount; ++i)
    {
        const float t = static_cast<float>(i) / static_cast<float>(rungCount - 1);
        const float y = -halfHeight + 0.14f + (halfHeight * 2.0f - 0.28f) * t;
        const XMFLOAT3 color = (i % 2 == 0) ? rungWood : Color(0.58f, 0.34f, 0.13f);
        AddBox(mesh, {0.0f, y, frontZ - 0.002f}, {0.315f, 0.034f, 0.020f}, color, 1.0f, false, false, false);
        AddBox(mesh, {-0.22f, y + 0.034f, frontZ - 0.026f}, {0.052f, 0.016f, 0.010f}, highlightWood, 1.0f, false, false, false);
        AddBox(mesh, {0.22f, y - 0.034f, frontZ - 0.034f}, {0.052f, 0.014f, 0.010f}, darkWood, 1.0f, false, false, false);
    }
    AddBox(mesh, {-0.31f, halfHeight - 0.050f, frontZ - 0.002f}, {0.055f, 0.046f, 0.020f}, highlightWood, 1.0f, false, false, false);
    AddBox(mesh, {0.31f, -halfHeight + 0.050f, frontZ - 0.002f}, {0.055f, 0.046f, 0.020f}, darkWood, 1.0f, false, false, false);
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeLandingRampMesh()
{
    CpuMesh mesh;
    const XMFLOAT3 plank = Color(0.52f, 0.29f, 0.12f);
    const XMFLOAT3 side = Color(0.30f, 0.14f, 0.055f);
    const XMFLOAT3 edge = Color(0.18f, 0.08f, 0.035f);
    const EditorAccessSettings settings = CurrentEditorAccessSettings();
    const float halfLength = (settings.landingRampBottomX - settings.landingRampTopX) * 0.5f;
    const float halfWidth = settings.landingRampWidth * 0.34f;
    const float topY = kDeckGroundY + 0.03f;
    const float bottomY = -ShipVisualFreeboardOffset() + 0.03f;
    const float thickness = 0.08f;

    const XMFLOAT3 topLeft{-halfLength, topY, -halfWidth};
    const XMFLOAT3 topRight{-halfLength, topY, halfWidth};
    const XMFLOAT3 bottomRight{halfLength, bottomY, halfWidth};
    const XMFLOAT3 bottomLeft{halfLength, bottomY, -halfWidth};
    AddQuad(mesh, topLeft, topRight, bottomRight, bottomLeft, plank);
    mesh.terrainTriangles.push_back({topLeft, topRight, bottomRight});
    mesh.terrainTriangles.push_back({topLeft, bottomRight, bottomLeft});
    AddQuad(
        mesh,
        {topLeft.x, topLeft.y - thickness, topLeft.z},
        {bottomLeft.x, bottomLeft.y - thickness, bottomLeft.z},
        {bottomRight.x, bottomRight.y - thickness, bottomRight.z},
        {topRight.x, topRight.y - thickness, topRight.z},
        Color(plank.x * 0.62f, plank.y * 0.62f, plank.z * 0.62f));
    AddQuad(mesh, topLeft, bottomLeft, {bottomLeft.x, bottomLeft.y - thickness, bottomLeft.z}, {topLeft.x, topLeft.y - thickness, topLeft.z}, side);
    AddQuad(mesh, bottomRight, topRight, {topRight.x, topRight.y - thickness, topRight.z}, {bottomRight.x, bottomRight.y - thickness, bottomRight.z}, side);
    AddQuad(mesh, topRight, topLeft, {topLeft.x, topLeft.y - thickness, topLeft.z}, {topRight.x, topRight.y - thickness, topRight.z}, edge);
    AddQuad(mesh, bottomLeft, bottomRight, {bottomRight.x, bottomRight.y - thickness, bottomRight.z}, {bottomLeft.x, bottomLeft.y - thickness, bottomLeft.z}, edge);

    for (int i = 1; i < 4; ++i)
    {
        const float t = static_cast<float>(i) / 4.0f;
        const float x = -halfLength + (halfLength * 2.0f) * t;
        const float y = topY + (bottomY - topY) * t + 0.025f;
        AddBox(mesh, {x, y, 0.0f}, {0.035f, 0.030f, halfWidth + 0.055f}, edge, 1.0f, false, false, false);
    }
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeFoodBarrelMesh()
{
    CpuMesh mesh;
    AddBox(mesh, {0.0f, 0.42f, 0.0f}, {0.42f, 0.42f, 0.42f}, Color(0.42f, 0.22f, 0.08f));
    AddBox(mesh, {0.0f, 0.78f, 0.0f}, {0.46f, 0.08f, 0.46f}, Color(0.86f, 0.70f, 0.20f));
    return mesh;
}

CpuMesh MakeRumBarrelMesh()
{
    CpuMesh mesh;
    AddBox(mesh, {0.0f, 0.42f, 0.0f}, {0.42f, 0.42f, 0.42f}, Color(0.35f, 0.13f, 0.08f));
    AddBox(mesh, {0.0f, 0.82f, 0.0f}, {0.50f, 0.07f, 0.50f}, Color(0.70f, 0.16f, 0.12f));
    return mesh;
}

CpuMesh MakeFishingRodMesh()
{
    CpuMesh mesh;
    AddBox(mesh, {0.0f, 0.58f, 0.0f}, {0.08f, 0.58f, 0.08f}, Color(0.22f, 0.11f, 0.04f));
    AddBox(mesh, {0.28f, 1.02f, 0.0f}, {0.52f, 0.05f, 0.05f}, Color(0.75f, 0.68f, 0.46f));
    AddBox(mesh, {0.78f, 0.72f, 0.0f}, {0.04f, 0.34f, 0.04f}, Color(0.82f, 0.82f, 0.72f));
    return mesh;
}

CpuMesh MakeRepairCrateMesh()
{
    CpuMesh mesh;
    AddBox(mesh, {0.0f, 0.34f, 0.0f}, {0.58f, 0.34f, 0.46f}, Color(0.34f, 0.18f, 0.07f));
    AddBox(mesh, {0.0f, 0.72f, 0.0f}, {0.64f, 0.08f, 0.52f}, Color(0.62f, 0.39f, 0.16f));
    AddBox(mesh, {-0.24f, 0.95f, 0.0f}, {0.10f, 0.22f, 0.08f}, Color(0.72f, 0.72f, 0.62f));
    return mesh;
}

CpuMesh MakeHammockMesh()
{
    CpuMesh mesh;
    AddBox(mesh, {-0.58f, 0.44f, -0.36f}, {0.07f, 0.44f, 0.07f}, Color(0.28f, 0.13f, 0.05f));
    AddBox(mesh, {0.58f, 0.44f, 0.36f}, {0.07f, 0.44f, 0.07f}, Color(0.28f, 0.13f, 0.05f));
    AddBox(mesh, {0.0f, 0.46f, 0.0f}, {0.72f, 0.08f, 0.40f}, Color(0.62f, 0.54f, 0.34f));
    AddBox(mesh, {0.0f, 0.54f, -0.30f}, {0.70f, 0.035f, 0.04f}, Color(0.86f, 0.80f, 0.58f));
    AddBox(mesh, {0.0f, 0.54f, 0.30f}, {0.70f, 0.035f, 0.04f}, Color(0.86f, 0.80f, 0.58f));
    return mesh;
}

CpuMesh MakeGalleyMesh()
{
    CpuMesh mesh;
    AddBox(mesh, {0.0f, 0.32f, 0.0f}, {0.62f, 0.32f, 0.46f}, Color(0.25f, 0.16f, 0.10f));
    AddBox(mesh, {0.0f, 0.68f, 0.0f}, {0.68f, 0.08f, 0.52f}, Color(0.55f, 0.36f, 0.18f));
    AddBox(mesh, {-0.22f, 0.88f, 0.0f}, {0.18f, 0.12f, 0.18f}, Color(0.06f, 0.055f, 0.05f));
    AddBox(mesh, {0.22f, 0.88f, 0.0f}, {0.16f, 0.10f, 0.16f}, Color(0.52f, 0.28f, 0.08f));
    AddBox(mesh, {-0.22f, 1.04f, 0.0f}, {0.12f, 0.035f, 0.12f}, Color(0.95f, 0.44f, 0.12f), 0.9f, false, false, false);
    return mesh;
}

CpuMesh MakeWashTubMesh()
{
    CpuMesh mesh;
    AddBox(mesh, {0.0f, 0.26f, 0.0f}, {0.58f, 0.18f, 0.48f}, Color(0.34f, 0.20f, 0.10f));
    AddBox(mesh, {0.0f, 0.48f, 0.0f}, {0.64f, 0.10f, 0.54f}, Color(0.66f, 0.45f, 0.22f));
    AddBox(mesh, {0.0f, 0.56f, 0.0f}, {0.52f, 0.035f, 0.42f}, Color(0.36f, 0.62f, 0.78f), 0.72f, false, false, false);
    AddBox(mesh, {-0.34f, 0.78f, 0.0f}, {0.045f, 0.42f, 0.045f}, Color(0.24f, 0.13f, 0.06f));
    AddBox(mesh, {-0.10f, 0.98f, 0.0f}, {0.28f, 0.035f, 0.035f}, Color(0.82f, 0.72f, 0.52f));
    return mesh;
}

CpuMesh MakeMedicineChestMesh()
{
    CpuMesh mesh;
    AddBox(mesh, {0.0f, 0.32f, 0.0f}, {0.54f, 0.32f, 0.42f}, Color(0.82f, 0.78f, 0.66f));
    AddBox(mesh, {0.0f, 0.68f, 0.0f}, {0.60f, 0.08f, 0.46f}, Color(0.96f, 0.93f, 0.82f));
    AddBox(mesh, {0.0f, 0.72f, -0.47f}, {0.10f, 0.23f, 0.035f}, Color(0.74f, 0.08f, 0.08f));
    AddBox(mesh, {0.0f, 0.72f, -0.47f}, {0.28f, 0.08f, 0.035f}, Color(0.74f, 0.08f, 0.08f));
    AddBox(mesh, {0.0f, 0.50f, -0.47f}, {0.22f, 0.045f, 0.035f}, Color(0.42f, 0.26f, 0.10f));
    return mesh;
}

CpuMesh MakeStorageChestMesh()
{
    // Collision proxy only. The visible chest is the authored sea_chest asset.
    // Includes stowed handles and lock, inside the existing 0.38 x 0.29 footprint.
    CpuMesh mesh;
    AddBox(mesh, {0.0f, 0.356f, 0.0f}, {0.76f, 0.356f, 0.545f}, Color(0.25f, 0.13f, 0.06f));
    return mesh;
}

CpuMesh MakeLootChestMesh()
{
    CpuMesh mesh;
    const XMFLOAT3 darkWood = Color(0.20f, 0.085f, 0.030f);
    const XMFLOAT3 wood = Color(0.38f, 0.17f, 0.055f);
    const XMFLOAT3 lightWood = Color(0.56f, 0.29f, 0.085f);
    const XMFLOAT3 wornWood = Color(0.68f, 0.39f, 0.13f);
    const XMFLOAT3 iron = Color(0.10f, 0.105f, 0.11f);
    const XMFLOAT3 ironEdge = Color(0.20f, 0.19f, 0.16f);
    const XMFLOAT3 brass = Color(0.72f, 0.47f, 0.12f);

    // Broad, low body with its bottom authored at y=0. This makes the loot
    // prop safe to place directly on terrain without the old 90-degree fixup.
    AddBox(mesh, {0.0f, 0.255f, 0.0f}, {0.48f, 0.235f, 0.34f}, darkWood);
    AddBox(mesh, {0.0f, 0.135f, -0.352f}, {0.43f, 0.095f, 0.018f}, wood);
    AddBox(mesh, {0.0f, 0.315f, -0.352f}, {0.43f, 0.075f, 0.018f}, lightWood);
    AddBox(mesh, {0.0f, 0.445f, -0.352f}, {0.43f, 0.045f, 0.018f}, wornWood);
    AddBox(mesh, {0.0f, 0.055f, 0.0f}, {0.52f, 0.045f, 0.38f}, ironEdge);
    AddBox(mesh, {0.0f, 0.485f, 0.0f}, {0.51f, 0.035f, 0.37f}, iron);

    // Five large facets form a readable low-poly barrel lid. The chest's
    // front is local -Z, matching the lock plate below.
    constexpr std::array<XMFLOAT2, 5> lidProfile{{
        {-0.35f, 0.485f},
        {-0.27f, 0.595f},
        { 0.00f, 0.665f},
        { 0.27f, 0.595f},
        { 0.35f, 0.485f}}};
    for (size_t segment = 0; segment + 1 < lidProfile.size(); ++segment)
    {
        const XMFLOAT2 a = lidProfile[segment];
        const XMFLOAT2 b = lidProfile[segment + 1];
        const XMFLOAT3 color = segment == 1 || segment == 2 ? lightWood : wood;
        AddQuad(
            mesh,
            {-0.48f, a.y, a.x}, {0.48f, a.y, a.x},
            {0.48f, b.y, b.x}, {-0.48f, b.y, b.x},
            color);
    }
    for (float endX : {-0.48f, 0.48f})
    {
        const bool left = endX < 0.0f;
        for (size_t segment = 0; segment + 1 < lidProfile.size(); ++segment)
        {
            const XMFLOAT2 a = lidProfile[segment];
            const XMFLOAT2 b = lidProfile[segment + 1];
            const XMFLOAT3 center{endX, 0.485f, 0.0f};
            const XMFLOAT3 pa{endX, a.y, a.x};
            const XMFLOAT3 pb{endX, b.y, b.x};
            if (left) AddTriangle(mesh, center, pb, pa, darkWood);
            else AddTriangle(mesh, center, pa, pb, darkWood);
        }
    }

    // Iron bands follow the same facets instead of using a rotated box, so
    // the silhouette remains deliberately chunky and low-poly.
    for (float bandX : {-0.33f, 0.33f})
    {
        constexpr float bandHalfWidth = 0.035f;
        for (size_t segment = 0; segment + 1 < lidProfile.size(); ++segment)
        {
            const XMFLOAT2 a = lidProfile[segment];
            const XMFLOAT2 b = lidProfile[segment + 1];
            AddQuad(
                mesh,
                {bandX - bandHalfWidth, a.y + 0.008f, a.x},
                {bandX + bandHalfWidth, a.y + 0.008f, a.x},
                {bandX + bandHalfWidth, b.y + 0.008f, b.x},
                {bandX - bandHalfWidth, b.y + 0.008f, b.x},
                ironEdge);
        }
        AddBox(mesh, {bandX, 0.265f, -0.365f}, {bandHalfWidth, 0.235f, 0.022f}, iron);
    }

    AddBox(mesh, {0.0f, 0.355f, -0.382f}, {0.085f, 0.105f, 0.030f}, brass);
    AddBox(mesh, {0.0f, 0.325f, -0.416f}, {0.030f, 0.048f, 0.018f}, iron);
    AddBox(mesh, {-0.405f, 0.255f, -0.365f}, {0.030f, 0.235f, 0.022f}, ironEdge);
    AddBox(mesh, {0.405f, 0.255f, -0.365f}, {0.030f, 0.235f, 0.022f}, ironEdge);

    // Dynamic loot is interaction-only; it must never add invisible blockers.
    mesh.collisionBoxes.clear();
    return mesh;
}

// Profile is (axis Z, radius), wound around +Z. Returning down the inside
// profile builds a genuinely recessed muzzle instead of a black front decal.
void AddNavalLathe(CpuMesh& mesh, const std::vector<XMFLOAT2>& profile,
    const XMFLOAT3& color, const XMMATRIX& transform = XMMatrixIdentity(), int sides = 24)
{
    for (size_t ring = 1; ring < profile.size(); ++ring)
        for (int i = 0; i < sides; ++i)
        {
            const float a = XM_2PI * static_cast<float>(i) / sides;
            const float b = XM_2PI * static_cast<float>(i + 1) / sides;
            const auto point = [&](const XMFLOAT2& r, float angle) {
                XMFLOAT3 result;
                XMStoreFloat3(&result, XMVector3TransformCoord(
                    XMVectorSet(std::cos(angle) * r.y, std::sin(angle) * r.y, r.x, 1), transform));
                return result;
            };
            const float shade = 0.78f + 0.22f * std::max(0.0f, std::sin(a + 0.4f));
            const XMFLOAT3 tint=Scale3D(color,shade);
            if (profile[ring-1].y<0.00001f)
                AddTriangle(mesh,point(profile[ring-1],a),point(profile[ring],b),point(profile[ring],a),tint);
            else if (profile[ring].y<0.00001f)
                AddTriangle(mesh,point(profile[ring-1],a),point(profile[ring-1],b),point(profile[ring],a),tint);
            else AddQuad(mesh,point(profile[ring-1],a),point(profile[ring-1],b),
                point(profile[ring],b),point(profile[ring],a),tint);
        }
}

CpuMesh MakeNavalCannonBarrelMesh()
{
    CpuMesh mesh;
    const XMFLOAT3 iron = Color(0.15f, 0.17f, 0.18f);
    AddNavalLathe(mesh, {{-0.80f,0}, {-0.80f,0.12f}, {-0.65f,0.13f},
        {-0.57f,0.25f}, {-0.40f,0.28f}, {0.02f,0.26f}, {0.42f,0.22f},
        {0.94f,0.185f}, {1.10f,0.22f}, {1.25f,0.22f}, {1.25f,0.135f}}, iron);
    AddNavalLathe(mesh, {{1.25f,0.135f}, {0.78f,0.135f}, {0.78f,0}}, Color(0.025f,0.028f,0.03f));
    for (float z : {-0.43f, 0.05f, 0.90f})
    {
        const float r = z < 0.1f ? 0.28f : 0.21f;
        AddNavalLathe(mesh, {{z-0.035f,r-0.02f}, {z-0.03f,r}, {z+0.03f,r}, {z+0.035f,r-0.02f}},
            Color(0.34f,0.28f,0.17f));
    }
    AddNavalLathe(mesh, {{-0.40f,0}, {-0.40f,0.09f}, {0.40f,0.09f}, {0.40f,0}}, iron,
        XMMatrixRotationY(XM_PIDIV2));
    AddBox(mesh, {0,0.28f,-0.30f}, {0.045f,0.025f,0.055f}, Color(0.36f,0.29f,0.17f));
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeNavalCannonCarriageMesh()
{
    CpuMesh mesh;
    const XMFLOAT3 oak = Color(0.34f,0.19f,0.085f);
    const XMFLOAT3 iron = Color(0.12f,0.135f,0.14f);
    AddBox(mesh, {0,0.29f,-0.13f}, {0.39f,0.08f,0.61f}, oak);
    for (int side : {-1,1})
    {
        const float x = static_cast<float>(side);
        AddBox(mesh, {x*0.32f,0.46f,-0.12f}, {0.07f,0.13f,0.56f}, oak);
        AddBox(mesh, {x*0.32f,0.60f,0.0f}, {0.075f,0.08f,0.18f}, Color(0.42f,0.25f,0.12f));
        AddBox(mesh, {x*0.32f,0.685f,0.0f}, {0.083f,0.018f,0.12f}, iron);
        for (float z : {-0.52f,0.33f})
        {
            AddNavalLathe(mesh, {{-0.07f,0}, {-0.07f,0.17f}, {-0.05f,0.19f},
                {0.05f,0.19f}, {0.07f,0.17f}, {0.07f,0}}, Color(0.23f,0.13f,0.065f),
                XMMatrixRotationY(XM_PIDIV2) * XMMatrixTranslation(x*0.46f,0.19f,z), 20);
            AddNavalLathe(mesh, {{-0.04f,0}, {-0.04f,0.062f}, {0.04f,0.062f}, {0.04f,0}}, iron,
                XMMatrixRotationY(XM_PIDIV2) * XMMatrixTranslation(x*0.54f,0.19f,z), 16);
            AddBox(mesh, {x*0.396f,0.46f,z}, {0.012f,0.12f,0.025f}, iron);
        }
    }
    AddBox(mesh, {0,0.40f,-0.48f}, {0.17f,0.04f,0.18f}, Color(0.46f,0.28f,0.12f));
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeCannonStationMesh()
{
    CpuMesh mesh = MakeNavalCannonCarriageMesh();
    CpuMesh barrel = MakeNavalCannonBarrelMesh();
    const uint16_t base = static_cast<uint16_t>(mesh.vertices.size());
    for (auto vertex : barrel.vertices) { vertex.position.y += 0.66f; mesh.vertices.push_back(vertex); }
    for (auto index : barrel.indices) mesh.indices.push_back(base + index);
    return mesh;
}

void AddNavalShotBall(CpuMesh& mesh, const XMFLOAT3& center, float radius, int rings = 12, int sides = 24)
{
    std::vector<XMFLOAT2> profile;
    for (int i = 0; i <= rings; ++i)
    {
        const float angle = XM_PI * static_cast<float>(i) / static_cast<float>(rings);
        profile.push_back({-std::cos(angle)*radius, std::max(0.0f,std::sin(angle))*radius});
    }
    AddNavalLathe(mesh, profile, Color(0.24f,0.27f,0.29f),
        XMMatrixTranslation(center.x,center.y,center.z), sides);
}

CpuMesh MakeFirearmShotMesh()
{
    CpuMesh mesh;
    // Match the cannon's cast-metal palette and round silhouette. A gun ball
    // is smaller and needs fewer facets; no cartridge case flies with it.
    AddNavalShotBall(mesh, {0,0,0}, 0.035f, 8, 16);
    return mesh;
}

CpuMesh MakeNavalShotMesh(CannonAmmoKind kind)
{
    CpuMesh mesh;
    if (kind == CannonAmmoKind::Chain)
    {
        AddNavalShotBall(mesh, {-0.22f,0,0}, 0.095f);
        AddNavalShotBall(mesh, {0.22f,0,0}, 0.095f);
        for (int i = 0; i < 5; ++i)
        {
            const float x = (static_cast<float>(i)-2.0f)*0.058f;
            AddNavalLathe(mesh, {{-0.012f,0.022f},{-0.012f,0.037f},{0.012f,0.037f},
                {0.012f,0.022f},{-0.012f,0.022f}}, Color(0.32f,0.34f,0.35f),
                XMMatrixRotationX(i%2 ? XM_PIDIV2 : 0) * XMMatrixTranslation(x,0,0), 12);
        }
    }
    else if (kind == CannonAmmoKind::Grape)
    {
        AddNavalShotBall(mesh, {0,0,0}, 0.055f);
        for (int i = 0; i < 6; ++i)
        {
            const float a = XM_2PI * static_cast<float>(i)/6.0f;
            AddNavalShotBall(mesh, {std::cos(a)*0.12f,std::sin(a)*0.12f,-0.05f*(i%2)},0.05f);
        }
    }
    else AddNavalShotBall(mesh, {0,0,0},0.13f);
    return mesh;
}

CpuMesh MakeNavalMuzzleFlameMesh()
{
    CpuMesh mesh;
    // A tapered, irregular three-dimensional powder jet, along barrel +Z.
    for (int i=0; i<12; ++i)
    {
        const float a=XM_2PI*i/12.0f, b=XM_2PI*(i+1)/12.0f;
        const XMFLOAT3 p{std::cos(a)*0.15f,std::sin(a)*0.15f,0.05f};
        const XMFLOAT3 q{std::cos(b)*0.15f,std::sin(b)*0.15f,0.05f};
        AddTriangle(mesh,p,q,{std::cos(a)*0.07f,std::sin(a)*0.07f,0.65f+0.12f*(i%3)},
            i%2 ? Color(1.0f,0.55f,0.12f) : Color(1.0f,0.86f,0.43f),0.8f);
    }
    return mesh;
}

CpuMesh MakeSailStationMesh()
{
    CpuMesh mesh;
    AddBox(mesh, {0.0f, 0.72f, 0.0f}, {0.07f, 0.72f, 0.07f}, Color(0.30f, 0.16f, 0.06f));
    AddBox(mesh, {0.0f, 1.34f, 0.0f}, {0.58f, 0.055f, 0.055f}, Color(0.50f, 0.28f, 0.10f));
    AddSailPanel(mesh, {0.0f, 0.94f, 0.045f}, 0.46f, 0.36f, Color(0.92f, 0.86f, 0.68f), 0.88f, 14, 10);
    AddBox(mesh, {0.0f, 0.08f, 0.0f}, {0.42f, 0.08f, 0.34f}, Color(0.28f, 0.17f, 0.08f));
    return mesh;
}

CpuMesh MakeEngineStationMesh()
{
    CpuMesh mesh;
    AddBox(mesh, {0.0f, 0.22f, 0.0f}, {0.58f, 0.18f, 0.42f}, Color(0.10f, 0.12f, 0.13f));
    AddBox(mesh, {-0.24f, 0.46f, 0.0f}, {0.16f, 0.20f, 0.34f}, Color(0.18f, 0.21f, 0.22f));
    AddBox(mesh, {0.22f, 0.48f, -0.04f}, {0.20f, 0.16f, 0.28f}, Color(0.28f, 0.30f, 0.30f));
    AddBox(mesh, {0.0f, 0.66f, -0.28f}, {0.34f, 0.07f, 0.08f}, Color(0.06f, 0.07f, 0.08f));
    AddBox(mesh, {0.0f, 0.66f, 0.28f}, {0.34f, 0.07f, 0.08f}, Color(0.06f, 0.07f, 0.08f));
    return mesh;
}

CpuMesh MakeRudderStationMesh()
{
    CpuMesh mesh;
    AddBox(mesh, {0.0f, 0.54f, 0.0f}, {0.09f, 0.54f, 0.09f}, Color(0.25f, 0.13f, 0.05f));
    AddBox(mesh, {0.0f, 0.20f, 0.26f}, {0.32f, 0.28f, 0.06f}, Color(0.38f, 0.20f, 0.08f));
    AddBox(mesh, {0.0f, 0.92f, -0.12f}, {0.44f, 0.06f, 0.06f}, Color(0.66f, 0.45f, 0.20f));
    return mesh;
}

CpuMesh MakeAnchorStationMesh()
{
    CpuMesh mesh;
    const XMFLOAT3 darkWood = Color(0.18f, 0.09f, 0.04f);
    const XMFLOAT3 wood = Color(0.34f, 0.18f, 0.07f);
    const XMFLOAT3 brass = Color(0.78f, 0.58f, 0.18f);
    const XMFLOAT3 iron = Color(0.08f, 0.075f, 0.070f);
    const XMFLOAT3 ironLit = Color(0.18f, 0.17f, 0.15f);

    AddBox(mesh, {0.0f, 0.10f, 0.0f}, {0.56f, 0.10f, 0.40f}, darkWood);
    AddBox(mesh, {0.0f, 0.24f, 0.0f}, {0.42f, 0.08f, 0.28f}, wood);
    AddBox(mesh, {-0.38f, 0.45f, 0.0f}, {0.055f, 0.26f, 0.055f}, wood);
    AddBox(mesh, {0.38f, 0.45f, 0.0f}, {0.055f, 0.26f, 0.055f}, wood);
    AddBox(mesh, {0.0f, 0.50f, 0.0f}, {0.36f, 0.10f, 0.16f}, ironLit);
    AddBox(mesh, {0.0f, 0.50f, 0.0f}, {0.48f, 0.035f, 0.035f}, brass);
    AddBox(mesh, {-0.50f, 0.50f, 0.0f}, {0.07f, 0.07f, 0.07f}, brass);
    AddBox(mesh, {0.50f, 0.50f, 0.0f}, {0.07f, 0.07f, 0.07f}, brass);

    AddBox(mesh, {0.0f, 0.36f, -0.30f}, {0.30f, 0.030f, 0.035f}, iron);
    AddBox(mesh, {0.0f, 0.31f, -0.42f}, {0.23f, 0.026f, 0.030f}, iron);
    AddBox(mesh, {0.0f, 0.26f, -0.53f}, {0.16f, 0.024f, 0.028f}, iron);

    AddBox(mesh, {0.0f, 0.26f, -0.24f}, {0.055f, 0.18f, 0.040f}, iron);
    AddBox(mesh, {0.0f, 0.08f, -0.24f}, {0.22f, 0.035f, 0.040f}, iron);
    AddBox(mesh, {-0.18f, 0.12f, -0.24f}, {0.050f, 0.11f, 0.036f}, iron);
    AddBox(mesh, {0.18f, 0.12f, -0.24f}, {0.050f, 0.11f, 0.036f}, iron);
    AddBox(mesh, {-0.26f, 0.05f, -0.24f}, {0.10f, 0.035f, 0.034f}, ironLit);
    AddBox(mesh, {0.26f, 0.05f, -0.24f}, {0.10f, 0.035f, 0.034f}, ironLit);
    return mesh;
}

CpuMesh MakeProjectileMesh(XMFLOAT3 color)
{
    CpuMesh mesh;
    AddBox(mesh, {0.0f, 0.0f, 0.0f}, {0.22f, 0.22f, 0.22f}, color);
    return mesh;
}

CpuMesh MakeShipFoamMesh()
{
    CpuMesh mesh;
    AddQuad(mesh, {-0.55f, 0.0f, -0.38f}, {0.55f, 0.0f, -0.38f}, {0.46f, 0.0f, 0.36f}, {-0.46f, 0.0f, 0.36f}, Color(0.90f, 0.98f, 1.0f), 0.48f);
    AddQuad(mesh, {-0.22f, 0.012f, -0.52f}, {0.30f, 0.012f, -0.46f}, {0.36f, 0.012f, 0.18f}, {-0.34f, 0.012f, 0.28f}, Color(0.72f, 0.88f, 0.96f), 0.26f);
    AddQuad(mesh, {-0.48f, 0.018f, -0.18f}, {-0.08f, 0.018f, -0.32f}, {-0.02f, 0.018f, 0.10f}, {-0.58f, 0.018f, 0.22f}, Color(0.78f, 0.93f, 0.96f), 0.18f);
    AddQuad(mesh, {0.08f, 0.020f, -0.30f}, {0.52f, 0.020f, -0.14f}, {0.58f, 0.020f, 0.20f}, {0.00f, 0.020f, 0.12f}, Color(0.96f, 0.99f, 0.94f), 0.20f);
    AddQuad(mesh, {-0.16f, 0.026f, 0.02f}, {0.22f, 0.026f, -0.03f}, {0.15f, 0.026f, 0.42f}, {-0.26f, 0.026f, 0.34f}, Color(0.60f, 0.78f, 0.82f), 0.14f);
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeShipSpraySheetMesh()
{
    CpuMesh mesh;
    AddUvQuad(mesh, {-0.52f, 0.0f, 0.0f}, {0.52f, 0.0f, 0.0f}, {0.52f, 1.0f, 0.0f}, {-0.52f, 1.0f, 0.0f}, Color(0.50f, 0.72f, 0.76f), 0.72f, {0.0f, 0.0f}, {1.0f, 1.0f});
    mesh.collisionBoxes.clear();
    return mesh;
}

#include "resources/ships/generated/pirate_ship_impact_mesh.generated.h"

CpuMesh MakeShipSprayStreamMesh()
{
    CpuMesh mesh;
    AddUvQuad(mesh, {-0.50f, 0.0f, 0.0f}, {0.50f, 0.0f, 0.0f}, {0.50f, 1.0f, 0.0f}, {-0.50f, 1.0f, 0.0f}, Color(0.62f, 0.80f, 0.82f), 0.62f, {0.0f, 0.0f}, {1.0f, 1.0f});
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeShipSprayDropletMesh()
{
    CpuMesh mesh;
    AddUvQuad(mesh, {-0.50f, 0.0f, 0.0f}, {0.50f, 0.0f, 0.0f}, {0.50f, 1.0f, 0.0f}, {-0.50f, 1.0f, 0.0f}, Color(0.72f, 0.86f, 0.86f), 0.72f, {0.0f, 0.0f}, {1.0f, 1.0f});
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeShipSprayMistMesh()
{
    CpuMesh mesh;
    AddUvQuad(mesh, {-0.50f, 0.0f, 0.0f}, {0.50f, 0.0f, 0.0f}, {0.50f, 1.0f, 0.0f}, {-0.50f, 1.0f, 0.0f}, Color(0.60f, 0.74f, 0.76f), 0.34f, {0.0f, 0.0f}, {1.0f, 1.0f});
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeEmptyShipSideRibbonMesh()
{
    CpuMesh mesh;
    for (int segment = 0; segment < 15; ++segment)
    {
        AddQuad(mesh, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, Color(0.0f, 0.0f, 0.0f), 0.0f);
        AddQuad(mesh, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, Color(0.0f, 0.0f, 0.0f), 0.0f);
        AddQuad(mesh, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, Color(0.0f, 0.0f, 0.0f), 0.0f);
    }
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeEmptyWeaponTrailMesh()
{
    auto mesh=PirateRender::MakeEmptyWeaponTrailMeshCpu<CpuMesh>();
    mesh.collisionBoxes.clear();
    return mesh;
}

RenderMesh CreateDynamicRenderMesh(const CpuMesh& cpu)
{
    RenderMesh mesh;
    mesh.indexCount = static_cast<UINT>(cpu.indices.size());
    const auto bounds=PirateRender::DynamicRibbonOriginalLocalBoundsCpu();
    mesh.localBoundsCenter = bounds.center;
    mesh.localBoundsMinY = bounds.minY;
    mesh.localBoundsMaxY = bounds.maxY;
    mesh.localBoundsRadius = bounds.radius;
    D3D11_BUFFER_DESC vbDesc{};
    vbDesc.ByteWidth = static_cast<UINT>(sizeof(Vertex) * cpu.vertices.size());
    vbDesc.Usage = D3D11_USAGE_DYNAMIC;
    vbDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    vbDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    D3D11_SUBRESOURCE_DATA vbData{};
    vbData.pSysMem = cpu.vertices.data();
    ThrowIfFailed(g_renderer.device->CreateBuffer(&vbDesc, &vbData, &mesh.vertexBuffer), "Failed to create dynamic ribbon vertex buffer.");
    D3D11_BUFFER_DESC ibDesc{};
    ibDesc.ByteWidth = static_cast<UINT>(sizeof(uint16_t) * cpu.indices.size());
    ibDesc.Usage = D3D11_USAGE_IMMUTABLE;
    ibDesc.BindFlags = D3D11_BIND_INDEX_BUFFER;
    D3D11_SUBRESOURCE_DATA ibData{};
    ibData.pSysMem = cpu.indices.data();
    ThrowIfFailed(g_renderer.device->CreateBuffer(&ibDesc, &ibData, &mesh.indexBuffer), "Failed to create ribbon index buffer.");
    return mesh;
}

void UpdateDynamicRenderMeshVertices(RenderMesh& mesh, const CpuMesh& cpu)
{
    const PirateRender::DynamicMeshVertexUpdate input{cpu.vertices.data(), cpu.vertices.size()};
    ThrowIfFailed(PirateRenderDX11::UploadDiscardMeshVertices(
        g_renderer.context.Get(), mesh.vertexBuffer.Get(), input), "Failed to map ribbon vertex buffer.");
}

CpuMesh MakeShipRippleMesh()
{
    CpuMesh mesh;
    constexpr float outer = 0.50f;
    constexpr float inner = 0.42f;
    constexpr int segments = 32;
    for (int i = 0; i < segments; ++i)
    {
        const float a0 = XM_2PI * static_cast<float>(i) / static_cast<float>(segments);
        const float a1 = XM_2PI * static_cast<float>(i + 1) / static_cast<float>(segments);
        AddQuad(
            mesh,
            {std::sin(a0) * inner, 0.0f, std::cos(a0) * inner},
            {std::sin(a1) * inner, 0.0f, std::cos(a1) * inner},
            {std::sin(a1) * outer, 0.0f, std::cos(a1) * outer},
            {std::sin(a0) * outer, 0.0f, std::cos(a0) * outer},
            Color(0.82f, 0.94f, 1.0f),
            0.24f);
    }
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeDeckFireMesh()
{
    CpuMesh mesh;
    AddBox(mesh, {0.0f, 0.16f, 0.0f}, {0.42f, 0.08f, 0.42f}, Color(0.18f, 0.055f, 0.025f), 0.42f);
    AddBox(mesh, {-0.16f, 0.46f, 0.02f}, {0.16f, 0.38f, 0.10f}, Color(0.92f, 0.18f, 0.04f), 0.30f);
    AddBox(mesh, {0.10f, 0.58f, -0.05f}, {0.18f, 0.48f, 0.11f}, Color(1.0f, 0.48f, 0.08f), 0.24f);
    AddBox(mesh, {0.02f, 0.72f, 0.08f}, {0.11f, 0.36f, 0.08f}, Color(1.0f, 0.82f, 0.18f), 0.20f);
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeDeckSmokeMesh()
{
    CpuMesh mesh;
    AddBox(mesh, {-0.26f, 0.22f, 0.04f}, {0.34f, 0.16f, 0.26f}, Color(0.24f, 0.25f, 0.25f), 0.08f);
    AddBox(mesh, {0.20f, 0.46f, -0.12f}, {0.42f, 0.20f, 0.30f}, Color(0.36f, 0.36f, 0.34f), 0.07f);
    AddBox(mesh, {-0.08f, 0.78f, 0.10f}, {0.36f, 0.24f, 0.28f}, Color(0.48f, 0.48f, 0.45f), 0.055f);
    AddBox(mesh, {0.28f, 1.06f, 0.04f}, {0.25f, 0.20f, 0.20f}, Color(0.58f, 0.58f, 0.54f), 0.045f);
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeGrappleLineMesh()
{
    CpuMesh mesh;
    AddBox(mesh, {0.0f, 0.0f, 0.0f}, {0.025f, 0.025f, 0.50f}, Color(0.10f, 0.075f, 0.045f));
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeBowStringMesh()
{
    CpuMesh mesh;
    // Dedicated viewmodel cord. Reusing the grapple cable made the bow string
    // read as a thick black post at first-person distances.
    AddBox(mesh, {0.0f, 0.0f, 0.0f}, {0.0022f, 0.0022f, 0.50f}, Color(0.48f, 0.45f, 0.38f));
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeFirstPersonArrowMesh()
{
    CpuMesh mesh;
    const XMFLOAT3 shaft = WeaponArt::oak_light();
    const XMFLOAT3 steel = WeaponArt::steel_edge();
    const XMFLOAT3 fletching = WeaponArt::ruby();
    // Local origin is the nock and +Z points toward the target. Keeping the
    // origin at the rear is what lets the visible arrow stay welded to the
    // animated string knot instead of floating half a shaft ahead of it.
    AddBox(mesh, {0.0f, 0.0f, 0.46f}, {0.0055f, 0.0055f, 0.46f}, shaft);
    AddBox(mesh, {0.0f, 0.0f, 0.955f}, {0.012f, 0.012f, 0.035f}, steel);
    AddBox(mesh, {0.018f, 0.0f, 0.105f}, {0.018f, 0.0035f, 0.058f}, fletching);
    AddBox(mesh, {0.0f, 0.018f, 0.105f}, {0.0035f, 0.018f, 0.058f}, fletching);
    AddBox(mesh, {0.0f, 0.0f, -0.008f}, {0.009f, 0.009f, 0.012f}, steel);
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeMeleeSlashMesh()
{
    CpuMesh mesh;
    // A narrow three-layer exposure: soft heated edge, blade-coloured body and
    // a short white core.  Keeping the core discontinuous prevents it reading
    // as a solid neon board in first person.
    AddQuad(mesh,
        {-0.62f, -0.014f, 0.0f}, {0.55f, -0.046f, 0.0f},
        {0.38f, 0.054f, 0.0f}, {-0.46f, 0.030f, 0.0f},
        Color(0.96f, 0.34f, 0.055f), 0.22f);
    AddQuad(mesh,
        {-0.54f, -0.006f, 0.004f}, {0.47f, -0.021f, 0.004f},
        {0.30f, 0.027f, 0.004f}, {-0.41f, 0.016f, 0.004f},
        Color(1.0f, 0.78f, 0.24f), 0.66f);
    AddQuad(mesh,
        {-0.34f, 0.001f, 0.008f}, {0.25f, -0.006f, 0.008f},
        {0.16f, 0.009f, 0.008f}, {-0.29f, 0.008f, 0.008f},
        Color(1.0f, 1.0f, 0.92f), 0.94f);
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeCombatImpactCoreMesh()
{
    CpuMesh mesh;
    const XMFLOAT3 ember = Color(1.0f, 0.30f, 0.035f);
    const XMFLOAT3 hot = Color(1.0f, 0.78f, 0.22f);
    const XMFLOAT3 white = Color(1.0f, 0.98f, 0.84f);
    for (int i = 0; i < 8; ++i)
    {
        const float angle = static_cast<float>(i) * XM_PIDIV4;
        const float x = std::cos(angle);
        const float y = std::sin(angle);
        const float px = -y;
        const float py = x;
        const float length = (i & 1) == 0 ? 0.78f : 0.48f;
        const float width = (i & 1) == 0 ? 0.050f : 0.032f;
        AddQuad(mesh,
            {x * 0.07f + px * width, y * 0.07f + py * width, 0.0f},
            {x * length, y * length, 0.0f},
            {x * 0.07f - px * width, y * 0.07f - py * width, 0.0f},
            {x * 0.07f + px * width, y * 0.07f + py * width, 0.0f},
            (i & 1) == 0 ? ember : hot, (i & 1) == 0 ? 0.54f : 0.72f);
    }
    AddQuad(mesh, {-0.18f, -0.18f, 0.008f}, {0.18f, -0.18f, 0.008f}, {0.18f, 0.18f, 0.008f}, {-0.18f, 0.18f, 0.008f}, white, 0.92f);
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeCombatImpactShardMesh()
{
    CpuMesh mesh;
    AddTriangle(mesh, {-0.055f, -0.025f, 0.0f}, {0.72f, 0.0f, 0.0f}, {-0.055f, 0.025f, 0.0f}, Color(1.0f, 0.42f, 0.055f), 0.78f);
    AddTriangle(mesh, {0.02f, -0.010f, 0.006f}, {0.52f, 0.0f, 0.006f}, {0.02f, 0.010f, 0.006f}, Color(1.0f, 0.96f, 0.70f), 0.96f);
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeCombatSmokePuffMesh()
{
    CpuMesh mesh;
    const auto addPuff = [&](float angle, float radius, float y, float alpha)
    {
        const float c = std::cos(angle);
        const float s = std::sin(angle);
        const XMFLOAT3 right{c * radius, 0.0f, s * radius};
        AddQuad(mesh,
            {-right.x, y - radius, -right.z}, {right.x, y - radius, right.z},
            {right.x * 0.72f, y + radius, right.z * 0.72f}, {-right.x * 0.72f, y + radius, -right.z * 0.72f},
            Color(0.34f, 0.31f, 0.28f), alpha);
    };
    addPuff(0.0f, 0.46f, 0.02f, 0.30f);
    addPuff(XM_PIDIV2, 0.42f, 0.10f, 0.25f);
    addPuff(XM_PIDIV4, 0.34f, 0.23f, 0.18f);
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeExplosionSmokeMesh(const XMFLOAT3& color)
{
    CpuMesh mesh;
    // UVs are required by the rolling density shader. The legacy combat puff
    // has no UVs and must remain separate from this explosion-only material.
    AddUvQuad(mesh, {-1.0f, -1.0f, 0.0f}, {1.0f, -1.0f, 0.0f},
        {1.0f, 1.0f, 0.0f}, {-1.0f, 1.0f, 0.0f}, color, 0.72f, {0.0f, 0.0f}, {1.0f, 1.0f});
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeExplosionSparkTrailMesh()
{
    CpuMesh mesh;
    // Local X points along velocity; the tail ends at X=-1 and head at X=0.
    AddUvQuad(mesh, {-1.0f, -0.45f, 0.0f}, {0.0f, -0.10f, 0.0f},
        {0.0f, 0.10f, 0.0f}, {-1.0f, 0.45f, 0.0f}, Color(1.0f, 0.72f, 0.22f), 0.85f,
        {0.0f, 0.0f}, {1.0f, 1.0f});
    for (Vertex& vertex : mesh.vertices) vertex.flags = {9.0f, 0.0f};
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeExplosionFlashMesh()
{
    CpuMesh mesh;
    AddUvQuad(mesh, {-1.0f, -1.0f, 0.0f}, {1.0f, -1.0f, 0.0f},
        {1.0f, 1.0f, 0.0f}, {-1.0f, 1.0f, 0.0f}, Color(1.0f, 0.91f, 0.72f), 1.0f,
        {0.0f, 0.0f}, {1.0f, 1.0f});
    for (Vertex& vertex : mesh.vertices) vertex.flags = {10.0f, 0.0f};
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeCombatGuardArcMesh()
{
    CpuMesh mesh;
    constexpr int segments = 18;
    for (int i = 0; i < segments; ++i)
    {
        const float a0 = -2.35f + static_cast<float>(i) / static_cast<float>(segments) * 1.56f;
        const float a1 = -2.35f + static_cast<float>(i + 1) / static_cast<float>(segments) * 1.56f;
        AddQuad(mesh,
            {std::cos(a0) * 0.46f, std::sin(a0) * 0.46f, 0.0f},
            {std::cos(a1) * 0.46f, std::sin(a1) * 0.46f, 0.0f},
            {std::cos(a1) * 0.59f, std::sin(a1) * 0.59f, 0.0f},
            {std::cos(a0) * 0.59f, std::sin(a0) * 0.59f, 0.0f},
            Color(0.72f, 0.88f, 1.0f), 0.72f);
    }
    AddQuad(mesh, {-0.34f, -0.025f, 0.006f}, {0.34f, -0.025f, 0.006f}, {0.24f, 0.025f, 0.006f}, {-0.24f, 0.025f, 0.006f}, Color(1.0f, 0.92f, 0.62f), 0.88f);
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeParryFlashMesh()
{
    CpuMesh mesh;
    for (int i = 0; i < 8; ++i)
    {
        const float angle = static_cast<float>(i) * XM_PIDIV4;
        const float x = std::cos(angle);
        const float y = std::sin(angle);
        const float px = -y;
        const float py = x;
        const float inner = 0.10f;
        const float outer = i % 2 == 0 ? 0.82f : 0.58f;
        const float width = i % 2 == 0 ? 0.026f : 0.018f;
        AddQuad(mesh,
            {x * inner + px * width, y * inner + py * width, 0.0f},
            {x * outer, y * outer, 0.0f},
            {x * inner - px * width, y * inner - py * width, 0.0f},
            {x * inner + px * width, y * inner + py * width, 0.0f},
            Color(1.0f, 0.92f, 0.52f), 0.95f);
    }
    AddBox(mesh, {0.0f, 0.0f, 0.015f}, {0.16f, 0.16f, 0.018f}, Color(1.0f, 1.0f, 0.90f));
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeParryRingMesh()
{
    CpuMesh mesh;
    constexpr int segments = 16;
    for (int i = 0; i < segments; ++i)
    {
        const float a0 = static_cast<float>(i) / static_cast<float>(segments) * XM_2PI;
        const float a1 = static_cast<float>(i + 1) / static_cast<float>(segments) * XM_2PI;
        AddQuad(mesh,
            {std::cos(a0) * 0.43f, std::sin(a0) * 0.43f, 0.0f},
            {std::cos(a1) * 0.43f, std::sin(a1) * 0.43f, 0.0f},
            {std::cos(a1) * 0.50f, std::sin(a1) * 0.50f, 0.0f},
            {std::cos(a0) * 0.50f, std::sin(a0) * 0.50f, 0.0f},
            Color(1.0f, 0.68f, 0.12f), 0.74f);
    }
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeParryCueMesh()
{
    CpuMesh mesh = MakeParryRingMesh();
    AddBox(mesh, {0.0f, 0.0f, 0.0f}, {0.055f, 0.055f, 0.025f}, Color(1.0f, 0.96f, 0.72f));
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeParryAttackCueMesh()
{
    CpuMesh mesh;
    // Dense asymmetric star core: unlike the retired cardinal-ray cross, this
    // reads as a concentrated light source and stays organic while rotating.
    const XMFLOAT3 hot = Color(1.0f, 0.56f, 0.08f);
    const XMFLOAT3 white = Color(1.0f, 0.98f, 0.78f);
    constexpr int rays = 12;
    for (int i = 0; i < rays; ++i)
    {
        const float angle = (static_cast<float>(i) + 0.37f) / static_cast<float>(rays) * XM_2PI;
        const float length = i % 3 == 0 ? 0.54f : (i % 2 == 0 ? 0.38f : 0.27f);
        const float width = i % 3 == 0 ? 0.030f : 0.022f;
        const float x = std::cos(angle);
        const float y = std::sin(angle);
        const float px = -y;
        const float py = x;
        AddQuad(mesh,
            {x * 0.055f + px * width, y * 0.055f + py * width, 0.006f},
            {x * length + px * width * 0.10f, y * length + py * width * 0.10f, 0.006f},
            {x * length - px * width * 0.10f, y * length - py * width * 0.10f, 0.006f},
            {x * 0.055f - px * width, y * 0.055f - py * width, 0.006f},
            hot,
            i % 3 == 0 ? 0.82f : 0.58f);
    }
    AddBox(mesh, {0.0f, 0.0f, 0.018f}, {0.105f, 0.105f, 0.018f}, white, 0.98f, false, false, false);
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeMeleeSoftLockMesh()
{
    CpuMesh mesh;
    const XMFLOAT3 gold = Color(1.0f, 0.78f, 0.20f);
    const XMFLOAT3 warmWhite = Color(1.0f, 0.99f, 0.86f);
    constexpr int segments = 24;
    for (int i = 0; i < segments; ++i)
    {
        if (i % 6 == 5) continue;
        const float a0 = XM_2PI * static_cast<float>(i) / static_cast<float>(segments);
        const float a1 = XM_2PI * static_cast<float>(i + 1) / static_cast<float>(segments);
        constexpr float inner = 0.68f;
        const float outer = i % 6 == 0 ? 0.90f : 0.82f;
        AddQuad(mesh,
            {std::cos(a0) * inner, std::sin(a0) * inner, 0.0f},
            {std::cos(a1) * inner, std::sin(a1) * inner, 0.0f},
            {std::cos(a1) * outer, std::sin(a1) * outer, 0.0f},
            {std::cos(a0) * outer, std::sin(a0) * outer, 0.0f},
            gold,
            i % 6 == 0 ? 0.88f : 0.58f);
    }
    // A compact diamond-like light core reads as a point at combat distance
    // without becoming another cross-shaped attack warning.
    AddQuad(mesh,
        {0.0f, -0.22f, 0.012f}, {0.22f, 0.0f, 0.012f},
        {0.0f, 0.22f, 0.012f}, {-0.22f, 0.0f, 0.012f},
        warmWhite,
        0.98f);
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeAttackWarningHaloMesh()
{
    CpuMesh mesh;
    constexpr int segments = 32;
    for (int i = 0; i < segments; ++i)
    {
        if (i % 4 == 3) continue;
        const float a0 = XM_2PI * static_cast<float>(i) / static_cast<float>(segments);
        const float a1 = XM_2PI * static_cast<float>(i + 1) / static_cast<float>(segments);
        const float inner = i % 4 == 0 ? 0.69f : 0.72f;
        const float outer = i % 4 == 0 ? 0.82f : 0.78f;
        AddQuad(mesh,
            {std::cos(a0) * inner, std::sin(a0) * inner, 0.0f},
            {std::cos(a1) * inner, std::sin(a1) * inner, 0.0f},
            {std::cos(a1) * outer, std::sin(a1) * outer, 0.0f},
            {std::cos(a0) * outer, std::sin(a0) * outer, 0.0f},
            i % 4 == 0 ? Color(1.0f, 0.94f, 0.62f) : Color(1.0f, 0.28f, 0.025f),
            i % 4 == 0 ? 0.82f : 0.48f);
    }
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeAttackWarningSlashMesh()
{
    CpuMesh mesh;
    // One dominant diagonal energy blade replaces the old symmetric cross.
    AddQuad(mesh,
        {-1.0f, -0.040f, 0.0f}, {-0.14f, -0.105f, 0.0f},
        {1.0f, 0.018f, 0.0f}, {0.10f, 0.100f, 0.0f},
        Color(1.0f, 0.18f, 0.018f), 0.34f);
    AddQuad(mesh,
        {-0.62f, -0.018f, 0.012f}, {-0.08f, -0.044f, 0.012f},
        {0.72f, 0.008f, 0.012f}, {0.06f, 0.046f, 0.012f},
        Color(1.0f, 0.96f, 0.72f), 0.92f);
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeAttackWarningSparkMesh()
{
    CpuMesh mesh;
    AddQuad(mesh,
        {-0.42f, -0.030f, 0.0f}, {0.52f, -0.006f, 0.0f},
        {0.52f, 0.006f, 0.0f}, {-0.42f, 0.030f, 0.0f},
        Color(1.0f, 0.34f, 0.035f), 0.54f);
    AddQuad(mesh,
        {-0.18f, -0.010f, 0.008f}, {0.32f, -0.003f, 0.008f},
        {0.32f, 0.003f, 0.008f}, {-0.18f, 0.010f, 0.008f},
        Color(1.0f, 0.98f, 0.76f), 0.94f);
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeUnblockableWarningMesh()
{
    CpuMesh mesh;
    AddQuad(mesh, {-0.085f, 0.48f, 0.0f}, {0.085f, 0.48f, 0.0f}, {0.060f, -0.05f, 0.0f}, {-0.060f, -0.05f, 0.0f}, Color(1.0f, 0.025f, 0.015f), 0.96f);
    AddQuad(mesh, {-0.030f, 0.42f, 0.012f}, {0.030f, 0.42f, 0.012f}, {0.020f, 0.02f, 0.012f}, {-0.020f, 0.02f, 0.012f}, Color(1.0f, 0.72f, 0.38f), 0.94f);
    AddBox(mesh, {0.0f, -0.22f, 0.012f}, {0.095f, 0.095f, 0.025f}, Color(1.0f, 0.08f, 0.025f), 0.96f, false, false, false);
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeTrollDangerVolumeMesh()
{
    CpuMesh mesh;
    constexpr int segments = 40;
    const XMFLOAT3 red = Color(1.0f, 0.025f, 0.015f);
    const XMFLOAT3 hot = Color(1.0f, 0.22f, 0.06f);
    for (int i = 0; i < segments; ++i)
    {
        const float a0 = XM_2PI * static_cast<float>(i) / static_cast<float>(segments);
        const float a1 = XM_2PI * static_cast<float>(i + 1) / static_cast<float>(segments);
        const XMFLOAT3 p0{std::cos(a0), 0.0f, std::sin(a0)};
        const XMFLOAT3 p1{std::cos(a1), 0.0f, std::sin(a1)};
        AddTriangle(mesh, {0.0f, 0.018f, 0.0f}, {p1.x, 0.018f, p1.z}, {p0.x, 0.018f, p0.z}, red, 0.12f);
        AddQuad(mesh,
            {p0.x, 0.02f, p0.z}, {p1.x, 0.02f, p1.z},
            {p1.x, 0.32f, p1.z}, {p0.x, 0.32f, p0.z}, red, 0.09f);
        AddQuad(mesh,
            {p0.x * 0.92f, 0.026f, p0.z * 0.92f}, {p1.x * 0.92f, 0.026f, p1.z * 0.92f},
            {p1.x, 0.026f, p1.z}, {p0.x, 0.026f, p0.z}, hot, 0.62f);
    }
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeTrollDustRingMesh()
{
    CpuMesh mesh;
    constexpr int segments = 32;
    for (int i = 0; i < segments; ++i)
    {
        const float a0 = XM_2PI * static_cast<float>(i) / static_cast<float>(segments);
        const float a1 = XM_2PI * static_cast<float>(i + 1) / static_cast<float>(segments);
        const float uneven0 = 0.84f + 0.08f * std::sin(static_cast<float>(i) * 2.7f);
        const float uneven1 = 0.84f + 0.08f * std::sin(static_cast<float>(i + 1) * 2.7f);
        AddQuad(mesh,
            {std::cos(a0) * uneven0, 0.025f, std::sin(a0) * uneven0},
            {std::cos(a1) * uneven1, 0.025f, std::sin(a1) * uneven1},
            {std::cos(a1), 0.13f, std::sin(a1)},
            {std::cos(a0), 0.13f, std::sin(a0)},
            Color(0.42f, 0.24f, 0.12f), 0.26f);
    }
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeTrollSweepImpactMesh()
{
    CpuMesh mesh;
    AddQuad(mesh,
        {-1.0f, 0.02f, -0.12f}, {1.0f, 0.02f, -0.12f},
        {0.78f, 0.14f, 0.18f}, {-0.78f, 0.14f, 0.18f},
        Color(1.0f, 0.16f, 0.025f), 0.22f);
    AddQuad(mesh,
        {-0.72f, 0.055f, -0.04f}, {0.72f, 0.055f, -0.04f},
        {0.48f, 0.11f, 0.10f}, {-0.48f, 0.11f, 0.10f},
        Color(1.0f, 0.72f, 0.16f), 0.70f);
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeTrollDebrisMesh()
{
    CpuMesh mesh;
    AddVisualTrianglePrimitive(mesh, {0.0f, 0.0f, 0.0f}, {0.10f, 0.16f, 0.08f}, {0.18f, 0.24f, 0.12f}, Color(0.24f, 0.13f, 0.065f), 0.94f);
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeExplosionDebrisMesh(const XMFLOAT3& color, int profile)
{
    CpuMesh mesh;
    if (profile == 2)
    {
        AddQuad(mesh, {-0.04f, 0.0f, 0.0f}, {0.04f, 0.0f, 0.0f}, {0.12f, 0.22f, 0.0f}, {-0.08f, 0.18f, 0.0f}, color, 0.92f);
    }
    else if (profile == 3)
    {
        AddBox(mesh, {0.0f, 0.0f, 0.0f}, {0.035f, 0.16f, 0.055f}, color, 0.96f, false, false, false);
    }
    else if (profile == 4)
    {
        AddVisualTrianglePrimitive(mesh, {0.0f, 0.0f, 0.0f}, {0.045f, 0.10f, 0.025f}, {0.13f, 0.18f, 0.07f}, color, 0.98f);
    }
    else
    {
        AddVisualTrianglePrimitive(mesh, {0.0f, 0.0f, 0.0f}, {0.10f, 0.13f, 0.08f}, {0.17f, 0.20f, 0.12f}, color, 0.96f);
    }
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeExplosionResidueMesh(const XMFLOAT3& color, float variation)
{
    CpuMesh mesh;
    constexpr int segments = 64;
    constexpr int rings = 8;
    // Filled soot/dust footprint: density fades all the way to zero at the
    // irregular edge. No annular plate, radial cracks, or raised fake boards.
    mesh.vertices.push_back({{0,0,0},{color.x,color.y,color.z,0.42f}});
    for (int ring=1;ring<=rings;++ring)
    {
        const float r=static_cast<float>(ring)/rings;
        for (int i=0;i<=segments;++i)
        {
            const float angle=XM_2PI*static_cast<float>(i)/segments;
            const float edge=0.85f+0.085f*std::sin(angle*3.0f+variation)+
                0.045f*std::sin(angle*7.0f-variation*2.0f);
            const float x=std::cos(angle)*r*edge, z=std::sin(angle)*r*edge;
            const float mottling=0.72f+0.16f*std::sin(x*19.0f+z*13.0f+variation)*
                std::sin(z*23.0f-x*11.0f)+0.12f*std::sin(x*8.0f-z*6.0f);
            const float fade=1.0f-SmoothStep01(Clamp01((r-0.12f)/0.88f));
            const float alpha=0.52f*fade*fade*mottling;
            const float tint=0.92f+0.08f*std::sin(x*12.0f+z*9.0f);
            mesh.vertices.push_back({{x,0,z},{color.x*tint,color.y*tint,color.z*tint,alpha}});
        }
    }
    for (int i=0;i<segments;++i)
    {
        mesh.indices.push_back(0);
        mesh.indices.push_back(static_cast<uint16_t>(1+i));
        mesh.indices.push_back(static_cast<uint16_t>(2+i));
    }
    for (int ring=1;ring<rings;++ring)
        for (int i=0;i<segments;++i)
        {
            const uint16_t a=static_cast<uint16_t>(1+(ring-1)*(segments+1)+i);
            const uint16_t b=static_cast<uint16_t>(a+segments+1);
            for (uint16_t index : {a,static_cast<uint16_t>(a+1),static_cast<uint16_t>(b+1),a,static_cast<uint16_t>(b+1),b})
                mesh.indices.push_back(index);
        }
    return mesh;
}

CpuMesh MakeExplosionWaterMesh()
{
    CpuMesh mesh;
    constexpr int segments = 32;
    const auto crownPoint = [](float angle, float height)
    {
        const float scallop = 0.78f + 0.18f * std::sin(angle * 7.0f + 0.4f) + 0.12f * std::sin(angle * 11.0f);
        const float radius = height < 0.01f ? 0.18f : (height < 0.7f ? 0.33f : 0.48f);
        return XMFLOAT3{std::cos(angle) * radius, height * (height > 0.7f ? scallop : 1.0f), std::sin(angle) * radius};
    };
    for (int i = 0; i < segments; ++i)
    {
        const float a0 = XM_2PI * static_cast<float>(i) / segments;
        const float a1 = XM_2PI * static_cast<float>(i + 1) / segments;
        AddQuad(mesh, crownPoint(a0, 0.0f), crownPoint(a1, 0.0f), crownPoint(a1, 0.58f), crownPoint(a0, 0.58f),
            Color(0.40f, 0.67f, 0.80f), 0.42f);
        AddQuad(mesh, crownPoint(a0, 0.58f), crownPoint(a1, 0.58f), crownPoint(a1, 1.0f), crownPoint(a0, 1.0f),
            Color(0.78f, 0.91f, 0.96f), 0.30f);
    }
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeExplosionElectricRingMesh()
{
    CpuMesh mesh;
    constexpr int segments = 28;
    for (int i = 0; i < segments; ++i)
    {
        const float a0 = XM_2PI * static_cast<float>(i) / static_cast<float>(segments);
        const float a1 = XM_2PI * static_cast<float>(i + 1) / static_cast<float>(segments);
        AddQuad(mesh,
            {std::cos(a0) * 0.38f, 0.0f, std::sin(a0) * 0.38f},
            {std::cos(a1) * 0.38f, 0.0f, std::sin(a1) * 0.38f},
            {std::cos(a1) * 0.50f, 0.0f, std::sin(a1) * 0.50f},
            {std::cos(a0) * 0.50f, 0.0f, std::sin(a0) * 0.50f},
            Color(0.36f, 0.72f, 1.0f), 0.68f);
    }
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeTrollShockwaveMesh()
{
    CpuMesh mesh;
    constexpr int segments = 24;
    for (int i = 0; i < segments; ++i)
    {
        const float a0 = XM_2PI * static_cast<float>(i) / static_cast<float>(segments);
        const float a1 = XM_2PI * static_cast<float>(i + 1) / static_cast<float>(segments);
        AddQuad(mesh,
            {std::cos(a0) * 0.38f, 0.0f, std::sin(a0) * 0.38f},
            {std::cos(a1) * 0.38f, 0.0f, std::sin(a1) * 0.38f},
            {std::cos(a1) * 0.50f, 0.0f, std::sin(a1) * 0.50f},
            {std::cos(a0) * 0.50f, 0.0f, std::sin(a0) * 0.50f},
            Color(0.98f, 0.24f, 0.045f), 0.62f);
    }
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeTrollSweepTrailMesh()
{
    CpuMesh mesh;
    AddQuad(mesh,
        {-0.62f, -0.06f, 0.0f}, {0.58f, -0.10f, 0.0f},
        {0.42f, 0.14f, 0.0f}, {-0.48f, 0.10f, 0.0f},
        Color(0.92f, 0.20f, 0.035f), 0.28f);
    AddQuad(mesh,
        {-0.48f, -0.025f, 0.004f}, {0.46f, -0.045f, 0.004f},
        {0.32f, 0.065f, 0.004f}, {-0.38f, 0.050f, 0.004f},
        Color(1.0f, 0.62f, 0.12f), 0.72f);
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeFirstPersonHeavyTrailMesh()
{
    CpuMesh mesh;
    AddQuad(mesh,
        {-0.66f, -0.09f, 0.0f}, {0.64f, -0.14f, 0.0f},
        {0.43f, 0.16f, 0.0f}, {-0.50f, 0.11f, 0.0f},
        Color(0.92f, 0.15f, 0.025f), 0.22f);
    AddQuad(mesh,
        {-0.48f, -0.032f, 0.004f}, {0.48f, -0.055f, 0.004f},
        {0.31f, 0.055f, 0.004f}, {-0.36f, 0.040f, 0.004f},
        Color(1.0f, 0.58f, 0.10f), 0.68f);
    AddQuad(mesh,
        {-0.26f, -0.008f, 0.008f}, {0.27f, -0.014f, 0.008f},
        {0.17f, 0.015f, 0.008f}, {-0.21f, 0.012f, 0.008f},
        Color(1.0f, 0.96f, 0.76f), 0.92f);
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeFirstPersonThrustTrailMesh()
{
    CpuMesh mesh;
    AddQuad(mesh,
        {-0.10f, -0.042f, 0.0f}, {0.70f, -0.018f, 0.0f},
        {0.70f, 0.018f, 0.0f}, {-0.10f, 0.042f, 0.0f},
        Color(0.64f, 0.82f, 0.96f), 0.34f);
    AddQuad(mesh,
        {0.02f, -0.012f, 0.004f}, {0.78f, -0.005f, 0.004f},
        {0.78f, 0.005f, 0.004f}, {0.02f, 0.012f, 0.004f},
        Color(1.0f, 0.98f, 0.86f), 0.88f);
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeFirstPersonGuardFlashMesh()
{
    CpuMesh mesh;
    AddQuad(mesh,
        {-0.42f, -0.04f, 0.0f}, {0.42f, -0.04f, 0.0f},
        {0.30f, 0.08f, 0.0f}, {-0.30f, 0.08f, 0.0f},
        Color(0.68f, 0.78f, 0.88f), 0.34f);
    AddQuad(mesh,
        {-0.26f, -0.012f, 0.004f}, {0.26f, -0.012f, 0.004f},
        {0.18f, 0.025f, 0.004f}, {-0.18f, 0.025f, 0.004f},
        Color(1.0f, 0.94f, 0.70f), 0.78f);
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeHudQuadMesh(XMFLOAT3 color, float alpha = 1.0f)
{
    CpuMesh mesh;
    AddQuad(mesh, {-0.5f, -0.5f, 0.0f}, {0.5f, -0.5f, 0.0f}, {0.5f, 0.5f, 0.0f}, {-0.5f, 0.5f, 0.0f}, color, alpha);
    return mesh;
}

CpuMesh MakeWeatherRainDropMesh()
{
    CpuMesh mesh;
    // Three vertices across each row give the streak a bright core and fully
    // transparent sides. End rows also reach zero alpha, so neither the long
    // sides nor the caps can reveal a rectangular rain card against fog.
    struct RainRow
    {
        float y;
        float halfWidth;
        float alpha;
    };
    constexpr std::array<RainRow, 6> rows{{
        {-0.54f, 0.0200f, 0.00f},
        {-0.43f, 0.0280f, 0.14f},
        {-0.18f, 0.0215f, 0.38f},
        { 0.20f, 0.0130f, 0.50f},
        { 0.46f, 0.0055f, 0.14f},
        { 0.53f, 0.0004f, 0.00f},
    }};
    const XMFLOAT3 rainColor = Color(0.84f, 0.93f, 1.00f);
    const uint16_t base = static_cast<uint16_t>(mesh.vertices.size());
    for (const RainRow& row : rows)
    {
        mesh.vertices.push_back({{-row.halfWidth, row.y, 0.0f}, {rainColor.x, rainColor.y, rainColor.z, 0.0f}});
        mesh.vertices.push_back({{0.0f, row.y, -0.001f}, {rainColor.x, rainColor.y, rainColor.z, row.alpha}});
        mesh.vertices.push_back({{row.halfWidth, row.y, 0.0f}, {rainColor.x, rainColor.y, rainColor.z, 0.0f}});
    }
    for (uint16_t row = 0; row + 1 < static_cast<uint16_t>(rows.size()); ++row)
    {
        for (uint16_t column = 0; column < 2; ++column)
        {
            const uint16_t i0 = static_cast<uint16_t>(base + row * 3 + column);
            const uint16_t i1 = static_cast<uint16_t>(i0 + 1);
            const uint16_t i2 = static_cast<uint16_t>(i0 + 3);
            const uint16_t i3 = static_cast<uint16_t>(i2 + 1);
            mesh.indices.push_back(i0);
            mesh.indices.push_back(i2);
            mesh.indices.push_back(i3);
            mesh.indices.push_back(i0);
            mesh.indices.push_back(i3);
            mesh.indices.push_back(i1);
        }
    }
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeWeatherRainRippleMesh()
{
    CpuMesh mesh;
    // Rain no longer draws a pair of perfect UI-like circles.  Several broken,
    // slightly irregular arcs sit inside one footprint so the instance can be
    // stretched by the local wind and still read as a disturbance in the
    // painterly ocean surface.
    constexpr int segments = 48;
    const auto addBrokenBand = [&mesh](
        float baseRadius,
        float halfWidth,
        float phase,
        float gapThreshold,
        const XMFLOAT3& color,
        float alpha)
    {
        for (int i = 0; i < segments; ++i)
        {
            const float a0 = XM_2PI * static_cast<float>(i) / static_cast<float>(segments);
            const float a1 = XM_2PI * static_cast<float>(i + 1) / static_cast<float>(segments);
            const float mid = (a0 + a1) * 0.5f;
            const float arcMask =
                std::sin(mid * 2.0f + phase) * 0.50f +
                std::sin(mid * 7.0f - phase * 0.63f) * 0.31f +
                std::sin(mid * 13.0f + phase * 0.77f) * 0.19f;
            if (arcMask < gapThreshold)
            {
                continue;
            }

            const auto radiusAt = [=](float angle)
            {
                return baseRadius * (
                    1.0f +
                    std::sin(angle * 3.0f + phase) * 0.045f +
                    std::sin(angle * 7.0f - phase * 0.61f) * 0.022f);
            };
            const auto widthAt = [=](float angle)
            {
                return halfWidth * (0.78f + (std::sin(angle * 5.0f + phase) * 0.5f + 0.5f) * 0.22f);
            };
            const float r0 = radiusAt(a0);
            const float r1 = radiusAt(a1);
            const float w0 = widthAt(a0);
            const float w1 = widthAt(a1);
            AddQuad(
                mesh,
                {std::sin(a0) * (r0 - w0), 0.0f, std::cos(a0) * (r0 - w0)},
                {std::sin(a1) * (r1 - w1), 0.0f, std::cos(a1) * (r1 - w1)},
                {std::sin(a1) * (r1 + w1), 0.0f, std::cos(a1) * (r1 + w1)},
                {std::sin(a0) * (r0 + w0), 0.0f, std::cos(a0) * (r0 + w0)},
                color,
                alpha);
        }
    };
    addBrokenBand(0.43f, 0.044f, 0.71f, -0.34f, Color(0.68f, 0.82f, 0.88f), 0.30f);
    addBrokenBand(0.28f, 0.027f, 2.39f, -0.08f, Color(0.53f, 0.70f, 0.79f), 0.15f);
    addBrokenBand(0.51f, 0.020f, 4.13f, 0.24f, Color(0.74f, 0.86f, 0.90f), 0.12f);
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeWeatherStarMesh()
{
    CpuMesh mesh;
    AddDiscRing(mesh, 0.00f, 0.13f, Color(1.00f, 1.00f, 0.98f), 0.96f, Color(0.92f, 0.96f, 1.00f), 0.70f, 20);
    AddDiscRing(mesh, 0.13f, 0.34f, Color(0.92f, 0.96f, 1.00f), 0.70f, Color(0.68f, 0.80f, 1.00f), 0.20f, 20);
    AddDiscRing(mesh, 0.34f, 0.50f, Color(0.68f, 0.80f, 1.00f), 0.20f, Color(0.46f, 0.62f, 0.92f), 0.0f, 20);
    mesh.collisionBoxes.clear();
    return mesh;
}



void AddLightningRibbonSegment(CpuMesh& mesh, const XMFLOAT2& a, const XMFLOAT2& b, float halfWidth, const XMFLOAT3& color, float alpha)
{
    PirateRender::AddLightningRibbonSegmentCpu(mesh,a,b,halfWidth,color,alpha);
}

enum class WeatherLightningMeshLayer
{
    Glow,
    Core,
    Leader
};

CpuMesh MakeWeatherLightningBoltMesh(int variant, WeatherLightningMeshLayer layer = WeatherLightningMeshLayer::Core)
{
    CpuMesh mesh;
    const auto lightningNoise = [](int index, int salt)
    {
        const float value = std::sin(static_cast<float>(index) * 12.9898f + static_cast<float>(salt) * 78.233f) * 43758.5453f;
        return value - std::floor(value);
    };
    constexpr int kSegments = 11;
    std::array<XMFLOAT2, kSegments + 1> points{};
    points[0] = {0.0f, 0.52f};
    for (int i = 1; i <= kSegments; ++i)
    {
        const float t = static_cast<float>(i) / static_cast<float>(kSegments);
        const float broad = std::sin(t * 8.7f + variant * 1.73f) * (0.055f + t * 0.045f);
        const float fine = std::sin(t * 24.0f + variant * 4.11f) * 0.025f;
        const float step = (lightningNoise(i + variant * 19, 1331) - 0.5f) * (0.05f + t * 0.05f);
        points[static_cast<size_t>(i)] = {broad + fine + step, 0.52f - t * 1.04f};
    }
    for (int i = 0; i < kSegments; ++i)
    {
        const float taper = 1.0f - static_cast<float>(i) / static_cast<float>(kSegments) * 0.62f;
        const bool leaderSegment = i <= 3 + (variant & 1);
        if (layer == WeatherLightningMeshLayer::Glow)
        {
            AddLightningRibbonSegment(mesh, points[static_cast<size_t>(i)], points[static_cast<size_t>(i + 1)], 0.032f * taper, Color(0.34f, 0.52f, 1.0f), 0.16f);
        }
        else if (layer == WeatherLightningMeshLayer::Leader)
        {
            if (leaderSegment)
            {
                AddLightningRibbonSegment(mesh, points[static_cast<size_t>(i)], points[static_cast<size_t>(i + 1)], 0.0050f * taper, Color(0.56f, 0.69f, 0.96f), 0.52f);
            }
        }
        else
        {
            AddLightningRibbonSegment(mesh, points[static_cast<size_t>(i)], points[static_cast<size_t>(i + 1)], 0.0110f * taper, Color(0.70f, 0.84f, 1.0f), 0.64f);
            AddLightningRibbonSegment(mesh, points[static_cast<size_t>(i)], points[static_cast<size_t>(i + 1)], 0.0038f * taper, Color(0.98f, 1.0f, 1.0f), 1.0f);
        }
    }
    for (int branch = 0; branch < 3; ++branch)
    {
        const int rootIndex = 3 + branch * 2;
        const XMFLOAT2 root = points[static_cast<size_t>(rootIndex)];
        const float side = ((variant + branch) & 1) == 0 ? -1.0f : 1.0f;
        XMFLOAT2 previous = root;
        for (int segment = 1; segment <= 3; ++segment)
        {
            const float segmentT = static_cast<float>(segment) / 3.0f;
            const XMFLOAT2 next{
                root.x + side * segmentT * (0.13f + branch * 0.025f) + std::sin(segmentT * 7.0f + variant) * 0.018f,
                root.y - segmentT * (0.16f + branch * 0.035f)};
            if (layer == WeatherLightningMeshLayer::Glow)
            {
                AddLightningRibbonSegment(mesh, previous, next, 0.012f * (1.0f - segmentT * 0.55f), Color(0.30f, 0.48f, 1.0f), 0.10f);
            }
            else if (layer == WeatherLightningMeshLayer::Core)
            {
                AddLightningRibbonSegment(mesh, previous, next, 0.0038f * (1.0f - segmentT * 0.55f), Color(0.72f, 0.88f, 1.0f), 0.72f);
            }
            previous = next;
        }
    }
    mesh.collisionBoxes.clear();
    return mesh;
}


XMFLOAT2 Lerp2(const XMFLOAT2& a, const XMFLOAT2& b, float t)
{
    return XMFLOAT2{
        a.x + (b.x - a.x) * t,
        a.y + (b.y - a.y) * t};
}

XMFLOAT2 CubicBezier2(const XMFLOAT2& a, const XMFLOAT2& b, const XMFLOAT2& c, const XMFLOAT2& d, float t)
{
    const XMFLOAT2 ab = Lerp2(a, b, t);
    const XMFLOAT2 bc = Lerp2(b, c, t);
    const XMFLOAT2 cd = Lerp2(c, d, t);
    const XMFLOAT2 abc = Lerp2(ab, bc, t);
    const XMFLOAT2 bcd = Lerp2(bc, cd, t);
    return Lerp2(abc, bcd, t);
}

float Distance2(const XMFLOAT2& a, const XMFLOAT2& b)
{
    const float dx = b.x - a.x;
    const float dy = b.y - a.y;
    return std::sqrt(dx * dx + dy * dy);
}

void AppendBezierPath(std::vector<XMFLOAT2>& path, const XMFLOAT2& b, const XMFLOAT2& c, const XMFLOAT2& d, int steps)
{
    if (path.empty())
    {
        return;
    }

    const XMFLOAT2 a = path.back();
    for (int i = 1; i <= steps; ++i)
    {
        const float t = static_cast<float>(i) / static_cast<float>(std::max(1, steps));
        path.push_back(CubicBezier2(a, b, c, d, t));
    }
}

std::vector<XMFLOAT2> MakeBezierPath(const XMFLOAT2& a, const XMFLOAT2& b, const XMFLOAT2& c, const XMFLOAT2& d, int steps)
{
    std::vector<XMFLOAT2> points;
    points.reserve(static_cast<size_t>(std::max(1, steps)) + 1);
    points.push_back(a);
    AppendBezierPath(points, b, c, d, steps);
    return points;
}

void AddWindStrokeTube(
    CpuMesh& mesh,
    const std::vector<XMFLOAT2>& path,
    float baseRadius,
    const XMFLOAT3& colorA,
    const XMFLOAT3& colorB,
    float alpha,
    float progress0 = 0.0f,
    float progress1 = 1.0f,
    float radiusScale = 1.0f,
    float flagX = 2.0f)
{
    if (path.size() < 2)
    {
        return;
    }

    float total = 0.0f;
    for (size_t i = 1; i < path.size(); ++i)
    {
        total += Distance2(path[i - 1], path[i]);
    }
    if (total <= 0.0001f)
    {
        return;
    }

    // Eight sides keep the close-up silhouette round without changing the
    // authored centerline. Wind is a High-quality world-space effect, so the
    // smoother cross-section is preferable to a visibly hexagonal tube.
    constexpr int kSides = 8;
    const uint16_t base = static_cast<uint16_t>(mesh.vertices.size());
    const XMFLOAT2 flags{flagX, 0.0f};
    float walked = 0.0f;
    for (size_t i = 0; i < path.size(); ++i)
    {
        if (i > 0)
        {
            walked += Distance2(path[i - 1], path[i]);
        }

        const size_t tangentIndexA = i > 0 ? i - 1 : i;
        const size_t tangentIndexB = std::min(i + 1, path.size() - 1);
        const float dx = path[tangentIndexB].x - path[tangentIndexA].x;
        const float dy = path[tangentIndexB].y - path[tangentIndexA].y;
        const float length = std::sqrt(dx * dx + dy * dy);
        const float nx = length > 0.0001f ? -dy / length : 0.0f;
        const float ny = length > 0.0001f ? dx / length : 1.0f;
        const float localT = Clamp01(walked / total);
        const float progress = progress0 + (progress1 - progress0) * localT;
        const float body = std::max(0.0f, std::sin(localT * XM_PI));
        const float bodyShape = std::pow(body, 0.64f);
        // Static willow-leaf silhouette: broad middle and pointed ends on
        // the same straight axis. Alpha still fades the whole stroke at once.
        const float leafWidth = (i == 0 || i + 1 == path.size()) ? 0.0f : std::pow(body, 0.85f);
        const float radius = baseRadius * radiusScale * leafWidth;
        const float colorT = Clamp01(0.14f + bodyShape * 0.78f);
        const XMFLOAT3 color = LerpColor(colorA, colorB, colorT);

        for (int side = 0; side < kSides; ++side)
        {
            const float angle = static_cast<float>(side) / static_cast<float>(kSides) * XM_2PI;
            const float sideX = std::cos(angle);
            const float sideY = std::sin(angle);
            const float widthRadius = radius * (1.0f + std::abs(sideY) * 0.32f);
            const float depthRadius = radius * 0.58f;
            const XMFLOAT3 p{
                path[i].x + nx * sideX * widthRadius,
                path[i].y + ny * sideX * widthRadius,
                sideY * depthRadius};
            const float sideUv = static_cast<float>(side) / static_cast<float>(kSides - 1);
            mesh.vertices.push_back({p, {color.x, color.y, color.z, alpha}, {progress, sideUv}, flags});
        }
    }

    const int ringCount = static_cast<int>(path.size());
    for (int ring = 0; ring < ringCount - 1; ++ring)
    {
        for (int side = 0; side < kSides; ++side)
        {
            const uint16_t i0 = static_cast<uint16_t>(base + ring * kSides + side);
            const uint16_t i1 = static_cast<uint16_t>(base + ring * kSides + (side + 1) % kSides);
            const uint16_t i2 = static_cast<uint16_t>(base + (ring + 1) * kSides + side);
            const uint16_t i3 = static_cast<uint16_t>(base + (ring + 1) * kSides + (side + 1) % kSides);
            mesh.indices.push_back(i0);
            mesh.indices.push_back(i2);
            mesh.indices.push_back(i3);
            mesh.indices.push_back(i0);
            mesh.indices.push_back(i3);
            mesh.indices.push_back(i1);
        }
    }
}

CpuMesh MakeWindVisualStrokeMesh(float alpha, WindVisualStrokeKind kind)
{
    CpuMesh mesh;
    if (kind != WindVisualStrokeKind::Straight) return mesh;
    // One genuinely straight centerline. Do not reuse the former Straight
    // family: its three Bezier sub-strokes were curved and fanned apart.
    std::vector<XMFLOAT2> path;
    constexpr int segments = 32;
    path.reserve(segments + 1);
    for (int i = 0; i <= segments; ++i)
        path.push_back({-1.0f + 2.0f * static_cast<float>(i) / segments, 0.0f});
    // Keep a fine world-space stroke, but avoid the subpixel body observed
    // against bright sky in the first 2560x1600 sea comparison.
    AddWindStrokeTube(mesh, path, 0.032f,
        Color(0.78f, 0.86f, 0.91f), Color(0.94f, 0.97f, 0.98f),
        alpha * 0.80f, 0.0f, 1.0f, 1.0f, 2.0f);
    mesh.collisionBoxes.clear();
    mesh.editablePrimitives.clear();
    return mesh;
}

CpuMesh MakeSunMesh()
{
    CpuMesh mesh;
    // The solar photosphere is nearly white at gameplay exposure. Keep only a
    // restrained warm limb instead of the former saturated yellow coin.
    AddDiscRing(mesh, 0.0f, 0.45f, Color(1.00f, 1.00f, 0.96f), 1.0f, Color(1.00f, 0.96f, 0.76f), 1.0f, 96);
    AddDiscRing(mesh, 0.45f, 0.58f, Color(1.00f, 0.96f, 0.76f), 1.0f, Color(1.00f, 0.78f, 0.30f), 0.92f, 96);
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeSunGlowMesh()
{
    CpuMesh mesh;
    AddDiscRing(mesh, 0.0f, 0.25f, Color(1.00f, 0.99f, 0.90f), 0.28f, Color(1.00f, 0.94f, 0.68f), 0.20f, 96);
    AddDiscRing(mesh, 0.25f, 0.62f, Color(1.00f, 0.94f, 0.68f), 0.20f, Color(1.00f, 0.78f, 0.34f), 0.045f, 96);
    AddDiscRing(mesh, 0.62f, 1.0f, Color(1.00f, 0.78f, 0.34f), 0.045f, Color(1.00f, 0.64f, 0.22f), 0.0f, 96);
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeSunHaloMesh()
{
    CpuMesh mesh;
    // Monotonically decreasing forward scatter. A transparent centre followed
    // by a brighter annulus produced the visible synthetic donut.
    AddDiscRing(mesh, 0.0f, 0.28f, Color(1.00f, 0.96f, 0.72f), 0.085f, Color(1.00f, 0.90f, 0.54f), 0.066f, 112);
    AddDiscRing(mesh, 0.28f, 0.64f, Color(1.00f, 0.90f, 0.54f), 0.066f, Color(1.00f, 0.78f, 0.38f), 0.020f, 112);
    AddDiscRing(mesh, 0.64f, 1.0f, Color(1.00f, 0.78f, 0.38f), 0.020f, Color(1.00f, 0.70f, 0.32f), 0.0f, 112);
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeSunAtmosphereHaloMesh()
{
    CpuMesh mesh;
    AddDiscRing(mesh, 0.00f, 0.18f, Color(1.00f, 0.96f, 0.78f), 0.026f, Color(1.00f, 0.92f, 0.62f), 0.022f, 128);
    AddDiscRing(mesh, 0.18f, 0.44f, Color(1.00f, 0.92f, 0.62f), 0.022f, Color(1.00f, 0.82f, 0.46f), 0.013f, 128);
    AddDiscRing(mesh, 0.44f, 0.72f, Color(1.00f, 0.82f, 0.46f), 0.013f, Color(1.00f, 0.74f, 0.36f), 0.005f, 128);
    AddDiscRing(mesh, 0.72f, 1.0f, Color(1.00f, 0.74f, 0.36f), 0.005f, Color(1.00f, 0.70f, 0.32f), 0.0f, 128);
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeSunGlareMesh()
{
    CpuMesh mesh;
    AddDiscRing(mesh, 0.0f, 0.24f, Color(1.00f, 1.00f, 0.96f), 0.24f, Color(1.00f, 0.95f, 0.74f), 0.14f, 80);
    AddDiscRing(mesh, 0.24f, 0.58f, Color(1.00f, 0.95f, 0.74f), 0.14f, Color(1.00f, 0.84f, 0.48f), 0.035f, 80);
    AddDiscRing(mesh, 0.58f, 1.0f, Color(1.00f, 0.84f, 0.48f), 0.035f, Color(1.00f, 0.76f, 0.36f), 0.0f, 80);
    mesh.collisionBoxes.clear();
    return mesh;
}

void AddMoonLitSurface(CpuMesh& mesh, float phase, int segments = 72)
{
    constexpr float radius = 0.60f;
    phase -= std::floor(phase);
    if (phase < 0.03f || phase > 0.97f)
    {
        return;
    }

    const float phaseCos = std::cos(phase * XM_2PI);
    struct MoonRow
    {
        uint16_t left = 0;
        uint16_t right = 0;
    };
    std::vector<MoonRow> rows;
    rows.reserve(static_cast<size_t>(segments + 1));

    for (int i = 0; i <= segments; ++i)
    {
        const float rowT = static_cast<float>(i) / static_cast<float>(segments);
        const float y = -radius + rowT * radius * 2.0f;
        const float edge = std::sqrt(std::max(0.0f, radius * radius - y * y));
        float left = -edge;
        float right = edge;
        if (phase <= 0.5f)
        {
            left = phaseCos * edge;
        }
        else
        {
            right = -phaseCos * edge;
        }

        if (right - left <= 0.002f)
        {
            continue;
        }

        const float verticalBright = 1.0f - std::abs(y) / radius;
        const XMFLOAT3 lit = LerpColor(Color(0.73f, 0.78f, 0.88f), Color(0.94f, 0.96f, 1.00f), verticalBright * 0.70f);
        const uint16_t base = static_cast<uint16_t>(mesh.vertices.size());
        mesh.vertices.push_back({{left, y, 0.004f}, {lit.x, lit.y, lit.z, 0.98f}});
        mesh.vertices.push_back({{right, y, 0.004f}, {lit.x, lit.y, lit.z, 0.98f}});
        rows.push_back({base, static_cast<uint16_t>(base + 1)});
    }

    for (size_t i = 1; i < rows.size(); ++i)
    {
        const MoonRow& a = rows[i - 1];
        const MoonRow& b = rows[i];
        mesh.indices.push_back(a.left);
        mesh.indices.push_back(a.right);
        mesh.indices.push_back(b.right);
        mesh.indices.push_back(a.left);
        mesh.indices.push_back(b.right);
        mesh.indices.push_back(b.left);
    }
}

CpuMesh MakeMoonPhaseMesh(float phase)
{
    CpuMesh mesh;
    phase -= std::floor(phase);
    const float illumination = 0.5f - 0.5f * std::cos(phase * XM_2PI);
    AddDiscRing(mesh, 0.0f, 0.60f, Color(0.14f, 0.16f, 0.22f), 0.36f, Color(0.08f, 0.10f, 0.15f), 0.24f, 80);
    AddDiscRing(mesh, 0.56f, 0.62f, Color(0.70f, 0.76f, 0.90f), 0.22f + illumination * 0.18f, Color(0.46f, 0.52f, 0.68f), 0.0f, 80);
    AddMoonLitSurface(mesh, phase, 72);

    const float craterAlpha = 0.08f + illumination * 0.14f;
    const XMFLOAT3 crater = Color(0.38f, 0.43f, 0.53f);
    AddEllipseRing(mesh, {-0.18f, 0.18f, 0.008f}, {0.0f, 0.0f}, {0.070f, 0.045f}, crater, craterAlpha * 0.70f, crater, craterAlpha, 24);
    AddEllipseRing(mesh, {0.17f, 0.08f, 0.008f}, {0.0f, 0.0f}, {0.050f, 0.070f}, crater, craterAlpha * 0.60f, crater, craterAlpha, 24);
    AddEllipseRing(mesh, {-0.02f, -0.18f, 0.008f}, {0.0f, 0.0f}, {0.085f, 0.052f}, crater, craterAlpha * 0.55f, crater, craterAlpha, 24);
    AddEllipseRing(mesh, {0.28f, -0.22f, 0.008f}, {0.0f, 0.0f}, {0.038f, 0.030f}, crater, craterAlpha * 0.50f, crater, craterAlpha, 18);
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeMoonGlowMesh()
{
    CpuMesh mesh;
    AddDiscRing(mesh, 0.0f, 0.44f, Color(0.78f, 0.84f, 1.00f), 0.18f, Color(0.46f, 0.58f, 0.94f), 0.09f, 80);
    AddDiscRing(mesh, 0.44f, 1.0f, Color(0.46f, 0.58f, 0.94f), 0.09f, Color(0.18f, 0.28f, 0.62f), 0.0f, 80);
    mesh.collisionBoxes.clear();
    return mesh;
}

CpuMesh MakeMoonHaloMesh()
{
    CpuMesh mesh;
    AddDiscRing(mesh, 0.34f, 0.58f, Color(0.70f, 0.78f, 1.00f), 0.0f, Color(0.68f, 0.78f, 1.00f), 0.07f, 96);
    AddDiscRing(mesh, 0.58f, 1.0f, Color(0.68f, 0.78f, 1.00f), 0.07f, Color(0.30f, 0.42f, 0.90f), 0.0f, 96);
    mesh.collisionBoxes.clear();
    return mesh;
}

// Consume the real move-only CPU product so a second upload cannot reuse its
// allocation plan. A retained CPU copy is not proof of GPU upload success.
RenderMesh CreateFreshRenderMesh(
    PirateRender::FreshPreparedRenderMeshUploadCpu<CpuMesh> freshUpload,
    bool createPacketResource = false)
{
    if (!freshUpload.Factory().HasAllocationIdentity() ||
        freshUpload.Factory().kind != PirateRender::OriginalRenderMeshFactoryKindCpu::IndependentPair)
        throw std::runtime_error("Fresh mesh upload has no owned allocation plan.");
    RenderMesh mesh;
    auto& prepared = freshUpload.Prepared();
    CpuMesh& safeCpu = prepared.mesh;
    mesh.vertexCount = static_cast<UINT>(safeCpu.vertices.size());
    mesh.indexCount = static_cast<UINT>(safeCpu.indices.size());
    mesh.collisionBoxes = std::make_shared<const std::vector<MeshColliderBox>>(std::move(safeCpu.collisionBoxes));
    mesh.terrainTriangles = std::make_shared<const std::vector<MeshColliderTriangle>>(std::move(safeCpu.terrainTriangles));
    const auto& bounds = prepared.localBounds;
    mesh.localBoundsCenter = bounds.center;
    mesh.localBoundsMinY = bounds.minY;
    mesh.localBoundsMaxY = bounds.maxY;
    mesh.localBoundsRadius = bounds.radius;

    const auto checkBuffer = [&](HRESULT result, const char* kind, UINT bytes)
    {
        if (SUCCEEDED(result)) return;
        const HRESULT removed = g_renderer.device->GetDeviceRemovedReason();
        std::ostringstream details;
        details << "Failed to create " << kind << " buffer. HRESULT=0x" << std::hex
            << static_cast<unsigned long>(result) << " device_reason=0x" << static_cast<unsigned long>(removed)
            << std::dec << " bytes=" << bytes << " vertices=" << safeCpu.vertices.size()
            << " indices=" << safeCpu.indices.size();
        wchar_t module[32768]{};
        const DWORD moduleLength = GetModuleFileNameW(nullptr, module, static_cast<DWORD>(std::size(module)));
        if (moduleLength > 0 && moduleLength < std::size(module))
        {
            const auto logPath = std::filesystem::path(module).parent_path() /
                ("resource_failure_" + std::to_string(GetCurrentProcessId()) + ".log");
            std::ofstream log(logPath, std::ios::app);
            log << details.str() << '\n';
            ComPtr<IDXGIDevice> dxgi; ComPtr<IDXGIAdapter> adapter; DXGI_ADAPTER_DESC desc{};
            if (SUCCEEDED(g_renderer.device.As(&dxgi)) && SUCCEEDED(dxgi->GetAdapter(&adapter)) &&
                SUCCEEDED(adapter->GetDesc(&desc)))
            {
                char name[512]{};
                WideCharToMultiByte(CP_UTF8, 0, desc.Description, -1, name, sizeof(name), nullptr, nullptr);
                log << "adapter=" << name << " dedicated_video_bytes=" << desc.DedicatedVideoMemory << '\n';
            }
            void* frames[24]{};
            const USHORT count = CaptureStackBackTrace(0, static_cast<DWORD>(std::size(frames)), frames, nullptr);
            const auto base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
            for (USHORT i = 0; i < count; ++i)
                log << "frame=" << i << " address=" << frames[i] << " exe_relative=0x" << std::hex
                    << (reinterpret_cast<uintptr_t>(frames[i]) - base) << std::dec << '\n';
        }
        throw std::runtime_error(details.str());
    };
    auto resource = PirateRenderDX11::UploadDefaultMesh(g_renderer.device.Get(),
        {safeCpu.vertices.data(), safeCpu.vertices.size(), safeCpu.indices.data(), safeCpu.indices.size(),
            PirateRender::MeshIndexFormat::UInt16}, checkBuffer);
    // Transitional aliases keep unmigrated consumers working; only the factory
    // creates buffers. Register selected static/HUD assets before first draw.
    mesh.vertexBuffer = resource.vertices;
    mesh.indexBuffer = resource.indices;
    mesh.indexFormat = resource.indexFormat;
    mesh.originalBufferFactory = freshUpload.Factory();
    mesh.originalBufferPair = std::make_shared<const RenderMesh::OriginalBufferPair>(
        RenderMesh::OriginalBufferPair{mesh.originalBufferFactory.allocation,resource.vertices,resource.indices});
    if (createPacketResource) mesh.renderMeshLease = PirateRenderDX11::OwnMesh(std::move(resource), true);

    return mesh;
}

RenderMesh CreateRenderMesh(CpuMesh&& cpu, bool createPacketResource = false)
{
    return CreateFreshRenderMesh(
        PirateRender::PrepareFreshRenderMeshUploadCpu(std::move(cpu)),
        createPacketResource);
}

RenderMesh CreateRenderMesh(const CpuMesh& cpu)
{
    return CreateRenderMesh(CpuMesh(cpu));
}

// Opt-in at asset creation; no per-draw import is needed for these meshes.
#include "pirate_shared_packet_mesh_original85ex_cpu.h"
RenderMesh CreatePacketRenderMesh(CpuMesh cpu)
{
    struct Backend
    {
        using Result=RenderMesh;
        Result CreateRenderMesh(CpuMesh&& mesh,bool packet=false){return ::CreateRenderMesh(std::move(mesh),packet);}
    } backend;
    return PirateSharedPacketMeshOriginal85exCpu::CreatePacketRenderMesh(backend,std::move(cpu));
}

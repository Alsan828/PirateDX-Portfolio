// Camera-space hand pieces. Local +Y points back to the sleeve, +Z is the
// back of the hand, and the grip aperture runs across the knuckles (X).
struct CaptainHandSection
{
    XMFLOAT3 center;
    float width, depth;
};

template<size_t N>
void AddCaptainHandLoft(CpuMesh& mesh, const CaptainHandSection (&sections)[N])
{
    constexpr unsigned sides = 12;
    const auto base = static_cast<uint16_t>(mesh.vertices.size());
    const auto& skin = VoyageFigure::colors[16];
    for (size_t row = 0; row < N; ++row)
    {
        const auto& section = sections[row];
        const auto before = XMLoadFloat3(&sections[row ? row - 1 : 0].center);
        const auto after = XMLoadFloat3(&sections[row + 1 < N ? row + 1 : row].center);
        const auto tangent = XMVector3Normalize(after - before);
        const auto depth = XMVector3Normalize(XMVector3Cross(XMVectorSet(1,0,0,0), tangent));
        const auto across = XMVector3Cross(tangent, depth);
        for (unsigned j = 0; j < sides; ++j)
        {
            const float angle = (2.0f * kPi / sides) * j;
            const auto p = XMLoadFloat3(&section.center) + across * (section.width * std::sin(angle))
                + depth * (section.depth * std::cos(angle));
            XMFLOAT3 point;
            XMStoreFloat3(&point, p);
            const float tone = (0.97f + 0.03f * std::cos(angle)) / 255.0f;
            mesh.vertices.push_back({point, {skin[0]*tone, skin[1]*tone, skin[2]*tone, 1}});
        }
    }
    for (unsigned i = 0; i + 1 < N; ++i)
        for (unsigned j = 0; j < sides; ++j)
        {
            const uint16_t a = base + i*sides + j, b = base + i*sides + (j+1)%sides;
            const uint16_t c = a + sides, d = b + sides;
            mesh.indices.insert(mesh.indices.end(), {a,c,d, a,d,b});
        }
    const uint16_t last = base + (N-1)*sides;
    for (uint16_t j = 1; j+1 < sides; ++j)
        mesh.indices.insert(mesh.indices.end(), {base,uint16_t(base+j),uint16_t(base+j+1),
            last,uint16_t(last+j+1),uint16_t(last+j)});
}

CpuMesh MakeCaptainViewHand(bool left, bool fist, bool open)
{
    CpuMesh mesh;
    const CaptainHandSection palm[] = {
        {{0,-.038f,.023f},.047f,.022f}, {{0,-.020f,.029f},.061f,.031f},
        {{0, .023f,.030f},.062f,.032f}, {{0, .059f,.026f},.050f,.031f},
        {{0, .095f,.022f},.036f,.029f}, {{0, .116f,.022f},.034f,.028f}};
    AddCaptainHandLoft(mesh, palm);
    constexpr float fingerLength[] = {.96f,1.04f,.96f,.78f};
    for (int digit=0; digit<4; ++digit)
    {
        const float x = -.043f + digit*.029f;
        const float radius = .016f - digit*.0008f;
        const float reach = fingerLength[digit];
        // Separate knuckles and turn the fingertips back beneath the palm.
        // The grip keeps room for a handle. A push extends the same fingers.
        const float tipReach = open ? .118f : (fist ? .021f : .027f);
        const float padReach = open ? .111f : (fist ? .043f : .055f);
        const float tipDepth = open ? .011f : (fist ? -.016f : -.034f);
        const CaptainHandSection finger[] = {
            {{x,-.018f,.030f},radius,radius}, {{x,-.037f,.030f},radius*1.05f,radius},
            {{x,-(open?.066f:.058f)*reach,open?.026f:.018f},radius,radius*.91f},
            {{x,-(open?.090f:.065f)*reach,open?.019f:-.003f},radius*.89f,radius*.88f},
            {{x,-padReach*reach,open?.012f:-.026f},radius*.78f,radius*.79f},
            {{x,-tipReach*reach,tipDepth},radius*.48f,radius*.46f}};
        AddCaptainHandLoft(mesh, finger);
    }
    const CaptainHandSection thumb[] = {
        {{-.033f,.054f,.020f},.020f,.022f}, {{-.051f,.035f,.009f},.024f,.022f},
        {{open?-.074f:-.060f,.013f,-.006f},.021f,.018f},
        {{open?-.081f:-.056f,open?-.011f:-.008f,-.024f},.017f,.016f},
        {{open?-.080f:-.040f,-.024f,-.032f},.014f,.014f},
        {{open?-.078f:(fist?-.019f:-.030f),-.036f,-.031f},.009f,.009f}};
    AddCaptainHandLoft(mesh, thumb);
    if (left)
    {
        for (auto& vertex : mesh.vertices) vertex.position.x = -vertex.position.x;
        for (size_t i=0; i<mesh.indices.size(); i+=3) std::swap(mesh.indices[i+1], mesh.indices[i+2]);
    }
    return mesh;
}

CpuMesh MakeCaptainViewSleeve(const CharacterAppearance& appearance)
{
    CpuMesh mesh;
    AppendVoyageFigurePart(mesh, 5, appearance);
    // Place the center of the linen cuff at (0,-.30,0).
    for (auto& v : mesh.vertices) v.position.z += v.position.y * (.025f/.30f);
    return mesh;
}

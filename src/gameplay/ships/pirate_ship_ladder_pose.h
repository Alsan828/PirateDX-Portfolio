#pragma once

// A hanging chain of rigid crossbars. Segment lengths, rather than a lateral
// bulge applied to the whole ladder, determine the gravity-biased silhouette.
inline constexpr int kShipLadderNodes = 13;
inline constexpr int kShipLadderSamples = 193;
struct ShipLadderFrame
{
    XMFLOAT3 center{}, right{1,0,0}, up{0,1,0}, forward{0,0,1};
};
struct ShipLadderPose
{
    std::array<ShipLadderFrame,kShipLadderNodes> nodes;
    std::array<ShipLadderFrame,kShipLadderSamples> samples;
};
inline float ShipLadderReferenceY(int node)
{
    if(OwnShipIsWarship())
    {
        if(node==0)return ShipHullBoardingDeck(g_ownShipHullKind,1).y+.45f;
        if(node==12)return ShipHullBoardingLower(g_ownShipHullKind,1).y-.17f;
        return ShipHullBoardingLower(g_ownShipHullKind,1).y-.05f+
            (12-node)*ShipHullBoardingRungSpacing(g_ownShipHullKind);
    }
    if (node == 0) return pirate::fixed_ship::kBoardingDeck.y+0.45f;
    if (node == 12) return pirate::fixed_ship::kBoardingLower.y-0.16f;
    return pirate::fixed_ship::kBoardingLower.y-0.04f+(11-node)*pirate::fixed_ship::kBoardingRungSpacing;
}
inline XMFLOAT3 LadderAdd(XMFLOAT3 a, XMFLOAT3 b) { return {a.x+b.x,a.y+b.y,a.z+b.z}; }
inline XMFLOAT3 LadderScale(XMFLOAT3 a, float s) { return {a.x*s,a.y*s,a.z*s}; }
inline XMFLOAT3 LadderLerp(XMFLOAT3 a, XMFLOAT3 b, float t)
{
    return LadderAdd(LadderScale(a,1-t),LadderScale(b,t));
}
inline XMFLOAT3 LadderRotate(const ShipLadderFrame& f, XMFLOAT3 p)
{
    return LadderAdd(LadderAdd(LadderScale(f.right,p.x),LadderScale(f.up,p.y)),LadderScale(f.forward,p.z));
}
inline ShipLadderFrame LadderInterpolate(const ShipLadderFrame& a, const ShipLadderFrame& b, float t)
{
    return {LadderLerp(a.center,b.center,t),LadderLerp(a.right,b.right,t),
        LadderLerp(a.up,b.up,t),LadderLerp(a.forward,b.forward,t)};
}
inline XMFLOAT3 ShipSoftLadderAuthoredOffset(float y, int side)
{
    if(OwnShipIsWarship())return {};
    const float u = std::clamp((ShipLadderReferenceY(0)-y)/
        (ShipLadderReferenceY(0)-ShipLadderReferenceY(12)),0.0f,1.0f);
    const float arch = std::sin(XM_PI*u);
    return {side*(0.24f*u*u+0.24f*arch*arch),0,0.12f*u*std::sin(3.5f*u)};
}
inline ShipLadderPose MakeShipLadderPose(int side, float time, float wind, XMFLOAT3 localGravity)
{
    ShipLadderPose pose{};
    const float baseX = OwnShipIsWarship()?side*(ShipHullBoardingTop(g_ownShipHullKind,1).x-.55f):side*(pirate::fixed_ship::kBoardingLadder.x-0.50f);
    const float baseZ = ShipHullBoardingTop(g_ownShipHullKind,1).z;
    pose.nodes[0].center = {baseX,ShipLadderReferenceY(0),baseZ};
    const float phase = side < 0 ? 1.7f : 0.0f;
    for (int i = 1; i < kShipLadderNodes; ++i)
    {
        const float u = static_cast<float>(i)/12.0f;
        // Most of the weight hangs vertically. The first span clears the
        // gunwale; lower spans trail with a delay rather than moving in sync.
        const float outAngle = 0.20f*std::exp(-u*2.4f)+0.055f+
            (0.018f+0.020f*wind)*std::sin(time*0.88f-u*2.4f+phase);
        const float alongAngle = (0.028f+0.044f*wind)*
            std::sin(time*0.76f-u*2.8f+phase)+0.012f*std::sin(i*0.85f);
        const float length = ShipLadderReferenceY(i-1)-ShipLadderReferenceY(i);
        XMFLOAT3 direction{side*std::sin(outAngle)*std::cos(alongAngle),
            -std::cos(outAngle)*std::cos(alongAngle),std::sin(alongAngle)};
        // Let the lower spans hang toward world-down as the hull rolls. The
        // small outward floor represents the hull supporting the inward rope.
        direction = LadderAdd(direction,LadderScale(
            {localGravity.x,localGravity.y+1.0f,localGravity.z},0.15f+0.60f*u));
        direction.x = side*std::max(0.01f,side*direction.x);
        XMStoreFloat3(&direction,XMVector3Normalize(XMLoadFloat3(&direction)));
        pose.nodes[i].center = LadderAdd(pose.nodes[i-1].center,LadderScale(direction,length));
        // Different crossbar tilt and twist break the rigid parallel pattern.
        // The upper span carries load; the free lower end has more freedom.
        const float tilt = u*(0.085f*std::sin(i*1.31f+phase)+
            (0.040f+0.045f*wind)*std::sin(time*0.91f-u*3.8f+phase)-
            0.70f*std::atan2(localGravity.z,-localGravity.y));
        const float twist = u*(0.10f*std::sin(i*0.82f+phase)+
            (0.065f+0.075f*wind)*std::sin(time*0.68f-u*2.7f+phase));
        const XMMATRIX rotation = XMMatrixRotationX(tilt)*XMMatrixRotationY(twist);
        XMStoreFloat3(&pose.nodes[i].right,rotation.r[0]);
        XMStoreFloat3(&pose.nodes[i].up,rotation.r[1]);
        XMStoreFloat3(&pose.nodes[i].forward,rotation.r[2]);
    }
    const float top = ShipLadderReferenceY(0), bottom = ShipLadderReferenceY(12);
    for (int sample = 0; sample < kShipLadderSamples; ++sample)
    {
        const float y = top+(bottom-top)*sample/(kShipLadderSamples-1);
        int j = 0;
        while (j < 11 && y < ShipLadderReferenceY(j+1)) ++j;
        const float t = std::clamp((ShipLadderReferenceY(j)-y)/
            (ShipLadderReferenceY(j)-ShipLadderReferenceY(j+1)),0.0f,1.0f);
        const float ease = t*t*(3.0f-2.0f*t);
        ShipLadderFrame f = LadderInterpolate(pose.nodes[j],pose.nodes[j+1],ease);
        // Center follows constant-length chain spans. Only a little extra
        // rope slack sits between the bars, with zero offset at every knot.
        f.center = LadderLerp(pose.nodes[j].center,pose.nodes[j+1].center,t);
        const float slack = std::sin(XM_PI*t)*std::sin(XM_PI*t)*(0.010f+0.035f*j/11.0f);
        f.center.x += side*slack;
        pose.samples[sample] = f;
    }
    return pose;
}
inline const ShipLadderPose& CurrentShipLadderPose(int side)
{
    static std::array<ShipLadderPose,2> poses;
    static float lastTime = -1, lastWind = -1;
    static XMFLOAT3 lastGravity{};
    static ShipHullKind lastKind=ShipHullKind::Adventurer;
    const float wind = std::clamp(g_game.windStrength*0.75f+g_game.windGust*0.25f,0.0f,1.0f);
    XMFLOAT3 gravity;
    XMStoreFloat3(&gravity,XMVector3TransformNormal(XMVectorSet(0,-1,0,0),
        XMMatrixTranspose(ShipVisualRotationMatrix(g_game.shipYaw))));
    gravity.x = std::clamp(gravity.x,-0.16f,0.16f);
    gravity.z = std::clamp(gravity.z,-0.16f,0.16f);
    gravity.y = -std::sqrt(1.0f-gravity.x*gravity.x-gravity.z*gravity.z);
    if (lastTime != g_game.timeSeconds || lastWind != wind ||
        lastGravity.x != gravity.x || lastGravity.z != gravity.z || lastKind!=g_ownShipHullKind)
    {
        poses[0] = MakeShipLadderPose(-1,g_game.timeSeconds,wind,gravity);
        poses[1] = MakeShipLadderPose(1,g_game.timeSeconds,wind,gravity);
        lastTime = g_game.timeSeconds; lastWind = wind; lastGravity = gravity;lastKind=g_ownShipHullKind;
    }
    return poses[side < 0 ? 0 : 1];
}
inline XMFLOAT3 ShipSoftLadderBoardingOffset(float localY, int side)
{
    const float y = localY/kFixedShipAssetScale;
    const auto& pose = CurrentShipLadderPose(side);
    int j = 0;
    while (j < 11 && y < ShipLadderReferenceY(j+1)) ++j;
    const float t = std::clamp((ShipLadderReferenceY(j)-y)/
        (ShipLadderReferenceY(j)-ShipLadderReferenceY(j+1)),0.0f,1.0f);
    const XMFLOAT3 center = LadderLerp(pose.nodes[j].center,pose.nodes[j+1].center,t);
    const float baseX=OwnShipIsWarship()?side*(ShipHullBoardingTop(g_ownShipHullKind,1).x-.55f):side*(pirate::fixed_ship::kBoardingLadder.x-0.50f);
    return {(center.x-baseX)*kFixedShipAssetScale,
        (center.y-y)*kFixedShipAssetScale,(center.z-ShipHullBoardingTop(g_ownShipHullKind,1).z)*kFixedShipAssetScale};
}
inline float ShipSoftLadderSourceLocalY(float posedY, int side)
{
    float lo = ShipLadderReferenceY(12)*kFixedShipAssetScale;
    float hi = ShipLadderReferenceY(0)*kFixedShipAssetScale;
    for (int i = 0; i < 16; ++i)
    {
        const float mid = (lo+hi)*0.5f;
        if (mid+ShipSoftLadderBoardingOffset(mid,side).y < posedY) lo = mid;
        else hi = mid;
    }
    return (lo+hi)*0.5f;
}

struct ShipLadderBinding
{
    XMFLOAT3 offset{};
    AuthoredNormalTangent basis{};
    float fraction = 0;
    int sample = 0, node = -1, side = 1;
    int wetNode = 0;
    float wetFraction = 0, ropeAcross = 0;
};
inline ShipLadderBinding BindShipLadderVertex(const Vertex& vertex, AuthoredNormalTangent basis, bool rigid)
{
    ShipLadderBinding b;
    b.side = vertex.position.x < 0 ? -1 : 1;
    const float y = vertex.position.y;
    const XMFLOAT3 authored = ShipSoftLadderAuthoredOffset(y,b.side);
    XMFLOAT3 canonical = LadderAdd(vertex.position,LadderScale(authored,-1));
    const float baseX = OwnShipIsWarship()?b.side*(ShipHullBoardingTop(g_ownShipHullKind,1).x-.55f):b.side*(pirate::fixed_ship::kBoardingLadder.x-0.50f);
    const float baseZ = ShipHullBoardingTop(g_ownShipHullKind,1).z;
    if (rigid)
    {
        b.node = 11-static_cast<int>(std::clamp(std::round((y-ShipLadderReferenceY(11))/
            ShipHullBoardingRungSpacing(g_ownShipHullKind)),0.0f,10.0f));
        // Both the wooden bar and its knots use one rigid attachment frame.
        const XMFLOAT3 centerOffset = ShipSoftLadderAuthoredOffset(ShipLadderReferenceY(b.node),b.side);
        canonical = LadderAdd(vertex.position,LadderScale(centerOffset,-1));
        b.offset = {canonical.x-baseX,y-ShipLadderReferenceY(b.node),canonical.z-baseZ};
    }
    else
    {
        constexpr float h = 0.001f;
        const XMFLOAT3 slope = LadderScale(LadderAdd(ShipSoftLadderAuthoredOffset(y+h,b.side),
            LadderScale(ShipSoftLadderAuthoredOffset(y-h,b.side),-1)),0.5f/h);
        basis.normal.y += slope.x*basis.normal.x+slope.z*basis.normal.z;
        basis.tangent.x -= slope.x*basis.tangent.y;
        basis.tangent.z -= slope.z*basis.tangent.y;
        const float f = std::clamp((ShipLadderReferenceY(0)-y)/
            (ShipLadderReferenceY(0)-ShipLadderReferenceY(12))*(kShipLadderSamples-1),0.0f,
            static_cast<float>(kShipLadderSamples-1));
        b.sample = std::min(static_cast<int>(f),kShipLadderSamples-2);
        b.fraction = f-b.sample;
        b.offset = {canonical.x-baseX,0,canonical.z-baseZ};
    }
    b.basis = basis;
    b.wetNode = b.node >= 0 ? std::min(b.node,11) : 0;
    if (b.node < 0)
        while (b.wetNode < 11 && y < ShipLadderReferenceY(b.wetNode+1)) ++b.wetNode;
    b.wetFraction = b.node >= 0 ? 0.0f : std::clamp(
        (ShipLadderReferenceY(b.wetNode)-y)/
        (ShipLadderReferenceY(b.wetNode)-ShipLadderReferenceY(b.wetNode+1)),0.0f,1.0f);
    b.ropeAcross = std::clamp(0.5f+b.offset.z/1.12f,0.0f,1.0f);
    return b;
}

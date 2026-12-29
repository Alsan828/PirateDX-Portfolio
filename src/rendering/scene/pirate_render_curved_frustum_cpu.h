#pragma once

#include <DirectXMath.h>
#include <algorithm>
#include <cmath>
#include <limits>

namespace PirateRender
{
// The main camera owns this visual deformation for every render pass. The
// host publishes it after resolving that camera, before building any frustum.
// Physics and streaming continue to use the original world coordinates.
struct CurvedFrustumInputsCpu
{
    bool enabled = false;
    DirectX::XMFLOAT3 eye{}, right{1,0,0}, up{0,1,0}, forward{0,0,1};
    float projectionY = 1.0f;
    float projectionX = 1.0f;
};

inline CurvedFrustumInputsCpu curvedFrustumInputs{};

// Point form of WorldCurvatureMap in pirate_world_curvature_shader.h.
// Project this display position only; simulation, distance and aiming retain
// the original physical point. The caller supplies the same-frame camera.
inline DirectX::XMFLOAT3 CurvedWorldRenderPointCpu(const CurvedFrustumInputsCpu& input,
    DirectX::XMFLOAT3 point)
{
    if (!input.enabled) return point;
    const auto smoothstep = [](float low, float high, float value) {
        const float t = std::clamp((value-low)/(high-low), 0.0f, 1.0f);
        return t*t*(3.0f-2.0f*t);
    };
    const float horizontalX = point.x-input.eye.x;
    const float horizontalZ = point.z-input.eye.z;
    const float horizontalDistance = std::sqrt(horizontalX*horizontalX+horizontalZ*horizontalZ);
    const float rightX = input.right.x+0.0000001f;
    const float rightLength = std::sqrt(rightX*rightX+input.right.z*input.right.z);
    const float horizontalRightX = rightX/rightLength;
    const float horizontalRightZ = input.right.z/rightLength;
    const float crossX = horizontalX*horizontalRightX+horizontalZ*horizontalRightZ;
    const float radialDistance = std::max(horizontalDistance-70.0f, 0.0f);
    point.y -= radialDistance*radialDistance/32000.0f;
    point.y -= crossX*crossX/14000.0f*smoothstep(170.0f,430.0f,horizontalDistance);
    const DirectX::XMFLOAT3 relative{point.x-input.eye.x,point.y-input.eye.y,point.z-input.eye.z};
    const float z = relative.x*input.forward.x+relative.y*input.forward.y+relative.z*input.forward.z;
    const float x = relative.x*input.right.x+relative.y*input.right.y+relative.z*input.right.z;
    const float ndcX = x*input.projectionX/std::max(std::abs(z),0.0001f);
    const float screenArc = std::min(ndcX*ndcX,1.44f)*0.050f*smoothstep(120.0f,300.0f,z);
    const float screenDisplacement = screenArc*z/std::max(input.projectionY,0.0001f);
    point.x -= input.up.x*screenDisplacement;
    point.y -= input.up.y*screenDisplacement;
    point.z -= input.up.z*screenDisplacement;
    return point;
}

// A box variant keeps the authored-town second-stage cull useful while
// enclosing the same main-camera deformation, including camera roll.
inline bool ConservativeCurvedBoxCpu(const CurvedFrustumInputsCpu& input,
    const DirectX::XMFLOAT3& low, const DirectX::XMFLOAT3& high,
    DirectX::XMFLOAT3& curvedLow, DirectX::XMFLOAT3& curvedHigh)
{
    double lo[3] = {low.x,low.y,low.z}, hi[3] = {high.x,high.y,high.z};
    const double eye[3] = {input.eye.x,input.eye.y,input.eye.z};
    for (unsigned axis=0; axis<3; ++axis)
        if (!std::isfinite(lo[axis]) || !std::isfinite(hi[axis]) || !std::isfinite(eye[axis]) ||
            lo[axis]>hi[axis]) return false;
    const auto maximumAbsViewAxis = [&](const DirectX::XMFLOAT3& direction) {
        const double coefficient[3] = {direction.x,direction.y,direction.z};
        double minimum=0,maximum=0;
        for (unsigned axis=0; axis<3; ++axis)
        {
            const double a=(lo[axis]-eye[axis])*coefficient[axis];
            const double b=(hi[axis]-eye[axis])*coefficient[axis];
            minimum+=std::min(a,b);maximum+=std::max(a,b);
        }
        return std::max(std::abs(minimum),std::abs(maximum));
    };
    const double dx=std::max(std::abs(lo[0]-eye[0]),std::abs(hi[0]-eye[0]));
    const double dz=std::max(std::abs(lo[2]-eye[2]),std::abs(hi[2]-eye[2]));
    const double radialDistance=std::max(std::hypot(dx,dz)-70.0,0.0);
    lo[1]-=radialDistance*radialDistance/32000.0;
    // Cross-view drop uses the normalized horizontal main-camera right,
    // independent of world Y. Degenerate right-XZ falls back to a direction-
    // independent planar bound so every shader fallback remains enclosed.
    const float shaderRightX=input.right.x+0.0000001f;
    const double rightLength=std::hypot(double(shaderRightX),double(input.right.z));
    const double maxAbsCross=rightLength>0.000001 ? maximumAbsViewAxis({
        static_cast<float>(shaderRightX/rightLength),0.0f,
        static_cast<float>(input.right.z/rightLength)}) : std::hypot(dx,dz);
    lo[1]-=maxAbsCross*maxAbsCross/14000.0;

    const double projectionY=std::abs(double(input.projectionY));
    if (!std::isfinite(projectionY) || projectionY<0.0001) return false;
    const double screenDisplacement=0.072*maximumAbsViewAxis(input.forward)/projectionY;
    const double up[3]={input.up.x,input.up.y,input.up.z};
    float resultLow[3]{},resultHigh[3]{};
    constexpr double limit=double(std::numeric_limits<float>::max())*0.25;
    for (unsigned axis=0; axis<3; ++axis)
    {
        const double padding=std::abs(up[axis])*screenDisplacement+0.10;
        lo[axis]-=padding;hi[axis]+=padding;
        if (!std::isfinite(lo[axis]) || !std::isfinite(hi[axis]) ||
            std::abs(lo[axis])>limit || std::abs(hi[axis])>limit) return false;
        resultLow[axis]=std::nextafter(static_cast<float>(lo[axis]),-std::numeric_limits<float>::infinity());
        resultHigh[axis]=std::nextafter(static_cast<float>(hi[axis]),std::numeric_limits<float>::infinity());
    }
    curvedLow={resultLow[0],resultLow[1],resultLow[2]};
    curvedHigh={resultHigh[0],resultHigh[1],resultHigh[2]};
    return true;
}

// Bound the union of the original sphere and every point after the shared
// visual curve. Including the original keeps this safe for special shaders
// that intentionally opt out. Fades are bounded by one, so no sampling of a
// nonlinear curve or assumption about the object's vertex density is needed.
inline bool ConservativeCurvedSphereCpu(const CurvedFrustumInputsCpu& input,
    const DirectX::XMFLOAT3& center, float radius,
    DirectX::XMFLOAT3& curvedCenter, float& curvedRadius)
{
    const auto length = [](const DirectX::XMFLOAT3& value) {
        return std::sqrt(double(value.x)*value.x + double(value.y)*value.y + double(value.z)*value.z);
    };
    const double dx = double(center.x)-input.eye.x;
    const double dy = double(center.y)-input.eye.y;
    const double dz = double(center.z)-input.eye.z;
    const double r = std::max(double(radius), 0.0);
    const double radialDistance = std::max(std::hypot(dx,dz)+r-70.0, 0.0);
    const double radialDrop = radialDistance*radialDistance/32000.0;

    const float shaderRightX=input.right.x+0.0000001f;
    const double rightLength=std::hypot(double(shaderRightX),double(input.right.z));
    const double maxAbsCross=rightLength>0.000001 ?
        std::abs((dx*shaderRightX+dz*input.right.z)/rightLength)+r : std::hypot(dx,dz)+r;
    const double worldDrop = radialDrop+maxAbsCross*maxAbsCross/14000.0;

    // The former NDC arc is now expressed along the shared main-camera up
    // vector: at most 1.44*0.05*viewZ/projectionY. Bound both signs, retaining
    // conservatism even for a sphere crossing behind the main camera.
    const double maxAbsViewZ = std::abs(dx*input.forward.x+dy*input.forward.y+dz*input.forward.z) +
        r*length(input.forward) + std::abs(double(input.forward.y))*worldDrop;
    const double projectionY = std::abs(double(input.projectionY));
    if (!std::isfinite(projectionY) || projectionY<0.0001) return false;
    const double screenDisplacement = 0.072*maxAbsViewZ/projectionY*length(input.up);
    const double newY = double(center.y)-worldDrop*0.5;
    const double newRadius = r+worldDrop*0.5+screenDisplacement+0.10;
    constexpr double limit = double(std::numeric_limits<float>::max())*0.25;
    if (!std::isfinite(newY) || !std::isfinite(newRadius) ||
        std::abs(newY)>limit || newRadius>limit) return false;

    curvedCenter = {center.x,static_cast<float>(newY),center.z};
    curvedRadius = static_cast<float>(newRadius);
    return true;
}
} // namespace PirateRender

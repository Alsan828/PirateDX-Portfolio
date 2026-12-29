#pragma once
// Original immutable PSKIN001 streams and calibrated bones. No DX11 COM,
// mutable actor pose, resource upload or scene epoch is introduced here.
#include <DirectXMath.h>
#include <array>
#include <cstdint>
#include <string>
#include <vector>
using DirectX::XMFLOAT2;
using DirectX::XMFLOAT3;
using DirectX::XMFLOAT4;
using DirectX::XMFLOAT4X4;

struct PolygonSkinVertex
{
    XMFLOAT3 position, normal;
    XMFLOAT4 tangent;
    XMFLOAT2 uv;
    std::array<uint16_t, 8> bones;
    std::array<float, 8> weights;
};
static_assert(sizeof(PolygonSkinVertex) == 96, "PSKIN001 vertex layout");
struct PolygonSkinBone
{
    std::string name;
    int parent = -1, cube = -1;
    XMFLOAT3 position;
    XMFLOAT4 rotation, calibrated;
    XMFLOAT4X4 inverseBind;
    // Derived from the immutable native bind data, not serialized.
    XMFLOAT4 bindModelRotation{0,0,0,1}, nativeCalibrated{0,0,0,1};
    XMFLOAT3 aimLocalAxis{0,0,0};
    int aimCubeChild = -1;
    XMFLOAT3 curlAxisParent{0,0,0};
    float relaxedCurl = 0, fistCurl = 0;
    int thumbHand = -1;
    XMFLOAT3 thumbEnd{}, thumbContactBind{};
};

struct PolygonSkinAsset
{
    std::vector<PolygonSkinBone> bones;
    std::vector<PolygonSkinVertex> bind;
    std::vector<uint16_t> indices;
    int hand = -1;
    XMFLOAT3 rightPalmHandLocal{}; // Mid-palm relative to native hand pivot.
};

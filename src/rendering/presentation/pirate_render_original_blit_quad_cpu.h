#pragma once

// Original indexed fullscreen blit source, shared by the existing DX11 blit/
// fire draws and native preparation. No view, scene or content-ready proof.
#include <array>
#include <cstddef>
#include <cstdint>

namespace PirateRender
{
inline constexpr std::array<float,16> kOriginalBlitQuadVerticesCpu{
    -1.0f,-1.0f,0.0f,1.0f,
    -1.0f, 1.0f,0.0f,0.0f,
     1.0f, 1.0f,1.0f,0.0f,
     1.0f,-1.0f,1.0f,1.0f};
inline constexpr std::array<std::uint16_t,6> kOriginalBlitQuadIndicesCpu{0,1,2,0,2,3};
inline constexpr std::size_t kOriginalBlitVertexStrideCpu=4*sizeof(float);
inline constexpr std::size_t kOriginalBlitVertexBytesCpu=sizeof(kOriginalBlitQuadVerticesCpu);
inline constexpr std::size_t kOriginalBlitIndexBytesCpu=sizeof(kOriginalBlitQuadIndicesCpu);
static_assert(sizeof(float)==4 && sizeof(std::uint16_t)==2);
static_assert(kOriginalBlitVertexStrideCpu==16 && kOriginalBlitVertexBytesCpu==64 &&
    kOriginalBlitIndexBytesCpu==12 && kOriginalBlitQuadIndicesCpu.size()==6);
} // namespace PirateRender

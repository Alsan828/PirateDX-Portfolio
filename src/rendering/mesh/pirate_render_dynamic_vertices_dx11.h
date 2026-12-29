#pragma once

#include "pirate_render_dynamic_vertices.h"
#include "diagnostics/performance/pirate_rebuild_observation.h"
#include <d3d11.h>
#include <cstring>

namespace PirateRenderDX11
{
// Immediate-context upload. Preserve WRITE_DISCARD renaming and return the
// original Map result so each caller keeps its existing throw/fallback policy.
inline HRESULT UploadDiscardMeshVertices(ID3D11DeviceContext* context, ID3D11Buffer* buffer,
    const PirateRender::DynamicMeshVertexUpdate& input)
{
    if (!context || !buffer || !input.IsValid()) return E_INVALIDARG;
    const auto byteSize = input.ByteSize();
    D3D11_BUFFER_DESC description{};
    buffer->GetDesc(&description);
    if (description.Usage != D3D11_USAGE_DYNAMIC ||
        !(description.BindFlags & D3D11_BIND_VERTEX_BUFFER) ||
        !(description.CPUAccessFlags & D3D11_CPU_ACCESS_WRITE) || description.ByteWidth < byteSize)
        return E_INVALIDARG;

    // Empty updates still preserve the legacy Map/Unmap behavior.
    D3D11_MAPPED_SUBRESOURCE mapped{};
    const bool observe=SceneRebuildObservation::active;
    const auto begin=observe?SceneRebuildObservation::Clock::now():SceneRebuildObservation::Clock::time_point{};
    const HRESULT result = context->Map(buffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
    const auto mappedAt=observe?SceneRebuildObservation::Clock::now():SceneRebuildObservation::Clock::time_point{};
    if (FAILED(result)) {
        if(observe) {
            auto& counters=SceneRebuildObservation::current;
            ++counters.meshMapCalls;++counters.meshMapFailures;
            counters.meshMapMs+=std::chrono::duration<double,std::milli>(mappedAt-begin).count();
        }
        return result;
    }
    if (byteSize) std::memcpy(mapped.pData, input.vertices, byteSize);
    context->Unmap(buffer, 0);
    if(observe) {
        const auto end=SceneRebuildObservation::Clock::now();
        auto& counters=SceneRebuildObservation::current;
        ++counters.meshMapCalls;counters.meshUploadedVertices+=input.vertexCount;counters.meshUploadedBytes+=byteSize;
        counters.meshMapMs+=std::chrono::duration<double,std::milli>(mappedAt-begin).count();
        counters.meshPackUnmapMs+=std::chrono::duration<double,std::milli>(end-mappedAt).count();
    }
    return result;
}
}

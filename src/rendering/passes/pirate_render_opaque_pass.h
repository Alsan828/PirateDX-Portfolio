#pragma once

namespace PirateRender
{
// This local static-mesh slice borrows three attachments from the enclosing
// scene. The frame owner clears them; this pass reads their existing contents
// and leaves its writes available to later draws. No attachment is owned here.
enum class AttachmentLoadOp { Load, Clear, Discard };
enum class AttachmentStoreOp { Store, Discard };
// View formats shared by the DX11 main-scene owner and the DX12 authored
// preview. A D24S8 view uses a typeless R24G8 resource when needed.
enum class AttachmentFormat { Rgba16Float, Rgba8Unorm, D24UnormS8Uint };

struct OpaqueMeshAttachmentUse
{
    AttachmentFormat format = AttachmentFormat::Rgba16Float;
    AttachmentLoadOp load = AttachmentLoadOp::Load;
    AttachmentStoreOp store = AttachmentStoreOp::Store;
};

// Pixel output 0 is sceneColor, output 1 is stylizedNormalMask, and sceneDepth
// is tested and written. This does not describe reflections, UI or a full frame.
struct OpaqueMeshPassDescription
{
    float width = 0.0f;
    float height = 0.0f;
    OpaqueMeshAttachmentUse sceneColor{AttachmentFormat::Rgba16Float};
    OpaqueMeshAttachmentUse stylizedNormalMask{AttachmentFormat::Rgba8Unorm};
    OpaqueMeshAttachmentUse sceneDepth{AttachmentFormat::D24UnormS8Uint};
};
}

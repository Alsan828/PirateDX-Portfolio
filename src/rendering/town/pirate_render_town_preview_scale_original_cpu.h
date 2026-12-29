#pragma once

// The published Goldenwake GWALK/GBUILD/GWLIT assets bake this metre-to-world
// conversion at 0.4002247191011236. Keep it independent of character size:
// changing the captain's visual scale must not invalidate town geometry,
// lighting, collision, or the matching asset-scale checks during startup.
inline constexpr float kTownPreviewScale = 0.4002247191011236f;

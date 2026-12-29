#pragma once

// Native Polygon finger joints. The .001 suffix identifies the mirrored hand.
// Angles are radians added to the source rest rotation, never bone translations.
struct PolygonFingerCurlProfile { const char* name; float relaxed, fist; };
constexpr PolygonFingerCurlProfile kPolygonFingerCurls[]{
    {"Thumb_01", 0.08f, 0.80f},
    {"Thumb_02", 0.10f, 0.65f},
    {"IndexFinger_01", 0.12f, 1.10f},
    {"IndexFinger_02", 0.22f, 1.55f},
    {"IndexFinger_03", 0.12f, 1.05f},
    {"Finger_01", 0.18f, 1.18f},
    {"Finger_02", 0.28f, 1.50f},
    {"Finger_03", 0.16f, 0.95f},
};

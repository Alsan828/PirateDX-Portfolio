#pragma once
#include <string>
#include <string_view>

namespace DeckWater
{
// Fold just the residency flag after the settled near-material edits. The
// wake map origin, scale, all five histories and the actual texture reads stay live.
inline std::string ActiveWakeSource(std::string deckNear)
{
    constexpr std::string_view field = R"WAKE(float4 wakeWaveMapParams;)WAKE";
    constexpr std::string_view fixed = R"WAKE(float4 contactWakeWave;
#define wakeWaveMapParams float4(contactWakeWave.xyz,1.0f)
)WAKE";
    const auto at = deckNear.find(field);
    if (at == std::string::npos || deckNear.find(field, at + field.size()) != std::string::npos) return {};
    deckNear.replace(at, field.size(), fixed);
    return deckNear;
}
// Start from the live water material. Specialize the low camera swell
// and wind-driven crest edge only. Keep ship, shore and wake masks intact.
inline std::string Source(std::string source)
{
    struct Edit { std::string_view begin, through, replacement; size_t count; };
    constexpr Edit edits[] = {
        {R"DECK(float3 OceanSeascapeOpticalHeights)DECK", {}, R"DECK(float2 OceanSeascapeOpticalHeights)DECK", 2},
        {R"DECK(,bool aerialSwell))DECK", {}, R"DECK())DECK", 2},
        {R"DECK(,aerialSwell))DECK", {}, R"DECK())DECK", 5},
        {R"DECK(bands.z==0.0f)return float3(0,0,0);)DECK", {}, R"DECK(bands.z==0.0f)return float2(0,0);)DECK", 1},
        {R"DECK((waterObjectParams.y>1.5f||aerialSwell))DECK", {}, R"DECK(waterObjectParams.y>1.5f)DECK", 1},
        {R"DECK(    // sharedBands.y is the already evaluated first octave.)DECK",
         R"DECK(    return float3(height,opticalHeight,swellHeight);)DECK",
         R"DECK(    return float2(height,opticalHeight);)DECK", 1},
        {R"DECK(    // Height protects deck views; ray elevation protects oblique/horizon views.)DECK",
         R"DECK(    const bool openWorldSea = waterObjectParams.y > 0.5f && waterObjectParams.w == 2800.0f;)DECK",
         R"DECK(    const float overheadFilter = 0.0f;
    const float resolvedOverheadDetail = 1.0f;
    const float distantFlightRelief = 0.0f;
    const bool openWorldSea = waterObjectParams.y > 0.5f && waterObjectParams.w == 2800.0f;)DECK", 1},
        {R"DECK(    bool aerialSwell = cinematicLook > 0.5f && openWorldSea && eyeAboveSea > 32.0f;)DECK",
         R"DECK(    float3 pixelHeights=OceanSeascapeOpticalHeights()DECK", R"DECK(
    float2 pixelHeights=OceanSeascapeOpticalHeights()DECK", 1},
        {R"DECK(    // R15. Keep resolved swell in the reflection)DECK",
         R"DECK(    float3 waveNormal = normalize(float3(-opticalSlope.x, 1.0f, -opticalSlope.y));)DECK",
         R"DECK(    float3 waveNormal = normalize(float3(-opticalSlope.x, 1.0f, -opticalSlope.y));)DECK", 1},
        {R"DECK(    float aerialSwellWeight=0.0f;)DECK",
         R"DECK(    float2 opticalDetailSlope=clamp(float2()DECK",
         R"DECK(    float2 opticalDetailSlope=clamp(float2()DECK", 1},
        {R"DECK(    [branch] if (aerialSwell))DECK", R"DECK(    refraction *= waterBodyShadow;)DECK",
         R"DECK(    refraction *= waterBodyShadow;)DECK", 1},
        {R"DECK(        currentBreakerLayer=sourceCap;)DECK", {}, R"DECK(        // Only exposed crests in a developed wind sea recruit new air.
        // Fade inside the deck material before handing off to the general PS.
        float lipWind=smoothstep(.47f,.89f,waterLightingParams.x+.16f*roughSea)*
            (1.f-smoothstep(15.f,31.f,eyeAboveSea))*(1.f-smoothstep(.115f,.48f,crestFootprint));
        [branch] if(lipWind>.001f && crestWhiteGate>0.f) {
            float tip=capSupport*positiveNaturalHeight*steepFace*smoothstep(.04f,.94f,ridgeGate)*(.34f+.66f*leeFace);
            float thickness=max(sourceCap,tip);
            [branch] if(thickness+foamTrail>.003f) {
                // Rip the thin shoulder into fingers that stay attached to
                // the crest. The coarser field survives grazing angles.
                float2 sheetCoord=float2(crestAlongWind,crestAcrossWind);
                float lobes=FoamNoise2D(sheetCoord*float2(.93f,.58f)+11.67f);
                float2 twist=float2(.78f*sheetCoord.x+.626f*sheetCoord.y,.78f*sheetCoord.y-.626f*sheetCoord.x);
                twist+=float2(.49f*lobes,.28f*crestAppearance.y+.50f*filteredPixelDetailHeight);
                float cut=FoamNoise2D(twist*float2(3.51f,2.93f));
                float small=1.f-smoothstep(.037f,.189f,crestFootprint);
                float lipOpen=smoothstep(.30f,.69f,lerp(.5f,cut,small)+.56f*(lobes-.5f)+.25f*(crestAppearance.x-.5f));
                float lacing=(1.f-smoothstep(.038f,.175f,abs(cut-.52f)))*small;
                float fringe=(.19f+.86f*lipOpen+.26f*lacing)*(.35f+.65f*groupEnergy);
                float whiteEdge=max(sourceCap*(.93f+1.21f*lipOpen),tip*fringe*2.35f);
                sourceCap=lerp(sourceCap,whiteEdge,lipWind);
                tornWash+=foamTrail*lipWind*lipOpen*(.13f+.28f*lacing)*1.5f;
            }
        }
        currentBreakerLayer=sourceCap;)DECK", 1},
    };
    for (const auto& edit : edits) {
        size_t at = 0;
        for (size_t i = 0; i < edit.count; ++i) {
            at = source.find(edit.begin, at);
            if (at == std::string::npos) return {};
            size_t end = at + edit.begin.size();
            if (!edit.through.empty()) {
                end = source.find(edit.through, end);
                if (end == std::string::npos) return {};
                end += edit.through.size();
            }
            source.replace(at, end - at, edit.replacement);
            at += edit.replacement.size();
        }
        if (source.find(edit.begin, at) != std::string::npos) return {};
    }
    return source;
}
}

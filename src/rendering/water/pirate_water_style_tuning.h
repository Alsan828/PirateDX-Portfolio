#pragma once

// Included after WaterRenderLook and XMFLOAT4 are available. These visual
// controls live only in this process; they are never written to game saves.
namespace WaterStyleTuning
{
struct InkWashSettings
{
    float paperShare=.65f, density=1.42f, scale=36.0f, wetEdge=.63f;
    float dryBrush=.70f, fibre=.022f, strength=1.0f, reflection=.10f;
    float wake=1.42f, impact=1.20f, exit=1.35f, decay=12.0f, spread=.88f, detail=1.0f;
    float trailInk=1.0f, trailWidth=1.0f, dropletInk=1.0f, dropletSize=1.0f;
};

struct InkWashControl
{
    const char* key;
    const char* label;
    float InkWashSettings::*member;
    float minimum, maximum;
    const char* help;
};

inline constexpr InkWashControl inkWashControls[] = {
    {"paperShare", "Paper reserve", &InkWashSettings::paperShare, 0, 1, "Higher values leave gentler waves as blank paper."},
    {"density", "Ink density", &InkWashSettings::density, 0, 2, "Depth and concentration of the dark wash."},
    {"scale", "Ink mass scale (m)", &InkWashSettings::scale, 4, 80, "World size of the broad ink shapes."},
    {"wetEdge", "Wet edge width", &InkWashSettings::wetEdge, 0, 1, "Width of the soft bleeding edge."},
    {"dryBrush", "Dry brush breaks", &InkWashSettings::dryBrush, 0, 1, "Paper showing through the edges of waves and foam."},
    {"fibre", "Paper fibre", &InkWashSettings::fibre, 0, .3f, "Subtle grain on nearby water."},
    {"strength", "Ink wash strength", &InkWashSettings::strength, 0, 1, "Blend the ink material and its event marks into the existing water."},
    {"reflection", "Reflection retention", &InkWashSettings::reflection, 0, 1, "Keep some real reflection and transmitted light inside ink marks."},
    {"wake", "Wake brush strength", &InkWashSettings::wake, 0, 2, "Pigment in the wake core, the narrow strands and the spreading edges."},
    {"impact", "Cannon ink bloom", &InkWashSettings::impact, 0, 2, "Ink and paper contrast at real water impacts."},
    {"exit", "Colossus broken wash", &InkWashSettings::exit, 0, 2, "Broad torn ink around real emergence contacts."},
    {"decay", "Ink mark lifetime (s)", &InkWashSettings::decay, .5f, 22, "How long deposited wake strokes and splash spots stay on the paper."},
    {"spread", "Ink bloom spread", &InkWashSettings::spread, .5f, 3, "Extent of the ink stain around each water contact."},
    {"detail", "Near detail strength", &InkWashSettings::detail, 0, 1, "Fine dry brush and paper grain in close views."},
    {"trailInk", "Lasting wake ink strength", &InkWashSettings::trailInk, 0, 2, "Strength of the retained stern brush strokes. Zero hides them."},
    {"trailWidth", "Lasting wake width", &InkWashSettings::trailWidth, .35f, 2, "Width multiplier for the retained stern strokes."},
    {"dropletInk", "Droplet ink strength", &InkWashSettings::dropletInk, 0, 2, "Concentration of ink dots left by landing droplets. Zero hides them."},
    {"dropletSize", "Droplet ink size", &InkWashSettings::dropletSize, .35f, 2, "Size multiplier for the small landing stains."}
};
inline constexpr const char* inkPaletteNames[]={"Dense ink", "Dilute ink", "White paper", "Dry-brush paper"};
inline constexpr bool IsInkWash(int look)
{
    return look==static_cast<int>(WaterRenderLook::InkWash);
}

struct Settings
{
    XMFLOAT4 optical;  // slope, macro filtering, roughness bias, Fresnel match
    XMFLOAT4 lighting; // body blend, sky match, facet highlights, glitter
    XMFLOAT4 accents;  // crest transmission, solar path, illustration strength, pattern scale
    XMFLOAT3 bodyColor{0.0f,0.09f,0.18f}; // Linear RGB; matches the original water body.
    std::array<XMFLOAT3,4> palette{}; // Linear RGB, before the shared body-color offset.
    XMFLOAT4 illustration{1.0f,.80f,1.0f,1.0f}; // palette, band hardness, strokes, graphic foam
    float ghostIntensity=2.5f, ghostWake=1.2f, ghostImpact=2.4f, ghostExit=1.8f;
    float ghostDecay=5.0f, ghostSpread=1.8f;
    XMFLOAT3 ghostWakeColor{.025f,.85f,.55f};
    XMFLOAT3 ghostImpactColor{.035f,.45f,1.0f};
    XMFLOAT3 ghostExitColor{.025f,.22f,1.0f};
    float ghostStarIntensity=8.0f, ghostStarSpacing=4.0f, ghostStarSize=.11f;
    float ghostStarMinPixels=2.0f, ghostExitVeil=.18f;
    // User default: soften long/mid optical bands while retaining fine ripples.
    bool reduceLongWaveNormals=true;
    float longWaveNormalStrength=0.35f;
    bool reduceMidWaveNormals=true;
    float midWaveNormalStrength=0.35f;
    InkWashSettings inkWash{};
};
static_assert(kWaterRenderLookCount==8 && static_cast<int>(WaterRenderLook::Physical)==0 &&
    static_cast<int>(WaterRenderLook::Cinematic)==1 && static_cast<int>(WaterRenderLook::Painterly)==2 &&
    static_cast<int>(WaterRenderLook::Graphic)==3 && static_cast<int>(WaterRenderLook::Cel)==4 &&
    static_cast<int>(WaterRenderLook::Woodcut)==5 &&
    static_cast<int>(WaterRenderLook::Ghost)==6 && static_cast<int>(WaterRenderLook::InkWash)==7,
    "Water style defaults must follow the render enum");
// Each optional style keeps its own edits. Cinematic is the unchanged High default.
inline const std::array<Settings,kWaterRenderLookCount> defaults=[] {
    std::array<Settings,kWaterRenderLookCount> values{{
    {{1.02f,0.04f,0.008f,0.00f},{0.48f,0.00f,0.94f,0.62f},{1.05f,0.90f,0.0f,0.0f}},
    {{1.08f,0.02f,-0.008f,0.70f},{1.12f,0.68f,1.18f,1.30f},{1.28f,1.24f,0.0f,0.0f}},
    {{0.68f,0.36f,0.085f,0.72f},{1.02f,0.38f,0.86f,0.24f},{0.88f,0.86f,1.0f,2.40f}},
    {{0.46f,0.62f,0.110f,0.88f},{0.94f,0.36f,0.72f,0.06f},{0.42f,0.60f,1.0f,2.80f}},
    {{0.42f,0.55f,0.100f,0.92f},{1.20f,0.32f,0.85f,0.05f},{0.50f,0.65f,1.0f,2.80f}},
    {{0.58f,0.38f,0.130f,0.92f},{1.00f,0.20f,0.56f,0.02f},{0.30f,0.42f,1.0f,3.40f}},
    {{0.94f,0.06f,0.025f,0.76f},{0.72f,0.28f,0.72f,0.35f},{0.38f,0.54f,0.0f,0.0f}},
    {{0.70f,0.32f,0.065f,0.65f},{0.90f,0.20f,0.74f,0.12f},{0.62f,0.62f,0.0f,0.0f}}
    }};
    values[static_cast<size_t>(WaterRenderLook::Painterly)].palette={{
        {0.012f,0.040f,0.100f},{0.028f,0.230f,0.280f},
        {0.160f,0.510f,0.450f},{0.90f,0.89f,0.73f}}};
    values[static_cast<size_t>(WaterRenderLook::Graphic)].palette={{
        {0.008f,0.028f,0.075f},{0.018f,0.150f,0.245f},
        {0.070f,0.420f,0.480f},{0.80f,0.94f,0.88f}}};
    values[static_cast<size_t>(WaterRenderLook::Cel)].palette={{
        {0.006f,0.025f,0.130f},{0.012f,0.190f,0.580f},
        {0.025f,0.650f,0.720f},{0.88f,0.98f,0.94f}}};
    values[static_cast<size_t>(WaterRenderLook::Woodcut)].palette={{
        {0.007f,0.014f,0.045f},{0.018f,0.070f,0.210f},
        {0.055f,0.250f,0.320f},{0.92f,0.86f,0.69f}}};
    // Restore the long and middle faces for the voyage look. Both shape the
    // displaced surface; suppressing their normals leaves highlights following
    // fine ripples alone. The F1 attenuation controls are still adjustable.
    auto& cinema=values[static_cast<size_t>(WaterRenderLook::Cinematic)];
    cinema.reduceLongWaveNormals=false;
    cinema.reduceMidWaveNormals=false;
    cinema.optical.x=1.25f;
    cinema.optical.z=0.010f;
    cinema.accents.y=1.04f;
    cinema.lighting.z=1.00f;
    cinema.lighting.w=0.70f;
    values[static_cast<size_t>(WaterRenderLook::Physical)].bodyColor={.002f,.065f,.110f};
    values[static_cast<size_t>(WaterRenderLook::Painterly)].illustration={1.0f,.38f,1.0f,.85f};
    values[static_cast<size_t>(WaterRenderLook::Graphic)].illustration={1.0f,.88f,.65f,1.0f};
    values[static_cast<size_t>(WaterRenderLook::Cel)].illustration={1.0f,.85f,.65f,1.0f};
    values[static_cast<size_t>(WaterRenderLook::Woodcut)].illustration={1.0f,.90f,1.0f,1.0f};
    values[static_cast<size_t>(WaterRenderLook::Ghost)].bodyColor={.002f,.018f,.035f};
    values[static_cast<size_t>(WaterRenderLook::InkWash)].palette={{
        {.010f,.012f,.014f},{.29f,.31f,.32f},
        {.98f,.976f,.955f},{1.0f,.992f,.974f}}};
    return values;
}();
inline std::array<Settings,kWaterRenderLookCount> settings=defaults;
inline Settings& ForLook(int look)
{
    return settings[static_cast<size_t>(std::clamp(look,0,kWaterRenderLookCount-1))];
}
inline void Reset(int look)
{
    const auto index=static_cast<size_t>(std::clamp(look,0,kWaterRenderLookCount-1));
    settings[index]=defaults[index];
}
inline bool IsIllustrated(int look)
{
    return look==static_cast<int>(WaterRenderLook::Cel)||look==static_cast<int>(WaterRenderLook::Woodcut);
}
inline bool HasArtControls(int look)
{
    switch(static_cast<WaterRenderLook>(look)) {
    case WaterRenderLook::Painterly:
    case WaterRenderLook::Graphic:
    case WaterRenderLook::Cel:
    case WaterRenderLook::Woodcut:
        return true;
    default:
        return false;
    }
}
inline int PaletteCount(int look)
{
    return HasArtControls(look)||IsInkWash(look)?4:0;
}
inline void ResetPalette(int look)
{
    const auto index=static_cast<size_t>(std::clamp(look,0,kWaterRenderLookCount-1));
    settings[index].palette=defaults[index].palette;
}
inline float NormalBandAttenuation(bool enabled,float strength)
{
    strength=std::isfinite(strength)?std::clamp(strength,0.0f,1.0f):1.0f;
    return enabled?1.0f-strength:0.0f;
}
inline std::array<XMFLOAT4,4> PaletteConstants(int look)
{
    look=std::clamp(look,0,kWaterRenderLookCount-1);
    const auto index=static_cast<size_t>(look);
    const auto& palette=settings[index].palette;
    const auto& original=defaults[index].palette;
    std::array<XMFLOAT4,4> result{};
    bool customized=false;
    for(int i=0;i<PaletteCount(look);++i) {
        const auto slot=static_cast<size_t>(i);
        const auto& color=palette[slot];
        const auto& reference=original[slot];
        result[slot]={color.x,color.y,color.z,0.0f};
        customized|=color.x!=reference.x||color.y!=reference.y||color.z!=reference.z;
    }
    result[0].w=customized?1.0f:0.0f;
    // Painted / graphic / illustrated looks always use their authored palette.
    // Alpha 0..2 carries art controls; other styles retain their edit flag.
    if(HasArtControls(look)) {
        result[0].w=settings[index].illustration.x;
        result[1].w=settings[index].illustration.y;
        result[2].w=settings[index].illustration.z;
    }
    // Pixel-only attenuation in the unused last palette alpha; no CB layout change.
    // Zero preserves the original optical height, including non-palette styles.
    const auto& style=settings[index];
    result[3].w=NormalBandAttenuation(style.reduceLongWaveNormals,style.longWaveNormalStrength);
    return result;
}
inline float ColorToSrgb(float linear)
{
    return linear<=0.0031308f?linear*12.92f:1.055f*std::pow(linear,1.0f/2.4f)-0.055f;
}
inline float ColorFromSrgb(float srgb)
{
    srgb=std::isfinite(srgb)?std::clamp(srgb,0.0f,1.0f):0.0f;
    return srgb<=0.04045f?srgb/12.92f:std::pow((srgb+0.055f)/1.055f,2.4f);
}
inline XMFLOAT4 BodyColorConstants(int look)
{
    const auto index=static_cast<size_t>(std::clamp(look,0,kWaterRenderLookCount-1));
    const auto& color=settings[index].bodyColor;
    const auto& original=defaults[index].bodyColor;
    const bool customized=color.x!=original.x||color.y!=original.y||color.z!=original.z;
    float marker=customized?1.0f:0.0f;
    if(HasArtControls(look)) {
        // Keep the shader's w > .5 customization test, while abs(w)-1 carries
        // graphic foam strength. Palette[3].w remains long-normal attenuation.
        const float foam=std::clamp(settings[index].illustration.w,0.0f,2.0f);
        marker=(customized?1.0f:-1.0f)*(1.0f+foam);
    }
    return {color.x,color.y,color.z,marker};
}
}

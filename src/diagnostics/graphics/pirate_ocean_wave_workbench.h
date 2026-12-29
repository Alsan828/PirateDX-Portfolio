#pragma once

#include "gameplay/environment/pirate_ocean_wave_tuning.h"
#include "gameplay/environment/pirate_ocean_wave_motion.h"
#include "rendering/water/pirate_ocean_crest_translucency.h"

namespace PirateGraphicsDX11
{
inline bool OceanWaveSlider(const char* label, float& value, float minimum, float maximum,
    float baseline, const char* format, const char* help)
{
    ImGui::PushID(label);
    bool changed = ImGui::SliderFloat(label, &value, minimum, maximum, format, ImGuiSliderFlags_AlwaysClamp);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", help);
    ImGui::SameLine();
    if (ImGui::SmallButton("Reset")) { value = baseline; changed = true; }
    ImGui::PopID();
    return changed;
}
inline void OceanWaveTuningControls()
{
    if (!ImGui::CollapsingHeader("Wave shape / coherent normals", ImGuiTreeNodeFlags_DefaultOpen)) return;
    namespace Waves = OceanWaveTuning;
    auto& value = Waves::settings;
    auto& spray = PirateGraphics::showcase;
    bool changed = false, enhancementChanged = false, breakingChanged = false;
    static int seedDraft = 0, observedSeed = 0;
    if (observedSeed != value.seed) { seedDraft = observedSeed = value.seed; }
    const bool busy = PirateGraphicsPresets::Busy();
    ImGui::BeginDisabled(busy);
    changed |= ImGui::Checkbox("Round long-wave crests (candidate)", &value.roundLongCrests);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Rounds the Seascape base-octave ridge and reduces long planar-wave harmonics / horizontal tightening. Keeps wave layers, phase speeds and amplitude controls. Geometry and buoyancy change together. Works with Enhanced waves on or off; off restores the original shape. Restore Long-wave amplitude before comparing.");
    ImGui::BeginDisabled(!value.roundLongCrests);
    changed |= OceanWaveSlider("Long-wave crest softness", value.longCrestStrength, 0, 2, 1, "%.2fx",
        "0 restores the original long-wave shape; 1 matches the original rounding switch; 2 gives stronger rounding. Geometry and buoyancy change together. Reset returns to 1. Short-wave detail and wave speeds stay unchanged.");
    ImGui::EndDisabled();
    changed |= ImGui::Checkbox("Smooth crest joins (line fix candidate)", &value.smoothCrestJoins);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Optional fix for moving crease lines at crossing wave crests. Works with Enhanced waves on or off. Smooths narrow crest joins in both the visible sea and buoyancy; keeps all wave layers. Off restores the original joins.");
    {
        auto& motion = OceanWaveMotion::settings;
        constexpr OceanWaveMotion::Settings defaults{};
        ImGui::SeparatorText("Water motion");
        ImGui::Checkbox("Wave speed adjustment", &motion.enabled);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Speeds the Seascape wave octaves in distinct bands. Visible sea, crest spray and ship buoyancy change together. Off restores the original motion exactly. Works with Enhanced waves on or off.");
        ImGui::BeginDisabled(!motion.enabled);
        OceanWaveSlider("Long-wave speed", motion.longSpeed, OceanWaveMotion::kMinSpeed, OceanWaveMotion::kMaxLongSpeed, defaults.longSpeed, "%.2fx",
            "Base octave (about 50 m). 1.00 = original speed; real deep water would be about 8x. Raising it also quickens ship pitch and roll.");
        OceanWaveSlider("Mid-wave speed", motion.midSpeed, OceanWaveMotion::kMinSpeed, OceanWaveMotion::kMaxMidSpeed, defaults.midSpeed, "%.2fx",
            "Second octave (about 14 m). 1.00 = original speed; real deep water would be about 8-9x.");
        OceanWaveSlider("Fine-wave speed", motion.fineSpeed, OceanWaveMotion::kMinSpeed, OceanWaveMotion::kMaxFineSpeed, defaults.fineSpeed, "%.2fx",
            "Third octave and finer (about 4 m down to ripples). 1.00 = original speed; real water would be about 9x. Strongest effect on the stationary look; small buoyancy effect.");
        OceanWaveSlider("Fine-wave shape evolution", motion.morph, 0.0f, OceanWaveMotion::kMaxMorph, defaults.morph, "%.2f",
            "Lets middle / fine crests form, merge and fade instead of sliding rigidly. 0 restores the unwarped shape; 1 reshapes a 4 m crest over a few seconds.");
        ImGui::EndDisabled();
        if (ImGui::Button("Restore water motion defaults")) OceanWaveMotion::Reset();
        ImGui::SameLine();
        if (ImGui::Button("Original motion")) motion.enabled = false;
        ImGui::TextWrapped("Speed edits stay phase-continuous. Original motion restores the legacy path for A/B. Shape evolution is optional and defaults to zero.");
        ImGui::Separator();
    }

    {
        auto& translucency = OceanCrestTranslucency::settings;
        constexpr OceanCrestTranslucency::Settings defaults{};
        ImGui::SeparatorText("Crest translucency");
        ImGui::Checkbox("Crest translucency (candidate)", &translucency.enabled);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Sunlight passing through thin wave crests gives them a turquoise glow, strongest when looking toward a low sun. Lighting only: wave height, ship buoyancy and physics stay unchanged. Off restores the original lighting exactly.");
        ImGui::BeginDisabled(!translucency.enabled);
        OceanWaveSlider("Translucency strength", translucency.strength, 0.0f, OceanCrestTranslucency::kMaxStrength, defaults.strength, "%.2f",
            "Overall brightness of the light passing through crests. 0 shows nothing.");
        OceanWaveSlider("Light-path distortion", translucency.distortion, 0.0f, OceanCrestTranslucency::kMaxDistortion, defaults.distortion, "%.2f",
            "How much the wave surface bends the light. Higher values let crests glow with the sun further to the side.");
        OceanWaveSlider("Backlight focus", translucency.focus, OceanCrestTranslucency::kMinFocus, OceanCrestTranslucency::kMaxFocus, defaults.focus, "%.1f",
            "Higher keeps the glow tight around the direction of the sun; lower spreads it across more of the sea.");
        OceanWaveSlider("Crest height contrast", translucency.heightContrast, OceanCrestTranslucency::kMinHeightContrast, OceanCrestTranslucency::kMaxHeightContrast, defaults.heightContrast, "%.2f",
            "Above 1 limits the glow to the highest, thinnest crests; below 1 lets lower wave shoulders glow too.");
        OceanWaveSlider("Camera-facing glow", translucency.viewGlow, 0.0f, OceanCrestTranslucency::kMaxViewGlow, defaults.viewGlow, "%.2f",
            "Softer scattered glow on crest faces turned toward the camera, independent of where the sun is.");
        ImGui::EndDisabled();
        if (ImGui::Button("Restore translucency defaults")) OceanCrestTranslucency::Reset();
        ImGui::SameLine();
        if (ImGui::Button("Original crest lighting")) translucency.enabled = false;
        ImGui::Separator();
    }
    changed |= ImGui::Checkbox("Enhanced waves (keep edits when off)", &value.enabled);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Off restores the original wave path and retains your values. Editing an enhancement control below enables it again so the edit is applied to the sea.");
    ImGui::TextWrapped(value.enabled ? "Enhanced wave controls are active." :
        "Original waves are active. Editing a wave layer, shape, motion or normal control below enables Enhanced waves automatically.");
    enhancementChanged |= ImGui::Checkbox("Normals follow wave geometry", &value.alignedNormals);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Shading only, when Enhanced waves is enabled. Uses the composed surface and its horizontal deformation; does not change buoyancy.");
    if (ImGui::Button("Restore complete wave baseline"))
    {
        value = Waves::Settings{};
        seedDraft = observedSeed = 0;
        PirateGraphics::ResetCrestBreaking(spray);
        enhancementChanged = false;
        changed = breakingChanged = true;
    }
    ImGui::TextWrapped("Wave shape controls also update the CPU water surface used by the ship. Fine-wave normal strength and colors remain in Water style. Startup and complete baseline restore use original waves; the two crest candidates remain independent.");
    if (ImGui::CollapsingHeader("Breaking crest spray / stage 4", ImGuiTreeNodeFlags_DefaultOpen))
    {
        breakingChanged |= ImGui::Checkbox("Use composite-wave crest breaking", &spray.crestCompositeBreaking);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Uses the composed wave crest to emit forward jets. Turning this off restores the original spray driver and keeps the three controls below.");
        if (ImGui::Button("Enable breaking driver (keep wave shape)"))
        {
            spray.crestCompositeBreaking = true;
            breakingChanged = true;
        }
        ImGui::SameLine();
        if (ImGui::Button("Restore original spray driver"))
        {
            PirateGraphics::ResetCrestBreaking(spray);
            breakingChanged = true;
        }
        breakingChanged |= OceanWaveSlider("Breaking slope threshold", spray.crestBreakingSlope, .02f, .60f, .10f, "%.3f",
            "New births only. Lower values allow gentler composed crests to emit. Existing emission sensitivity below still controls final emission probability.");
        breakingChanged |= OceanWaveSlider("Compression response", spray.crestCompressionResponse, 0, 1, .75f, "%.2f",
            "New births only. Controls how local horizontal wave compression strengthens breaking.");
        breakingChanged |= OceanWaveSlider("Forward jet share", spray.crestForwardRatio, 0, 1, .70f, "%.2f",
            "New births only. Raises the forward share of the wave-crest jet. Existing wind drift, size and lifetime keep their separate controls.");
        ImGui::Separator();
        ImGui::TextUnformatted("Optional complete wave + breaking reference");
        if (ImGui::Button("Layered crests + breaking", ImVec2(-1, 0)))
        {
            value = Waves::Settings{};
            value.enabled = true;
            value.longAmplitude = 1.18f; value.longScale = 1.15f; value.midAmplitude = 1.12f;
            value.groupContrast = 1.18f; value.crossing = 1.25f; value.directionality = .85f;
            value.crestTightness = 1.20f; value.crestSharpness = 1.18f; value.troughWidth = 1.10f;
            seedDraft = observedSeed = 0;
            PirateGraphics::ResetCrestBreaking(spray);
            spray.crestCompositeBreaking = true;
            spray.particles = spray.oceanCrestSpray = true;
            changed = breakingChanged = true;
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Explicitly replaces the wave-shape controls with this reference and enables particles / crest spray. Keeps weather, rain, clouds and existing spray art parameters. Store your current settings in PRESETS / A-B first if desired.");
        ImGui::TextWrapped("The reference is optional and has not been visually accepted. The three breaking sliders affect new particles; particles already in flight keep their birth motion.");
        if (PirateGraphics::parameterComparisonHeld || g_game.debugCloudDiagnosticFrozen)
            ImGui::TextDisabled("World time is held. Resume it to observe newly emitted spray after a driver change.");
        if (!spray.water || !spray.particles || !spray.oceanCrestSpray || spray.crestSprayDensity <= 0 || spray.crestSprayOpacity <= 0)
            ImGui::TextWrapped("Current ocean / particle / crest-spray visibility, density or opacity settings hide the jet. Existing spray controls are below.");
    }
    if (ImGui::CollapsingHeader("Layers / wave groups", ImGuiTreeNodeFlags_DefaultOpen))
    {
        enhancementChanged |= OceanWaveSlider("Long-wave amplitude", value.longAmplitude, 0, 1.5f, 1, "%.2fx",
            "Geometry and buoyancy. Scales the active long-wave contribution; does not revive retired zero-amplitude waves.");
        enhancementChanged |= OceanWaveSlider("Mid-wave amplitude", value.midAmplitude, 0, 1.5f, 1, "%.2fx",
            "Geometry and buoyancy. Strength of ship-scale ridges.");
        enhancementChanged |= OceanWaveSlider("Fine-wave geometry", value.detailAmplitude, 0, 1.5f, 1, "%.2fx",
            "Geometry and buoyancy. Separate from the existing fine-wave normal strength.");
        enhancementChanged |= OceanWaveSlider("Long-wave scale", value.longScale, .5f, 1.5f, 1, "%.2fx",
            "Spatial scale and linked propagation. Applied through a complete surface transition.");
        enhancementChanged |= OceanWaveSlider("Mid-wave scale", value.midScale, .5f, 1.5f, 1, "%.2fx",
            "Spatial scale and linked propagation. Applied through a complete surface transition.");
        enhancementChanged |= OceanWaveSlider("Fine-wave scale", value.detailScale, .75f, 1.5f, 1, "%.2fx",
            "Geometry and optical detail share this scale; all existing High octaves remain.");
        enhancementChanged |= OceanWaveSlider("Wave-group contrast", value.groupContrast, 0, 1.5f, 1, "%.2fx",
            "Controls the contrast between stronger and weaker parts of existing wave groups.");
        enhancementChanged |= OceanWaveSlider("Wave-group scale", value.groupScale, .5f, 1.5f, 1, "%.2fx",
            "Changes the spatial size of wave groups.");
        enhancementChanged |= OceanWaveSlider("Direction offset", value.directionDegrees, -90, 90, 0, "%.1f deg",
            "Wave direction relative to the existing wind. Does not change rain, clouds or global weather.");
        enhancementChanged |= OceanWaveSlider("Directional concentration", value.directionality, 0, 1.5f, 1, "%.2fx",
            "Controls directional organization of the wave field.");
        enhancementChanged |= OceanWaveSlider("Crossing waves", value.crossing, 0, 1.5f, 1, "%.2fx",
            "Controls existing crossing wave components with shared energy normalization.");
        if (ImGui::Button("Reset layers / groups"))
        {
            value.longAmplitude = value.midAmplitude = value.detailAmplitude = 1;
            value.longScale = value.midScale = value.detailScale = 1;
            value.groupContrast = value.groupScale = value.directionality = value.crossing = 1;
            value.directionDegrees = 0;
            enhancementChanged = true;
        }
    }
    if (ImGui::CollapsingHeader("Crest / trough / detail", ImGuiTreeNodeFlags_DefaultOpen))
    {
        enhancementChanged |= OceanWaveSlider("Horizontal crest tightening", value.crestTightness, 0, 1.5f, 1, "%.2fx",
            "Geometry and buoyancy. Horizontal compression is constrained to keep the surface invertible.");
        enhancementChanged |= OceanWaveSlider("Crest shoulder sharpness", value.crestSharpness, 0, 1.5f, 1, "%.2fx",
            "Geometry and buoyancy. Shapes the upper shoulder and thin crest.");
        enhancementChanged |= OceanWaveSlider("Trough width", value.troughWidth, 0, 1.5f, 1, "%.2fx",
            "Geometry and buoyancy. Adjusts the lower-wave shape without adding a separate sea-level offset.");
        enhancementChanged |= OceanWaveSlider("Fine-detail amplitude decay", value.detailDecay, .15f, .35f, .24f, "%.3f",
            "Redistributes existing octave energy; keeps four geometric and six High optical octaves.");
        enhancementChanged |= OceanWaveSlider("Macro normal weight", value.macroNormalWeight, 0, 1, .52f, "%.3f",
            "Shading only. Original macro-wave response is 0.52; fine-wave normal strength remains in Water style.");
        if (ImGui::Button("Reset crest / detail"))
        {
            value.crestTightness = value.crestSharpness = value.troughWidth = 1;
            value.detailDecay = .24f;
            value.macroNormalWeight = .52f;
            enhancementChanged = true;
        }
    }
    if (ImGui::CollapsingHeader("Wave motion / seed"))
    {
        enhancementChanged |= OceanWaveSlider("Wave time multiplier", value.speed, .5f, 1.5f, 1, "%.2fx",
            "Continuous environment-wave time only. Particle ages, wakes and event waves retain simulation time.");
        changed |= OceanWaveSlider("Surface transition", value.transitionSeconds, .25f, 3, 1, "%.2f s",
            "Duration for the next surface transition. New edits queue while a transition is active. Held comparisons apply immediately.");
        ImGui::InputInt("Wave-group seed (0..65535)", &seedDraft);
        if (ImGui::Button("Apply wave-group seed"))
        {
            value.seed = std::clamp(seedDraft, 0, 65535);
            seedDraft = observedSeed = value.seed;
            enhancementChanged = true;
        }
        ImGui::SameLine();
        if (ImGui::Button("Reset motion / seed"))
        {
            value.speed = value.transitionSeconds = 1;
            value.seed = seedDraft = observedSeed = 0;
            enhancementChanged = true;
        }
    }
    if (ImGui::CollapsingHeader("Suggested starting points"))
    {
        ImGui::TextWrapped("Optional starting values for manual review. These have not been visually accepted.");
        if (ImGui::Button("Open swell"))
        {
            value = Waves::Settings{};
        seedDraft = observedSeed = 0;
            value.enabled = true;
            value.longAmplitude = 1.18f;
            value.longScale = 1.15f;
            value.midAmplitude = .90f;
            value.groupContrast = 1.10f;
            changed = true;
        }
        ImGui::SameLine();
        if (ImGui::Button("Crossing wind waves"))
        {
            value = Waves::Settings{};
        seedDraft = observedSeed = 0;
            value.enabled = true;
            value.midAmplitude = 1.12f;
            value.crossing = 1.25f;
            value.directionality = .85f;
            value.groupContrast = 1.18f;
            changed = true;
        }
        if (ImGui::Button("Sharper crests"))
        {
            value = Waves::Settings{};
        seedDraft = observedSeed = 0;
            value.enabled = true;
            value.crestTightness = 1.20f;
            value.crestSharpness = 1.18f;
            value.troughWidth = 1.10f;
            changed = true;
        }
    }
    static const char* diagnostics[] = {"Shaded", "Geometry normal", "Shading normal",
        "Normal difference", "Horizontal compression", "Wave sources"};
    enhancementChanged |= ImGui::Combo("Wave diagnostic", &value.diagnostic, diagnostics, 6);
    ImGui::EndDisabled();
    // Apply only deliberate enhancement edits. Opening the panel, the explicit
    // original-wave toggle, and baseline/preset restores must not opt in.
    if (enhancementChanged)
    {
        value.enabled = true;
        changed = true;
    }
    static bool repairedInput = false, repairedBreakingInput = false;
    if (!busy)
    {
        const auto safe = Waves::Sanitize(value);
        const bool repaired = !Waves::Same(value, safe);
        if (changed || repaired) repairedInput = repaired;
        if (repaired) { value = safe; changed = true; }
        const bool repairedBreaking = PirateGraphics::SanitizeCrestBreaking(spray);
        if (breakingChanged || repairedBreaking) repairedBreakingInput = repairedBreaking;
        breakingChanged |= repairedBreaking;
    }
    if (changed)
    {
        const bool held = PirateGraphics::parameterComparisonHeld || g_game.debugCloudDiagnosticFrozen;
        Waves::Commit(g_game.timeSeconds, held);
    }
    if (changed || breakingChanged)
    {
        PirateGraphics::workbench.history = {};
        PirateGraphics::showcaseChanged = true;
    }
    if (repairedInput)
        ImGui::TextColored(ImVec4(1, .70f, .25f, 1), "Invalid wave input was reset or clamped to its supported range.");
    if (repairedBreakingInput)
        ImGui::TextColored(ImVec4(1, .70f, .25f, 1), "Invalid breaking input was reset or clamped to its supported range.");
    if (!value.enabled)
        ImGui::TextDisabled("Original waves requested; editing an enhancement control applies it to the sea.");
    if (Waves::IsTransitioning(g_game.timeSeconds))
        ImGui::Text("Wave transition: %.0f%%", Waves::BlendAt(g_game.timeSeconds) * 100.0f);
    if (Waves::HasQueued())
        ImGui::TextDisabled("Latest edits queued; they start after the current surface transition.");
    if (ImGui::CollapsingHeader("Horizontal safety / applied values"))
    {
        ImGui::Text("Requested crest tightening: %.3fx", value.crestTightness);
        const auto& query = OceanQuery::current;
        if (query.valid && query.math.waveTuneBands.w > .5f)
        {
            const float safety = query.math.WaveTuneHorizontalSafety(1);
            ImGui::Text("Last water-query target: %.3fx | safety scale %.3f",
                query.math.waveTuneShape.x * safety, safety);
            ImGui::TextDisabled("Query simulation time: %.3f s", query.time);
            ImGui::TextWrapped("The effective value uses a conservative amplitude / wave-number bound. It is not a measured Jacobian. Queued edits apply after the current transition; this readout belongs to the last resolved CPU query frame.");
        }
        else ImGui::TextDisabled(query.valid ? "Last water-query target uses the original path." :
            "Waiting for a valid water-query frame.");
    }
    ImGui::TextWrapped("Use PRESETS / A-B to store complete settings, hold a comparison view, restore individual values or save a named preset. Disk presets contain settings only; frozen A/B slots also retain wave phase.");
}
} // namespace PirateGraphicsDX11

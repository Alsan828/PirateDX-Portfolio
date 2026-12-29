#pragma once

// TownTest only. Keep the lower three quarters clear for waterline inspection.
inline bool TownTestHudActive()
{
    return g_townGameplayTestActive && g_game.flow == GameFlow::Playing &&
        !g_townVisualLab.enabled && !g_townWorldLightLab.enabled && !g_goldenwakeWalkLab.enabled;
}
inline void DrawTownTestHud()
{
    if (!TownTestHudActive()) return;
    const bool details = g_townGameplayTestHudDetails;
    std::array<std::string,8> labels;
    std::array<bool,8> alerts{};
    size_t count = 0;
    const auto line = [&](const char* text, bool alert = false) {
        auto& label = labels[count];
        label = text;
        for (char& c : label)
        {
            if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
            else if (c == '|' || c == ';') c = '-';
            else if (c == '_') c = ' ';
        }
        alerts[count++] = alert;
    };
    char text[220]{};
    std::snprintf(text,sizeof(text),"TOWN TEST - NO SAVES | POINT %d/%zu %s | HOME %s",
        g_townGameplayTestCheckpoint + 1,g_goldenwakeWorld.checkpoints.size(),
        g_townGameplayTestCheckpointResult.c_str(),details ? "COMPACT" : "DETAILS");
    line(text,true);
    const size_t reflection = TownReflectionTarget::ActiveTarget();
    std::snprintf(text,sizeof(text),"%s | SCENE %u X %u | REFLECTION %u X %u | CLOUD %d %s | WATER %s TO %s",
        TownShadowQuality() == 0 ? "HIGH" : (TownShadowQuality() == 1 ? "BALANCED" : "PERFORMANCE"),
        SceneRenderWidth(),SceneRenderHeight(),WaterReflectionWidthForTarget(reflection),
        WaterReflectionHeightForTarget(reflection),static_cast<int>(CloudVolume::RequestedDivisor()),
        CloudVolume::effective ? "ON" : "OFF",
        TownWaterQuality::Name(TownWaterQuality::Requested()), TownWaterQuality::Name(TownWaterQuality::ActiveQuality()));
    line(text);
    std::snprintf(text,sizeof(text),"QUALITY: %s%s%s%s%s",
        SceneRenderWidth() < kRenderWidth ? "SOFTER SCENE; " : "",
        reflection != 0 ? "LOWER REFLECTION DETAIL; " : "",
        CloudVolume::effective && CloudVolume::RequestedDivisor() >= 2 ? "SOFTER CLOUDS; " : "",
        TownWaterQuality::VisibleQualityTradeoff() ? "LOWER WATER DETAIL; " : "",
        TownFogProfile::record.effective == 1 ? "FEWER FOG SAMPLES" : "FOG ORIGINAL");
    line(text,true);
    std::snprintf(text,sizeof(text),"RECEIVER %s | STATIC VS %s | END A/B %s | PGUP ORDER %s | %s",
        TownShadowReceiver::record.effective ? "ON" : "OFF",
        TownStaticVertex::enabled ? "ON" : "OFF",TownStaticVertex::CanToggle() ? "READY" : "INACTIVE",
        TownReflectionOrder::enabled ? (TownReflectionOrder::Effective() ? "MOVED" : "ON NO MOVES") :
            (TownReflectionOrder::requested ? "INACTIVE" : "OFF"),
        TownStaticVertex::Settling() || TownGraphicsSettings::Settling() ? "SETTLING - EXCLUDE FPS" : "F2 FPS");
    line(text);
    const bool diagnostic = TownShadowXYCull::captureRequested || TownShadowXYObserver::requested || TownPipelineStatistics::requested ||
        (TownShadowReceiver::Requested() && TownShadowReceiver::diagnostic) ||
        TownFogDiagnostic::record.effective;
    if (g_townFormalPerformanceValidation)
        line("FORMAL DEFAULTS / ALTERNATE SEED / NO SAVES - EXCLUDE FPS",true);
    else if (TownShadowXYCull::captureRequested)
    {
        std::snprintf(text,sizeof(text),"SHADOW CAPTURE: %s - EXCLUDE FPS / VISUAL ACCEPTANCE",TownShadowXYCapture::status);
        line(text,true);
    }
    else if (diagnostic) line("DIAGNOSTIC / CAPTURE - EXCLUDE FROM FPS AND VISUAL ACCEPTANCE",true);
    else if (TownStaticVertex::prepassConflict && TownStaticVertex::Requested())
        line("STATIC VS INACTIVE: DEPTH PREPASS CONFLICT",true);

    else if (TownShadowXYCull::Requested())
    {
        std::snprintf(text,sizeof(text),"DEL SHADOW CULL %s - SKIPPED %llu - %s",
            TownShadowXYCull::enabled ? "ON" : "OFF",static_cast<unsigned long long>(TownShadowXYCull::counts.skipped),
            TownShadowXYCull::Settling() ? "SETTLING - EXCLUDE FPS" : "F4 POINT - F6 DAY - F7 NIGHT");
        line(text,true);
    }
    else line("F4 NEXT / SHIFT+F4 PREVIOUS | F6 DAY / F7 NIGHT | F12 QUALITY");
    if (details)
    {
        line("F8 ENTRANCE | F9 WALK | F10 LIGHT | F11 TURN | F2 FPS | HOME COMPACT");
        std::snprintf(text,sizeof(text),"RECEIVER %s: %llu/%llu EPS %.3f | STATIC %s: %llu/%llu GEN %llu",
            TownShadowReceiver::record.reason,
            static_cast<unsigned long long>(TownShadowReceiver::record.draws[0]),
            static_cast<unsigned long long>(TownShadowReceiver::record.draws[1]),
            TownShadowReceiver::kEpsilonWorld[TownShadowReceiver::epsilonPreset],TownStaticVertex::reason,
            static_cast<unsigned long long>(TownStaticVertex::draws[0]),
            static_cast<unsigned long long>(TownStaticVertex::draws[1]),
            static_cast<unsigned long long>(TownStaticVertex::generation));
        line(text);
        std::snprintf(text,sizeof(text),"PIPELINE: %s | CLOUD VOLUME %d | ORDER MOVED %llu / CPU %.3f MS | F3 CAPTURE",
            TownPipelineStatistics::requested ? TownPipelineStatistics::HudStatus() : "OFF",
            static_cast<int>(CloudVolume::effective),
            static_cast<unsigned long long>(TownReflectionOrder::counts.moved), TownReflectionOrder::counts.cpuMs);
        line(text);
    }
    constexpr float fontSize = .00125f;
    float longest = 0;
    for (size_t i = 0; i < count; ++i)
        longest = std::max(longest,HudTextWidth(labels[i].c_str(),fontSize));
    const float width = std::clamp(longest + .02f,.38f,.72f);
    DrawHudQuad(g_hudDarkMesh,.02f,.085f,width,details ? .164f : .117f,.84f);
    float y = .092f;
    for (size_t i = 0; i < count; ++i)
    {
        const float fittedSize = FitHudTextPixelSize(labels[i].c_str(),width-.02f,.014f,fontSize,.00001f);
        DrawHudText(.03f,y,labels[i].c_str(),fittedSize,alerts[i] ? g_hudGoldMesh : g_hudReloadMesh);
        y += .020f;
    }
}

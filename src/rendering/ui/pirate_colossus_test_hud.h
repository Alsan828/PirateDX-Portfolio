#pragma once
#include "pirate_leviathan_encounter_hud.h"

// Mark the committed mouth ray's endpoint, including shoulder-camera parallax.
// Rendering reads the path; it never repeats collision or damage queries.
void DrawLeviathanBeamAim()
{
    using namespace PirateColossusTest;
    if (!OwnsPlayer() || Control::Modal() || !Beam::Aiming() || !Beam::pathValid ||
        !PirateGraphics::flyCamera.enabled || !PirateGraphics::flyCamera.initialized ||
        CloudComparison::running || PerformanceAbba::running ||
        g_renderer.width<=0 || g_renderer.height<=0) return;
    XMMATRIX view=XMMatrixIdentity(),projection=XMMatrixIdentity();XMFLOAT3 eye;
    PirateGraphics::CameraView(view,projection,eye,float(SceneRenderWidth())/float(SceneRenderHeight()));
    const auto point=PirateRender::CurvedWorldRenderPointCpu(PirateRender::curvedFrustumInputs,
        Beam::path.point);
    XMFLOAT4 clip;
    XMStoreFloat4(&clip,XMVector4Transform(XMVectorSet(point.x,point.y,point.z,1),view*projection));
    if (!std::isfinite(clip.w) || clip.w<=0) return;
    const float x=clip.x/clip.w,y=clip.y/clip.w,z=clip.z/clip.w;
    if (!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(z)||
        std::abs(x)>.96f||std::abs(y)>.96f||z<0||z>1) return;
    const auto viewport=MakePresentationViewport();
    const float cx=(viewport.TopLeftX+(x*.5f+.5f)*viewport.Width)/float(g_renderer.width);
    const float cy=(viewport.TopLeftY+(.5f-y*.5f)*viewport.Height)/float(g_renderer.height);
    const auto& color=Beam::path.kind==BeamCollision::Kind::EnemyShip ? g_hudEnemyMesh : g_hudGoldMesh;
    const float gap=.005f,arm=.008f,thick=.0017f;
    DrawHudQuad(color,cx-HudXFromY(gap+arm),cy-thick*.5f,HudXFromY(arm),thick);
    DrawHudQuad(color,cx+HudXFromY(gap),cy-thick*.5f,HudXFromY(arm),thick);
    DrawHudQuad(color,cx-HudXFromY(thick*.5f),cy-gap-arm,HudXFromY(thick),arm);
    DrawHudQuad(color,cx-HudXFromY(thick*.5f),cy+gap,HudXFromY(thick),arm);
}

// One subtle pressure flash and a soft three-band edge falloff. Reuses the
// existing HUD palette and alpha path; no panel, text, texture or shader.
void DrawLeviathanRoarScreenFx()
{
    using namespace PirateColossusTest;
    if(!OwnsPlayer() || !Control::Roaring() || Control::UiModal() || Control::blocked ||
        !g_renderer.hwnd || GetForegroundWindow()!=g_renderer.hwnd ||
        !PirateGraphics::flyCamera.enabled || !PirateGraphics::flyCamera.initialized ||
        CloudComparison::running || PerformanceAbba::running ||
        g_renderer.width<=0 || g_renderer.height<=0 || !g_renderer.fadeBlendState)return;
    const auto fx=RoarScreenFx::Sample(Control::roarTime);
    if(fx.flashAlpha<=.0001f && fx.edgeAlpha<=.0001f)return;
    const auto viewport=MakePresentationViewport();
    if(viewport.Width<=0 || viewport.Height<=0)return;
    const float left=viewport.TopLeftX/float(g_renderer.width);
    const float top=viewport.TopLeftY/float(g_renderer.height);
    const float width=viewport.Width/float(g_renderer.width);
    const float height=viewport.Height/float(g_renderer.height);
    if(fx.flashAlpha>.0001f)DrawHudQuad(g_hudReloadMesh,left,top,width,height,fx.flashAlpha);
    if(fx.edgeAlpha<=.0001f)return;
    constexpr float borders[]{0,.012f,.032f,.066f};
    constexpr float fades[]{1,.42f,.14f};
    for(int band=0;band<3;++band) {
        const float dy=borders[band]*height,dyNext=borders[band+1]*height;
        const float dx=HudXFromY(dy),dxNext=HudXFromY(dyNext);
        const float alpha=fx.edgeAlpha*fades[band];
        DrawHudQuad(g_hudDarkMesh,left+dx,top+dy,width-2*dx,dyNext-dy,alpha);
        DrawHudQuad(g_hudDarkMesh,left+dx,top+height-dyNext,width-2*dx,dyNext-dy,alpha);
        DrawHudQuad(g_hudDarkMesh,left+dx,top+dyNext,dxNext-dx,height-2*dyNext,alpha);
        DrawHudQuad(g_hudDarkMesh,left+width-dxNext,top+dyNext,dxNext-dx,height-2*dyNext,alpha);
    }
}

// The body stays in its ordinary opaque passes. Only the brief camera cut
// is covered; no alpha actor can write a misleading cloud/water depth shell.
void DrawLeviathanTransitionFx()
{
    using namespace PirateColossusTest;
    if(!RuntimeEnabled() || Control::UiModal() || !g_renderer.hwnd ||
        GetForegroundWindow()!=g_renderer.hwnd || CloudComparison::running || PerformanceAbba::running ||
        g_renderer.width<=0 || g_renderer.height<=0 || !g_renderer.fadeBlendState)return;
    float cover=TransitionFx::ReturnCover(Control::returnRevealTime);
    if(OwnsPlayer()) {
        if(Control::Roaring())cover=std::max(cover,TransitionFx::EntryCover(Control::roarTime));
        if(Control::Dismissing())cover=std::max(cover,TransitionFx::DismissCover(Control::dismissTime));
    }
    if(cover<=.0001f)return;
    const auto viewport=MakePresentationViewport();
    if(viewport.Width<=0 || viewport.Height<=0)return;
    DrawHudQuad(g_hudDarkMesh,viewport.TopLeftX/float(g_renderer.width),
        viewport.TopLeftY/float(g_renderer.height),viewport.Width/float(g_renderer.width),
        viewport.Height/float(g_renderer.height),cover);
}

void DrawColossusTestHud()
{
    if (!PirateColossusTest::RuntimeEnabled() || PirateSkyRavager::OwnsPlayer() || PirateColossusFormWheel::open ||
        g_game.flow != GameFlow::Playing || g_game.pauseMenuOpen) return;
    using namespace PirateColossusTest::Model;
    if (!ready) return;
    if(!PirateControlledCreature::OwnsPlayer()) {DrawLeviathanEncounterHud();return;}
    DrawLeviathanBeamAim();
    DrawLeviathanRoarScreenFx();
}

#pragma once

void DrawLeviathanEncounterHud()
{
    using namespace PirateColossusTest;
    if(!active || PirateControlledCreature::OwnsPlayer() || Control::UiModal())return;
    const bool zh=g_gameLanguage==GameLanguage::SimplifiedChinese;
    const bool ja=g_gameLanguage==GameLanguage::Japanese;
    const wchar_t* on=zh?L"开":ja?L"有効":L"ON";
    const wchar_t* off=zh?L"关":ja?L"無効":L"OFF";
    wchar_t text[180]{};
    std::swprintf(text,std::size(text),zh?L"[F6] 巡游 %ls   [F7] 跳跃 %ls   [F8] 吼叫 %ls":
        ja?L"[F6] 遊泳 %ls   [F7] 跳躍 %ls   [F8] 咆哮 %ls":
        L"[F6] WANDER %ls   [F7] BREACH %ls   [F8] ROAR %ls",
        Encounter::wander?on:off,Encounter::repeatJump?on:off,Encounter::repeatRoar?on:off);
    if(encounterNpcActive)DrawHudText(.025f,.165f,text,.0016f,g_hudGoldMesh);
    DrawHudText(.025f,.191f,zh?L"[G] 变身  |  F1 → Developer → Colossus units：放置巨像":
        ja?L"[G] 変身  |  F1 → Developer → Colossus units：巨像を配置":
        L"[G] TRANSFORM | F1 / Developer / Colossus units",.0013f,g_hudReloadMesh);
}

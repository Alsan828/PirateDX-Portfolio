#pragma once
// Included only in the real Game TU, after HudPoint/HitRect and the real
// pirate_naval_test.h settings helpers. Both backends call this one source.
namespace PirateNavalSetupInputOriginal85dvCpu
{
enum class Transaction {None, ReturnToMainMenu, Start};
template<class Host>
Transaction Click(Host& host,const HudPoint& point)
{
    for (int i = 0; i < static_cast<int>(std::size(kNavalTestPresetNames)); ++i)
        if (HitRect(point, NavalTestPresetX(i), 0.180f, kNavalTestPresetWidth, 0.044f))
        { SelectNavalTestPreset(i); return Transaction::None; }
    for (int i = 0; i < kNavalTestPageCount; ++i)
    {
        const float x = 0.18f + static_cast<float>(i) * 0.165f;
        if (HitRect(point, x, 0.245f, 0.155f, 0.044f)) { SetNavalTestPage(i); return Transaction::None; }
    }
    for (int row = 0; row < NavalTestPageRows(); ++row)
    {
        const float y = 0.315f + static_cast<float>(row) * 0.062f;
        if (HitRect(point, 0.175f, y - 0.007f, 0.65f, 0.052f)) g_navalTestSelection = row;
        if (HitRect(point, 0.73f, y - 0.003f, 0.036f, 0.038f)) AdjustNavalTestField(g_navalTestPage * 8 + row, -1);
        if (HitRect(point, 0.78f, y - 0.003f, 0.036f, 0.038f)) AdjustNavalTestField(g_navalTestPage * 8 + row, 1);
    }
    Transaction result=Transaction::None;
    if (HitRect(point, 0.18f, 0.86f, 0.25f, 0.052f)) {host.Return();result=Transaction::ReturnToMainMenu;}
    if (HitRect(point, 0.55f, 0.86f, 0.27f, 0.052f)) {host.Start();result=Transaction::Start;}
    return result;
}
template<class Host>
Transaction Key(Host& host,unsigned key,bool repeated)
{
    Transaction result=Transaction::None;
    if (key == VK_ESCAPE) {host.Return();result=Transaction::ReturnToMainMenu;}
    else if(key=='W'&&!repeated)SelectNavalTestPreset(5);
    else if (key == 'B' && !repeated) SelectNavalTestPreset(4);
    else if (key == VK_RETURN && !repeated) {host.Start();result=Transaction::Start;}
    else if (key == VK_TAB && !repeated) SetNavalTestPage(g_navalTestPage + 1);
    else if (key == VK_UP) g_navalTestSelection = (g_navalTestSelection + NavalTestPageRows() - 1) % NavalTestPageRows();
    else if (key == VK_DOWN) g_navalTestSelection = (g_navalTestSelection + 1) % NavalTestPageRows();
    else if (key == VK_LEFT || key == VK_RIGHT)
        AdjustNavalTestField(g_navalTestPage * 8 + g_navalTestSelection, key == VK_LEFT ? -1 : 1);
    host.ResetKeys();
    host.Title();
    return result; // Every original setup key, including ignored/repeated ones, resets and titles.
}
}

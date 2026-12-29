#pragma once

// Window messages and the physical fallback share one press. The existing
// wheel owns the actual form transaction, including captain/sea/sky guards.
inline bool g_colossusTransformationHeld = false;
bool WorkbenchTextInputRequested();

void DispatchColossusTransformationPress(HWND hwnd)
{
    namespace Sea = PirateColossusTest;
    if (!Sea::RuntimeEnabled() || PiratePerformanceSuite::OwnsGameplayInput()) return;
    if (GetForegroundWindow() != hwnd) {
        Sea::Control::RecordTransformationDecision("reject_focus");
        return;
    }
    if (WorkbenchTextInputRequested()) {
        Sea::Control::RecordTransformationDecision("consume_text_input");
        return;
    }
    if ((GetAsyncKeyState(VK_MENU) & 0x8000) != 0) return;
    // A press caught by polling alone belongs to the same story gate as
    // WM_KEYDOWN. Once the sea form takes over, normal wheel input resumes.
    if (PiratePrologue::Active() && PiratePrologue::Key('G',false)) return;
    if (PlayerCannonActive()) {
        Sea::Control::RecordTransformationDecision("reject_cannon_control");
        LogMessage(L"请先离开大炮，再按 G 打开形态轮盘。");
        return;
    }
    const bool closing = PirateColossusFormWheel::open;
    if (!closing && !PirateColossusFormWheel::Available()) {
        Sea::Control::RecordTransformationDecision("reject_form_wheel_gate");
        LogMessage(L"当前状态暂不能打开形态轮盘，请结束动作或关闭界面后再试。");
        return;
    }
    // Reuse the original open/close path; never also toggle the sea controller.
    HandleColossusFormWheelInput(hwnd, WM_KEYDOWN, 'G', 0);
    Sea::Control::RecordTransformationDecision(closing ? "form_wheel_closed" : "form_wheel_opened");
}

bool HandleColossusTransformationInput(HWND hwnd, UINT message, WPARAM key, LPARAM flags)
{
    if ((message == WM_KEYUP || message == WM_SYSKEYUP) && key == 'G') {
        g_colossusTransformationHeld = false;
        return false;
    }
    if (message == WM_KILLFOCUS || message == WM_CANCELMODE || message == WM_CLOSE ||
        (message == WM_ACTIVATEAPP && !key)) {
        g_colossusTransformationHeld = (GetAsyncKeyState('G') & 0x8000) != 0;
        return false;
    }
    if (message != WM_KEYDOWN || key != 'G') return false;
    const bool fresh = !(static_cast<uintptr_t>(flags) & (uintptr_t{1} << 30u)) &&
        !g_colossusTransformationHeld;
    g_colossusTransformationHeld = true;
    if (!PirateColossusTest::RuntimeEnabled() || PiratePerformanceSuite::OwnsGameplayInput() ||
        WorkbenchTextInputRequested()) return false;
    const bool wasOpen = PirateColossusFormWheel::open;
    if (fresh) DispatchColossusTransformationPress(hwnd);
    return wasOpen || PirateColossusFormWheel::open || !PirateColossusTest::Control::UiModal();
}

void PollColossusTransformationInput(HWND hwnd)
{
    const bool down = (GetAsyncKeyState('G') & 0x8000) != 0;
    const bool fresh = down && !g_colossusTransformationHeld;
    // Consume blocked/foreign-window edges too: a held key cannot replay when
    // a modal closes or focus returns. A new release/press is always required.
    g_colossusTransformationHeld = down;
    if (!fresh || !PirateColossusTest::RuntimeEnabled() ||
        PiratePerformanceSuite::OwnsGameplayInput() || GetForegroundWindow() != hwnd) return;
    DispatchColossusTransformationPress(hwnd);
}

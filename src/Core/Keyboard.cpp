#include "Core/Keyboard.h"

#include <windows.h>

#include <algorithm>
#include <iterator>

namespace
{
    // The low bit reports a key that was pressed and released between two frames.
    bool WasHit(int virtualKey) { return virtualKey && (GetAsyncKeyState(virtualKey) & 0x8001); }
    bool IsHeld(int virtualKey) { return virtualKey && (GetAsyncKeyState(virtualKey) & 0x8000); }
}

bool IsKeyDown(Key key) { return IsHeld(key.primary) || IsHeld(key.secondary); }

Key PrimaryMouseButton() { return { GetSystemMetrics(SM_SWAPBUTTON) ? VK_RBUTTON : VK_LBUTTON }; }
Key SecondaryMouseButton() { return { GetSystemMetrics(SM_SWAPBUTTON) ? VK_LBUTTON : VK_RBUTTON }; }

bool IsGameFocused()
{
    DWORD process = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &process);
    return process == GetCurrentProcessId();
}

void Keyboard::Suppress()
{
    std::fill(std::begin(down_), std::end(down_), false);
    std::fill(std::begin(suppressed_), std::end(suppressed_), true);
    std::fill(std::begin(numberDown_), std::end(numberDown_), true);
    pressedNumber_ = -1;
    control_ = false;
}

void Keyboard::Read(Action action, Key key)
{
    // Both keys are always read, which also clears their low bits.
    const bool primary = WasHit(key.primary);
    const bool secondary = WasHit(key.secondary);
    previous_[action] = down_[action];
    down_[action] = primary || secondary;
    if (!down_[action])
        suppressed_[action] = false;
}

void Keyboard::UpdateToggle(const Config& config) { Read(kToggle, config.keys[kToggle]); }

void Keyboard::Update(const Config& config)
{
    for (int action = kToggle + 1; action < kActionCount; ++action)
        Read(static_cast<Action>(action), config.keys[action]);

    pressedNumber_ = -1;
    if (!config.bookmarksEnabled)
        return;
    control_ = IsHeld(VK_CONTROL);
    for (int i = 0; i < 9; ++i)
    {
        const bool down = WasHit('1' + i);
        if (down && !numberDown_[i])
            pressedNumber_ = i;
        numberDown_[i] = down;
    }
}

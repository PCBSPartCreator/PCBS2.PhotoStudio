#pragma once

#include "Core/Config.h"

// Reads keys directly from Windows, because the game's own input is blocked while the free camera is active.
class Keyboard
{
public:
    // Treats all keys as already held, so nothing triggers until it is released and pressed again.
    void Suppress();

    // Keys are read once per frame. Down and Pressed refer to that reading.
    void Update(const Config& config);
    void UpdateToggle(const Config& config);

    bool Down(Action action) const { return down_[action] && !suppressed_[action]; }
    bool Pressed(Action action) const { return Down(action) && !previous_[action]; }

    // 0 to 8, or -1 when no number key was pressed.
    int PressedNumber() const { return pressedNumber_; }
    bool ControlDown() const { return control_; }

private:
    void Read(Action action, Key key);

    bool down_[kActionCount] = {};
    bool previous_[kActionCount] = {};
    bool suppressed_[kActionCount] = {};
    bool numberDown_[9] = {};
    int pressedNumber_ = -1;
    bool control_ = false;
};

bool IsKeyDown(Key key);

// Virtual key codes that respect the Windows setting for swapped mouse buttons.
Key PrimaryMouseButton();
Key SecondaryMouseButton();

bool IsGameFocused();

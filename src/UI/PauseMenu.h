#pragma once

#include "Game/Il2Cpp.h"

// Adds an entry to the pause menu of the game. Main thread only.
namespace game
{
    // Without the pause menu, the photo studio is still available through its key.
    bool ResolvePauseMenu();

    // Creates the entry when the pause menu is open. Must be called once per frame.
    void UpdatePauseMenu();
    bool IsPauseMenuEntry(il2cpp::Object button);
    void ClosePauseMenu();
}

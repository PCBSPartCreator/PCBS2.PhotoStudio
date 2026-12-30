#pragma once

#include <vector>

#include "UI/Panel.h"

// Draws with copies of the interface elements of the game, so shapes and fonts match its menus. Main thread only.
namespace game
{
    bool ResolveNativeUi();

    // Must be called once per frame. Returns false while the menus of the game are not available.
    bool RenderNativeUi(const std::vector<DrawItem>& items);
}

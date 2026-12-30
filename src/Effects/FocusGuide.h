#pragma once

#include "Camera/FreeCamera.h"
#include "Effects/Effects.h"

// Two lines on the objects of the scene that show where the sharp area starts and ends. Main thread only.
namespace game
{
    bool ResolveFocusGuide();

    // The aspect is the width of the image divided by its height. Returns false when the lines cannot be drawn.
    bool UpdateFocusGuide(bool visible, const Pose& camera, const FocusRange& range, float aspect);

    // Safe to call more than once.
    void RemoveFocusGuide();
}

#pragma once

#include <algorithm>
#include <cmath>

#include "Camera/FreeCamera.h"
#include "UI/Panel.h"

constexpr int kLightCount = 4;

struct LightSettings
{
    bool on = false;
    bool placed = false;
    Pose pose{};             // shines in the viewing direction
    float brightness = 40;   // percent
    float beamAngle = 60;    // degrees
    float hue = 0;           // degrees
    float saturation = 0;    // percent
    bool shadows = true;
};

// The brightest color of a hue.
inline Color ColorOfHue(float hue, float saturation)
{
    const auto channel = [&](float offset)
    {
        const float position = std::fmod(hue / 60 + offset, 6.0f);
        const float full = std::clamp(std::fabs(position - 3) - 1, 0.0f, 1.0f);
        return 1 + (full - 1) * saturation / 100;
    };
    return { channel(0), channel(4), channel(2), 1 };
}

// Spotlights for photos. The lights of the game stay unchanged. Main thread only.
namespace game
{
    bool ResolveLights();

    // Creates, updates and removes the lights as described.
    void ApplyLights(const LightSettings (&lights)[kLightCount]);

    // Safe to call more than once.
    void RemoveLights();
}

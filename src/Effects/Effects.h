#pragma once

#include <algorithm>

#include "Game/Il2Cpp.h"

struct EffectSettings
{
    bool depthOfField = false;
    float focusDistance = 1;   // meters
    float aperture = 2.8f;     // f-number
    float exposure = 0;        // stops
    float contrast = 0;        // the following range from -100 to 100
    float highlights = 0;
    float shadows = 0;
    float saturation = 0;
    float temperature = 0;
    float tint = 0;
    float vignette = 0;        // the following are percentages
    float grain = 0;
    float aberration = 0;

    bool operator==(const EffectSettings&) const = default;
};

// Distances from the camera in meters. The image is sharp between nearEnd and farStart.
struct FocusRange
{
    float nearStart, nearEnd, farStart, farEnd;
};

// The blur between 0 and 1. The size of the blur is proportional to the opening of the lens, as in a real camera.
inline float BlurStrength(float aperture) { return 1.4f / aperture; }

// A wider aperture also makes the sharp area shorter.
inline FocusRange CalculateFocusRange(float distance, float aperture)
{
    const float strength = BlurStrength(aperture);
    const float tolerance = 0.25f - 0.2f * strength;
    const float nearEnd = distance * (1 - tolerance);
    const float farStart = distance * (1 + tolerance);
    return { nearEnd * (0.1f + 0.4f * strength), nearEnd, farStart, farStart + distance * (3 - 2.4f * strength) };
}

// Limits for the rings of samples per pixel. More rings give less grain, but their cost grows with the square.
constexpr int kLiveRings = 38, kPhotoRings = 56;

// The render pipeline multiplies the sample count by the height of the image / 540. The result lies between its medium and high setting.
inline int BlurSamples(int height, int rings) { return std::clamp(rings * 540 / std::max(height, 1), 7, 14); }

// Image effects of the render pipeline in an own volume. The volumes of the game stay unchanged. Main thread only.
namespace game
{
    bool ResolveEffects();

    // Creates the volume when the first effect is used.
    void ApplyEffects(il2cpp::Object camera, const EffectSettings& settings);

    // Does nothing without the volume.
    void SetBlurSamples(int count);

    // Safe to call more than once.
    void RemoveEffects();
}

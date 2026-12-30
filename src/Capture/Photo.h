#pragma once

#include <cmath>
#include <string>

#include "Game/Il2Cpp.h"

struct PhotoSize
{
    int width, height;
};

// Keeps the aspect ratio of the screen. A height of 0 selects the screen resolution.
inline PhotoSize CalculatePhotoSize(int height, int screenWidth, int screenHeight)
{
    if (height <= 0 || screenHeight <= 0)
        return { screenWidth, screenHeight };
    return { static_cast<int>(std::lround(static_cast<double>(height) * screenWidth / screenHeight)), height };
}

// Running out of graphics memory can end the game, so the estimate for the warning is generous.
inline bool FitsGraphicsMemory(PhotoSize size, int megabytes)
{
    constexpr double kBytesPerPixel = 340;
    return size.width * kBytesPerPixel * size.height <= megabytes * 1048576.0;
}

// Renders photos with the camera of the game. Main thread only.
namespace game
{
    bool ResolvePhoto();

    // False when the graphics card does not support images of this size.
    bool CanRenderPhoto(PhotoSize size);
    bool IsGraphicsMemoryLow(PhotoSize size);

    // While a capture is active, the camera renders every frame of the game into an image of this size instead of the screen. With frames
    // per second, the time of the game advances by exactly one frame per image. Returns false without enough graphics memory.
    bool CanCaptureVideo();
    bool BeginCapture(il2cpp::Object camera, PhotoSize size, int framesPerSecond);
    // RGBA pixels of the last rendered frame, the lowest line first. Valid until the next call.
    const uint8_t* ReadFrame();
    // Safe to call more than once.
    void EndCapture();

    // Saves a PNG file. The caller applies the pose of the photo through the render hook.
    bool SavePhoto(il2cpp::Object camera, PhotoSize size, const std::wstring& path);
}

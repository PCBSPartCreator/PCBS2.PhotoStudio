#include "Core/Session.h"

#include <algorithm>
#include <cstdio>

#include "Capture/Video.h"
#include "Core/Log.h"
#include "UI/Texts.h"

using namespace studio;

namespace
{
    constexpr int kFramesBeforePhoto = 2;
    constexpr int kVideoFramesPerSecond = 60;
    constexpr int kFramesBeforeVideo = 8;   // temporal filters need several frames until the image is stable

    constexpr const char* kMemoryWarning = "Low graphics memory: the game can crash";

    PhotoSize g_videoSize{};
    // Never destroyed, because the encoder must not be released while the process ends.
    VideoWriter& g_video = *new VideoWriter;

    // The folder is created when it is missing.
    std::wstring MediaPath(const wchar_t* folderName, PhotoSize size, const wchar_t* extension)
    {
        const std::wstring folder = g_folder + folderName;
        CreateDirectoryW(folder.c_str(), nullptr);
        SYSTEMTIME time;
        GetLocalTime(&time);
        wchar_t name[96];
        swprintf_s(name, L"\\PCBS2_%04d-%02d-%02d_%02d-%02d-%02d-%03d_%dx%d.%s", time.wYear, time.wMonth, time.wDay, time.wHour,
            time.wMinute, time.wSecond, time.wMilliseconds, size.width, size.height, extension);
        return folder + name;
    }

    PhotoSize SelectedSize(int resolution)
    {
        const game::ScreenSize screen = game::ReadScreenSize();
        return CalculatePhotoSize(kResolutions[resolution].height, screen.width, screen.height);
    }
}

namespace studio
{
    bool StopVideo(bool keep)
    {
        if (!g_recording)
            return false;
        g_recording = g_playing = false;
        // The next frame starts like after a focus change.
        g_ready = false;
        game::EndCapture();
        game::SetBlurSamples(BlurSamples(game::ReadScreenSize().height, kLiveRings));
        const bool saved = g_video.Close(keep);
        g_lastTick = GetTickCount64();
        return saved;
    }

    int VideoResolution() { return std::min(g_resolution, kVideoResolutions - 1); }

    void SelectResolution(int resolution)
    {
        if (resolution < 0)
            return;
        const PhotoSize size = SelectedSize(resolution);
        if (g_photoAvailable && !game::CanRenderPhoto(size))
        {
            Notify("This resolution is not supported");
            return;
        }
        g_resolution = resolution;
        if (g_photoAvailable && game::IsGraphicsMemoryLow(size))
            Notify(kMemoryWarning);
    }

    void RequestPhoto()
    {
        if (!g_photoAvailable)
            Notify("Photos are not available in this game version");
        else if (!g_photoCountdown)
        {
            // Rendering and encoding block the game, so the message has to appear before.
            Notify(game::IsGraphicsMemoryLow(SelectedSize(g_resolution)) ? kMemoryWarning : "Taking photo...");
            g_photoCountdown = kFramesBeforePhoto;
        }
    }

    void TakePhoto()
    {
        const PhotoSize size = SelectedSize(g_resolution);
        if (!game::CanRenderPhoto(size))
        {
            Notify("This resolution is not supported");
            return;
        }
        g_takingPhoto = true;
        game::SetBlurSamples(BlurSamples(size.height, kPhotoRings));
        const bool saved = game::SavePhoto(g_gameCamera.Get(), size, MediaPath(L"Photos", size, L"png"));
        game::SetBlurSamples(BlurSamples(game::ReadScreenSize().height, kLiveRings));
        g_takingPhoto = false;
        g_lastTick = GetTickCount64();
        if (saved)
        {
            Notify("Photo saved: %d x %d", size.width, size.height);
            return;
        }
        Log("The photo %dx%d could not be saved.", size.width, size.height);
        Notify("The photo could not be saved");
    }

    void StartVideo()
    {
        if (!g_videoAvailable)
        {
            Notify("Videos are not available in this game version");
            return;
        }
        if (g_photoCountdown || !PathComplete())
            return;
        g_videoSize = LimitVideoSize(SelectedSize(VideoResolution()));
        if (!game::CanRenderPhoto(g_videoSize))
        {
            Notify("This resolution is not supported");
            return;
        }
        g_path = BuildPath();
        g_videoFrame = -kFramesBeforeVideo;
        g_playing = g_recording = true;
        game::SetBlurSamples(BlurSamples(g_videoSize.height, kPhotoRings));
        if (g_video.Open(MediaPath(L"Videos", g_videoSize, L"mp4"), g_videoSize, kVideoFramesPerSecond)
            && game::BeginCapture(g_gameCamera.Get(), g_videoSize, kVideoFramesPerSecond))
            return;
        StopVideo(false);
        Log("The video %dx%d could not be started.", g_videoSize.width, g_videoSize.height);
        Notify("The video could not be saved");
    }

    int VideoFrames() { return static_cast<int>(g_path.Seconds() * kVideoFramesPerSecond) + 1; }

    void UpdateVideo(bool ready)
    {
        game::SetCursor(ready ? kCapturedCursor : kFreeCursor);
        if (ready)
        {
            g_keyboard.Update(g_config);
            if (g_keyboard.Pressed(kPlayPath) || g_keyboard.Pressed(kExit))
            {
                StopVideo(false);
                Notify("Video canceled");
                return;
            }
        }
        const bool written = g_videoFrame <= 0 || g_video.Write(game::ReadFrame());
        if (!written || g_videoFrame == VideoFrames())
        {
            const int frames = g_videoFrame;
            if (StopVideo(written))
            {
                Notify("Video saved: %d x %d", g_videoSize.width, g_videoSize.height);
                return;
            }
            Log("The video %dx%d could not be saved after %d frames.", g_videoSize.width, g_videoSize.height, frames);
            Notify("The video could not be saved");
            return;
        }
        g_camera.JumpTo(g_path.At(static_cast<float>(std::max(g_videoFrame, 0)) / kVideoFramesPerSecond), g_config);
        ++g_videoFrame;
        UpdateScene();
    }
}

#pragma once

#include <windows.h>

#include <string>
#include <vector>

#include "Camera/CameraPath.h"
#include "Camera/FreeCamera.h"
#include "Capture/Photo.h"
#include "Core/Bookmarks.h"
#include "Core/Config.h"
#include "Core/Keyboard.h"
#include "Core/Math.h"
#include "Effects/Effects.h"
#include "Effects/Lights.h"
#include "Game/Game.h"
#include "Game/Il2Cpp.h"
#include "UI/Panel.h"

// State and functions that the parts of the photo studio share.
namespace studio
{
    enum class Page { Camera, Effects, Light, Video };
    enum class State { Disabled, Activating, Active, Deactivating, Recovering };

    constexpr float kPanelWidth = 411;
    constexpr float kPanelMargin = 24;
    constexpr game::CursorState kCapturedCursor{ 1, false };   // CursorLockMode.Locked
    constexpr game::CursorState kFreeCursor{ 0, true };        // CursorLockMode.None

    struct Resolution
    {
        const char* name;
        int height;
    };
    constexpr Resolution kResolutions[] = { { "Screen", 0 }, { "4K", 2160 }, { "8K", 4320 } };
    constexpr int kVideoResolutions = 2;   // the encoder does not support 8K

    inline Config g_config;
    inline std::wstring g_folder;
    inline State g_state = State::Disabled;

    inline Keyboard g_keyboard;
    inline FreeCamera g_camera;
    inline game::Hud g_hud;
    inline ULONGLONG g_lastTick = 0;

    // Session data, valid while the photo studio is active.
    inline il2cpp::Handle g_gameCamera;
    inline Pose g_startPose;
    inline std::string g_scene;
    inline bool g_frozen = false;
    inline bool g_ready = true;
    inline bool g_looking = false;
    inline int g_photoCountdown = 0;
    inline bool g_takingPhoto = false;
    inline bool g_playing = false;
    inline float g_pathTime = 0;
    inline CameraPath g_path;
    inline bool g_recording = false;
    inline int g_videoFrame = 0;

    // Choices that are kept until the game is closed.
    inline Panel g_panel;
    inline Panel g_keys;
    inline bool g_panelVisible = true;
    inline bool g_gridVisible = false;
    inline int g_resolution = 1;
    inline bool g_photoAvailable = false;
    inline EffectSettings g_effects;
    inline bool g_effectsAvailable = false;
    inline bool g_focusGuide = false;
    inline bool g_focusGuideAvailable = false;
    inline LightSettings g_lights[kLightCount];
    inline int g_selectedLight = 0;
    inline bool g_controlLight = false;
    inline bool g_lightsAvailable = false;
    inline bool g_videoAvailable = false;
    inline std::vector<PathPoint> g_points;
    inline size_t g_selectedPoint = 0;
    inline bool g_movePoint = false;
    inline float g_pathDuration = 10;   // seconds
    inline Page g_page = Page::Camera;

    inline Bookmarks g_bookmarks;
    inline bool g_nativeUi = false;

    // PhotoStudio.cpp
    void SetFrozen(bool frozen);
    void ResetLights();
    void SaveBookmark(int index);
    void LoadBookmark(int index);
    void UpdateScene();

    // Capture.cpp
    // Returns true when the video is complete. Safe to call more than once.
    bool StopVideo(bool keep);
    // Videos use 4K when 8K is selected for photos.
    int VideoResolution();
    void SelectResolution(int resolution);
    void RequestPhoto();
    void TakePhoto();
    void StartVideo();
    int VideoFrames();
    // Every call reads the frame that shows the pose of the previous call. The recording continues without the focus of the game.
    void UpdateVideo(bool ready);

    // PathEditor.cpp
    CameraPath BuildPath();
    bool PathComplete();
    void AddPathPoint();
    // The new point is halfway to the next one, or to the previous one at the end of the path.
    void InsertBetweenPoints();
    void PlayPath();

    // Pages.cpp
    void SetPanelVisible(bool visible);
    std::string WithKey(const char* text, Action action);
    bool CanControlLight();
    bool CanControlPoint();
    // Returns true when the photo studio should end.
    bool UpdatePanel(float wheel);

    // Overlay.cpp
    void Notify(const char* format, ...);
    // Problems with the menus of the game must not end the photo studio.
    void UpdateInterfaceGuarded();
    void DrawGuiGuarded();
}

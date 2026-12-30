#include "Core/PhotoStudio.h"

#include <windows.h>

#include <algorithm>
#include <iterator>

#include "Core/Files.h"
#include "Core/Log.h"
#include "Core/Session.h"
#include "Core/Version.h"
#include "Effects/FocusGuide.h"
#include "Game/Hooks.h"
#include "UI/Guides.h"
#include "UI/NativeUi.h"
#include "UI/PauseMenu.h"
#include "UI/Texts.h"

using namespace studio;

namespace
{
    constexpr float kDegreesPerMouseUnit = 2.0f;
    constexpr float kMaximumDeltaTime = 0.1f;
    constexpr float kFovRepeatDelay = 0.35f;
    constexpr float kFovRepeatInterval = 0.03f;
    constexpr int kFramesIgnoredAfterCapture = 2;
    constexpr int kFramesBlockedAfterRelease = 2;
    constexpr ULONGLONG kMaximumBlockTime = 2000;
    constexpr ULONGLONG kMaximumTimeWithoutTick = 2000;
    constexpr int kMaximumFailures = 3;
    constexpr ULONGLONG kMaximumMenuCloseTime = 2000;
    constexpr int kStableFramesAfterMenu = 3;

    int g_failures = 0;

    game::CameraOverride g_override;
    bool g_overrideApplied = false;

    // Session data, valid while the photo studio is active.
    game::Context g_context;
    game::CursorState g_savedCursor{ 0, true };
    float g_savedTimeScale = 1;
    int g_ignoredFrames = 0;
    float g_fovRepeat = 0;

    // The pause menu needs a moment to close before the photo studio can start.
    bool g_menuAvailable = false;
    bool g_menuClicked = false;
    ULONGLONG g_menuDeadline = 0;
    game::Context g_menuContext;
    int g_menuStableFrames = 0;

    // The end of a session keeps the game input blocked until the key that ended it is released.
    Key g_releaseKey;
    ULONGLONG g_blockEnd = 0;
    int g_blockedFrames = 0;

    // Last pose for RestoreCameraOnDisable=false.
    std::string g_lastScene;
    Pose g_lastPose;

    bool g_bookmarkFileUsable = true;

    std::wstring BookmarkPath() { return g_folder + L"PCBS2.PhotoStudio.bookmarks.ini"; }

    void Activate()
    {
        SelectLanguage(game::LanguageCode());
        const char* obstacle = game::ReadContext(g_context);
        if (!obstacle && game::InMainMenu())
            obstacle = "the main menu is open";
        if (obstacle)
        {
            Log("Not activated: %s.", obstacle);
            Notify("Photo Studio unavailable: %s", Translate(obstacle));
            return;
        }

        g_state = State::Activating;
        g_gameCamera.Set(g_context.camera);
        g_startPose = game::ReadPose(g_context.camera);
        g_scene = game::SceneName();
        g_savedCursor = game::ReadCursor();
        g_hud.Begin(g_context.controller);

        g_camera.Start(g_startPose, g_config);
        // The positions of the lights and the camera path belong to their scene.
        if (g_lastScene != g_scene)
        {
            ResetLights();
            g_points.clear();
            g_path = {};
        }
        if (!g_config.restoreCameraOnDisable && g_lastScene == g_scene)
            g_camera.JumpTo(g_lastPose, g_config);
        g_keyboard.Suppress();
        g_blockedFrames = 0;
        g_ready = true;
        g_ignoredFrames = 0;
        g_fovRepeat = 0;
        g_looking = false;
        g_photoCountdown = 0;
        g_playing = false;
        g_panel.Reset();
        g_state = State::Active;

        Log("Enabled in scene %s, state %s.", g_scene.c_str(), il2cpp::ClassName(g_context.state));
        if (g_config.verboseLogging)
            Log("Camera position %.3f %.3f %.3f, field of view %.2f, time scale %.2f.", g_startPose.position.x,
                g_startPose.position.y, g_startPose.position.z, g_startPose.fov, game::TimeScale());

        Notify("Photo Studio");
        if (g_config.freezeGameOnEnable)
            SetFrozen(true);
        if (g_config.hideHudOnEnable)
            g_hud.SetVisible(false);
    }

    // Runs one restore step. A failing step must not prevent the following ones.
    void Restore(const char* name, void (*step)())
    {
        __try
        {
            step();
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            Log("Restoring the %s failed.", name);
        }
    }

    void LogCameraDrift()
    {
        game::Context current;
        game::ReadContext(current);
        if (current.camera != g_gameCamera.Get())
            return;
        const float distance = Length(game::ReadPose(current.camera).position - g_startPose.position);
        Log("The game camera is %.4f units away from its position at activation.", distance);
    }

    // Safe to call in every state and more than once.
    void Deactivate(const char* reason, Key releaseKey = {})
    {
        if (g_state == State::Disabled || g_state == State::Deactivating)
            return;
        g_state = State::Deactivating;
        g_photoCountdown = 0;
        g_takingPhoto = false;
        g_playing = false;

        g_lastPose = g_camera.Current();
        g_lastScene = g_scene;
        Restore("video", [] { StopVideo(false); });
        Restore("time scale", [] { SetFrozen(false); });
        Restore("interface", [] { g_hud.End(); });
        Restore("image effects", game::RemoveEffects);
        Restore("lights", game::RemoveLights);
        Restore("focus guide", game::RemoveFocusGuide);
        Restore("cursor", [] { game::SetCursor(g_savedCursor); });
        if (g_config.verboseLogging)
            Restore("diagnostics", LogCameraDrift);
        g_gameCamera.Clear();
        g_context = {};

        g_releaseKey = releaseKey;
        g_blockEnd = GetTickCount64() + kMaximumBlockTime;
        g_blockedFrames = kFramesBlockedAfterRelease;
        g_state = State::Disabled;

        Log("Disabled: %s.", reason);
        Notify("Photo Studio closed");
    }

    float Direction(Action positive, Action negative)
    {
        return static_cast<float>(g_keyboard.Down(positive)) - static_cast<float>(g_keyboard.Down(negative));
    }

    void UpdateFov(float deltaTime)
    {
        if (g_keyboard.Pressed(kResetFov))
        {
            g_camera.SetFov(g_startPose.fov, g_config);
            Notify("Field of view: %.4g°", g_camera.Current().fov);
        }

        const float direction = Direction(kIncreaseFov, kDecreaseFov);
        if (direction == 0)
        {
            g_fovRepeat = 0;
            return;
        }
        int steps = 0;
        if (g_keyboard.Pressed(kIncreaseFov) || g_keyboard.Pressed(kDecreaseFov))
        {
            steps = 1;
            g_fovRepeat = kFovRepeatDelay;
        }
        else
            for (g_fovRepeat -= deltaTime; g_fovRepeat <= 0; g_fovRepeat += kFovRepeatInterval)
                ++steps;
        if (!steps)
            return;
        g_camera.SetFov(g_camera.Current().fov + direction * static_cast<float>(steps) * g_config.fovStep, g_config);
        Notify("Field of view: %.4g°", g_camera.Current().fov);
    }

    void UpdateActions(float wheel, float deltaTime)
    {
        if (g_keyboard.Pressed(kResetCamera))
            g_camera.JumpTo(g_startPose, g_config);
        if (g_keyboard.Pressed(kResetRoll))
            g_camera.SetRoll(0);
        if (g_keyboard.Pressed(kToggleHud))
        {
            g_hud.SetVisible(!g_hud.Visible());
            Notify(g_hud.Visible() ? "HUD visible" : "HUD hidden");
        }
        if (g_keyboard.Pressed(kToggleFreeze))
        {
            SetFrozen(!g_frozen);
            Notify(g_frozen ? "Game frozen" : "Game resumed");
        }
        if (g_keyboard.Pressed(kToggleGrid))
            g_gridVisible = !g_gridVisible;
        // Alt+Tab reaches the game before the focus changes.
        if (g_keyboard.Pressed(kTogglePanel) && !IsKeyDown({ VK_MENU }))
            SetPanelVisible(!g_panelVisible);
        if (g_keyboard.Pressed(kControlLight) && CanControlLight())
            g_controlLight = !g_controlLight;
        if (g_keyboard.Pressed(kControlLight) && CanControlPoint())
            g_movePoint = !g_movePoint;
        if (g_keyboard.Pressed(kAddPathPoint))
            AddPathPoint();
        if (g_keyboard.Pressed(kPlayPath))
            PlayPath();
        if (g_keyboard.Pressed(kTakePhoto))
            RequestPhoto();
        if (g_keyboard.PressedNumber() >= 0)
        {
            if (g_keyboard.ControlDown())
                SaveBookmark(g_keyboard.PressedNumber());
            else
                LoadBookmark(g_keyboard.PressedNumber());
        }
        if (wheel != 0)
        {
            g_camera.ChangeSpeed(std::clamp(wheel, -10.0f, 10.0f), g_config);
            Notify("Movement speed: %.3g", g_camera.Speed());
        }
        UpdateFov(deltaTime);
    }

    void UpdateCamera(const game::MouseInput& mouse, float deltaTime)
    {
        CameraInput input;
        input.right = Direction(kRight, kLeft);
        input.up = Direction(kUp, kDown);
        input.forward = Direction(kForward, kBackward);
        input.roll = Direction(kRollLeft, kRollRight);
        input.fast = g_keyboard.Down(kFast);
        input.slow = g_keyboard.Down(kSlow);

        const float sensitivity = g_config.mouseSensitivity * kDegreesPerMouseUnit;
        input.yaw = mouse.x * sensitivity;
        input.pitch = mouse.y * sensitivity * (g_config.invertYAxis ? 1.0f : -1.0f);
        if (g_controlLight && CanControlLight())
        {
            Pose& light = g_lights[g_selectedLight].pose;
            light = MoveObject(light, input, g_camera, deltaTime, g_config);
            input = {};
        }
        else if (g_movePoint && CanControlPoint())
        {
            Pose& point = g_points[g_selectedPoint].pose;
            point = MoveObject(point, input, g_camera, deltaTime, g_config);
            input = {};
        }
        g_camera.Update(input, deltaTime, g_config);
    }

    void UpdateFocusGuide()
    {
        const game::ScreenSize screen = game::ReadScreenSize();
        const float aspect = static_cast<float>(screen.width) / static_cast<float>(std::max(screen.height, 1));
        // The lines are objects of the scene, so they have to disappear before a photo.
        const bool visible = g_focusGuide && g_effectsAvailable && g_effects.depthOfField && g_panelVisible && !g_photoCountdown && !g_playing;
        g_focusGuideAvailable =
            game::UpdateFocusGuide(visible, g_camera.Current(), CalculateFocusRange(g_effects.focusDistance, g_effects.aperture), aspect);
    }

    // Failing effects and lights must not end the photo studio.
    void UpdateGuarded(const char* name, bool& available, void (*update)(), void (*remove)())
    {
        if (!available)
            return;
        __try
        {
            update();
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            Log("Unexpected error 0x%08lX in the %s. They are now off.", GetExceptionCode(), name);
            available = false;
            g_page = Page::Camera;
            Restore(name, remove);
        }
    }

    // The camera stays where the path ends or is stopped.
    void UpdatePath(float deltaTime)
    {
        g_pathTime += deltaTime;
        g_camera.JumpTo(g_path.At(g_pathTime), g_config);
        if (g_pathTime >= g_path.Seconds() || g_keyboard.Pressed(kPlayPath) || g_keyboard.Pressed(kExit))
        {
            g_playing = false;
            g_panel.Reset();
        }
        UpdateScene();
    }

    void UpdateActive(bool focused, bool togglePressed)
    {
        game::Context current;
        const char* obstacle = game::ReadContext(current);
        if (obstacle)
            return Deactivate(obstacle);
        if (!(current == g_context))
            return Deactivate("the game changed its camera or state");
        if (togglePressed)
            return Deactivate("toggle key", g_config.keys[kToggle]);

        const bool ready = focused && !game::OverlayOpen();
        if (g_recording)
            return UpdateVideo(ready);
        if (!ready)
        {
            g_ready = false;
            return;
        }
        if (!g_ready)
        {
            // The first mouse deltas after a focus change contain the jump to the new cursor position.
            g_ready = true;
            g_keyboard.Suppress();
            g_panel.Reset();
            g_ignoredFrames = kFramesIgnoredAfterCapture;
        }

        const bool looking = !g_panelVisible || g_playing || (IsKeyDown(SecondaryMouseButton()) && !g_panel.Dragging());
        if (looking && !g_looking)
            g_ignoredFrames = kFramesIgnoredAfterCapture;
        g_looking = looking;
        game::SetCursor(looking ? kCapturedCursor : kFreeCursor);

        g_keyboard.Update(g_config);
        const float deltaTime = std::clamp(game::UnscaledDeltaTime(), 0.0f, kMaximumDeltaTime);
        if (g_playing)
            return UpdatePath(deltaTime);
        if (g_keyboard.Pressed(kExit))
            return Deactivate("exit key", g_config.keys[kExit]);

        game::MouseInput mouse = game::ReadMouse();
        if (g_ignoredFrames > 0)
        {
            --g_ignoredFrames;
            mouse = {};
        }
        const float wheel = mouse.wheel;
        if (!g_looking)
            mouse = { 0, 0, g_panelVisible && g_panel.Hovered() ? 0 : wheel };
        UpdateActions(mouse.wheel, deltaTime);
        if (g_panelVisible && UpdatePanel(wheel))
            return Deactivate("closed in the panel", PrimaryMouseButton());
        UpdateCamera(mouse, deltaTime);
        UpdateScene();
        if (g_photoCountdown && --g_photoCountdown == 0)
            TakePhoto();
    }

    void UpdateMenu()
    {
        game::UpdatePauseMenu();
        const ULONGLONG now = GetTickCount64();
        if (g_menuClicked)
        {
            g_menuClicked = false;
            g_menuDeadline = now + kMaximumMenuCloseTime;
            g_menuContext = {};
            g_menuStableFrames = 0;
            game::ClosePauseMenu();
        }
        if (!g_menuDeadline)
            return;

        game::Context context;
        const bool stable = !game::ReadContext(context) && context == g_menuContext;
        g_menuContext = context;
        g_menuStableFrames = stable ? g_menuStableFrames + 1 : 0;
        if (g_menuStableFrames < kStableFramesAfterMenu && now < g_menuDeadline)
            return;
        g_menuDeadline = 0;
        Activate();
    }

    // A failing pause menu must not affect the photo studio itself.
    void RunMenuStep(void (*step)())
    {
        __try
        {
            step();
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            Log("Unexpected error 0x%08lX in the pause menu. The entry is now off.", GetExceptionCode());
            g_menuAvailable = false;
            g_menuDeadline = 0;
        }
    }

    // The menu opens after the tick. Without this call, its first frame would appear without the entry.
    void LateUpdate()
    {
        if (g_menuAvailable && g_state == State::Disabled)
            RunMenuStep(game::UpdatePauseMenu);
    }

    void MenuButtonClicked(il2cpp::Object button)
    {
        if (g_menuAvailable && g_state == State::Disabled && game::IsPauseMenuEntry(button))
            g_menuClicked = true;
    }

    void UpdateInputBlock()
    {
        if (g_blockedFrames > 0 && (!IsKeyDown(g_releaseKey) || GetTickCount64() > g_blockEnd))
            --g_blockedFrames;
    }

    void Update()
    {
        g_lastTick = GetTickCount64();
        g_keyboard.UpdateToggle(g_config);
        const bool toggle = g_keyboard.Pressed(kToggle);

        if (g_state == State::Active)
        {
            const bool focused = IsGameFocused();
            UpdateActive(focused, toggle && focused);
            return;
        }
        if (g_blockedFrames > 0)
            UpdateInputBlock();
        if (g_menuAvailable)
            RunMenuStep(UpdateMenu);
        if (toggle && g_state == State::Disabled && IsGameFocused())
            Activate();
    }

    void Recover()
    {
        if (g_state == State::Disabled)
            return;
        g_state = State::Recovering;
        Deactivate("an internal error occurred");
        // Later ticks no longer count down the input block once the addon has given up.
        if (g_failures >= kMaximumFailures)
            g_blockedFrames = 0;
    }

    // The hooks fall back to the unmodified game if the loader stops calling the addon. A photo may take longer.
    bool IsActive()
    {
        return g_state == State::Active && (g_takingPhoto || GetTickCount64() - g_lastTick < kMaximumTimeWithoutTick);
    }

    bool BeginCamera()
    {
        if (!IsActive() || g_overrideApplied)
            return false;
        const Pose& pose = g_camera.Current();
        g_overrideApplied = g_override.Apply(g_gameCamera.Get(), pose, pose.fov != g_startPose.fov, g_config);
        return g_overrideApplied;
    }

    void EndCamera()
    {
        g_overrideApplied = false;
        g_override.Restore();
    }

    bool IsBlocked() { return IsActive() || (g_blockedFrames > 0 && GetTickCount64() < g_blockEnd + kMaximumBlockTime); }

    void LoadConfig()
    {
        const std::wstring path = g_folder + L"PCBS2.PhotoStudio.ini";
        std::string text;
        const ReadResult result = ReadTextFile(path, text);
        if (result != ReadResult::Ok)
        {
            text = DefaultConfigText();
            if (result == ReadResult::Failed)
                Log("PCBS2.PhotoStudio.ini could not be read, using defaults.");
            else if (!WriteWholeFile(path, text))
                Log("PCBS2.PhotoStudio.ini could not be created, using defaults.");
        }
        Messages messages;
        g_config = ParseConfig(text, messages);
        for (const std::string& message : messages)
            Log("%s", message.c_str());
    }

    void LoadBookmarks()
    {
        if (!g_config.bookmarksEnabled || !g_config.bookmarksPersistent)
            return;
        std::string text;
        const ReadResult result = ReadTextFile(BookmarkPath(), text);
        if (result == ReadResult::Ok)
            g_bookmarks = ParseBookmarks(text);
        else if (result == ReadResult::Failed)
        {
            // Saving would replace bookmarks that are still in the unreadable file.
            g_bookmarkFileUsable = false;
            Log("The bookmark file could not be read. Bookmarks are kept for this session only.");
        }
    }
}

namespace studio
{
    void SetFrozen(bool frozen)
    {
        if (frozen == g_frozen)
            return;
        if (frozen)
            g_savedTimeScale = game::TimeScale();
        g_frozen = frozen;
        game::SetTimeScale(frozen ? 0 : g_savedTimeScale);
    }

    void ResetLights() { std::fill(std::begin(g_lights), std::end(g_lights), LightSettings{}); }

    void SaveBookmark(int index)
    {
        g_bookmarks.slots[index] = { g_scene, g_camera.Current() };
        Notify("Camera position %d saved", index + 1);
        if (!g_config.bookmarksPersistent || !g_bookmarkFileUsable)
            return;
        if (!WriteWholeFile(BookmarkPath(), FormatBookmarks(g_bookmarks)))
            Log("The bookmark file could not be written.");
    }

    void LoadBookmark(int index)
    {
        const Bookmark& bookmark = g_bookmarks.slots[index];
        if (bookmark.scene.empty())
            Notify("Camera position %d is empty", index + 1);
        else if (bookmark.scene != g_scene)
            Notify("Camera position %d belongs to another scene", index + 1);
        else
        {
            g_camera.MoveTo(bookmark.pose, g_config.smoothTransition ? g_config.transitionDuration : 0, g_config);
            Notify("Camera position %d loaded", index + 1);
        }
    }

    void UpdateScene()
    {
        UpdateGuarded("image effects", g_effectsAvailable, [] { game::ApplyEffects(g_gameCamera.Get(), g_effects); }, game::RemoveEffects);
        UpdateGuarded("lights", g_lightsAvailable, [] { game::ApplyLights(g_lights); }, game::RemoveLights);
        UpdateGuarded("focus guide", g_focusGuideAvailable, UpdateFocusGuide, game::RemoveFocusGuide);
    }
}

namespace photostudio
{
    bool Initialize()
    {
        g_folder = ModuleFolder();
        OpenLog(g_folder + L"PCBS2.PhotoStudio.log");
        Log("Version %s", PHOTOSTUDIO_VERSION);
        LoadConfig();
        if (!g_config.enabled)
        {
            Log("Disabled in PCBS2.PhotoStudio.ini.");
            return true;
        }
        LoadBookmarks();

        if (!il2cpp::Initialize() || !game::Resolve()
            || !InstallHooks({ BeginCamera, EndCamera, IsBlocked, LateUpdate, DrawGuiGuarded, MenuButtonClicked }))
        {
            Log("This game version is not supported. The addon stays inactive.");
            return false;
        }
        g_nativeUi = game::ResolveNativeUi();
        if (!g_nativeUi)
            Log("The design of the game is not available. The panel uses a simple look.");
        g_panelVisible = g_nativeUi || game::CanDraw();
        g_photoAvailable = game::ResolvePhoto();
        if (!g_photoAvailable)
            Log("Photos are not available in this game version.");
        g_videoAvailable = g_photoAvailable && game::CanCaptureVideo();
        if (!g_videoAvailable)
            Log("Videos are not available in this game version.");
        g_effectsAvailable = game::ResolveEffects();
        if (!g_effectsAvailable)
            Log("Image effects are not available in this game version.");
        g_focusGuideAvailable = game::ResolveFocusGuide();
        if (!g_focusGuideAvailable)
            Log("The focus guide is not available in this game version.");
        g_lightsAvailable = game::ResolveLights();
        if (!g_lightsAvailable)
            Log("Lights are not available in this game version.");
        g_menuAvailable = game::ResolvePauseMenu();
        if (!g_menuAvailable)
            Log("The pause menu entry is not available in this game version.");
        Log("Ready.");
        return true;
    }

    void Tick()
    {
        if (!g_config.enabled || g_failures >= kMaximumFailures)
            return;
        __try
        {
            Update();
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            ++g_failures;
            Log("Unexpected error 0x%08lX in tick.%s", GetExceptionCode(),
                g_failures >= kMaximumFailures ? " The Photo Studio stays off until the game is restarted." : "");
            Recover();
        }
        UpdateInterfaceGuarded();
    }

    void Shutdown()
    {
        if (g_config.enabled)
            Deactivate("the game is closing");
    }
}

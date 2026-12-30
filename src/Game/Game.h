#pragma once

#include <string>
#include <vector>

#include "Camera/FreeCamera.h"
#include "Core/Config.h"
#include "Game/Il2Cpp.h"
#include "UI/Panel.h"

// Typed access to the parts of Unity and the game that the addon needs. Main thread only.
namespace game
{
    // Resolves all required classes, methods and fields by name. Every missing item is logged.
    bool Resolve();

    // A destroyed Unity object keeps its managed part but loses the native pointer.
    bool IsAlive(il2cpp::Object object);

    // Destroys a Unity object, if it still exists, and clears the handle.
    void Destroy(il2cpp::Handle& handle);

    // The objects that define the current situation. The photo studio ends when any of them changes.
    struct Context
    {
        il2cpp::Object controller = nullptr;
        il2cpp::Object camera = nullptr;
        il2cpp::Object state = nullptr;
        int scene = 0;

        bool operator==(const Context& other) const
        {
            return controller == other.controller && camera == other.camera && state == other.state && scene == other.scene;
        }
    };

    // Returns null when the photo studio may run in this context, otherwise the reason why not.
    const char* ReadContext(Context& context);

    std::string SceneName();
    // The language selected in the options, such as "de" or "en-GB". Empty if it is unknown.
    std::string LanguageCode();
    bool InMainMenu();
    bool OverlayOpen();
    Pose ReadPose(il2cpp::Object camera);

    float UnscaledDeltaTime();
    float TimeScale();
    void SetTimeScale(float scale);

    struct CursorState
    {
        int lockState;
        bool visible;
    };
    CursorState ReadCursor();
    void SetCursor(CursorState state);

    struct MouseInput
    {
        float x, y, wheel;
    };
    MouseInput ReadMouse();

    struct ScreenSize
    {
        int width, height;
    };
    ScreenSize ReadScreenSize();

    // The origin is the upper left corner of the screen.
    void ReadMousePosition(float& x, float& y);

    // Renders with a different pose and lens for a limited time. The game never observes the change.
    class CameraOverride
    {
    public:
        // Returns false without changing anything when the camera no longer exists.
        bool Apply(il2cpp::Object camera, const Pose& pose, bool overrideFov, const Config& config);
        void Restore();

    private:
        il2cpp::Object camera_ = nullptr;
        il2cpp::Object transform_ = nullptr;
        Vec3 position_{};
        Quat rotation_{};
        float fieldOfView_ = 0, focalLength_ = 0, nearClipPlane_ = 0;
        bool physical_ = false, lensChanged_ = false, nearClipChanged_ = false, occlusionChanged_ = false;
    };

    // Uses the game's own interface toggle and preserves the state of every single canvas.
    class Hud
    {
    public:
        void Begin(il2cpp::Object controller);
        void SetVisible(bool visible);
        void End();
        bool Visible() const { return visible_; }

    private:
        il2cpp::Handle controller_;
        il2cpp::Handle hiddenCursor_;
        std::vector<il2cpp::Handle> disabledCanvases_;
        bool initiallyVisible_ = true;
        bool visible_ = true;
    };

    // False when the panel and notifications cannot be drawn in this game version.
    bool CanDraw();

    // Draws a simple look without the elements of the game. Must be called from an OnGUI callback. Coordinates refer to a screen with 1080 lines.
    void Draw(const std::vector<DrawItem>& items);
}

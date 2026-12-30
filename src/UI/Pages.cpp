#include "Core/Session.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <iterator>
#include <utility>

#include "UI/Guides.h"
#include "UI/Texts.h"

using namespace studio;

namespace
{
    constexpr float kMinimumFocus = 0.1f;
    constexpr float kMaximumFocus = 30;
    constexpr float kEffectsHeight = 634;   // shows eight of the sliders or all settings of the depth of field with five more
    constexpr float kKeysWidth = 330;
    constexpr int kColorSteps = 96;

    std::string KeyLabel(Action action)
    {
        constexpr const char* kShortNames[][2] = { { "LeftShift", "Shift" }, { "RightShift", "Shift" }, { "LeftControl", "Ctrl" },
            { "RightControl", "Ctrl" }, { "LeftAlt", "Alt" }, { "RightAlt", "Alt" }, { "Escape", "Esc" }, { "Plus", "+" }, { "Minus", "-" } };
        const Key key = g_config.keys[action];
        if (!key.primary)
            return {};
        const std::string name = KeyName(key);
        for (const auto& [full, abbreviation] : kShortNames)
            if (name == full)
                return Translate(abbreviation);
        return name;
    }

    std::string Format(const char* format, float value)
    {
        char text[32];
        _snprintf_s_l(text, sizeof(text), _TRUNCATE, format, NeutralLocale(), value);
        return text;
    }

    void BuildCameraControls()
    {
        const float fovRange = std::max(g_config.maximumFov - g_config.minimumFov, 0.001f);
        float position = (g_camera.Current().fov - g_config.minimumFov) / fovRange;
        if (g_panel.Slider(Translate("Field of view"), Format("%.1f°", g_camera.Current().fov), position, g_config.fovStep / fovRange))
            g_camera.SetFov(g_config.minimumFov + position * fovRange, g_config);

        if (g_config.enableRoll)
        {
            float roll = WrapDegrees(g_camera.Roll(g_config));
            // Avoids "-0.0".
            if (std::fabs(roll) < 0.05f)
                roll = 0;
            position = roll / 360 + 0.5f;
            if (g_panel.Slider(Translate("Roll"), Format("%.1f°", roll), position, 1 / 360.0f))
                g_camera.SetRoll((position - 0.5f) * 360);
        }

        // Speeds span several orders of magnitude.
        const float speedRange = std::max(std::log(g_config.maximumSpeed / g_config.minimumSpeed), 0.001f);
        position = std::log(g_camera.Speed() / g_config.minimumSpeed) / speedRange;
        if (g_panel.Slider(Translate("Movement speed"), Format("%.3g", g_camera.Speed()), position, 0.02f))
            g_camera.SetSpeed(g_config.minimumSpeed * std::exp(position * speedRange), g_config);

        g_panel.Space();
        if (g_panel.Button(WithKey("Reset camera", kResetCamera)))
            g_camera.JumpTo(g_startPose, g_config);
    }

    void BuildBookmarkControls()
    {
        if (!g_config.bookmarksEnabled)
            return;
        g_panel.Section(Translate("Camera positions"));
        std::vector<Cell> cells;
        for (int i = 0; i < kBookmarkCount; ++i)
            cells.push_back({ std::to_string(i + 1), g_bookmarks.slots[i].scene == g_scene });
        const int clicked = g_panel.Row(cells);
        if (clicked >= 0 && g_keyboard.ControlDown())
            SaveBookmark(clicked);
        else if (clicked >= 0)
            LoadBookmark(clicked);
        g_panel.Hint(Translate("Click to load, Ctrl + click to save"));
    }

    bool ValueSlider(const char* name, const char* format, float& value, float minimum, float maximum, float step,
        const std::vector<Color>& colors = {})
    {
        const float range = maximum - minimum;
        float position = (value - minimum) / range;
        // Adding zero turns "-0" into "0".
        if (!g_panel.Slider(Translate(name), Format(format, value), position, step / range, colors))
            return false;
        value = std::round((minimum + position * range) / step) * step + 0.0f;
        return true;
    }

    void ApertureSlider()
    {
        // The usual steps of a lens.
        constexpr float kApertures[] = { 1.4f, 1.6f, 1.8f, 2, 2.2f, 2.5f, 2.8f, 3.2f, 3.5f, 4, 4.5f, 5, 5.6f, 6.3f, 7.1f, 8, 9, 10, 11, 13, 14,
            16, 18, 20, 22 };
        constexpr float kLast = static_cast<float>(std::size(kApertures) - 1);
        const auto selected = std::lower_bound(std::begin(kApertures), std::end(kApertures) - 1, g_effects.aperture);
        float position = static_cast<float>(selected - std::begin(kApertures)) / kLast;
        if (g_panel.Slider(Translate("Aperture"), Format("f/%.3g", g_effects.aperture), position, 1 / kLast))
            g_effects.aperture = kApertures[static_cast<size_t>(position * kLast + 0.5f)];
    }

    void BuildEffectControls()
    {
        g_panel.BeginScroll(kEffectsHeight);
        if (g_panel.Toggle(Translate("Depth of field"), {}, g_effects.depthOfField))
            g_effects.depthOfField = !g_effects.depthOfField;
        if (g_effects.depthOfField)
        {
            // Close distances need finer steps.
            const float range = std::log(kMaximumFocus / kMinimumFocus);
            float position = std::log(g_effects.focusDistance / kMinimumFocus) / range;
            if (g_panel.Slider(Translate("Focus distance"), Format("%.2f m", g_effects.focusDistance), position, 0.01f))
                g_effects.focusDistance = kMinimumFocus * std::exp(position * range);
            ApertureSlider();
            if (g_focusGuideAvailable && g_panel.Toggle(Translate("Focus guide"), {}, g_focusGuide))
                g_focusGuide = !g_focusGuide;
        }
        ValueSlider("Exposure", "%.1f", g_effects.exposure, -3, 3, 0.1f);
        ValueSlider("Contrast", "%.0f", g_effects.contrast, -100, 100, 1);
        ValueSlider("Highlights", "%.0f", g_effects.highlights, -100, 100, 1);
        ValueSlider("Shadows", "%.0f", g_effects.shadows, -100, 100, 1);
        ValueSlider("Saturation", "%.0f", g_effects.saturation, -100, 100, 1);
        ValueSlider("Color temperature", "%.0f", g_effects.temperature, -100, 100, 1);
        ValueSlider("Tint", "%.0f", g_effects.tint, -100, 100, 1);
        ValueSlider("Vignette", "%.0f %%", g_effects.vignette, 0, 100, 1);
        ValueSlider("Film grain", "%.0f %%", g_effects.grain, 0, 100, 1);
        ValueSlider("Chromatic aberration", "%.0f %%", g_effects.aberration, 0, 100, 1);
        g_panel.EndScroll();
        if (g_panel.Button(Translate("Reset effects")))
            g_effects = {};
    }

    std::vector<Color> ColorScale(float hueStart, float hueEnd, float saturationStart)
    {
        std::vector<Color> colors;
        for (int i = 0; i < kColorSteps; ++i)
        {
            const float position = static_cast<float>(i) / (kColorSteps - 1);
            colors.push_back(ColorOfHue(hueStart + (hueEnd - hueStart) * position, saturationStart + (100 - saturationStart) * position));
        }
        return colors;
    }

    void BuildLightControls()
    {
        std::vector<Cell> cells;
        for (int i = 0; i < kLightCount; ++i)
            cells.push_back({ std::to_string(i + 1), i == g_selectedLight });
        const int selected = g_panel.Row(cells);
        if (selected >= 0)
            g_selectedLight = selected;

        LightSettings& light = g_lights[g_selectedLight];
        if (g_panel.Toggle(Translate("Light") + (" " + std::to_string(g_selectedLight + 1)), {}, light.on))
        {
            light.on = !light.on;
            g_controlLight = light.on;
        }
        if (light.on && !light.placed)
        {
            light.pose = PoseInFrontOf(g_camera.Current(), g_selectedLight);
            light.placed = true;
        }
        if (light.on)
        {
            ValueSlider("Brightness", "%.0f %%", light.brightness, 1, 100, 1);
            ValueSlider("Beam angle", "%.0f°", light.beamAngle, 10, 150, 1);
            // The hue of white light would have no effect.
            if (ValueSlider("Hue", "%.0f°", light.hue, 0, 360, 1, ColorScale(0, 360, 100)) && light.saturation == 0)
                light.saturation = 100;
            ValueSlider("Saturation", "%.0f %%", light.saturation, 0, 100, 1, ColorScale(light.hue, light.hue, 0));
            if (g_panel.Toggle(Translate("Shadows"), {}, light.shadows))
                light.shadows = !light.shadows;
            if (g_panel.Toggle(Translate("Move light"), KeyLabel(kControlLight), g_controlLight))
                g_controlLight = !g_controlLight;
            g_panel.Space();
            if (g_panel.Button(Translate("Move light to camera")))
                light.pose = g_camera.Current();
        }
        else
        {
            g_panel.Space();
            g_panel.Hint(Translate("A new light appears in front of the camera"));
        }
        if (g_panel.Button(Translate("Remove all lights")))
            ResetLights();
    }

    void BuildPointControls()
    {
        constexpr size_t kPointsPerRow = 9;
        for (size_t first = 0; first < g_points.size(); first += kPointsPerRow)
        {
            std::vector<Cell> cells;
            for (size_t i = first; i < first + kPointsPerRow; ++i)
                cells.push_back({ i < g_points.size() ? std::to_string(i + 1) : std::string(), i == g_selectedPoint });
            const int clicked = g_panel.Row(cells);
            if (clicked >= 0 && first + clicked < g_points.size())
                g_selectedPoint = first + clicked;
        }

        PathPoint& point = g_points[g_selectedPoint];
        const int view = g_panel.ButtonPair(Translate("Go to point"), Translate("Use current view"));
        if (view == 0)
            g_camera.JumpTo(point.pose, g_config);
        else if (view == 1)
            point.pose = g_camera.Current();
        if (g_panel.Toggle(Translate("Move point"), KeyLabel(kControlLight), g_movePoint))
            g_movePoint = !g_movePoint;
        ValueSlider("Hold", "%.1f s", point.hold, 0, 10, 0.5f);
        // The camera always stops at both ends.
        if (g_selectedPoint > 0 && g_selectedPoint + 1 < g_points.size())
            ValueSlider("Speed at point", "%.0f %%", point.speed, 10, 100, 5);
        if (g_selectedPoint > 0)
            ValueSlider("Curve", "%.0f %%", point.curve, 0, 100, 5);
        g_panel.Space();
        const int change = g_panel.ButtonPair(Translate("Insert point"), Translate("Remove point"));
        if (change == 0)
            InsertBetweenPoints();
        else if (change == 1)
        {
            g_points.erase(g_points.begin() + g_selectedPoint);
            g_selectedPoint = std::min(g_selectedPoint, std::max<size_t>(g_points.size(), 1) - 1);
            g_movePoint = false;
        }
        if (g_panel.Button(Translate("Remove all")))
            g_points.clear();
        g_panel.Space();
    }

    void BuildPathControls()
    {
        g_panel.Section(Translate("Camera path") + (g_path.Valid() ? "  " + Format("%.1f s", g_path.Seconds()) : std::string()));
        if (g_panel.Button(WithKey("Add point", kAddPathPoint)))
            AddPathPoint();
        if (g_points.empty())
        {
            g_panel.Hint(Translate("Fly to a view and add it as a point"));
            g_panel.Space();
        }
        else
            BuildPointControls();
        ValueSlider("Duration", "%.0f s", g_pathDuration, 1, 60, 1);
        g_panel.Space();
        if (g_panel.Button(WithKey("Play / stop", kPlayPath)))
            PlayPath();
        g_path = BuildPath();
    }

    void BuildSceneControls()
    {
        g_panel.Section(Translate("Scene"));
        if (g_panel.Toggle(Translate("Freeze game"), KeyLabel(kToggleFreeze), g_frozen))
            SetFrozen(!g_frozen);
        if (g_panel.Toggle(Translate("Hide HUD"), KeyLabel(kToggleHud), !g_hud.Visible()))
            g_hud.SetVisible(!g_hud.Visible());
        if (g_panel.Toggle(Translate("Grid"), KeyLabel(kToggleGrid), g_gridVisible))
            g_gridVisible = !g_gridVisible;
        g_panel.Space();
    }

    void BuildPageButtons()
    {
        std::vector<Page> pages{ Page::Camera };
        std::vector<Cell> cells{ { Translate("Camera"), g_page == Page::Camera } };
        if (g_effectsAvailable)
        {
            pages.push_back(Page::Effects);
            cells.push_back({ Translate("Effects"), g_page == Page::Effects });
        }
        if (g_lightsAvailable)
        {
            pages.push_back(Page::Light);
            cells.push_back({ Translate("Light"), g_page == Page::Light });
        }
        pages.push_back(Page::Video);
        cells.push_back({ Translate("Video"), g_page == Page::Video });
        const int clicked = g_panel.Row(cells);
        if (clicked >= 0)
        {
            g_page = pages[clicked];
            g_panel.ResetScroll();
        }
    }

    void AddKeyHint(const char* text, std::initializer_list<Action> actions)
    {
        std::vector<std::string> keys;
        for (const Action action : actions)
            if (std::string key = KeyLabel(action); !key.empty())
                keys.push_back(std::move(key));
        if (!keys.empty())
            g_keys.KeyHint(Translate(text), keys);
    }

    void BuildKeyHints()
    {
        const bool light = g_controlLight && CanControlLight(), point = g_movePoint && CanControlPoint();
        g_keys.Begin(kPanelMargin, 0, kKeysWidth, {});
        g_keys.Section(light ? Translate("Light") + (" " + std::to_string(g_selectedLight + 1))
            : point ? Translate("Point") + (" " + std::to_string(g_selectedPoint + 1)) : Translate("Camera"));
        AddKeyHint("Move", { kForward, kLeft, kBackward, kRight });
        AddKeyHint("Up / down", { kUp, kDown });
        g_keys.KeyHint(Translate(light ? "Turn light" : point ? "Turn point" : "Look around"), { Translate("Right mouse button") });
        g_keys.KeyHint(Translate("Movement speed"), { Translate("Mouse wheel") });
        AddKeyHint("Faster / slower", { kFast, kSlow });
        if (!light && !point)
        {
            if (g_config.enableRoll)
                AddKeyHint("Roll", { kRollLeft, kRollRight });
            AddKeyHint("Field of view", { kIncreaseFov, kDecreaseFov });
        }
        if (CanControlLight())
            AddKeyHint("Camera / light", { kControlLight });
        if (CanControlPoint())
            AddKeyHint("Camera / point", { kControlLight });
        if (g_page == Page::Video)
        {
            AddKeyHint("Add point", { kAddPathPoint });
            AddKeyHint("Play / stop", { kPlayPath });
        }
        g_keys.End();
        g_keys.AlignBottom(kScreenLines - kPanelMargin);
    }
}

namespace studio
{
    void SetPanelVisible(bool visible)
    {
        g_panelVisible = visible;
        g_panel.Reset();
        if (!visible && g_config.keys[kTogglePanel].primary)
            Notify("%s shows the panel", KeyName(g_config.keys[kTogglePanel]).c_str());
    }

    std::string WithKey(const char* text, Action action)
    {
        const std::string key = KeyLabel(action);
        const std::string translated = Translate(text);
        return key.empty() ? translated : translated + "  (" + key + ")";
    }

    bool CanControlLight()
    {
        return g_lightsAvailable && g_panelVisible && g_page == Page::Light && g_lights[g_selectedLight].on;
    }

    bool CanControlPoint() { return g_panelVisible && g_page == Page::Video && !g_points.empty(); }

    bool UpdatePanel(float wheel)
    {
        const game::ScreenSize screen = game::ReadScreenSize();
        const float scale = kScreenLines / static_cast<float>(std::max(screen.height, 1));
        Pointer pointer;
        game::ReadMousePosition(pointer.x, pointer.y);
        pointer.x *= scale;
        pointer.y *= scale;
        // While looking around, the cursor is captured and must not operate the panel.
        pointer.down = !g_looking && IsKeyDown(PrimaryMouseButton());
        pointer.wheel = !g_looking && g_panel.Hovered() ? wheel : 0;
        if (g_looking)
            pointer.x = pointer.y = -1;

        g_panel.Begin(static_cast<float>(screen.width) * scale - kPanelWidth - kPanelMargin, kPanelMargin, kPanelWidth, pointer);
        g_panel.Title(Translate("Photo Studio"));
        BuildPageButtons();
        if (g_page == Page::Effects)
            BuildEffectControls();
        else if (g_page == Page::Light)
            BuildLightControls();
        else if (g_page == Page::Video)
            BuildPathControls();
        else
        {
            BuildCameraControls();
            BuildBookmarkControls();
            BuildSceneControls();
        }

        g_panel.Section(Translate("Resolution"));
        std::vector<Cell> cells;
        const bool video = g_page == Page::Video;
        const int count = video ? kVideoResolutions : static_cast<int>(std::size(kResolutions));
        for (int i = 0; i < count; ++i)
            cells.push_back({ Translate(kResolutions[i].name), i == (video ? VideoResolution() : g_resolution) });
        SelectResolution(g_panel.Row(cells));
        if (g_page == Page::Video)
        {
            if (g_panel.Button(Translate("Save as MP4"), true))
                StartVideo();
        }
        else if (g_panel.Button(WithKey("Take photo", kTakePhoto), true))
            RequestPhoto();

        // Without a key, a hidden panel could not be shown again.
        const bool canHide = g_config.keys[kTogglePanel].primary != 0;
        const int clicked = canHide ? g_panel.ButtonPair(WithKey("Hide panel", kTogglePanel), WithKey("Close", kExit)) : -1;
        const bool exit = canHide ? clicked == 1 : g_panel.Button(WithKey("Close", kExit));
        const bool hide = clicked == 0;
        g_panel.End();
        BuildKeyHints();
        if (hide)
            SetPanelVisible(false);
        return exit;
    }
}

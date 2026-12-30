#include "Core/Session.h"

#include <algorithm>
#include <cstdarg>
#include <cstdio>

#include "Core/Log.h"
#include "UI/Guides.h"
#include "UI/NativeUi.h"
#include "UI/Texts.h"

using namespace studio;

namespace
{
    constexpr ULONGLONG kNotificationTime = 1800;
    constexpr ULONGLONG kNotificationFade = 400;
    constexpr int kMessageSize = 17;
    constexpr Color kBlue{ 0.12941177f, 0.3254902f, 0.93333334f, 1 };
    constexpr Color kWhite{ 0.972549f, 0.9843137f, 1, 1 };

    std::string g_notification;
    ULONGLONG g_notificationEnd = 0;
    bool g_drawingFailed = false;
    std::vector<DrawItem> g_simpleItems;   // drawn in OnGUI while the design of the game is not available

    void AddGrid(std::vector<DrawItem>& items, float width)
    {
        constexpr Color kGrid{ 1, 1, 1, 0.45f };
        for (const float third : { 1 / 3.0f, 2 / 3.0f })
        {
            items.push_back({ { width * third - 1, 0, 2, kScreenLines }, kGrid });
            items.push_back({ { 0, kScreenLines * third - 1, width, 2 }, kGrid });
        }
    }

    Rect MessageArea(float width) { return { (width - 520) / 2, 32, 520, 48 }; }

    void AddMessage(std::vector<DrawItem>& items, float width, const std::string& text, float alpha, Shape shape = Shape::Card)
    {
        const Rect area = MessageArea(width);
        items.push_back({ area, { kWhite.r, kWhite.g, kWhite.b, alpha }, {}, 0, TextAlign::Left, shape });
        items.push_back({ area, { kBlue.r, kBlue.g, kBlue.b, alpha }, text, kMessageSize, TextAlign::Center });
    }

    // The camera does not render to the screen during the recording.
    void AddVideoProgress(std::vector<DrawItem>& items, float width)
    {
        char text[128];
        const int frame = std::max(g_videoFrame, 0), frames = VideoFrames();
        _snprintf_s_l(text, sizeof(text), _TRUNCATE, Translate("Saving video: %d %%"), NeutralLocale(), frame * 100 / frames);
        items.push_back({ { 0, 0, width, kScreenLines }, { 0.03f, 0.08f, 0.25f, 1 } });
        AddMessage(items, width, text, 1, Shape::Track);
        items.push_back({ { 0, 92, width, 24 }, { 1, 1, 1, 1 }, WithKey("Cancel", kExit), 15, TextAlign::Center });
        // The simple look cannot clip the text.
        if (!g_nativeUi || frame == 0)
            return;
        // The corners of the frame have a radius of 11 units and those of the bar 5, so the border is equally wide everywhere.
        constexpr float kBorder = 6, kMinimumLength = 10;
        const Rect area = MessageArea(width);
        const float length = std::max((area.width - 2 * kBorder) * static_cast<float>(frame) / static_cast<float>(frames), kMinimumLength);
        const Rect bar{ area.x + kBorder, area.y + kBorder, length, area.height - 2 * kBorder };
        items.push_back({ bar, kBlue, {}, 0, TextAlign::Left, Shape::Card });
        // A white copy covers the text where the bar is behind it.
        items.push_back({ area, kWhite, text, kMessageSize, TextAlign::Center, Shape::Flat, 0, bar });
    }

    std::vector<DrawItem> CollectItems()
    {
        std::vector<DrawItem> items;
        const bool active = g_state == State::Active;
        const ULONGLONG now = GetTickCount64();
        // Without the panel and the interface of the game, the screen stays clean for recordings.
        const bool notify = now < g_notificationEnd && (!active || g_panelVisible || g_hud.Visible());
        if (g_drawingFailed || (g_playing && !g_recording) || (!active && !notify))
            return items;

        const game::ScreenSize screen = game::ReadScreenSize();
        const float width = kScreenLines * static_cast<float>(screen.width) / static_cast<float>(std::max(screen.height, 1));
        if (g_recording)
        {
            AddVideoProgress(items, width);
            return items;
        }
        if (active && g_gridVisible)
            AddGrid(items, width);
        if (active && g_panelVisible)
        {
            if (g_page == Page::Light && g_lightsAvailable)
                AddLightGuides(items, g_lights, g_selectedLight, g_camera.Current(), width, width - kPanelWidth - kPanelMargin);
            if (g_page == Page::Video)
                AddPathGuides(items, g_points, g_selectedPoint, g_path, g_camera.Current(), width, width - kPanelWidth - kPanelMargin);
            items.insert(items.end(), g_keys.Items().begin(), g_keys.Items().end());
            items.insert(items.end(), g_panel.Items().begin(), g_panel.Items().end());
        }
        if (notify)
            AddMessage(items, width, g_notification, std::min(static_cast<float>(g_notificationEnd - now) / kNotificationFade, 1.0f));
        return items;
    }

    void UpdateInterface()
    {
        std::vector<DrawItem> items = CollectItems();
        if (g_nativeUi && game::RenderNativeUi(items))
            items.clear();
        g_simpleItems = std::move(items);
    }

    void DrawGui()
    {
        if (!g_simpleItems.empty())
            game::Draw(g_simpleItems);
    }
}

namespace studio
{
    void Notify(const char* format, ...)
    {
        if (!g_config.showNotifications)
            return;
        char text[256];
        va_list args;
        va_start(args, format);
        _vsnprintf_s_l(text, sizeof(text), _TRUNCATE, Translate(format), NeutralLocale(), args);
        va_end(args);
        g_notification = text;
        g_notificationEnd = GetTickCount64() + kNotificationTime;
    }

    void UpdateInterfaceGuarded()
    {
        __try
        {
            UpdateInterface();
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            Log("Unexpected error 0x%08lX in the design of the game. The panel uses a simple look.", GetExceptionCode());
            g_nativeUi = false;
        }
    }

    void DrawGuiGuarded()
    {
        __try
        {
            DrawGui();
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            Log("Drawing failed and is now off.");
            g_drawingFailed = true;
            g_panelVisible = false;
            g_simpleItems.clear();
        }
    }
}

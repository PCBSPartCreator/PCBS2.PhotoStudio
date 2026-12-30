#include "Core/Bookmarks.h"

#include <cstdio>

namespace
{
    template <size_t N>
    bool ParseList(std::string_view text, float (&values)[N])
    {
        for (size_t i = 0; i < N; ++i)
        {
            const size_t end = text.find(' ');
            if ((end == std::string_view::npos) != (i + 1 == N) || !ParseFloat(text.substr(0, end), values[i]))
                return false;
            text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);
        }
        return true;
    }

    void Append(std::string& text, float value)
    {
        char buffer[32];
        _snprintf_s_l(buffer, sizeof(buffer), _TRUNCATE, "%.9g", NeutralLocale(), value);
        text += buffer;
    }
}

Bookmarks ParseBookmarks(std::string_view text)
{
    constexpr std::string_view kPrefix = "Bookmark";
    Bookmarks bookmarks;
    unsigned valid[kBookmarkCount] = {};

    VisitIni(text, [&](std::string_view section, std::string_view name, std::string_view value)
    {
        if (section.size() != kPrefix.size() + 1 || section.substr(0, kPrefix.size()) != kPrefix)
            return;
        const int index = section.back() - '1';
        if (index < 0 || index >= kBookmarkCount)
            return;

        Bookmark& slot = bookmarks.slots[index];
        float p[3], r[4], fov;
        if (name == "Scene" && !value.empty())
        {
            slot.scene = value;
            valid[index] |= 1;
        }
        else if (name == "Position" && ParseList(value, p))
        {
            slot.pose.position = { p[0], p[1], p[2] };
            valid[index] |= 2;
        }
        else if (name == "Rotation" && ParseList(value, r) && r[0] * r[0] + r[1] * r[1] + r[2] * r[2] + r[3] * r[3] > 0.5f)
        {
            slot.pose.rotation = Normalize({ r[0], r[1], r[2], r[3] });
            valid[index] |= 4;
        }
        else if (name == "FOV" && ParseFloat(value, fov) && fov >= 1 && fov <= 179)
        {
            slot.pose.fov = fov;
            valid[index] |= 8;
        }
    });

    for (int i = 0; i < kBookmarkCount; ++i)
        if (valid[i] != 15)
            bookmarks.slots[i] = {};
    return bookmarks;
}

std::string FormatBookmarks(const Bookmarks& bookmarks)
{
    std::string text;
    for (int i = 0; i < kBookmarkCount; ++i)
    {
        const Bookmark& slot = bookmarks.slots[i];
        if (slot.scene.empty())
            continue;
        const auto [px, py, pz] = slot.pose.position;
        const auto [rx, ry, rz, rw] = slot.pose.rotation;

        text += "[Bookmark" + std::to_string(i + 1) + "]\r\nScene=" + slot.scene + "\r\nPosition=";
        Append(text, px); text += ' ';
        Append(text, py); text += ' ';
        Append(text, pz); text += "\r\nRotation=";
        Append(text, rx); text += ' ';
        Append(text, ry); text += ' ';
        Append(text, rz); text += ' ';
        Append(text, rw); text += "\r\nFOV=";
        Append(text, slot.pose.fov); text += "\r\n\r\n";
    }
    return text;
}

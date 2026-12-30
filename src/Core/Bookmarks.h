#pragma once

#include <string>
#include <string_view>

#include "Camera/FreeCamera.h"

constexpr int kBookmarkCount = 9;

struct Bookmark
{
    std::string scene;   // empty when the slot is unused
    Pose pose{};         // the rotation includes the roll
};

struct Bookmarks
{
    Bookmark slots[kBookmarkCount];
};

// Slots with incomplete or invalid data stay empty.
Bookmarks ParseBookmarks(std::string_view text);
std::string FormatBookmarks(const Bookmarks& bookmarks);

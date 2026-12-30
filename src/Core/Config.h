#pragma once

#include <locale.h>

#include <string>
#include <string_view>
#include <vector>

enum Action
{
    kToggle,
    kForward, kBackward, kLeft, kRight, kUp, kDown,
    kFast, kSlow,
    kRollLeft, kRollRight, kResetRoll,
    kResetCamera, kToggleHud, kToggleFreeze,
    kTogglePanel, kToggleGrid, kTakePhoto, kControlLight,
    kAddPathPoint, kPlayPath,
    kIncreaseFov, kDecreaseFov, kResetFov,
    kExit,
    kActionCount
};

// Virtual key codes. Some names cover two physical keys, such as Plus on the main block and the numpad.
struct Key
{
    int primary = 0;
    int secondary = 0;
};

struct Config
{
    bool enabled = true;
    bool hideHudOnEnable = true;
    bool freezeGameOnEnable = true;
    bool restoreCameraOnDisable = true;
    bool showNotifications = true;
    bool verboseLogging = false;

    float normalSpeed = 2.5f;
    float fastMultiplier = 4.0f;
    float slowMultiplier = 0.15f;
    float minimumSpeed = 0.01f;
    float maximumSpeed = 100.0f;
    float scrollSpeedFactor = 1.2f;
    bool moveRelativeToCamera = true;
    bool useWorldVerticalAxis = true;
    bool movementSmoothing = false;
    float movementSmoothTime = 0.15f;

    float mouseSensitivity = 1.0f;
    bool invertYAxis = false;
    bool rotationSmoothing = false;
    float rotationSmoothTime = 0.08f;
    bool limitVerticalRotation = true;
    float maximumPitch = 89.9f;
    bool enableRoll = true;
    float rollSpeed = 45.0f;

    float minimumFov = 5.0f;
    float maximumFov = 150.0f;
    float fovStep = 1.0f;
    bool overrideNearClipPlane = true;
    float nearClipPlane = 0.01f;
    bool disableOcclusionCulling = false;

    Key keys[kActionCount];

    bool bookmarksEnabled = true;
    bool bookmarksPersistent = true;
    bool smoothTransition = false;
    float transitionDuration = 1.0f;
};

using Messages = std::vector<std::string>;

// Returns the configuration described by the INI text. Missing or invalid values fall back to their
// defaults and are reported in messages.
Config ParseConfig(std::string_view text, Messages& messages);

std::string DefaultConfigText();

// Case-insensitive. Returns false for unknown names. "None" is valid and yields an empty key.
bool ParseKey(std::string_view name, Key& key);

// The name that ParseKey accepts for the key.
std::string KeyName(Key key);

// Accepts "2.5" and "2,5" regardless of the system locale. Rejects trailing characters and non-finite values.
bool ParseFloat(std::string_view text, float& value);

// The C locale. The game shares the C runtime and may change the global locale.
_locale_t NeutralLocale();

std::string_view Trim(std::string_view text);

// Calls visit(section, key, value) for every assignment. Comments and malformed lines are skipped.
template <typename Visitor>
void VisitIni(std::string_view text, Visitor visit)
{
    if (text.substr(0, 3) == "\xEF\xBB\xBF")
        text.remove_prefix(3);

    std::string_view section;
    while (!text.empty())
    {
        const size_t end = text.find_first_of("\r\n");
        const std::string_view line = Trim(text.substr(0, end));
        text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);

        if (line.empty() || line[0] == ';' || line[0] == '#')
            continue;
        if (line[0] == '[')
        {
            section = Trim(line.substr(1, line.find(']') - 1));
            continue;
        }
        const size_t separator = line.find('=');
        if (separator != std::string_view::npos)
            visit(section, Trim(line.substr(0, separator)), Trim(line.substr(separator + 1)));
    }
}

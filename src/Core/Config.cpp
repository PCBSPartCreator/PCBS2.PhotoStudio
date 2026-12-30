#include "Core/Config.h"

#include <windows.h>

#include <cmath>
#include <cstdlib>
#include <iterator>
#include <utility>

namespace
{
    enum class Type { Bool, Float, Key };

    struct Setting
    {
        const char* section;
        const char* name;
        const char* fallback;
        Type type;
        bool Config::* flag;
        float Config::* number;
        float minimum;
        float maximum;
        Action action;
        const char* comment;
    };

    constexpr Setting Flag(const char* section, const char* name, const char* fallback, bool Config::* member, const char* comment = nullptr)
    {
        return { section, name, fallback, Type::Bool, member, nullptr, 0, 0, kActionCount, comment };
    }

    constexpr Setting Number(const char* section, const char* name, const char* fallback, float Config::* member,
        float minimum, float maximum, const char* comment = nullptr)
    {
        return { section, name, fallback, Type::Float, nullptr, member, minimum, maximum, kActionCount, comment };
    }

    constexpr Setting Binding(const char* section, const char* name, const char* fallback, Action action, const char* comment = nullptr)
    {
        return { section, name, fallback, Type::Key, nullptr, nullptr, 0, 0, action, comment };
    }

    constexpr Setting kSettings[] = {
        Flag("General", "Enabled", "true", &Config::enabled),
        Binding("General", "ToggleKey", "F8", kToggle, "Starts and ends the Photo Studio without the pause menu."),
        Flag("General", "HideHUDOnEnable", "true", &Config::hideHudOnEnable),
        Flag("General", "FreezeGameOnEnable", "true", &Config::freezeGameOnEnable),
        Flag("General", "RestoreCameraOnDisable", "true", &Config::restoreCameraOnDisable,
            "true: every session starts at the game camera.\n"
            "false: the next session in the same scene resumes at the last camera position of the Photo Studio.\n"
            "The game camera itself is restored in both cases."),
        Flag("General", "ShowNotifications", "true", &Config::showNotifications),
        Flag("General", "VerboseLogging", "false", &Config::verboseLogging),

        Number("Movement", "NormalSpeed", "2.5", &Config::normalSpeed, 0.0001f, 10000, "Units per second."),
        Number("Movement", "FastMultiplier", "4.0", &Config::fastMultiplier, 0.0001f, 1000),
        Number("Movement", "SlowMultiplier", "0.15", &Config::slowMultiplier, 0.0001f, 1000),
        Number("Movement", "MinimumSpeed", "0.01", &Config::minimumSpeed, 0.0001f, 10000),
        Number("Movement", "MaximumSpeed", "100.0", &Config::maximumSpeed, 0.0001f, 10000),
        Number("Movement", "ScrollSpeedFactor", "1.2", &Config::scrollSpeedFactor, 1, 10, "Speed change per mouse wheel step."),
        Flag("Movement", "MoveRelativeToCamera", "true", &Config::moveRelativeToCamera,
            "true: forward follows the view direction. false: forward stays horizontal."),
        Flag("Movement", "UseWorldVerticalAxis", "true", &Config::useWorldVerticalAxis,
            "true: up and down follow the world axis. false: they follow the camera."),
        Flag("Movement", "MovementSmoothing", "false", &Config::movementSmoothing),
        Number("Movement", "MovementSmoothTime", "0.15", &Config::movementSmoothTime, 0, 10, "Seconds until the target speed is almost reached."),

        Number("Rotation", "MouseSensitivity", "1.0", &Config::mouseSensitivity, 0.001f, 100),
        Flag("Rotation", "InvertYAxis", "false", &Config::invertYAxis),
        Flag("Rotation", "RotationSmoothing", "false", &Config::rotationSmoothing),
        Number("Rotation", "RotationSmoothTime", "0.08", &Config::rotationSmoothTime, 0, 10),
        Flag("Rotation", "LimitVerticalRotation", "true", &Config::limitVerticalRotation, "false: unrestricted rotation around all camera axes."),
        Number("Rotation", "MaximumPitch", "89.9", &Config::maximumPitch, 1, 90),
        Flag("Rotation", "EnableRoll", "true", &Config::enableRoll),
        Number("Rotation", "RollSpeed", "45.0", &Config::rollSpeed, 0.01f, 3600, "Degrees per second."),

        Number("Camera", "MinimumFOV", "5.0", &Config::minimumFov, 1, 179),
        Number("Camera", "MaximumFOV", "150.0", &Config::maximumFov, 1, 179),
        Number("Camera", "FOVStep", "1.0", &Config::fovStep, 0.01f, 90),
        Flag("Camera", "OverrideNearClipPlane", "true", &Config::overrideNearClipPlane),
        Number("Camera", "NearClipPlane", "0.01", &Config::nearClipPlane, 0.001f, 10),
        Flag("Camera", "DisableOcclusionCulling", "false", &Config::disableOcclusionCulling),

        Binding("Controls", "Forward", "W", kForward,
            "Letters refer to the key label, not its position. On a German layout, RollLeft=Y places the roll keys next to each other.\n"
            "Names: A-Z, 0-9, F1-F24, Numpad0-Numpad9, NumpadPlus, NumpadMinus, NumpadMultiply, NumpadDivide, NumpadDecimal,\n"
            "Plus, Minus, Comma, Period, Space, Enter, Tab, Escape, Backspace, Insert, Delete, Home, End, PageUp, PageDown,\n"
            "UpArrow, DownArrow, LeftArrow, RightArrow, LeftShift, RightShift, LeftControl, RightControl, LeftAlt, RightAlt,\n"
            "CapsLock, Mouse2, Mouse3, Mouse4, Mouse5, None"),
        Binding("Controls", "Backward", "S", kBackward),
        Binding("Controls", "Left", "A", kLeft),
        Binding("Controls", "Right", "D", kRight),
        Binding("Controls", "Up", "E", kUp),
        Binding("Controls", "Down", "Q", kDown),
        Binding("Controls", "Fast", "LeftShift", kFast),
        Binding("Controls", "Slow", "LeftControl", kSlow),
        Binding("Controls", "RollLeft", "Z", kRollLeft),
        Binding("Controls", "RollRight", "C", kRollRight),
        Binding("Controls", "ResetRoll", "X", kResetRoll),
        Binding("Controls", "ResetCamera", "R", kResetCamera),
        Binding("Controls", "ToggleHUD", "H", kToggleHud),
        Binding("Controls", "ToggleFreeze", "P", kToggleFreeze),
        Binding("Controls", "TogglePanel", "Tab", kTogglePanel),
        Binding("Controls", "ToggleGrid", "G", kToggleGrid),
        Binding("Controls", "TakePhoto", "F9", kTakePhoto),
        Binding("Controls", "ControlLight", "L", kControlLight, "Moves the selected light or path point instead of the camera."),
        Binding("Controls", "AddPathPoint", "N", kAddPathPoint, "Adds the current view to the camera path."),
        Binding("Controls", "PlayPath", "K", kPlayPath, "Starts and stops the camera path."),
        Binding("Controls", "IncreaseFOV", "Plus", kIncreaseFov),
        Binding("Controls", "DecreaseFOV", "Minus", kDecreaseFov),
        Binding("Controls", "ResetFOV", "Backspace", kResetFov),
        Binding("Controls", "Exit", "Escape", kExit),

        Flag("Bookmarks", "Enabled", "true", &Config::bookmarksEnabled, "Ctrl+1 to Ctrl+9 save a bookmark, 1 to 9 load it."),
        Flag("Bookmarks", "Persistent", "true", &Config::bookmarksPersistent, "true: bookmarks are kept in PCBS2.PhotoStudio.bookmarks.ini."),
        Flag("Bookmarks", "SmoothTransition", "false", &Config::smoothTransition),
        Number("Bookmarks", "TransitionDuration", "1.0", &Config::transitionDuration, 0.01f, 600, "Seconds."),
    };

    struct NamedKey
    {
        const char* name;
        Key key;
    };

    constexpr NamedKey kNamedKeys[] = {
        { "None", {} },
        { "Plus", { VK_OEM_PLUS, VK_ADD } },
        { "Minus", { VK_OEM_MINUS, VK_SUBTRACT } },
        { "NumpadPlus", { VK_ADD } },
        { "NumpadMinus", { VK_SUBTRACT } },
        { "NumpadMultiply", { VK_MULTIPLY } },
        { "NumpadDivide", { VK_DIVIDE } },
        { "NumpadDecimal", { VK_DECIMAL } },
        { "Comma", { VK_OEM_COMMA } },
        { "Period", { VK_OEM_PERIOD } },
        { "Space", { VK_SPACE } },
        { "Enter", { VK_RETURN } },
        { "Tab", { VK_TAB } },
        { "Escape", { VK_ESCAPE } },
        { "Backspace", { VK_BACK } },
        { "Insert", { VK_INSERT } },
        { "Delete", { VK_DELETE } },
        { "Home", { VK_HOME } },
        { "End", { VK_END } },
        { "PageUp", { VK_PRIOR } },
        { "PageDown", { VK_NEXT } },
        { "UpArrow", { VK_UP } },
        { "DownArrow", { VK_DOWN } },
        { "LeftArrow", { VK_LEFT } },
        { "RightArrow", { VK_RIGHT } },
        { "LeftShift", { VK_LSHIFT } },
        { "RightShift", { VK_RSHIFT } },
        { "LeftControl", { VK_LCONTROL } },
        { "RightControl", { VK_RCONTROL } },
        { "LeftAlt", { VK_LMENU } },
        { "RightAlt", { VK_RMENU } },
        { "CapsLock", { VK_CAPITAL } },
        { "Mouse2", { VK_RBUTTON } },
        { "Mouse3", { VK_MBUTTON } },
        { "Mouse4", { VK_XBUTTON1 } },
        { "Mouse5", { VK_XBUTTON2 } },
    };

    bool EqualsIgnoreCase(std::string_view a, std::string_view b)
    {
        return a.size() == b.size() && _strnicmp(a.data(), b.data(), a.size()) == 0;
    }

    bool ParseBool(std::string_view text, bool& value)
    {
        for (const char* name : { "true", "1", "yes", "on" })
            if (EqualsIgnoreCase(text, name))
                return value = true;
        for (const char* name : { "false", "0", "no", "off" })
            if (EqualsIgnoreCase(text, name))
            {
                value = false;
                return true;
            }
        return false;
    }

    bool Apply(Config& config, const Setting& setting, std::string_view value)
    {
        switch (setting.type)
        {
        case Type::Bool:
            return ParseBool(value, config.*setting.flag);
        case Type::Float:
        {
            float number;
            if (!ParseFloat(value, number) || number < setting.minimum || number > setting.maximum)
                return false;
            config.*setting.number = number;
            return true;
        }
        default:
            return ParseKey(value, config.keys[setting.action]);
        }
    }

    bool Overlaps(Key a, Key b)
    {
        return (a.primary && (a.primary == b.primary || a.primary == b.secondary))
            || (a.secondary && (a.secondary == b.primary || a.secondary == b.secondary));
    }

    bool IsBookmarkKey(Key key) { return key.primary >= '1' && key.primary <= '9'; }

    bool IsTaken(const Config& config, Action action, Key key)
    {
        if (config.bookmarksEnabled && IsBookmarkKey(key))
            return true;
        for (int other = 0; other < action; ++other)
            if (Overlaps(config.keys[other], key))
                return true;
        return false;
    }

    // Earlier actions keep their key, so the toggle key always survives.
    void ResolveKeyConflicts(Config& config, const Config& defaults, Messages& messages)
    {
        for (const Setting& setting : kSettings)
        {
            if (setting.type != Type::Key)
                continue;
            Key& key = config.keys[setting.action];
            if (setting.action == kToggle && !key.primary)
            {
                key = defaults.keys[kToggle];
                messages.push_back("ToggleKey cannot be None, using F8.");
            }
            if (!IsTaken(config, setting.action, key))
                continue;

            const Key fallback = defaults.keys[setting.action];
            const bool usable = !IsTaken(config, setting.action, fallback);
            key = usable ? fallback : Key{};
            messages.push_back(std::string("Key conflict: ") + setting.name + " uses a key that is already assigned, "
                + (usable ? std::string("using ") + setting.fallback : "action disabled") + ".");
        }
    }

    void OrderLimits(float& minimum, float& maximum, const char* name, Messages& messages)
    {
        if (minimum <= maximum)
            return;
        std::swap(minimum, maximum);
        messages.push_back(std::string("Minimum") + name + " is larger than Maximum" + name + ", values swapped.");
    }
}

std::string_view Trim(std::string_view text)
{
    const size_t first = text.find_first_not_of(" \t");
    if (first == std::string_view::npos)
        return {};
    return text.substr(first, text.find_last_not_of(" \t") - first + 1);
}

_locale_t NeutralLocale()
{
    static const _locale_t locale = _create_locale(LC_ALL, "C");
    return locale;
}

bool ParseFloat(std::string_view text, float& value)
{
    std::string normalized(text);
    for (char& c : normalized)
        if (c == ',')
            c = '.';
    char* end = nullptr;
    const float parsed = _strtof_l(normalized.c_str(), &end, NeutralLocale());
    if (normalized.empty() || end != normalized.c_str() + normalized.size() || !std::isfinite(parsed))
        return false;
    value = parsed;
    return true;
}

bool ParseKey(std::string_view name, Key& key)
{
    if (name.size() == 1)
    {
        const char c = name[0] >= 'a' && name[0] <= 'z' ? static_cast<char>(name[0] - 'a' + 'A') : name[0];
        if ((c < 'A' || c > 'Z') && (c < '0' || c > '9'))
            return false;
        key = { c };
        return true;
    }

    for (const NamedKey& named : kNamedKeys)
        if (EqualsIgnoreCase(name, named.name))
        {
            key = named.key;
            return true;
        }

    const auto parseSuffix = [name](std::string_view prefix, int minimum, int maximum, int& number)
    {
        if (!EqualsIgnoreCase(name.substr(0, prefix.size()), prefix))
            return false;
        const std::string_view digits = name.substr(prefix.size());
        if (digits.empty() || digits.size() > 2)
            return false;
        number = 0;
        for (const char digit : digits)
        {
            if (digit < '0' || digit > '9')
                return false;
            number = number * 10 + digit - '0';
        }
        return number >= minimum && number <= maximum;
    };

    int number;
    if (parseSuffix("F", 1, 24, number))
        key = { VK_F1 + number - 1 };
    else if (parseSuffix("Numpad", 0, 9, number))
        key = { VK_NUMPAD0 + number };
    else
        return false;
    return true;
}

std::string KeyName(Key key)
{
    for (const NamedKey& named : kNamedKeys)
        if (named.key.primary == key.primary && named.key.secondary == key.secondary)
            return named.name;
    if (key.primary >= VK_F1 && key.primary <= VK_F24)
        return "F" + std::to_string(key.primary - VK_F1 + 1);
    if (key.primary >= VK_NUMPAD0 && key.primary <= VK_NUMPAD9)
        return "Numpad" + std::to_string(key.primary - VK_NUMPAD0);
    return std::string(1, static_cast<char>(key.primary));
}

Config ParseConfig(std::string_view text, Messages& messages)
{
    Config defaults;
    for (const Setting& setting : kSettings)
        Apply(defaults, setting, setting.fallback);

    Config config = defaults;
    bool seen[std::size(kSettings)] = {};
    VisitIni(text, [&](std::string_view section, std::string_view name, std::string_view value)
    {
        const std::string label = std::string(section) + "." + std::string(name);
        for (size_t i = 0; i < std::size(kSettings); ++i)
        {
            const Setting& setting = kSettings[i];
            if (!EqualsIgnoreCase(section, setting.section) || !EqualsIgnoreCase(name, setting.name))
                continue;
            if (seen[i])
                messages.push_back("Duplicate setting ignored: " + label);
            else if (!Apply(config, setting, value))
                messages.push_back("Invalid value for " + label + ", using " + setting.fallback + ".");
            seen[i] = true;
            return;
        }
        messages.push_back("Unknown setting ignored: " + label);
    });

    for (size_t i = 0; i < std::size(kSettings); ++i)
        if (!seen[i])
            messages.push_back(std::string("Missing setting ") + kSettings[i].section + "." + kSettings[i].name
                + ", using " + kSettings[i].fallback + ".");

    OrderLimits(config.minimumSpeed, config.maximumSpeed, "Speed", messages);
    OrderLimits(config.minimumFov, config.maximumFov, "FOV", messages);
    ResolveKeyConflicts(config, defaults, messages);
    return config;
}

std::string DefaultConfigText()
{
    std::string text;
    std::string_view section;
    for (const Setting& setting : kSettings)
    {
        if (section != setting.section)
        {
            if (!section.empty())
                text += "\r\n";
            section = setting.section;
            text += "[" + std::string(section) + "]\r\n";
        }
        for (std::string_view comment = setting.comment ? setting.comment : ""; !comment.empty();)
        {
            const size_t end = comment.find('\n');
            text += "; " + std::string(comment.substr(0, end)) + "\r\n";
            comment.remove_prefix(end == std::string_view::npos ? comment.size() : end + 1);
        }
        text += std::string(setting.name) + "=" + setting.fallback + "\r\n";
    }
    return text;
}

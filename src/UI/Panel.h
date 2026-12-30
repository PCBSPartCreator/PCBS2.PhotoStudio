#pragma once

#include <string>
#include <vector>

// Interface coordinates refer to a screen with this number of lines.
constexpr float kScreenLines = 1080;

// Rect and Color share the memory layout of UnityEngine.Rect and Color.
struct Rect
{
    float x, y, width, height;

    bool operator==(const Rect&) const = default;
    bool Contains(float px, float py) const { return px >= x && px < x + width && py >= y && py < y + height; }
};

struct Color
{
    float r, g, b, a;

    bool operator==(const Color&) const = default;
};

// The values match the middle row of UnityEngine.TextAnchor.
enum class TextAlign { Left = 3, Center = 4, Right = 5 };

// Shapes of the menus of the game.
enum class Shape { Flat, Rounded, Card, Outline, Track, Circle, Handle, Count };

// A shape, or a text when the text is not empty.
struct DrawItem
{
    Rect area;
    Color color;
    std::string text;
    int size = 0;
    TextAlign align = TextAlign::Left;
    Shape shape = Shape::Flat;
    float angle = 0;   // degrees, clockwise around the upper left corner
    Rect clip{};       // hides the parts of a text outside, unless it is empty
};

struct Pointer
{
    float x = 0, y = 0;
    bool down = false;
    float wheel = 0;
};

struct Cell
{
    std::string text;
    bool active = false;
};

// A control panel that is described again in every frame. Units are pixels on a screen with 1080 lines.
class Panel
{
public:
    // Ignores a mouse button that is already held.
    void Reset();

    void Begin(float x, float y, float width, const Pointer& pointer);
    void End();
    // Moves the finished panel to a lower edge.
    void AlignBottom(float y);

    // The rows between both calls scroll when they need more than the given height.
    void BeginScroll(float height);
    void EndScroll();
    void ResetScroll() { firstRow_ = 0; }

    void Title(const std::string& text);
    void Section(const std::string& text);
    // Separates rows from the following element.
    void Space();
    void Hint(const std::string& text);
    // A text at the left and keys at the right edge.
    void KeyHint(const std::string& text, const std::vector<std::string>& keys);
    bool Button(const std::string& text, bool highlighted = false);
    // Two buttons side by side. Returns the clicked one, or -1.
    int ButtonPair(const std::string& left, const std::string& right);
    // The key is an additional text at the right edge. Returns true when the switch was clicked.
    bool Toggle(const std::string& text, const std::string& key, bool value);
    // Changes the position between 0 and 1 by dragging or by one step. Returns true when it changed the position.
    // The colors, if there are any, fill the track from left to right.
    bool Slider(const std::string& text, const std::string& value, float& position, float step, const std::vector<Color>& colors = {});
    // Returns the clicked cell, or -1.
    int Row(const std::vector<Cell>& cells);

    // Both refer to the last completed frame.
    bool Hovered() const { return hovered_; }
    bool Dragging() const { return activeSlider_ >= 0 || scrollDragging_; }
    const std::vector<DrawItem>& Items() const { return items_; }

private:
    void Box(const Rect& area, const Color& color, Shape shape);
    void Text(const Rect& area, const std::string& text, int size, const Color& color, TextAlign align = TextAlign::Left);
    bool Clicked(const Rect& area) const { return rowVisible_ && pressed_ && area.Contains(pointer_.x, pointer_.y); }
    bool Hovers(const Rect& area) const { return rowVisible_ && !Dragging() && area.Contains(pointer_.x, pointer_.y); }
    // Reserves the next row. Rows outside the scroll area are neither drawn nor clickable.
    Rect NextRow(float height, float gap);
    bool PushButton(const Rect& area, const std::string& text, bool filled);
    bool StepButton(float x, float y, bool plus);

    std::vector<DrawItem> items_;
    Rect area_{};
    Pointer pointer_;
    float cursor_ = 0;
    int slider_ = 0;
    int activeSlider_ = -1;
    bool pressed_ = false;
    bool wasDown_ = true;
    bool hovered_ = false;

    std::vector<float> rowTops_;   // of the scroll area, relative to its first row
    size_t firstRow_ = 0;
    float scrollTop_ = 0, scrollHeight_ = 0, scrollOffset_ = 0;
    bool scrolling_ = false;
    bool scrollDragging_ = false;
    bool rowVisible_ = true;
};

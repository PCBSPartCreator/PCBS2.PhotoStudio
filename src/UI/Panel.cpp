#include "UI/Panel.h"

#include <algorithm>

namespace
{
    constexpr float kMargin = 10;
    constexpr float kPadding = 14;
    constexpr float kGap = 8;
    constexpr float kRowGap = 2;

    // Colors of the options and save menus of the game.
    constexpr Color kContainer{ 0.972549f, 0.9843137f, 1, 1 };
    constexpr Color kCard{ 1, 1, 1, 1 };
    constexpr Color kBlue{ 0.12941177f, 0.3254902f, 0.93333334f, 1 };
    constexpr Color kBlueHover{ 0.24f, 0.43f, 1, 1 };
    constexpr Color kPaleBlue{ 0.54013884f, 0.64309627f, 0.9622642f, 1 };
    constexpr Color kPaleBlueHover{ 0.44f, 0.56f, 0.95f, 1 };
    constexpr Color kText{ 0.101960786f, 0.101960786f, 0.101960786f, 1 };
    constexpr Color kMuted{ 0.45f, 0.47f, 0.52f, 1 };
    constexpr Color kWhite{ 1, 1, 1, 1 };
    constexpr Color kOn{ 0.21960784f, 0.91764706f, 0.6313726f, 1 };
    constexpr Color kOff{ 1, 0.26666668f, 0.26666668f, 1 };

    constexpr Color kKeyColor{ 0.86f, 0.9f, 1, 1 };

    constexpr int kTextSize = 15;
    constexpr int kSmallTextSize = 12;

    // Close enough for the background of a centered text.
    float EstimateWidth(const std::string& text, int size)
    {
        float width = 0;
        for (const char character : text)
        {
            const auto byte = static_cast<unsigned char>(character);
            // Only the first byte of a UTF-8 sequence counts. Asian characters have three bytes and are as wide as they are high.
            if ((byte & 0xC0) != 0x80)
                width += byte >= 0xE0 ? 1.0f : 0.62f;
        }
        return width * static_cast<float>(size);
    }
}

void Panel::Reset()
{
    items_.clear();
    activeSlider_ = -1;
    scrollDragging_ = false;
    wasDown_ = true;
    hovered_ = false;
}

void Panel::Begin(float x, float y, float width, const Pointer& pointer)
{
    pointer_ = pointer;
    pressed_ = pointer.down && !wasDown_;
    wasDown_ = pointer.down;
    if (!pointer.down)
    {
        activeSlider_ = -1;
        scrollDragging_ = false;
    }
    slider_ = 0;
    area_ = { x + kMargin, y, width - 2 * kMargin, 0 };
    cursor_ = y + kMargin;
    items_.clear();
    Box({ x, y, width, 0 }, kContainer, Shape::Card);
}

void Panel::End()
{
    Rect& background = items_.front().area;
    background.height = cursor_ - kGap + kMargin - background.y;
    hovered_ = background.Contains(pointer_.x, pointer_.y);
}

void Panel::AlignBottom(float y)
{
    const float offset = y - items_.front().area.y - items_.front().area.height;
    for (DrawItem& item : items_)
        item.area.y += offset;
}

void Panel::BeginScroll(float height)
{
    scrolling_ = true;
    scrollTop_ = cursor_;
    scrollHeight_ = height;
    scrollOffset_ = firstRow_ < rowTops_.size() ? rowTops_[firstRow_] : 0;
    cursor_ -= scrollOffset_;
    rowTops_.clear();
}

void Panel::EndScroll()
{
    const float total = cursor_ + scrollOffset_ - scrollTop_;
    scrolling_ = false;
    rowVisible_ = true;
    cursor_ = scrollTop_ + scrollHeight_ + kGap;

    // The last row must stay at the lower edge.
    size_t last = 0;
    while (last + 1 < rowTops_.size() && total - kRowGap - rowTops_[last] > scrollHeight_)
        ++last;
    if (last > 0)
    {
        constexpr float kBar = 6;
        const Rect track{ area_.x + area_.width + (kMargin - kBar) / 2, scrollTop_, kBar, scrollHeight_ };
        const Rect zone{ area_.x + area_.width, scrollTop_, kMargin, scrollHeight_ };
        const float handle = scrollHeight_ * scrollHeight_ / total;
        if (Clicked(zone))
            scrollDragging_ = true;
        if (scrollDragging_)
        {
            const float position = (pointer_.y - scrollTop_ - handle / 2) / (scrollHeight_ - handle);
            firstRow_ = static_cast<size_t>(std::clamp(position, 0.0f, 1.0f) * static_cast<float>(last) + 0.5f);
        }
        else if (pointer_.wheel < 0 && activeSlider_ < 0)
            ++firstRow_;
        else if (pointer_.wheel > 0 && activeSlider_ < 0 && firstRow_ > 0)
            --firstRow_;
        firstRow_ = std::min(firstRow_, last);
        const float start = (scrollHeight_ - handle) * static_cast<float>(firstRow_) / static_cast<float>(last);
        Box({ track.x, track.y + start, track.width, handle }, scrollDragging_ || Hovers(zone) ? kBlue : kPaleBlue, Shape::Rounded);
    }
    else
        firstRow_ = 0;
}

Rect Panel::NextRow(float height, float gap)
{
    const Rect area{ area_.x, cursor_, area_.width, height };
    cursor_ += height + gap;
    if (scrolling_)
    {
        rowTops_.push_back(area.y + scrollOffset_ - scrollTop_);
        rowVisible_ = area.y >= scrollTop_ - 0.5f && area.y + height <= scrollTop_ + scrollHeight_ + 0.5f;
    }
    return area;
}

void Panel::Box(const Rect& area, const Color& color, Shape shape)
{
    if (rowVisible_)
        items_.push_back({ area, color, {}, 0, TextAlign::Left, shape });
}

void Panel::Text(const Rect& area, const std::string& text, int size, const Color& color, TextAlign align)
{
    if (rowVisible_ && !text.empty())
        items_.push_back({ area, color, text, size, align });
}

bool Panel::PushButton(const Rect& area, const std::string& text, bool filled)
{
    const bool hover = Hovers(area);
    if (filled || hover)
        Box(area, filled && hover ? kBlueHover : kBlue, Shape::Card);
    else
        Box(area, kBlue, Shape::Outline);
    Text(area, text, kTextSize, filled || hover ? kWhite : kBlue, TextAlign::Center);
    return Clicked(area);
}

bool Panel::StepButton(float x, float y, bool plus)
{
    constexpr float kSize = 32, kLength = 10, kThickness = 2;
    const Rect area{ x, y, kSize, kSize };
    const bool hover = Hovers(area);
    const Color& color = hover ? kWhite : kBlue;
    Box(area, hover ? kBlue : kWhite, Shape::Circle);
    // Characters of the font would not be centered. The circle lies slightly above the middle of its sprite.
    const float centerX = x + kSize / 2, centerY = y + kSize / 2 - 0.5f;
    Box({ centerX - kLength / 2, centerY - kThickness / 2, kLength, kThickness }, color, Shape::Flat);
    if (plus)
        Box({ centerX - kThickness / 2, centerY - kLength / 2, kThickness, kLength }, color, Shape::Flat);
    return Clicked(area);
}

void Panel::Title(const std::string& text)
{
    const Rect area{ area_.x, cursor_, area_.width, 48 };
    Box(area, kBlue, Shape::Rounded);
    Text({ area.x + kPadding, area.y, area.width - 2 * kPadding, area.height }, text, 18, kWhite);
    cursor_ += area.height + kGap;
}

void Panel::Section(const std::string& text)
{
    Text({ area_.x + kPadding, cursor_, area_.width - 2 * kPadding, 20 }, text, kTextSize, kBlue);
    cursor_ += 20 + kGap;
}

void Panel::Space() { cursor_ += kGap - kRowGap; }

void Panel::Hint(const std::string& text)
{
    Text({ area_.x + kPadding, cursor_, area_.width - 2 * kPadding, 16 }, text, kSmallTextSize, kMuted);
    cursor_ += 16 + kGap;
}

void Panel::KeyHint(const std::string& text, const std::vector<std::string>& keys)
{
    constexpr float kKeyHeight = 24, kKeyGap = 4;
    const Rect row = NextRow(kKeyHeight, 6);
    Text({ row.x + kPadding, row.y, row.width - 2 * kPadding, row.height }, text, 14, kText);
    float right = row.x + row.width - 4;
    for (auto key = keys.rbegin(); key != keys.rend(); ++key)
    {
        const float width = std::max(kKeyHeight + 2, EstimateWidth(*key, kSmallTextSize) + 14);
        const Rect cap{ right - width, row.y, width, kKeyHeight };
        Box(cap, kKeyColor, Shape::Card);
        Text(cap, *key, kSmallTextSize, kBlue, TextAlign::Center);
        right -= width + kKeyGap;
    }
}

bool Panel::Button(const std::string& text, bool highlighted)
{
    const Rect area{ area_.x, cursor_, area_.width, highlighted ? 46.0f : 40.0f };
    cursor_ += area.height + kGap;
    return PushButton(area, text, highlighted);
}

int Panel::ButtonPair(const std::string& left, const std::string& right)
{
    const float width = (area_.width - kGap) / 2;
    const bool first = PushButton({ area_.x, cursor_, width, 40 }, left, false);
    const bool second = PushButton({ area_.x + width + kGap, cursor_, width, 40 }, right, false);
    cursor_ += 40 + kGap;
    return first ? 0 : second ? 1 : -1;
}

bool Panel::Toggle(const std::string& text, const std::string& key, bool value)
{
    // A square track is a circle.
    constexpr float kKnob = 16, kInset = 3;
    // Neighboring rows touch each other as in the options menu.
    const Rect area = NextRow(42, kRowGap);
    const Rect track{ area.x + kPadding, area.y + 10, 44, 22 };
    const float textStart = track.x + track.width + kPadding;
    const Rect label{ textStart, area.y, area.x + area.width - kPadding - textStart, area.height };
    Box(area, kCard, Shape::Rounded);
    Box(track, value ? kOn : kOff, Shape::Track);
    Box({ value ? track.x + track.width - kInset - kKnob : track.x + kInset, track.y + kInset, kKnob, kKnob }, kWhite, Shape::Track);
    Text(label, text, kTextSize, kText);
    Text(label, key, kSmallTextSize, kMuted, TextAlign::Right);
    return Clicked(area);
}

bool Panel::Slider(const std::string& text, const std::string& value, float& position, float step,
    const std::vector<Color>& colors)
{
    constexpr float kStepButton = 32, kHandle = 36, kTrack = 22;
    const Rect card = NextRow(76, kRowGap);
    const float left = card.x + kPadding, right = card.x + card.width - kPadding;
    const Rect label{ left + kStepButton + 10, card.y + 5, right - left - 2 * (kStepButton + 10), kStepButton };
    const Rect control{ left, card.y + 38, right - left, 34 };
    Box(card, kCard, Shape::Rounded);

    const int id = slider_++;
    const float before = position;
    if (StepButton(left, card.y + 5, false))
        position -= step;
    if (StepButton(right - kStepButton, card.y + 5, true))
        position += step;
    if (Clicked(control))
        activeSlider_ = id;
    const bool active = activeSlider_ == id;
    if (active)
        position = (pointer_.x - control.x - kHandle / 2) / (control.width - kHandle);
    const bool changed = active || position != before;
    position = std::clamp(position, 0.0f, 1.0f);

    Text(label, text, kTextSize, kText);
    Text(label, value, kTextSize, kBlue, TextAlign::Right);
    const float center = control.y + control.height / 2;
    const Rect track{ control.x, center - kTrack / 2, control.width, kTrack };
    const Rect handle{ control.x + position * (control.width - kHandle), center - kHandle / 2, kHandle, kHandle };
    if (colors.empty())
        Box(track, active || Hovers(control) ? kPaleBlueHover : kPaleBlue, Shape::Track);
    else
    {
        // Short tracks form the round ends.
        Box({ track.x, track.y, kTrack, kTrack }, colors.front(), Shape::Track);
        Box({ track.x + track.width - kTrack, track.y, kTrack, kTrack }, colors.back(), Shape::Track);
        const float part = (track.width - kTrack) / static_cast<float>(colors.size());
        for (size_t i = 0; i < colors.size(); ++i)
            Box({ track.x + kTrack / 2 + static_cast<float>(i) * part, track.y, part + 0.5f, kTrack }, colors[i], Shape::Flat);
    }
    Box(handle, kWhite, Shape::Handle);
    if (!colors.empty())
    {
        constexpr float kSample = 22;
        const size_t index = static_cast<size_t>(position * static_cast<float>(colors.size() - 1) + 0.5f);
        Box({ handle.x + (kHandle - kSample) / 2, center - kSample / 2, kSample, kSample }, colors[index], Shape::Circle);
    }
    return changed;
}

int Panel::Row(const std::vector<Cell>& cells)
{
    constexpr float kHeight = 36;
    int clicked = -1;
    const float count = static_cast<float>(cells.size());
    const float width = (area_.width - 6 * (count - 1)) / count;
    for (size_t i = 0; i < cells.size(); ++i)
        if (PushButton({ area_.x + static_cast<float>(i) * (width + 6), cursor_, width, kHeight }, cells[i].text, cells[i].active))
            clicked = static_cast<int>(i);
    cursor_ += kHeight + kGap;
    return clicked;
}

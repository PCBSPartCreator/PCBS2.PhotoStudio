#include "UI/Guides.h"

#include <iterator>

namespace
{
    constexpr float kScreenCenter = kScreenLines / 2;
    constexpr float kNearLimit = 0.02f;
    constexpr float kMinimumDistance = 0.15f;   // closer lamps would only cover the view
    constexpr float kOutline = 3;
    constexpr Color kOutlineColor{ 0.03f, 0.08f, 0.25f, 0.9f };
    constexpr Color kSelected{ 0.12941177f, 0.3254902f, 0.93333334f, 1 };
    constexpr Color kOther{ 0.45f, 0.47f, 0.52f, 1 };
    constexpr int kCircleParts = 32;

    struct Line
    {
        float x1, y1, x2, y2;
        float thickness;
        Color color;
    };

    class Projector
    {
    public:
        Projector(const Pose& camera, float width) : position_(camera.position), width_(width),
            inverse_{ -camera.rotation.x, -camera.rotation.y, -camera.rotation.z, camera.rotation.w },
            focal_(kScreenCenter / std::tan(camera.fov * kDegToRad / 2))
        {
        }

        bool Point(Vec3 world, float& x, float& y) const
        {
            const Vec3 view = ToView(world);
            if (view.z < kNearLimit)
                return false;
            ToScreen(view, x, y);
            return true;
        }

        // Leaves out lines that are not visible.
        void Add(std::vector<Line>& lines, Vec3 from, Vec3 to, float thickness, const Color& color) const
        {
            Vec3 a = ToView(from), b = ToView(to);
            if (a.z < kNearLimit && b.z < kNearLimit)
                return;
            if (a.z < kNearLimit)
                a = a + (b - a) * ((kNearLimit - a.z) / (b.z - a.z));
            if (b.z < kNearLimit)
                b = b + (a - b) * ((kNearLimit - b.z) / (a.z - b.z));
            Line line{ 0, 0, 0, 0, thickness, color };
            ToScreen(a, line.x1, line.y1);
            ToScreen(b, line.x2, line.y2);
            if ((line.x1 < 0 && line.x2 < 0) || (line.x1 > width_ && line.x2 > width_) || (line.y1 < 0 && line.y2 < 0)
                || (line.y1 > kScreenLines && line.y2 > kScreenLines))
                return;
            lines.push_back(line);
        }

    private:
        Vec3 ToView(Vec3 world) const { return Rotate(inverse_, world - position_); }

        void ToScreen(Vec3 view, float& x, float& y) const
        {
            x = width_ / 2 + view.x / view.z * focal_;
            y = kScreenCenter - view.y / view.z * focal_;
        }

        Vec3 position_;
        float width_;
        Quat inverse_;
        float focal_;
    };

    DrawItem ToItem(const Line& line, float thickness, const Color& color)
    {
        const float dx = line.x2 - line.x1, dy = line.y2 - line.y1;
        const float length = std::max(std::hypot(dx, dy), 0.001f);
        // The item turns around its upper left corner.
        DrawItem item{ { line.x1 + dy / length * thickness / 2, line.y1 - dx / length * thickness / 2, length, thickness }, color };
        item.angle = std::atan2(dy, dx) * kRadToDeg;
        return item;
    }

    // All outlines are behind all lines.
    void AddLines(std::vector<DrawItem>& items, const std::vector<Line>& lines)
    {
        for (const Line& line : lines)
            items.push_back(ToItem(line, line.thickness + kOutline, kOutlineColor));
        for (const Line& line : lines)
            items.push_back(ToItem(line, line.thickness, line.color));
    }

    void AddLabel(std::vector<DrawItem>& labels, const Projector& projector, Vec3 world, size_t number, const Color& color, float limit)
    {
        constexpr float kLabel = 26;
        float x, y;
        if (!projector.Point(world, x, y) || x < 0 || x + kLabel > limit || y < 0 || y > kScreenLines)
            return;
        const Rect area{ x - kLabel / 2, y - kLabel / 2, kLabel, kLabel };
        labels.push_back({ area, color, {}, 0, TextAlign::Left, Shape::Circle });
        labels.push_back({ area, { 1, 1, 1, 1 }, std::to_string(number), 15, TextAlign::Center });
    }
}

void AddLightGuides(std::vector<DrawItem>& items, const LightSettings (&lights)[kLightCount], int selected, const Pose& camera,
    float width, float labelLimit)
{
    const Projector projector(camera, width);
    std::vector<Line> lines;
    std::vector<DrawItem> labels;
    for (int i = 0; i < kLightCount; ++i)
    {
        const LightSettings& light = lights[i];
        const float distance = Length(light.pose.position - camera.position);
        if (!light.on || distance < kMinimumDistance)
            continue;
        const Color color = ColorOfHue(light.hue, light.saturation);
        const float thickness = i == selected ? 3.0f : 1.5f;
        const auto world = [&](float x, float y, float z) { return light.pose.position + Rotate(light.pose.rotation, { x, y, z }); };
        const auto add = [&](Vec3 from, Vec3 to) { projector.Add(lines, from, to, thickness, color); };

        // The housing of the lamp, wider at the front.
        const float size = std::clamp(distance * 0.035f, 0.02f, 0.2f);
        constexpr float kCorners[][2] = { { -1, -1 }, { 1, -1 }, { 1, 1 }, { -1, 1 } };
        for (int c = 0; c < 4; ++c)
        {
            const float x = kCorners[c][0] * size, y = kCorners[c][1] * size;
            const float nextX = kCorners[(c + 1) % 4][0] * size, nextY = kCorners[(c + 1) % 4][1] * size;
            add(world(x, y, 0), world(nextX, nextY, 0));
            add(world(x * 0.6f, y * 0.6f, -2.5f * size), world(nextX * 0.6f, nextY * 0.6f, -2.5f * size));
            add(world(x, y, 0), world(x * 0.6f, y * 0.6f, -2.5f * size));
        }

        if (i == selected)
        {
            const float reach = std::max(0.6f, distance * 0.3f);
            const float half = light.beamAngle * kDegToRad / 2;
            const float radius = reach * std::sin(half), depth = reach * std::cos(half);
            const auto edge = [&](int part)
            {
                const float angle = 2 * kPi * static_cast<float>(part) / kCircleParts;
                return world(radius * std::cos(angle), radius * std::sin(angle), depth);
            };
            for (int part = 0; part < kCircleParts; ++part)
                add(edge(part), edge(part + 1));
            for (int part = 0; part < kCircleParts; part += kCircleParts / 4)
                add(light.pose.position, edge(part));
            add(light.pose.position, world(0, 0, reach * 1.5f));
        }

        AddLabel(labels, projector, world(0, 0, -1.25f * size), i + 1, i == selected ? kSelected : kOther, labelLimit);
    }

    AddLines(items, lines);
    items.insert(items.end(), labels.begin(), labels.end());
}

void AddPathGuides(std::vector<DrawItem>& items, const std::vector<PathPoint>& points, size_t selected, const CameraPath& path,
    const Pose& camera, float width, float labelLimit)
{
    constexpr Color kPath{ 1, 1, 1, 1 };
    constexpr float kThickness = 2, kDirection = 0.25f;
    const Projector projector(camera, width);
    std::vector<Line> lines;
    std::vector<DrawItem> labels;
    if (path.Valid())
    {
        const size_t segments = points.size() - 1, parts = std::min<size_t>(16 * segments, 96);
        Vec3 from = points.front().pose.position;
        for (size_t part = 1; part <= parts; ++part)
        {
            const Vec3 to = path.Between(static_cast<float>(part * segments) / static_cast<float>(parts)).position;
            projector.Add(lines, from, to, kThickness, kPath);
            from = to;
        }
    }
    for (size_t i = 0; i < points.size(); ++i)
    {
        const auto& [position, rotation, fov] = points[i].pose;
        const Color& color = i == selected ? kSelected : kOther;
        // The camera is at this point, for example right after it was added.
        if (Length(position - camera.position) < kMinimumDistance)
            continue;
        projector.Add(lines, position, position + Rotate(rotation, { 0, 0, kDirection }), kThickness, color);
        AddLabel(labels, projector, position, i + 1, color, labelLimit);
    }
    AddLines(items, lines);
    items.insert(items.end(), labels.begin(), labels.end());
}

Pose PoseInFrontOf(const Pose& camera, int light)
{
    // The offsets follow the field of view, so the lamp is always inside the image and beside the panel.
    const float extent = std::tan(std::min(camera.fov, 100.0f) * kDegToRad / 2);
    const Vec3 offset{ (light % 2 ? 0.45f : -0.45f) * extent, (light < 2 ? 0.4f : -0.4f) * extent, 0.7f };
    const Vec3 direction = Rotate(camera.rotation, Vec3{ 0, 0, 1.6f } - offset);
    const float yaw = std::atan2(direction.x, direction.z) * kRadToDeg;
    const float pitch = std::atan2(-direction.y, std::hypot(direction.x, direction.z)) * kRadToDeg;
    return { camera.position + Rotate(camera.rotation, offset), ToQuat({ yaw, pitch, 0 }), camera.fov };
}

Pose MoveObject(const Pose& object, const CameraInput& input, const FreeCamera& view, float deltaTime, Config config)
{
    config.movementSmoothing = config.rotationSmoothing = false;
    CameraInput motion = input;
    motion.yaw = motion.pitch = motion.roll = 0;
    CameraInput turn;
    turn.yaw = input.yaw;
    turn.pitch = input.pitch;

    FreeCamera position, rotation;
    position.Start({ object.position, view.Current().rotation, object.fov }, config);
    position.SetSpeed(view.Speed(), config);
    position.Update(motion, deltaTime, config);
    rotation.Start(object, config);
    rotation.Update(turn, deltaTime, config);
    return { position.Current().position, rotation.Current().rotation, object.fov };
}

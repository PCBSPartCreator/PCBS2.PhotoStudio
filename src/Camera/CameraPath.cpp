#include "Camera/CameraPath.h"

namespace
{
    constexpr int kStepsPerSegment = 64;
    constexpr float kMinimumDistance = 0.01f;
    constexpr float kRamp = 0.15f;   // part of the duration in which the camera reaches its speed

    // One radian counts as much as one meter.
    float Distance(const Pose& a, const Pose& b)
    {
        const float angle = 2 * std::acos(std::min(std::fabs(Dot(a.rotation, b.rotation)), 1.0f));
        return Length(b.position - a.position) + angle;
    }

    struct SlowPoint
    {
        float distance, speed;
    };
}

CameraPath::CameraPath(const std::vector<PathPoint>& points, float duration)
{
    AddKnots(points);
    if (Valid())
        AddSteps(points, duration);
}

// Angles instead of quaternions keep the horizon level between two level views.
void CameraPath::AddKnots(const std::vector<PathPoint>& points)
{
    for (size_t i = 0; i < points.size(); ++i)
    {
        const auto& [position, rotation, fov] = points[i].pose;
        Angles angles = ToAngles(rotation);
        float at = 0;
        if (i > 0)
        {
            const Knot& previous = knots_.back();
            angles.yaw = previous.values[3] + WrapDegrees(angles.yaw - previous.values[3]);
            angles.roll = previous.values[5] + WrapDegrees(angles.roll - previous.values[5]);
            at = previous.at + std::max(Distance(points[i - 1].pose, points[i].pose), kMinimumDistance);
        }
        knots_.push_back({ at, points[i].curve / 100, { position.x, position.y, position.z, angles.yaw, angles.pitch, angles.roll, fov } });
    }
}

void CameraPath::AddSteps(const std::vector<PathPoint>& points, float duration)
{
    steps_.push_back({});
    Pose previous = Between(0);
    for (int i = 1; i <= kStepsPerSegment * static_cast<int>(knots_.size() - 1); ++i)
    {
        const float part = static_cast<float>(i) / kStepsPerSegment;
        const Pose pose = Between(part);
        steps_.push_back({ part, steps_.back().distance + Distance(previous, pose) });
        previous = pose;
    }

    const float total = std::max(steps_.back().distance, kMinimumDistance);
    const float speed = total / (duration * (1 - kRamp));
    const float ramp = speed * duration * kRamp / 2;
    std::vector<SlowPoint> slowPoints;
    for (size_t i = 0; i < points.size(); ++i)
    {
        const bool stop = i == 0 || i + 1 == points.size() || points[i].hold > 0;
        if (stop || points[i].speed < 100)
            slowPoints.push_back({ steps_[i * kStepsPerSegment].distance, stop ? 0 : points[i].speed / 100 });
    }
    // A constant acceleration changes the square of the speed evenly with the distance.
    for (Step& step : steps_)
    {
        float square = 1;
        for (const SlowPoint& point : slowPoints)
        {
            const float slowest = point.speed * point.speed;
            square = std::min(square, slowest + (1 - slowest) * std::fabs(step.distance - point.distance) / ramp);
        }
        step.speed = speed * std::sqrt(square);
    }

    std::vector<Step> timed{ steps_.front() };
    for (size_t i = 0; i < steps_.size(); ++i)
    {
        if (i > 0)
        {
            Step step = steps_[i];
            const float distance = step.distance - steps_[i - 1].distance, speeds = step.speed + steps_[i - 1].speed;
            step.time = timed.back().time + (distance > 0 && speeds > 0 ? 2 * distance / speeds : 0);
            timed.push_back(step);
        }
        if (i % kStepsPerSegment == 0 && points[i / kStepsPerSegment].hold > 0)
        {
            Step end = timed.back();
            end.time += points[i / kStepsPerSegment].hold;
            timed.push_back(end);
        }
    }
    steps_ = std::move(timed);
}

// The steepness of the curve at a point, weighted by the distances to its neighbors.
float CameraPath::Tangent(size_t knot, int channel) const
{
    const auto slope = [&](size_t i)
    {
        return (knots_[i + 1].values[channel] - knots_[i].values[channel]) / (knots_[i + 1].at - knots_[i].at);
    };
    if (knot == 0)
        return slope(0);
    if (knot + 1 == knots_.size())
        return slope(knot - 1);
    const float before = knots_[knot].at - knots_[knot - 1].at, after = knots_[knot + 1].at - knots_[knot].at;
    return (slope(knot - 1) * after + slope(knot) * before) / (before + after);
}

Pose CameraPath::Between(float part) const
{
    const size_t i = std::min(static_cast<size_t>(std::max(part, 0.0f)), knots_.size() - 2);

    // Cubic Hermite curve.
    const Knot& a = knots_[i];
    const Knot& b = knots_[i + 1];
    const float length = b.at - a.at;
    const float t = std::clamp(part - static_cast<float>(i), 0.0f, 1.0f), t2 = t * t, t3 = t2 * t;
    float v[kChannels];
    for (int c = 0; c < kChannels; ++c)
        v[c] = a.values[c] * (2 * t3 - 3 * t2 + 1) + b.values[c] * (3 * t2 - 2 * t3)
            + (Tangent(i, c) * (t3 - 2 * t2 + t) + Tangent(i + 1, c) * (t3 - t2)) * length * b.curve;
    // The curve can swing slightly beyond the points.
    const Quat rotation = ToQuat({ v[3], std::clamp(v[4], -90.0f, 90.0f), v[5] });
    return { { v[0], v[1], v[2] }, rotation, std::clamp(v[6], 1.0f, 179.0f) };
}

Pose CameraPath::At(float seconds) const
{
    const auto next = std::upper_bound(steps_.begin(), steps_.end(), seconds, [](float time, const Step& step) { return time < step.time; });
    if (next == steps_.begin())
        return Between(0);
    if (next == steps_.end())
        return Between(steps_.back().part);
    const Step& a = *(next - 1);
    const Step& b = *next;
    const float elapsed = seconds - a.time, distance = b.distance - a.distance;
    const float moved = a.speed * elapsed + (b.speed - a.speed) * elapsed * elapsed / (2 * (b.time - a.time));
    return Between(distance > 0 ? a.part + (b.part - a.part) * std::clamp(moved / distance, 0.0f, 1.0f) : a.part);
}

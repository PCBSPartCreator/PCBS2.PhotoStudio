#pragma once

#include <vector>

#include "Camera/FreeCamera.h"

constexpr size_t kMaximumPathPoints = 18;

struct PathPoint
{
    Pose pose;
    float hold = 0;      // seconds
    float speed = 100;   // percent of the normal speed while the camera passes
    float curve = 100;   // percent, 0 leads in a straight line from the previous point to this one
};

// The movement of a camera through all points without any dependency on the game. Turns count like distance, so a camera that only turns
// needs time as well. The camera moves at an even speed, starts and stops gently and slows down where a point asks for it.
class CameraPath
{
public:
    CameraPath() = default;
    // The duration does not include the time that holding and slowing down add.
    CameraPath(const std::vector<PathPoint>& points, float duration);

    bool Valid() const { return knots_.size() > 1; }
    float Seconds() const { return Valid() ? steps_.back().time : 0; }
    Pose At(float seconds) const;
    // A part of 1.5 is halfway between the second and the third point.
    Pose Between(float part) const;

private:
    // Position, angles and field of view.
    static constexpr int kChannels = 7;
    struct Knot
    {
        float at, curve;
        float values[kChannels];
    };
    struct Step
    {
        float part, distance, speed, time;
    };

    void AddKnots(const std::vector<PathPoint>& points);
    void AddSteps(const std::vector<PathPoint>& points, float duration);
    float Tangent(size_t knot, int channel) const;

    std::vector<Knot> knots_;
    std::vector<Step> steps_;
};

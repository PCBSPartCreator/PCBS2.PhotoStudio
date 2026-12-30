#pragma once

#include <vector>

#include "Camera/CameraPath.h"
#include "Effects/Lights.h"
#include "UI/Panel.h"

// Draws a lamp for every light that is on, and the beam of the selected one. The lines are part of the interface, so photos do not
// contain them. The width is that of a screen with 1080 lines. Labels stay to the left of labelLimit.
void AddLightGuides(std::vector<DrawItem>& items, const LightSettings (&lights)[kLightCount], int selected, const Pose& camera,
    float width, float labelLimit);

// Draws the camera path with its numbered points and their view directions.
void AddPathGuides(std::vector<DrawItem>& items, const std::vector<PathPoint>& points, size_t selected, const CameraPath& path,
    const Pose& camera, float width, float labelLimit);

// A pose in view of the camera that shines at the area in front of it. Every light has its own place.
Pose PoseInFrontOf(const Pose& camera, int light);

// Moves a light or a point relative to the view of the camera and turns it around its own position.
Pose MoveObject(const Pose& object, const CameraInput& input, const FreeCamera& view, float deltaTime, Config config);

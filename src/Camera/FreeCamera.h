#pragma once

#include "Core/Config.h"
#include "Core/Math.h"

struct Pose
{
    Vec3 position;
    Quat rotation;
    float fov;
};

struct CameraInput
{
    float right = 0, up = 0, forward = 0;   // -1 to 1
    float roll = 0;                         // -1 to 1, positive tilts the camera to the left
    float yaw = 0, pitch = 0;               // degrees since the last update, positive pitch looks down
    bool fast = false, slow = false;
};

// Camera motion without any dependency on the game.
class FreeCamera
{
public:
    void Start(const Pose& pose, const Config& config);
    void Update(const CameraInput& input, float deltaTime, const Config& config);
    void JumpTo(const Pose& pose, const Config& config);
    void MoveTo(const Pose& pose, float duration, const Config& config);
    void SetRoll(float degrees);
    void ChangeSpeed(float wheelSteps, const Config& config);
    void SetSpeed(float speed, const Config& config);
    void SetFov(float fov, const Config& config);

    const Pose& Current() const { return pose_; }
    float Speed() const { return speed_; }
    float Roll(const Config& config) const;

private:
    void SetRotation(Quat rotation, const Config& config);
    void UpdateRotation(const CameraInput& input, float deltaTime, const Config& config);
    void UpdatePosition(const CameraInput& input, float deltaTime, const Config& config);

    Pose pose_{ {}, { 0, 0, 0, 1 }, 60 };
    Vec3 velocity_{};
    float speed_ = 1;

    // Limited mode integrates angles, unrestricted mode integrates the quaternion.
    Angles angles_{}, targetAngles_{};
    Quat targetRotation_{ 0, 0, 0, 1 };
    float pitchLimit_ = 90;

    Pose transitionStart_{}, transitionEnd_{};
    float transitionTime_ = 0, transitionDuration_ = 0;
};

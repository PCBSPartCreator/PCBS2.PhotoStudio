#include "Camera/FreeCamera.h"

namespace
{
    // Smooth times are given as the time to cover about 95 percent of the distance, which is three time constants.
    float TimeConstant(float smoothTime) { return smoothTime / 3; }

    float Blend(float deltaTime, float smoothTime)
    {
        return smoothTime > 0 ? 1 - std::exp(-deltaTime / TimeConstant(smoothTime)) : 1;
    }
}

void FreeCamera::Start(const Pose& pose, const Config& config)
{
    SetSpeed(config.normalSpeed, config);
    JumpTo(pose, config);
}

void FreeCamera::JumpTo(const Pose& pose, const Config& config)
{
    transitionDuration_ = 0;
    velocity_ = {};
    pose_ = pose;
    SetRotation(pose.rotation, config);
}

void FreeCamera::MoveTo(const Pose& pose, float duration, const Config& config)
{
    if (!(duration > 0))
    {
        JumpTo(pose, config);
        return;
    }
    transitionStart_ = pose_;
    transitionEnd_ = pose;
    transitionTime_ = 0;
    transitionDuration_ = duration;
    velocity_ = {};
}

void FreeCamera::SetRotation(Quat rotation, const Config& config)
{
    pose_.rotation = targetRotation_ = Normalize(rotation);
    angles_ = targetAngles_ = ToAngles(pose_.rotation);
    // A start pose beyond the limit must not snap back on the first mouse movement.
    pitchLimit_ = std::max(config.maximumPitch, std::fabs(angles_.pitch));
}

void FreeCamera::SetRoll(float degrees)
{
    if (transitionDuration_ > 0)
        return;
    targetAngles_.roll = degrees;
    Angles angles = ToAngles(targetRotation_);
    angles.roll = degrees;
    targetRotation_ = ToQuat(angles);
}

float FreeCamera::Roll(const Config& config) const
{
    return config.limitVerticalRotation ? targetAngles_.roll : ToAngles(targetRotation_).roll;
}

void FreeCamera::ChangeSpeed(float wheelSteps, const Config& config)
{
    SetSpeed(speed_ * std::pow(config.scrollSpeedFactor, wheelSteps), config);
}

void FreeCamera::SetSpeed(float speed, const Config& config)
{
    speed_ = std::clamp(speed, config.minimumSpeed, config.maximumSpeed);
}

void FreeCamera::SetFov(float fov, const Config& config)
{
    pose_.fov = std::clamp(fov, config.minimumFov, config.maximumFov);
}

void FreeCamera::Update(const CameraInput& input, float deltaTime, const Config& config)
{
    if (transitionDuration_ > 0)
    {
        transitionTime_ += deltaTime;
        const float t = transitionTime_ / transitionDuration_;
        if (t >= 1)
        {
            JumpTo(transitionEnd_, config);
            return;
        }
        const float eased = t * t * (3 - 2 * t);
        pose_.position = transitionStart_.position + (transitionEnd_.position - transitionStart_.position) * eased;
        pose_.rotation = Slerp(transitionStart_.rotation, transitionEnd_.rotation, eased);
        pose_.fov = transitionStart_.fov + (transitionEnd_.fov - transitionStart_.fov) * eased;
        return;
    }

    UpdateRotation(input, deltaTime, config);
    UpdatePosition(input, deltaTime, config);
}

void FreeCamera::UpdateRotation(const CameraInput& input, float deltaTime, const Config& config)
{
    const float roll = config.enableRoll ? input.roll * config.rollSpeed * deltaTime : 0;
    const float blend = config.rotationSmoothing ? Blend(deltaTime, config.rotationSmoothTime) : 1;

    if (!config.limitVerticalRotation)
    {
        if (input.yaw || input.pitch || roll)
            targetRotation_ = Normalize(targetRotation_ * ToQuat({ input.yaw, input.pitch, roll }));
        pose_.rotation = blend < 1 ? Slerp(pose_.rotation, targetRotation_, blend) : targetRotation_;
        return;
    }

    targetAngles_.yaw += input.yaw;
    targetAngles_.pitch = std::clamp(targetAngles_.pitch + input.pitch, -pitchLimit_, pitchLimit_);
    targetAngles_.roll += roll;

    // Shifting both values by the same turn keeps precision without affecting the smoothing.
    const float yawTurn = targetAngles_.yaw - WrapDegrees(targetAngles_.yaw);
    const float rollTurn = targetAngles_.roll - WrapDegrees(targetAngles_.roll);
    targetAngles_.yaw -= yawTurn;
    targetAngles_.roll -= rollTurn;
    angles_.yaw -= yawTurn;
    angles_.roll -= rollTurn;

    if (blend < 1)
    {
        angles_.yaw += (targetAngles_.yaw - angles_.yaw) * blend;
        angles_.pitch += (targetAngles_.pitch - angles_.pitch) * blend;
        angles_.roll += (targetAngles_.roll - angles_.roll) * blend;
    }
    else
        angles_ = targetAngles_;

    targetRotation_ = ToQuat(targetAngles_);
    pose_.rotation = ToQuat(angles_);
}

void FreeCamera::UpdatePosition(const CameraInput& input, float deltaTime, const Config& config)
{
    Vec3 forward = Rotate(pose_.rotation, { 0, 0, 1 });
    Vec3 right = Rotate(pose_.rotation, { 1, 0, 0 });
    if (!config.moveRelativeToCamera)
    {
        const Quat heading = ToQuat({ ToAngles(pose_.rotation).yaw, 0, 0 });
        forward = Rotate(heading, { 0, 0, 1 });
        right = Rotate(heading, { 1, 0, 0 });
    }
    const Vec3 up = config.useWorldVerticalAxis ? Vec3{ 0, 1, 0 } : Rotate(pose_.rotation, { 0, 1, 0 });

    Vec3 direction = right * input.right + up * input.up + forward * input.forward;
    const float length = Length(direction);
    if (length > 1)
        direction = direction * (1 / length);

    float speed = speed_;
    if (input.fast)
        speed *= config.fastMultiplier;
    if (input.slow)
        speed *= config.slowMultiplier;
    const Vec3 target = direction * speed;

    Vec3 step = target * deltaTime;
    if (config.movementSmoothing && config.movementSmoothTime > 0)
    {
        // Exact integral of the exponential approach, so the path does not depend on the frame rate.
        const float blend = Blend(deltaTime, config.movementSmoothTime);
        const Vec3 difference = velocity_ - target;
        step = step + difference * (TimeConstant(config.movementSmoothTime) * blend);
        velocity_ = target + difference * (1 - blend);
    }

    const Vec3 position = pose_.position + step;
    if (IsFinite(position))
        pose_.position = position;
}

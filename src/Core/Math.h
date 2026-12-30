#pragma once

#include <algorithm>
#include <cmath>

constexpr float kPi = 3.14159265358979f;
constexpr float kDegToRad = kPi / 180.0f;
constexpr float kRadToDeg = 180.0f / kPi;

// Vec2, Vec3 and Quat share the memory layout of UnityEngine.Vector2, Vector3 and Quaternion.
struct Vec2
{
    float x, y;
};

struct Vec3
{
    float x, y, z;
};

struct Quat
{
    float x, y, z, w;
};

inline Vec3 operator+(Vec3 a, Vec3 b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
inline Vec3 operator-(Vec3 a, Vec3 b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
inline Vec3 operator*(Vec3 a, float s) { return { a.x * s, a.y * s, a.z * s }; }
inline float Dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float Length(Vec3 a) { return std::sqrt(Dot(a, a)); }
inline Vec3 Cross(Vec3 a, Vec3 b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }

inline Quat operator*(Quat a, Quat b)
{
    return {
        a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
        a.w * b.y + a.y * b.w + a.z * b.x - a.x * b.z,
        a.w * b.z + a.z * b.w + a.x * b.y - a.y * b.x,
        a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z };
}

inline float Dot(Quat a, Quat b) { return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w; }

inline Quat Normalize(Quat q)
{
    const float length = std::sqrt(Dot(q, q));
    if (!(length > 1e-6f))
        return { 0, 0, 0, 1 };
    return { q.x / length, q.y / length, q.z / length, q.w / length };
}

inline Vec3 Rotate(Quat q, Vec3 v)
{
    const Vec3 axis{ q.x, q.y, q.z };
    const Vec3 t = Cross(axis, v) * 2.0f;
    return v + t * q.w + Cross(axis, t);
}

inline Quat Slerp(Quat a, Quat b, float t)
{
    float cosine = Dot(a, b);
    if (cosine < 0)
    {
        b = { -b.x, -b.y, -b.z, -b.w };
        cosine = -cosine;
    }
    float wa = 1 - t, wb = t;
    if (cosine < 0.9995f)
    {
        const float angle = std::acos(cosine);
        wa = std::sin(wa * angle) / std::sin(angle);
        wb = std::sin(wb * angle) / std::sin(angle);
    }
    return Normalize({ a.x * wa + b.x * wb, a.y * wa + b.y * wb, a.z * wa + b.z * wb, a.w * wa + b.w * wb });
}

// Degrees. Rotation order as in Unity: roll, then pitch, then yaw. Positive pitch looks down.
struct Angles
{
    float yaw, pitch, roll;
};

inline Quat ToQuat(Angles a)
{
    const float y = a.yaw * kDegToRad / 2, x = a.pitch * kDegToRad / 2, z = a.roll * kDegToRad / 2;
    const Quat yaw{ 0, std::sin(y), 0, std::cos(y) };
    const Quat pitch{ std::sin(x), 0, 0, std::cos(x) };
    const Quat roll{ 0, 0, std::sin(z), std::cos(z) };
    return yaw * pitch * roll;
}

inline Angles ToAngles(Quat q)
{
    const Vec3 forward = Rotate(q, { 0, 0, 1 });
    const Vec3 right = Rotate(q, { 1, 0, 0 });
    const Vec3 up = Rotate(q, { 0, 1, 0 });
    const float flat = std::hypot(forward.x, forward.z);
    const float pitch = std::atan2(-forward.y, flat) * kRadToDeg;

    // Looking straight up or down leaves yaw and roll ambiguous; attribute everything to yaw.
    if (flat < 1e-4f)
        return { std::atan2(-right.z, right.x) * kRadToDeg, pitch, 0 };
    return { std::atan2(forward.x, forward.z) * kRadToDeg, pitch, std::atan2(right.y, up.y) * kRadToDeg };
}

inline float WrapDegrees(float angle) { return std::remainder(angle, 360.0f); }

inline bool IsFinite(Vec3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }

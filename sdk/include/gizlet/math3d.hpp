#pragma once

#include <raylib.h>

#include <array>
#include <cmath>

namespace gizlet {

struct Vec3 {
    float x{};
    float y{};
    float z{};

    constexpr Vec3 operator+(Vec3 other) const { return {x + other.x, y + other.y, z + other.z}; }
    constexpr Vec3 operator-(Vec3 other) const { return {x - other.x, y - other.y, z - other.z}; }
    constexpr Vec3 operator*(float factor) const { return {x * factor, y * factor, z * factor}; }
    constexpr Vec3 operator/(float factor) const
    {
        return {x / factor, y / factor, z / factor};
    }
    constexpr Vec3 &operator+=(Vec3 other)
    {
        x += other.x;
        y += other.y;
        z += other.z;
        return *this;
    }
};

constexpr float dot(Vec3 a, Vec3 b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

constexpr Vec3 cross(Vec3 a, Vec3 b)
{
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

inline float length(Vec3 value)
{
    return std::sqrt(dot(value, value));
}

inline Vec3 normalized(Vec3 value)
{
    const float magnitude = length(value);
    return magnitude < 0.0001f ? Vec3{} : value / magnitude;
}

constexpr Vector3 to_raylib(Vec3 value)
{
    return Vector3{value.x, value.y, value.z};
}

/* 列主序 4×4 矩阵，与 OpenGL 和 raylib Matrix 语义一致。 */
struct Mat4 {
    std::array<float, 16> m{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};

    Mat4 operator*(const Mat4 &right) const;
    Matrix to_raylib() const;
    static Mat4 from_raylib(Matrix value);
    static Mat4 identity() { return Mat4{}; }
    static Mat4 perspective(float vertical_fov_radians, float aspect, float near_plane,
                            float far_plane);
    static Mat4 look_at(Vec3 eye, Vec3 center, Vec3 up);
    static Mat4 translation(Vec3 offset);
    static Mat4 scale(float x, float y, float z);
    static Mat4 rotation_x(float radians);
    static Mat4 rotation_y(float radians);
    static Mat4 rotation_z(float radians);
};

} // namespace gizlet

#pragma once

#include "gizlet/math3d.hpp"

#include <algorithm>
#include <array>

namespace energy_island
{

// 仅在建树时驻留；保留三角原始顺序和双精度中心计算。
struct TriangleBuildData
{
    gizlet::Vec3 minimum, maximum;
    std::array<double, 3> center;
};

inline TriangleBuildData triangle_build_data(gizlet::Vec3 a, gizlet::Vec3 b, gizlet::Vec3 c)
{
    TriangleBuildData result{a, a, {
        (static_cast<double>(a.x) + b.x + c.x) / 3.0,
        (static_cast<double>(a.y) + b.y + c.y) / 3.0,
        (static_cast<double>(a.z) + b.z + c.z) / 3.0}};
    for (const auto point : {b, c})
    {
        result.minimum = {std::min(result.minimum.x, point.x),
                          std::min(result.minimum.y, point.y),
                          std::min(result.minimum.z, point.z)};
        result.maximum = {std::max(result.maximum.x, point.x),
                          std::max(result.maximum.y, point.y),
                          std::max(result.maximum.z, point.z)};
    }
    return result;
}

} // namespace energy_island

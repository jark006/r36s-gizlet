#pragma once

#include "gizlet/math3d.hpp"
#include "triangle_build.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <numeric>
#include <span>
#include <utility>
#include <vector>

namespace energy_island
{

struct CameraTriangle
{
    gizlet::Vec3 a, b, c;
};

struct CameraSweepStats
{
    std::size_t nodes{}, triangles{};
};

namespace camera_detail
{
// 中间运算使用double，有限float坐标的差、叉积与判别式不会溢出。
struct Vector
{
    double x{}, y{}, z{};
    Vector operator+(Vector v) const
    {
        return {x + v.x, y + v.y, z + v.z};
    }
    Vector operator-(Vector v) const
    {
        return {x - v.x, y - v.y, z - v.z};
    }
    Vector operator*(double k) const
    {
        return {x * k, y * k, z * k};
    }
};

inline Vector vector(gizlet::Vec3 v)
{
    return {v.x, v.y, v.z};
}
inline double dot(Vector a, Vector b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
inline Vector cross(Vector a, Vector b)
{
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline bool finite(gizlet::Vec3 v)
{
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}
inline double component(Vector v, int axis)
{
    return axis == 0 ? v.x : axis == 1 ? v.y : v.z;
}

inline double edge_distance_squared(Vector point, Vector a, Vector b)
{
    const Vector edge = b - a;
    const double squared = dot(edge, edge);
    const double along = squared > 0 ? std::clamp(dot(point - a, edge) / squared, 0.0, 1.0) : 0;
    const Vector delta = point - (a + edge * along);
    return dot(delta, delta);
}

inline bool inside_face(Vector point, Vector a, Vector b, Vector c, Vector normal)
{
    // 三条有向边直接检测，避免细长三角的重心分母相减消去。
    const double scale = dot(normal, normal);
    const double tolerance = scale * 1e-12;
    return dot(cross(b - a, point - a), normal) >= -tolerance &&
           dot(cross(c - b, point - b), normal) >= -tolerance &&
           dot(cross(a - c, point - c), normal) >= -tolerance;
}

inline double triangle_distance_squared(Vector point, const CameraTriangle &triangle)
{
    const Vector a = vector(triangle.a), b = vector(triangle.b), c = vector(triangle.c);
    const Vector normal = cross(b - a, c - a);
    const double squared = dot(normal, normal);
    if (squared > 0)
    {
        const double offset = dot(point - a, normal);
        const Vector projection = point - normal * (offset / squared);
        if (inside_face(projection, a, b, c, normal))
        {
            return offset * offset / squared;
        }
    }
    return std::min({edge_distance_squared(point, a, b), edge_distance_squared(point, b, c),
                     edge_distance_squared(point, c, a)});
}

template <class Accept>
inline void roots(double a, double b, double c, double &first, const Accept &accept)
{
    if (a <= 0)
    {
        return;
    }
    double discriminant = b * b - 4 * a * c;
    const double tolerance = (b * b + std::abs(4 * a * c)) * 1e-14;
    if (discriminant < -tolerance)
    {
        return;
    }
    discriminant = std::max(0.0, discriminant);
    // q形式避免小根由两个大数相减而失去精度。
    const double q = -0.5 * (b + std::copysign(std::sqrt(discriminant), b));
    double lower = q == 0 ? -b / (2 * a) : q / a;
    double upper = q == 0 ? lower : c / q;
    if (lower > upper)
    {
        std::swap(lower, upper);
    }
    for (const double value : {lower, upper})
    {
        if (value >= 0 && value <= first && accept(value))
        {
            first = value;
            return;
        }
    }
}

inline double sweep_triangle(Vector begin, Vector movement, double radius,
                             const CameraTriangle &triangle, double first)
{
    const double radius_squared = radius * radius;
    if (triangle_distance_squared(begin, triangle) <= radius_squared)
    {
        return 0;
    }
    const Vector a = vector(triangle.a), b = vector(triangle.b), c = vector(triangle.c);
    const Vector raw_normal = cross(b - a, c - a);
    const double normal_squared = dot(raw_normal, raw_normal);
    if (normal_squared > 0)
    {
        const Vector normal = raw_normal * (1 / std::sqrt(normal_squared));
        const double offset = dot(begin - a, normal);
        const double velocity = dot(movement, normal);
        if (velocity != 0)
        {
            // 面按双面处理；退化三角仍由下面的边／顶点查询覆盖。
            for (const double side : {-1.0, 1.0})
            {
                const double value = (side * radius - offset) / velocity;
                if (value >= 0 && value <= first &&
                    inside_face(begin + movement * value - normal * (side * radius), a, b, c,
                                raw_normal))
                {
                    first = value;
                }
            }
        }
    }
    const std::array<Vector, 3> points{a, b, c};
    for (std::size_t i = 0; i < points.size(); ++i)
    {
        const Vector start = points[i], edge = points[(i + 1) % points.size()] - start;
        const double edge_squared = dot(edge, edge);
        const Vector offset = begin - start;
        if (edge_squared > 0)
        {
            const double origin_along = dot(offset, edge) / edge_squared;
            const double velocity_along = dot(movement, edge) / edge_squared;
            const Vector perpendicular_origin = offset - edge * origin_along;
            const Vector perpendicular_velocity = movement - edge * velocity_along;
            // 有限边的圆柱部分；圆柱端部由顶点球处理，不扩大开放空隙。
            roots(dot(perpendicular_velocity, perpendicular_velocity),
                  2 * dot(perpendicular_origin, perpendicular_velocity),
                  dot(perpendicular_origin, perpendicular_origin) - radius_squared, first,
                  [&](double value)
                  {
                      const double along = origin_along + velocity_along * value;
                      return along >= 0 && along <= 1;
                  });
        }
        roots(dot(movement, movement), 2 * dot(offset, movement),
              dot(offset, offset) - radius_squared, first, [](double) { return true; });
    }
    return first;
}
} // namespace camera_detail

// BVH包围盒仅用于快速拒绝；实体接触始终由真实双面三角、边和顶点决定。
class CameraGeometry
{
  public:
    bool build(std::vector<CameraTriangle> triangles)
    {
        for (const auto &triangle : triangles)
        {
            if (!camera_detail::finite(triangle.a) || !camera_detail::finite(triangle.b) ||
                !camera_detail::finite(triangle.c))
            {
                return false;
            }
        }
        CameraGeometry candidate;
        candidate.triangles_ = std::move(triangles);
        candidate.order_.resize(candidate.triangles_.size());
        std::iota(candidate.order_.begin(), candidate.order_.end(), std::size_t{0});
        if (!candidate.triangles_.empty())
        {
            std::vector<TriangleBuildData> data;
            if (candidate.triangles_.size() > 8)
            {
                data.reserve(candidate.triangles_.size());
                for (const auto &triangle : candidate.triangles_)
                {
                    data.push_back(triangle_build_data(triangle.a, triangle.b, triangle.c));
                }
            }
            candidate.make_node(0, candidate.triangles_.size(), data);
        }
        *this = std::move(candidate);
        return true;
    }

    float sweep(gizlet::Vec3 begin, gizlet::Vec3 end, float radius, CameraSweepStats &stats) const
    {
        if (!camera_detail::finite(begin) || !camera_detail::finite(end) ||
            !std::isfinite(radius) || radius < 0)
        {
            return 0;
        }
        if (nodes_.empty())
        {
            return 1;
        }
        const auto origin = camera_detail::vector(begin);
        const auto movement = camera_detail::vector(end) - origin;
        double first = 1;
        if (entry(0, origin, movement, radius, first, stats) <= first)
        {
            visit(0, origin, movement, radius, first, stats);
        }
        // 向零取整可以保证返回float不会位于解析接触点之后。
        const float rounded = static_cast<float>(std::clamp(first, 0.0, 1.0));
        return rounded > first ? std::nextafter(rounded, 0.0f) : rounded;
    }

    std::size_t triangle_count() const
    {
        return triangles_.size();
    }
    std::size_t node_count() const
    {
        return nodes_.size();
    }

  private:
    struct Node
    {
        gizlet::Vec3 minimum{}, maximum{};
        std::size_t begin{}, count{}, left{}, right{};
    };
    std::vector<CameraTriangle> triangles_;
    std::vector<std::size_t> order_;
    std::vector<Node> nodes_;

    std::size_t make_node(std::size_t begin, std::size_t count,
                          std::span<const TriangleBuildData> data = {})
    {
        Node node;
        const auto limit = std::numeric_limits<float>::max();
        node.minimum = {limit, limit, limit};
        node.maximum = {-limit, -limit, -limit};
        node.begin = begin;
        node.count = count;
        for (std::size_t i = begin; i < begin + count; ++i)
        {
            if (!data.empty())
            {
                const auto &bounds = data[order_[i]];
                node.minimum.x = std::min(node.minimum.x, bounds.minimum.x);
                node.minimum.y = std::min(node.minimum.y, bounds.minimum.y);
                node.minimum.z = std::min(node.minimum.z, bounds.minimum.z);
                node.maximum.x = std::max(node.maximum.x, bounds.maximum.x);
                node.maximum.y = std::max(node.maximum.y, bounds.maximum.y);
                node.maximum.z = std::max(node.maximum.z, bounds.maximum.z);
            }
            else
            {
                const auto &triangle = triangles_[order_[i]];
                for (const auto point : {triangle.a, triangle.b, triangle.c})
                {
                    node.minimum.x = std::min(node.minimum.x, point.x);
                    node.minimum.y = std::min(node.minimum.y, point.y);
                    node.minimum.z = std::min(node.minimum.z, point.z);
                    node.maximum.x = std::max(node.maximum.x, point.x);
                    node.maximum.y = std::max(node.maximum.y, point.y);
                    node.maximum.z = std::max(node.maximum.z, point.z);
                }
            }
        }
        const std::size_t index = nodes_.size();
        nodes_.push_back(node);
        constexpr std::size_t kLeafTriangles = 8;
        if (count > kLeafTriangles)
        {
            const auto size =
                camera_detail::vector(node.maximum) - camera_detail::vector(node.minimum);
            const int axis = size.x >= size.y && size.x >= size.z ? 0 : size.y >= size.z ? 1 : 2;
            const std::size_t half = count / 2;
            const auto centroid = [&](std::size_t i)
            {
                if (!data.empty())
                {
                    return data[i].center[axis];
                }
                const auto &triangle = triangles_[i];
                return camera_detail::component(camera_detail::vector(triangle.a) +
                                                    camera_detail::vector(triangle.b) +
                                                    camera_detail::vector(triangle.c),
                                                axis) /
                       3;
            };
            std::nth_element(order_.begin() + static_cast<std::ptrdiff_t>(begin),
                             order_.begin() + static_cast<std::ptrdiff_t>(begin + half),
                             order_.begin() + static_cast<std::ptrdiff_t>(begin + count),
                             [&](std::size_t a, std::size_t b)
                             { return centroid(a) < centroid(b); });
            const auto left = make_node(begin, half, data);
            const auto right = make_node(begin + half, count - half, data);
            nodes_[index].left = left;
            nodes_[index].right = right;
            nodes_[index].count = 0;
        }
        return index;
    }

    double entry(std::size_t index, camera_detail::Vector origin, camera_detail::Vector movement,
                 double radius, double first, CameraSweepStats &stats) const
    {
        ++stats.nodes;
        const auto &node = nodes_[index];
        double enter = 0, leave = first;
        for (int axis = 0; axis < 3; ++axis)
        {
            const double start = camera_detail::component(origin, axis);
            const double delta = camera_detail::component(movement, axis);
            const double minimum =
                camera_detail::component(camera_detail::vector(node.minimum), axis) - radius;
            const double maximum =
                camera_detail::component(camera_detail::vector(node.maximum), axis) + radius;
            if (delta == 0)
            {
                if (start < minimum || start > maximum)
                {
                    return std::numeric_limits<double>::infinity();
                }
                continue;
            }
            const double a = (minimum - start) / delta, b = (maximum - start) / delta;
            enter = std::max(enter, std::min(a, b));
            leave = std::min(leave, std::max(a, b));
            if (enter > leave)
            {
                return std::numeric_limits<double>::infinity();
            }
        }
        return enter;
    }

    void visit(std::size_t index, camera_detail::Vector origin, camera_detail::Vector movement,
               double radius, double &first, CameraSweepStats &stats) const
    {
        const auto &node = nodes_[index];
        if (node.count != 0)
        {
            for (std::size_t i = node.begin; i < node.begin + node.count && first > 0; ++i)
            {
                ++stats.triangles;
                first = camera_detail::sweep_triangle(origin, movement, radius,
                                                      triangles_[order_[i]], first);
            }
            return;
        }
        const double left = entry(node.left, origin, movement, radius, first, stats);
        const double right = entry(node.right, origin, movement, radius, first, stats);
        const bool left_first = left <= right;
        if (std::min(left, right) <= first)
        {
            visit(left_first ? node.left : node.right, origin, movement, radius, first, stats);
        }
        if (std::max(left, right) <= first && first > 0)
        {
            visit(left_first ? node.right : node.left, origin, movement, radius, first, stats);
        }
    }
};

} // namespace energy_island

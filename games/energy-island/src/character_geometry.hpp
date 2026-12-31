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

struct CharacterTriangle
{
    gizlet::Vec3 a, b, c;
    std::size_t id{};
};

struct CapsuleSweepStats
{
    std::size_t nodes{}, triangles{}, advances{};
};

struct CapsuleContact
{
    bool hit{};
    bool converged{true};
    float fraction{1};
    gizlet::Vec3 point{};
    gizlet::Vec3 normal{};
    std::size_t triangle{};
};

struct CapsuleMove
{
    gizlet::Vec3 position{};
    std::size_t contacts{};
    bool converged{true};
    std::array<gizlet::Vec3, 10> path{};
    std::size_t path_count{};
};

struct CharacterVolume
{
    std::size_t first{}, count{};
    gizlet::Vec3 minimum{}, maximum{};
};

struct CapsuleProximity
{
    float distance{std::numeric_limits<float>::infinity()};
    gizlet::Vec3 point{}, normal{};
    std::size_t triangle{};
};

namespace character_detail
{
struct Vector
{
    double x{}, y{}, z{};
    Vector operator+(Vector value) const
    {
        return {x + value.x, y + value.y, z + value.z};
    }
    Vector operator-(Vector value) const
    {
        return {x - value.x, y - value.y, z - value.z};
    }
    Vector operator*(double value) const
    {
        return {x * value, y * value, z * value};
    }
};

inline Vector vector(gizlet::Vec3 value)
{
    return {value.x, value.y, value.z};
}

inline gizlet::Vec3 vec3(Vector value)
{
    return {static_cast<float>(value.x), static_cast<float>(value.y), static_cast<float>(value.z)};
}

inline double dot(Vector a, Vector b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline Vector cross(Vector a, Vector b)
{
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

inline double length_squared(Vector value)
{
    return dot(value, value);
}

inline bool finite(gizlet::Vec3 value)
{
    return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
}

inline Vector clamp_segment(Vector point, Vector a, Vector b, double &fraction)
{
    const Vector edge = b - a;
    const double squared = length_squared(edge);
    fraction = squared > 0 ? std::clamp(dot(point - a, edge) / squared, 0.0, 1.0) : 0;
    return a + edge * fraction;
}

struct Closest
{
    double squared{std::numeric_limits<double>::infinity()};
    Vector first{}, second{};
};

inline Closest segment_segment(Vector a, Vector b, Vector c, Vector d)
{
    const Vector ab = b - a, cd = d - c, offset = a - c;
    const double aa = length_squared(ab), ee = length_squared(cd), ae = dot(ab, cd);
    const double ad = dot(ab, offset), ed = dot(cd, offset);
    double s = 0, t = 0;
    if (aa <= 1e-24 && ee <= 1e-24)
    {
        return {length_squared(offset), a, c};
    }
    if (aa <= 1e-24)
    {
        t = std::clamp(ed / ee, 0.0, 1.0);
    }
    else if (ee <= 1e-24)
    {
        s = std::clamp(-ad / aa, 0.0, 1.0);
    }
    else
    {
        const double denominator = aa * ee - ae * ae;
        if (denominator > 1e-24)
        {
            s = std::clamp((ae * ed - ad * ee) / denominator, 0.0, 1.0);
        }
        t = (ae * s + ed) / ee;
        if (t < 0)
        {
            t = 0;
            s = std::clamp(-ad / aa, 0.0, 1.0);
        }
        else if (t > 1)
        {
            t = 1;
            s = std::clamp((ae - ad) / aa, 0.0, 1.0);
        }
    }
    const Vector first = a + ab * s, second = c + cd * t;
    return {length_squared(first - second), first, second};
}

inline Closest point_triangle(Vector point, Vector a, Vector b, Vector c)
{
    const Vector ab = b - a, ac = c - a, ap = point - a;
    const double d1 = dot(ab, ap), d2 = dot(ac, ap);
    if (d1 <= 0 && d2 <= 0)
    {
        return {length_squared(point - a), point, a};
    }
    const Vector bp = point - b;
    const double d3 = dot(ab, bp), d4 = dot(ac, bp);
    if (d3 >= 0 && d4 <= d3)
    {
        return {length_squared(point - b), point, b};
    }
    const double vc = d1 * d4 - d3 * d2;
    if (vc <= 0 && d1 >= 0 && d3 <= 0)
    {
        const double value = d1 / (d1 - d3);
        const Vector closest = a + ab * value;
        return {length_squared(point - closest), point, closest};
    }
    const Vector cp = point - c;
    const double d5 = dot(ab, cp), d6 = dot(ac, cp);
    if (d6 >= 0 && d5 <= d6)
    {
        return {length_squared(point - c), point, c};
    }
    const double vb = d5 * d2 - d1 * d6;
    if (vb <= 0 && d2 >= 0 && d6 <= 0)
    {
        const double value = d2 / (d2 - d6);
        const Vector closest = a + ac * value;
        return {length_squared(point - closest), point, closest};
    }
    const double va = d3 * d6 - d5 * d4;
    if (va <= 0 && (d4 - d3) >= 0 && (d5 - d6) >= 0)
    {
        const Vector edge = c - b;
        const double value = (d4 - d3) / ((d4 - d3) + (d5 - d6));
        const Vector closest = b + edge * value;
        return {length_squared(point - closest), point, closest};
    }
    const Vector normal = cross(ab, ac);
    const double normal_squared = length_squared(normal);
    if (normal_squared <= 1e-24)
    {
        return std::min({segment_segment(point, point, a, b), segment_segment(point, point, b, c),
                         segment_segment(point, point, c, a)},
                        [](const Closest &left, const Closest &right)
                        { return left.squared < right.squared; });
    }
    const Vector closest = point - normal * (dot(point - a, normal) / normal_squared);
    return {length_squared(point - closest), point, closest};
}

inline Closest segment_triangle(Vector begin, Vector end, Vector a, Vector b, Vector c)
{
    Closest result;
    const Vector edge = end - begin;
    const Vector normal = cross(b - a, c - a);
    const double normal_squared = length_squared(normal);
    if (normal_squared > 1e-24)
    {
        const double first_side = dot(begin - a, normal);
        const double side_change = dot(edge, normal);
        if (std::abs(side_change) > 1e-24)
        {
            const double fraction = -first_side / side_change;
            if (fraction >= 0 && fraction <= 1)
            {
                const Vector point = begin + edge * fraction;
                const auto projected = point_triangle(point, a, b, c);
                if (projected.squared <= 1e-18)
                {
                    return {0, point, point};
                }
            }
        }
    }
    result = point_triangle(begin, a, b, c);
    const auto end_result = point_triangle(end, a, b, c);
    if (end_result.squared < result.squared)
    {
        result = end_result;
    }
    for (const Vector point : {a, b, c})
    {
        double fraction = 0;
        const Vector closest = clamp_segment(point, begin, end, fraction);
        const Closest candidate{length_squared(closest - point), closest, point};
        if (candidate.squared < result.squared)
        {
            result = candidate;
        }
    }
    const std::array<std::pair<Vector, Vector>, 3> edges{{{a, b}, {b, c}, {c, a}}};
    for (const auto &[first, second] : edges)
    {
        const auto candidate = segment_segment(begin, end, first, second);
        if (candidate.squared < result.squared)
        {
            result = candidate;
        }
    }
    return result;
}

inline double component(Vector value, int axis)
{
    return axis == 0 ? value.x : axis == 1 ? value.y : value.z;
}

inline Vector minimum(Vector a, Vector b)
{
    return {std::min(a.x, b.x), std::min(a.y, b.y), std::min(a.z, b.z)};
}

inline Vector maximum(Vector a, Vector b)
{
    return {std::max(a.x, b.x), std::max(a.y, b.y), std::max(a.z, b.z)};
}
} // namespace character_detail

// 角色实体始终直立，position 是脚点，height 包含两个球端点之间的总高度。
class CharacterGeometry
{
  public:
    bool build(std::vector<CharacterTriangle> triangles, std::vector<CharacterVolume> volumes = {})
    {
        for (const auto &triangle : triangles)
        {
            if (!character_detail::finite(triangle.a) || !character_detail::finite(triangle.b) ||
                !character_detail::finite(triangle.c))
            {
                return false;
            }
        }
        CharacterGeometry candidate;
        candidate.triangles_ = std::move(triangles);
        for (auto &volume : volumes)
        {
            if (volume.count == 0 || volume.first > candidate.triangles_.size() ||
                volume.count > candidate.triangles_.size() - volume.first)
            {
                return false;
            }
            volume.minimum = volume.maximum = candidate.triangles_[volume.first].a;
            for (std::size_t i = volume.first; i < volume.first + volume.count; ++i)
            {
                const auto &triangle = candidate.triangles_[i];
                for (const auto point : {triangle.a, triangle.b, triangle.c})
                {
                    volume.minimum = character_detail::vec3(character_detail::minimum(
                        character_detail::vector(volume.minimum), character_detail::vector(point)));
                    volume.maximum = character_detail::vec3(character_detail::maximum(
                        character_detail::vector(volume.maximum), character_detail::vector(point)));
                }
            }
        }
        candidate.volumes_ = std::move(volumes);
        candidate.volume_order_.resize(candidate.volumes_.size());
        std::iota(candidate.volume_order_.begin(), candidate.volume_order_.end(), std::size_t{0});
        if (!candidate.volumes_.empty())
        {
            candidate.make_volume_node(0, candidate.volumes_.size());
        }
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

    // 两个中心线端点可任意朝向；刚体逆变换不能把胶囊重新假定为局部竖直。
    CapsuleProximity proximity(gizlet::Vec3 lower, gizlet::Vec3 upper, float maximum_distance,
                               CapsuleSweepStats &stats) const
    {
        CapsuleProximity result;
        if (!character_detail::finite(lower) || !character_detail::finite(upper) ||
            !std::isfinite(maximum_distance) || maximum_distance < 0)
        {
            result.distance = -std::numeric_limits<float>::infinity();
            return result;
        }
        if (!nodes_.empty())
        {
            nearest(0, lower, upper, maximum_distance, result, stats);
        }
        if (!volume_nodes_.empty())
        {
            inside_volumes(0, lower, upper, result, stats);
        }
        return result;
    }

    // sampler 返回真实运动路径上的两个端点。distance 对端点最大速度为1-Lipschitz，
    // 每次推进不超过间隙/速度上界；未收敛必须由调用者停止或安全调位。
    template <typename Sampler>
    CapsuleContact sweep_motion(Sampler sampler, float radius, float speed_bound,
                                CapsuleSweepStats &stats) const
    {
        CapsuleContact result;
        if (!std::isfinite(radius) || radius <= 0 || !std::isfinite(speed_bound) || speed_bound < 0)
        {
            result.hit = true;
            result.converged = false;
            result.fraction = 0;
            return result;
        }
        float fraction = 0;
        for (int iteration = 0; iteration < 32; ++iteration)
        {
            const auto [lower, upper] = sampler(fraction);
            const auto closest = proximity(lower, upper, radius + speed_bound + 0.001f, stats);
            ++stats.advances;
            if (!character_detail::finite(lower) || !character_detail::finite(upper) ||
                std::isnan(closest.distance) ||
                closest.distance == -std::numeric_limits<float>::infinity())
            {
                result.hit = true;
                result.converged = false;
                result.fraction = fraction;
                return result;
            }
            if (closest.distance <= radius + 0.00001f)
            {
                result.hit = true;
                result.fraction = fraction;
                result.point = closest.point;
                result.normal = closest.normal;
                result.triangle = closest.triangle;
                return result;
            }
            if (fraction == 1 || speed_bound == 0 || !std::isfinite(closest.distance))
            {
                return result;
            }
            const float step = (closest.distance - radius) / speed_bound;
            if (step > 1 - fraction)
            {
                return result;
            }
            // 向下留数值余量，保持步长不越过真实首交。
            fraction = std::min(1.0f, fraction + step * 0.99f);
        }
        result.hit = true;
        result.converged = false;
        result.fraction = fraction;
        return result;
    }

    CapsuleContact sweep(gizlet::Vec3 begin, gizlet::Vec3 end, float radius, float height,
                         CapsuleSweepStats &stats, bool ignore_departing = false) const
    {
        CapsuleContact result;
        if (!valid_capsule(begin, end, radius, height))
        {
            result.hit = true;
            result.converged = false;
            result.fraction = 0;
            return result;
        }
        if (nodes_.empty())
        {
            return result;
        }
        const auto movement = character_detail::vector(end - begin);
        const double length = std::sqrt(character_detail::length_squared(movement));
        const double lower = static_cast<double>(radius);
        const double upper = static_cast<double>(height) - lower;
        const auto first = character_detail::vector(begin) + character_detail::Vector{0, lower, 0};
        const auto last = character_detail::vector(begin) + character_detail::Vector{0, upper, 0};
        const auto first_end = first + movement, last_end = last + movement;
        const character_detail::Vector minimum = character_detail::minimum(
            character_detail::minimum(first, last), character_detail::minimum(first_end, last_end));
        const character_detail::Vector maximum = character_detail::maximum(
            character_detail::maximum(first, last), character_detail::maximum(first_end, last_end));
        const auto bounds_min = minimum - character_detail::Vector{radius, radius, radius};
        const auto bounds_max = maximum + character_detail::Vector{radius, radius, radius};
        visit(0, bounds_min, bounds_max, begin, movement, radius, height, length, result, stats,
              ignore_departing);
        return result;
    }

    CapsuleMove move(gizlet::Vec3 begin, gizlet::Vec3 displacement, float radius, float height,
                     CapsuleSweepStats &stats, int max_contacts = 4) const
    {
        CapsuleMove result{begin};
        const auto record = [&]()
        {
            if (result.path_count < result.path.size())
            {
                result.path[result.path_count++] = result.position;
            }
        };
        gizlet::Vec3 remaining = displacement;
        const float initial_length = gizlet::length(displacement);
        if (!std::isfinite(initial_length) || initial_length == 0)
        {
            return result;
        }
        for (int contact = 0; contact < max_contacts; ++contact)
        {
            const auto candidate =
                sweep(result.position, result.position + remaining, radius, height, stats);
            if (!candidate.converged)
            {
                result.converged = false;
                return result;
            }
            if (!candidate.hit)
            {
                result.position += remaining;
                record();
                return result;
            }
            const auto normal = candidate.normal;
            const float inward = gizlet::dot(remaining, normal);
            if (candidate.fraction <= 0.000001f && inward >= -0.0001f)
            {
                // 从切向起点稍微离开表面，再继续完整查询，避免墙边／角点被零时刻
                // 接触吞掉。该余量是瞬态查询偏移，不会写入脚点或存档。
                result.position += normal * 0.0001f;
                record();
                continue;
            }
            const float remaining_length = gizlet::length(remaining);
            const float advance =
                std::max(0.0f, candidate.fraction - 0.015f / std::max(remaining_length, 0.001f));
            result.position += remaining * advance;
            record();
            remaining = remaining * (1.0f - advance);
            if (inward < 0)
            {
                remaining = remaining - normal * inward;
            }
            ++result.contacts;
            if (gizlet::length(remaining) < 0.00001f)
            {
                return result;
            }
        }
        result.converged = false;
        return result;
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

    void make_volume_node(std::size_t begin, std::size_t count)
    {
        Node node;
        node.minimum = volumes_[volume_order_[begin]].minimum;
        node.maximum = volumes_[volume_order_[begin]].maximum;
        for (std::size_t i = begin; i < begin + count; ++i)
        {
            const auto &volume = volumes_[volume_order_[i]];
            node.minimum = character_detail::vec3(character_detail::minimum(
                character_detail::vector(node.minimum), character_detail::vector(volume.minimum)));
            node.maximum = character_detail::vec3(character_detail::maximum(
                character_detail::vector(node.maximum), character_detail::vector(volume.maximum)));
        }
        const auto index = volume_nodes_.size();
        volume_nodes_.push_back(node);
        if (count <= 4)
        {
            volume_nodes_[index].begin = begin;
            volume_nodes_[index].count = count;
            return;
        }
        const auto extent = node.maximum - node.minimum;
        const int axis = extent.x >= extent.y && extent.x >= extent.z ? 0
                         : extent.y >= extent.z                       ? 1
                                                                      : 2;
        std::nth_element(
            volume_order_.begin() + static_cast<std::ptrdiff_t>(begin),
            volume_order_.begin() + static_cast<std::ptrdiff_t>(begin + count / 2),
            volume_order_.begin() + static_cast<std::ptrdiff_t>(begin + count),
            [&](std::size_t a, std::size_t b)
            {
                const auto first = character_detail::component(
                    character_detail::vector(volumes_[a].minimum + volumes_[a].maximum), axis);
                const auto second = character_detail::component(
                    character_detail::vector(volumes_[b].minimum + volumes_[b].maximum), axis);
                return first != second ? first < second : a < b;
            });
        volume_nodes_[index].left = volume_nodes_.size();
        make_volume_node(begin, count / 2);
        volume_nodes_[index].right = volume_nodes_.size();
        make_volume_node(begin + count / 2, count - count / 2);
    }

    static bool contains(gizlet::Vec3 p, gizlet::Vec3 minimum, gizlet::Vec3 maximum)
    {
        return p.x >= minimum.x && p.x <= maximum.x && p.y >= minimum.y && p.y <= maximum.y &&
               p.z >= minimum.z && p.z <= maximum.z;
    }

    void inside_volumes(std::size_t index, gizlet::Vec3 lower, gizlet::Vec3 upper,
                        CapsuleProximity &result, CapsuleSweepStats &stats) const
    {
        const auto &node = volume_nodes_[index];
        ++stats.nodes;
        if (!contains(lower, node.minimum, node.maximum) &&
            !contains(upper, node.minimum, node.maximum))
        {
            return;
        }
        if (node.count == 0)
        {
            inside_volumes(node.left, lower, upper, result, stats);
            inside_volumes(node.right, lower, upper, result, stats);
            return;
        }
        for (std::size_t v = node.begin; v < node.begin + node.count; ++v)
        {
            const auto &volume = volumes_[volume_order_[v]];
            for (const auto endpoint : {lower, upper})
            {
                if (!contains(endpoint, volume.minimum, volume.maximum))
                {
                    continue;
                }
                double angle = 0;
                character_detail::Closest closest;
                std::size_t identity{};
                for (std::size_t i = volume.first; i < volume.first + volume.count; ++i)
                {
                    ++stats.triangles;
                    const auto &t = triangles_[i];
                    const auto p = character_detail::vector(endpoint);
                    const auto a = character_detail::vector(t.a) - p;
                    const auto b = character_detail::vector(t.b) - p;
                    const auto c = character_detail::vector(t.c) - p;
                    const double la = std::sqrt(character_detail::length_squared(a));
                    const double lb = std::sqrt(character_detail::length_squared(b));
                    const double lc = std::sqrt(character_detail::length_squared(c));
                    angle += 2 * std::atan2(character_detail::dot(a, character_detail::cross(b, c)),
                                            la * lb * lc + character_detail::dot(a, b) * lc +
                                                character_detail::dot(b, c) * la +
                                                character_detail::dot(c, a) * lb);
                    const auto candidate = character_detail::point_triangle(
                        p, character_detail::vector(t.a), character_detail::vector(t.b),
                        character_detail::vector(t.c));
                    if (candidate.squared < closest.squared)
                    {
                        closest = candidate;
                        identity = t.id;
                    }
                }
                // 闭合且定向的独立原件内，绕点立体角为正负4π；外部空洞为0。
                const float distance = static_cast<float>(std::sqrt(closest.squared));
                if (std::abs(angle) > 6.283185307179586 && distance > 0.000001f &&
                    -distance < result.distance)
                {
                    result.distance = -distance;
                    result.point = character_detail::vec3(closest.second);
                    result.normal = gizlet::normalized(result.point - endpoint);
                    result.triangle = identity;
                }
            }
        }
    }

    void nearest(std::size_t index, gizlet::Vec3 lower, gizlet::Vec3 upper, float maximum_distance,
                 CapsuleProximity &result, CapsuleSweepStats &stats) const
    {
        const auto &node = nodes_[index];
        ++stats.nodes;
        const float limit = std::min(maximum_distance, std::abs(result.distance));
        for (int axis = 0; axis < 3; ++axis)
        {
            const double a = character_detail::component(character_detail::vector(lower), axis);
            const double b = character_detail::component(character_detail::vector(upper), axis);
            if (std::max(a, b) + limit <
                    character_detail::component(character_detail::vector(node.minimum), axis) ||
                std::min(a, b) - limit >
                    character_detail::component(character_detail::vector(node.maximum), axis))
            {
                return;
            }
        }
        if (node.count == 0)
        {
            nearest(node.left, lower, upper, maximum_distance, result, stats);
            nearest(node.right, lower, upper, maximum_distance, result, stats);
            return;
        }
        for (std::size_t i = node.begin; i < node.begin + node.count; ++i)
        {
            ++stats.triangles;
            const auto &t = triangles_[order_[i]];
            const auto closest = character_detail::segment_triangle(
                character_detail::vector(lower), character_detail::vector(upper),
                character_detail::vector(t.a), character_detail::vector(t.b),
                character_detail::vector(t.c));
            const float distance = static_cast<float>(std::sqrt(closest.squared));
            if (distance <= maximum_distance && distance < result.distance)
            {
                result.distance = distance;
                result.point = character_detail::vec3(closest.second);
                result.normal =
                    distance > 0.000001f
                        ? character_detail::vec3((closest.first - closest.second) * (1 / distance))
                        : gizlet::normalized(gizlet::cross(t.b - t.a, t.c - t.a));
                result.triangle = t.id;
            }
        }
    }

    static bool valid_capsule(gizlet::Vec3 begin, gizlet::Vec3 end, float radius, float height)
    {
        return character_detail::finite(begin) && character_detail::finite(end) &&
               std::isfinite(radius) && std::isfinite(height) && radius > 0 && height >= radius * 2;
    }

    void make_node(std::size_t begin, std::size_t count,
                   std::span<const TriangleBuildData> data = {})
    {
        Node node;
        bool first = true;
        for (std::size_t i = begin; i < begin + count; ++i)
        {
            if (!data.empty())
            {
                const auto &bounds = data[order_[i]];
                if (first)
                {
                    node.minimum = bounds.minimum;
                    node.maximum = bounds.maximum;
                    first = false;
                }
                else
                {
                    node.minimum = {std::min(node.minimum.x, bounds.minimum.x),
                                    std::min(node.minimum.y, bounds.minimum.y),
                                    std::min(node.minimum.z, bounds.minimum.z)};
                    node.maximum = {std::max(node.maximum.x, bounds.maximum.x),
                                    std::max(node.maximum.y, bounds.maximum.y),
                                    std::max(node.maximum.z, bounds.maximum.z)};
                }
            }
            else
            {
                const auto &triangle = triangles_[order_[i]];
                for (const auto value : {triangle.a, triangle.b, triangle.c})
                {
                    if (first)
                    {
                        node.minimum = node.maximum = value;
                        first = false;
                    }
                    else
                    {
                        node.minimum = {std::min(node.minimum.x, value.x),
                                        std::min(node.minimum.y, value.y),
                                        std::min(node.minimum.z, value.z)};
                        node.maximum = {std::max(node.maximum.x, value.x),
                                        std::max(node.maximum.y, value.y),
                                        std::max(node.maximum.z, value.z)};
                    }
                }
            }
        }
        const std::size_t index = nodes_.size();
        nodes_.push_back(node);
        if (count <= 8)
        {
            nodes_[index].begin = begin;
            nodes_[index].count = count;
            return;
        }
        const gizlet::Vec3 extent = node.maximum - node.minimum;
        int axis = extent.x >= extent.y && extent.x >= extent.z ? 0 : extent.y >= extent.z ? 1 : 2;
        const auto center = [&](std::size_t order)
        {
            if (!data.empty())
            {
                return data[order].center[axis];
            }
            const auto &triangle = triangles_[order];
            return (character_detail::component(character_detail::vector(triangle.a), axis) +
                    character_detail::component(character_detail::vector(triangle.b), axis) +
                    character_detail::component(character_detail::vector(triangle.c), axis)) /
                   3.0;
        };
        std::nth_element(order_.begin() + static_cast<std::ptrdiff_t>(begin),
                         order_.begin() + static_cast<std::ptrdiff_t>(begin + count / 2),
                         order_.begin() + static_cast<std::ptrdiff_t>(begin + count),
                         [&](std::size_t left, std::size_t right)
                         {
                             const auto first = center(left), second = center(right);
                             return first != second ? first < second : left < right;
                         });
        const std::size_t middle = count / 2;
        nodes_[index].left = nodes_.size();
        make_node(begin, middle, data);
        nodes_[index].right = nodes_.size();
        make_node(begin + middle, count - middle, data);
    }

    void visit(std::size_t index, character_detail::Vector minimum,
               character_detail::Vector maximum, gizlet::Vec3 begin,
               character_detail::Vector movement, float radius, float height,
               double movement_length, CapsuleContact &result, CapsuleSweepStats &stats,
               bool ignore_departing) const
    {
        ++stats.nodes;
        const auto &node = nodes_[index];
        for (int axis = 0; axis < 3; ++axis)
        {
            if (character_detail::component(maximum, axis) <
                    character_detail::component(character_detail::vector(node.minimum), axis) ||
                character_detail::component(minimum, axis) >
                    character_detail::component(character_detail::vector(node.maximum), axis))
            {
                return;
            }
        }
        if (node.count != 0)
        {
            for (std::size_t i = node.begin; i < node.begin + node.count; ++i)
            {
                ++stats.triangles;
                const auto candidate = sweep_triangle(
                    begin, movement, radius, height, triangles_[order_[i]], movement_length, stats);
                if (ignore_departing && candidate.hit && candidate.fraction == 0 &&
                    character_detail::dot(movement, character_detail::vector(candidate.normal)) >=
                        -1e-9)
                {
                    const auto &t = triangles_[order_[i]];
                    const auto closest = character_detail::segment_triangle(
                        character_detail::vector(begin) + character_detail::Vector{0, radius, 0},
                        character_detail::vector(begin) +
                            character_detail::Vector{0, height - radius, 0},
                        character_detail::vector(t.a), character_detail::vector(t.b),
                        character_detail::vector(t.c));
                    if (closest.squared >=
                        static_cast<double>(radius - 0.00001f) * (radius - 0.00001f))
                    {
                        continue;
                    }
                }
                if (candidate.hit && (!result.hit || candidate.fraction < result.fraction ||
                                      (candidate.fraction == result.fraction &&
                                       candidate.triangle < result.triangle)))
                {
                    result = candidate;
                }
            }
            return;
        }
        visit(node.left, minimum, maximum, begin, movement, radius, height, movement_length, result,
              stats, ignore_departing);
        visit(node.right, minimum, maximum, begin, movement, radius, height, movement_length,
              result, stats, ignore_departing);
    }

    static CapsuleContact sweep_triangle(gizlet::Vec3 begin, character_detail::Vector movement,
                                         float radius, float height,
                                         const CharacterTriangle &triangle, double movement_length,
                                         CapsuleSweepStats &stats)
    {
        CapsuleContact result;
        const double lower = radius, upper = height - lower;
        const auto a = character_detail::vector(triangle.a);
        const auto b = character_detail::vector(triangle.b);
        const auto c = character_detail::vector(triangle.c);
        const auto origin = character_detail::vector(begin);
        const auto distance_at = [&](double fraction)
        {
            const auto offset = movement * fraction;
            return character_detail::segment_triangle(
                origin + offset + character_detail::Vector{0, lower, 0},
                origin + offset + character_detail::Vector{0, upper, 0}, a, b, c);
        };
        auto closest = distance_at(0);
        const double radius_squared = static_cast<double>(radius) * radius;
        if (closest.squared <= radius_squared + 1e-12)
        {
            return contact(0, closest, triangle.id);
        }
        if (movement_length <= 1e-12)
        {
            return result;
        }
        double fraction = 0;
        for (int iteration = 0; iteration < 16; ++iteration)
        {
            closest = distance_at(fraction);
            const double distance = std::sqrt(std::max(0.0, closest.squared));
            const double step = (distance - radius) / movement_length;
            ++stats.advances;
            if (step <= 2e-6)
            {
                return contact(fraction, closest, triangle.id);
            }
            if (fraction + step >= 1)
            {
                return result;
            }
            fraction += step;
        }
        closest = distance_at(fraction);
        result = contact(fraction, closest, triangle.id);
        result.converged = false;
        return result;
    }

    static CapsuleContact contact(double fraction, const character_detail::Closest &closest,
                                  std::size_t triangle)
    {
        CapsuleContact result;
        result.hit = true;
        result.fraction = static_cast<float>(std::clamp(fraction, 0.0, 1.0));
        result.point = character_detail::vec3(closest.second);
        const auto normal = closest.first - closest.second;
        const double squared = character_detail::length_squared(normal);
        if (squared > 1e-18)
        {
            result.normal = character_detail::vec3(normal * (1 / std::sqrt(squared)));
        }
        else
        {
            result.normal = {0, 1, 0};
        }
        result.triangle = triangle;
        return result;
    }

    std::vector<CharacterTriangle> triangles_;
    std::vector<std::size_t> order_;
    std::vector<Node> nodes_;
    std::vector<CharacterVolume> volumes_;
    std::vector<std::size_t> volume_order_;
    std::vector<Node> volume_nodes_;
};

} // namespace energy_island

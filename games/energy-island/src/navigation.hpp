#pragma once

#include "world_geometry.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <queue>
#include <vector>

namespace energy_island
{

// 诊断路线只使用真实可走短段；网格与搜索状态为瞬态，不写入存档。
inline bool find_walking_route(const Game &game, const WorldGeometry &world, gizlet::Vec3 from,
                               std::span<const gizlet::Vec3> destinations,
                               std::vector<gizlet::Vec3> &route)
{
    route.clear();
    if (world.revision() != WorldGeometry::revision(game.state) ||
        !on_island(from.x, from.z) || destinations.empty() || destinations.size() > 33)
    {
        return false;
    }
    for (const auto point : destinations)
    {
        if (!character_detail::finite(point) || !on_island(point.x, point.z))
        {
            return false;
        }
    }
    CapsuleSweepStats stats{};
    std::vector<gizlet::Vec3> goals;
    for (const auto point : destinations)
    {
        const bool hazardous = std::any_of(hazards().begin(), hazards().end(), [&](const auto &hazard)
            { return distance_xz(point, hazard.position) <= hazard.radius + 0.28f; });
        if (!hazardous && world.safe_character(game, point, stats))
        {
            goals.push_back(point);
        }
    }
    if (goals.empty())
    {
        return false;
    }
    gizlet::Vec3 goal{};
    for (auto point : goals)
    {
        if (distance_xz(from, point) <= 3 && world.walk_segment(game, from, point, stats))
        {
            route.push_back(point);
            return true;
        }
    }
    const auto remaining_distance = [&](gizlet::Vec3 position)
    {
        float distance = std::numeric_limits<float>::infinity();
        for (const auto point : goals)
        {
            distance = std::min(distance, distance_xz(position, point));
        }
        return distance;
    };
    constexpr int kColumns = 89, kRows = 65, kCount = kColumns * kRows;
    // 网格点放在地形单元内部，避免小幅摇杆误差将转角停在陡坡边缘线上。
    constexpr float kMinimumX = -87, kMinimumZ = -63, kCell = 2;
    constexpr int kMaximumExpansions = 5000;
    struct Node
    {
        gizlet::Vec3 position{};
        float cost{std::numeric_limits<float>::infinity()};
        int parent{-1};
        bool checked{}, valid{}, closed{};
    };
    struct Pending
    {
        float estimate{};
        int index{};
        bool operator<(const Pending &other) const
        {
            return estimate > other.estimate;
        }
    };
    std::vector<Node> nodes(kCount);
    const auto prepare = [&](int index) -> bool
    {
        auto &node = nodes[static_cast<std::size_t>(index)];
        if (node.checked)
        {
            return node.valid;
        }
        node.checked = true;
        node.position = {kMinimumX + kCell * static_cast<float>(index % kColumns), 0,
                         kMinimumZ + kCell * static_cast<float>(index / kColumns)};
        if (!on_island(node.position.x, node.position.z))
        {
            return false;
        }
        node.position.y = game.ground_height(node.position.x, node.position.z);
        if (node.position.y < -0.1f)
        {
            return false;
        }
        const auto support = world.support(node.position, node.position.y, 0.3f, 0.3f);
        if (!support.hit)
        {
            return false;
        }
        node.position.y = support.height;
        for (const auto &hazard : hazards())
        {
            if (distance_xz(node.position, hazard.position) <= hazard.radius + 0.28f)
            {
                return false;
            }
        }
        node.valid = world.safe_character(game, node.position, stats);
        return node.valid;
    };
    std::priority_queue<Pending> pending;
    const int column = static_cast<int>(std::lround((from.x - kMinimumX) / kCell));
    const int row = static_cast<int>(std::lround((from.z - kMinimumZ) / kCell));
    for (int dz = -1; dz <= 1; ++dz)
    {
        for (int dx = -1; dx <= 1; ++dx)
        {
            const int x = column + dx, z = row + dz;
            if (x < 0 || x >= kColumns || z < 0 || z >= kRows)
            {
                continue;
            }
            const int index = z * kColumns + x;
            if (!prepare(index))
            {
                continue;
            }
            auto point = nodes[index].position;
            if (distance_xz(from, point) > 3 || !world.walk_segment(game, from, point, stats))
            {
                continue;
            }
            nodes[index].position = point;
            nodes[index].cost = distance_xz(from, point);
            pending.push({nodes[index].cost + remaining_distance(point), index});
        }
    }
    int end = -1;
    for (int expanded = 0; !pending.empty() && expanded < kMaximumExpansions;)
    {
        const int index = pending.top().index;
        pending.pop();
        auto &node = nodes[index];
        if (node.closed)
        {
            continue;
        }
        node.closed = true;
        ++expanded;
        for (auto point : goals)
        {
            if (distance_xz(node.position, point) <= 3 &&
                world.walk_segment(game, node.position, point, stats))
            {
                goal = point;
                end = index;
                break;
            }
        }
        if (end >= 0)
        {
            break;
        }
        const int x = index % kColumns, z = index / kColumns;
        for (int dz = -1; dz <= 1; ++dz)
        {
            for (int dx = -1; dx <= 1; ++dx)
            {
                if (dx == 0 && dz == 0)
                {
                    continue;
                }
                const int next_x = x + dx, next_z = z + dz;
                if (next_x < 0 || next_x >= kColumns || next_z < 0 || next_z >= kRows)
                {
                    continue;
                }
                const int next = next_z * kColumns + next_x;
                if (!prepare(next) || nodes[next].closed)
                {
                    continue;
                }
                auto point = nodes[next].position;
                const float cost = node.cost + distance_xz(node.position, point);
                if (cost >= nodes[next].cost)
                {
                    continue;
                }
                if (!world.walk_segment(game, node.position, point, stats))
                {
                    continue;
                }
                nodes[next].position = point;
                nodes[next].cost = cost;
                nodes[next].parent = index;
                pending.push({cost + remaining_distance(point), next});
            }
        }
    }
    if (end < 0)
    {
        return false;
    }
    route.push_back(goal);
    for (int index = end; index >= 0; index = nodes[index].parent)
    {
        route.push_back(nodes[index].position);
    }
    std::reverse(route.begin(), route.end());
    return true;
}

inline bool find_walking_route(const Game &game, const WorldGeometry &world, gizlet::Vec3 from,
                               gizlet::Vec3 destination, std::vector<gizlet::Vec3> &route)
{
    return find_walking_route(game, world, from,
                              std::span<const gizlet::Vec3>{&destination, 1}, route);
}

} // namespace energy_island

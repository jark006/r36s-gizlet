#pragma once

#include "world_geometry.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <limits>
#include <queue>
#include <vector>

namespace energy_island
{

enum class WalkingRouteStatus
{
    Searching,
    Found,
    Failed
};

// 诊断路线只使用真实可走短段；候选、节点及边检查都可分帧恢复，不写入存档。
class WalkingRouteSearch
{
  public:
    void begin(const Game &game, const WorldGeometry &world, gizlet::Vec3 from,
               std::span<const gizlet::Vec3> destinations)
    {
        reset(game, world, from);
        if (status_ == WalkingRouteStatus::Failed || destinations.empty() || destinations.size() > 33)
        {
            status_ = WalkingRouteStatus::Failed;
            return;
        }
        for (const auto point : destinations)
        {
            if (!character_detail::finite(point) || !on_island(point.x, point.z))
            {
                status_ = WalkingRouteStatus::Failed;
                return;
            }
        }
        destinations_.assign(destinations.begin(), destinations.end());
    }

    void begin(const Game &game, const WorldGeometry &world, gizlet::Vec3 from, Target target)
    {
        reset(game, world, from);
        target_ = target;
        target_mode_ = true;
    }

    bool current(const Game &game, const WorldGeometry &world) const
    {
        return world_ == &world && revision_ == world.revision() &&
               revision_ == WorldGeometry::revision(game.state) &&
               epoch_ == game.presentation_epoch() &&
               gizlet::length(game.state.player - owner_position_) <= 0.00001f;
    }

    WalkingRouteStatus advance(const Game &game, const WorldGeometry &world,
                               std::size_t maximum_checks = 4,
                               std::chrono::microseconds time_budget = std::chrono::microseconds{2000})
    {
        checks_last_step_ = 0;
        if (status_ == WalkingRouteStatus::Failed)
        {
            return status_;
        }
        if (!current(game, world))
        {
            fail();
            return status_;
        }
        if (status_ == WalkingRouteStatus::Found)
        {
            return status_;
        }
        const auto began = std::chrono::steady_clock::now();
        CapsuleSweepStats stats{};
        // 时限为软预算，单个真实几何检查不可中断；另限廉价循环以免失效队列独占一帧。
        for (int work = 0; work < 128 && checks_last_step_ < maximum_checks &&
                           std::chrono::duration_cast<std::chrono::microseconds>(
                               std::chrono::steady_clock::now() - began) < time_budget &&
                           status_ == WalkingRouteStatus::Searching; ++work)
        {
            if (phase_ == Phase::Goals)
            {
                const std::size_t count = target_mode_ ? 33 : destinations_.size();
                if (cursor_ == count)
                {
                    if (goals_.empty())
                    {
                        fail();
                    }
                    else
                    {
                        phase_ = Phase::Direct;
                        cursor_ = 0;
                    }
                    continue;
                }
                ++checks_last_step_;
                gizlet::Vec3 point;
                const bool valid = target_mode_
                    ? game.interaction_position(target_, static_cast<int>(cursor_), point)
                    : (point = destinations_[cursor_], true);
                ++cursor_;
                if (valid && !hazardous(point) && world.safe_character(game, point, stats))
                {
                    goals_.push_back(point);
                }
            }
            else if (phase_ == Phase::Direct)
            {
                if (cursor_ == goals_.size())
                {
                    phase_ = Phase::Seeds;
                    cursor_ = 0;
                    continue;
                }
                auto point = goals_[cursor_++];
                if (distance_xz(from_, point) <= 3)
                {
                    ++checks_last_step_;
                    if (world.walk_segment(game, from_, point, stats))
                    {
                        route_.push_back(point);
                        status_ = WalkingRouteStatus::Found;
                    }
                }
            }
            else if (phase_ == Phase::Seeds || phase_ == Phase::Neighbors)
            {
                if (cursor_ == 9)
                {
                    phase_ = Phase::Pop;
                    continue;
                }
                const bool seed = phase_ == Phase::Seeds;
                const int origin_x = seed ? static_cast<int>(std::lround((from_.x-kMinimumX)/kCell))
                                          : active_ % kColumns;
                const int origin_z = seed ? static_cast<int>(std::lround((from_.z-kMinimumZ)/kCell))
                                          : active_ / kColumns;
                const int dx = static_cast<int>(cursor_ % 3) - 1;
                const int dz = static_cast<int>(cursor_ / 3) - 1;
                const int x = origin_x + dx, z = origin_z + dz;
                if ((!seed && dx == 0 && dz == 0) || x < 0 || x >= kColumns || z < 0 || z >= kRows)
                {
                    ++cursor_;
                    continue;
                }
                const int index = z * kColumns + x;
                auto &node = nodes_[index];
                if (!node.checked)
                {
                    ++checks_last_step_;
                    prepare(game, world, index, stats);
                    // 边检查留给下次循环，使节点准备也纳入单帧预算。
                    continue;
                }
                if (!node.valid || node.closed)
                {
                    ++cursor_;
                    continue;
                }
                const auto origin = seed ? from_ : nodes_[active_].position;
                auto point = node.position;
                const float distance = distance_xz(origin, point);
                const float cost = seed ? distance : nodes_[active_].cost + distance;
                if ((seed && distance > 3) || cost >= node.cost)
                {
                    ++cursor_;
                    continue;
                }
                ++checks_last_step_;
                ++cursor_;
                if (world.walk_segment(game, origin, point, stats))
                {
                    node.position = point;
                    node.cost = cost;
                    node.parent = seed ? -1 : active_;
                    pending_.push({cost + remaining_distance(point), index});
                }
            }
            else if (phase_ == Phase::Pop)
            {
                if (pending_.empty() || expansions_ == kMaximumExpansions)
                {
                    fail();
                    continue;
                }
                active_ = pending_.top().index;
                pending_.pop();
                auto &node = nodes_[active_];
                if (node.closed)
                {
                    continue;
                }
                node.closed = true;
                ++expansions_;
                phase_ = Phase::EndGoals;
                cursor_ = 0;
            }
            else if (phase_ == Phase::EndGoals)
            {
                if (cursor_ == goals_.size())
                {
                    phase_ = Phase::Neighbors;
                    cursor_ = 0;
                    continue;
                }
                auto point = goals_[cursor_++];
                if (distance_xz(nodes_[active_].position, point) <= 3)
                {
                    ++checks_last_step_;
                    if (world.walk_segment(game, nodes_[active_].position, point, stats))
                    {
                        route_.push_back(point);
                        for (int index = active_; index >= 0; index = nodes_[index].parent)
                        {
                            route_.push_back(nodes_[index].position);
                        }
                        std::reverse(route_.begin(), route_.end());
                        status_ = WalkingRouteStatus::Found;
                    }
                }
            }
        }
        return status_;
    }

    WalkingRouteStatus status() const
    {
        return status_;
    }
    const std::vector<gizlet::Vec3> &route() const
    {
        return route_;
    }
    std::size_t checks_last_step() const
    {
        return checks_last_step_;
    }
    int expansions() const
    {
        return expansions_;
    }

  private:
    constexpr static int kColumns = 89, kRows = 65, kCount = kColumns * kRows;
    // 网格点位于地形单元内部，避免转角落在陡坡边缘线上。
    constexpr static float kMinimumX = -87, kMinimumZ = -63, kCell = 2;
    constexpr static int kMaximumExpansions = 5000;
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
    enum class Phase
    {
        Goals,
        Direct,
        Seeds,
        Pop,
        EndGoals,
        Neighbors
    };

    void reset(const Game &game, const WorldGeometry &world, gizlet::Vec3 from)
    {
        world_ = &world;
        revision_ = world.revision();
        epoch_ = game.presentation_epoch();
        owner_position_ = game.state.player;
        from_ = from;
        destinations_.clear();
        goals_.clear();
        route_.clear();
        nodes_.assign(kCount, Node{});
        pending_ = {};
        phase_ = Phase::Goals;
        cursor_ = 0;
        expansions_ = 0;
        checks_last_step_ = 0;
        active_ = -1;
        target_mode_ = false;
        status_ = character_detail::finite(from) && on_island(from.x, from.z) &&
                          revision_ == WorldGeometry::revision(game.state)
                      ? WalkingRouteStatus::Searching : WalkingRouteStatus::Failed;
    }
    void fail()
    {
        route_.clear();
        status_ = WalkingRouteStatus::Failed;
    }
    static bool hazardous(gizlet::Vec3 point)
    {
        return std::any_of(hazards().begin(), hazards().end(), [&](const auto &hazard)
            { return distance_xz(point, hazard.position) <= hazard.radius + 0.28f; });
    }
    float remaining_distance(gizlet::Vec3 position) const
    {
        float distance = std::numeric_limits<float>::infinity();
        for (const auto point : goals_)
        {
            distance = std::min(distance, distance_xz(position, point));
        }
        return distance;
    }
    void prepare(const Game &game, const WorldGeometry &world, int index, CapsuleSweepStats &stats)
    {
        auto &node = nodes_[index];
        node.checked = true;
        node.position = {kMinimumX + kCell * static_cast<float>(index % kColumns), 0,
                         kMinimumZ + kCell * static_cast<float>(index / kColumns)};
        if (!on_island(node.position.x, node.position.z))
        {
            return;
        }
        node.position.y = game.ground_height(node.position.x, node.position.z);
        if (node.position.y < -0.1f)
        {
            return;
        }
        const auto support = world.support(node.position, node.position.y, 0.3f, 0.3f);
        if (!support.hit)
        {
            return;
        }
        node.position.y = support.height;
        node.valid = !hazardous(node.position) && world.safe_character(game, node.position, stats);
    }

    const WorldGeometry *world_{};
    int revision_{-1}, active_{-1}, expansions_{};
    std::uint64_t epoch_{};
    gizlet::Vec3 from_{}, owner_position_{};
    Target target_{};
    bool target_mode_{};
    WalkingRouteStatus status_{WalkingRouteStatus::Failed};
    Phase phase_{Phase::Goals};
    std::size_t cursor_{}, checks_last_step_{};
    std::vector<gizlet::Vec3> destinations_, goals_, route_;
    std::vector<Node> nodes_;
    std::priority_queue<Pending> pending_;
};

// 同步入口仅用于CPU工具；游戏诊断Replay按advance的有界预算逐帧推进。
inline bool find_walking_route(const Game &game, const WorldGeometry &world, gizlet::Vec3 from,
                               std::span<const gizlet::Vec3> destinations,
                               std::vector<gizlet::Vec3> &route)
{
    WalkingRouteSearch search;
    search.begin(game, world, from, destinations);
    while (search.status() == WalkingRouteStatus::Searching)
    {
        search.advance(game, world, 256, std::chrono::microseconds::max());
    }
    route = search.route();
    return search.status() == WalkingRouteStatus::Found;
}

inline bool find_walking_route(const Game &game, const WorldGeometry &world, gizlet::Vec3 from,
                               gizlet::Vec3 destination, std::vector<gizlet::Vec3> &route)
{
    return find_walking_route(game, world, from,
                              std::span<const gizlet::Vec3>{&destination, 1}, route);
}

} // namespace energy_island

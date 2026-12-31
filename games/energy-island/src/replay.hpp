#pragma once

#include "navigation.hpp"
#include <chrono>

namespace energy_island
{

class Replay
{
  public:
    gizlet::Input next(Game &game)
    {
        gizlet::Input input;
        game.panel = Panel::None;
        if (game.placement_blocked())
        {
            return input;
        }
        const int revision = WorldGeometry::revision(game.state);
        if (revision != navigation_revision_)
        {
            navigation_revision_ = revision;
            waypoint_key_ = -999;
            excluded_nodes_.assign(nodes().size(), false);
        }
        // 代表性路线实际经过草甸，发现仍由Game移动触发，不直接改写地点事实。
        if (stage_ >= 2 && !game.state.places[1].discovered)
        {
            navigate(game, {TargetKind::Place, 1}, 7001, input);
            return input;
        }
        if (stage_ < 6)
        {
            const int place = stage_ < 2 ? 0 : stage_;
            const bool finished = stage_ == 0   ? game.state.shelter
                                  : stage_ == 1 ? game.state.press
                                                : game.state.places[place].repaired;
            if (finished)
            {
                ++stage_;
                waypoint_key_ = -999;
                return input;
            }
            Inventory cost = stage_ == 0   ? Inventory{6, 4, 0, 0, 0}
                             : stage_ == 1 ? Inventory{0, 4, 0, 2, 2}
                                           : places()[place].cost;
            const int braces = std::max(0, cost[3] - game.state.inventory[3]);
            const int wires = std::max(0, cost[4] - game.state.inventory[4]);
            const int batch = game.crafted_quantity();
            cost[0] += ((braces + batch - 1) / batch) * 2;
            cost[1] += (braces + batch - 1) / batch;
            cost[2] += ((wires + batch - 1) / batch) * 2;
            for (int item = 0; item < 3; ++item)
            {
                if (game.state.inventory[item] >= cost[item])
                {
                    continue;
                }
                int best = -1;
                float distance = 10000;
                for (std::size_t i = 0; i < nodes().size(); ++i)
                {
                    if (static_cast<int>(nodes()[i].item) != item ||
                        game.state.node_progress[i] < 90 || excluded_nodes_[i])
                    {
                        continue;
                    }
                    const float d = distance_xz(game.state.player, nodes()[i].position) +
                                    (nodes()[i].bootstrap ? 8 : 0);
                    if (d < distance &&
                        game.ground_height(nodes()[i].position.x, nodes()[i].position.z) > 0)
                    {
                        best = static_cast<int>(i);
                        distance = d;
                    }
                }
                if (best >= 0)
                {
                    if (navigate(game, {TargetKind::Node, best}, 100 + best, input))
                    {
                        input.held_mask = gizlet::button_bit(gizlet::Button::A);
                        if (game.collect_progress == 0)
                        {
                            input.pressed_mask = input.held_mask;
                        }
                    }
                    else if (navigation_failed_)
                    {
                        excluded_nodes_[best] = true;
                        waypoint_key_ = -999;
                    }
                }
                return input;
            }
            if (braces > 0 || wires > 0)
            {
                if (navigate(game, {TargetKind::Place, 0}, 0, input))
                {
                    game.perform({CommandType::Craft, braces > 0 ? 0 : 1});
                }
                return input;
            }
            if (navigate(game, {TargetKind::Place, place}, place, input))
            {
                game.perform({stage_ == 0   ? CommandType::Shelter
                              : stage_ == 1 ? CommandType::Press
                                            : CommandType::Repair,
                              place});
            }
        }
        else if (stage_ < 10)
        {
            const int record = stage_ - 6;
            if ((game.state.read_records & (1u << record)) != 0)
            {
                ++stage_;
                waypoint_key_ = -999;
            }
            else if (navigate(game, {TargetKind::Record, record}, 500 + record, input))
            {
                game.perform({CommandType::ReadRecord, record});
            }
        }
        else
        {
            if (navigate(game, {TargetKind::Place, 5}, 5, input))
            {
                game.perform({CommandType::Ending, 0});
                complete_ = game.state.ending_seen;
            }
        }
        return input;
    }
    bool complete() const
    {
        return complete_;
    }
    gizlet::Vec3 next_waypoint() const
    {
        return cursor_ < route_.size() ? route_[cursor_] : gizlet::Vec3{};
    }
    bool navigation_failed() const
    {
        return navigation_failed_;
    }
    double navigation_us_peak() const
    {
        return navigation_us_peak_;
    }

  private:
    bool navigate(const Game &game, Target target, int key, gizlet::Input &input)
    {
        if (waypoint_key_ != key)
        {
            waypoint_key_ = key;
            navigation_failed_ = false;
            route_.clear();
            cursor_ = 0;
            const auto destinations = game.interaction_positions(target);
            if (destinations.empty())
            {
                navigation_failed_ = true;
                return false;
            }
            const auto *world = game.world_geometry();
            if (world != nullptr)
            {
                const auto began = std::chrono::steady_clock::now();
                const bool found = find_walking_route(game, *world, game.state.player, destinations, route_);
                navigation_us_peak_ = std::max(navigation_us_peak_,
                    std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now()-began).count());
                if (!found)
                {
                    navigation_failed_ = true;
                    return false;
                }
            }
            else
            {
                route_.push_back(destinations.front());
            }
        }
        if (navigation_failed_ || route_.empty())
        {
            return false;
        }
        while (cursor_ + 1 < route_.size() &&
               distance_xz(game.state.player, route_[cursor_]) < 0.10f)
        {
            ++cursor_;
        }
        const auto point = route_[cursor_];
        const float dx = point.x - game.state.player.x, dz = point.z - game.state.player.z;
        const float distance = std::hypot(dx, dz);
        if (cursor_ + 1 == route_.size() && distance < 0.10f)
        {
            return game.can_interact(target) &&
                   (target.kind != TargetKind::Node ||
                    (game.target.kind == target.kind && game.target.index == target.index));
        }
        if (distance <= 0.00001f)
        {
            return false;
        }
        const float yaw = game.state.camera_yaw;
        // 近站位用步行缩短最后一步，避免固定模拟步长在目标两侧反复越过。
        const float amount = std::min(1.0f, distance / 0.16f);
        input.move_x = amount * (dx * std::cos(yaw) - dz * std::sin(yaw)) / distance;
        input.move_y = amount * (dx * std::sin(yaw) + dz * std::cos(yaw)) / distance;
        if (distance > 0.6f)
        {
            input.held_mask = gizlet::button_bit(gizlet::Button::B);
        }
        return false;
    }
    int stage_{}, waypoint_key_{-999}, navigation_revision_{-1};
    std::size_t cursor_{};
    std::vector<gizlet::Vec3> route_;
    std::vector<bool> excluded_nodes_;
    bool navigation_failed_{}, complete_{};
    double navigation_us_peak_{};
};

} // namespace energy_island

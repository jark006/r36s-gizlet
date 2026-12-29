#pragma once

#include "gizlet/math3d.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <optional>
#include <span>

namespace energy_island
{

struct HudPoint
{
    float x{}, y{};
};

struct HudRect
{
    float x{}, y{}, width{}, height{};
};

struct HudLayout
{
    HudRect goal, summary, companion;
};

// 与55度实际镜头、离屏目标及640×480画布使用同一投影，方屏黑边不参与。
inline std::optional<HudPoint> project_to_canvas(gizlet::Vec3 point, gizlet::Vec3 eye,
                                                 gizlet::Vec3 shoulder, int render_width,
                                                 int render_height)
{
    if (render_width <= 0 || render_height <= 0)
    {
        return std::nullopt;
    }
    const auto forward = gizlet::normalized(shoulder - eye);
    const auto right = gizlet::normalized(gizlet::cross(forward, {0, 1, 0}));
    const auto up = gizlet::cross(right, forward);
    const auto offset = point - eye;
    const auto dot = [](gizlet::Vec3 a, gizlet::Vec3 b)
    { return a.x * b.x + a.y * b.y + a.z * b.z; };
    const float depth = dot(offset, forward);
    if (!std::isfinite(depth) || depth <= 0.01f || gizlet::length(right) < 0.5f)
    {
        return std::nullopt;
    }
    constexpr float tangent = 0.52056705f; // tan(55° / 2)
    const float aspect = static_cast<float>(render_width) / static_cast<float>(render_height);
    const HudPoint result{320 + 320 * dot(offset, right) / (depth * tangent * aspect),
                          240 - 240 * dot(offset, up) / (depth * tangent)};
    if (!std::isfinite(result.x) || !std::isfinite(result.y) || result.x < 0 || result.x > 640 ||
        result.y < 0 || result.y > 480)
    {
        return std::nullopt;
    }
    return result;
}

inline float hud_overlap(HudRect first, HudRect second)
{
    return std::max(0.0f, std::min(first.x + first.width, second.x + second.width) -
                              std::max(first.x, second.x)) *
           std::max(0.0f, std::min(first.y + first.height, second.y + second.height) -
                              std::max(first.y, second.y));
}

inline HudLayout choose_hud_layout(std::span<const HudRect> landmarks, float companion_height,
                                   bool important_notice)
{
    // 固定候选位置避免随灯的脉动改变布局；无空位时保留文案并选择最少遮挡的位置。
    const auto choose = [&](float width, float height, std::span<const HudPoint> candidates,
                            std::span<const HudRect> occupied)
    {
        HudRect best{};
        float best_score = std::numeric_limits<float>::max();
        for (std::size_t i = 0; i < candidates.size(); ++i)
        {
            const HudRect candidate{candidates[i].x, candidates[i].y, width, height};
            if (candidate.y + height > 378)
            {
                continue;
            }
            float score = static_cast<float>(i);
            for (const auto zone : landmarks)
            {
                score += hud_overlap(candidate, zone) * 1000;
            }
            for (const auto zone : occupied)
            {
                score += hud_overlap(candidate, zone) * 10000;
            }
            if (important_notice)
            {
                score += hud_overlap(candidate, {82, 274, 476, 104}) * 10000;
            }
            if (score < best_score)
            {
                best_score = score;
                best = candidate;
            }
        }
        return best;
    };
    constexpr std::array goal_positions{HudPoint{18, 16},   HudPoint{18, 108},  HudPoint{18, 196},
                                        HudPoint{308, 16},  HudPoint{308, 108}, HudPoint{308, 196},
                                        HudPoint{308, 292}, HudPoint{18, 292},  HudPoint{18, 84},
                                        HudPoint{308, 84}};
    constexpr std::array summary_positions{HudPoint{402, 16},  HudPoint{402, 88},
                                           HudPoint{18, 16},   HudPoint{18, 88},
                                           HudPoint{402, 196}, HudPoint{18, 196}};
    constexpr std::array companion_positions{
        HudPoint{18, 108},  HudPoint{380, 108}, HudPoint{18, 196}, HudPoint{380, 196},
        HudPoint{18, 84},   HudPoint{380, 84},  HudPoint{390, 84}, HudPoint{8, 84},
        HudPoint{390, 196}, HudPoint{8, 196}};
    HudLayout layout;
    layout.goal = choose(314, 64, goal_positions, {});
    layout.summary = choose(220, 38, summary_positions, std::array{layout.goal});
    if (companion_height > 0)
    {
        layout.companion = choose(242, companion_height, companion_positions,
                                  std::array{layout.goal, layout.summary});
    }
    return layout;
}

} // namespace energy_island

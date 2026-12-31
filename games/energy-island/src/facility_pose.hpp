#pragma once

#include "game.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <string>

namespace energy_island
{

// 单个模拟步只保存绘制时相，避免复制权威State或建立第二套设施事实。
struct FacilityPhase
{
    float seconds{};
    float wind_start{};
    std::array<bool, kPlaceCount> repaired{};
    std::array<float, kPlaceCount> elapsed{};
};

inline FacilityPhase facility_phase(const Game &game)
{
    FacilityPhase phase;
    phase.seconds = game.state.game_seconds;
    phase.wind_start = game.repair_place == 3 && game.repair_feedback_pending()
                           ? phase.seconds
                           : game.repair_start_seconds();
    for (int i = 0; i < kPlaceCount; ++i)
    {
        phase.repaired[i] = game.state.places[i].repaired;
        phase.elapsed[i] = game.repair_place != i ? 1.2f
                           : game.repair_feedback_pending()
                               ? 0
                               : std::clamp(1.2f - game.repair_flash, 0.0f, 1.2f);
    }
    return phase;
}

inline FacilityPhase interpolate_phase(const FacilityPhase &begin, const FacilityPhase &end,
                                       float t)
{
    FacilityPhase result = begin;
    result.seconds = std::lerp(begin.seconds, end.seconds, t);
    for (int i = 0; i < kPlaceCount; ++i)
    {
        result.elapsed[i] = std::lerp(begin.elapsed[i], end.elapsed[i], t);
    }
    return result;
}

// 永久修复在确认时成立；只有本次待反馈的机械件延后归位。
inline float facility_restore_progress(const FacilityPhase &phase, int index)
{
    if (index < 0 || index >= kPlaceCount || !phase.repaired[index])
    {
        return 0;
    }
    const float value = std::clamp(phase.elapsed[index] / 1.2f, 0.0f, 1.0f);
    return value * value * (3 - 2 * value);
}

inline float facility_rotor_angle(const FacilityPhase &phase, int index)
{
    if (index < 0 || index >= kPlaceCount || !phase.repaired[index])
    {
        return -0.45f;
    }
    const float progress = facility_restore_progress(phase, index);
    const float time = phase.seconds;
    if (index == 3)
    {
        constexpr float kTurn = 2 * std::numbers::pi_v<float>;
        const float normal = std::remainder(time * 0.21f, kTurn);
        const float offset = std::remainder(-0.45f - phase.wind_start * 0.21f, kTurn);
        return normal + (1 - progress) * offset;
    }
    return std::lerp(-0.45f, std::sin(time * 0.3f) * 0.12f, progress);
}

inline float facility_restore_progress(const Game &game, int index)
{
    return facility_restore_progress(facility_phase(game), index);
}

inline float facility_rotor_angle(const Game &game, int index)
{
    return facility_rotor_angle(facility_phase(game), index);
}

inline gizlet::Vec3 transformed_point(const gizlet::Mat4 &matrix, gizlet::Vec3 point)
{
    using gizlet::Vec3;
    const auto &m = matrix.m;
    return {m[0] * point.x + m[4] * point.y + m[8] * point.z + m[12],
            m[1] * point.x + m[5] * point.y + m[9] * point.z + m[13],
            m[2] * point.x + m[6] * point.y + m[10] * point.z + m[14]};
}

// 设施没有非均匀缩放；查询使用同一刚体变换的逆，不重建动态网格。
inline gizlet::Vec3 inverse_rigid_point(const gizlet::Mat4 &matrix, gizlet::Vec3 point)
{
    using gizlet::Vec3;
    const auto &m = matrix.m;
    point = point - Vec3{m[12], m[13], m[14]};
    return {m[0] * point.x + m[1] * point.y + m[2] * point.z,
            m[4] * point.x + m[5] * point.y + m[6] * point.z,
            m[8] * point.x + m[9] * point.y + m[10] * point.z};
}

inline gizlet::Mat4 facility_part_transform(const Game &game, const FacilityPhase &phase, int place,
                                            const std::string &part)
{
    using gizlet::Vec3;
    if (place < 0 || place >= kPlaceCount)
    {
        return gizlet::Mat4::identity();
    }
    Vec3 p = places()[place].position;
    p.y = game.ground_height(p.x, p.z);
    if (place < 2)
    {
        return gizlet::Mat4::translation(p + Vec3{3.3f, 0, -1.8f}) *
               gizlet::Mat4::rotation_y(std::numbers::pi_v<float>);
    }
    const auto root = gizlet::Mat4::translation(p);
    if (part == "rotor")
    {
        const Vec3 pivot = place == 3   ? Vec3{0, 4.6f, -0.25f}
                           : place == 2 ? Vec3{0, 2.1f, 1.1f}
                                        : Vec3{0, 3, 0};
        const float angle = facility_rotor_angle(phase, place);
        const auto rotation = place == 3   ? gizlet::Mat4::rotation_z(angle)
                              : place == 2 ? gizlet::Mat4::rotation_x(angle)
                                           : gizlet::Mat4::rotation_y(angle);
        return root * gizlet::Mat4::translation(pivot) * rotation *
               gizlet::Mat4::translation(pivot * -1);
    }
    if (part == "gate")
    {
        return root * gizlet::Mat4::translation({0, facility_restore_progress(phase, place), 0});
    }
    return root;
}

inline gizlet::Mat4 facility_part_transform(const Game &game, int place, const std::string &part)
{
    return facility_part_transform(game, facility_phase(game), place, part);
}

inline gizlet::Vec3 transformed_direction(const gizlet::Mat4 &matrix, gizlet::Vec3 direction)
{
    return transformed_point(matrix, direction) - transformed_point(matrix, {});
}

} // namespace energy_island

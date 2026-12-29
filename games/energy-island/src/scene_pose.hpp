#pragma once

#include "game.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace energy_island
{

struct CharacterPose
{
    float left_arm{}, right_arm{}, left_leg{}, right_leg{}, robot_swing{};
};

// 分件仍围绕既有肩／髋轴旋转，权重只影响姿势，不移动角色或碰撞。
inline CharacterPose character_pose(const Game &game)
{
    const auto &motion = game.motion;
    const float amplitude = std::lerp(0.35f, 0.61f, motion.sprint);
    const float swing = std::sin(game.walk_phase) * amplitude * motion.gait;
    const float working = -0.8f + std::sin(motion.tool_phase) * 0.25f;
    const float arm_rest = std::lerp(0.0f, -0.55f, motion.jump);
    const float left_arm = std::lerp(swing * (1 - motion.jump), working, motion.tool);
    const float right_arm = std::lerp(-swing * (1 - motion.jump), working, motion.tool);
    const float tuck = -0.32f * motion.jump - 0.16f * motion.landing;
    return {left_arm + arm_rest, right_arm + arm_rest, -swing * (1 - motion.jump) + tuck,
            swing * (1 - motion.jump) + tuck, std::sin(game.walk_phase) * 0.30f * motion.gait};
}

// 永久修复在确认时成立；只有本次待反馈的机械件延后归位。
inline float facility_restore_progress(const Game &game, int index)
{
    if (index < 0 || index >= kPlaceCount || !game.state.places[index].repaired)
    {
        return 0;
    }
    if (game.repair_place != index)
    {
        return 1;
    }
    if (game.repair_feedback_pending())
    {
        return 0;
    }
    const float value = std::clamp(1 - game.repair_flash / 1.2f, 0.0f, 1.0f);
    return value * value * (3 - 2 * value);
}

inline float facility_rotor_angle(const Game &game, int index)
{
    if (index < 0 || index >= kPlaceCount || !game.state.places[index].repaired)
    {
        return -0.45f;
    }
    const float progress = facility_restore_progress(game, index);
    const float time = game.state.game_seconds;
    if (index == 3)
    {
        constexpr float kTurn = 2 * std::numbers::pi_v<float>;
        const float normal = std::remainder(time * 0.21f, kTurn);
        const float elapsed = std::clamp(1.2f - game.repair_flash, 0.0f, 1.2f);
        const float start = game.repair_feedback_pending() ? time : time - elapsed;
        const float offset = std::remainder(-0.45f - start * 0.21f, kTurn);
        return normal + (1 - progress) * offset;
    }
    return std::lerp(-0.45f, std::sin(time * 0.3f) * 0.12f, progress);
}

} // namespace energy_island

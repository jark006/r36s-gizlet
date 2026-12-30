#pragma once

#include "game.hpp"
#include "facility_pose.hpp"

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

} // namespace energy_island

#pragma once

#include "gizlet/input.hpp"
#include "gizlet/math3d.hpp"
#include "gizlet/menu.hpp"

#include <array>
#include <cstdint>

namespace sdk_demo {

struct Particle {
    float x{};
    float y{};
    float z{};
    float vx{};
    float vy{};
    float vz{};
    float life{};
    float max_life{1.0f};
    float r{};
    float g{};
    float b{};
};

struct GameEvents {
    bool collected{};
    bool finished{};
    bool victory{};
};

class Game {
public:
    static constexpr int kGoal = 5;
    static constexpr float kTimeLimit = 60.0f;
    static constexpr float kPlayerBoundX = 2.6f;
    static constexpr float kPlayerBoundZ = 1.7f;

    explicit Game(int best_score = 0);

    void start_round();
    GameEvents update(const gizlet::Input &input, float delta, bool autoplay);
    void update_ambient(float delta);
    void set_over(bool victory);
    void spawn_burst(gizlet::Vec3 position, float r, float g, float b);
    void update_particles(float delta);

    gizlet::GameScreen screen{gizlet::GameScreen::Title};
    std::array<Particle, 48> particles{};
    int particle_count{};
    int score{};
    int best{};
    bool victory{};
    float time{};
    float play_time{};
    float time_left{kTimeLimit};
    float spin{};
    gizlet::Vec3 player{};
    gizlet::Vec3 target{};
    std::uint32_t rng{1};

private:
    float next_random();
    void spawn_target();
};

bool game_self_test();

} // namespace sdk_demo

#include "game.hpp"

#include "gizlet/save.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <unistd.h>

namespace sdk_demo {
namespace {

constexpr float kMoveSpeed = 3.4f;
constexpr float kCollectRadius = 0.95f;

} // namespace

Game::Game(int best_score)
    : best(best_score)
{
    rng = 0x51f15e1du;
    player = {0.0f, 0.0f, 1.2f};
    target = {1.6f, 0.0f, -1.1f};
}

float Game::next_random()
{
    rng = rng * 1664525u + 1013904223u;
    return static_cast<float>((rng >> 8) & 0xffffu) / 65535.0f;
}

void Game::start_round()
{
    screen = gizlet::GameScreen::Play;
    score = 0;
    victory = false;
    play_time = 0.0f;
    time_left = kTimeLimit;
    player = {0.0f, 0.0f, 1.2f};
    particle_count = 0;
    spin = 0.0f;
    rng = 0x51f15e1du + static_cast<std::uint32_t>(best) * 17u;
    spawn_target();
}

void Game::set_over(bool won)
{
    screen = gizlet::GameScreen::Over;
    victory = won;
    best = std::max(best, score);
}

void Game::spawn_target()
{
    for (int attempt = 0; attempt < 16; ++attempt) {
        const float x = (next_random() * 2.0f - 1.0f) * kPlayerBoundX;
        const float z = (next_random() * 2.0f - 1.0f) * kPlayerBoundZ;
        const float dx = x - player.x;
        const float dz = z - player.z;
        if (dx * dx + dz * dz > 1.6f * 1.6f) {
            target = {x, 0.0f, z};
            return;
        }
    }
    target = {-kPlayerBoundX, 0.0f, -kPlayerBoundZ};
}

void Game::spawn_burst(gizlet::Vec3 position, float r, float g, float b)
{
    for (int i = 0; i < 12 && particle_count < static_cast<int>(particles.size()); ++i) {
        const float angle = next_random() * 6.2831853f;
        const float speed = 1.2f + next_random() * 2.4f;
        Particle &particle = particles[static_cast<std::size_t>(particle_count++)];
        particle = Particle{
            position.x,
            0.55f,
            position.z,
            std::cos(angle) * speed,
            1.4f + next_random() * 2.0f,
            std::sin(angle) * speed,
            0.55f + next_random() * 0.35f,
            0.55f + next_random() * 0.35f,
            r,
            g,
            b,
        };
    }
}

void Game::update_particles(float delta)
{
    for (int i = 0; i < particle_count;) {
        Particle &particle = particles[static_cast<std::size_t>(i)];
        particle.life -= delta;
        particle.x += particle.vx * delta;
        particle.y += particle.vy * delta;
        particle.z += particle.vz * delta;
        particle.vy -= 4.5f * delta;
        if (particle.life <= 0.0f) {
            particles[static_cast<std::size_t>(i)] =
                particles[static_cast<std::size_t>(--particle_count)];
            continue;
        }
        ++i;
    }
}

void Game::update_ambient(float delta)
{
    time += delta;
    spin += delta * 0.9f;
    update_particles(delta);
}

GameEvents Game::update(const gizlet::Input &input, float delta, bool autoplay)
{
    GameEvents events{};
    update_ambient(delta);
    if (screen != gizlet::GameScreen::Play) {
        return events;
    }
    play_time += delta;
    time_left = std::max(0.0f, kTimeLimit - play_time);

    float move_x = input.move_x;
    float move_y = input.move_y;
    if (autoplay) {
        const float dx = target.x - player.x;
        const float dz = target.z - player.z;
        const float distance = std::sqrt(dx * dx + dz * dz);
        move_x = distance > 0.001f ? dx / distance : 0.0f;
        move_y = distance > 0.001f ? dz / distance : 0.0f;
    }
    const float magnitude = std::sqrt(move_x * move_x + move_y * move_y);
    if (magnitude > 1.0f && !autoplay) {
        move_x /= magnitude;
        move_y /= magnitude;
    }
    player.x = std::clamp(player.x + move_x * kMoveSpeed * delta, -kPlayerBoundX, kPlayerBoundX);
    player.z = std::clamp(player.z + move_y * kMoveSpeed * delta, -kPlayerBoundZ, kPlayerBoundZ);

    const float dx = target.x - player.x;
    const float dz = target.z - player.z;
    if (dx * dx + dz * dz <= kCollectRadius * kCollectRadius) {
        ++score;
        events.collected = true;
        best = std::max(best, score);
        spawn_burst(target, 1.0f, 0.85f, 0.25f);
        if (score >= kGoal) {
            events.finished = true;
            events.victory = true;
            set_over(true);
            return events;
        }
        spawn_target();
    }
    if (time_left <= 0.0f) {
        events.finished = true;
        events.victory = false;
        set_over(false);
    }
    return events;
}

bool game_self_test()
{
    char pattern[] = "/tmp/gizlet-sdk-demo-test-XXXXXX";
    const char *created = mkdtemp(pattern);
    if (created == nullptr) {
        std::fprintf(stderr, "self-test: mkdtemp failed\n");
        return false;
    }
    setenv("GIZLET_SAVE_DIR", created, 1);

    const gizlet::ScoreSignature signature{'S', 'D', 'K', 'D'};
    const auto path = gizlet::save_path("score.bin");
    if (gizlet::load_high_score(path, signature).has_value()) {
        std::fprintf(stderr, "self-test: unexpected existing save\n");
        return false;
    }
    if (!gizlet::save_high_score(path, signature, 3) ||
        gizlet::load_high_score(path, signature).value_or(-1) != 3) {
        std::fprintf(stderr, "self-test: save round trip failed\n");
        return false;
    }

    Game game{3};
    if (game.best != 3) {
        std::fprintf(stderr, "self-test: best score not loaded\n");
        return false;
    }
    game.start_round();
    if (game.screen != gizlet::GameScreen::Play || game.score != 0) {
        std::fprintf(stderr, "self-test: round did not start\n");
        return false;
    }

    // 输入移动与边界夹紧。
    gizlet::InputDevice device;
    gizlet::InputSample sample{};
    sample.buttons = gizlet::button_bit(gizlet::Button::Right);
    device.apply_sample(sample);
    const float start_x = game.player.x;
    game.update(device.input(), 0.1f, false);
    if (!(game.player.x > start_x)) {
        std::fprintf(stderr, "self-test: right input did not move player\n");
        return false;
    }
    for (int i = 0; i < 200; ++i) {
        game.update(device.input(), 0.1f, false);
    }
    if (game.player.x > Game::kPlayerBoundX + 0.001f) {
        std::fprintf(stderr, "self-test: player escaped bounds\n");
        return false;
    }

    // 自动演示收集目标直至胜利并刷新最高分。
    game.start_round();
    bool finished = false;
    bool victory = false;
    int frames = 0;
    while (!finished && frames < 2000) {
        gizlet::InputSample idle{};
        device.apply_sample(idle);
        const auto events = game.update(device.input(), 1.0f / 60.0f, true);
        finished = events.finished;
        victory = victory || events.victory;
        ++frames;
    }
    if (!finished || !victory || game.score != Game::kGoal || game.best < Game::kGoal ||
        game.screen != gizlet::GameScreen::Over) {
        std::fprintf(stderr, "self-test: autoplay did not finish the round\n");
        return false;
    }
    if (!gizlet::save_high_score(path, signature, game.best)) {
        std::fprintf(stderr, "self-test: saving best score failed\n");
        return false;
    }

    // 超时失败路径。
    game.start_round();
    game.target = {2.5f, 0.0f, -1.6f};
    game.player = {-2.5f, 0.0f, 1.6f};
    bool timed_out = false;
    for (int i = 0; i < 4000 && !timed_out; ++i) {
        gizlet::InputSample idle{};
        device.apply_sample(idle);
        const auto events = game.update(device.input(), 0.1f, false);
        timed_out = events.finished && !events.victory;
    }
    if (!timed_out || game.victory) {
        std::fprintf(stderr, "self-test: timeout path failed\n");
        return false;
    }

    unsetenv("GIZLET_SAVE_DIR");
    std::error_code error;
    std::filesystem::remove_all(created, error);
    std::printf("self-test ok\n");
    return true;
}

} // namespace sdk_demo

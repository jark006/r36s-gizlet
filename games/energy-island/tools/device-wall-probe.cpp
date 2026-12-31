// 同源CPU几何引用：为实机最终位置验证无穿入及前方静态实体，不冒充实机帧耗时。
#include "world_geometry.hpp"

#include <array>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>

using namespace energy_island;

int main(int argc, char **argv)
{
    if (argc != 1 && argc != 2)
    {
        return 2;
    }
    std::array<ModelGeometry, 5> models;
    std::array<const ModelGeometry *, 5> references{};
    constexpr std::array<const char *, 5> kModelNames{
        "workshop", "sun-garden", "windmill", "tide-gate", "island-core"};
    for (std::size_t i = 0; i < models.size(); ++i)
    {
        if (!models[i].load(std::string("assets/models/") + kModelNames[i] + ".eim"))
        {
            return 3;
        }
        references[i] = &models[i];
    }
    std::ifstream file(argc == 2 ? argv[1] : "build/performance-device/seeds/core-default.save");
    const std::string text{std::istreambuf_iterator<char>(file), {}};
    Game game;
    if (game.restore_snapshot(text) != LoadStatus::Ok)
    {
        return 4;
    }
    WorldGeometry world;
    if (!world.build(game) || !world.attach_models(game, references))
    {
        return 5;
    }
    game.set_world_geometry(&world);
    game.set_character_geometry(&world.character_geometry());
    if (argc != 2)
    {
        game.reconcile_player_position();
    }
    game.panel = Panel::None;
    const auto start = game.state.player;
    std::size_t contacts{}, fallbacks{};
    if (argc != 2)
    {
        gizlet::Input input;
        input.move_y = -1;
        for (int i = 0; i < 90; ++i)
        {
            game.update(input, 1.0f / 30);
            contacts += game.character_stats.contacts;
            fallbacks += game.character_stats.fallback;
        }
    }
    CapsuleSweepStats stats{};
    const auto position = game.state.player;
    const bool clear = world.clear_character(game, position, facility_phase(game), stats);
    const auto ahead = world.character_geometry().sweep(
        position, position + gizlet::Vec3{0, 0, -0.16f}, 0.28f, 1.72f, stats, true);
    std::printf("{\"static_ahead_hit\":%s,\"static_converged\":%s,\"dynamic_contacts\":%zu,"
                "\"fallbacks\":%zu,\"distance\":%.6f,\"clear\":%s,\"final\":[%.6f,%.6f,%.6f]}\n",
                ahead.hit ? "true" : "false", ahead.converged ? "true" : "false", contacts,
                fallbacks, distance_xz(start, position), clear ? "true" : "false",
                position.x, position.y, position.z);
    return ahead.hit && ahead.converged && fallbacks == 0 && clear ? 0 : 6;
}

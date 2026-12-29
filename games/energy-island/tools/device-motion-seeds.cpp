// 用真实Game状态导出合法诊断种子；材料与前置不当作玩家取得。
#include "game.hpp"

#include <filesystem>
#include <fstream>
#include <numbers>
#include <stdexcept>
#include <string_view>

namespace
{
using namespace energy_island;
using gizlet::Vec3;

void move_to(Game &game, Vec3 point, float yaw = 0, float distance = 7)
{
    point.y = game.ground_height(point.x, point.z);
    game.state.player = point;
    game.state.facing = game.state.camera_yaw = yaw;
    game.state.camera_pitch = 0.38f;
    game.state.camera_distance = distance;
}

Game seed()
{
    Game game;
    game.new_game();
    game.panel = Panel::None;
    game.notice.clear();
    game.state.inventory.fill(100);
    game.state.hints = true;
    return game;
}

void repair(Game &game, int last)
{
    for (int index = 2; index <= last; ++index)
    {
        move_to(game, places()[index].position);
        if (!game.perform({CommandType::Repair, index}))
        {
            throw std::runtime_error("合法诊断前置修复失败");
        }
    }
}

void write(const std::filesystem::path &directory, std::string_view name, Game &game)
{
    const auto text = game.encode_snapshot();
    Game restored;
    if (!game.valid_state(game.state) || restored.restore_snapshot(text) != LoadStatus::Ok)
    {
        throw std::runtime_error("诊断种子不合法");
    }
    restored.panel = Panel::None;
    restored.update({}, 0.05f);
    if ((name == "garden" || name == "wind" || name == "tide" || name == "core") &&
        restored.target.kind != TargetKind::Place)
    {
        throw std::runtime_error("诊断修复种子没有选中设施");
    }
    if (name == "collect" &&
        (restored.target.kind != TargetKind::Node || restored.target.index != 0))
    {
        throw std::runtime_error("诊断采集种子没有选中自举木料");
    }
    std::ofstream file(directory / (std::string(name) + ".save"));
    file << text;
    if (!file)
    {
        throw std::runtime_error("诊断种子写入失败");
    }
}
} // namespace

int main(int argc, char **argv)
{
    if (argc != 2)
    {
        return 2;
    }
    const std::filesystem::path output = argv[1];
    std::filesystem::create_directories(output);
    for (int index : {2, 3, 4, 5})
    {
        auto game = seed();
        if (index == 5)
        {
            repair(game, 4);
        }
        move_to(game, places()[index].position + Vec3{0, 0, 2}, 0, index == 2 ? 7 : 10);
        game.state.places[index].discovered = true;
        game.state.last_safe = index;
        const char *names[] = {"garden", "wind", "tide", "core"};
        write(output, names[index - 2], game);
    }
    for (const auto name : {"idle", "walk", "sprint", "stop", "hop"})
    {
        auto game = seed();
        move_to(game, game.safe_position(1), 0, 4);
        game.state.places[1].discovered = true;
        game.state.last_safe = 1;
        write(output, name, game);
    }
    {
        auto game = seed();
        move_to(game, nodes()[0].position + Vec3{0, 0, 0.3f}, 0, 4);
        write(output, "collect", game);
    }
    {
        auto game = seed();
        repair(game, 5);
        game.state.ending_seen = true;
        move_to(game, places()[5].position + Vec3{0, 0, 5.5f}, 0, 10);
        game.state.camera_pitch = 0.315f;
        write(output, "beacon", game);
    }
    for (const auto name : {"combined", "coast", "wind-load"})
    {
        auto game = seed();
        repair(game, 5);
        const int orders[3][4] = {{0, 1, 2, 3}, {3, 0, 1, 2}, {2, 3, 0, 1}};
        const int order = std::string_view(name) == "combined" ? 0
                          : std::string_view(name) == "coast"  ? 1
                                                               : 2;
        for (const int boost : orders[order])
        {
            if (!game.perform({CommandType::BoostToggle, boost}))
            {
                throw std::runtime_error("诊断供能配置失败");
            }
        }
        move_to(game, order == 0 ? Vec3{-18, 0, -27} : places()[order == 1 ? 4 : 3].position);
        write(output, name, game);
    }
    return 0;
}

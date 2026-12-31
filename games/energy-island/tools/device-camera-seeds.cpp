// 用真实Game状态导出镜头诊断种子；材料、前置与取景不当作玩家取得。
#include "game.hpp"
#include "world_geometry.hpp"

#include <array>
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
    const int repair_target = name == "garden" ? 2 : name == "wind" ? 3 : name == "tide" ? 4
                                                              : name == "core" ? 5 : -1;
    if (name.starts_with("shelter-") || repair_target >= 0)
    {
        std::array<ModelGeometry, 5> models;
        std::array<const ModelGeometry *, 5> references{};
        const std::array<const char *, 5> names{
            "workshop", "sun-garden", "windmill", "tide-gate", "island-core"};
        for (std::size_t index = 0; index < models.size(); ++index)
        {
            if (!models[index].load(std::string("assets/models/") + names[index] + ".eim"))
            {
                throw std::runtime_error("棚屋镜头诊断的同源Bob模型读取失败");
            }
            references[index] = &models[index];
        }
        WorldGeometry world;
        if (!world.build(game) || !world.attach_models(game, references))
        {
            throw std::runtime_error("棚屋镜头诊断的真实世界几何构建失败");
        }
        if (repair_target >= 0)
        {
            game.set_world_geometry(&world);
            game.set_character_geometry(&world.character_geometry());
            gizlet::Vec3 position;
            if (!game.find_safe_position(repair_target, position))
            {
                throw std::runtime_error("修复诊断没有完整安全检修站位");
            }
            game.state.player = position;
            const auto direction = places()[repair_target].position - position;
            game.state.facing = std::atan2(direction.x, -direction.z);
            game.set_world_geometry(nullptr);
            game.set_character_geometry(nullptr);
        }
        else
        {
            auto position = game.state.player;
            const auto support = world.support(position, position.y, 0.30f, 0.30f);
            if (!support.hit)
            {
                throw std::runtime_error("棚屋镜头诊断没有合法支撑面");
            }
            position.y = support.height;
            CapsuleSweepStats stats{};
            if (!world.clear_character(game, position, facility_phase(game), stats))
            {
                throw std::runtime_error("棚屋镜头诊断的完整角色胶囊与实体重叠");
            }
            // 取最高合法支撑面，仅校正脚点高度；保留原取景、水平位置和经济事实。
            game.state.player.y = position.y;
        }
    }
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
    struct CameraSample
    {
        const char *name;
        int place;
        Vec3 offset;
        float yaw, pitch, distance;
    };
    constexpr float quarter_turn = std::numbers::pi_v<float> * 0.5f;
    const CameraSample camera_samples[] = {
        {"workshop-roof", 0, {3.3f, 0, -5.6f}, 0, 0.315f, 4},
        {"workshop-crossing", 0, {1, 0, 0}, 2.426f, 0.315f, 7},
        {"shelter-diagonal", 0, {4.9f, 0, 3.5f}, 0.885f, 0.38f, 7},
        {"shelter-lookdown", 0, {4.9f, 0, 3.5f}, 0, 0.96f, 7},
        {"shelter-north", 0, {4.9f, 0, 3.5f}, 0, 0.38f, 7},
        {"shelter-east", 0, {4.9f, 0, 3.5f}, quarter_turn, 0.38f, 7},
        {"shelter-south", 0, {4.9f, 0, 3.5f}, quarter_turn * 2, 0.38f, 7},
        {"shelter-west", 0, {4.9f, 0, 3.5f}, quarter_turn * 3, 0.38f, 7},
        {"core-crossing", 5, {0, 0, -4}, 0, 0.38f, 7},
        {"core-default", 5, {0, 0, 5.5f}, 0, 0.38f, 7},
        {"core-close", 5, {0, 0, 2.39f}, 0, 0.38f, 7},
        {"core-side", 5, {0, 0, 5.5f}, 0.35f, 0.38f, 7},
    };
    for (const auto &sample : camera_samples)
    {
        auto game = seed();
        repair(game, 5);
        game.state.shelter = true;
        game.state.ending_seen = true;
        move_to(game, places()[sample.place].position + sample.offset,
                sample.yaw, sample.distance);
        game.state.camera_pitch = sample.pitch;
        game.state.places[sample.place].discovered = true;
        game.state.last_safe = sample.place;
        write(output, sample.name, game);
    }
    return 0;
}

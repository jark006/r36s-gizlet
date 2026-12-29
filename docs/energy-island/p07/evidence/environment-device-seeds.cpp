// 合成材料／前置设施仅作为诊断输入，后续真实菜单行为单独记录。
#include "game.hpp"
#include <cmath>
#include <fstream>
#include <string>
#include <filesystem>
int main(int argc, char **argv)
{
    using namespace energy_island;
    using gizlet::Vec3;
    if (argc != 2) { return 2; }
    std::filesystem::create_directories(argv[1]);
    for (const std::string mode : {"home", "home-back", "garden", "core", "combined", "coast", "wind"})
    {
        Game game;
        game.new_game();
        game.state.inventory.fill(100);
        if (mode == "core" || mode == "combined" || mode == "coast" || mode == "wind")
        {
            for (int place = 2; place <= (mode == "core" ? 4 : 5); ++place)
            {
                game.state.player = game.safe_position(place);
                if (!game.perform({CommandType::Repair, place})) { return 3; }
            }
        }
        if (mode == "combined" || mode == "coast" || mode == "wind")
        {
            game.state.player = game.safe_position(0);
            if (!game.perform({CommandType::Shelter}) || !game.perform({CommandType::Press})) { return 4; }
            const int first = mode == "coast" ? 3 : mode == "wind" ? 2 : 0;
            for (int i = 0; i < 4; ++i)
            {
                if (!game.perform({CommandType::BoostToggle, (first + i) % 4})) { return 5; }
            }
        }
        game.state.inventory.fill(100);
        game.state.generation = 0;
        game.state.game_seconds = 0;
        game.state.camera_pitch = 0.38f;
        game.state.camera_distance = 7;
        game.state.hints = false;
        game.state.last_safe = 0;
        if (mode == "home" || mode == "home-back")
        {
            const auto direction = gizlet::normalized(places()[0].position - records()[3].position);
            const Vec3 side{direction.z, 0, -direction.x};
            const float sign = mode == "home" ? 1.0f : -1.0f;
            game.state.player = records()[3].position + side * (3 * sign);
            game.state.camera_yaw = std::atan2(side.x * sign, side.z * sign);
            game.state.camera_distance = 4;
        }
        else if (mode == "garden" || mode == "core")
        {
            const int place = mode == "garden" ? 2 : 5;
            game.state.places[place].discovered = true;
            game.state.last_safe = place;
            game.state.player = game.safe_position(place);
            game.state.camera_distance = mode == "core" ? 10 : 7;
        }
        else
        {
            game.state.player = mode == "combined" ? (places()[2].position + places()[5].position) * 0.5f
                                                   : game.safe_position(mode == "coast" ? 4 : 3);
            game.state.last_safe = mode == "coast" ? 4 : mode == "wind" ? 3 : 0;
            game.state.camera_yaw = mode == "coast" ? 1.2f : 0;
        }
        game.state.player.y = game.ground_height(game.state.player.x, game.state.player.z);
        if (!game.valid_state(game.state)) { return 6; }
        const auto text = game.encode_snapshot();
        Game checked;
        if (checked.restore_snapshot(text) != LoadStatus::Ok || checked.encode_snapshot() != text) { return 7; }
        std::ofstream output(std::filesystem::path(argv[1]) / (mode + ".save"), std::ios::binary);
        output << text;
        if (!output) { return 8; }
    }
}

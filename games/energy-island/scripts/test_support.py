#!/usr/bin/env python3
"""验证共享支撑、低台阶、跳跃扫掠和旧位置调位。"""
from pathlib import Path
import os
import subprocess


ROOT = Path(__file__).resolve().parents[1]
SDK = Path(os.environ.get("GIZLET_SDK_DIR", ROOT / "../../sdk")).resolve()

SOURCE = r'''
#include "world_geometry.hpp"
#include <cmath>
#include <cstdio>
#include <stdexcept>
using namespace energy_island;
using gizlet::Vec3;

int checks = 0;
void expect(bool value, const char *message)
{
    ++checks;
    if (!value) throw std::runtime_error(message);
}
bool close(float a, float b, float tolerance = 0.003f)
{
    return std::abs(a - b) <= tolerance;
}

void bind(Game &game, WorldGeometry &world)
{
    game.set_character_geometry(&world.character_geometry());
    game.set_world_geometry(&world);
}

void support_and_steps()
{
    Game game;
    game.new_game();
    game.panel = Panel::None;
    WorldGeometry world;
    expect(world.build(game), "共享支撑世界生成");
    bind(game, world);
    const auto p = game.state.player;
    const auto support = world.support(p, p.y, 0.18f, 0.18f);
    expect(support.hit && close(support.height, game.ground_height(p.x, p.z)),
           "地形三角提供当前脚下支撑");
    expect(support.normal.y >= 0.788f, "支撑查询使用38度坡限");
    expect(support.candidates < 128, "局部支撑查询不扫描整岛三角");
    const auto too_high = world.support({4.9f, p.y, 7.5f}, p.y, 0.18f, 0.18f);
    expect(!too_high.hit || too_high.height - p.y <= 0.18f + 0.003f,
           "超过低台阶上限不被当作可抬步支撑");
    game.state.player.y = game.ground_height(game.state.player.x, game.state.player.z);
    gizlet::Input jump;
    jump.held_mask = jump.pressed_mask = gizlet::button_bit(gizlet::Button::X);
    game.update(jump, 0.05f);
    expect(game.vertical_speed > 0 && game.state.player.y > p.y, "跳跃先产生向上位移");
    bool landed = false;
    for (int frame = 0; frame < 40; ++frame)
    {
        game.update({}, 0.05f);
        if (game.vertical_speed == 0 &&
            close(game.state.player.y, game.ground_height(game.state.player.x, game.state.player.z)))
        {
            landed = true;
            break;
        }
    }
    expect(landed, "跳跃通过共享支撑落地");
}

void bridge_step()
{
    Game game;
    game.new_game();
    game.panel = Panel::None;
    game.state.places[3] = {true, true, true};
    game.state.player = {13.3f, 0, -33};
    game.state.player.y = game.ground_height(game.state.player.x, game.state.player.z);
    WorldGeometry world;
    expect(world.build(game), "永久渡桥共享网格生成");
    bind(game, world);
    gizlet::Input north;
    north.move_x = 1;
    for (int frame = 0; frame < 6; ++frame)
    {
        game.update(north, 0.05f);
    }
    expect(game.state.player.x > 14.0f, "胶囊跨过0.08米渡桥低台阶");
    const auto bridge = world.support(game.state.player, game.state.player.y, 0.03f, 0.18f);
    expect(bridge.hit && close(bridge.height, game.state.player.y), "踏上渡桥后使用桥面三角支撑");
}

void ceiling_and_legacy_position()
{
    Game game;
    game.new_game();
    game.panel = Panel::None;
    game.state.shelter = true;
    game.state.player = {4.9f, 0, 7.5f};
    game.state.player.y = game.ground_height(game.state.player.x, game.state.player.z);
    WorldGeometry world;
    expect(world.build(game), "含棚屋世界生成");
    bind(game, world);
    game.state.player.y = game.ground_height(game.state.player.x, game.state.player.z);
    gizlet::Input jump;
    jump.held_mask = jump.pressed_mask = gizlet::button_bit(gizlet::Button::X);
    game.update(jump, 0.05f);
    float highest = game.state.player.y;
    for (int frame = 0; frame < 10; ++frame)
    {
        game.update({}, 0.05f);
        highest = std::max(highest, game.state.player.y);
    }
    expect(highest < game.ground_height(game.state.player.x, game.state.player.z) + 1.9f,
           "棚顶在跳跃上扫掠中停止向上穿越");
    game.state.player.y = game.ground_height(game.state.player.x, game.state.player.z) + 0.4f;
    game.vertical_speed = 0;
    gizlet::Input retry_jump;
    retry_jump.held_mask = retry_jump.pressed_mask = gizlet::button_bit(gizlet::Button::X);
    game.update(retry_jump, 0.05f);
    expect(game.vertical_speed <= 0, "离地时垂直速度归零不能再次起跳");

    game.state.last_safe = 1;
    game.state.player = {places()[1].position.x + 2.1f, game.ground_height(2.1f, 3.0f) + 0.35f,
                         places()[1].position.z - 1};
    const auto before = game.state.player;
    game.reconcile_player_position();
    expect(game.state.player.x != before.x || game.state.player.z != before.z,
           "旧档穿入静态实体后有限调位");
    expect(game.notice_time > 0 && game.save_requested, "调位产生准确提示并请求后续保存");
}

int main()
{
    try
    {
        support_and_steps();
        bridge_step();
        ceiling_and_legacy_position();
        std::printf("{\"checks\":%d,\"support\":true,\"failures\":0}\n", checks);
    }
    catch (const std::exception &error)
    {
        std::fprintf(stderr, "支撑探针第%d项失败：%s\n", checks, error.what());
        return 1;
    }
}
'''


def main() -> None:
    build = ROOT / "build/support-review"
    build.mkdir(parents=True, exist_ok=True)
    source = build / "probe.cpp"
    source.write_text(SOURCE)
    binary = build / "probe"
    subprocess.run([
        os.environ.get("CXX", "g++"), "-std=c++23", "-O2", "-Wall", "-Wextra", "-Wpedantic",
        "-Werror", "-I", str(ROOT / "src"), "-I", str(SDK / "include"),
        "-isystem", str(SDK / "third_party/raylib"), str(source), str(ROOT / "src/world_geometry.cpp"),
        str(ROOT / "src/game.cpp"), str(ROOT / "src/content.cpp"),
        str(ROOT / "src/production_content.cpp"), str(SDK / "src/math3d.cpp"),
        "-o", str(binary),
    ], check=True)
    subprocess.run([str(binary)], cwd=ROOT, check=True)


if __name__ == "__main__":
    main()

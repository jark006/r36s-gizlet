#!/usr/bin/env python3
"""真实Game移动与共享几何下的诊断路线闭环，不代表玩家或真机体验。"""
from pathlib import Path
import hashlib
import json
import os
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
SDK = Path(os.environ.get('GIZLET_SDK_DIR', ROOT / '../../sdk')).resolve()
INPUTS = ('src/game.cpp', 'src/production_content.cpp', 'src/production_content.hpp', 'src/game.hpp', 'src/content.cpp', 'src/content.hpp',
          'src/world_geometry.cpp', 'src/world_geometry.hpp', 'src/model_geometry.cpp',
          'src/model_geometry.hpp', 'src/character_geometry.hpp', 'src/facility_pose.hpp',
          'src/navigation.hpp', 'src/replay.hpp', 'scripts/test_navigation.py')
SOURCE = r'''
#include "replay.hpp"
#include <cstdio>
#include <fstream>
#include <chrono>
#include <stdexcept>
using namespace energy_island;
int checks{};
void expect(bool value, const char *message)
{
    ++checks;
    if (!value) throw std::runtime_error(message);
}
int main(int argc, char **argv)
{
    try
    {
        expect(argc == 2, "诊断结果目录明确");
        std::array<ModelGeometry, 5> models;
        std::array<const ModelGeometry *, 5> refs{};
        const std::array<const char *, 5> names{
            "workshop", "sun-garden", "windmill", "tide-gate", "island-core"};
        for (std::size_t i = 0; i < models.size(); ++i)
        {
            expect(models[i].load(std::string("assets/models/") + names[i] + ".eim"),
                   "真实模型与侧车读取");
            refs[i] = &models[i];
        }
        Game game;
        game.new_game();
        WorldGeometry world;
        const auto sync = [&]()
        {
            if (world.revision() != WorldGeometry::revision(game.state))
            {
                expect(world.build(game) && world.attach_models(game, refs), "同代世界构建");
                game.set_character_geometry(&world.character_geometry());
                game.set_world_geometry(&world);
                game.reconcile_player_position();
            }
        };
        sync();
        gizlet::Vec3 landing;
        expect(game.find_safe_position(0, landing), "渡口完整安全互动落点");
        std::vector<gizlet::Vec3> route;
        expect(find_walking_route(game, world, game.state.player, landing, route) && !route.empty(),
               "渡口初始角色可实际步行到检修站位");
        gizlet::Vec3 impossible{300, 0, 300};
        expect(!find_walking_route(game, world, game.state.player, impossible, route) && route.empty(),
               "离岛目的地拒绝且不留下旧路径");
        Replay replay;
        int frames{};
        int fallback{};
        double replay_next_us_peak{};
        for (; frames < 30000 && !replay.complete(); ++frames)
        {
            sync();
            const auto started = std::chrono::steady_clock::now();
            const auto input = replay.next(game);
            replay_next_us_peak = std::max(replay_next_us_peak,
                std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now()-started).count());
            sync();
            game.update(input, 0.05f);
            fallback += game.character_stats.fallback;
            if (frames % 1000 == 0)
            {
                const auto point = replay.next_waypoint();
                std::fprintf(stderr, "input=%.3f,%.3f point=%.3f,%.3f,%.3f target=%d/%d navigation_failed=%d\n",
                    input.move_x,input.move_y,point.x,point.y,point.z,static_cast<int>(game.target.kind),
                    game.target.index,replay.navigation_failed());
                std::fprintf(stderr, "frame=%d player=%.3f,%.3f,%.3f inv=%d,%d,%d,%d,%d repairs=%d%d%d%d upgrades=%d%d notice=%s\n",
                             frames, game.state.player.x, game.state.player.y, game.state.player.z,
                             game.state.inventory[0], game.state.inventory[1], game.state.inventory[2],
                             game.state.inventory[3], game.state.inventory[4], game.state.places[2].repaired,
                             game.state.places[3].repaired, game.state.places[4].repaired,
                             game.state.places[5].repaired, game.state.shelter, game.state.press,
                             game.notice.c_str());
            }
            if (game.placement_blocked()) break;
        }
        sync();
        std::ofstream(std::string(argv[1]) + "/final.save") << game.encode_snapshot();
        expect(replay.complete(), "真实移动诊断路线完成主线、营地及记录");
        expect(game.state.shelter && game.state.press && game.state.ending_seen &&
                   game.state.read_records == 15, "诊断最终永久事实完整");
        expect(game.state.places[2].repaired && game.state.places[3].repaired &&
                   game.state.places[4].repaired && game.state.places[5].repaired,
               "实际四次设施修复成立");
        expect(std::all_of(game.state.places.begin(),game.state.places.end(),
                   [](const auto &place){return place.discovered;}),
               "代表性诊断路线通过实际移动发现六地点");
        expect(game.can_interact({TargetKind::Place, 5}), "终点为合法检修站位");
        expect(fallback == 0, "完整诊断路线不依赖安全调位");
        expect(replay.navigation_checks_peak() <= 4, "实际Replay每帧规划不超过四项检查");
        CapsuleSweepStats stats{};
        expect(world.clear_character(game, game.state.player, facility_phase(game), stats),
               "终点完整胶囊无实体重叠");
        std::printf("{\"checks\":%d,\"frames\":%d,\"fallbacks\":%d,\"navigation_us_peak\":%.3f,\"replay_next_us_peak\":%.3f,\"navigation_checks_peak\":%zu,\"navigation_steps\":%zu,\"replay_complete\":true,\"failures\":0}\n",
                    checks, frames, fallback, replay.navigation_us_peak(), replay_next_us_peak,
                    replay.navigation_checks_peak(), replay.navigation_steps());
    }
    catch (const std::exception &error)
    {
        std::fprintf(stderr, "导航探针第%d项失败：%s\n", checks, error.what());
        return 1;
    }
}
'''


def hashes():
    return {name: hashlib.sha256((ROOT / name).read_bytes()).hexdigest() for name in INPUTS}


def main():
    before = hashes()
    build = ROOT / 'build/navigation-review'
    build.mkdir(parents=True, exist_ok=True)
    source = build / 'probe.cpp'
    source.write_text(SOURCE)
    binary = build / 'probe'
    subprocess.run([os.environ.get('CXX', 'g++'), '-std=c++23', '-O2', '-Wall', '-Wextra',
                    '-Wpedantic', '-Werror', '-I', str(ROOT / 'src'), '-I', str(SDK / 'include'),
                    '-isystem', str(SDK / 'third_party/raylib'), str(source),
                    *[str(ROOT / 'src' / n) for n in ('game.cpp', 'production_content.cpp', 'content.cpp',
                      'world_geometry.cpp', 'model_geometry.cpp')], str(SDK / 'src/math3d.cpp'),
                    '-o', str(binary)], check=True)
    result = subprocess.run([str(binary), str(build)], cwd=ROOT, text=True, capture_output=True,
                            timeout=240)
    (build / 'run.log').write_text(result.stdout + result.stderr)
    if result.returncode:
        print(result.stderr, file=sys.stderr)
        result.check_returncode()
    assert before == hashes(), '验证期间源码变更，不属于冻结候选'
    report = json.loads(result.stdout)
    report.update(sources=before, cpu_only=True, physical_device=False,
                  scope='真实Game移动及事务，自动采集路线不是玩家闭环')
    (build / 'results.json').write_text(json.dumps(report, ensure_ascii=False, indent=2) + '\n')
    print(json.dumps(report, ensure_ascii=False))


if __name__ == '__main__':
    main()

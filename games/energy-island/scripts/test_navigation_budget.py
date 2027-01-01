#!/usr/bin/env python3
"""分帧导航的预算、续跑、失效与真实路线验证；CPU结果不替代掌机帧预算。"""
from pathlib import Path
import hashlib
import json
import os
import subprocess
import sys

from test_navigation import INPUTS, ROOT, SDK

SOURCE = r'''
#include "replay.hpp"
#include <cstdio>
#include <chrono>
#include <limits>
#include <stdexcept>
using namespace energy_island;
int checks{};
void expect(bool value, const char *message)
{
    ++checks;
    if (!value) throw std::runtime_error(message);
}
int main()
{
    try
    {
        std::array<ModelGeometry, 5> models;
        std::array<const ModelGeometry *, 5> refs{};
        const std::array<const char *, 5> names{
            "workshop", "sun-garden", "windmill", "tide-gate", "island-core"};
        for (std::size_t i = 0; i < models.size(); ++i)
        {
            expect(models[i].load(std::string("assets/models/") + names[i] + ".eim"),
                   "真实模型读取");
            refs[i] = &models[i];
        }
        Game game;
        game.new_game();
        WorldGeometry world;
        const auto sync = [&]()
        {
            expect(world.build(game) && world.attach_models(game, refs), "同代世界构建");
            game.set_character_geometry(&world.character_geometry());
            game.set_world_geometry(&world);
            game.reconcile_player_position();
            expect(!game.placement_blocked(), "角色完整放置");
        };
        sync();
        int slices{};
        double step_us_peak{};
        gizlet::Vec3 landing;
        expect(game.find_safe_position(0, landing), "渡口安全检修站位");
        std::vector<gizlet::Vec3> destinations{landing};
        WalkingRouteSearch search;
        const auto solve = [&](std::size_t quota)
        {
            int count{};
            while (search.status() == WalkingRouteStatus::Searching && count++ < 100000)
            {
                expect(search.route().empty(), "进行中的搜索不泄漏部分路线");
                const auto began = std::chrono::steady_clock::now();
                search.advance(game, world, quota, std::chrono::microseconds::max());
                step_us_peak = std::max(step_us_peak,
                    std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now()-began).count());
                expect(search.checks_last_step() <= quota, "包括候选及起始边在内不超过检查预算");
            }
            slices += count;
            expect(count < 100000, "有界搜索终止");
        };
        search.begin(game, world, game.state.player, destinations);
        expect(search.status() == WalkingRouteStatus::Searching && search.checks_last_step() == 0,
               "begin只建立瞬态状态，不同步检查全部候选");
        search.advance(game, world, 0);
        expect(search.status() == WalkingRouteStatus::Searching && search.route().empty() &&
                   search.checks_last_step() == 0, "零检查预算不推进");
        search.advance(game, world, 4, std::chrono::microseconds{0});
        expect(search.status() == WalkingRouteStatus::Searching && search.checks_last_step() == 0,
               "零时间预算不推进");
        solve(1);
        expect(search.status() == WalkingRouteStatus::Found, "渡口短路线分片成功");
        search.begin(game, world, game.state.player, Target{TargetKind::Place, 0});
        solve(1);
        expect(search.status() == WalkingRouteStatus::Found &&
                   game.can_interact({TargetKind::Place, 0}, search.route().back()),
               "33现场候选逐片生成后终点合法");
        gizlet::Vec3 sentinel{9, 9, 9};
        expect(!game.interaction_position({TargetKind::Place, 0}, -1, sentinel) &&
                   !game.interaction_position({TargetKind::Place, 0}, 33, sentinel) &&
                   sentinel.x == 9 && sentinel.y == 9 && sentinel.z == 9,
               "样本索引越界拒绝且不修改输出");
        search.begin(game, world, game.state.player, std::span<const gizlet::Vec3>{});
        expect(search.status() == WalkingRouteStatus::Failed && search.route().empty(), "空目标拒绝");
        destinations.assign(34, landing);
        search.begin(game, world, game.state.player, destinations);
        expect(search.status() == WalkingRouteStatus::Failed, "超过33候选拒绝");
        destinations.assign(1, landing);
        auto invalid = game.state.player;
        invalid.y = std::numeric_limits<float>::quiet_NaN();
        search.begin(game, world, invalid, destinations);
        expect(search.status() == WalkingRouteStatus::Failed, "非有限起点拒绝");
        invalid = landing;
        invalid.x = std::numeric_limits<float>::infinity();
        destinations.assign(1, invalid);
        search.begin(game, world, game.state.player, destinations);
        expect(search.status() == WalkingRouteStatus::Failed, "非有限目标拒绝");
        destinations.assign(1, gizlet::Vec3{300, 0, 300});
        search.begin(game, world, game.state.player, destinations);
        expect(search.status() == WalkingRouteStatus::Failed, "离岛目标拒绝");
        destinations.assign(1, landing);
        search.begin(game, world, game.state.player, destinations);
        game.state.player.x += 0.1f;
        expect(search.advance(game, world) == WalkingRouteStatus::Failed && search.route().empty(),
               "搜索期间角色移动取消旧起点");
        game.state.player.x -= 0.1f;
        search.begin(game, world, game.state.player, destinations);
        game.new_game();
        expect(search.advance(game, world) == WalkingRouteStatus::Failed, "同永久版本新游戏取消旧搜索");
        sync();
        search.begin(game, world, game.state.player, destinations);
        const auto snapshot = game.encode_snapshot();
        expect(game.restore_snapshot(snapshot) == LoadStatus::Ok, "同版本快照有效恢复");
        expect(search.advance(game, world) == WalkingRouteStatus::Failed, "读档瞬态代变化取消旧搜索");
        sync();
        search.begin(game, world, game.state.player, destinations);
        game.state.shelter = true;
        expect(search.advance(game, world) == WalkingRouteStatus::Failed, "永久几何变更取消旧搜索");
        for (int i = 2; i < kPlaceCount; ++i)
        {
            game.state.places[i].discovered = true;
            game.state.places[i].repaired = true;
            game.state.places[i].export_enabled = i < 5;
        }
        sync();
        expect(game.find_safe_position(5, landing), "中枢完整安全检修站位");
        destinations.assign(1, landing);
        std::vector<gizlet::Vec3> reference;
        for (const std::size_t quota : {1u, 4u, 64u})
        {
            search.begin(game, world, game.state.player, destinations);
            solve(quota);
            expect(search.status() == WalkingRouteStatus::Found, "中枢长距离各预算均成功");
            expect(search.expansions() <= 5000, "分帧不放大总扩展上限");
            if (reference.empty()) reference = search.route();
            expect(reference.size() == search.route().size(), "预算不改变最终路线长度");
            auto previous = game.state.player;
            for (std::size_t i = 0; i < reference.size(); ++i)
            {
                expect(gizlet::length(reference[i] - search.route()[i]) < 0.00001f,
                       "暂停与恢复不改变路线点");
                auto point = search.route()[i];
                CapsuleSweepStats stats{};
                expect(world.walk_segment(game, previous, point, stats), "每个输出短段独立几何复核");
                previous = point;
            }
            expect(game.can_interact({TargetKind::Place, 5}, previous), "中枢路线终点真实可互动");
        }
        game.state.player.x += 0.1f;
        expect(search.advance(game, world) == WalkingRouteStatus::Failed && search.route().empty(),
               "已完成路线也不能在起点漂移后复用");
        game.new_game();
        sync();
        Replay replay;
        const auto generation = game.state.generation;
        const auto inventory = game.state.inventory;
        const auto controls = replay.next(game);
        expect(replay.navigation_pending() && !replay.navigation_failed() && controls.move_x == 0 &&
                   controls.move_y == 0 && controls.pressed_mask == 0 && controls.held_mask == 0,
               "诊断搜索等待时不移动、不互动且不误报不可达");
        expect(game.state.generation == generation && game.state.inventory == inventory,
               "诊断规划不消耗材料或提交世界事实");
        std::printf("{\"checks\":%d,\"slices\":%d,\"step_us_peak\":%.3f,\"failures\":0}\n",
                    checks, slices, step_us_peak);
    }
    catch (const std::exception &error)
    {
        std::fprintf(stderr, "分帧导航第%d项失败：%s\n", checks, error.what());
        return 1;
    }
}
'''


def main():
    inputs = (*INPUTS, 'scripts/test_navigation_budget.py')
    before = {name: hashlib.sha256((ROOT / name).read_bytes()).hexdigest() for name in inputs}
    build = ROOT / 'build/navigation-budget'
    build.mkdir(parents=True, exist_ok=True)
    source = build / 'probe.cpp'
    source.write_text(SOURCE)
    binary = build / 'probe'
    subprocess.run([os.environ.get('CXX', 'g++'), '-std=c++23', '-O2', '-Wall', '-Wextra',
                    '-Wpedantic', '-Werror', '-I', str(ROOT / 'src'), '-I', str(SDK / 'include'),
                    '-isystem', str(SDK / 'third_party/raylib'), str(source),
                    *[str(ROOT / 'src' / name) for name in ('game.cpp', 'production_content.cpp', 'content.cpp',
                        'world_geometry.cpp', 'model_geometry.cpp')],
                    str(SDK / 'src/math3d.cpp'), '-o', str(binary)], check=True)
    result = subprocess.run([str(binary)], cwd=ROOT, text=True, capture_output=True, timeout=240)
    (build / 'run.log').write_text(result.stdout + result.stderr)
    if result.returncode:
        print(result.stderr, file=sys.stderr)
        result.check_returncode()
    assert before == {name: hashlib.sha256((ROOT / name).read_bytes()).hexdigest() for name in inputs}, \
        '验证期间源码漂移，结果不属于冻结候选'
    report = json.loads(result.stdout)
    report.update(sources=before, cpu_only=True, physical_device=False,
                  scope='有界分帧推进与真实短段，不代表真机30 FPS或玩家闭环')
    (build / 'results.json').write_text(json.dumps(report, ensure_ascii=False, indent=2) + '\n')
    print(json.dumps(report, ensure_ascii=False))


if __name__ == '__main__':
    main()

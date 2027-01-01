#!/usr/bin/env python3
"""检查实际镜头投影与HUD避让；CPU几何检查不代表屏幕可读性或真机体验。"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shlex
import subprocess

ROOT = Path(__file__).resolve().parent.parent

SOURCE = r'''
#include "scene_hud.hpp"
#include "game.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <limits>
#include <numbers>
#include <stdexcept>
#include <vector>
using namespace energy_island;
using gizlet::Vec3;
int checks{};
void expect(bool value, const char *message)
{
    ++checks;
    if (!value) { throw std::runtime_error(message); }
}
bool close(float first, float second)
{
    return std::abs(first - second) < 0.001f;
}
bool overlaps(HudRect first, HudRect second)
{
    return first.width > 0 && first.height > 0 && second.width > 0 && second.height > 0 &&
           first.x < second.x + second.width && first.x + first.width > second.x &&
           first.y < second.y + second.height && first.y + first.height > second.y;
}
bool same(HudRect first, HudRect second)
{
    return first.x == second.x && first.y == second.y &&
           first.width == second.width && first.height == second.height;
}
bool inside(HudRect rect)
{
    return std::isfinite(rect.x) && std::isfinite(rect.y) &&
           std::isfinite(rect.width) && std::isfinite(rect.height) &&
           rect.x >= 0 && rect.y >= 0 && rect.width >= 0 && rect.height >= 0 &&
           rect.x + rect.width <= 640 && rect.y + rect.height <= 480;
}
void layout_contract(const HudLayout &layout, float height, bool important)
{
    expect(inside(layout.goal) && inside(layout.summary), "目标与摘要完整留在画布内");
    expect(layout.goal.width == 314 && layout.goal.height == 64,
           "目标保留两行正文空间");
    expect(layout.summary.width == 220 && layout.summary.height == 38,
           "能源摘要保留完整正文空间");
    expect(!overlaps(layout.goal, layout.summary), "目标与能源摘要不交叠");
    expect(!overlaps(layout.goal, {18,387,155,54}) &&
           !overlaps(layout.summary, {18,387,155,54}), "保留体力和稳定度");
    expect(!overlaps(layout.goal, {190,378,432,62}) &&
           !overlaps(layout.summary, {190,378,432,62}), "保留实际交互条");
    if (!important && height > 0)
    {
        expect(inside(layout.companion) && layout.companion.width == 242 &&
               layout.companion.height == height, "砾栏保留完整阅读空间");
        expect(!overlaps(layout.goal, layout.companion) &&
               !overlaps(layout.summary, layout.companion), "目标摘要与砾栏不交叠");
        expect(!overlaps(layout.companion, {18,387,155,54}) &&
               !overlaps(layout.companion, {190,378,432,62}), "砾栏不盖住体力与交互");
    }
}
void projection_cases()
{
    const Vec3 eye{}, target{0,0,-1};
    const auto center = project_to_canvas({0,0,-10}, eye, target, 640,480);
    expect(center && close(center->x,320) && close(center->y,240), "正前方投影画布中心");
    const float offset = 24 / std::tan(55 * std::numbers::pi_v<float> / 360);
    const auto right = project_to_canvas({1,0,-10}, eye,target,640,480);
    const auto up = project_to_canvas({0,1,-10}, eye,target,640,480);
    expect(right && close(right->x,320 + offset) && close(right->y,240), "正向镜头右方独立针孔结果");
    expect(up && close(up->x,320) && close(up->y,240 - offset), "正向镜头上方独立针孔结果");
    const auto rotated = project_to_canvas({10,0,1},eye,{1,0,0},640,480);
    expect(rotated && close(rotated->x,320 + offset), "右转镜头保持世界右侧方向");
    for (const auto size : {std::array{320,240}, std::array{640,480},
                            std::array{1024,768}, std::array{720,540}})
    {
        const auto result = project_to_canvas({1,1,-10},eye,target,size[0],size[1]);
        expect(result && close(result->x,320 + offset) && close(result->y,240-offset),
               "不同离屏分辨率得到同一640x480逻辑投影");
    }
    expect(!project_to_canvas({0,0,10},eye,target,640,480), "镜头后方不参加HUD避让");
    expect(!project_to_canvas({0,0,0},eye,target,640,480), "零深度不参加HUD避让");
    expect(!project_to_canvas({100,0,-10},eye,target,640,480), "屏外点不参加HUD避让");
    expect(!project_to_canvas({0,0,-10},eye,eye,640,480), "退化镜头安全拒绝");
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float infinity = std::numeric_limits<float>::infinity();
    expect(!project_to_canvas({nan,0,-10},eye,target,640,480), "非有限保护点安全拒绝");
    expect(!project_to_canvas({0,0,-10},{infinity,0,0},target,640,480), "非有限镜头安全拒绝");
    expect(!project_to_canvas({0,0,-10},eye,target,0,480), "零宽目标安全拒绝");
    expect(!project_to_canvas({0,0,-10},eye,target,640,0), "零高目标安全拒绝");
}
std::vector<HudRect> core_landmarks(Game &game, int width, int height)
{
    const Vec3 shoulder = game.state.player + Vec3{0,1.1f,0};
    const float yaw = game.state.camera_yaw, pitch = game.state.camera_pitch;
    const float distance = game.state.camera_distance;
    const Vec3 eye = shoulder + Vec3{std::sin(yaw)*std::cos(pitch)*distance,
                                     std::sin(pitch)*distance,
                                     std::cos(yaw)*std::cos(pitch)*distance};
    Vec3 core = places()[5].position;
    core.y = game.ground_height(core.x,core.z);
    std::vector<Vec3> points{core + Vec3{0,5.99f,1.07f}};
    for (int index=0; index<4; ++index)
    {
        const float angle = index * std::numbers::pi_v<float> * 0.5f;
        points.push_back(core + Vec3{std::sin(angle)*1.58f,3.17f,std::cos(angle)*1.58f});
    }
    std::vector<HudRect> result;
    for (const auto point : points)
    {
        if (const auto projected = project_to_canvas(point,eye,shoulder,width,height))
        {
            result.push_back({projected->x-18,projected->y-18,36,36});
        }
    }
    return result;
}
void core_case(float pitch, float distance, std::size_t expected_visible)
{
    Game game; game.new_game(); game.panel = Panel::None;
    game.state.player = places()[5].position + Vec3{0,0,5.5f};
    game.state.player.y = game.ground_height(game.state.player.x,game.state.player.z);
    game.state.camera_yaw = 0; game.state.camera_pitch=pitch; game.state.camera_distance=distance;
    expect(game.valid_state(game.state), "默认中枢采用合法且输入可达的镜头俯角");
    const auto snapshot = game.encode_snapshot();
    const auto initial = core_landmarks(game,640,480);
    expect(initial.size()==expected_visible, "合法中枢镜头的屏内灯位数量正确");
    expect(overlaps({18,16,314,64},initial.front()), "原始目标栏遮灯的回归输入成立");
    const auto baseline = choose_hud_layout(initial,122,false);
    layout_contract(baseline,122,false);
    for (const auto rect : initial)
    {
        expect(!overlaps(baseline.goal,rect) && !overlaps(baseline.summary,rect) &&
               !overlaps(baseline.companion,rect), "默认灯与缓冲环不被HUD覆盖");
    }
    auto people = initial;
    people.push_back({296,214,48,40});
    people.push_back({297,242,46,48});
    people.push_back({259,288,44,42});
    const auto readable = choose_hud_layout(people,122,false);
    layout_contract(readable,122,false);
    for (const auto rect : people)
    {
        if (overlaps(readable.goal,rect) || overlaps(readable.summary,rect) ||
            overlaps(readable.companion,rect))
        {
            std::fprintf(stderr,"HUD保护失败：goal=(%.1f,%.1f) summary=(%.1f,%.1f) "
                                "companion=(%.1f,%.1f) zone=(%.1f,%.1f,%.1f,%.1f)\n",
                         readable.goal.x,readable.goal.y,readable.summary.x,readable.summary.y,
                         readable.companion.x,readable.companion.y,
                         rect.x,rect.y,rect.width,rect.height);
        }
        expect(!overlaps(readable.goal,rect) && !overlaps(readable.summary,rect) &&
               !overlaps(readable.companion,rect), "默认中枢人物头躯干与砾保持可见");
    }
    for (const auto size : {std::array{640,480},std::array{1024,768},std::array{720,540}})
    {
        const auto landmarks = core_landmarks(game,size[0],size[1]);
        const auto layout = choose_hud_layout(landmarks,122,false);
        expect(same(layout.goal,baseline.goal) && same(layout.summary,baseline.summary) &&
               same(layout.companion,baseline.companion), "三视口中枢HUD选择一致");
    }
    expect(game.encode_snapshot()==snapshot, "投影与HUD查询不改变世界快照");
}
void default_core()
{
    core_case(0.315f,10,5);
    core_case(0.38f,7,4);
}
void layouts()
{
    for (const float height : {0.0f,56.0f,78.0f,122.0f,166.0f})
    {
        const auto plain = choose_hud_layout({},height,false);
        layout_contract(plain,height,false);
        const auto twice = choose_hud_layout({},height,false);
        expect(same(plain.goal,twice.goal) && same(plain.summary,twice.summary) &&
               same(plain.companion,twice.companion), "固定输入选择可重复");
    }
    for (const auto landmark : {HudRect{300,36,40,40}, HudRect{52,30,36,36},
                                HudRect{525,26,36,36},HudRect{260,125,50,35}})
    {
        const std::array landmarks{landmark};
        const auto layout = choose_hud_layout(landmarks,100,false);
        layout_contract(layout,100,false);
        expect(!overlaps(layout.goal,landmark) && !overlaps(layout.summary,landmark) &&
               !overlaps(layout.companion,landmark), "左右屏内保护点避让成功");
    }
    const std::array all_screen{HudRect{0,0,640,480}};
    const auto fallback = choose_hud_layout(all_screen,122,false);
    layout_contract(fallback,122,false);
    const auto repeated = choose_hud_layout(all_screen,122,false);
    expect(same(fallback.goal,repeated.goal) && same(fallback.summary,repeated.summary) &&
           same(fallback.companion,repeated.companion), "无可用空间时稳定保留正文");
    const std::array light{HudRect{300,35,40,40}};
    const auto important = choose_hud_layout(light,122,true);
    layout_contract(important,122,true);
    expect(!overlaps(important.goal,{82,290,476,88}) &&
           !overlaps(important.summary,{82,290,476,88}), "重要通知阅读区保留");
}
int main()
{
    projection_cases(); default_core(); layouts();
    std::printf("{\"checks\":%d,\"failures\":0,\"lower_pitch_core_lights\":5,"
                "\"default_core_lights\":4,\"camera_cases\":2,\"viewports\":3,"
                "\"state_preserved\":true,\"cpu_only\":true}\n",checks);
}
'''


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, default=ROOT / 'build/hud-results.json')
    args = parser.parse_args()
    directory = ROOT / 'build/hud-probe'
    directory.mkdir(parents=True, exist_ok=True)
    source = directory / 'hud-probe.cpp'
    source.write_text(SOURCE)
    binary = directory / 'hud-probe'
    sdk = Path(os.environ.get('GIZLET_SDK_DIR', ROOT / '../../sdk')).resolve()
    paths = ('src/world_geometry.cpp', 'src/world_geometry.hpp', 'src/character_geometry.hpp',
             'src/facility_pose.hpp', 'src/model_geometry.hpp', 'src/scene_hud.hpp', 'src/scene.cpp',
             'src/game.hpp', 'src/game.cpp', 'src/production_content.cpp', 'src/production_content.hpp', 'src/content.hpp', 'src/content.cpp', 'scripts/test_hud.py')
    before = {name: sha256(ROOT / name) for name in paths}
    subprocess.run(shlex.split(os.environ.get('CXX', 'g++')) + [
        '-std=c++23', '-O2', '-Wall', '-Wextra', '-Wpedantic', '-Werror',
        '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections',
        '-I', str(ROOT / 'src'), '-I', str(sdk / 'include'),
        '-isystem', str(sdk / 'third_party/raylib'),
        str(source), str(ROOT / 'src/production_content.cpp'), str(ROOT / 'src/game.cpp'), str(ROOT / 'src/world_geometry.cpp'),
        str(ROOT / 'src/content.cpp'), str(sdk / 'src/math3d.cpp'),
        '-o', str(binary),
    ], check=True)
    result = json.loads(subprocess.check_output([str(binary)], cwd=ROOT, text=True))
    if any(sha256(ROOT / name) != digest for name, digest in before.items()):
        raise RuntimeError('验证期间源码改变，请对稳定输入重新运行')
    result['sources'] = before
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(result, ensure_ascii=False, indent=2) + '\n')
    print(json.dumps(result, ensure_ascii=False))


if __name__ == '__main__':
    main()

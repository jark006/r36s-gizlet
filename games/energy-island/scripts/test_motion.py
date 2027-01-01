#!/usr/bin/env python3
"""P07动作／机械归位的实际Game探针，不替代渲染或实体体验。"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shlex
import subprocess

ROOT = Path(__file__).resolve().parent.parent
SOURCE = r'''
#include "scene_pose.hpp"
#include <cmath>
#include <cstdio>
#include <limits>
#include <stdexcept>
using namespace energy_island;
namespace
{
int checks = 0;
void expect(bool condition, const char *label)
{
    ++checks;
    if (!condition) { throw std::runtime_error(label); }
}
gizlet::Input press(gizlet::Button button)
{
    gizlet::Input input;
    input.held_mask = input.pressed_mask = gizlet::button_bit(button);
    return input;
}
bool equal(const MotionState &a, const MotionState &b)
{
    return a.gait == b.gait && a.sprint == b.sprint && a.tool == b.tool && a.jump == b.jump &&
           a.landing == b.landing && a.tool_phase == b.tool_phase;
}
void finite_pose(const Game &game)
{
    const auto pose = character_pose(game);
    for (float angle : {pose.left_arm,pose.right_arm,pose.left_leg,pose.right_leg,pose.robot_swing})
    {
        expect(std::isfinite(angle) && std::abs(angle) < 2,"四肢与砾姿势有限且幅度有界");
    }
}
void locomotion()
{
    Game game; game.new_game();
    expect(equal(game.motion,{}),"新档无残留动作");
    gizlet::Input walking; walking.move_x = 1;
    const auto original = game.state.player;
    for (int frame=0;frame<5;++frame) { game.update(walking,0.05f); finite_pose(game); }
    expect(distance_xz(original,game.state.player)>0.5f && game.motion.gait==1,
           "实际移动逐步进入完整步态");
    expect(game.motion.sprint==0,"步行不显示疾行幅度");
    const auto after_walk = game.motion;
    auto running=walking; running.held_mask=gizlet::button_bit(gizlet::Button::B);
    game.update(running,0.05f);
    expect(game.motion.sprint>0 && game.motion.sprint<1,"疾行第一帧平滑混入");
    game.update(running,0.05f); game.update(running,0.05f);
    expect(game.motion.sprint==1,"连续疾行进入完整姿势");
    game.update({},0.05f);
    expect(game.motion.gait>0 && game.motion.gait<after_walk.gait,"停步第一帧保留收势");
    for(int frame=0;frame<4;++frame) { game.update({},0.05f); }
    const auto idle=character_pose(game);
    expect(game.motion.gait==0 && game.motion.sprint==0 && idle.left_arm==0 && idle.right_leg==0,
           "停步后归零，不锁在最后摆臂姿势");
    const auto snapshot=game.encode_snapshot();
    game.motion={1,1,1,1,1,1};
    expect(game.encode_snapshot()==snapshot,"所有动作字段不进入快照");
    game.panel=Panel::Pause;
    const auto frozen=game.motion;
    for(int frame=0;frame<15;++frame) { game.update(running,0.05f); }
    expect(equal(game.motion,frozen) && game.encode_snapshot()==snapshot,"菜单冻结动作与世界");
    game.suspend_input();
    expect(equal(game.motion,frozen),"失焦不推进动作混合");
    expect(game.restore_snapshot(snapshot)==LoadStatus::Ok && equal(game.motion,{}),
           "有效读档清理瞬态动作");
    game.panel=Panel::None; game.motion={1,1,1,1,1,1};
    expect(game.perform({CommandType::Return,game.state.last_safe}) && equal(game.motion,{}),
           "安全返回清理旧地点姿势");
    game.motion={1,1,1,1,1,1}; game.state.player={100,0,100}; game.update({},0.05f);
    expect(equal(game.motion,{}) && game.vertical_speed==0,"越界恢复无旧跳跃与工具动作");
}
void blocked_motion()
{
    Game game; game.new_game();
    game.motion.gait=1;
    const auto position=game.state.player;const float phase=game.walk_phase;
    gizlet::Input input;input.move_x=std::numeric_limits<float>::quiet_NaN();
    input.move_y=std::numeric_limits<float>::infinity();
    for(int frame=0;frame<5;++frame) { game.update(input,0.05f); }
    expect(distance_xz(position,game.state.player)<0.00001f && game.motion.gait==0 &&
           game.walk_phase==phase,"无有效位移的异常摇杆不继续走路");
}
void work_and_jump()
{
    Game game;game.new_game();
    game.state.player=nodes()[0].position;
    game.state.player.y=game.ground_height(game.state.player.x,game.state.player.z);
    game.update(press(gizlet::Button::A),0.05f);
    expect(game.collect_progress>0 && game.motion.tool>0 && game.motion.tool<1,"采集平滑抬手");
    for(int frame=0;frame<5;++frame) { game.update({},0.05f); finite_pose(game); }
    expect(game.motion.tool==1,"持续采集进入工具姿势");
    const auto frozen=game.motion;const auto snapshot=game.encode_snapshot();
    game.suspend_input();
    expect(game.collect_progress==0 && equal(game.motion,frozen) && game.encode_snapshot()==snapshot,
           "失焦取消采集但冻结当前姿势，不取得材料");
    game.update({},0.05f);
    expect(game.motion.tool<1 && game.motion.tool>0,"恢复后取消工具动作逐步收势");
    for(int frame=0;frame<4;++frame) { game.update({},0.05f); }
    expect(game.motion.tool==0 && game.state.inventory[0]==0,"收势不补出采集产物");
    game.update(press(gizlet::Button::X),0.05f);
    expect(game.vertical_speed>0 && game.motion.jump>0 && game.motion.jump<1,"小跳依实际速度混合");
    bool landed=false;
    for(int frame=0;frame<30;++frame)
    {
        const float previous=game.vertical_speed;
        game.update({},0.05f);finite_pose(game);
        if(game.vertical_speed==0 &&
           game.state.player.y>game.ground_height(game.state.player.x,game.state.player.z)+0.03f)
        {
            expect(game.motion.jump==1,"跳跃顶点仍保持腾空姿势");
        }
        if(previous!=0 && game.vertical_speed==0 &&
           game.state.player.y<=game.ground_height(game.state.player.x,game.state.player.z)+0.03f)
        {
            expect(game.motion.landing==1,"实际落地触发弯膝收势");landed=true;
        }
    }
    expect(landed && game.motion.jump==0 && game.motion.landing==0,"落地收势结束回到待机");
}
void facilities()
{
    for(int index=2;index<=5;++index)
    {
        Game game;game.new_game();game.state.inventory.fill(100);
        for(auto &place:game.state.places) { place.discovered=true; }
        if(index==5) { for(int place=2;place<=4;++place) { game.state.places[place].repaired=true; } }
        game.state.player=places()[index].position;
        game.state.player.y=game.ground_height(game.state.player.x,game.state.player.z);
        game.state.last_safe=index;game.panel=Panel::Facility;
        expect(facility_restore_progress(game,index)==0 && facility_rotor_angle(game,index)==-0.45f,
               "未修设施保持坏角与门位");
        expect(game.perform({CommandType::Repair,index}),"合法修复只提交一次");
        const auto snapshot=game.encode_snapshot();
        for(int frame=0;frame<60;++frame) { game.update({},0.05f); }
        expect(facility_restore_progress(game,index)==0 && game.encode_snapshot()==snapshot,
               "面板等待不耗尽机械归位");
        game.update(press(gizlet::Button::B),0.05f);
        expect(game.panel==Panel::None && game.repair_flash==1.2f &&
               facility_restore_progress(game,index)==0,"B回世界从坏位开始一次归位");
        float previous=0;
        for(int frame=0;frame<8;++frame)
        {
            game.update({},0.05f);
            const float progress=facility_restore_progress(game,index);
            expect(progress>previous && progress<1 && std::isfinite(facility_rotor_angle(game,index)),
                   "机械件连续前进且角度有限");previous=progress;
        }
        const float angle=facility_rotor_angle(game,index);
        game.panel=Panel::Pause;
        for(int frame=0;frame<20;++frame) { game.update({},0.05f); }
        expect(facility_restore_progress(game,index)==previous && facility_rotor_angle(game,index)==angle,
               "暂停冻结机械归位与正常运动");
        game.suspend_input();
        expect(facility_restore_progress(game,index)==previous,"失焦不重启归位");
        game.panel=Panel::None;
        for(int frame=0;frame<30;++frame) { game.update({},0.05f); }
        expect(facility_restore_progress(game,index)==1 && game.repair_flash==0,"归位完成保持修后状态");
        const auto state=game.encode_snapshot();
        const float before=facility_rotor_angle(game,index);
        game.state.places[index].export_enabled=false;
        expect(facility_restore_progress(game,index)==1 && facility_rotor_angle(game,index)==before,
               "共享停供不撤销本地机械活动");
        expect(game.restore_snapshot(state)==LoadStatus::Ok && facility_restore_progress(game,index)==1,
               "有效读档直接恢复已修姿势而不重播");
    }
    Game game;game.new_game();
    expect(facility_restore_progress(game,-1)==0 && facility_restore_progress(game,kPlaceCount)==0,
           "非法索引有界");
}
}
int main()
{
    try
    {
        locomotion();blocked_motion();work_and_jump();facilities();
        std::printf("{\"checks\":%d,\"facility_workflows\":4,\"passed\":true}\n",checks);
    }
    catch(const std::exception &error)
    {
        std::fprintf(stderr,"动作探针第%d项失败：%s\n",checks,error.what());return 1;
    }
}
'''


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, default=ROOT / 'build/motion-review/results.json')
    args = parser.parse_args()
    work = ROOT / 'build/motion-review'
    work.mkdir(parents=True, exist_ok=True)
    source = work / 'probe.cpp'
    source.write_text(SOURCE)
    sdk = Path(os.environ.get('GIZLET_SDK_DIR', str(ROOT / '../../sdk'))).resolve()
    paths = [ROOT / 'src' / name for name in (
        'world_geometry.cpp', 'world_geometry.hpp', 'character_geometry.hpp', 'model_geometry.hpp',
        'game.cpp', 'production_content.cpp', 'game.hpp', 'scene_pose.hpp', 'content.cpp', 'content.hpp', 'facility_pose.hpp')]
    paths.append(sdk / 'src/math3d.cpp')
    before = {str(path): sha256(path) for path in paths}
    binary = work / 'probe'
    subprocess.run(shlex.split(os.environ.get('CXX', 'g++')) + [
        '-std=c++23', '-O2', '-Wall', '-Wextra', '-Wpedantic', '-Werror',
        '-I', str(ROOT / 'src'), '-I', str(sdk / 'include'),
        '-isystem', str(sdk / 'third_party/raylib'), str(source),
        str(ROOT / 'src/production_content.cpp'), str(ROOT / 'src/game.cpp'), str(ROOT / 'src/world_geometry.cpp'),
        str(ROOT / 'src/content.cpp'), str(sdk / 'src/math3d.cpp'),
        '-o', str(binary)], check=True)
    rules = json.loads(subprocess.check_output([str(binary)], cwd=ROOT, text=True))
    if any(sha256(Path(path)) != digest for path, digest in before.items()):
        raise RuntimeError('实际编译输入在验证期间变化，请对稳定输入重新运行')
    result = {'scope': '实际Game与纯姿势辅助，不含GPU、音频、实体按键或体验',
              'rules': rules, 'input_sha256': before}
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(result, ensure_ascii=False, indent=2) + '\n')
    print(f'P07动作／归位通过：{rules["checks"]}项，4设施；不代表真机')
    print(args.output)


if __name__ == '__main__':
    main()

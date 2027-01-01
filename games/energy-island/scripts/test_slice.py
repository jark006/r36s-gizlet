#!/usr/bin/env python3
"""P07实际规则独立探针；不依赖内置自测，不代表渲染、音频或真机体验。"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shlex
import subprocess

ROOT = Path(__file__).resolve().parent.parent

SOURCE = r'''
#include "game.hpp"
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <string_view>
using namespace energy_island;
namespace
{
int checks = 0;
void expect(bool value, const char *label)
{
    ++checks;
    if (!value) { throw std::runtime_error(label); }
}
gizlet::Input press(gizlet::Button button)
{
    gizlet::Input input;
    input.held_mask = input.pressed_mask = gizlet::button_bit(button);
    return input;
}
void at_place(Game &game, int index)
{
    game.state.player = places()[index].position;
    game.state.player.y = game.ground_height(game.state.player.x,game.state.player.z);
}
std::string joined(const Game &game)
{
    std::string text;
    for (const auto &line : game.companion_lines()) { text += line + '\n'; }
    return text;
}
void quote(std::string_view text)
{
    std::putchar('"');
    for (unsigned char c : text)
    {
        if (c == '"' || c == '\\') { std::putchar('\\'); std::putchar(c); }
        else if (c == '\n') { std::fputs("\\n",stdout); }
        else if (c == '\r') { std::fputs("\\r",stdout); }
        else if (c == '\t') { std::fputs("\\t",stdout); }
        else if (c < 32) { std::printf("\\u%04x",c); }
        else { std::putchar(c); }
    }
    std::putchar('"');
}
Game repair_fixture(int index, CommandType command = CommandType::Repair)
{
    Game game; game.new_game();
    game.state.inventory.fill(100);
    for (auto &place : game.state.places) { place.discovered = true; }
    if (index == 5)
    {
        for (int place = 2; place <= 4; ++place) { game.state.places[place].repaired = true; }
    }
    game.state.last_safe = index;
    at_place(game,index);
    game.panel = Panel::Facility; game.target = {TargetKind::Place,index};
    game.selection = command == CommandType::Shelter ? 1 : command == CommandType::Press ? 2 : 0;
    expect(game.valid_state(game.state),"修复输入必须是完整有效State");
    return game;
}
void companion_tests(bool chinese, std::string &unread, std::string &read)
{
    Game game; game.new_game(); game.chinese = chinese;
    const auto initial = game.encode_snapshot();
    unread = joined(game);
    expect(!unread.empty() && game.encode_snapshot() == initial,"砾笔记只读");
    for (int index = 1; index < kPlaceCount; ++index)
    {
        expect(unread.find(chinese ? places()[index].zh : places()[index].en) == std::string::npos,
               "新档不显示未发现地方的回应");
    }
    const std::string accident = chinese ? "抽走本地储备" : "drained local reserves";
    for (unsigned record : {0u,1u,3u})
    {
        game.state.read_records = 1u << record;
        expect(joined(game).find(accident) == std::string::npos,"其他记录不解锁水位事故事实");
    }
    game.state.read_records = 1u << 2;
    read = joined(game);
    expect(read.find(accident) != std::string::npos,"已读水位记录承认已知事故");
    game.state.read_records = 0;
    expect(joined(game).find(chinese ? "云岚与岛民都平安" : "Yun Lan and the islanders are safe") ==
               std::string::npos,"未见结尾不泄露回答");
    for (int index = 2; index <= 5; ++index)
    {
        game.state.places[index].discovered = true;
        game.state.places[index].repaired = true;
    }
    game.state.ending_seen = true;
    expect(joined(game).find(chinese ? "云岚与岛民都平安" : "Yun Lan and the islanders are safe") !=
               std::string::npos,"结尾后承认回答");
    game.panel = Panel::Journal; game.tab = 1; game.selection = 5;
    const auto before = game.encode_snapshot();
    game.update(press(gizlet::Button::A),0.05f);
    expect(game.panel == Panel::Companion,"砾页使用selection5");
    game.update(press(gizlet::Button::Down),0.05f);
    for (int frame = 0; frame < 60; ++frame) { game.update({},0.05f); }
    expect(game.encode_snapshot() == before,"砾阅读与滚动冻结世界且不改快照");
    game.update(press(gizlet::Button::B),0.05f);
    expect(game.panel == Panel::Journal && game.tab == 1 && game.selection == 5,
           "砾页返回原笔记入口");
    for (int record = 0; record < 4; ++record)
    {
        game.state.read_records = 1u << record;
        game.panel = Panel::Journal; game.tab = 1; game.selection = record + 1;
        game.update(press(gizlet::Button::A),0.05f);
        expect(game.panel == Panel::Record && game.target.index == record,"旧四记录索引保留");
    }
    game.panel = Panel::Journal; game.tab = 1; game.selection = 0;
    game.update(press(gizlet::Button::A),0.05f);
    expect(game.panel == Panel::Intro && game.page == 100,"原开场回看索引保留");
    game.new_game(); game.state.hints = false;
    at_place(game,0); game.perform({CommandType::Rest,0});
    expect(game.companion_notice.empty() && game.companion_notice_time == 0,
           "关闭提示不生成自动砾回应");
    expect(!joined(game).empty(),"关闭提示仍能主动查砾笔记");
    game.new_game(); game.panel = Panel::None; at_place(game,2);
    expect(!game.state.places[2].discovered,"建立首次发现前状态");
    const auto generation = game.state.generation;
    game.update({},0.02f);
    expect(game.state.places[2].discovered && game.state.generation == generation + 1 &&
           !game.companion_notice.empty(),"首次发现提交事实并发短回应");
    expect(game.companion_notice.find(accident) == std::string::npos,
           "首次发现回应不泄露未读水位事故");
    const auto notice_time = game.companion_notice_time;
    game.update({},0.02f);
    expect(game.companion_notice_time < notice_time,"回访不每帧重置首次短回应");
    const auto discovered_snapshot = game.encode_snapshot();
    expect(game.restore_snapshot(discovered_snapshot) == LoadStatus::Ok,"已发现档有效恢复");
    game.panel = Panel::None; game.update({},0.02f);
    expect(game.companion_notice.empty(),"读档回访不虚构首次发现回应");
    game.new_game(); game.state.hints = false; game.panel = Panel::None; at_place(game,2);
    game.update({},0.02f);
    expect(game.state.places[2].discovered && game.companion_notice.empty(),
           "关闭提示仍发现地方，不发自动回应");
    game.state.hints = true; game.perform({CommandType::Rest,2});
    expect(!game.companion_notice.empty(),"安全休息可回应");
    game.state.hints = false; game.update({},0.02f);
    expect(game.companion_notice.empty() && game.companion_notice_time == 0,
           "关闭提示清旧自动回应");
}
void repair_tests(int index, CommandType command)
{
    auto game = repair_fixture(index,command);
    const auto generation = game.state.generation;
    const auto event = game.update(press(gizlet::Button::A),0.05f);
    expect(event.repaired && !event.repair_started,"确认只有一次修复事务，声音等待世界");
    expect(game.state.generation == generation + 1,"确认提交一代");
    expect(game.repair_place == index && game.repair_flash == 0,"实际地点正确且面板待反馈");
    const auto snapshot = game.encode_snapshot();
    const auto companion_time = game.companion_notice_time;
    for (int frame = 0; frame < 100; ++frame)
    {
        expect(!game.update({},0.05f).repair_started,"面板不消费待反馈");
    }
    expect(game.encode_snapshot() == snapshot && game.repair_flash == 0 &&
           game.companion_notice_time == companion_time,"面板保留世界和瞬态剩余");
    const auto started = game.update(press(gizlet::Button::B),0.05f);
    expect(game.panel == Panel::None && started.repair_started &&
           std::abs(game.repair_flash - 1.2f) < 0.00001f,"B返回帧开始完整1.2秒反馈");
    expect(game.encode_snapshot() == snapshot,"呈现不再次提交世界");
    expect(!game.perform({command,index}) && game.encode_snapshot() == snapshot,
           "重复修复失败，不重新扣料");
    const auto remaining = game.repair_flash;
    expect(!game.update(press(gizlet::Button::Start),0.05f).repair_started,"暂停不重新发开始");
    for (int frame = 0; frame < 60; ++frame) { game.update({},0.05f); }
    expect(game.repair_flash == remaining,"已开始反馈暂停保持剩余");
    game.suspend_input();
    expect(game.repair_flash == remaining,"失焦输入暂停不清反馈");
    expect(!game.update(press(gizlet::Button::Start),0.05f).repair_started,"恢复不重播");
    for (int frame = 0; frame < 80; ++frame)
    {
        expect(!game.update({},0.02f).repair_started,"后续世界不重复开始");
    }
    expect(game.repair_flash == 0,"反馈正常结束");
}
void cleanup_tests()
{
    auto pending = []()
    {
        auto game = repair_fixture(2);
        expect(game.update(press(gizlet::Button::A),0.05f).repaired,"建立待反馈");
        return game;
    };
    auto game = pending();
    const auto saved = game.encode_snapshot();
    expect(game.restore_snapshot("broken") == LoadStatus::Corrupt && game.encode_snapshot() == saved,
           "坏读档保持权威State");
    expect(game.restore_snapshot("ENERGY_ISLAND 9 1 0 0 0\n") == LoadStatus::Future &&
           game.encode_snapshot() == saved,"未来档保持权威State");
    expect(game.update(press(gizlet::Button::B),0.05f).repair_started,"坏读档不丢待反馈");
    game = pending();
    const auto valid = game.encode_snapshot();
    expect(game.restore_snapshot(valid) == LoadStatus::Ok,"有效档可恢复");
    expect(game.state.places[2].repaired && game.repair_place == -1 && game.repair_flash == 0,
           "有效档保留成果并清新鲜反馈");
    game.panel = Panel::None;
    expect(!game.update({},0.05f).repair_started,"有效重读不重播修复");
    game = pending(); game.panel = Panel::Pause; game.selection = 3;
    game.update(press(gizlet::Button::A),0.05f);
    expect(game.panel == Panel::Title && game.repair_place == -1 && game.repair_flash == 0,
           "返回标题清瞬态");
    game = pending(); game.new_game();
    expect(game.repair_place == -1 && game.repair_flash == 0 && game.companion_notice.empty(),
           "新档清瞬态");
    game = pending(); game.state.last_safe = 0;
    expect(game.perform({CommandType::Return,0}),"安全返回可执行");
    expect(game.state.places[2].repaired && game.repair_place == -1 && game.repair_flash == 0,
           "安全返回清过时反馈而保留修复");
    game = pending(); game.panel = Panel::None;
    game.state.player = {200,-2,200};
    const auto recovery = game.update({},0.05f);
    expect(recovery.rescued && !recovery.repair_started && recovery.ambient_place == -1,
           "恢复同帧取消过时修复音与地方音");
    expect(game.repair_place == -1 && game.repair_flash == 0 && game.state.places[2].repaired,
           "失误恢复保留永久成果，清过时反馈");
    auto failed = repair_fixture(2); failed.state.inventory.fill(0);
    expect(!failed.update(press(gizlet::Button::A),0.05f).repaired,"缺料确认失败");
    expect(!failed.update(press(gizlet::Button::B),0.05f).repair_started &&
           failed.repair_place == -1 && failed.repair_flash == 0,"失败不生成成功反馈");
    game = repair_fixture(2); game.panel = Panel::None;
    expect(game.perform({CommandType::Repair,2}),"连续API首项有效");
    at_place(game,3); expect(game.perform({CommandType::Repair,3}),"连续API后项有效");
    expect(game.update({},0.05f).repair_started && game.repair_place == 3,"连续API只呈现最后地点");
}
void presentation_priority_tests()
{
    auto game = repair_fixture(2);
    expect(game.update(press(gizlet::Button::A),0.05f).repaired,"建立修复与砾回应");
    expect(game.update(press(gizlet::Button::B),0.05f).repair_started,"开始修复反馈");
    game.notice.clear(); game.notice_time = 0;
    const float full = game.companion_notice_time;
    expect(full > 0 && !game.companion_notice.empty(),"砾有完整待阅读时间");
    for (int frame = 0; frame < 50; ++frame)
    {
        game.update({},0.01f);
        expect(game.repair_flash > 0 && game.companion_notice_time == full,
               "修复画面优先，不消耗砾阅读时间");
    }
    game.notice = "Save failed; progress kept."; game.notice_time = 2;
    for (int frame = 0; frame < 39; ++frame)
    {
        game.update({},0.05f);
        expect(game.notice_time > 0 && game.companion_notice_time == full,
               "重要全局通知优先，砾时间保持");
    }
    expect(game.repair_flash == 0 && !game.companion_notice.empty(),
           "修复结束后全局通知仍保留砾待阅读");
    for (int frame = 0; frame < 3; ++frame) { game.update({},0.05f); }
    expect(game.notice_time == 0 && game.companion_notice_time < full &&
           game.companion_notice_time > full - 0.2f,"竞争结束后开始砾完整阅读计时");
    game.panel = Panel::Journal;
    const auto snapshot = game.encode_snapshot();
    const float remaining = game.companion_notice_time;
    for (int frame = 0; frame < 100; ++frame) { game.update({},0.05f); }
    expect(game.encode_snapshot() == snapshot && game.companion_notice_time == remaining,
           "笔记面板冻结世界和砾剩余");
    game.update(press(gizlet::Button::B),0.05f); game.update({},0.01f);
    expect(game.companion_notice_time < remaining,"返回世界后继续砾剩余");
    const float competing = game.companion_notice_time;
    game.notice = "Saving..."; game.notice_time = 1;
    for (int frame = 0; frame < 20; ++frame) { game.update({},0.04f); }
    expect(game.companion_notice_time == competing,"新全局通知不消耗已开始砾阅读时间");
    game.notice.clear(); game.notice_time = 0; game.update({},0.01f);
    expect(game.companion_notice_time < competing,"通知结束恢复剩余，不重置为新回应");
}
void warning_tests()
{
    auto fixture = [](int hazard,float distance,float seconds)
    {
        Game game; game.new_game(); game.panel = Panel::None;
        game.state.player = hazards()[hazard].position + gizlet::Vec3{distance,0,0};
        game.state.player.y = game.ground_height(game.state.player.x,game.state.player.z);
        game.state.game_seconds = seconds;
        return game;
    };
    for (int index = 0; index < 2; ++index)
    {
        auto game = fixture(index,7.99f,1.95f);
        expect(!game.update({},0.04f).warning,"先兆窗口之前无声");
        expect(game.update({},0.02f).warning,"进入先兆近处一次");
        expect(!game.update({},0.02f).warning,"同周期不每帧重播");
        game.state.player.x += 1;
        expect(!game.update({},0.02f).warning,"离开近距不发声");
        game.state.player.x -= 1;
        expect(!game.update({},0.02f).warning,"同周期重新靠近不重播");
        game.suspend_input(); expect(!game.update({},0.02f).warning,"失焦恢复不清周期锁存");
        game.state.game_seconds = 7.5f;
        expect(game.update({},0.02f).warning,"新周期中途靠近可提示");
        auto far = fixture(index,8.01f,2.5f);
        expect(!far.update({},0.02f).warning,"8米外不发声");
        auto boundary = fixture(index,8,2.5f);
        expect(boundary.update({},0.02f).warning,"8米边界可提示");
        auto active = fixture(index,7.99f,3);
        expect(!active.update({},0.02f).warning,"活跃期不补先兆声");
        auto panel = fixture(index,7.99f,2.5f); panel.panel = Panel::Journal;
        const auto before = panel.encode_snapshot();
        for (int frame = 0; frame < 100; ++frame) { expect(!panel.update({},0.05f).warning,"面板无先兆事件"); }
        expect(panel.encode_snapshot() == before,"面板不推进危险周期");
        panel.update(press(gizlet::Button::B),0.05f);
        expect(panel.update({},0.01f).warning,"首次实际世界推进可提示");
        auto no_tick = fixture(index,7.99f,2.5f);
        expect(!no_tick.update({},0).warning && !no_tick.update({},-1).warning,
               "无世界步长不触发先兆");
    }
}
void ambient_tests()
{
    auto fixture = [](int place)
    {
        Game game; game.new_game(); game.panel = Panel::None;
        for (int index = 2; index <= 4; ++index) { game.state.places[index] = {true,true,false}; }
        game.state.last_safe = place; at_place(game,place);
        return game;
    };
    for (int place = 2; place <= 4; ++place)
    {
        auto game = fixture(place);
        expect(game.update({},0.01f).ambient_place == place,"选择最近已修地方");
        for (int frame = 0; frame < 49; ++frame) { expect(game.update({},0.05f).ambient_place == -1,"2.5秒内不重播地方音"); }
        int emitted = 0;
        for (int frame = 0; frame < 10; ++frame) { emitted += game.update({},0.05f).ambient_place == place; }
        expect(emitted == 1,"冷却结束一次地方音");
        game.state.muted = true;
        for (int frame = 0; frame < 55; ++frame) { game.update({},0.05f); }
        expect(game.state.places[place].repaired && game.valid_state(game.state),"禁音不损坏规则");
        auto stopped = fixture(place);
        stopped.state.places[place].export_enabled = false;
        expect(stopped.update({},0.01f).ambient_place == place,"停供保留本地基础声景");
        auto missing = fixture(place); missing.state.places[place].repaired = false;
        expect(missing.update({},0.01f).ambient_place == -1,"未修地方不发基础活动声");
        auto far = fixture(place);
        far.state.player.x += 14.01f;
        expect(far.update({},0.01f).ambient_place == -1,"14米外无地方音");
        auto near = fixture(place);
        near.state.player.x += 13.99f;
        expect(near.update({},0.01f).ambient_place == place,"14米内地方音");
    }
    auto game = fixture(2);
    expect(game.update({},0.01f).ambient_place == 2,"建立全局地方音冷却");
    at_place(game,3);
    expect(game.update({},0.01f).ambient_place == -1,"切地点不绕过冷却");
    game.panel = Panel::Journal; const auto before = game.encode_snapshot();
    for (int frame = 0; frame < 100; ++frame) { expect(game.update({},0.05f).ambient_place == -1,"面板无地方音事件"); }
    expect(game.encode_snapshot() == before,"面板冻结地方音世界时钟");
}
}
int main()
{
    try
    {
        std::string zh_unread,zh_read,en_unread,en_read;
        companion_tests(true,zh_unread,zh_read); companion_tests(false,en_unread,en_read);
        for (int place = 2; place <= 5; ++place) { repair_tests(place,CommandType::Repair); }
        repair_tests(0,CommandType::Shelter); repair_tests(0,CommandType::Press);
        cleanup_tests(); presentation_priority_tests(); warning_tests(); ambient_tests();
        std::printf("{\"checks\":%d,\"companion_languages\":2,\"repair_workflows\":6,\"warning_hazards\":2,\"ambient_places\":3,\"passed\":true,\"companion_texts\":{",checks);
        std::fputs("\"zh_unread\":",stdout); quote(zh_unread);
        std::fputs(",\"zh_read\":",stdout); quote(zh_read);
        std::fputs(",\"en_unread\":",stdout); quote(en_unread);
        std::fputs(",\"en_read\":",stdout); quote(en_read);
        std::fputs("}}\n",stdout);
    }
    catch (const std::exception &error)
    {
        std::fprintf(stderr,"P07独立规则失败（第%d项）：%s\n",checks,error.what());
        return 1;
    }
}
'''


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, default=ROOT / 'build/slice-current-review/results.json')
    parser.add_argument('--prepare-only', action='store_true', help='只写出探针，不编译或声称通过')
    args = parser.parse_args()
    work = ROOT / 'build/slice-current-review'
    work.mkdir(parents=True, exist_ok=True)
    probe_source = work / 'probe.cpp'
    probe_source.write_text(SOURCE)
    if args.prepare_only:
        print(f'P07探针已准备，尚未编译／运行：{probe_source}')
        return
    sdk = Path(os.environ.get('GIZLET_SDK_DIR', str(ROOT / '../../sdk'))).resolve()
    binary = work / 'probe'
    compiler = shlex.split(os.environ.get('CXX', 'g++'))
    compiled_paths = [ROOT / 'src' / name for name in (
        'world_geometry.cpp', 'world_geometry.hpp', 'character_geometry.hpp', 'facility_pose.hpp',
        'model_geometry.hpp', 'game.cpp', 'production_content.cpp', 'game.hpp', 'content.cpp', 'content.hpp')]
    compiled_paths.extend([sdk / 'src/math3d.cpp', sdk / 'include/gizlet/input.hpp'])
    before = {path: sha256(path) for path in compiled_paths}
    subprocess.run(compiler + [
        '-std=c++23', '-O2', '-Wall', '-Wextra', '-Wpedantic', '-Werror',
        '-I', str(ROOT / 'src'), '-I', str(sdk / 'include'),
        '-isystem', str(sdk / 'third_party/raylib'), str(probe_source),
        str(ROOT / 'src/production_content.cpp'), str(ROOT / 'src/game.cpp'), str(ROOT / 'src/world_geometry.cpp'),
        str(ROOT / 'src/content.cpp'), str(sdk / 'src/math3d.cpp'),
        '-o', str(binary),
    ], check=True)
    rules = json.loads(subprocess.check_output([str(binary)], cwd=ROOT, text=True))
    if any(sha256(path) != digest for path, digest in before.items()):
        raise RuntimeError('实际编译输入在检查期间变化，请对稳定输入重新运行')
    paths = ['src/world_geometry.cpp', 'src/world_geometry.hpp', 'src/character_geometry.hpp',
             'src/facility_pose.hpp', 'src/model_geometry.hpp', 'src/game.cpp', 'src/production_content.cpp', 'src/production_content.hpp', 'src/game.hpp',
             'src/content.cpp', 'src/content.hpp', 'src/main.cpp', 'scripts/test_slice.py']
    result = {'scope': '实际C++ Game/Content规则，不含Scene、真实音频或设备',
              'rules': rules, 'input_sha256': {path: sha256(ROOT / path) for path in paths},
              'audio_integration_requires_separate_review': True}
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(result, ensure_ascii=False, indent=2) + '\n')
    print(f'P07独立规则通过：{rules["checks"]}项检查，2语言／6修复流程／2危险／3地方；不代表真机')
    print(args.output)


if __name__ == '__main__':
    main()

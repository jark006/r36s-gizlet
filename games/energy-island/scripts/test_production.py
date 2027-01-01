#!/usr/bin/env python3
"""P08任务与居民记录独立规则检查；不替代画面、实体操作或真机验收。"""

import argparse
import hashlib
import json
import os
from pathlib import Path
import shlex
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parent.parent
EVIDENCE = ROOT / '../../docs/energy-island/p08/evidence'
LEGACY = ROOT / '../../docs/energy-island/p07/evidence/device-build-cost/reuse/frame-cost-after-03-replay-profile-off-final.save'

SOURCE = r'''
#include "game.hpp"
#include "production_content.hpp"
#include <algorithm>
#include <array>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
using namespace energy_island;
namespace
{
int checks = 0;
void expect(bool value, const char *label)
{
    ++checks;
    if (!value)
    {
        throw std::runtime_error(label);
    }
}
gizlet::Input press(gizlet::Button button)
{
    gizlet::Input input;
    input.held_mask = input.pressed_mask = gizlet::button_bit(button);
    return input;
}
std::string join(const std::vector<std::string> &lines)
{
    std::string result;
    for (const auto &line : lines)
    {
        result += line + '\n';
    }
    return result;
}
Game fixture(bool chinese)
{
    Game game;
    game.new_game();
    game.chinese = chinese;
    game.state.inventory.fill(100);
    return game;
}
void at_place(Game &game, int index)
{
    game.state.places[index].discovered = true;
    game.state.player = places()[index].position;
    game.state.player.y = game.ground_height(game.state.player.x, game.state.player.z);
    game.state.last_safe = index;
}
bool is_complete(const StoryTask &task, bool chinese)
{
    if (task.id == "N00_return")
    {
        return task.status == (chinese ? "已抵达" : "Arrived");
    }
    if (task.id == "N40_truth")
    {
        return task.status == (chinese ? "已知真相" : "Understood");
    }
    if (task.id == "N60_reply")
    {
        return task.status == (chinese ? "已看完" : "Reply read");
    }
    return task.status == (chinese ? "已完成" : "Complete");
}
void inspect(Game &game)
{
    const auto before = game.encode_snapshot();
    expect(!before.empty(), "内容查询输入必须是完整有效档");
    const auto tasks = story_tasks(game);
    constexpr std::array<std::string_view, 8> ids{
        "N00_return", "N10_sun", "N20_wind", "N30_tide", "N40_truth", "N50_share",
        "N60_reply", "N70_home"};
    for (std::size_t index = 0; index < ids.size(); ++index)
    {
        expect(tasks[index].id == ids[index], "八任务ID与故事节拍保持稳定");
        expect(!tasks[index].title.empty() && !tasks[index].status.empty(), "任务具有名称与状态");
        expect(tasks[index].place >= -1 && tasks[index].place < kPlaceCount,
               "任务标记指向有效地点或明确没有单一地点");
        expect(!tasks[index].lines.empty(), "任务有可浏览的行动说明");
    }
    for (int index = 0; index < 4; ++index)
    {
        const auto lines = record_story(game, index);
        expect(lines.size() >= 3, "四记录具有独立正文与现场信息");
        expect(lines.front().find(game.chinese ? records()[index].zh : records()[index].en) !=
                   std::string::npos,
               "四记录标题保留已有身份");
    }
    expect(!opening_story(game).empty(), "正式开场可阅读");
    expect(!ending_story(game, 0).empty() && !ending_story(game, 1).empty(), "正式回应保留两页");
    expect(game.encode_snapshot() == before, "所有内容查询只读且不制造任务奖励");
    expect(before.starts_with("ENERGY_ISLAND 1 1 "), "正式内容仍使用schema1/content1");
}
void sequence_tests(bool chinese)
{
    std::array<int, 3> order{2, 3, 4};
    do
    {
        auto game = fixture(chinese);
        inspect(game);
        const auto initial = story_tasks(game);
        expect(is_complete(initial[0], chinese), "新档抵达渡口事实已成立");
        expect(!is_complete(initial[4], chinese), "未发现中枢未读事故不提前认定真相");
        expect(!is_complete(initial[6], chinese), "新档不能提前完成远方回应");
        at_place(game, 5);
        const auto early = game.encode_snapshot();
        expect(is_complete(story_tasks(game)[4], chinese), "提前发现中枢即可查看安全真相");
        expect(!game.perform({CommandType::Repair, 5}), "地方未齐不能修复中枢");
        expect(game.encode_snapshot() == early, "提前中枢失败不扣费不改档");
        for (int place : order)
        {
            at_place(game, place);
            inspect(game);
            expect(!is_complete(story_tasks(game)[place - 1], chinese), "发现地方不冒充完成修复");
            const auto inventory = game.state.inventory;
            expect(game.perform({CommandType::Repair, place}), "六种地方顺序均能真实修复");
            for (int item = 0; item < kItemCount; ++item)
            {
                expect(game.state.inventory[item] == inventory[item] - places()[place].cost[item],
                       "任务内容不引入额外奖励或额外扣料");
            }
            expect(is_complete(story_tasks(game)[place - 1], chinese), "地方任务承认刚提交的修复事实");
            expect(game.state.read_records == 0, "地方修复不自动读取可选记录");
        }
        at_place(game, 5);
        expect(game.perform({CommandType::Repair, 5}), "不读记录不升级营地也能完成中枢");
        expect(is_complete(story_tasks(game)[5], chinese), "共享任务承认中枢修复");
        expect(!is_complete(story_tasks(game)[6], chinese), "已修中枢不等于确认回应");
        inspect(game);
        expect(game.perform({CommandType::Ending}), "无记录前置仍可确认故事结尾");
        expect(is_complete(story_tasks(game)[6], chinese), "回应只在确认后完成");
        const auto finished = game.encode_snapshot();
        expect(!game.perform({CommandType::Ending}), "重复回应不再提交或奖励");
        expect(game.encode_snapshot() == finished, "重复回应保持同代原料与成果");
        inspect(game);
    }
    while (std::next_permutation(order.begin(), order.end()));
}
void record_tests(bool chinese)
{
    for (int record = 0; record < 4; ++record)
    {
        auto game = fixture(chinese);
        const auto original = join(record_story(game, record));
        at_place(game, static_cast<int>(records()[record].region));
        game.state.player = records()[record].position;
        game.state.player.y = game.ground_height(game.state.player.x, game.state.player.z);
        const auto inventory = game.state.inventory;
        expect(game.perform({CommandType::ReadRecord, record}), "四记录都能在现场独立读取");
        expect(game.state.inventory == inventory, "可选居民记录不发放或消耗推进材料");
        expect(game.state.read_records == (1u << record), "读取只提交对应旧记录位");
        const auto read = game.encode_snapshot();
        inspect(game);
        expect(!game.perform({CommandType::ReadRecord, record}), "重复记录不重复提交");
        expect(game.encode_snapshot() == read, "重复阅读保持原快照");
        if (record < 3)
        {
            const int place = record + 2;
            at_place(game, place);
            expect(game.perform({CommandType::Repair, place}), "先读记录后修设施仍可推进");
            const auto repaired = join(record_story(game, record));
            expect(repaired != original, "每份地方记录具有自己的修后回访正文");
            const bool exporting = game.state.places[place].export_enabled;
            game.state.places[place].export_enabled = !exporting;
            const auto stopped = join(record_story(game, record));
            expect(stopped != repaired, "居民回访文本承认当前地方共享出口状态");
            expect(game.state.places[place].repaired, "当前停供不撤销历史修复");
        }
        auto ended = game;
        for (int place = 2; place <= 5; ++place)
        {
            ended.state.places[place].discovered = true;
            ended.state.places[place].repaired = true;
        }
        ended.state.ending_seen = true;
        const auto after = join(record_story(ended, record));
        expect(after != join(record_story(game, record)), "四记录都有联系恢复后的独特回访结果");
        inspect(ended);
    }
    auto game = fixture(chinese);
    game.state.read_records = 1u << 2;
    expect(is_complete(story_tasks(game)[4], chinese), "读水位记录也能理解事故事实");
    for (unsigned record : {0u, 1u, 3u})
    {
        game.state.read_records = 1u << record;
        expect(!is_complete(story_tasks(game)[4], chinese), "其他居民记录不伪造水位事故已知");
    }
}
void journal_tests(bool chinese)
{
    auto game = fixture(chinese);
    game.panel = Panel::Journal;
    game.tab = 3;
    game.update(press(gizlet::Button::R1), 0.05f);
    expect(game.panel == Panel::Journal && game.tab == 4, "能源右翻进入正式任务页");
    expect(game.panel_action_count() == 8, "任务页提供八项稳定节拍");
    const auto tasks = story_tasks(game);
    for (int task = 0; task < 8; ++task)
    {
        game.panel = Panel::Journal;
        game.tab = 4;
        game.selection = task;
        const auto before = game.encode_snapshot();
        game.update(press(gizlet::Button::A), 0.05f);
        expect(game.panel == Panel::Task && game.page == task, "确认打开选中任务详情");
        expect(game.panel_action_count() == 0, "任务详情使用完整滚动阅读区域");
        expect(!game.panel_lines().empty(), "任务详情真实面板具有正文");
        game.update(press(gizlet::Button::Down), 0.05f);
        expect(game.text_scroll > 0, "任务详情支持向下滚动");
        for (int frame = 0; frame < 8; ++frame)
        {
            game.update({}, 0.05f);
        }
        expect(game.encode_snapshot() == before, "任务阅读与等待冻结世界且保持快照");
        game.update(press(gizlet::Button::B), 0.05f);
        expect(game.panel == Panel::Journal && game.tab == 4 && game.selection == task,
               "返回保留任务页和原选择");
        game.update(press(gizlet::Button::A), 0.05f);
        State expected = game.state;
        if (tasks[task].place >= 0)
        {
            expected.pinned_place = expected.pinned_place == tasks[task].place
                                        ? -1 : tasks[task].place;
            ++expected.generation;
        }
        game.update(press(gizlet::Button::A), 0.05f);
        auto reference = game;
        reference.state = expected;
        expect(game.encode_snapshot() == reference.encode_snapshot(), "任务确认只切换原有地点标记");
    }
    game.panel = Panel::Journal;
    game.tab = 4;
    game.update(press(gizlet::Button::R1), 0.05f);
    expect(game.tab == 0, "五页右翻回地图");
    game.update(press(gizlet::Button::L1), 0.05f);
    expect(game.tab == 4, "地图左翻回任务页");
    for (int record = 0; record < 4; ++record)
    {
        game.state.read_records = 1u << record;
        game.panel = Panel::Journal;
        game.tab = 1;
        game.selection = record + 1;
        game.update(press(gizlet::Button::A), 0.05f);
        expect(game.panel == Panel::Record && game.target.index == record && game.page == 100,
               "四居民记录的旧笔记索引保持可回看");
        const auto body = record_story(game, record);
        const auto visible = game.panel_lines();
        expect(std::search(visible.begin(), visible.end(), body.begin(), body.end()) != visible.end(),
               "实际记录面板使用完整正式居民文本");
        game.update(press(gizlet::Button::B), 0.05f);
        expect(game.panel == Panel::Journal && game.tab == 1 && game.selection == record + 1,
               "正式居民记录返回原入口");
    }
    game.panel = Panel::Journal;
    game.tab = 1;
    game.selection = 5;
    game.update(press(gizlet::Button::A), 0.05f);
    expect(game.panel == Panel::Companion, "砾的既有笔记入口仍在selection5");
    game.update(press(gizlet::Button::B), 0.05f);
    expect(game.panel == Panel::Journal && game.tab == 1 && game.selection == 5,
           "砾笔记返回旧索引");
}
void legacy_tests(const char *path)
{
    std::ifstream input(path, std::ios::binary);
    expect(static_cast<bool>(input), "可读取历史同源真机完整存档样本");
    const std::string text{std::istreambuf_iterator<char>{input}, std::istreambuf_iterator<char>{}};
    Game game;
    expect(game.restore_snapshot(text) == LoadStatus::Ok, "P08能直接恢复旧content1真机存档");
    expect(game.encode_snapshot() == text, "旧真机存档不改写身份、原料或任何事实");
    for (bool chinese : {true, false})
    {
        game.chinese = chinese;
        inspect(game);
        expect(is_complete(story_tasks(game)[6], chinese), "历史结尾档具有已完成回应");
    }
}
}
int main(int argc, char **argv)
{
    try
    {
        expect(argc == 2, "需要真实历史存档参数");
        for (bool chinese : {true, false})
        {
            sequence_tests(chinese);
            record_tests(chinese);
            journal_tests(chinese);
        }
        legacy_tests(argv[1]);
        std::printf("{\"passed\":true,\"checks\":%d,\"languages\":2,\"repair_orders\":6,"
                    "\"tasks\":8,\"records\":4,\"legacy_device_snapshot\":true,"
                    "\"native_gamepad_semantics\":true}\n", checks);
    }
    catch (const std::exception &error)
    {
        std::fprintf(stderr, "P08独立检查失败（第%d项）：%s\n", checks, error.what());
        return 1;
    }
}
'''


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, default=EVIDENCE / 'production-check.json')
    parser.add_argument('--prepare-only', action='store_true')
    args = parser.parse_args()
    if args.prepare_only:
        print('P08独立检查脚本已准备，尚未编译／运行。')
        return
    sdk = Path(os.environ.get('GIZLET_SDK_DIR', str(ROOT / '../../sdk'))).resolve()
    compiled = [ROOT / 'src' / name for name in (
        'production_content.cpp', 'production_content.hpp', 'game.cpp', 'game.hpp',
        'content.cpp', 'content.hpp', 'world_geometry.cpp', 'world_geometry.hpp',
        'character_geometry.hpp', 'model_geometry.hpp', 'facility_pose.hpp',
        'camera_geometry.hpp', 'triangle_build.hpp')]
    compiled += [sdk / 'src/math3d.cpp', sdk / 'include/gizlet/input.hpp',
                 sdk / 'include/gizlet/math3d.hpp']
    before = {str(path.resolve()): sha256(path) for path in compiled}
    with tempfile.TemporaryDirectory(prefix='energy-island-production-') as directory:
        work = Path(directory)
        source, binary = work / 'probe.cpp', work / 'probe'
        source.write_text(SOURCE)
        compiler = shlex.split(os.environ.get('CXX', 'g++'))
        subprocess.run(compiler + [
            '-std=c++23', '-O2', '-Wall', '-Wextra', '-Wpedantic', '-Werror',
            '-I', str(ROOT / 'src'), '-I', str(sdk / 'include'),
            '-isystem', str(sdk / 'third_party/raylib'), str(source),
            str(ROOT / 'src/production_content.cpp'), str(ROOT / 'src/game.cpp'),
            str(ROOT / 'src/world_geometry.cpp'), str(ROOT / 'src/content.cpp'),
            str(sdk / 'src/math3d.cpp'), '-o', str(binary),
        ], check=True)
        rules = json.loads(subprocess.check_output([str(binary), str(LEGACY.resolve())],
                                                  cwd=ROOT, text=True))
    if any(sha256(Path(path)) != digest for path, digest in before.items()):
        raise RuntimeError('内容与接口在独立检查期间发生变化；请冻结输入后重验')
    result = {
        'scope': 'P08真实Game任务/居民记录/手柄面板/旧档规则，不含渲染、实体操作或真机',
        'rules': rules,
        'input_sha256': before,
        'legacy_snapshot': {'path': str(LEGACY.resolve()), 'sha256': sha256(LEGACY)},
        'probe_sha256': hashlib.sha256(SOURCE.encode()).hexdigest(),
    }
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(result, ensure_ascii=False, indent=2) + '\n')
    print(f'P08独立规则通过：{rules["checks"]}项、2语言、6修复顺序、8任务、4居民记录。')
    print(args.output.resolve())


if __name__ == '__main__':
    main()

#!/usr/bin/env python3
"""独立穷举供能状态与真实检修事务；诊断输入不代表玩家或真机体验。"""
from pathlib import Path
import hashlib
import json
import os
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
SDK = Path(os.environ.get("GIZLET_SDK_DIR", ROOT / "../../sdk")).resolve()
INPUTS = (
    "src/game.cpp", "src/production_content.cpp", "src/production_content.hpp", "src/game.hpp", "src/content.cpp", "src/content.hpp",
    "src/world_geometry.cpp", "src/world_geometry.hpp", "src/model_geometry.cpp",
    "src/model_geometry.hpp", "src/character_geometry.hpp", "src/camera_geometry.hpp",
    "src/facility_pose.hpp", "scripts/test_supply.py",
)
MODELS = ("workshop", "sun-garden", "windmill", "tide-gate", "island-core")

SOURCE = r'''
#include "world_geometry.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>
using namespace energy_island;
using gizlet::Vec3;
int checks{}, base_states{}, ordered_states{}, free_transitions{}, histories{}, export_masks{};
void expect(bool value, const char *message)
{
    ++checks;
    if (!value) throw std::runtime_error(message);
}
bool same(Vec3 a, Vec3 b)
{
    return gizlet::length(a - b) < 0.00001f;
}
unsigned repaired_mask(const Game &game)
{
    unsigned result{};
    for (int i = 0; i < 3; ++i) result |= unsigned(game.state.places[i + 2].repaired) << i;
    return result;
}
unsigned enabled_mask(const Game &game)
{
    unsigned result{};
    for (int i = 0; i < 3; ++i) result |= unsigned(game.state.places[i + 2].export_enabled) << i;
    return result;
}
void expected_supply(const Game &game, const std::vector<int> &order, unsigned exports)
{
    // 预期从契约中的出口数量和列表前缀产生，不调用实现作为预期值。
    const int capacity = std::popcount(exports);
    std::array<bool, 4> active{};
    std::array<int, 4> stored{-1, -1, -1, -1};
    for (std::size_t i = 0; i < order.size(); ++i)
    {
        stored[i] = order[i];
        active[order[i]] = static_cast<int>(i) < capacity;
    }
    expect(game.energy_capacity() == capacity, "容量精确等于开启的已修地方来源数量");
    expect(game.active_boosts() == active && game.state.boost_order == stored,
           "有效增益恰为请求的有电前缀，等待项保持原顺序");
    expect(game.crafted_quantity() == 1 + int(game.state.press) + int(active[0]),
           "加工产出为基础台／压机加本次真实供能的一份增益");
}
void permanent_equal(const State &a, const State &b)
{
    expect(a.inventory == b.inventory && a.node_progress == b.node_progress &&
               a.shelter == b.shelter && a.press == b.press && a.ending_seen == b.ending_seen &&
               a.read_records == b.read_records && a.last_safe == b.last_safe &&
               same(a.player, b.player) && a.stability == b.stability && a.stamina == b.stamina &&
               a.game_seconds == b.game_seconds && a.facing == b.facing &&
               a.camera_yaw == b.camera_yaw && a.camera_pitch == b.camera_pitch &&
               a.camera_distance == b.camera_distance && a.pinned_place == b.pinned_place &&
               a.hints == b.hints && a.muted == b.muted,
           "能源调整不扣料、不回收产物、不抹历史、不移动角色或推进模拟");
    for (int i = 0; i < kPlaceCount; ++i)
    {
        expect(a.places[i].repaired == b.places[i].repaired &&
                   a.places[i].discovered == b.places[i].discovered,
               "停供／换序不撤销发现或永久修复");
    }
}
void roundtrip(const Game &game)
{
    const auto snapshot = game.encode_snapshot();
    Game restored;
    expect(restored.restore_snapshot(snapshot) == LoadStatus::Ok &&
               restored.encode_snapshot() == snapshot,
           "供能、等待顺序、升级与结尾历史在同代快照中精确恢复");
    expect(restored.active_boosts() == game.active_boosts() &&
               restored.energy_capacity() == game.energy_capacity(),
           "恢复后派生容量和增益与保存前一致");
}
void free_command(Game &game, Command command, bool succeeds)
{
    const auto before = game.state;
    const auto snapshot = game.encode_snapshot();
    expect(game.perform(command) == succeeds, "能源命令按前置与列表位置明确成功或拒绝");
    if (succeeds)
    {
        ++free_transitions;
        expect(game.state.generation == before.generation + 1,
               "成功能源调整仅提交一代");
        permanent_equal(before, game.state);
        for (int i = 0; i < kPlaceCount; ++i)
        {
            const bool toggled = command.type == CommandType::Export && command.index == i;
            expect(game.state.places[i].export_enabled == (before.places[i].export_enabled != toggled),
                   "能源命令只切换指定出口，请求操作不改任何来源");
        }
        if (command.type == CommandType::Export)
            expect(game.state.boost_order == before.boost_order,
                   "停供和恢复不偷偷改写请求优先列表");
    }
    else
    {
        expect(game.encode_snapshot() == snapshot, "失败能源调整保持完整同代快照");
    }
}
void permutations(const std::vector<int> &available, std::vector<int> &order,
                  std::vector<std::vector<int>> &orders)
{
    orders.push_back(order);
    for (int id : available)
    {
        if (std::find(order.begin(), order.end(), id) != order.end()) continue;
        order.push_back(id);
        permutations(available, order, orders);
        order.pop_back();
    }
}
void exhaustive_rules()
{
    for (int code = 0; code < 27; ++code)
    {
        std::array<int, 3> sources{};
        int cursor = code;
        unsigned exports{}, repaired{};
        std::vector<int> available{0};
        for (int i = 0; i < 3; ++i)
        {
            sources[i] = cursor % 3;
            cursor /= 3;
            if (sources[i] > 0)
            {
                repaired |= 1u << i;
                available.push_back(i + 1);
            }
            if (sources[i] == 2) exports |= 1u << i;
        }
        std::vector<std::vector<int>> orders;
        std::vector<int> prefix;
        permutations(available, prefix, orders);
        const int historic_states = repaired == 7 ? 3 : 1;
        for (int historic = 0; historic < historic_states; ++historic)
        {
            for (int upgrades = 0; upgrades < 4; ++upgrades)
            {
                Game base;
                base.new_game();
                for (auto &place : base.state.places) place.discovered = true;
                for (int i = 0; i < 3; ++i)
                    base.state.places[i + 2] = {true, sources[i] > 0, sources[i] == 2};
                base.state.places[5].repaired = historic > 0;
                base.state.ending_seen = historic == 2;
                base.state.shelter = (upgrades & 1) != 0;
                base.state.press = (upgrades & 2) != 0;
                base.state.inventory = {17, 29, 13, 11, 7};
                base.state.read_records = 15;
                expect(base.valid_state(base.state), "穷举输入为合法完整状态");
                ++base_states;
                for (const auto &order : orders)
                {
                    Game game = base;
                    for (int id : order) free_command(game, {CommandType::BoostToggle, id}, true);
                    expected_supply(game, order, exports);
                    roundtrip(game);
                    ++ordered_states;
                    for (int id = 0; id < 4; ++id)
                    {
                        const bool eligible = std::find(available.begin(), available.end(), id) != available.end();
                        auto toggled_order = order;
                        const auto found = std::find(toggled_order.begin(), toggled_order.end(), id);
                        if (found == toggled_order.end()) toggled_order.push_back(id);
                        else toggled_order.erase(found);
                        Game toggled = game;
                        free_command(toggled, {CommandType::BoostToggle, id}, eligible);
                        if (eligible) expected_supply(toggled, toggled_order, exports);
                        Game moved = game;
                        auto moved_order = order;
                        const auto position = std::find(moved_order.begin(), moved_order.end(), id);
                        const bool can_move = position != moved_order.end() && position != moved_order.begin();
                        if (can_move) std::iter_swap(position, position - 1);
                        free_command(moved, {CommandType::BoostMoveUp, id}, can_move);
                        if (can_move) expected_supply(moved, moved_order, exports);
                    }
                    free_command(game, {CommandType::BoostToggle, -1}, false);
                    free_command(game, {CommandType::BoostToggle, 4}, false);
                    free_command(game, {CommandType::BoostMoveUp, -1}, false);
                    free_command(game, {CommandType::BoostMoveUp, 4}, false);
                }
            }
        }
    }
    expect(base_states == 172 && ordered_states == 7136,
           "覆盖全部来源三态、中枢历史、双升级与合法有序子集");
}
struct Models
{
    std::array<ModelGeometry, 5> values;
    std::array<const ModelGeometry *, 5> references{};
    Models()
    {
        const std::array<const char *, 5> names{
            "workshop", "sun-garden", "windmill", "tide-gate", "island-core"};
        for (std::size_t i = 0; i < values.size(); ++i)
        {
            expect(values[i].load(std::string("assets/models/") + names[i] + ".eim"),
                   "供能现场使用真实 Bob 模型与原件侧车");
            references[i] = &values[i];
        }
    }
};
void sync(Game &game, WorldGeometry &world, const Models &models)
{
    if (world.revision() != WorldGeometry::revision(game.state))
        expect(world.build(game) && world.attach_models(game, models.references),
               "永久修复和升级后建立同代共享几何");
    game.set_world_geometry(&world);
    game.set_character_geometry(&world.character_geometry());
    game.set_geometry_ready(true);
    game.reconcile_player_position();
    expect(!game.placement_blocked(), "完整修复顺序不封锁角色放置");
}
void service(Game &game, int place)
{
    Vec3 position;
    expect(game.find_safe_position(place, position), "现场存在完整安全检修站位");
    game.state.player = position;
    game.state.last_safe = place;
    game.target = {TargetKind::Place, place};
    expect(game.can_interact(game.target), "现场命令满足真实检修视线与完整角色条件");
}
void geometric_roundtrip(const Game &game, WorldGeometry &world)
{
    const auto snapshot = game.encode_snapshot();
    Game restored;
    expect(restored.restore_snapshot(snapshot) == LoadStatus::Ok,
           "真实修复顺序的同代快照能够恢复");
    restored.set_world_geometry(&world);
    restored.set_character_geometry(&world.character_geometry());
    restored.set_geometry_ready(true);
    restored.reconcile_player_position();
    expect(!restored.placement_pending() && !restored.placement_blocked() &&
               restored.encode_snapshot() == snapshot,
           "恢复相同几何后合法站位不调位、不改代数或能源历史");
    CapsuleSweepStats stats{};
    expect(world.safe_character(restored, restored.state.player, stats),
           "恢复后的完整角色及活动范围仍为合法站位");
}
std::array<gizlet::Mat4, 8> local_transforms(const Game &game)
{
    std::array<gizlet::Mat4, 8> matrices;
    for (int i = 0; i < 4; ++i)
    {
        matrices[i * 2] = facility_part_transform(game, i + 2, "rotor");
        matrices[i * 2 + 1] = facility_part_transform(game, i + 2, "gate");
    }
    return matrices;
}
void set_exports(Game &game, WorldGeometry &world, unsigned mask)
{
    for (int i = 0; i < 3; ++i)
    {
        if (!game.state.places[i + 2].repaired) continue;
        if (game.state.places[i + 2].export_enabled == ((mask & (1u << i)) != 0)) continue;
        service(game, i + 2);
        const auto transforms = local_transforms(game);
        const int revision = world.revision();
        const float bridge = game.ground_height(20, -32), channel = game.ground_height(12, 31);
        free_command(game, {CommandType::Export, i + 2}, true);
        const auto after = local_transforms(game);
        for (std::size_t j = 0; j < transforms.size(); ++j)
            expect(transforms[j].m == after[j].m, "停供不改变本地归位、转轮或闸板姿态");
        expect(world.revision() == revision && WorldGeometry::revision(game.state) == revision &&
                   game.ground_height(20, -32) == bridge && game.ground_height(12, 31) == channel,
               "停供不重建永久几何，也不撤销桥与水道安全高度");
        expect(game.can_interact({TargetKind::Place, i + 2}),
               "现场停供后仍可在同一站位调整已修设施");
    }
    expect(enabled_mask(game) == mask, "现场出口掩码与请求目标精确一致");
}
void set_order(Game &game, const std::vector<int> &order)
{
    for (int id = 0; id < 4; ++id)
        if (std::find(game.state.boost_order.begin(), game.state.boost_order.end(), id) !=
            game.state.boost_order.end())
            free_command(game, {CommandType::BoostToggle, id}, true);
    for (int id : order) free_command(game, {CommandType::BoostToggle, id}, true);
}
void craft(Game &game, int recipe)
{
    service(game, 0);
    const auto before = game.state.inventory;
    const auto generation = game.state.generation;
    const int yield = 1 + int(game.state.press) + int(game.active_boosts()[0]);
    auto expected = before;
    if (recipe == 0)
    {
        expected[0] -= 2;
        expected[1] -= 1;
    }
    else expected[2] -= 2;
    expected[recipe + 3] += yield;
    expect(game.perform({CommandType::Craft, recipe}) && game.state.inventory == expected &&
               game.state.generation == generation + 1,
           "真实手动台制造按确认时供能准确扣料并一次产出完整批次");
}
void garden_regeneration(Game &game)
{
    const auto garden = std::find_if(nodes().begin(), nodes().end(), [](const NodeDef &node)
        { return !node.bootstrap && node.item == Item::Wood && node.region == Place::Sun; });
    const auto other = std::find_if(nodes().begin(), nodes().end(), [](const NodeDef &node)
        { return !node.bootstrap && node.item == Item::Wood && node.region != Place::Sun; });
    expect(garden != nodes().end() && other != nodes().end(), "实际存在苗圃与其他地区木料节点");
    const auto gi = static_cast<std::size_t>(garden - nodes().begin());
    const auto oi = static_cast<std::size_t>(other - nodes().begin());
    game.state.node_progress[gi] = game.state.node_progress[oi] = 10;
    service(game, 0);
    game.panel = Panel::None;
    set_order(game, {1});
    for (int i = 0; i < 20; ++i) game.update({}, 0.05f);
    expect(std::abs(game.state.node_progress[gi] - 12) < 0.001f &&
               std::abs(game.state.node_progress[oi] - 11) < 0.001f,
           "有电苗圃木料按两倍速率恢复，其他地区保持基础速率");
    const float partial = game.state.node_progress[gi];
    free_command(game, {CommandType::BoostToggle, 1}, true);
    expect(game.state.node_progress[gi] == partial, "停供不重置或瞬间完成已有再生进度");
    for (int i = 0; i < 20; ++i) game.update({}, 0.05f);
    expect(std::abs(game.state.node_progress[gi] - 13) < 0.001f &&
               std::abs(game.state.node_progress[oi] - 12) < 0.001f,
           "停供后从现有进度以基础速率继续");
    game.state.node_progress[gi] = 90;
    free_command(game, {CommandType::BoostToggle, 1}, true);
    free_command(game, {CommandType::BoostToggle, 1}, true);
    expect(game.state.node_progress[gi] == 90, "停供与恢复不让成熟节点消失");
}
void tide_collection(Game &game)
{
    int index = -1;
    Vec3 point;
    for (std::size_t i = 0; i < nodes().size(); ++i)
    {
        const auto &node = nodes()[i];
        if (!node.bootstrap && node.item == Item::Crystal && node.region == Place::Tide &&
            game.find_interaction_position({TargetKind::Node, static_cast<int>(i)}, point))
        {
            index = static_cast<int>(i);
            break;
        }
    }
    expect(index >= 0, "真实潮闸地区有可从合法视线采集的普通晶簇");
    for (bool powered : {true, false})
    {
        set_order(game, powered ? std::vector<int>{3} : std::vector<int>{});
        game.state.player = point;
        game.state.node_progress[index] = 90;
        const auto before = game.state.inventory;
        const auto generation = game.state.generation;
        auto expected = before;
        expected[2] += powered ? 3 : 2;
        expect(game.can_interact({TargetKind::Node, index}) &&
                   game.perform({CommandType::Collect, index}) && game.state.inventory == expected &&
                   game.state.node_progress[index] == 0 && game.state.generation == generation + 1,
               "潮闸晶簇在确认时有电产量3、停供产量2，耗尽与产出同代");
        const auto snapshot = game.encode_snapshot();
        expect(!game.perform({CommandType::Collect, index}) && game.encode_snapshot() == snapshot,
               "尚未恢复晶簇不能通过能源切换重复领取");
    }
}
void geometric_histories(const Models &models)
{
    std::array<int, 3> order{2, 3, 4};
    do
    {
        Game game;
        game.new_game();
        for (auto &place : game.state.places) place.discovered = true;
        game.state.inventory.fill(200);
        game.panel = Panel::None;
        WorldGeometry world;
        sync(game, world, models);
        service(game, 0);
        free_command(game, {CommandType::Export, 0}, false);
        free_command(game, {CommandType::Export, 2}, false);
        for (CommandType upgrade : {CommandType::Shelter, CommandType::Press})
        {
            expect(game.perform({upgrade, 0}), "真实渡口两种升级独立且无需余量");
            sync(game, world, models);
            service(game, 0);
        }
        set_order(game, {0});
        expected_supply(game, {0}, 0);
        craft(game, 0);
        craft(game, 1);
        for (int place : order)
        {
            service(game, place);
            free_command(game, {CommandType::Export, place}, false);
            const auto before = game.state.inventory;
            const auto generation = game.state.generation;
            auto expected = before;
            for (int i = 0; i < kItemCount; ++i) expected[i] -= places()[place].cost[i];
            expect(game.perform({CommandType::Repair, place}) && game.state.inventory == expected &&
                       game.state.generation == generation + 1,
                   "任意地方顺序真实修复只扣一份成本并提交一代");
            sync(game, world, models);
            service(game, place);
            const auto once = game.encode_snapshot();
            expect(!game.perform({CommandType::Repair, place}) && game.encode_snapshot() == once,
                   "已修设施再次确认不消费材料或生成第二代");
            std::vector<int> requested{0};
            for (int id : order)
                if (game.state.places[id].repaired) requested.push_back(id - 1);
            set_order(game, requested);
            const unsigned repaired = repaired_mask(game);
            for (unsigned exports = 0; exports < 8; ++exports)
            {
                if ((exports & ~repaired) != 0) continue;
                set_exports(game, world, exports);
                expected_supply(game, requested, exports);
                roundtrip(game);
                craft(game, 0);
                craft(game, 1);
                geometric_roundtrip(game, world);
                ++export_masks;
            }
            set_exports(game, world, repaired);
        }
        garden_regeneration(game);
        tide_collection(game);
        set_order(game, {3, 2, 1, 0});
        set_exports(game, world, 0);
        expected_supply(game, {3, 2, 1, 0}, 0);
        service(game, 5);
        expect(game.perform({CommandType::Repair, 5}), "全部停供时仍可恢复中枢保底通信");
        sync(game, world, models);
        service(game, 5);
        expect(game.perform({CommandType::Ending, 0}) && game.state.ending_seen,
               "全部增益等待供能时仍可真实现场确认结尾");
        roundtrip(game);
        geometric_roundtrip(game, world);
        const auto ending_once = game.encode_snapshot();
        expect(!game.perform({CommandType::Ending, 0}) && game.encode_snapshot() == ending_once,
               "结尾回看不产生第二次历史或材料事务");
        service(game, 3);
        const auto inventory = game.state.inventory;
        expect(game.perform({CommandType::Return, 3}) && game.state.inventory == inventory &&
                   game.state.ending_seen && game.state.last_safe == 3,
               "全部停供后普通安全返回保留材料和结尾历史");
        game.state.last_safe = 0;
        const auto unpowered = game.encode_snapshot();
        expect(!game.perform({CommandType::Return, 3}) && game.encode_snapshot() == unpowered,
               "停供后禁止额外风路接驳，普通返回权限不扩张");
        set_exports(game, world, 7);
        expected_supply(game, {3, 2, 1, 0}, 7);
        expect(game.state.ending_seen && game.state.places[5].repaired,
               "恢复供能按原等待列表恢复前三项且不撤销中枢历史");
        free_command(game, {CommandType::BoostMoveUp, 0}, true);
        expected_supply(game, {3, 2, 0, 1}, 7);
        expect(game.perform({CommandType::Return, 3}) && game.state.last_safe == 3,
               "风路实际有电时额外接驳可安全完成");
        roundtrip(game);
        ++histories;
    }
    while (std::next_permutation(order.begin(), order.end()));
    expect(histories == 6 && export_masks == 84,
           "真实共享几何覆盖六地方顺序与各阶段全部合法出口掩码");
}
int main()
{
    try
    {
        exhaustive_rules();
        Models models;
        geometric_histories(models);
        std::printf("{\"checks\":%d,\"base_states\":%d,\"ordered_states\":%d,"
                    "\"free_transitions\":%d,\"repair_histories\":%d,\"geometry_export_masks\":%d,"
                    "\"failures\":0}\n",checks,base_states,ordered_states,free_transitions,histories,export_masks);
    }
    catch (const std::exception &error)
    {
        std::fprintf(stderr,"供能探针第%d项失败（基础%d／顺序%d／路线%d）：%s\n",
                     checks,base_states,ordered_states,histories,error.what());
        return 1;
    }
}
'''


def hashes():
    paths = list(INPUTS)
    paths.extend(f"assets/models/{model}.eim{suffix}"
                 for model in MODELS for suffix in ("", ".geom"))
    return {name: hashlib.sha256((ROOT / name).read_bytes()).hexdigest() for name in paths}


def main():
    before = hashes()
    build = ROOT / "build/supply-review"
    build.mkdir(parents=True, exist_ok=True)
    source = build / "probe.cpp"
    source.write_text(SOURCE)
    binary = build / "probe"
    subprocess.run([
        os.environ.get("CXX", "g++"), "-std=c++23", "-O2", "-Wall", "-Wextra",
        "-Wpedantic", "-Werror", "-I", str(ROOT / "src"), "-I", str(SDK / "include"),
        "-isystem", str(SDK / "third_party/raylib"), str(source),
        *[str(ROOT / "src" / name) for name in
          ("game.cpp", "production_content.cpp", "content.cpp", "world_geometry.cpp", "model_geometry.cpp")],
        str(SDK / "src/math3d.cpp"), "-o", str(binary),
    ], check=True)
    result = subprocess.run([str(binary)], cwd=ROOT, text=True, capture_output=True, timeout=240)
    (build / "run.log").write_text(result.stdout + result.stderr)
    if result.returncode:
        print(result.stderr, file=sys.stderr)
        result.check_returncode()
    assert before == hashes(), "验证期间源码或模型变更，不属于冻结候选"
    report = json.loads(result.stdout)
    report.update(sources=before, cpu_only=True, physical_device=False,
                  scope="穷举供能与真实共享几何事务；诊断库存和站位不是玩家闭环")
    (build / "results.json").write_text(json.dumps(report, ensure_ascii=False, indent=2) + "\n")
    print(json.dumps(report, ensure_ascii=False))


if __name__ == "__main__":
    main()

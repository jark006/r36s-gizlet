#!/usr/bin/env python3
"""真实 Bob 候选几何及失败事务的独立无窗口验证。"""
from pathlib import Path
import hashlib
import json
import os
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
SDK = Path(os.environ.get("GIZLET_SDK_DIR", ROOT / "../../sdk")).resolve()
INPUTS = (
    "src/game.cpp", "src/production_content.cpp", "src/production_content.hpp", "src/game.hpp", "src/world_geometry.cpp", "src/world_geometry.hpp",
    "src/model_geometry.cpp", "src/model_geometry.hpp", "src/character_geometry.hpp",
    "src/facility_pose.hpp", "src/content.cpp", "src/content.hpp",
    "scripts/test_geometry_transactions.py",
)
SOURCE = r'''
#include "content.hpp"
#include "gizlet/input.hpp"
#include "character_geometry.hpp"
#include <array>
#include <cstdio>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
#define private public
#include "game.hpp"
#include "model_geometry.hpp"
#include "world_geometry.hpp"
#undef private
using namespace energy_island;
using gizlet::Vec3;
int checks{};
void expect(bool value, const char *message)
{
    ++checks;
    if (!value)
    {
        throw std::runtime_error(message);
    }
}
bool same_position(Vec3 a, Vec3 b)
{
    return a.x == b.x && a.y == b.y && a.z == b.z;
}
struct Models
{
    std::array<ModelGeometry, 5> values;
    std::array<const ModelGeometry *, 5> refs{};
    Models()
    {
        const std::array<const char *, 5> names{
            "workshop", "sun-garden", "windmill", "tide-gate", "island-core"};
        for (std::size_t i = 0; i < values.size(); ++i)
        {
            expect(values[i].load(std::string("assets/models/") + names[i] + ".eim"),
                   "真实 Bob 模型及原件侧车读取");
            refs[i] = &values[i];
        }
    }
};
void bind(Game &game, WorldGeometry &world)
{
    game.set_character_geometry(&world.character_geometry());
    game.set_world_geometry(&world);
}
void rebuild(Game &game, WorldGeometry &world, const Models &models)
{
    expect(world.build(game) && world.attach_models(game, models.refs), "当前真实世界生成");
    bind(game, world);
}
void place_at(Game &game, int index)
{
    Vec3 position;
    expect(game.find_safe_position(index, position), "操作地点存在合法诊断站位");
    game.state.player = position;
    game.state.places[index].discovered = true;
    game.state.last_safe = index;
}
void check_landing(const Game &game, const WorldGeometry &world)
{
    CapsuleSweepStats stats{};
    expect(world.clear_character(game, game.state.player, facility_phase(game), stats),
           "提交后完整胶囊未与候选实体重叠");
    const auto support = world.support(game.state.player, game.state.player.y, 0.03f, 0.03f);
    expect(support.hit && std::abs(support.height - game.state.player.y) < 0.031f,
           "提交后的脚点位于真实共享三角支撑面");
}
void actual_sequences(const Models &models)
{
    std::array<int, 3> sequence{2, 3, 4};
    do
    {
        Game game;
        game.new_game();
        game.state.inventory = {200, 200, 200, 200, 200};
        game.state.stamina = 61;
        game.state.stability = 72;
        WorldGeometry world;
        rebuild(game, world, models);
        for (const CommandType type : {CommandType::Shelter, CommandType::Press})
        {
            place_at(game, 0);
            const auto before = game.state;
            const auto digest = world.digest();
            const auto revision = world.revision();
            expect(game.perform({type, 0}), "真实营地升级提交成功");
            expect(game.state.generation == before.generation + 1,
                   "营地事实、材料与位置只推进一代");
            const Inventory cost = type == CommandType::Shelter ? Inventory{6, 4, 0, 0, 0}
                                                               : Inventory{0, 4, 0, 2, 2};
            for (int item = 0; item < kItemCount; ++item)
            {
                expect(game.state.inventory[item] == before.inventory[item] - cost[item],
                       "营地材料精确扣除一次");
            }
            expect(game.state.stamina == 61 && game.state.stability == 72,
                   "几何提交不会额外回复体力与稳定度");
            expect(world.digest() == digest && world.revision() == revision,
                   "候选构建不会改写仍在使用的原世界");
            rebuild(game, world, models);
            check_landing(game, world);
        }
        for (const int index : {sequence[0], sequence[1], sequence[2], 5})
        {
            place_at(game, index);
            const auto before = game.state;
            const auto digest = world.digest();
            expect(game.perform({CommandType::Repair, index}), "六种地方顺序及中枢修复成功");
            expect(game.state.generation == before.generation + 1 && game.state.places[index].repaired,
                   "永久修复事实与材料为同一代");
            for (int item = 0; item < kItemCount; ++item)
            {
                expect(game.state.inventory[item] == before.inventory[item] - places()[index].cost[item],
                       "修复材料按实际配方精确扣除一次");
            }
            expect(game.state.stamina == 61 && game.state.stability == 72,
                   "修复候选调位保留原生命资源");
            expect(world.digest() == digest, "修复先验不会污染旧世界顶点");
            rebuild(game, world, models);
            check_landing(game, world);
            const auto committed = game.encode_snapshot();
            expect(!game.perform({CommandType::Repair, index}) && game.encode_snapshot() == committed,
                   "已修设施再次确认不重复扣料或调位");
        }
    } while (std::next_permutation(sequence.begin(), sequence.end()));
}
void overlapped_transaction(const Models &models)
{
    Game game;
    game.new_game();
    game.state.inventory = {50, 50, 50, 50, 50};
    game.state.stamina = 46;
    game.state.stability = 57;
    game.state.places[2].discovered = true;
    game.state.last_safe = 2;
    // Bob 源 mirror_support 柱位：GLB x=0.82、z=1.10，贯穿直立躯干。
    game.state.player = places()[2].position + Vec3{0.82f, 0, 1.1f};
    game.state.player.y = game.ground_height(game.state.player.x, game.state.player.z);
    WorldGeometry world;
    rebuild(game, world, models);
    CapsuleSweepStats stats{};
    expect(!world.clear_character(game, game.state.player, facility_phase(game), stats),
           "故障种子确实穿入真实 Bob 固定主体");
    const auto before = game.state;
    const auto original = game.encode_snapshot();
    expect(!game.perform({CommandType::Repair, 2}) && game.encode_snapshot() == original,
           "穿入实体的直接修复不能绕过统一站位与视线检查");
    game.reconcile_player_position();
    expect(!game.placement_blocked() && !same_position(game.state.player, before.player) &&
               game.state.inventory == before.inventory && game.state.generation == before.generation,
           "旧档穿入先完成内存安全放置，不扣料、不回退经济成果");
    expect(game.perform({CommandType::Repair, 2}), "合法检修站位再提交修复");
    expect(game.state.generation == before.generation + 1 && game.state.places[2].repaired,
           "实际修复一次提交永久事实和材料");
    for (int item = 0; item < kItemCount; ++item)
    {
        expect(game.state.inventory[item] == before.inventory[item] - places()[2].cost[item],
               "重放置后的修复仍保持一次精确扣料");
    }
    expect(game.state.stamina == before.stamina && game.state.stability == before.stability,
           "重放置和修复不回血");
    rebuild(game, world, models);
    check_landing(game, world);
}
ModelGeometry huge_model()
{
    // 独立解析立方体覆盖岛屿；不把整组包围盒冒充闭合实体。
    constexpr float e = 200;
    const std::array<Vec3, 8> corners{{{-e, -e, -e}, {e, -e, -e}, {e, e, -e}, {-e, e, -e},
                                      {-e, -e, e}, {e, -e, e}, {e, e, e}, {-e, e, e}}};
    const std::array<std::array<int, 4>, 6> faces{{{0, 3, 2, 1}, {4, 5, 6, 7}, {0, 4, 7, 3},
                                                {1, 2, 6, 5}, {0, 1, 5, 4}, {3, 7, 6, 2}}};
    ModelGeometry result;
    ModelPart part;
    part.name = "core";
    for (const auto &face : faces)
    {
        for (const int corner : {face[0], face[1], face[2], face[0], face[2], face[3]})
        {
            const auto &v = corners[corner];
            part.vertices.push_back({v.x, v.y, v.z, 0, 1, 0, 1, 1, 1});
        }
    }
    result.parts_.push_back(std::move(part));
    ModelComponent component;
    component.group = 0;
    component.semantic_mask = kGeometryCharacter | kGeometryVolume;
    component.closed = true;
    component.primitive_count = 12;
    for (std::uint32_t index = 0; index < 12; ++index)
    {
        component.triangle_indices.push_back(index);
    }
    result.components_.push_back(std::move(component));
    result.triangles_ = 12;
    return result;
}
void failed_candidates(const Models &models)
{
    Game game;
    game.new_game();
    game.state.inventory = {50, 50, 50, 50, 50};
    WorldGeometry unready;
    bind(game, unready);
    const auto before_unready = game.encode_snapshot();
    expect(!game.perform({CommandType::Shelter, 0}) && game.encode_snapshot() == before_unready,
           "尚未生成世界时拒绝扣料与营地事实提交");

    Game suspended;
    suspended.new_game();
    suspended.state.inventory = {50, 50, 50, 50, 50};
    WorldGeometry suspended_world;
    rebuild(suspended, suspended_world, models);
    suspended.set_geometry_ready(false);
    const auto before_suspended = suspended.encode_snapshot();
    gizlet::Input direction;
    direction.move_x = 1;
    suspended.update(direction, 0.05f);
    expect(suspended.encode_snapshot() == before_suspended && suspended.placement_blocked(),
           "Scene 同步失败标记冻结角色、世界时间与保存");
    expect(!suspended.perform({CommandType::Shelter, 0}) &&
               suspended.encode_snapshot() == before_suspended,
           "Scene 几何未就绪时直接事务也不能绕过冻结");

    Game ready;
    ready.new_game();
    ready.state.inventory = {50, 50, 50, 50, 50};
    ModelGeometry altered = models.values[0];
    auto refs = models.refs;
    refs[0] = &altered;
    WorldGeometry world;
    expect(world.build(ready) && world.attach_models(ready, refs), "候选失败前原世界已就绪");
    bind(ready, world);
    const auto source_digest = world.digest();
    const auto source_revision = world.revision();
    WorldGeometry sentinel;
    expect(sentinel.build(ready), "已有候选输出哨兵生成");
    const auto sentinel_digest = sentinel.digest();
    altered.parts_[0].vertices[0].x = std::numeric_limits<float>::quiet_NaN();
    Game proposed = ready;
    proposed.state.shelter = true;
    expect(!world.build_candidate(proposed, sentinel) && sentinel.digest() == sentinel_digest,
           "候选输入失效时保留调用方已有候选输出");
    const auto before_bad = ready.encode_snapshot();
    expect(!ready.perform({CommandType::Shelter, 0}) && ready.encode_snapshot() == before_bad,
           "候选几何构建失败时材料、位置与generation全部保留");
    expect(world.digest() == source_digest && world.revision() == source_revision,
           "坏候选不会覆盖当前原世界");

    Game trapped;
    trapped.new_game();
    trapped.state.inventory = {50, 50, 50, 50, 50};
    trapped.state.stamina = 41;
    trapped.state.stability = 52;
    const auto huge = huge_model();
    std::array<const ModelGeometry *, 5> huge_refs{};
    huge_refs.fill(&huge);
    WorldGeometry enclosed;
    expect(enclosed.build(trapped) && enclosed.attach_models(trapped, huge_refs),
           "全岛无落点的独立闭合原件生成");
    bind(trapped, enclosed);
    const auto before_trapped = trapped.encode_snapshot();
    expect(!trapped.perform({CommandType::Shelter, 0}) && trapped.encode_snapshot() == before_trapped,
           "新候选没有合法落点时拒绝材料及营地提交");
    expect(!trapped.perform({CommandType::Return, 0}) && trapped.encode_snapshot() == before_trapped,
           "所有返回候选失败时不假成功或回血");
    expect(trapped.placement_blocked(), "返回无解封锁世界并交给保存保护");

    Game rescue;
    rescue.new_game();
    rescue.state.stamina = 39;
    rescue.state.stability = 0;
    bind(rescue, enclosed);
    const auto before_rescue = rescue.encode_snapshot();
    rescue.recover();
    expect(rescue.encode_snapshot() == before_rescue && rescue.placement_blocked(),
           "危险恢复无落点时保留原State并封锁输入");
    expect(!rescue.events_.rescued, "没有实际落点时不报告恢复成功");
}
void same_revision_placement(const Models &models)
{
    Game normal;
    normal.new_game();
    WorldGeometry world;
    rebuild(normal, world, models);
    expect(normal.placement_pending(), "新游戏在几何绑定后仍要求完整角色放置");
    const auto revision = world.revision();
    const auto digest = world.digest();
    normal.reconcile_player_position();
    expect(!normal.placement_pending() && !normal.placement_blocked(),
           "合法新游戏放置成功后清除pending并开放输入");
    check_landing(normal, world);
    normal.new_game();
    expect(world.revision() == revision && world.digest() == digest && normal.placement_pending(),
           "相同世界revision的新游戏仍重新登记放置请求");
    normal.reconcile_player_position();
    expect(!normal.placement_pending() && !normal.placement_blocked(),
           "同revision合法新档重新放置成功");

    Game donor;
    donor.new_game();
    donor.state.inventory = {11, 22, 33, 44, 55};
    donor.state.generation = 17;
    donor.state.stamina = 64;
    donor.state.stability = 75;
    donor.state.places[1].discovered = true;
    donor.state.last_safe = 1;
    donor.state.player = places()[1].position + Vec3{0, 0, 2};
    donor.state.player.y = donor.ground_height(donor.state.player.x, donor.state.player.z);
    const auto snapshot = donor.encode_snapshot();
    expect(normal.restore_snapshot(snapshot) == LoadStatus::Ok && normal.placement_pending(),
           "同revision有效旧档恢复成功仍要求重新放置");
    expect(world.revision() == WorldGeometry::revision(normal.state) && world.digest() == digest,
           "同revision恢复不会依赖重新生成世界才能登记pending");
    normal.reconcile_player_position();
    expect(!normal.placement_pending() && !normal.placement_blocked(),
           "同revision恢复经过完整放置才清除pending");
    expect(normal.state.inventory == donor.state.inventory && normal.state.generation == 17 &&
               normal.state.stamina == 64 && normal.state.stability == 75,
           "恢复后的放置保留原经济、generation及生命资源");
    check_landing(normal, world);

    Game trapped;
    trapped.new_game();
    const auto huge = huge_model();
    std::array<const ModelGeometry *, 5> refs{};
    refs.fill(&huge);
    WorldGeometry enclosed;
    expect(enclosed.build(trapped) && enclosed.attach_models(trapped, refs),
           "同revision无落点闭合世界生成");
    bind(trapped, enclosed);
    trapped.reconcile_player_position();
    expect(trapped.placement_blocked() && trapped.placement_pending(),
           "无落点初次放置保留pending与封锁");
    const auto enclosed_digest = enclosed.digest();
    const auto enclosed_revision = enclosed.revision();
    trapped.new_game();
    expect(enclosed.revision() == enclosed_revision &&
               enclosed_revision == WorldGeometry::revision(trapped.state),
           "已封锁世界的新游戏仍是相同revision");
    expect(trapped.placement_blocked() && trapped.placement_pending(),
           "显式新游戏不能因revision相同解除无落点封锁");
    trapped.reconcile_player_position();
    expect(trapped.placement_blocked() && trapped.placement_pending() &&
               enclosed.digest() == enclosed_digest,
           "同revision再次放置失败保持封锁、pending及原世界");
    expect(trapped.restore_snapshot(snapshot) == LoadStatus::Ok && trapped.placement_pending(),
           "无落点世界恢复有效旧档仍设置待放置");
    const auto loaded = trapped.encode_snapshot();
    trapped.reconcile_player_position();
    expect(trapped.placement_blocked() && trapped.placement_pending() &&
               trapped.encode_snapshot() == loaded,
           "同revision恢复无落点时保持原State并继续禁止保存");
}
void actual_shelter_snapshot(const Models &models)
{
    // 中央和东侧均在真实棚台上；东侧支撑面与地形高差超过0.3米。
    for (const float x : {-7.1f, -6.3f})
    {
        Game original;
        original.new_game();
        original.state.shelter = true;
        original.state.inventory = {15, 26, 37, 48, 59};
        original.state.generation = 29;
        original.state.stamina = 118;
        original.state.stability = 83;
        // 脚点由同源支撑生成，不以地形曲面代替平台。
        original.state.player = {x, 0, 39.5f};
        const float ground = original.ground_height(original.state.player.x, original.state.player.z);
        original.state.player.y = ground;
        WorldGeometry world;
        rebuild(original, world, models);
        const auto support = world.support(original.state.player, ground, 0.4f, 0.3f);
        expect(support.hit && support.height > ground + 0.25f && support.height < ground + 0.4f,
               "真实棚台支撑面高于地形且属于有效旧档高度范围");
        expect(x == -7.1f || support.height > ground + 0.3f,
               "东侧合法棚台确实超出旧地形参考0.3米查询窗");
        original.state.player.y = support.height;
        CapsuleSweepStats stats{};
        expect(world.clear_character(original, original.state.player, facility_phase(original), stats),
               "棚台实际脚点的完整胶囊及头部净空合法");
        const auto snapshot = original.encode_snapshot();
        Game restored;
        expect(restored.restore_snapshot(snapshot) == LoadStatus::Ok && restored.placement_pending(),
               "有效棚台快照恢复成功并等待完整放置");
        expect(restored.encode_snapshot() == snapshot && same_position(restored.state.player, original.state.player),
               "恢复立即保留所有权威字段、generation、材料及平台脚点高度");
        bind(restored, world);
        restored.reconcile_player_position();
        expect(!restored.placement_pending() && !restored.placement_blocked(),
               "共享世界验证真实棚台放置后清除pending");
        expect(restored.encode_snapshot() == snapshot && same_position(restored.state.player, original.state.player),
               "棚台重新放置不压低脚点、不调位或更改经济generation");
        check_landing(restored, world);
    }
}
int main()
{
    try
    {
        const Models models;
        actual_sequences(models);
        overlapped_transaction(models);
        failed_candidates(models);
        same_revision_placement(models);
        actual_shelter_snapshot(models);
        std::printf("{\"checks\":%d,\"repair_orders\":6,\"transactions\":true,\"failures\":0}\n", checks);
    }
    catch (const std::exception &error)
    {
        std::fprintf(stderr, "几何事务探针第%d项失败：%s\n", checks, error.what());
        return 1;
    }
}
'''


def digests() -> dict[str, str]:
    return {name: hashlib.sha256((ROOT / name).read_bytes()).hexdigest() for name in INPUTS}


def main() -> None:
    before = digests()
    build = ROOT / "build/geometry-transactions-review"
    build.mkdir(parents=True, exist_ok=True)
    source = build / "probe.cpp"
    source.write_text(SOURCE)
    binary = build / "probe"
    subprocess.run([
        os.environ.get("CXX", "g++"), "-std=c++23", "-O2", "-Wall", "-Wextra",
        "-Wpedantic", "-Werror", "-I", str(ROOT / "src"), "-I", str(SDK / "include"),
        "-isystem", str(SDK / "third_party/raylib"), str(source),
        *[str(ROOT / "src" / name) for name in
          ("world_geometry.cpp", "model_geometry.cpp", "game.cpp", "production_content.cpp", "content.cpp")],
        str(SDK / "src/math3d.cpp"), "-o", str(binary),
    ], check=True)
    completed = subprocess.run([str(binary)], cwd=ROOT, text=True, capture_output=True)
    if completed.returncode:
        print(completed.stdout, end="")
        print(completed.stderr, end="", file=sys.stderr)
        completed.check_returncode()
    after = digests()
    assert before == after, "验证期间源码发生变化，本场结果不能归入冻结候选"
    result = json.loads(completed.stdout)
    result.update({"sources": after, "cpu_only": True, "physical_device": False,
                   "scope": "真实Bob六顺序及营地事务；故障种子调位、候选失效、无落点、同revision放置及真实棚台快照恢复"})
    (build / "results.json").write_text(json.dumps(result, ensure_ascii=False, indent=2) + "\n")
    print(json.dumps(result, ensure_ascii=False))


if __name__ == "__main__":
    main()

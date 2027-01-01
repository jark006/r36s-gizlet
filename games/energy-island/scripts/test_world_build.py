#!/usr/bin/env python3
"""独立比较公开串联构建与一次最终建树：真实模型、36世界、查询与事务失败。"""
import hashlib
import json
import os
from pathlib import Path
import shlex
import subprocess
import sys

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[1]
SDK = Path(os.environ.get("GIZLET_SDK_DIR", ROOT / "../../sdk")).resolve()
SOURCE = r'''
#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <memory>
#include <numeric>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include "content.hpp"
#include "gizlet/input.hpp"
#define private public
#include "world_geometry.hpp"
#undef private
using namespace energy_island;
using gizlet::Vec3;
using Models = std::array<const ModelGeometry *, 5>;
std::uint64_t checks{};
int states{}, query_cases{}, dynamic_cases{}, failures{}, transfers{}, partial_models{};
int body_clear{}, body_blocked{}, visible{}, invisible{};
void expect(bool value, const char *message)
{
    ++checks;
    if (!value)
    {
        throw std::runtime_error(message);
    }
}
bool bits(float a, float b)
{
    return std::bit_cast<std::uint32_t>(a) == std::bit_cast<std::uint32_t>(b);
}
bool bits(double a, double b)
{
    return std::bit_cast<std::uint64_t>(a) == std::bit_cast<std::uint64_t>(b);
}
bool same(Vec3 a, Vec3 b)
{
    return bits(a.x, b.x) && bits(a.y, b.y) && bits(a.z, b.z);
}
template <class T, class Predicate>
void compare(const std::vector<T> &a, const std::vector<T> &b,
             Predicate predicate, const char *message)
{
    expect(a.size() == b.size(), message);
    for (std::size_t i = 0; i < a.size(); ++i)
    {
        expect(predicate(a[i], b[i]), message);
    }
}
void triangles(const std::vector<CharacterTriangle> &a, const std::vector<CharacterTriangle> &b)
{
    compare(a, b, [](const auto &x, const auto &y)
            { return same(x.a, y.a) && same(x.b, y.b) && same(x.c, y.c) && x.id == y.id; },
            "角色原始三角及稳定身份逐bit一致");
}
void volumes(const std::vector<CharacterVolume> &a, const std::vector<CharacterVolume> &b)
{
    compare(a, b, [](const auto &x, const auto &y)
            { return x.first == y.first && x.count == y.count && same(x.minimum, y.minimum) &&
                     same(x.maximum, y.maximum); }, "独立闭合体范围及边界逐bit一致");
}
template <class T>
void nodes(const std::vector<T> &a, const std::vector<T> &b)
{
    compare(a, b, [](const auto &x, const auto &y)
            { return same(x.minimum, y.minimum) && same(x.maximum, y.maximum) &&
                     x.begin == y.begin && x.count == y.count && x.left == y.left && x.right == y.right; },
            "BVH节点范围及拓扑逐bit一致");
}
void geometry(const CharacterGeometry &a, const CharacterGeometry &b)
{
    triangles(a.triangles_, b.triangles_);
    volumes(a.volumes_, b.volumes_);
    nodes(a.nodes_, b.nodes_);
    nodes(a.volume_nodes_, b.volume_nodes_);
    expect(a.order_ == b.order_ && a.volume_order_ == b.volume_order_, "角色树与体树顺序精确一致");
}
void geometry(const CameraGeometry &a, const CameraGeometry &b)
{
    compare(a.triangles_, b.triangles_, [](const auto &x, const auto &y)
            { return same(x.a, y.a) && same(x.b, y.b) && same(x.c, y.c); },
            "互动射线原三角逐bit一致");
    nodes(a.nodes_, b.nodes_);
    expect(a.order_ == b.order_, "射线BVH原三角顺序精确一致");
}
bool same(const InteractionMount &a, const InteractionMount &b)
{
    return a.valid == b.valid && same(a.point, b.point) && a.component_id == b.component_id &&
           a.component_name == b.component_name;
}
void world(const WorldGeometry &a, const WorldGeometry &b)
{
    const auto vertex = [](const ModelVertex &x, const ModelVertex &y)
    { return std::bit_cast<std::array<std::uint32_t, 9>>(x) ==
             std::bit_cast<std::array<std::uint32_t, 9>>(y); };
    compare(a.vertices(), b.vertices(), vertex, "世界九float顶点逐bit一致");
    compare(a.near_vertices(), b.near_vertices(), vertex, "近景九float顶点逐bit一致");
    expect(a.digest() == b.digest() && a.revision() == b.revision() &&
           a.terrain_end() == b.terrain_end() && a.decor_end() == b.decor_end(), "世界摘要、版本和分割一致");
    compare(a.parts(), b.parts(), [](const auto &x, const auto &y)
            { return x.id == y.id && x.first_triangle == y.first_triangle &&
                     x.triangle_count == y.triangle_count && x.semantic_mask == y.semantic_mask &&
                     x.closed == y.closed; }, "基础原件身份、范围及语义一致");
    compare(a.decor(), b.decor(), [](const auto &x, const auto &y)
            { return same(x.position, y.position) && bits(x.scale, y.scale) && bits(x.yaw, y.yaw) &&
                     x.rock == y.rock; }, "装饰输入逐bit一致");
    geometry(a.character_geometry_, b.character_geometry_);
    geometry(a.shoulder_geometry_, b.shoulder_geometry_);
    geometry(a.interaction_geometry_, b.interaction_geometry_);
    geometry(a.interaction_rays_, b.interaction_rays_);
    triangles(a.character_triangles_, b.character_triangles_);
    volumes(a.character_volumes_, b.character_volumes_);
    triangles(a.shoulder_base_triangles_, b.shoulder_base_triangles_);
    volumes(a.shoulder_base_volumes_, b.shoulder_base_volumes_);
    triangles(a.interaction_base_triangles_, b.interaction_base_triangles_);
    const auto identity = [](const auto &x, const auto &y)
    { return x.triangle == y.triangle && x.component == y.component; };
    compare(a.interaction_identities_, b.interaction_identities_, identity, "最终互动身份一致");
    compare(a.interaction_base_identities_, b.interaction_base_identities_, identity, "基础互动身份一致");
    for (int place = 0; place < kPlaceCount; ++place)
    {
        expect(same(a.interaction_mounts_[place], b.interaction_mounts_[place]), "六地点挂点逐bit一致");
    }
    const auto moving = [](const auto &x, const auto &y)
    {
        geometry(x.geometry, y.geometry);
        return x.place == y.place && x.part == y.part && same(x.minimum, y.minimum) &&
               same(x.maximum, y.maximum) && x.bounded == y.bounded &&
               same(x.motion_center, y.motion_center) && bits(x.motion_radius, y.motion_radius) &&
               x.motion_bounds_ready == y.motion_bounds_ready;
    };
    compare(a.moving_components_, b.moving_components_, moving, "角色动态原件及运动球逐bit一致");
    compare(a.moving_shoulder_components_, b.moving_shoulder_components_, moving, "肩球动态原件及运动球逐bit一致");
    compare(a.moving_interactions_, b.moving_interactions_, [](const auto &x, const auto &y)
            { geometry(x.geometry, y.geometry); geometry(x.rays, y.rays);
              return x.place == y.place && x.part == y.part; }, "动态互动树逐bit一致");
    compare(a.support_triangles_, b.support_triangles_, [](const auto &x, const auto &y)
            { return same(x.a, y.a) && same(x.b, y.b) && same(x.c, y.c) && x.solid == y.solid; },
            "真实支撑三角及实体标记逐bit一致");
    expect(a.support_cells_ == b.support_cells_, "2米支撑格引用逐项一致");
    expect(a.models_attached_ == b.models_attached_ && a.model_sources_ == b.model_sources_, "模型附加身份语义一致");
}
bool same(const CapsuleMove &a, const CapsuleMove &b)
{
    if (!same(a.position, b.position) || a.contacts != b.contacts || a.converged != b.converged ||
        a.path_count != b.path_count)
    {
        return false;
    }
    for (std::size_t i = 0; i < a.path_count; ++i)
    {
        if (!same(a.path[i], b.path[i]))
        {
            return false;
        }
    }
    return true;
}
bool same(const CapsuleSweepStats &a, const CapsuleSweepStats &b)
{
    return a.nodes == b.nodes && a.triangles == b.triangles && a.advances == b.advances;
}
void query(const Game &source, const WorldGeometry &a, const WorldGeometry &b)
{
    for (float time : {0.0f, 17.25f, 71.5f})
    {
        Game game = source;
        game.state.game_seconds = time;
        for (int place = 0; place < kPlaceCount; ++place)
        {
            game.repair_place = place;
            game.repair_pending_ = time == 0;
            game.repair_flash = time == 17.25f ? 0.6f : 0;
            const auto phase = facility_phase(game);
            const Target target{TargetKind::Place, place};
            expect(same(a.interaction_mount(game, target), b.interaction_mount(game, target)), "运行时现场挂点一致");
            for (const Vec3 offset : {Vec3{}, Vec3{0, 0, 2}, Vec3{2, 0, 0}, Vec3{-2, 0, -2}})
            {
                Vec3 p = places()[place].position + offset;
                p.y = game.ground_height(p.x, p.z);
                const auto sa = a.support(p, p.y, 0.3f, 0.3f);
                const auto sb = b.support(p, p.y, 0.3f, 0.3f);
                expect(sa.hit == sb.hit && bits(sa.height, sb.height) && same(sa.normal, sb.normal) &&
                       sa.candidates == sb.candidates && sa.solid == sb.solid, "支撑查询输出及引用数量逐bit一致");
                if (sa.hit)
                {
                    p.y = sa.height;
                }
                CapsuleSweepStats ca{}, cb{};
                const bool clear = a.clear_character(game, p, phase, ca);
                expect(clear == b.clear_character(game, p, phase, cb) && same(ca, cb), "当前完整胶囊及动态件查询一致");
                clear ? ++body_clear : ++body_blocked;
                ca = cb = {};
                expect(a.safe_character(game, p, ca) == b.safe_character(game, p, cb) && same(ca, cb),
                       "全周期动态包络和Camera肩球安全查询一致");
                ca = cb = {};
                const bool sight = a.interaction_visible(game, target, p, ca);
                expect(sight == b.interaction_visible(game, target, p, cb) && same(ca, cb), "固定检修视线及动态遮挡一致");
                sight ? ++visible : ++invisible;
                ca = cb = {};
                auto pa = p + Vec3{0.16f, 0, 0.13f}, pb = pa;
                expect(a.walk_segment(game, p, pa, ca) == b.walk_segment(game, p, pb, cb) &&
                       same(pa, pb) && same(ca, cb), "真实短段行走输出一致");
                const auto ma = a.character_geometry().move(p, {0.2f, 0.02f, -0.1f}, 0.28f, 1.72f, ca);
                const auto mb = b.character_geometry().move(p, {0.2f, 0.02f, -0.1f}, 0.28f, 1.72f, cb);
                expect(same(ma, mb) && same(ca, cb), "基础及Bob实体连续移动结果一致");
                Game end_game = game;
                end_game.state.game_seconds += 0.05f;
                end_game.repair_flash = std::max(0.0f, end_game.repair_flash - 0.05f);
                CharacterDynamicsStats da{}, db{};
                const auto xa = a.move_dynamic(end_game, phase, p, ma.position, da);
                const auto xb = b.move_dynamic(end_game, phase, p, mb.position, db);
                expect(same(xa, xb) && same(da.sweep, db.sweep) && da.contacts == db.contacts &&
                       da.escapes == db.escapes && bits(da.escape_distance, db.escape_distance) &&
                       bits(da.push_distance, db.push_distance) && da.fallback == db.fallback,
                       "活动原件连续推进、脱离及fallback结果一致");
                ++dynamic_cases;
                ++query_cases;
            }
        }
    }
}
struct Inputs
{
    std::array<ModelGeometry, 5> values;
    Models refs{};
    Inputs()
    {
        const std::array<const char *, 5> names{"workshop", "sun-garden", "windmill", "tide-gate", "island-core"};
        for (std::size_t i = 0; i < values.size(); ++i)
        {
            expect(values[i].load(std::string("assets/models/") + names[i] + ".eim"), "五真实Bob模型及侧车读取");
            refs[i] = &values[i];
        }
    }
};
void bind(Game &game, WorldGeometry &geometry)
{
    game.set_world_geometry(&geometry);
    game.set_character_geometry(&geometry.character_geometry());
    game.set_geometry_ready(true);
}
void worlds(const Inputs &inputs)
{
    for (int repaired = 0; repaired < 9; ++repaired)
    {
        for (int upgrades = 0; upgrades < 4; ++upgrades)
        {
            Game game;
            for (auto &place : game.state.places)
            {
                place.discovered = true;
            }
            for (int place = 2; place < 5; ++place)
            {
                game.state.places[place].repaired = (std::min(repaired, 7) & (1 << (place - 2))) != 0;
                game.state.places[place].export_enabled = game.state.places[place].repaired;
            }
            game.state.places[5].repaired = repaired == 8;
            game.state.shelter = (upgrades & 1) != 0;
            game.state.press = (upgrades & 2) != 0;
            game.state.game_seconds = 17.25f;
            expect(game.valid_state(game.state), "36状态均为合法永久事实");
            const auto original = game.encode_snapshot();
            WorldGeometry legacy, combined;
            expect(legacy.build(game) && legacy.attach_models(game, inputs.refs), "旧公开串联构建成功");
            expect(combined.build_with_models(game, inputs.refs), "原子一次最终建树成功");
            world(legacy, combined);
            query(game, legacy, combined);
            expect(game.encode_snapshot() == original, "两类构建及查询不改变权威快照");
            ++states;
        }
    }
    expect(body_clear > 0 && body_blocked > 0 && visible > 0 && invisible > 0,
           "查询样本同时覆盖清空/阻挡与可见/遮挡，避免空查询一致");
}
void empty_and_repeated(const Inputs &inputs)
{
    Game game;
    game.state.shelter = game.state.press = true;
    for (int missing = -1; missing < 5; ++missing)
    {
        auto models = inputs.refs;
        if (missing == -1)
        {
            models.fill(nullptr);
        }
        else
        {
            models[missing] = nullptr;
        }
        WorldGeometry legacy, combined;
        expect(legacy.build(game) && legacy.attach_models(game, models), "旧空/部分模型数组构建成功");
        expect(combined.build_with_models(game, models), "组合空/部分模型数组构建成功");
        world(legacy, combined);
        expect(combined.matches_models(models), "空/部分数组仍记录已附加与源身份");
        expect(combined.attach_models(game, inputs.refs) && legacy.attach_models(game, inputs.refs),
               "组合世界仍保留原数组可公开再次附加");
        world(legacy, combined);
        expect(combined.attach_models(game, inputs.refs), "重复相同公开附加不破坏基础数据");
        world(legacy, combined);
        ++partial_models;
    }
    WorldGeometry plain;
    expect(plain.build(game) && !plain.models_attached_ && plain.character_geometry().node_count() > 0 &&
           plain.shoulder_geometry_.node_count() > 0 && plain.interaction_geometry_.node_count() > 0 &&
           plain.interaction_rays_.node_count() > 0, "公开单独build仍完整建立四棵基础查询树");
    Game proposed = game;
    proposed.state.shelter = false;
    WorldGeometry candidate, reference;
    expect(plain.build_candidate(proposed, candidate) && reference.build(proposed),
           "未附加模型的源世界候选仍使用完整基础构建");
    world(candidate, reference);
    expect(!candidate.models_attached_, "普通基础候选不会虚构模型附加身份");
}
void atomic_failure(const Inputs &inputs)
{
    Game game;
    game.state.inventory.fill(200);
    ModelGeometry bad = inputs.values[0];
    auto models = inputs.refs;
    models[0] = &bad;
    WorldGeometry source, output;
    expect(source.build_with_models(game, models), "坏输入前完整原世界成功");
    expect(output.build_with_models(game, inputs.refs), "完整输出哨兵成功");
    const WorldGeometry source_copy = source, output_copy = output;
    bind(game, source);
    Vec3 point;
    expect(game.find_safe_position(0, point), "失败事务前实际安全站位");
    game.state.player = point;
    bad.parts_[0].vertices[0].x = std::numeric_limits<float>::quiet_NaN();
    const auto original = game.encode_snapshot();
    expect(!output.build_with_models(game, models), "组合坏模型返回失败");
    world(output, output_copy);
    Game proposed = game;
    proposed.state.shelter = true;
    expect(!source.build_candidate(proposed, output), "已附加世界候选坏输入拒绝");
    world(output, output_copy);
    world(source, source_copy);
    expect(!game.perform({CommandType::Shelter, 0}) && game.encode_snapshot() == original &&
           game.prepared_world(source, models) == nullptr, "失败先验不扣料/不推进代数/不登记缓存");
    world(source, source_copy);
    failures += 3;
}
void prepared_cache(const Inputs &inputs)
{
    Game game;
    game.state.inventory.fill(200);
    for (auto &place : game.state.places)
    {
        place.discovered = true;
    }
    WorldGeometry source;
    expect(source.build_with_models(game, inputs.refs), "缓存路径原世界组合构建成功");
    bind(game, source);
    for (Command command : {Command{CommandType::Shelter, 0}, Command{CommandType::Press, 0},
                            Command{CommandType::Repair, 2}, Command{CommandType::Repair, 3},
                            Command{CommandType::Repair, 4}, Command{CommandType::Repair, 5}})
    {
        Vec3 point;
        expect(game.find_safe_position(command.index, point), "缓存事务实际安全站位");
        game.state.player = point;
        game.state.last_safe = command.index;
        const auto revision = source.revision();
        const auto before = game.state;
        expect(game.perform(command) && game.state.generation == before.generation + 1,
               "两升级/四修复一次提交并登记新组合世界");
        const auto *prepared = game.prepared_world(source, inputs.refs);
        expect(prepared != nullptr && source.revision() == revision, "先验缓存成功且原世界未提前发布");
        WorldGeometry reference;
        expect(reference.build(game) && reference.attach_models(game, inputs.refs), "缓存候选独立旧串联参考");
        world(*prepared, reference);
        const auto *buffer = prepared->vertices().data();
        const auto snapshot = game.encode_snapshot();
        expect(game.take_prepared_world(source, inputs.refs) && source.vertices().data() == buffer,
               "实际缓存入口仍移动原候选缓冲");
        world(source, reference);
        expect(!game.take_prepared_world(source, inputs.refs) && game.encode_snapshot() == snapshot,
               "组合候选消费一次且不改权威快照");
        ++transfers;
    }
}
int main()
{
    try
    {
        const Inputs inputs;
        worlds(inputs);
        empty_and_repeated(inputs);
        atomic_failure(inputs);
        prepared_cache(inputs);
        std::printf("{\"checks\":%llu,\"states\":%d,\"query_cases\":%d,\"dynamic_cases\":%d,"
                    "\"body_clear\":%d,\"body_blocked\":%d,\"visible\":%d,\"invisible\":%d,"
                    "\"partial_model_cases\":%d,\"atomic_failures\":%d,\"transfers\":%d,\"failures\":0}\n",
                    static_cast<unsigned long long>(checks), states, query_cases, dynamic_cases,
                    body_clear, body_blocked, visible, invisible, partial_models, failures, transfers);
    }
    catch (const std::exception &error)
    {
        std::fprintf(stderr, "世界组合构建探针第%llu项失败：%s\n",
                     static_cast<unsigned long long>(checks), error.what());
        return 1;
    }
}
'''


def main():
    inputs = [ROOT / "src" / name for name in (
        "world_geometry.cpp", "world_geometry.hpp", "character_geometry.hpp", "camera_geometry.hpp",
        "game.cpp", "production_content.cpp", "game.hpp", "model_geometry.cpp", "model_geometry.hpp", "facility_pose.hpp",
        "content.cpp", "content.hpp", "performance.hpp")]
    inputs += [Path(__file__).resolve()]
    inputs += [file for file in sorted((ROOT / "assets/models").iterdir())
               if file.suffix in (".eim", ".geom")]
    hashes = lambda: {str(file.relative_to(ROOT)): hashlib.sha256(file.read_bytes()).hexdigest()
                      for file in inputs}
    before = hashes()
    build = ROOT / "build/world-build-review"
    build.mkdir(parents=True, exist_ok=True)
    source, binary = build / "probe.cpp", build / "probe"
    source.write_text(SOURCE)
    (build / "sources-before.json").write_text(json.dumps(before, ensure_ascii=False, indent=2) + "\n")
    compile_result = subprocess.run(shlex.split(os.environ.get("CXX", "g++")) + [
        "-std=c++23", "-O2", "-Wall", "-Wextra", "-Wpedantic", "-Werror",
        "-I", str(ROOT / "src"), "-I", str(SDK / "include"),
        "-isystem", str(SDK / "third_party/raylib"), str(source),
        *[str(ROOT / "src" / name) for name in ("world_geometry.cpp", "model_geometry.cpp", "game.cpp", "production_content.cpp", "content.cpp")],
        str(SDK / "src/math3d.cpp"), "-o", str(binary)], text=True, capture_output=True)
    (build / "compile.log").write_text(compile_result.stdout + compile_result.stderr)
    if compile_result.returncode:
        print(compile_result.stderr, end="", file=sys.stderr)
        compile_result.check_returncode()
    completed = subprocess.run([str(binary)], cwd=ROOT, text=True, capture_output=True,
                               env={**os.environ, "ENERGY_ISLAND_PROFILE": "0"})
    (build / "probe.log").write_text(completed.stdout)
    (build / "probe.stderr.log").write_text(completed.stderr)
    if completed.returncode:
        print(completed.stdout, end="")
        print(completed.stderr, end="", file=sys.stderr)
        completed.check_returncode()
    after = hashes()
    (build / "sources-after.json").write_text(json.dumps(after, ensure_ascii=False, indent=2) + "\n")
    assert before == after, "验证期间源码或模型变化，不能归入冻结候选"
    result = json.loads(completed.stdout)
    result.update(sources=after, probe_sha256=hashlib.sha256(SOURCE.encode()).hexdigest(),
                  cpu_only=True, physical_device=False, actual_gpu=False,
                  scope="36合法世界逐bit旧串联/原子组合构建、三时相查询、空模型/再次附加、坏输入原子失败及六缓存事务")
    (build / "results.json").write_text(json.dumps(result, ensure_ascii=False, indent=2) + "\n")
    print(json.dumps(result, ensure_ascii=False))


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""真实 Bob 互动视线、安全落点与连续连接的独立无窗口检查。"""
from pathlib import Path
from datetime import datetime, timezone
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
    "src/camera_geometry.hpp",
    "src/facility_pose.hpp", "src/content.cpp", "src/content.hpp",
    "src/navigation.hpp",
    "scripts/test_world_access.py",
)
SOURCE = r'''
#include "content.hpp"
#include "gizlet/input.hpp"
#include "character_geometry.hpp"
#include <algorithm>
#include <array>
#include <cmath>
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
constexpr float kPi = 3.14159265358979323846f;
int checks{};
int back_faces{}, available_nodes{}, available_records{}, connected_segments{};
float slope_distance{};
void expect(bool value, const char *message)
{
    ++checks;
    if (!value)
    {
        throw std::runtime_error(message);
    }
}
bool same(Vec3 a, Vec3 b, float tolerance = 0.00001f)
{
    return gizlet::length(a - b) <= tolerance;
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
                   "真实 Bob 模型及原件侧车读取");
            references[i] = &values[i];
        }
    }
};
void bind(Game &game, WorldGeometry &world)
{
    game.set_character_geometry(&world.character_geometry());
    game.set_world_geometry(&world);
    game.set_geometry_ready(true);
}
void rebuild(Game &game, WorldGeometry &world, const Models &models)
{
    expect(world.build(game) && world.attach_models(game, models.references),
           "真实当前世界及活动原件成功构建");
    bind(game, world);
}
void discovered(Game &game)
{
    game.state.inventory.fill(100);
    for (auto &place : game.state.places)
    {
        place.discovered = true;
    }
}
gizlet::Input press(gizlet::Button button)
{
    gizlet::Input result;
    result.held_mask = result.pressed_mask = gizlet::button_bit(button);
    return result;
}
bool supported(const Game &game, const WorldGeometry &world, Vec3 &point)
{
    point.y = game.ground_height(point.x, point.z);
    const auto hit = world.support(point, point.y, 0.30f, 0.30f);
    if (!hit.hit)
    {
        return false;
    }
    point.y = hit.height;
    CapsuleSweepStats stats{};
    return world.clear_character(game, point, facility_phase(game), stats);
}
bool interaction_surface(WorldGeometry &world, const std::vector<CharacterTriangle> &triangles)
{
    std::vector<CameraTriangle> rays;
    for (const auto &triangle : triangles)
    {
        rays.push_back({triangle.a, triangle.b, triangle.c});
    }
    return world.interaction_geometry_.build(triangles) &&
           world.interaction_rays_.build(std::move(rays));
}
void plain_rules()
{
    Game game;
    game.new_game();
    game.panel = Panel::None;
    discovered(game);
    for (int place = 0; place < kPlaceCount; ++place)
    {
        Vec3 point;
        expect(game.find_interaction_position({TargetKind::Place, place}, point),
               "纯规则接口保留六地点互动站位");
        expect(game.can_interact({TargetKind::Place, place}, point),
               "纯规则站位可通过统一互动条件");
        const auto far = places()[place].position + Vec3{2.4002f, 0, 0};
        expect(!game.can_interact({TargetKind::Place, place}, far),
               "互动距离仍严格限制在原2.4米");
    }
    expect(!game.can_interact({TargetKind::None, 0}) &&
               !game.can_interact({TargetKind::Place, -1}) &&
               !game.can_interact({TargetKind::Place, kPlaceCount}),
           "无效互动目标不能进入统一可达判断");
    const auto before = game.encode_snapshot();
    expect(!game.perform({CommandType::Repair, -1}) && game.encode_snapshot() == before,
           "无效直接事务保持完整快照与材料");
    WorldGeometry unbuilt;
    bind(game, unbuilt);
    expect(!game.can_interact({TargetKind::Place, 0}),
           "绑定未构建世界时不能绕过场景就绪契约");
}

// 下面测试使用公共几何／Game接口；解析故障体只用于独立触发路径。
void fixed_mounts(const Models &models)
{
    Game game;
    discovered(game);
    for (int place = 2; place < kPlaceCount; ++place)
    {
        game.state.places[place].repaired = true;
        game.state.places[place].export_enabled = place != 5;
    }
    WorldGeometry world;
    rebuild(game, world, models);
    for (int place = 0; place < kPlaceCount; ++place)
    {
        const Target target{TargetKind::Place, place};
        const auto initial = world.interaction_mount(game, target);
        expect(initial.valid && !initial.component_name.empty(),
               "六地点挂点绑定实际固定检修原件");
        expect(std::isfinite(initial.point.x) && std::isfinite(initial.point.y) &&
                   std::isfinite(initial.point.z), "固定挂点坐标有限");
        for (const float seconds : {0.0f, 3.7f, 61.3f})
        {
            game.state.game_seconds = seconds;
            game.repair_place = place;
            for (const float flash : {1.2f, 0.61f, 0.0f})
            {
                game.repair_flash = flash;
                const auto current = world.interaction_mount(game, target);
                expect(current.valid && same(current.point, initial.point) &&
                           current.component_id == initial.component_id &&
                           current.component_name == initial.component_name,
                       "时间和反馈时相不会使固定检修挂点随转件移动");
            }
        }
        game.repair_place = -1;
    }
    expect(!world.interaction_mount(game, {TargetKind::None, 0}).valid &&
               !world.interaction_mount(game, {TargetKind::Place, -1}).valid,
           "无效目标不会产生虚构挂点");
}

void analytical_visibility()
{
    for (const Target target : {Target{TargetKind::Node, 0}, Target{TargetKind::Record, 3}})
    {
        Game game;
        game.new_game();
        game.panel = Panel::None;
        discovered(game);
        const auto center = target.kind == TargetKind::Node ? nodes()[target.index].position
                                                          : records()[target.index].position;
        game.state.player = center + Vec3{-1.0f, 0, 0};
        game.state.player.y = game.ground_height(game.state.player.x, game.state.player.z);
        WorldGeometry world;
        expect(world.build(game), "解析视线墙使用共享地形支撑");
        bind(game, world);
        const float x = center.x - 0.5f;
        const float low = game.state.player.y - 2.0f;
        const float high = game.state.player.y + 6.0f;
        const std::vector<CharacterTriangle> wall{
            {{x, low, center.z - 3}, {x, high, center.z - 3}, {x, high, center.z + 3}, 70001},
            {{x, low, center.z - 3}, {x, high, center.z + 3}, {x, low, center.z + 3}, 70002}};
        expect(interaction_surface(world, wall), "独立解析墙面加入互动遮挡而非角色实体");
        CapsuleSweepStats stats{};
        expect(world.clear_character(game, game.state.player, facility_phase(game), stats),
               "解析墙种子的角色身体合法，拒绝确实来自视线");
        expect(!game.can_interact(target), "手部／肩部视线穿过解析墙时不能互动");
        const auto before = game.encode_snapshot();
        const Command command{target.kind == TargetKind::Node ? CommandType::Collect
                                                             : CommandType::ReadRecord,
                              target.index};
        expect(!game.perform(command) && game.encode_snapshot() == before,
               "采集／阅读直接事务同样拒绝穿墙且完整经济不变");
        game.target = target;
        game.state.facing = kPi * 0.5f;
        game.update(press(gizlet::Button::A), 0);
        expect(game.target.kind != target.kind || game.target.index != target.index,
               "高亮与A输入不保留墙后已失效目标");
        game.panel = Panel::None;
        expect(interaction_surface(world, {}), "解析墙移除后视线恢复");
        expect(game.can_interact(target), "无遮挡实际距离一米的目标允许正常互动");
        const auto inventory = game.state.inventory;
        expect(game.perform(command), "同一位置移除墙后直接事务成功");
        if (target.kind == TargetKind::Record)
        {
            expect(game.state.inventory == inventory && (game.state.read_records & (1u << 3)) != 0,
                   "合法阅读只增加稳定记录事实，不改变材料");
        }
        else
        {
            expect(game.state.inventory[0] == inventory[0] + 1,
                   "合法自举采集保持原一件产量");
        }
    }
}

void endpoint_identity()
{
    Game game;
    game.new_game();
    game.panel = Panel::None;
    const auto center = places()[0].position;
    const float ground = game.ground_height(center.x, center.z);
    game.state.player = center + Vec3{-1, ground, 0};
    WorldGeometry world;
    expect(world.build(game), "解析检修端点共享世界就绪");
    bind(game, world);
    world.models_attached_ = true;
    world.interaction_mounts_[0] = {true, center + Vec3{0, ground + 1.1f, 0}, 42,
                                    "analytical_service_panel"};
    const auto set_surface = [&](float offset, std::size_t component)
    {
        const float x = center.x + offset;
        const std::vector<CharacterTriangle> triangles{
            {{x, ground - 2, center.z - 2}, {x, ground + 5, center.z - 2},
             {x, ground + 5, center.z + 2}, 70011},
            {{x, ground - 2, center.z - 2}, {x, ground + 5, center.z + 2},
             {x, ground - 2, center.z + 2}, 70012}};
        expect(interaction_surface(world, triangles), "解析挂点表面与身份构建");
        world.interaction_identities_ = {{70011, component}, {70012, component}};
    };
    const Target target{TargetKind::Place, 0};
    set_surface(-0.005f, 42);
    expect(game.can_interact(target), "挂点终点余量内允许触碰正确检修原件");
    set_surface(-0.005f, 43);
    expect(!game.can_interact(target), "终点余量不能忽略同设施其它原件遮挡");
    set_surface(-0.04f, 42);
    expect(!game.can_interact(target), "正确原件在终点余量外同样遮挡，不能从背面穿过");
}

void front_and_back(const Models &models)
{
    for (int place = 2; place < kPlaceCount; ++place)
    {
        Game game;
        game.new_game();
        game.panel = Panel::None;
        discovered(game);
        for (int other = 2; other <= 4; ++other)
        {
            game.state.places[other].repaired = other != place;
            game.state.places[other].export_enabled = other != place;
        }
        WorldGeometry world;
        rebuild(game, world, models);
        const Target target{TargetKind::Place, place};
        Vec3 front;
        expect(game.find_safe_position(place, front) && game.can_interact(target, front),
               "每个未修设施存在2.4米范围内的真实正面站位");
        CapsuleSweepStats safe_stats{};
        expect(world.safe_character(game, front, safe_stats), "正面站位的完整身体与运动包络合法");
        bool found_back = false;
        Vec3 back;
        // 独立扫描附近实际地面：由瞬时胶囊证明可站，再由互动规则拒绝背面。
        for (const float radius : {1.3f, 1.8f, 2.2f, 2.38f})
        {
            for (int direction = 0; direction < 64 && !found_back; ++direction)
            {
                const float angle = direction * (2.0f * kPi / 64.0f);
                auto point = places()[place].position +
                             Vec3{radius * std::cos(angle), 0, radius * std::sin(angle)};
                CapsuleSweepStats stats{};
                if (supported(game, world, point) && world.safe_character(game, point, stats) &&
                    !world.interaction_visible(game, target, point, stats))
                {
                    back = point;
                    found_back = true;
                }
            }
            if (found_back)
            {
                break;
            }
        }
        expect(found_back, "真实设施周围存在身体可站但检修视线受阻的背面样本");
        ++back_faces;
        game.state.player = back;
        const auto before_back = game.encode_snapshot();
        expect(!game.perform({CommandType::Repair, place}) &&
                   game.encode_snapshot() == before_back,
               "背面直接修复拒绝且完整快照与材料不变");
        game.update(press(gizlet::Button::A), 0);
        expect(game.panel != Panel::Facility || game.target.kind != TargetKind::Place ||
                   game.target.index != place, "背面高亮／A打开面板同样不能绕过真实视线");
        game.panel = Panel::None;
        game.state.player = front;
        const auto bearing = places()[place].position - front;
        game.state.facing = std::atan2(bearing.x, -bearing.z);
        game.target = target;
        game.update(press(gizlet::Button::A), 0);
        expect(game.panel == Panel::Facility && game.target.kind == TargetKind::Place &&
                   game.target.index == place, "正面真实A输入选中并打开该设施面板");
        const auto before = game.state;
        game.update(press(gizlet::Button::A), 0);
        expect(game.state.places[place].repaired &&
                   game.state.generation == before.generation + 1,
               "正面面板确认提交一次修复和一代状态");
        for (int item = 0; item < kItemCount; ++item)
        {
            expect(game.state.inventory[item] == before.inventory[item] - places()[place].cost[item],
                   "真实面板修复按实际配方只扣一次材料");
        }
        const auto committed = game.encode_snapshot();
        game.update(press(gizlet::Button::A), 0);
        expect(game.encode_snapshot() == committed, "重复确认不再扣料或改写成果");
        expect(game.repair_feedback_pending(), "面板期间保留待反馈修复而不提前耗尽");
        rebuild(game, world, models);
        const auto first = game.update(press(gizlet::Button::B), 0);
        expect(first.repair_started, "回到世界开始一次修复反馈");
        const auto second = game.update({}, 0);
        expect(!second.repair_started, "后续零输入不会重播首次修复反馈");
    }
}

void complete_worlds(const Models &models)
{
    for (int repairs = 0; repairs < 9; ++repairs)
    {
        for (int upgrades = 0; upgrades < 4; ++upgrades)
        {
            Game game;
            game.new_game();
            discovered(game);
            game.state.shelter = (upgrades & 1) != 0;
            game.state.press = (upgrades & 2) != 0;
            for (int place = 2; place <= 4; ++place)
            {
                game.state.places[place].repaired =
                    (std::min(repairs, 7) & (1 << (place - 2))) != 0;
                game.state.places[place].export_enabled = game.state.places[place].repaired;
            }
            game.state.places[5].repaired = repairs == 8;
            WorldGeometry world;
            rebuild(game, world, models);
            for (int place = 0; place < kPlaceCount; ++place)
            {
                const Target target{TargetKind::Place, place};
                Vec3 safe;
                const bool found = game.find_safe_position(place, safe);
                if (!found)
                {
                    std::fprintf(stderr, "无安全点上下文：repairs=%d upgrades=%d place=%d\n",
                                 repairs, upgrades, place);
                }
                expect(found,
                       "36合法修复／营地状态的六地点均有有限安全落点");
                CapsuleSweepStats stats{};
                expect(world.safe_character(game, safe, stats) &&
                           game.can_interact(target, safe),
                       "检查点落点本身可检修，满足完整动态包络与视线");
                expect(distance_xz(safe, places()[place].position) <= 2.4f,
                       "六地点安全站位没有通过扩大互动半径掩盖不可达");
                const auto support = world.support(safe, safe.y, 0.03f, 0.03f);
                expect(support.hit && std::abs(support.height - safe.y) < 0.031f,
                       "安全落点脚下确有真实共享三角支撑");
                bool connection = false;
                for (int direction = 0; direction < 16 && !connection; ++direction)
                {
                    const float angle = direction * (2 * kPi / 16.0f);
                    auto end = safe + Vec3{0.10f * std::cos(angle), 0, 0.10f * std::sin(angle)};
                    CapsuleSweepStats walk_stats{};
                    if (world.walk_segment(game, safe, end, walk_stats))
                    {
                        expect(world.safe_character(game, end, walk_stats),
                               "真实连续短段终点仍满足动态身体安全");
                        connection = true;
                        ++connected_segments;
                    }
                }
                expect(connection, "检查点至少有一段真实可走连接，不能登记孤立几何空隙");
            }
        }
    }
}

void resource_and_record_access(const Models &models)
{
    Game game;
    game.new_game();
    discovered(game);
    for (int place = 2; place < kPlaceCount; ++place)
    {
        game.state.places[place].repaired = true;
        game.state.places[place].export_enabled = place != 5;
    }
    WorldGeometry world;
    rebuild(game, world, models);
    for (int index = 0; index < static_cast<int>(nodes().size()); ++index)
    {
        const Target target{TargetKind::Node, index};
        Vec3 point;
        expect(game.find_interaction_position(target, point) && game.can_interact(target, point),
               "每个实际资源节点均有原互动半径内的合法可达站位");
        expect(distance_xz(point, nodes()[index].position) <= 2.4f,
               "资源站位保留2.4米互动距离");
        ++available_nodes;
        game.state.player = point;
        const auto before = game.state;
        expect(game.perform({CommandType::Collect, index}), "合法资源站位直接事务同样可通过");
        const int expected = nodes()[index].bootstrap ? 1 : 2;
        expect(game.state.inventory[static_cast<int>(nodes()[index].item)] ==
                   before.inventory[static_cast<int>(nodes()[index].item)] + expected &&
                   game.state.generation == before.generation + 1,
               "资源合法互动保留实际产量及同代经济");
    }
    for (int index = 0; index < static_cast<int>(records().size()); ++index)
    {
        const Target target{TargetKind::Record, index};
        Vec3 point;
        expect(game.find_interaction_position(target, point) && game.can_interact(target, point),
               "四记录均有合法阅读站位和真实视线");
        game.state.player = point;
        expect(game.perform({CommandType::ReadRecord, index}), "记录可在统一可达条件下阅读");
        expect((game.state.read_records & (1u << index)) != 0,
               "阅读保留稳定记录事实");
        const auto recorded = game.encode_snapshot();
        expect(!game.perform({CommandType::ReadRecord, index}) &&
                   game.encode_snapshot() == recorded,
               "已有记录回看不再改变世界经济事实");
        ++available_records;
    }
}
void natural_slope_movement(const Models &models)
{
    Game game;
    game.new_game();
    discovered(game);
    game.panel = Panel::None;
    game.state.camera_yaw = 0;
    game.state.player = {-12, 0, -19};
    game.state.player.y = game.ground_height(game.state.player.x, game.state.player.z);
    WorldGeometry world;
    rebuild(game, world, models);
    const auto initial_support = world.support(game.state.player, game.state.player.y, 0.3f, 0.3f);
    expect(initial_support.hit && !initial_support.solid,
           "真实坡面种子位于自然地形而非实体平台低台阶");
    game.state.player.y = initial_support.height;
    game.reconcile_player_position();
    expect(!game.placement_blocked(), "真实自然坡面起点身体与放置合法");
    const auto before = game.state;
    gizlet::Input north;
    north.move_y = -1;
    for (int frame = 0; frame < 40; ++frame)
    {
        game.update(north, 0.05f);
        const auto support = world.support(game.state.player, game.state.player.y, 0.03f, 0.3f);
        expect(support.hit && !support.solid && support.normal.y >= 0.788f,
               "实际已走路径始终为38度内真实地形支撑，不能被前缘低台阶规则拒绝");
        expect(std::abs(game.state.player.y - support.height) <= 0.031f,
               "自然坡面移动持续接地而不是跳过碰撞或空中瞬移");
        expect(!game.character_stats.fallback && !game.placement_blocked(),
               "合法自然坡面的连续移动不触发安全调位");
        CapsuleSweepStats stats{};
        expect(world.clear_character(game, game.state.player, facility_phase(game), stats),
               "实际移动后的完整胶囊保持合法");
    }
    slope_distance = before.player.z - game.state.player.z;
    expect(slope_distance > 2.0f &&
               std::abs(game.state.player.x - before.player.x) < 0.01f,
           "40帧真实向北输入应通过原先卡住的合法自然坡面");
    expect(game.state.inventory == before.inventory &&
               game.state.generation == before.generation,
           "通过自然坡面没有虚构经济事务或修改材料");
}

void motion_envelope()
{
    ModelGeometry blade;
    ModelPart part;
    part.name = "rotor";
    const std::array<Vec3, 6> vertices{{{3.5f, 4.55f, 0}, {4.0f, 4.55f, 0},
                                      {4.0f, 4.65f, 0}, {3.5f, 4.55f, 0},
                                      {4.0f, 4.65f, 0}, {3.5f, 4.65f, 0}}};
    for (const auto &point : vertices)
    {
        part.vertices.push_back({point.x, point.y, point.z, 0, 0, 1, 1, 1, 1});
    }
    blade.parts_.push_back(std::move(part));
    ModelComponent component;
    component.node_name = "rotor__analytical_blade";
    component.group = 0;
    component.semantic_mask = kGeometryCharacter | kGeometryInteraction;
    component.primitive_count = 2;
    component.triangle_indices = {0, 1};
    blade.components_.push_back(std::move(component));
    blade.triangles_ = 2;
    Game game;
    game.new_game();
    game.state.places[3] = {true, true, true};
    game.state.player = places()[3].position;
    game.state.player.y = game.ground_height(game.state.player.x, game.state.player.z);
    WorldGeometry world;
    expect(world.build(game), "解析旋板的真实共享支撑世界就绪");
    std::array<const ModelGeometry *, 5> references{};
    references[2] = &blade;
    expect(world.attach_models(game, references), "独立解析旋板参与真实动态件接口");
    bind(game, world);
    CapsuleSweepStats stats{};
    const auto first = facility_phase(game);
    expect(world.clear_character(game, game.state.player, first, stats),
           "解析旋板在零角度时角色身体无瞬时碰撞");
    int hits = 0;
    for (int sample = 0; sample <= 64; ++sample)
    {
        auto phase = first;
        phase.seconds = (2.0f * kPi / 0.21f) * (static_cast<float>(sample) / 64.0f);
        phase.elapsed.fill(1.2f);
        if (!world.clear_character(game, game.state.player, phase, stats))
        {
            ++hits;
        }
    }
    expect(hits > 0, "独立整周期参考确认旋板会扫过该瞬时合法位置");
    expect(!world.safe_character(game, game.state.player, stats),
           "安全落点不能仅看当前姿态而忽略整周期中途碰撞");
    auto separated = game.state.player + Vec3{0, 0, 2};
    expect(world.safe_character(game, separated, stats),
           "逐原件运动包络不把整个地点范围都充实为危险实体");
    auto invalid = game.state.player;
    invalid.x = std::numeric_limits<float>::quiet_NaN();
    expect(!world.safe_character(game, invalid, stats), "非有限位置不能成为安全落点");
    const auto before = game.state.last_safe;
    game.panel = Panel::None;
    game.update({}, 0);
    expect(game.state.places[3].discovered && game.state.last_safe == before,
           "发现地点保持可用，但不因距地点中心近而登记不安全检查点");
}

void camera_only_shoulders()
{
    {
        Game game;
        game.new_game();
        WorldGeometry world;
        expect(world.build(game), "Camera-only静态肩点种子的共享世界就绪");
        bind(game, world);
        CapsuleSweepStats stats{};
        expect(world.clear_character(game, game.state.player, facility_phase(game), stats) &&
                   world.safe_character(game, game.state.player, stats),
               "加入Camera-only细片前身体和肩点都合法");
        const auto shoulder = game.state.player + Vec3{0, 1.1f, 0};
        const float x = shoulder.x + 0.12f;
        const std::vector<CharacterTriangle> sheet{
            {{x, shoulder.y - 0.3f, shoulder.z - 0.3f},
             {x, shoulder.y + 0.3f, shoulder.z - 0.3f},
             {x, shoulder.y + 0.3f, shoulder.z + 0.3f}, 95001},
            {{x, shoulder.y - 0.3f, shoulder.z - 0.3f},
             {x, shoulder.y + 0.3f, shoulder.z + 0.3f},
             {x, shoulder.y - 0.3f, shoulder.z + 0.3f}, 95002}};
        expect(world.shoulder_geometry_.build(sheet),
               "独立解析细片只进入Camera肩点实体树");
        const auto proximity = world.shoulder_geometry_.proximity(shoulder, shoulder, 0.251f, stats);
        expect(std::abs(proximity.distance - 0.12f) < 0.00001f,
               "肩点到解析薄面的真实距离为0.12米，小于0.25米镜头球半径");
        expect(world.clear_character(game, game.state.player, facility_phase(game), stats),
               "Camera-only细片没有改变原角色碰撞树，完整身体仍合法");
        expect(!world.safe_character(game, game.state.player, stats),
               "身体合法但肩点与Camera-only细片重叠时不得登记安全落点");
        const auto separated = game.state.player + Vec3{-0.6f, 0, 0};
        expect(world.safe_character(game, separated, stats),
               "离开解析细片的0.25米范围后仍允许其它安全落点");
    }
    {
        Game game;
        game.new_game();
        game.state.places[3] = {true, true, true};
        game.state.player = places()[3].position;
        game.state.player.y = game.ground_height(game.state.player.x, game.state.player.z);
        WorldGeometry world;
        expect(world.build(game), "Camera-only动态肩点种子的共享世界就绪");
        bind(game, world);
        expect(world.moving_components_.empty(),
               "Camera-only转件种子没有任何动态角色实体");
        CapsuleSweepStats stats{};
        expect(world.safe_character(game, game.state.player, stats),
               "加入Camera-only转件前的完整落点合法");
        const std::vector<CharacterTriangle> blade{
            {{3.45f, 4.55f, 0}, {3.55f, 4.55f, 0}, {3.55f, 4.65f, 0}, 96001},
            {{3.45f, 4.55f, 0}, {3.55f, 4.65f, 0}, {3.45f, 4.65f, 0}, 96002}};
        WorldGeometry::MovingComponent piece;
        piece.place = 3;
        piece.part = "rotor";
        expect(piece.geometry.build(blade), "解析Camera-only薄旋板局部几何就绪");
        world.moving_shoulder_components_.push_back(std::move(piece));
        CameraGeometry reference;
        std::vector<CameraTriangle> surfaces;
        for (const auto &triangle : blade)
        {
            surfaces.push_back({triangle.a, triangle.b, triangle.c});
        }
        expect(reference.build(std::move(surfaces)), "独立镜头球解析参考使用原薄片三角");
        const auto shoulder = game.state.player + Vec3{0, 1.1f, 0};
        const auto first = facility_phase(game);
        const auto transform = facility_part_transform(game, first, 3, "rotor");
        const auto local = inverse_rigid_point(transform, shoulder);
        const auto instant = world.moving_shoulder_components_[0].geometry.proximity(
            local, local, 0.251f, stats);
        expect(instant.distance > 0.25f,
               "Camera-only薄旋板当前姿态不接触肩点，测试只触发未来整周期范围");
        int reference_hits = 0;
        for (int sample = 0; sample <= 64; ++sample)
        {
            const double angle = 2.0 * 3.14159265358979323846 * sample / 64.0;
            // 肩点在风轮pivot(0,4.6,-0.25)下方3.5米；独立双精度逆Z旋转。
            const Vec3 reference_point{
                static_cast<float>(-3.5 * std::sin(angle)),
                static_cast<float>(4.6 - 3.5 * std::cos(angle)), 0};
            CameraSweepStats reference_stats{};
            if (reference.sweep(reference_point, reference_point, 0.25f, reference_stats) < 1)
            {
                ++reference_hits;
            }
            auto phase = first;
            phase.seconds = static_cast<float>(angle / 0.21);
            expect(world.clear_character(game, game.state.player, phase, stats),
                   "Camera-only转件整周期均不改变身体树，不能借身体碰撞代替肩球检查");
        }
        expect(reference_hits > 0,
               "独立密集整周期球距参考确认薄旋板会在未来碰到肩球");
        expect(!world.safe_character(game, game.state.player, stats),
               "身体和当前肩点合法但Camera-only转件未来扫过肩球时不得登记安全落点");
        expect(world.safe_character(game, game.state.player + Vec3{0, 0, 1.5f}, stats),
               "Camera-only整周期检测保留旋板平面外的合法落点");
    }
}

void camera_only_path_and_landing()
{
    {
        Game game;
        game.new_game();
        WorldGeometry world;
        expect(world.build(game), "静态Camera-only肩点路径的共享世界就绪");
        bind(game, world);
        auto from = game.state.player + Vec3{-0.7f, 0, 0};
        auto to = game.state.player + Vec3{0.7f, 0, 0};
        expect(supported(game, world, from) && supported(game, world, to),
               "肩点路径两端身体及真实支撑均合法");
        CapsuleSweepStats stats{};
        auto open_end = to;
        expect(world.walk_segment(game, from, open_end, stats),
               "加入Camera-only细片前同一路径可真实连续行走");
        const auto middle = (from + to) * 0.5f + Vec3{0, 1.1f, 0};
        const std::vector<CharacterTriangle> sheet{
            {{middle.x, middle.y - 0.08f, middle.z - 0.08f},
             {middle.x, middle.y + 0.08f, middle.z - 0.08f},
             {middle.x, middle.y + 0.08f, middle.z + 0.08f}, 97001},
            {{middle.x, middle.y - 0.08f, middle.z - 0.08f},
             {middle.x, middle.y + 0.08f, middle.z + 0.08f},
             {middle.x, middle.y - 0.08f, middle.z + 0.08f}, 97002}};
        expect(world.shoulder_geometry_.build(sheet),
               "解析中途细片只进入Camera静态肩点树");
        expect(gizlet::length(from + Vec3{0, 1.1f, 0} - middle) > 0.25f &&
                   gizlet::length(to + Vec3{0, 1.1f, 0} - middle) > 0.25f &&
                   world.safe_character(game, from, stats) && world.safe_character(game, to, stats),
               "肩球路径两个端点均在细片半径外且安全");
        expect(world.clear_character(game, from, facility_phase(game), stats) &&
                   world.clear_character(game, to, facility_phase(game), stats) &&
                   world.moving_components_.empty() && world.moving_shoulder_components_.empty(),
               "路径拒绝不能依赖角色实体或任何动态件的偶然碰撞");
        const auto before = to;
        expect(!world.walk_segment(game, from, to, stats) && same(before, to),
               "静态肩球会在真实路径中途撞片，不能仅凭两个安全端点放行或提交终点");
    }
    {
        Game game;
        game.new_game();
        discovered(game);
        WorldGeometry world;
        expect(world.build(game), "旧档落脚后Camera-only肩点种子的共享世界就绪");
        bind(game, world);
        auto landing = game.state.player;
        expect(supported(game, world, landing), "旧档下方存在合法真实支撑面");
        const auto shoulder = landing + Vec3{0, 1.1f, 0};
        const float x = shoulder.x + 0.12f;
        const std::vector<CharacterTriangle> sheet{
            {{x, shoulder.y - 0.1f, shoulder.z - 0.1f},
             {x, shoulder.y + 0.1f, shoulder.z - 0.1f},
             {x, shoulder.y + 0.1f, shoulder.z + 0.1f}, 98001},
            {{x, shoulder.y - 0.1f, shoulder.z - 0.1f},
             {x, shoulder.y + 0.1f, shoulder.z + 0.1f},
             {x, shoulder.y - 0.1f, shoulder.z + 0.1f}, 98002}};
        expect(world.shoulder_geometry_.build(sheet), "解析落脚细片只进入Camera肩点树");
        game.state.player = landing + Vec3{0, 0.8f, 0};
        const auto text = game.encode_snapshot();
        expect(game.restore_snapshot(text) == LoadStatus::Ok && game.placement_pending(),
               "合法高处旧档保留原始高度并等待完整放置");
        bind(game, world);
        const auto before = game.state;
        CapsuleSweepStats stats{};
        expect(world.safe_character(game, before.player, stats),
               "高处旧档原始肩球在解析细片之外，身体和肩点原位置都合法");
        expect(world.clear_character(game, landing, facility_phase(game), stats) &&
                   !world.safe_character(game, landing, stats),
               "实际落到支撑后身体仍合法，但肩球会进入Camera-only细片");
        game.reconcile_player_position();
        if (game.placement_blocked())
        {
            expect(game.placement_pending(), "无安全位置时封锁并保留待放置，不虚构成功");
        }
        else
        {
            expect(!game.placement_pending() && !same(game.state.player, landing) &&
                       world.safe_character(game, game.state.player, stats),
                   "落脚后肩球受阻必须调到完整安全位置，不能清pending保留 unsafe 原位");
        }
        expect(game.state.inventory == before.inventory &&
                   game.state.generation == before.generation &&
                   game.state.boost_order == before.boost_order &&
                   game.state.read_records == before.read_records &&
                   game.state.shelter == before.shelter && game.state.press == before.press,
               "旧档肩点调位或封锁保留全部经济与永久事实");
        for (int place = 0; place < kPlaceCount; ++place)
        {
            expect(game.state.places[place].discovered == before.places[place].discovered &&
                       game.state.places[place].repaired == before.places[place].repaired &&
                       game.state.places[place].export_enabled == before.places[place].export_enabled,
                   "旧档肩点保护不改地方发现／修复／余量事实");
        }
    }
}

WorldGeometry::MovingComponent unrepaired_camera_piece(
    const Game &game, const std::vector<CharacterTriangle> &surfaces)
{
    const auto transform = facility_part_transform(game, facility_phase(game), 3, "rotor");
    std::vector<CharacterTriangle> local;
    for (const auto &triangle : surfaces)
    {
        local.push_back({inverse_rigid_point(transform, triangle.a),
                         inverse_rigid_point(transform, triangle.b),
                         inverse_rigid_point(transform, triangle.c), triangle.id});
    }
    WorldGeometry::MovingComponent component;
    component.place = 3;
    component.part = "rotor";
    expect(component.geometry.build(std::move(local)), "未修坏位Camera-only细片局部几何就绪");
    return component;
}

void unrepaired_camera_shoulders()
{
    {
        Game game;
        game.new_game();
        game.state.places[3] = {true, false, false};
        game.state.player = places()[3].position;
        game.state.player.y = game.ground_height(game.state.player.x, game.state.player.z);
        WorldGeometry world;
        expect(world.build(game) && world.shoulder_geometry_.build({}),
               "未修Camera-only坏位种子只保留共享角色世界，静态肩点树为空");
        bind(game, world);
        CapsuleSweepStats stats{};
        expect(world.moving_components_.empty() && world.safe_character(game, game.state.player, stats),
               "加入未修Camera-only件前没有动态角色实体且原落点安全");
        const auto shoulder = game.state.player + Vec3{0, 1.1f, 0};
        const float x = shoulder.x + 0.12f;
        const std::vector<CharacterTriangle> sheet{
            {{x, shoulder.y - 0.2f, shoulder.z - 0.2f},
             {x, shoulder.y + 0.2f, shoulder.z - 0.2f},
             {x, shoulder.y + 0.2f, shoulder.z + 0.2f}, 99001},
            {{x, shoulder.y - 0.2f, shoulder.z - 0.2f},
             {x, shoulder.y + 0.2f, shoulder.z + 0.2f},
             {x, shoulder.y - 0.2f, shoulder.z + 0.2f}, 99002}};
        world.moving_shoulder_components_.push_back(unrepaired_camera_piece(game, sheet));
        expect(!game.state.places[3].repaired &&
                   world.clear_character(game, game.state.player, facility_phase(game), stats),
               "未修坏位细片不会改变动态角色树，当前完整身体仍合法");
        expect(!world.safe_character(game, game.state.player, stats),
               "未修Camera-only活动件虽不运行也保持坏位实体，肩球重叠不能被跳过");
        expect(world.safe_character(game, game.state.player + Vec3{-0.6f, 0, 0}, stats),
               "坏位Camera-only检测保留细片外的安全位置");
    }
    {
        Game game;
        game.new_game();
        game.state.places[3] = {true, false, false};
        game.state.player = places()[3].position;
        game.state.player.y = game.ground_height(game.state.player.x, game.state.player.z);
        WorldGeometry world;
        expect(world.build(game) && world.shoulder_geometry_.build({}),
               "未修坏位Camera-only中途路径共享世界就绪，静态肩点树为空");
        bind(game, world);
        auto from = game.state.player + Vec3{-0.4f, 0, 0};
        auto to = game.state.player + Vec3{0.4f, 0, 0};
        expect(supported(game, world, from) && supported(game, world, to),
               "未修坏位路径两端都具有真实支撑与合法身体");
        CapsuleSweepStats stats{};
        auto open_end = to;
        expect(world.walk_segment(game, from, open_end, stats),
               "未修坏位路径加入Camera-only细片前真实可走");
        const auto middle = (from + to) * 0.5f + Vec3{0, 1.1f, 0};
        const std::vector<CharacterTriangle> sheet{
            {{middle.x, middle.y - 0.1f, middle.z - 0.1f},
             {middle.x, middle.y + 0.1f, middle.z - 0.1f},
             {middle.x, middle.y + 0.1f, middle.z + 0.1f}, 99011},
            {{middle.x, middle.y - 0.1f, middle.z - 0.1f},
             {middle.x, middle.y + 0.1f, middle.z + 0.1f},
             {middle.x, middle.y - 0.1f, middle.z + 0.1f}, 99012}};
        world.moving_shoulder_components_.push_back(unrepaired_camera_piece(game, sheet));
        expect(world.moving_components_.empty() &&
                   world.safe_character(game, from, stats) && world.safe_character(game, to, stats),
               "未修坏位Camera-only薄片的两个肩球端点安全且角色动态树为空");
        const auto before = to;
        expect(!world.walk_segment(game, from, to, stats) && same(before, to),
               "每段最多0.25米的实际路径中途仍需检查未修Camera-only坏位肩球碰撞");
    }
}

int main()
{
    try
    {
        const Models models;
        plain_rules();
        fixed_mounts(models);
        analytical_visibility();
        endpoint_identity();
        front_and_back(models);
        complete_worlds(models);
        resource_and_record_access(models);
        natural_slope_movement(models);
        motion_envelope();
        camera_only_shoulders();
        camera_only_path_and_landing();
        unrepaired_camera_shoulders();
        std::printf("{\"checks\":%d,\"world_states\":36,\"back_faces\":%d,"
                    "\"accessible_nodes\":%d,\"accessible_records\":%d,"
                    "\"connected_segments\":%d,\"slope_frames\":40,"
                    "\"slope_distance_m\":%.6f,\"failures\":0}\n",
                    checks, back_faces, available_nodes, available_records, connected_segments,
                    slope_distance);
    }
    catch (const std::exception &error)
    {
        std::fprintf(stderr, "互动／安全点探针第%d项失败：%s\n", checks, error.what());
        return 1;
    }
}
'''


def digests() -> dict[str, str]:
    result = {name: hashlib.sha256((ROOT / name).read_bytes()).hexdigest() for name in INPUTS}
    result.update({str(path.relative_to(ROOT)): hashlib.sha256(path.read_bytes()).hexdigest()
                   for path in sorted((ROOT / "assets/models").glob("*.eim*"))})
    return result


def main() -> None:
    before = digests()
    build = ROOT / "build/world-access-tests"
    build.mkdir(parents=True, exist_ok=True)
    (build / "sources-before.json").write_text(json.dumps(before, indent=2) + "\n")
    source = build / "probe.cpp"
    source.write_text(SOURCE)
    binary = build / "probe"
    command = [
        os.environ.get("CXX", "g++"), "-std=c++23", "-O2", "-Wall", "-Wextra",
        "-Wpedantic", "-Werror", "-I", str(ROOT / "src"), "-I", str(SDK / "include"),
        "-isystem", str(SDK / "third_party/raylib"), str(source),
        *[str(ROOT / "src" / name) for name in
          ("world_geometry.cpp", "model_geometry.cpp", "game.cpp", "production_content.cpp", "content.cpp")],
        str(SDK / "src/math3d.cpp"), "-o", str(binary),
    ]
    (build / "compile-command.json").write_text(json.dumps(command, indent=2) + "\n")
    compiled = subprocess.run(command, text=True, capture_output=True)
    attempt = datetime.now(timezone.utc).strftime("%Y%m%d-%H%M%S-%f")
    (build / "compile.log").write_text(compiled.stdout + compiled.stderr)
    (build / f"compile-attempt-{attempt}.log").write_text(compiled.stdout + compiled.stderr)
    if compiled.returncode:
        print(compiled.stdout, end="")
        print(compiled.stderr, end="", file=sys.stderr)
        compiled.check_returncode()
    completed = subprocess.run([str(binary)], cwd=ROOT, text=True, capture_output=True)
    (build / "run.log").write_text(completed.stdout + completed.stderr)
    attempt = datetime.now(timezone.utc).strftime("%Y%m%d-%H%M%S-%f")
    (build / f"run-attempt-{attempt}.log").write_text(completed.stdout + completed.stderr)
    if completed.returncode:
        print(completed.stdout, end="")
        print(completed.stderr, end="", file=sys.stderr)
        completed.check_returncode()
    after = digests()
    (build / "sources-after.json").write_text(json.dumps(after, indent=2) + "\n")
    changed = [name for name in before if before[name] != after[name]]
    assert not changed, f"验证期间源码或模型发生变化，本场不能归入冻结候选：{changed}"
    result = json.loads(completed.stdout)
    result.update({"sources": after, "cpu_only": True, "physical_device": False,
                   "scope": "真实Bob互动视线／36合法世界／完整身体及Camera-only肩点包络／真实自然坡面；解析故障种子非玩家路线"})
    (build / "results.json").write_text(json.dumps(result, ensure_ascii=False, indent=2) + "\n")
    print(json.dumps(result, ensure_ascii=False))


if __name__ == "__main__":
    main()

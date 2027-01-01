#!/usr/bin/env python3
"""用实际转换器／C++读取器验证Bob资产；CPU上传与绘制使用mock，不代表GPU或真机。"""
import argparse
import copy
import hashlib
import importlib.util
import json
import math
import os
from pathlib import Path
import shlex
import struct
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parent.parent


LOADER_SOURCE = r'''
#include "bob_model.hpp"
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <utility>
namespace
{
int uploads{};
int fail_call{};
}
namespace gizlet
{
struct Render3d::Impl {};
Render3d::Render3d() = default;
Render3d::~Render3d() = default;
Mesh3d::~Mesh3d() = default;
Mesh3d::Mesh3d(Mesh3d &&) noexcept = default;
Mesh3d &Mesh3d::operator=(Mesh3d &&) noexcept = default;
bool Render3d::upload_mesh(std::span<const Vertex3d>, Mesh3d &mesh)
{
    ++uploads;
    if (uploads == fail_call)
    {
        return false;
    }
    mesh.valid_ = true;
    return true;
}
}
std::uint64_t fingerprint(const energy_island::BobModel &model)
{
    std::uint64_t digest = 14695981039346656037ull;
    const auto mix = [&](const unsigned char *data, std::size_t size)
    {
        for (std::size_t index = 0; index < size; ++index)
        {
            digest = (digest ^ data[index]) * 1099511628211ull;
        }
    };
    for (const auto &part : model.parts())
    {
        mix(reinterpret_cast<const unsigned char *>(part.name.data()), part.name.size());
        mix(reinterpret_cast<const unsigned char *>(part.vertices.data()),
            part.vertices.size() * sizeof(gizlet::Vertex3d));
    }
    return digest;
}
int main(int argc, char **argv)
{
    if (argc < 2)
    {
        return 2;
    }
    gizlet::Render3d renderer;
    energy_island::BobModel model;
    if (argc > 3 && !model.load(renderer, argv[3]))
    {
        return 3;
    }
    const auto original_parts = model.parts().size();
    const auto original_triangles = model.triangles();
    const auto original_fingerprint = fingerprint(model);
    const auto original_min = model.bounds_min(), original_max = model.bounds_max();
    const int before = uploads;
    if (argc > 2)
    {
        fail_call = std::atoi(argv[2]);
    }
    const bool ok = model.load(renderer, argv[1]);
    bool ready = !model.parts().empty();
    for (const auto &part : model.parts())
    {
        ready &= part.mesh.valid();
    }
    const auto minimum = model.bounds_min(), maximum = model.bounds_max();
    std::printf("{\"loaded\":%s,\"uploads\":%d,\"parts\":%zu,\"triangles\":%d,\"ready\":%s,\"original_parts\":%zu,\"original_triangles\":%d,\"fingerprint\":%llu,\"original_fingerprint\":%llu,\"bounds_min\":[%.9g,%.9g,%.9g],\"bounds_max\":[%.9g,%.9g,%.9g],\"original_bounds_min\":[%.9g,%.9g,%.9g],\"original_bounds_max\":[%.9g,%.9g,%.9g]}\n",
                ok ? "true" : "false", uploads - before, model.parts().size(),
                model.triangles(), ready ? "true" : "false", original_parts, original_triangles,
                static_cast<unsigned long long>(fingerprint(model)),
                static_cast<unsigned long long>(original_fingerprint),
                minimum.x, minimum.y, minimum.z, maximum.x, maximum.y, maximum.z,
                original_min.x, original_min.y, original_min.z,
                original_max.x, original_max.y, original_max.z);
}
'''

SCENE_SOURCE = r'''
#include <algorithm>
#include "game.hpp"
#include "bob_model.hpp"
#include "gizlet/gfx.hpp"
#include "gizlet/render3d.hpp"
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <vector>
#define private public
#include "scene.hpp"
#undef private
struct Draw
{
    const gizlet::Mesh3d *mesh;
    gizlet::Mat4 matrix;
};
std::vector<Draw> draws;
std::map<const gizlet::Mesh3d *, std::vector<gizlet::Vertex3d>> uploaded;
namespace gizlet
{
struct Render3d::Impl {};
Render3d::Render3d() = default;
Render3d::~Render3d() = default;
void RenderTargetDeleter::operator()(RenderTarget *) const {}
Mesh3d::~Mesh3d() = default;
Mesh3d::Mesh3d(Mesh3d &&other) noexcept
{
    valid_ = other.valid_;
    uploaded[this] = std::move(uploaded[&other]);
    uploaded.erase(&other);
    other.valid_ = false;
}
Mesh3d &Mesh3d::operator=(Mesh3d &&other) noexcept
{
    valid_ = other.valid_;
    uploaded[this] = std::move(uploaded[&other]);
    uploaded.erase(&other);
    other.valid_ = false;
    return *this;
}
bool Render3d::upload_mesh(std::span<const Vertex3d> vertices, Mesh3d &mesh)
{
    uploaded[&mesh] = {vertices.begin(), vertices.end()};
    mesh.valid_ = true;
    return true;
}
void Render3d::draw_mesh(const Mesh3d &mesh, const Mat4 &matrix, Color)
{
    draws.push_back({&mesh, matrix});
}
}
gizlet::Vec3 point(const gizlet::Mat4 &matrix, gizlet::Vec3 p, float w = 1)
{
    const auto &m = matrix.m;
    return {m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12] * w,
            m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13] * w,
            m[2] * p.x + m[6] * p.y + m[10] * p.z + m[14] * w};
}
const gizlet::Mat4 &matrix_for(const gizlet::Mesh3d &mesh)
{
    for (const auto &draw : draws)
    {
        if (draw.mesh == &mesh)
        {
            return draw.matrix;
        }
    }
    assert(false);
    return draws[0].matrix;
}
int main()
{
    using namespace energy_island;
    using gizlet::Vec3;
    Scene scene;
    Game game;
    const auto load = [&](BobModel &model, const char *name)
    {
        assert(model.load(scene.renderer_, std::string("assets/models/") + name + ".eim"));
    };
    load(scene.lin_, "lin-zhou"); load(scene.li_, "li"); load(scene.pine_, "pine");
    load(scene.rock_, "rock"); load(scene.wood_, "wood-bundle"); load(scene.crystal_, "crystal");
    load(scene.workshop_, "workshop");
    const std::array facility_names{"sun-garden", "windmill", "tide-gate", "island-core"};
    for (std::size_t index = 0; index < facility_names.size(); ++index)
    {
        load(scene.facilities_[index], facility_names[index]);
    }
    const std::array memory_names{"memory-seed", "memory-chime", "memory-tide", "memory-home"};
    for (std::size_t index = 0; index < memory_names.size(); ++index)
    {
        load(scene.memories_[index], memory_names[index]);
    }
    float maximum_joint_error = 0;
    float maximum_forward_error = 0;
    const std::array<Vec3, 4> expected{{{0,0,-1},{1,0,0},{0,0,1},{-1,0,0}}};
    for (int direction = 0; direction < 4; ++direction)
    {
        game.state.facing = static_cast<float>(direction) * 1.57079632679f;
        game.walk_phase = 0.7f;
        game.motion.gait = 1;
        draws.clear(); scene.submitted_triangles_ = 0;
        scene.draw_character(game);
        assert(draws.size() == 1 + scene.lin_.parts().size() + scene.li_.parts().size());
        assert(scene.submitted_triangles_ == 64 + scene.lin_.triangles() + scene.li_.triangles());
        for (const auto &part : scene.lin_.parts())
        {
            if (part.name == "core")
            {
                maximum_forward_error = std::max(maximum_forward_error,
                    gizlet::length(point(matrix_for(part.mesh), {0,0,-1}, 0) - expected[direction]));
            }
            else
            {
                const bool left = part.name.starts_with("left");
                const bool arm = part.name.ends_with("arm");
                const Vec3 pivot{(left ? -1.0f : 1.0f) * (arm ? 0.245f : 0.108f), arm ? 1.28f : 0.83f, 0};
                const Vec3 right{-expected[direction].z, 0, expected[direction].x};
                const Vec3 expected_joint = game.state.player + right * pivot.x + Vec3{0,pivot.y,0};
                maximum_joint_error = std::max(maximum_joint_error,
                    gizlet::length(point(matrix_for(part.mesh), pivot) - expected_joint));
            }
        }
    }
    assert(maximum_forward_error < 0.00001f && maximum_joint_error < 0.00001f);
    game.state.player = {0,2,0};
    scene.decor_ = {{{33.99f,0,0},1,0,false},{{34.01f,0,0},1,0,false}};
    draws.clear(); scene.submitted_triangles_ = 0;
    scene.draw_decor(game, {0,4,8}, {0,3.1f,0});
    assert(draws.size() == 1 && scene.submitted_triangles_ == scene.pine_.triangles());
    int occlusion_checks = 0;
    game.state.player = {0,0,0};
    const auto check_decor = [&](const char *label, Vec3 position, float scale, float yaw,
                                  bool rock, Vec3 eye, Vec3 shoulder, bool visible)
    {
        const auto snapshot = game.encode_snapshot();
        scene.decor_ = {{position,scale,yaw,rock}};
        draws.clear(); scene.submitted_triangles_ = 0;
        scene.draw_decor(game, eye, shoulder);
        const auto &asset = rock ? scene.rock_ : scene.pine_;
        if (draws.size() != (visible ? asset.parts().size() : 0))
        {
            std::fprintf(stderr, "装饰遮挡检查失败: %s\n", label);
            assert(false);
        }
        assert(scene.submitted_triangles_ == (visible ? asset.triangles() : 0));
        assert(game.encode_snapshot() == snapshot);
        ++occlusion_checks;
    };
    check_decor("视线中间", {0,0,4},1,0,false, {0,2,10},{0,2,0},false);
    check_decor("线段反向", {0,0,4},1,0,false, {0,2,0},{0,2,10},false);
    check_decor("旁边树", {4,0,4},1,0,false, {0,2,10},{0,2,0},true);
    check_decor("人物后方", {0,0,-4},1,0,false, {0,2,10},{0,2,0},true);
    check_decor("镜头后方", {0,0,14},1,0,false, {0,2,10},{0,2,0},true);
    check_decor("眼点在模型内", {0,0,8},1,0,false, {0,2,8},{0,2,0},false);
    check_decor("目标在模型内", {0,0,0},1,0,false, {0,2,8},{0,2,0},false);
    check_decor("树顶上方", {0,0,4},1,0,false, {0,7,10},{0,7,0},true);
    check_decor("模型下方", {0,0,4},1,0,false, {0,-0.5f,10},{0,-0.5f,0},true);
    const float edge = scene.pine_.bounds_max().x + 0.35f;
    check_decor("平行面内侧", {0,0,4},1,0,false,
                {edge-0.001f,2,10},{edge-0.001f,2,0},false);
    check_decor("平行面外侧", {0,0,4},1,0,false,
                {edge+0.001f,2,10},{edge+0.001f,2,0},true);
    check_decor("扩张面相切", {0,0,4},1,0,false, {edge,2,10},{edge,2,0},false);
    check_decor("零长视线", {0,0,4},1,0,false, {0,2,4},{0,2,4},true);
    check_decor("短视线保留", {0,0,4},1,0,false, {0,2,4.0005f},{0,2,4},true);
    check_decor("有效短视线", {0,0,4},1,0,false, {0,2,4.0011f},{0,2,4},false);
    check_decor("矮岩挡线", {0,0,4},1,0,true, {0,1.74f,10},{0,1.74f,0},false);
    check_decor("矮岩在线下", {0,0,4},1,0,true, {0,1.76f,10},{0,1.76f,0},true);
    check_decor("旋转缩放岩外侧", {0,0,4},2,1.5707963f,true,
                {2.2f,1,10},{2.2f,1,0},true);
    check_decor("旋转缩放岩内侧", {0,0,4},2,1.5707963f,true,
                {2.1f,1,10},{2.1f,1,0},false);
    check_decor("反向旋转岩外侧", {0,0,4},2,-1.5707963f,true,
                {-2.2f,1,10},{-2.2f,1,0},true);
    check_decor("缩小树在线下", {0,0,4},0.5f,0,false, {0,4,10},{0,4,0},true);
    check_decor("原尺寸树挡线", {0,0,4},1,0,false, {0,4,10},{0,4,0},false);
    check_decor("世界平移", {7,5,4},1,0,false, {7,7,10},{7,7,0},false);
    check_decor("期望镜头挡线", {0,0,7},1,0,false, {0,2,10},{0,2,0},false);
    check_decor("缩短后实际镜头无遮挡", {0,0,7},1,0,false, {0,2,4},{0,2,0},true);
    scene.decor_ = {{{0,0,4},1,0,false},{{5,0,4},1,0,true}};
    draws.clear(); scene.submitted_triangles_ = 0;
    scene.draw_decor(game,{0,2,10},{0,2,0});
    assert(draws.size() == scene.rock_.parts().size());
    assert(scene.submitted_triangles_ == scene.rock_.triangles());
    assert(std::abs(draws[0].matrix.m[12] - 5) < 0.0001f);
    ++occlusion_checks;
    scene.decor_ = {{{0,0,4},1,0,false}};
    const auto restoration_snapshot = game.encode_snapshot();
    for (const bool blocking : {true,false,true})
    {
        draws.clear(); scene.submitted_triangles_ = 0;
        scene.draw_decor(game, blocking ? Vec3{0,2,10} : Vec3{8,2,0}, {0,2,0});
        assert(draws.size() == (blocking ? 0 : scene.pine_.parts().size()));
        assert(scene.submitted_triangles_ == (blocking ? 0 : scene.pine_.triangles()));
        assert(game.encode_snapshot() == restoration_snapshot && scene.decor_.size() == 1);
    }
    ++occlusion_checks;

    int nursery_checks = 0, nursery_hidden = 0, nursery_before = 0, nursery_after = 0;
    for (const bool repaired : {false,true})
    {
        game.new_game(); game.panel = Panel::None;
        game.state.places[2].repaired = repaired;
        game.state.player = places()[2].position + Vec3{0,0,-8};
        game.state.player.y = game.ground_height(game.state.player.x,game.state.player.z);
        scene.rebuild_world(game);
        const auto snapshot = game.encode_snapshot();
        const auto world_fingerprint = scene.world_digest();
        const auto shoulder = game.state.player + Vec3{0,1.1f,0};
        const float yaw = 3.1415927f, pitch = 0.38f;
        float distance = 10;
        Vec3 eye;
        for (int attempt = 0; attempt < 8; ++attempt)
        {
            eye = shoulder + Vec3{std::sin(yaw)*std::cos(pitch)*distance,
                                  std::sin(pitch)*distance,std::cos(yaw)*std::cos(pitch)*distance};
            if (eye.y >= game.ground_height(eye.x,eye.z)+0.4f || distance < 2)
            {
                break;
            }
            distance *= 0.8f;
        }
        draws.clear(); scene.submitted_triangles_ = 0;
        scene.draw_decor(game,shoulder,shoulder);
        const int before = scene.submitted_triangles_;
        const auto before_draws = draws.size();
        draws.clear(); scene.submitted_triangles_ = 0;
        scene.draw_decor(game,eye,shoulder);
        assert(draws.size() < before_draws && scene.submitted_triangles_ < before);
        nursery_before += before; nursery_after += scene.submitted_triangles_;
        nursery_hidden += static_cast<int>(before_draws - draws.size());
        assert(game.encode_snapshot() == snapshot && scene.world_digest() == world_fingerprint);
        draws.clear(); scene.submitted_triangles_ = 0; scene.draw_places(game);
        const auto facilities = draws;
        draws.clear(); scene.submitted_triangles_ = 0; scene.draw_nodes(game);
        const auto resources = draws;
        draws.clear(); scene.draw_decor(game,eye,shoulder);
        draws.clear(); scene.draw_places(game);
        assert(draws.size() == facilities.size());
        for (std::size_t index = 0; index < draws.size(); ++index)
        {
            assert(draws[index].mesh == facilities[index].mesh);
            assert(draws[index].matrix.m == facilities[index].matrix.m);
        }
        draws.clear(); scene.draw_nodes(game);
        assert(draws.size() == resources.size());
        for (std::size_t index = 0; index < draws.size(); ++index)
        {
            assert(draws[index].mesh == resources[index].mesh);
            assert(draws[index].matrix.m == resources[index].matrix.m);
        }
        assert(game.encode_snapshot() == snapshot && scene.world_digest() == world_fingerprint);
        ++nursery_checks;
    }
    int tide_node = -1;
    for (std::size_t i = 0; i < nodes().size(); ++i)
    {
        if (nodes()[i].region == Place::Tide && nodes()[i].item == Item::Crystal)
        {
            tide_node = static_cast<int>(i); break;
        }
    }
    assert(tide_node >= 0);
    for (int place = 2; place <= 4; ++place)
    {
        game.state.places[place] = {true,true,true};
    }
    game.state.boost_order = {3,-1,-1,-1};
    assert(game.active_boosts()[3]);
    const auto node = nodes()[tide_node];
    int distance_checks = 0;
    for (const float distance : {23.99f,24.01f,27.99f,28.01f})
    {
        game.state.player = node.position + Vec3{distance,0,0};
        draws.clear(); scene.submitted_triangles_ = 0; scene.draw_nodes(game);
        bool body = false, marker = false;
        for (const auto &draw : draws)
        {
            if (std::abs(draw.matrix.m[12] - node.position.x) < 0.0001f &&
                std::abs(draw.matrix.m[14] - node.position.z) < 0.0001f)
            {
                body |= draw.mesh == &scene.crystal_.parts()[0].mesh;
                marker |= draw.mesh == &scene.ring_ &&
                    std::abs(draw.matrix.m[13] - game.ground_height(node.position.x,node.position.z) - 1.6f) < 0.0001f;
            }
        }
        assert(body == (distance <= 28) && marker == (distance <= 24));
        ++distance_checks;
    }
    float maximum_facility_error = 0;
    int facility_poses = 0;
    game.state.game_seconds = 4.3f;
    game.panel = Panel::Title;
    for (int place = 2; place < 6; ++place)
    {
        for (bool repaired : {false, true})
        {
            game.state.places[place].repaired = repaired;
            draws.clear(); scene.submitted_triangles_ = 0;
            scene.draw_places(game);
            auto base = places()[place].position;
            base.y = game.ground_height(base.x, base.z);
            for (const auto &part : scene.facilities_[place - 2].parts())
            {
                if (part.name == "water" && !repaired)
                {
                    assert(std::none_of(draws.begin(), draws.end(),
                        [&](const Draw &draw) { return draw.mesh == &part.mesh; }));
                    continue;
                }
                Vec3 pivot{};
                if (part.name == "rotor")
                {
                    pivot = place == 2 ? Vec3{0,2.1f,1.1f}
                            : place == 3 ? Vec3{0,4.6f,-0.25f} : Vec3{0,3,0};
                }
                const auto expected_pivot = base + pivot +
                    Vec3{0, part.name == "gate" && repaired ? 1.0f : 0.0f, 0};
                maximum_facility_error = std::max(maximum_facility_error,
                    gizlet::length(point(matrix_for(part.mesh), pivot) - expected_pivot));
            }
            ++facility_poses;
        }
    }
    assert(maximum_facility_error < 0.00001f);
    game.new_game(); scene.rebuild_world(game);
    const auto &world = uploaded[&scene.world_], &near = uploaded[&scene.near_world_];
    std::size_t prefix = 0;
    while (prefix < near.size() && std::memcmp(&world[prefix], &near[prefix], sizeof(gizlet::Vertex3d)) == 0)
    {
        ++prefix;
    }
    assert(prefix > 0 && near.size() < world.size());
    const auto tail = near.size() - prefix;
    assert(std::memcmp(near.data()+prefix, world.data()+world.size()-tail, tail*sizeof(gizlet::Vertex3d)) == 0);
    std::printf("{\"cardinal_poses\":4,\"forward_error\":%.9f,\"joint_error\":%.9f,\"decor_boundary_checks\":2,\"resource_marker_boundary_checks\":%d,\"world_triangles\":%zu,\"near_triangles\":%zu,\"removed_decor_triangles\":%zu,\"preserved_terrain_prefix_vertices\":%zu,\"facility_poses\":%d,\"facility_pivot_error\":%.9f,\"occlusion_checks\":%d,\"nursery_checks\":%d,\"nursery_hidden_parts\":%d,\"nursery_before_triangles\":%d,\"nursery_after_triangles\":%d,\"state_preserved\":true,\"facility_resource_draws_preserved\":true}\n",
                maximum_forward_error, maximum_joint_error, distance_checks,
                world.size()/3, near.size()/3, (world.size()-near.size())/3, prefix,
                facility_poses, maximum_facility_error, occlusion_checks, nursery_checks,
                nursery_hidden, nursery_before, nursery_after);
}
'''


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def eim(groups):
    data = bytearray(b'EIMODEL1' + struct.pack('<I', len(groups)))
    for name, vertices in groups:
        encoded = name.encode()
        data += struct.pack('<II', len(encoded), len(vertices)) + encoded
        for row in vertices:
            data += struct.pack('<9f', *row)
    return bytes(data)


def converter_module():
    sys.dont_write_bytecode = True
    spec = importlib.util.spec_from_file_location('bob_converter_under_test', ROOT / 'tools/convert_models.py')
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def fixture_metadata(path):
    """只为合法合成EIM制作完整侧车；坏EIM沿用同源哈希侧车测试解析保护。"""
    module = converter_module()
    data = path.read_bytes()
    offset = 12
    groups, records = {}, []
    for group_index in range(struct.unpack_from('<I', data, 8)[0]):
        size, count = struct.unpack_from('<II', data, offset)
        offset += 8
        name = data[offset:offset + size].decode()
        offset += size
        vertices = [struct.unpack_from('<9f', data, offset + i * 36) for i in range(count)]
        offset += count * 36
        groups[name] = vertices
        for component_index, (indices, closed) in enumerate(module.topology_components(vertices)):
            records.append({'group': name, 'node_index': group_index, 'primitive_index': 0,
                            'component_index': component_index, 'primitive_first': 0,
                            'primitive_count': count // 3, 'semantic_mask': 0, 'closed': closed,
                            'node_name': name + '__fixture', 'triangle_indices': indices})
    # EIM允许任意分组顺序，侧车记录使用实际分组索引。
    model = path.stem
    sidecar = bytearray(module.metadata_bytes(model, data, records, groups))
    indices = {name: index for index, name in enumerate(groups)}
    at = 72 + 4 + len(model) + 4
    for record in records:
        struct.pack_into('<I', sidecar, at, indices[record['group']])
        at += 32 + 4 + len(record['node_name']) + 4 + 4 * len(record['triangle_indices'])
    sidecar[8:40] = hashlib.sha256(sidecar[40:]).digest()
    Path(str(path) + '.geom').write_bytes(sidecar)


def glb(document, body):
    payload = json.dumps(document, separators=(',', ':')).encode()
    payload += b' ' * ((-len(payload)) % 4)
    body += bytes((-len(body)) % 4)
    total = 12 + 8 + len(payload) + 8 + len(body)
    return (struct.pack('<III', 0x46546c67, 2, total) +
            struct.pack('<II', len(payload), 0x4e4f534a) + payload +
            struct.pack('<II', len(body), 0x004e4942) + body)


def unpack_glb(path):
    data = path.read_bytes()
    json_size = struct.unpack_from('<I', data, 12)[0]
    document = json.loads(data[20:20 + json_size])
    binary_offset = 20 + json_size
    binary_size = struct.unpack_from('<I', data, binary_offset)[0]
    return document, data[binary_offset + 8:binary_offset + 8 + binary_size]


def repeated_mesh_glb(index_count, groups):
    """小索引源展开成大量顶点，真实检查输出上限而非制造超限GLB。"""
    positions = struct.pack('<9f', 0, 0, 0, 1, 0, 0, 0, 1, 0)
    normals = struct.pack('<9f', *([0, 0, 1] * 3))
    indices = struct.pack('<I', 0) * index_count
    body = positions + normals + indices
    document = {
        'asset': {'version': '2.0', 'generator': 'bob'},
        'buffers': [{'byteLength': len(body)}],
        'bufferViews': [
            {'buffer': 0, 'byteOffset': 0, 'byteLength': len(positions)},
            {'buffer': 0, 'byteOffset': len(positions), 'byteLength': len(normals)},
            {'buffer': 0, 'byteOffset': len(positions) + len(normals), 'byteLength': len(indices)},
        ],
        'accessors': [
            {'bufferView': 0, 'componentType': 5126, 'count': 3, 'type': 'VEC3'},
            {'bufferView': 1, 'componentType': 5126, 'count': 3, 'type': 'VEC3'},
            {'bufferView': 2, 'componentType': 5125, 'count': index_count, 'type': 'SCALAR'},
        ],
        'materials': [{'pbrMetallicRoughness': {'baseColorFactor': [1, 1, 1, 1]}}],
        'meshes': [{'primitives': [{'attributes': {'POSITION': 0, 'NORMAL': 1},
                                     'indices': 2, 'material': 0}]}],
        'nodes': [{'name': name + '__part', 'mesh': 0} for name in groups],
    }
    return document, body


def require(condition, message):
    if not condition:
        raise AssertionError(message)


def build_probe(directory, sdk, name, source, implementation):
    path = directory / (name + '.cpp')
    path.write_text(source)
    binary = directory / name
    compiler = shlex.split(os.environ.get('CXX', 'g++'))
    subprocess.run(compiler + [
        '-std=c++23', '-O2', '-Wall', '-Wextra', '-Wpedantic', '-Werror',
        '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections',
        '-I', str(ROOT / 'src'), '-I', str(sdk / 'include'),
        '-isystem', str(sdk / 'third_party/raylib'),
        str(path), *map(str, implementation), '-o', str(binary),
    ], check=True)
    return binary


def check_loader(directory, probe, report):
    vertex = [0.1, 0.2, 0.3, 0, 0, 1, 0.4, 0.5, 0.6]
    valid = eim([('core', [vertex] * 3)])
    valid_path = directory / 'valid.eim'
    valid_path.write_bytes(valid)
    fixture_metadata(valid_path)
    cases = {f'truncated-{i}': valid[:i] for i in range(len(valid))}
    cases.update({
        'bad-magic': b'BADMODEL' + valid[8:],
        'zero-groups': b'EIMODEL1' + struct.pack('<I', 0),
        'too-many-groups': b'EIMODEL1' + struct.pack('<I', 33),
        'empty-name': eim([('', [vertex] * 3)]),
        'long-name': eim([('x' * 128, [vertex] * 3)]),
        'uppercase-name': eim([('Core', [vertex] * 3)]),
        'nul-name': eim([('co\x00re', [vertex] * 3)]),
        'duplicate-group': eim([('core', [vertex] * 3), ('core', [vertex] * 3)]),
        'zero-vertices': eim([('core', [])]),
        'non-triangle-count': eim([('core', [vertex] * 4)]),
        'too-many-vertices': b'EIMODEL1' + struct.pack('<III', 1, 4, 200001) + b'core',
        'trailing': valid + b'X',
        'oversize-file': valid + bytes(16 * 1024 * 1024),
    })
    for label, component, value in [
        ('position-nan', 0, math.nan), ('position-inf', 1, math.inf),
        ('position-huge', 2, 1e30), ('position-positive-bound', 0, 512),
        ('position-negative-bound', 1, -512), ('bad-normal-small', 5, 0.2),
        ('bad-normal-large', 5, 2), ('normal-nan', 3, math.nan),
        ('rgb-negative', 6, -0.1), ('rgb-too-large', 7, 1.1),
    ]:
        row = list(vertex)
        row[component] = value
        cases[label] = eim([('core', [row] * 3)])
        cases[label + '-second-group'] = eim([('core', [vertex] * 3), ('rotor', [row] * 3)])

    def load(path, baseline=None, fail_call=0):
        args = [str(probe), str(path), str(fail_call)]
        if baseline:
            args.append(str(baseline))
        return json.loads(subprocess.check_output(args, text=True))

    def preserved_bounds(actual):
        return (actual['bounds_min'] == actual['original_bounds_min'] and
                actual['bounds_max'] == actual['original_bounds_max'])

    def expected_bounds(data):
        """从测试输入字节独立取全部坐标，不复用C++边界累积逻辑。"""
        offset = 12
        positions = []
        for _ in range(struct.unpack_from('<I', data, 8)[0]):
            name_size, count = struct.unpack_from('<II', data, offset)
            offset += 8 + name_size
            positions.extend(struct.unpack_from('<3f', data, offset + index * 36)
                             for index in range(count))
            offset += count * 36
        return ([min(position[axis] for position in positions) for axis in range(3)],
                [max(position[axis] for position in positions) for axis in range(3)])

    def exact_bounds(actual, data, label):
        minimum, maximum = expected_bounds(data)
        require(all(math.isclose(value, expected, rel_tol=1e-8, abs_tol=1e-8)
                    for values, expected_values in ((actual['bounds_min'], minimum),
                                                   (actual['bounds_max'], maximum))
                    for value, expected in zip(values, expected_values)),
                f'{label}: 模型边界不匹配 {actual}')

    results = {'invalid_inputs': {}, 'real_models': {}}
    for label, data in cases.items():
        path = directory / (label + '.eim')
        path.write_bytes(data)
        metadata = bytearray(Path(str(valid_path) + '.geom').read_bytes())
        # 保持侧车身份与当前路径一致，使坏EIM由解析保护拒绝。
        name_size = struct.unpack_from('<I', metadata, 72)[0]
        encoded_name = path.stem.encode('ascii')
        metadata[72:76 + name_size] = struct.pack('<I', len(encoded_name)) + encoded_name
        metadata[40:72] = hashlib.sha256(data).digest()
        metadata[8:40] = hashlib.sha256(metadata[40:]).digest()
        Path(str(path) + '.geom').write_bytes(metadata)
        fresh, kept = load(path), load(path, valid_path)
        require(not fresh['loaded'] and fresh['uploads'] == 0 and fresh['parts'] == 0 and
                preserved_bounds(fresh),
                f'{label}: {fresh}')
        require(not kept['loaded'] and kept['uploads'] == 0 and kept['parts'] == 1 and
                kept['triangles'] == 1 and kept['fingerprint'] == kept['original_fingerprint'] and
                preserved_bounds(kept),
                f'{label}: {kept}')
        results['invalid_inputs'][label] = {'fresh': fresh, 'preserved_previous': kept}
    two_path = directory / 'valid-two.eim'
    second_vertices = [list(vertex) for _ in range(3)]
    second_vertices[0][:3] = [-2, 5, -4]
    second_vertices[1][:3] = [6, -3, 8]
    second_vertices[2][:3] = [1, 2, 3]
    two_path.write_bytes(eim([('core', [vertex] * 3), ('rotor', second_vertices)]))
    fixture_metadata(two_path)
    failure = load(two_path, valid_path, 3)
    require(not failure['loaded'] and failure['uploads'] == 2 and failure['parts'] == 1 and
            failure['triangles'] == 1 and failure['fingerprint'] == failure['original_fingerprint'] and
            preserved_bounds(failure),
            f'上传失败保护: {failure}')
    results['upload_failure'] = failure
    results['successful_replacement'] = load(two_path, valid_path)
    exact_bounds(results['successful_replacement'], two_path.read_bytes(), '双组成功替换')
    require(results['successful_replacement']['bounds_min'] == [-2, -3, -4] and
            results['successful_replacement']['bounds_max'] == [6, 5, 8],
            '双组边界未跨组累积')
    results['positive_only_bounds'] = load(valid_path)
    exact_bounds(results['positive_only_bounds'], valid, '全正坐标不能含原点')
    negative = [list(vertex) for _ in range(3)]
    negative[0][:3] = [-7, -8, -9]
    negative[1][:3] = [-4, -5, -6]
    negative[2][:3] = [-1, -2, -3]
    negative_path = directory / 'valid-negative.eim'
    negative_path.write_bytes(eim([('core', negative)]))
    fixture_metadata(negative_path)
    results['negative_only_bounds'] = load(negative_path)
    exact_bounds(results['negative_only_bounds'], negative_path.read_bytes(), '全负坐标不能含原点')
    for name, expected in sorted(report.items()):
        path = ROOT / 'assets/models' / expected['output']
        actual = load(path)
        require(actual['loaded'] and actual['ready'] and actual['parts'] == len(expected['groups']) and
                actual['uploads'] == len(expected['groups']) and actual['triangles'] == expected['triangles'],
                f'{path.name}: {actual}')
        require(sha256(path) == expected['sha256'], f'{path.name}: 输出哈希不匹配')
        exact_bounds(actual, path.read_bytes(), path.name)
        results['real_models'][name] = actual
    return results


def check_converter(directory, report):
    source = ROOT / 'tools/convert_models.py'
    sys.dont_write_bytecode = True
    spec = importlib.util.spec_from_file_location('bob_converter_under_test', source)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    convert = module.convert
    original, binary = unpack_glb(ROOT / 'assets/models/pine.glb')
    mesh_node = next(index for index, node in enumerate(original['nodes']) if 'mesh' in node)
    mesh_index = original['nodes'][mesh_node]['mesh']
    index_accessor = original['meshes'][mesh_index]['primitives'][0]['indices']
    mutations = {
        'negative-view-offset': lambda doc: doc['bufferViews'][0].update(byteOffset=-4),
        'negative-accessor-offset': lambda doc: doc['accessors'][0].update(byteOffset=-4),
        'oversized-view': lambda doc: doc['bufferViews'][0].update(byteLength=len(binary) + 1),
        'oversized-accessor-count': lambda doc: doc['accessors'][0].update(count=200001),
        'node-transform': lambda doc: doc['nodes'][mesh_node].update(translation=[1, 0, 0]),
        'bad-group-name': lambda doc: doc['nodes'][mesh_node].update(name='Core__trunk'),
        'zero-declared-buffer-length': lambda doc: doc['buffers'][0].update(byteLength=0),
        'negative-mesh-reference': lambda doc: doc['nodes'][mesh_node].update(mesh=-1),
        'empty-part': lambda doc: doc['meshes'][mesh_index].update(primitives=[]),
        'empty-group': lambda doc: (doc.update(nodes=[doc['nodes'][mesh_node]]),
                                   doc['meshes'][mesh_index].update(primitives=[])),
        'zero-index-count': lambda doc: doc['accessors'][index_accessor].update(count=0),
    }
    cases = {}
    for label, mutate in mutations.items():
        document = copy.deepcopy(original)
        mutate(document)
        cases[label] = glb(document, binary)
    expanded, body = repeated_mesh_glb(160002, ['core', 'second', 'third'])
    cases['expanded-output-over-16mib'] = glb(expanded, body)
    oversized, body = repeated_mesh_glb(120000, ['core', 'core'])
    cases['expanded-group-over-200000-vertices'] = glb(oversized, body)
    results = {'invalid_inputs': {}, 'repeated_exports': {}}
    for label, data in cases.items():
        path = directory / (label + '.glb')
        path.write_bytes(data)
        destination = path.with_suffix('.eim')
        sentinel = b'previous-valid-resource'
        destination.write_bytes(sentinel)
        try:
            convert(path)
        except (AssertionError, KeyError, IndexError, ValueError, TypeError, struct.error) as error:
            require(destination.read_bytes() == sentinel, f'{label}: 拒绝坏源时覆盖旧输出')
            results['invalid_inputs'][label] = {'rejected': True, 'error': type(error).__name__,
                                               'previous_output_preserved': True}
        else:
            raise AssertionError(f'{label}: 转换器接受了无效GLB')
    for name, expected in sorted(report.items()):
        path = ROOT / 'assets/models' / expected['source']
        copied = directory / path.name
        copied.write_bytes(path.read_bytes())
        first = convert(copied)
        initial_bytes = copied.with_suffix('.eim').read_bytes()
        second = convert(copied)
        require(first == second and initial_bytes == copied.with_suffix('.eim').read_bytes(),
                f'{path.name}: 同源两次导出不一致')
        require(initial_bytes == path.with_suffix('.eim').read_bytes(), f'{path.name}: 与正式输出不一致')
        require(first['source_sha256'] == sha256(path) and first['sha256'] == expected['sha256'],
                f'{path.name}: 导出哈希不匹配')
        results['repeated_exports'][name] = {'identical': True, 'sha256': first['sha256'],
                                            'triangles': first['triangles'], 'groups': first['groups']}
    return results


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, default=ROOT / 'build/bob-current-review/results.json')
    args = parser.parse_args()
    sdk = Path(os.environ.get('GIZLET_SDK_DIR', str(ROOT / '../../sdk'))).resolve()
    report = json.loads((ROOT / 'assets/models/report.json').read_text())
    expected_names = {'lin-zhou', 'li', 'pine', 'rock', 'wood-bundle', 'crystal', 'workshop',
                      'sun-garden', 'windmill', 'tide-gate', 'island-core',
                      'memory-seed', 'memory-chime', 'memory-tide', 'memory-home'}
    require(set(report) == expected_names, '正式资产清单不是约定的15模型')
    expected_groups = {name: {'core'} for name in expected_names}
    expected_groups['lin-zhou'] = {'core', 'left_arm', 'right_arm', 'left_leg', 'right_leg'}
    expected_groups['li'] = {'core', 'left_leg', 'right_leg'}
    for name in ('sun-garden', 'windmill', 'island-core'):
        expected_groups[name] = {'core', 'rotor'}
    expected_groups['sun-garden'].add('water')
    expected_groups['tide-gate'] = {'core', 'gate'}
    expected_groups['memory-chime'] = {'core', 'chime'}
    for name, expected in report.items():
        require(set(expected['groups']) == expected_groups[name], f'{name}: 动作分组不符合约定')
        require(expected['up_axis'] == 'Y' and expected['forward_axis'] == '-Z',
                f'{name}: 坐标轴不符合Bob导出约定')
    directory = ROOT / 'build/bob-current-review'
    directory.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='models-', dir=directory) as temporary:
        work = Path(temporary)
        loader = build_probe(work, sdk, 'loader-probe', LOADER_SOURCE,
                             [ROOT / 'src/bob_model.cpp', ROOT / 'src/model_geometry.cpp'])
        scene = build_probe(work, sdk, 'scene-probe', SCENE_SOURCE, [ROOT / 'src/scene.cpp',
                            ROOT / 'src/bob_model.cpp', ROOT / 'src/model_geometry.cpp',
                            ROOT / 'src/world_geometry.cpp', ROOT / 'src/game.cpp', ROOT / 'src/content.cpp', ROOT / 'src/production_content.cpp',
                            sdk / 'src/math3d.cpp'])
        result = {'scope': '真实转换器和C++源码，CPU mock上传/绘制；不代表真实GPU、掌机或物理体验',
                  'loader': check_loader(work, loader, report), 'converter': check_converter(work, report),
                  'scene': json.loads(subprocess.check_output([str(scene)], cwd=ROOT, text=True)),
                  'input_sha256': {str(path.relative_to(ROOT)): sha256(path) for path in [
                      ROOT / 'tools/convert_models.py', ROOT / 'src/bob_model.cpp',
                      ROOT / 'src/bob_model.hpp', ROOT / 'src/scene.cpp', ROOT / 'src/scene.hpp',
                      ROOT / 'src/game.cpp', ROOT / 'src/game.hpp', ROOT / 'src/content.cpp',
                      ROOT / 'src/content.hpp', ROOT / 'scripts/test_models.py',
                      ROOT / 'assets/models/report.json']}}
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(json.dumps(result, ensure_ascii=False, indent=2) + '\n')
    print(f'Bob回归通过：{len(result["loader"]["invalid_inputs"]) * 2}项坏EIM读取保护，'
          f'{len(result["converter"]["invalid_inputs"])}项坏GLB保护，15模型重复导出／加载，'
          f'四向关节与短距边界，{result["scene"]["occlusion_checks"]}项装饰遮挡及'
          f'{result["scene"]["nursery_checks"]}项苗圃状态检查；CPU mock，不代表真机')
    print(args.output)


if __name__ == '__main__':
    main()

#!/usr/bin/env python3
"""检查环境线索与修复活动的真实Scene源码；CPU绘制mock不代表GPU或真机体验。"""
import argparse
import json
import os
from pathlib import Path
import subprocess
import tempfile

from test_models import ROOT, SCENE_SOURCE, build_probe, sha256


SOURCE = SCENE_SOURCE.split('int main()\n', 1)[0] + r'''
#include <algorithm>
#include <bit>
#include <cstdint>
#include <limits>
std::vector<gizlet::Vertex3d> activity_vertices;
int activity_draws{};
namespace gizlet
{
bool Render3d::init() { return true; }
void Render3d::draw_triangles(std::span<const Vertex3d> vertices, const Mat4 &matrix,
                              Color tint, bool lit)
{
    assert(matrix.m == Mat4::identity().m && !lit);
    assert(tint.r == 255 && tint.g == 255 && tint.b == 255 && tint.a == 255);
    ++activity_draws;
    activity_vertices.insert(activity_vertices.end(), vertices.begin(), vertices.end());
}
}
std::uint64_t fingerprint(const std::vector<gizlet::Vertex3d> &vertices)
{
    std::uint64_t digest = 14695981039346656037ull;
    for (const auto &v : vertices)
    {
        const std::array values{v.x, v.y, v.z, v.nx, v.ny, v.nz, v.r, v.g, v.b};
        for (float value : values)
        {
            assert(std::isfinite(value));
            const auto bits = std::bit_cast<std::uint32_t>(value);
            digest = (digest ^ bits) * 1099511628211ull;
        }
        assert(v.r >= 0 && v.r <= 1 && v.g >= 0 && v.g <= 1 && v.b >= 0 && v.b <= 1);
        assert(std::abs(gizlet::length({v.nx, v.ny, v.nz}) - 1) < 0.0001f);
    }
    assert(vertices.size() % 3 == 0);
    return digest;
}
std::vector<gizlet::Vertex3d> activity(energy_island::Scene &scene, energy_island::Game &game,
                                     int expected_triangles)
{
    const auto snapshot = game.encode_snapshot();
    assert(!snapshot.empty());
    const auto notice = game.notice;
    const auto repair_place = game.repair_place;
    const auto repair_flash = game.repair_flash;
    const auto save_requested = game.save_requested;
    activity_vertices.clear();
    activity_draws = 0;
    scene.submitted_triangles_ = 0;
    scene.draw_activity(game);
    assert(static_cast<int>(activity_vertices.size() / 3) == expected_triangles);
    assert(scene.submitted_triangles_ == expected_triangles);
    assert(activity_draws == (expected_triangles == 0 ? 0 : 1));
    assert(game.encode_snapshot() == snapshot && game.notice == notice);
    assert(game.repair_place == repair_place && game.repair_flash == repair_flash);
    assert(game.save_requested == save_requested);
    fingerprint(activity_vertices);
    return activity_vertices;
}
void move_to(energy_island::Game &game, gizlet::Vec3 p)
{
    p.y = game.ground_height(p.x, p.z);
    game.state.player = p;
}
void repair_all(energy_island::Game &game)
{
    game.new_game();
    game.panel = energy_island::Panel::None;
    game.state.inventory.fill(100);
    for (int place = 2; place <= 5; ++place)
    {
        move_to(game, energy_island::places()[place].position);
        assert(game.perform({energy_island::CommandType::Repair, place}));
    }
    assert(game.valid_state(game.state));
    // 本组检查稳定修后环境；当次机械归位由motion探针单独验证。
    const auto snapshot = game.encode_snapshot();
    assert(game.restore_snapshot(snapshot) == energy_island::LoadStatus::Ok);
    game.panel = energy_island::Panel::None;
}
void stop_exports(energy_island::Game &game)
{
    for (int place = 2; place <= 4; ++place)
    {
        move_to(game, energy_island::places()[place].position);
        if (game.state.places[place].export_enabled)
        {
            assert(game.perform({energy_island::CommandType::Export, place}));
        }
    }
    assert(game.energy_capacity() == 0);
}
float mean_red(const std::vector<gizlet::Vertex3d> &vertices)
{
    assert(!vertices.empty());
    float total = 0;
    for (const auto &vertex : vertices) { total += vertex.r; }
    return total / static_cast<float>(vertices.size());
}
gizlet::Mat4 chime_matrix(energy_island::Scene &scene, energy_island::Game &game)
{
    draws.clear();
    const auto snapshot = game.encode_snapshot();
    scene.draw_places(game);
    assert(game.encode_snapshot() == snapshot);
    int count = 0;
    gizlet::Mat4 result;
    const auto &parts = scene.memories_[1].parts();
    const auto chime = std::find_if(parts.begin(), parts.end(),
                                    [](const auto &part) { return part.name == "chime"; });
    assert(chime != parts.end());
    for (const auto &draw : draws)
    {
        if (draw.mesh == &chime->mesh)
        {
            result = draw.matrix;
            ++count;
        }
    }
    assert(count == 1);
    return result;
}
int main()
{
    using namespace energy_island;
    using gizlet::Vec3;
    Scene scene;
    assert(scene.init());
    const auto water_part = std::find_if(scene.facilities_[0].parts().begin(),
                                       scene.facilities_[0].parts().end(),
                                       [](const auto &part) { return part.name == "water"; });
    assert(water_part != scene.facilities_[0].parts().end());
    const auto draw_water = [&](Game &candidate, bool expected)
    {
        const auto snapshot = candidate.encode_snapshot();
        draws.clear();
        scene.draw_places(candidate);
        const auto count = std::count_if(draws.begin(), draws.end(),
                                        [&](const auto &draw) { return draw.mesh == &water_part->mesh; });
        assert(count == (expected ? 1 : 0));
        assert(candidate.encode_snapshot() == snapshot);
    };
    Game game;
    game.new_game();
    game.panel = Panel::None;
    move_to(game, places()[2].position);
    draw_water(game, false);
    activity(scene, game, 0);
    move_to(game, places()[5].position);
    game.state.game_seconds = 4;
    const auto weak = activity(scene, game, 60);
    game.state.game_seconds = 0.6f;
    const auto pulse = activity(scene, game, 60);
    assert(mean_red(pulse) > mean_red(weak));

    repair_all(game);
    game.state.game_seconds = 2.25f;
    move_to(game, places()[5].position);
    const auto supplied_light = activity(scene, game, 60);
    move_to(game, places()[2].position);
    draw_water(game, true);
    const auto water = activity(scene, game, 24);
    assert(fingerprint(activity(scene, game, 24)) == fingerprint(water));
    game.state.game_seconds += 0.5f;
    assert(fingerprint(activity(scene, game, 24)) != fingerprint(water));
    game.state.game_seconds = 2.25f;
    stop_exports(game);
    move_to(game, places()[2].position);
    draw_water(game, true);
    assert(fingerprint(activity(scene, game, 24)) == fingerprint(water));
    const auto water_save = game.encode_snapshot();
    Game restored;
    assert(restored.restore_snapshot(water_save) == LoadStatus::Ok);
    assert(restored.energy_capacity() == 0 && restored.state.places[2].repaired);
    draw_water(restored, true);
    assert(fingerprint(activity(scene, restored, 24)) == fingerprint(water));
    restored.panel = Panel::Pause;
    for (int frame = 0; frame < 20; ++frame) { restored.update({}, 0.05f); }
    assert(restored.state.game_seconds == 2.25f);
    assert(fingerprint(activity(scene, restored, 24)) == fingerprint(water));
    restored.suspend_input();
    assert(fingerprint(activity(scene, restored, 24)) == fingerprint(water));

    move_to(game, places()[5].position);
    const auto light = activity(scene, game, 60);
    assert(fingerprint(light) == fingerprint(supplied_light));
    assert(mean_red(light) > mean_red(pulse));
    game.state.game_seconds += 0.5f;
    assert(fingerprint(activity(scene, game, 60)) != fingerprint(light));
    game.state.game_seconds = 2.25f;
    assert(game.perform({CommandType::Ending, 0}));
    assert(fingerprint(activity(scene, game, 60)) == fingerprint(light));
    const auto core_save = game.encode_snapshot();
    assert(restored.restore_snapshot(core_save) == LoadStatus::Ok);
    assert(restored.state.places[5].repaired && restored.state.ending_seen);
    assert(fingerprint(activity(scene, restored, 60)) == fingerprint(light));
    const float core_ground = game.ground_height(places()[5].position.x, places()[5].position.z);
    std::vector<gizlet::Vertex3d> beacon;
    Vec3 beacon_center{};
    for (const auto &v : light)
    {
        if (v.y - core_ground > 5)
        {
            beacon.push_back(v);
            beacon_center += Vec3{v.x, v.y - core_ground, v.z};
        }
    }
    assert(beacon.size() / 3 == 12);
    beacon_center = beacon_center / static_cast<float>(beacon.size());
    assert(gizlet::length(beacon_center - (places()[5].position + Vec3{0, 5.99f, 1.07f})) < 0.0001f);
    move_to(game, (places()[2].position + places()[5].position) * 0.5f);
    activity(scene, game, 84);

    for (const int place : {2, 5})
    {
        const Vec3 direction = place == 2 ? Vec3{-1, 0, 0} : Vec3{1, 0, 0};
        for (float distance : {33.99f, 34.0f, 34.01f})
        {
            move_to(game, places()[place].position + direction * distance);
            activity(scene, game, distance <= 34 ? (place == 2 ? 24 : 60) : 0);
        }
    }

    game.new_game();
    game.panel = Panel::None;
    move_to(game, records()[3].position);
    draws.clear();
    scene.draw_places(game);
    const auto &home = scene.memories_[3].parts();
    const auto arrow_part = std::find_if(home.begin(), home.end(),
                                        [](const auto &part) { return part.name == "core"; });
    assert(arrow_part != home.end());
    const auto unread_arrow = matrix_for(arrow_part->mesh);
    const Vec3 expected = gizlet::normalized(places()[0].position - records()[3].position);
    const float direction_error = gizlet::length(point(unread_arrow, {1, 0, 0}, 0) - expected);
    assert(direction_error < 0.000001f);
    assert(game.perform({CommandType::ReadRecord, 3}));
    const auto read_snapshot = game.encode_snapshot();
    draws.clear();
    scene.draw_places(game);
    assert(matrix_for(arrow_part->mesh).m == unread_arrow.m && game.encode_snapshot() == read_snapshot);
    const auto &arrow = uploaded[&arrow_part->mesh];
    assert(arrow.size() / 3 == 380);
    fingerprint(arrow);
    const auto sign_face = [](const auto &v)
    { return v.y > 0.91f && v.y < 1.25f && std::abs(std::abs(v.z) - 0.035f) < 0.00001f; };
    assert(std::any_of(arrow.begin(), arrow.end(), [&](const auto &v) { return sign_face(v) && v.nz > 0.9f; }));
    assert(std::any_of(arrow.begin(), arrow.end(), [&](const auto &v) { return sign_face(v) && v.nz < -0.9f; }));

    move_to(game, records()[1].position);
    game.state.game_seconds = 0;
    const auto still = chime_matrix(scene, game);
    game.state.game_seconds = 1;
    assert(chime_matrix(scene, game).m == still.m);
    repair_all(game);
    move_to(game, records()[1].position);
    game.state.game_seconds = 1;
    const auto supplied_chime = chime_matrix(scene, game);
    stop_exports(game);
    move_to(game, records()[1].position);
    game.state.game_seconds = 0;
    const auto chime_start = chime_matrix(scene, game);
    game.state.game_seconds = 1;
    const auto chime_moving = chime_matrix(scene, game);
    assert(chime_moving.m != chime_start.m && chime_moving.m == supplied_chime.m);
    assert(chime_matrix(scene, game).m == chime_moving.m);
    const auto chime_axis = gizlet::normalized(point(chime_moving, {0, 1, 0}, 0));
    assert(std::acos(std::clamp(chime_axis.y, -1.0f, 1.0f)) < 0.1f);

    game.new_game();
    const auto rope_snapshot = game.encode_snapshot();
    scene.rebuild_world(game);
    assert(game.encode_snapshot() == rope_snapshot);
    std::vector<gizlet::Vertex3d> rope;
    for (const auto &v : uploaded[&scene.near_world_])
    {
        if (std::abs(v.r - 57.0f / 255) < 0.0001f &&
            std::abs(v.g - 126.0f / 255) < 0.0001f &&
            std::abs(v.b - 182.0f / 255) < 0.0001f) { rope.push_back(v); }
    }
    assert(!rope.empty());
    fingerprint(rope);
    const Vec3 lateral{-expected.z, 0, expected.x};
    float first = std::numeric_limits<float>::max(), last = -first;
    float minimum_clearance = std::numeric_limits<float>::max();
    for (const auto &v : rope)
    {
        const Vec3 p{v.x, 0, v.z};
        const Vec3 offset = p - records()[3].position;
        const float along = gizlet::dot(offset, expected);
        first = std::min(first, along); last = std::max(last, along);
        assert(std::abs(gizlet::dot(offset, lateral) - 1.4f) < 0.04f);
        for (const auto &node : nodes())
        {
            if (node.bootstrap) { minimum_clearance = std::min(minimum_clearance, distance_xz(p, node.position)); }
        }
    }
    assert(last - first > distance_xz(records()[3].position, places()[0].position) - 0.1f);
    assert(minimum_clearance > 0.6f);
    const auto channel_bed = [&]
    {
        std::vector<gizlet::Vertex3d> bed;
        for (const auto &v : uploaded[&scene.near_world_])
        {
            if (v.z > places()[2].position.z + 5.7f && v.z < places()[2].position.z + 6.5f &&
                v.x > places()[2].position.x - 6.7f && v.x < places()[2].position.x + 0.7f &&
                std::abs(v.r - 145.0f / 255) < 0.0001f &&
                std::abs(v.g - 109.0f / 255) < 0.0001f &&
                std::abs(v.b - 80.0f / 255) < 0.0001f) { bed.push_back(v); }
        }
        assert(bed.size() / 3 == 12);
        const float floor = game.ground_height(places()[2].position.x, places()[2].position.z) - 0.51f;
        int buried = 0;
        for (const auto &v : bed)
        {
            if (std::abs(v.y - floor) < 0.0001f)
            {
                assert(v.y < game.ground_height(v.x, v.z));
                ++buried;
            }
        }
        assert(buried > 0);
        return bed;
    };
    const auto dry_bed = channel_bed();
    repair_all(game);
    stop_exports(game);
    scene.rebuild_world(game);
    assert(fingerprint(channel_bed()) == fingerprint(dry_bed));
    std::printf("{\"water_triangles\":24,\"core_triangles\":60,\"combined_triangles\":84,"
                "\"max_activity_submissions\":1,\"distance_boundary_checks\":6,"
                "\"water_export_and_restore\":true,\"core_ending_and_restore\":true,"
                "\"paused_clock_unchanged\":true,\"draw_snapshot_unchanged\":true,"
                "\"beacon_triangles\":12,\"beacon_height_m\":5.99,\"channel_bed_grounded\":true,"
                "\"model_water_repair_export_restore\":true,\"model_water_triangles\":%zu,"
                "\"arrow_triangles\":%zu,\"arrow_direction\":[%.9g,0,%.9g],"
                "\"arrow_direction_error\":%.9g,\"arrow_two_sided\":true,"
                "\"chime_repair_clock\":true,\"rope_triangles\":%zu,"
                "\"rope_bootstrap_min_clearance_m\":%.9g}\n",
                water_part->vertices.size() / 3, arrow.size() / 3, expected.x, expected.z,
                direction_error, rope.size() / 3,
                minimum_clearance);
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, default=ROOT / 'build/environment-validation.json')
    args = parser.parse_args()
    sdk = Path(os.environ.get('GIZLET_SDK_DIR', str(ROOT / '../../sdk'))).resolve()
    directory = ROOT / 'build/environment-probe'
    directory.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='probe-', dir=directory) as temporary:
        probe = build_probe(Path(temporary), sdk, 'environment', SOURCE, [
            ROOT / 'src/scene.cpp', ROOT / 'src/bob_model.cpp', ROOT / 'src/model_geometry.cpp',
            ROOT / 'src/world_geometry.cpp', ROOT / 'src/game.cpp',
            ROOT / 'src/content.cpp', ROOT / 'src/production_content.cpp',
            sdk / 'src/math3d.cpp', sdk / 'src/env.cpp',
        ])
        environment = dict(os.environ, GIZLET_APP_DIR=str(ROOT))
        result = {
            'scope': '实际Scene及规则源码，CPU mock上传/绘制；不代表GPU、设备性能、FN生命周期或实体体验',
            'environment': json.loads(subprocess.check_output([str(probe)], cwd=ROOT,
                                                           env=environment, text=True)),
            'input_sha256': {str(path.relative_to(ROOT)): sha256(path) for path in [
                ROOT / 'src/scene.cpp', ROOT / 'src/scene.hpp', ROOT / 'src/game.cpp',
                ROOT / 'src/game.hpp', ROOT / 'src/content.cpp', ROOT / 'src/content.hpp',
                ROOT / 'src/production_content.cpp', ROOT / 'src/production_content.hpp',
                ROOT / 'src/model_geometry.cpp', ROOT / 'src/model_geometry.hpp',
                ROOT / 'src/world_geometry.cpp', ROOT / 'src/world_geometry.hpp',
                ROOT / 'src/facility_pose.hpp',
                ROOT / 'scripts/test_environment.py', ROOT / 'scripts/test_models.py',
            ]},
        }
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(result, ensure_ascii=False, indent=2) + '\n')
    print('环境回归通过：蓝绳／双面归家箭头、修复／停供／读档、水纹／灯／风铃计时、'
          '6项距离边界、合批成本与只读快照；CPU mock，不代表真机')
    print(args.output)


if __name__ == '__main__':
    main()

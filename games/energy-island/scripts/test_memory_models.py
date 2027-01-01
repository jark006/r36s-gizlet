#!/usr/bin/env python3
"""验证四记录的实际模型／Scene变换；CPU mock绘制不代表GPU或掌机体验。"""
import argparse
import json
import os
from pathlib import Path
import subprocess
import tempfile

from test_models import ROOT, SCENE_SOURCE, build_probe, sha256


PREFIX = SCENE_SOURCE.split('int main()\n', 1)[0]
PREFIX = PREFIX.replace('    gizlet::Mat4 matrix;\n};',
                        '    gizlet::Mat4 matrix;\n    Color tint;\n};')
OLD_DRAW = '''void Render3d::draw_mesh(const Mesh3d &mesh, const Mat4 &matrix, Color)
{
    draws.push_back({&mesh, matrix});
}'''
NEW_DRAW = '''void Render3d::draw_mesh(const Mesh3d &mesh, const Mat4 &matrix, Color tint)
{
    draws.push_back({&mesh, matrix, tint});
}'''
assert OLD_DRAW in PREFIX, '共享CPU绘制mock接口已变化，需要复核'
PREFIX = PREFIX.replace(OLD_DRAW, NEW_DRAW)

SOURCE = PREFIX + r'''
#include <set>
#include <string>
int main()
{
    using namespace energy_island;
    using gizlet::Vec3;
    Scene scene;
    Game game;
    game.new_game();
    game.panel = Panel::None;
    game.state.places[3].discovered = true;
    constexpr std::array names{"memory-seed", "memory-chime", "memory-tide", "memory-home"};
    constexpr std::array triangle_counts{856, 760, 504, 380};
    int topology_checks = 0, position_checks = 0, scenario_checks = 0, boundary_checks = 0;
    float max_position_error = 0, max_pivot_error = 0, max_forward_error = 0;
    for (std::size_t index = 0; index < names.size(); ++index)
    {
        auto &model = scene.memories_[index];
        assert(model.load(scene.renderer_, std::string{"assets/models/"} + names[index] + ".eim"));
        assert(model.triangles() == triangle_counts[index]);
        assert(model.parts().size() == (index == 1 ? 2 : 1));
        std::set<std::pair<unsigned, unsigned>> source_primitives;
        for (const auto &component : model.geometry().components())
        {
            assert(component.closed && component.semantic_mask == 0 && component.component_index == 0);
            assert(source_primitives.emplace(component.node_index, component.primitive_index).second);
            ++topology_checks;
        }
    }
    assert(topology_checks == 67);
    const auto move_to = [&](Vec3 p)
    {
        p.y = game.ground_height(p.x, p.z);
        game.state.player = p;
    };
    const auto mesh_count = [&](std::size_t index)
    {
        int count = 0;
        for (const auto &part : scene.memories_[index].parts())
        {
            count += static_cast<int>(std::count_if(draws.begin(), draws.end(),
                            [&](const auto &draw) { return draw.mesh == &part.mesh; }));
        }
        return count;
    };
    for (std::size_t index = 0; index < names.size(); ++index)
    {
        for (bool repaired : {false, true})
        {
            game.state.places[3].repaired = repaired;
            for (bool exported : {false, true})
            {
                if (!repaired && exported) { continue; }
                game.state.places[3].export_enabled = exported;
                for (bool read : {false, true})
                {
                    game.state.read_records = read ? 1u << index : 0;
                    for (float time : {0.0f, 0.75f, 1.5f, 3.0f})
                    {
                        game.state.game_seconds = time;
                        move_to(records()[index].position);
                        assert(game.valid_state(game.state));
                        const auto snapshot = game.encode_snapshot();
                        assert(!snapshot.empty());
                        const auto notice = game.notice;
                        const auto requested = game.save_requested;
                        draws.clear();
                        scene.submitted_triangles_ = 0;
                        scene.draw_places(game);
                        assert(mesh_count(index) == static_cast<int>(scene.memories_[index].parts().size()));
                        assert(game.encode_snapshot() == snapshot && game.notice == notice);
                        assert(game.save_requested == requested);
                        Vec3 p = records()[index].position;
                        p.y = game.ground_height(p.x, p.z);
                        const Vec3 forward = gizlet::normalized(places()[0].position - records()[3].position);
                        const Vec3 local_z{-forward.z, 0, forward.x};
                        int triangles = 0;
                        for (const auto &part : scene.memories_[index].parts())
                        {
                            const auto found = std::find_if(draws.begin(), draws.end(),
                                                [&](const auto &draw) { return draw.mesh == &part.mesh; });
                            assert(found != draws.end());
                            const auto &matrix = found->matrix;
                            assert(found->tint.a == 255);
                            assert(found->tint.r == (read ? 213 : 255));
                            assert(found->tint.g == (read ? 223 : 255));
                            assert(found->tint.b == (read ? 203 : 255));
                            if (index == 1 && part.name == "chime")
                            {
                                const float error = gizlet::length(point(matrix, {0.5f, 1.9f, 0}) -
                                                                  (p + Vec3{0.5f, 1.9f, 0}));
                                max_pivot_error = std::max(max_pivot_error, error);
                                assert(error < 0.00003f);
                            }
                            if (index == 3)
                            {
                                const float error = gizlet::length(point(matrix, {1, 0, 0}, 0) - forward);
                                max_forward_error = std::max(max_forward_error, error);
                                assert(error < 0.000001f);
                            }
                            for (const auto &v : part.vertices)
                            {
                                const Vec3 local{v.x, v.y, v.z};
                                Vec3 expected = p + local;
                                if (index == 3)
                                {
                                    expected = p + forward * local.x + Vec3{0, local.y, 0} + local_z * local.z;
                                }
                                else if (index == 1 && part.name == "chime")
                                {
                                    const float angle = repaired ? std::sin(time * 1.4f) * 0.09f : 0;
                                    const float x = local.x - 0.5f, y = local.y - 1.9f;
                                    expected = p + Vec3{0.5f + std::cos(angle) * x - std::sin(angle) * y,
                                                       1.9f + std::sin(angle) * x + std::cos(angle) * y,
                                                       local.z};
                                }
                                const float error = gizlet::length(point(matrix, local) - expected);
                                max_position_error = std::max(max_position_error, error);
                                assert(error < 0.00003f);
                                ++position_checks;
                            }
                            triangles += static_cast<int>(part.vertices.size() / 3);
                        }
                        assert(triangles == triangle_counts[index]);
                        assert(scene.submitted_triangles_ >= triangles);
                        ++scenario_checks;
                    }
                }
            }
        }
        for (float distance : {34.99f, 35.0f, 35.01f})
        {
            move_to(records()[index].position + Vec3{distance, 0, 0});
            draws.clear();
            scene.draw_places(game);
            assert(mesh_count(index) == (distance <= 35 ? static_cast<int>(scene.memories_[index].parts().size()) : 0));
            ++boundary_checks;
        }
    }
    std::printf("{\"models\":4,\"total_triangles\":2500,\"group_submissions\":[1,2,1,1],"
                "\"topology_checks\":%d,\"position_checks\":%d,\"scenario_checks\":%d,"
                "\"distance_boundary_checks\":%d,\"max_position_error_m\":%.9g,"
                "\"max_pivot_error_m\":%.9g,\"max_forward_error\":%.9g,"
                "\"core_fixed\":true,\"export_independent\":true,\"read_only_snapshot\":true,"
                "\"read_tint_preserves_transform\":true,\"all_closed_single_component\":true,"
                "\"all_semantic_masks_zero\":true}\n",
                topology_checks, position_checks, scenario_checks, boundary_checks,
                max_position_error, max_pivot_error, max_forward_error);
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, default=ROOT / 'build/memory-model-validation.json')
    args = parser.parse_args()
    sdk = Path(os.environ.get('GIZLET_SDK_DIR', str(ROOT / '../../sdk'))).resolve()
    directory = ROOT / 'build/memory-model-probe'
    directory.mkdir(parents=True, exist_ok=True)
    sources = [ROOT / 'src/scene.cpp', ROOT / 'src/bob_model.cpp', ROOT / 'src/model_geometry.cpp',
               ROOT / 'src/world_geometry.cpp', ROOT / 'src/game.cpp', ROOT / 'src/content.cpp',
               ROOT / 'src/production_content.cpp', sdk / 'src/math3d.cpp']
    with tempfile.TemporaryDirectory(prefix='probe-', dir=directory) as temporary:
        probe = build_probe(Path(temporary), sdk, 'memory-models', SOURCE, sources)
        model_files = [ROOT / 'assets/models' / (name + ext)
                       for name in ['memory-seed', 'memory-chime', 'memory-tide', 'memory-home']
                       for ext in ['.glb', '.eim', '.eim.geom']]
        scene = (ROOT / 'src/scene.cpp').read_text()
        tested_body = scene.split('void Scene::draw_places', 1)[1].split('void Scene::draw_activity', 1)[0]
        import hashlib
        result = {
            'scope': '四真实Bob模型和实际Scene源码，CPU mock上传/绘制；不代表GPU或掌机体验',
            'memory_models': json.loads(subprocess.check_output([str(probe)], cwd=ROOT, text=True)),
            'draw_places_sha256': hashlib.sha256(tested_body.encode()).hexdigest(),
            'input_sha256': {str(path.relative_to(ROOT)): sha256(path)
                             for path in sources[:-1] + model_files + [Path(__file__),
                                 ROOT / 'scripts/test_models.py', ROOT / 'src/scene.hpp',
                                 ROOT / 'src/game.hpp', ROOT / 'src/content.hpp',
                                 ROOT / 'src/bob_model.hpp', ROOT / 'src/model_geometry.hpp']},
        }
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(result, ensure_ascii=False, indent=2) + '\n')
    checks = result['memory_models']
    print(f'记录模型回归通过：4模型／{checks["topology_checks"]}闭合原件／'
          f'{checks["scenario_checks"]}状态／{checks["position_checks"]}顶点变换，'
          f'12距离边界、固定挂点／朝向／停供／只读快照；CPU mock')
    print(args.output)


if __name__ == '__main__':
    main()

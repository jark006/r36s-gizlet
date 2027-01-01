#!/usr/bin/env python3
"""独立验证候选世界移交、Game复制隔离及Scene上传失败重试；无窗口／GPU。"""
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import shlex
import subprocess
import sys

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parent.parent
SDK = Path(os.environ.get('GIZLET_SDK_DIR', ROOT / '../../sdk')).resolve()
spec = importlib.util.spec_from_file_location('reuse_scene_observer',
                                            ROOT / 'scripts/test_geometry_contract.py')
observer = importlib.util.module_from_spec(spec)
spec.loader.exec_module(observer)
# 复用已独立核验的渲染观察器；实际Game、WorldGeometry、Scene全部来自生产源码。
MOCK = observer.WORLD_SOURCE.split('int main()\n', 1)[0]
SOURCE = MOCK + r'''
using namespace energy_island;
using Models = std::array<const ModelGeometry *, 5>;
Models sources(const Scene &scene)
{
    return {&scene.workshop_.geometry(), &scene.facilities_[0].geometry(),
            &scene.facilities_[1].geometry(), &scene.facilities_[2].geometry(),
            &scene.facilities_[3].geometry()};
}
bool same_vertices(const std::vector<ModelVertex> &a, const std::vector<ModelVertex> &b)
{
    if (a.size() != b.size())
    {
        return false;
    }
    for (std::size_t i = 0; i < a.size(); ++i)
    {
        if (std::bit_cast<std::array<std::uint32_t, 9>>(a[i]) !=
            std::bit_cast<std::array<std::uint32_t, 9>>(b[i]))
        {
            return false;
        }
    }
    return true;
}
void load(Scene &scene)
{
    expect(scene.workshop_.load(scene.renderer_, "assets/models/workshop.eim"), "真实棚屋模型读取");
    const std::array<const char *, 4> names{"sun-garden", "windmill", "tide-gate", "island-core"};
    for (std::size_t i = 0; i < names.size(); ++i)
    {
        expect(scene.facilities_[i].load(scene.renderer_, std::string("assets/models/") +
                                        names[i] + ".eim"), "真实设施模型读取");
    }
}
void bind(Game &game, Scene &scene)
{
    game.set_world_geometry(&scene.world_geometry_);
    game.set_character_geometry(&scene.world_geometry_.character_geometry());
}
void begin(Game &game, Scene &scene)
{
    game.new_game();
    game.state.inventory = {200, 200, 200, 200, 200};
    game.state.stamina = 61;
    game.state.stability = 72;
    scene.rebuild_world(game);
    bind(game, scene);
    game.reconcile_player_position();
    expect(!game.placement_blocked(), "真实新世界角色安全放置");
}
void prepare(Game &game, Scene &scene, Command command)
{
    const auto refs = sources(scene);
    gizlet::Vec3 position;
    expect(game.find_safe_position(command.index, position), "实际操作地点存在安全站位");
    game.state.player = position;
    game.state.last_safe = command.index;
    game.state.places[command.index].discovered = true;
    const auto before = game.state;
    const auto digest = scene.world_geometry_.digest();
    const auto revision = scene.world_geometry_.revision();
    expect(game.perform(command), "实际规则事务成功建立候选");
    expect(game.state.generation == before.generation + 1, "材料及事实只推进一次generation");
    expect(scene.world_geometry_.digest() == digest && scene.world_geometry_.revision() == revision,
           "几何先验没有提前覆盖Scene原世界");
    expect(game.prepared_world(scene.world_geometry_, refs) != nullptr, "成功事务登记可移交世界");
    expect(game.state.stamina == 61 && game.state.stability == 72, "候选构建没有额外回复体力和稳定度");
}
void copy_isolation(const Game &game, const Scene &scene)
{
    const auto refs = sources(scene);
    const auto snapshot = game.encode_snapshot();
    const auto *prepared = game.prepared_world(scene.world_geometry_, refs);
    expect(prepared != nullptr, "复制前持有候选");
    Game copied = game;
    expect(copied.encode_snapshot() == snapshot, "Game拷贝构造保留完整权威快照");
    expect(copied.panel == game.panel && copied.target.kind == game.target.kind &&
               copied.target.index == game.target.index && copied.selection == game.selection &&
               copied.repair_place == game.repair_place && copied.repair_flash == game.repair_flash &&
               copied.notice == game.notice && copied.motion.tool == game.motion.tool &&
               copied.presentation_epoch() == game.presentation_epoch() &&
               copied.repair_feedback_pending() == game.repair_feedback_pending(),
           "Game复制保留公开呈现及输入状态");
    expect(copied.prepared_world(scene.world_geometry_, refs) == nullptr,
           "Game副本不获得原游戏待移交候选");
    Game assigned;
    assigned = game;
    expect(assigned.encode_snapshot() == snapshot &&
               assigned.prepared_world(scene.world_geometry_, refs) == nullptr,
           "Game复制赋值保留完整快照且不共享待移交候选");
    expect(game.prepared_world(scene.world_geometry_, refs) == prepared,
           "复制和赋值没有抢走原游戏候选");
}
int transfers{}, failure_cases{}, invalidations{}, orders{};
unsigned int mesh_id(Scene &scene, const gizlet::Mesh3d &mesh)
{
    scene.renderer_.draw_mesh(mesh, gizlet::Mat4::identity());
    return draws.back().id;
}
void scene_transfer(Game &game, Scene &scene, bool fail_first)
{
    const auto refs = sources(scene);
    const auto *prepared = game.prepared_world(scene.world_geometry_, refs);
    expect(prepared != nullptr, "Scene移交前候选存在");
    const auto *full_data = prepared->vertices().data();
    const auto *near_data = prepared->near_vertices().data();
    const auto snapshot = game.encode_snapshot();
    const auto old_digest = scene.world_digest_;
    const auto old_revision = scene.world_revision_;
    const auto old_camera_count = scene.camera_geometry_.triangle_count();
    const auto old_world_id = mesh_id(scene, scene.world_);
    const auto old_near_id = mesh_id(scene, scene.near_world_);
    if (fail_first)
    {
        for (int failure = 1; failure <= 2; ++failure)
        {
            const auto before = uploads;
            fail_upload = uploads + failure;
            scene.rebuild_world(game);
            fail_upload = 0;
            expect(uploads == before + failure, "独立观察器在指定第一个或第二个上传失败");
            expect(scene.world_digest_ == old_digest && scene.world_geometry_.digest() == old_digest &&
                       scene.world_revision_ == old_revision &&
                       scene.camera_geometry_.triangle_count() == old_camera_count &&
                       mesh_id(scene, scene.world_) == old_world_id && mesh_id(scene, scene.near_world_) == old_near_id,
                   "任一次上传失败都保留旧世界、GPU句柄、镜头及revision");
            expect(game.prepared_world(scene.world_geometry_, refs) == prepared &&
                       prepared->vertices().data() == full_data && prepared->near_vertices().data() == near_data,
                   "上传失败没有消耗或复制候选，后续可重试");
            expect(game.encode_snapshot() == snapshot, "上传失败不重新扣料或修改快照");
            ++failure_cases;
        }
    }
    WorldGeometry reference;
    expect(reference.build(game) && reference.attach_models(game, refs), "独立新建同事实参考世界");
    const auto first_upload = static_cast<unsigned int>(next_id);
    const auto before = uploads;
    scene.rebuild_world(game);
    expect(uploads == before + 2, "成功移交仍只上传两个实际世界mesh");
    expect(scene.world_geometry_.vertices().data() == full_data &&
               scene.world_geometry_.near_vertices().data() == near_data,
           "Scene实际接收事务候选原顶点缓冲，未复制或重新生成CPU世界");
    expect(scene.world_digest_ == reference.digest() &&
               scene.world_geometry_.revision() == reference.revision() &&
               same_vertices(scene.world_geometry_.vertices(), reference.vertices()) &&
               same_vertices(scene.world_geometry_.near_vertices(), reference.near_vertices()),
           "移交世界与独立新建世界digest/revision/全部顶点逐float一致");
    expect(same(reference.vertices(), uploaded.at(first_upload)) &&
               same(reference.near_vertices(), uploaded.at(first_upload + 1)),
           "实际全景和近景上传与独立CPU参考逐float一致");
    expect(game.prepared_world(scene.world_geometry_, refs) == nullptr,
           "完整上传与镜头成功后候选恰好消费一次");
    expect(!game.take_prepared_world(scene.world_geometry_, refs) &&
               scene.world_geometry_.digest() == reference.digest(),
           "重复消费失败并保留当前Scene世界");
    expect(game.encode_snapshot() == snapshot, "移交与重复取用不会修改权威快照");
    bind(game, scene);
    ++transfers;
}
void all_orders(Scene &scene)
{
    std::array<int, 3> order{2, 3, 4};
    do
    {
        Game game;
        begin(game, scene);
        for (const auto command : {Command{CommandType::Shelter, 0}, Command{CommandType::Press, 0},
                                   Command{CommandType::Repair, order[0]}, Command{CommandType::Repair, order[1]},
                                   Command{CommandType::Repair, order[2]}, Command{CommandType::Repair, 5}})
        {
            prepare(game, scene, command);
            copy_isolation(game, scene);
            scene_transfer(game, scene, orders == 0);
        }
        expect(game.state.shelter && game.state.press && game.state.places[5].repaired,
               "六种实际地方顺序都完成两升级和中枢");
        ++orders;
    } while (std::next_permutation(order.begin(), order.end()));
}
void rejection_identity(Scene &scene)
{
    Game game;
    begin(game, scene);
    prepare(game, scene, {CommandType::Repair, 2});
    const auto refs = sources(scene);
    const auto *prepared = game.prepared_world(scene.world_geometry_, refs);
    const auto snapshot = game.encode_snapshot();
    WorldGeometry other = scene.world_geometry_;
    const auto other_digest = other.digest();
    expect(game.prepared_world(other, refs) == nullptr && !game.take_prepared_world(other, refs) &&
               other.digest() == other_digest, "同值但异地址的source世界不能获得候选");
    auto alternate = scene.workshop_.geometry();
    auto wrong_models = refs;
    wrong_models[0] = &alternate;
    expect(!prepared->matches_models(wrong_models) &&
               game.prepared_world(scene.world_geometry_, wrong_models) == nullptr &&
               !game.take_prepared_world(scene.world_geometry_, wrong_models),
           "相同顶点但不同模型源身份的候选不能移交");
    expect(prepared->matches_models(refs) && game.prepared_world(scene.world_geometry_, refs) == prepared,
           "失败身份检查没有破坏原有效候选");
    game.state.press = true;
    expect(game.prepared_world(scene.world_geometry_, refs) == nullptr &&
               !game.take_prepared_world(scene.world_geometry_, refs), "当前永久revision改变时拒绝旧候选");
    game.state.press = false;
    expect(game.encode_snapshot() == snapshot, "诊断revision改动还原后完整快照一致");
    ++invalidations;
    scene_transfer(game, scene, false);
}
void lifecycle_invalidation(Scene &scene)
{
    for (int action = 0; action < 4; ++action)
    {
        Game game;
        begin(game, scene);
        prepare(game, scene, {CommandType::Repair, 2});
        const auto refs = sources(scene);
        if (action == 0)
        {
            const auto snapshot = game.encode_snapshot();
            const auto epoch = game.presentation_epoch();
            expect(game.restore_snapshot(snapshot) == LoadStatus::Ok && game.encode_snapshot() == snapshot &&
                       game.presentation_epoch() != epoch,
                   "同版本同revision恢复保持快照但改变呈现代");
        }
        else if (action == 1)
        {
            game.new_game();
        }
        else if (action == 2)
        {
            // Return查询须先有与当前永久事实同代的CPU世界；旧Scene尚未上传时不假设能返回。
            const auto *ready = game.prepared_world(scene.world_geometry_, refs);
            expect(ready != nullptr, "返回前取得已经证明的CPU候选");
            game.set_world_geometry(ready);
            game.set_character_geometry(&ready->character_geometry());
            const auto epoch = game.presentation_epoch();
            const auto generation = game.state.generation;
            expect(game.perform({CommandType::Return, game.state.last_safe}), "绑定同代CPU世界后免费安全返回合法");
            expect(game.state.generation == generation + 1 && game.presentation_epoch() != epoch,
                   "实际返回按规则推进一代并改变呈现代");
        }
        else
        {
            Game replacement;
            const auto snapshot = replacement.encode_snapshot();
            game = replacement;
            expect(game.encode_snapshot() == snapshot, "赋值覆盖持有候选的Game保留新完整状态");
        }
        expect(game.prepared_world(scene.world_geometry_, refs) == nullptr &&
                   !game.take_prepared_world(scene.world_geometry_, refs),
               "恢复/新游戏/返回/赋值使旧候选不可消费");
        ++invalidations;
    }
}
void direct_take(Scene &scene)
{
    Game game;
    begin(game, scene);
    prepare(game, scene, {CommandType::Repair, 2});
    const auto refs = sources(scene);
    const auto *prepared = game.prepared_world(scene.world_geometry_, refs);
    const auto *data = prepared->vertices().data();
    const auto digest = prepared->digest();
    const auto snapshot = game.encode_snapshot();
    expect(game.take_prepared_world(scene.world_geometry_, refs) &&
               scene.world_geometry_.vertices().data() == data && scene.world_geometry_.digest() == digest,
           "公开移交入口移动整个候选世界而非复制");
    expect(!game.take_prepared_world(scene.world_geometry_, refs) && game.encode_snapshot() == snapshot,
           "公开移交入口只消费一次且不修改快照");
    ++transfers;
}
int main()
{
    Scene scene;
    load(scene);
    all_orders(scene);
    rejection_identity(scene);
    lifecycle_invalidation(scene);
    direct_take(scene);
    std::printf("{\"checks\":%d,\"repair_orders\":%d,\"transfers\":%d,\"upload_failures\":%d,"
                "\"invalidations\":%d,\"failures\":0}\n", checks, orders, transfers, failure_cases, invalidations);
}
'''


def main():
    inputs = [ROOT / 'src' / name for name in (
        'game.cpp', 'production_content.cpp', 'game.hpp', 'scene.cpp', 'scene.hpp', 'scene_pose.hpp', 'scene_hud.hpp',
        'bob_model.cpp', 'bob_model.hpp', 'model_geometry.cpp', 'model_geometry.hpp',
        'world_geometry.cpp', 'world_geometry.hpp', 'character_geometry.hpp',
        'camera_geometry.hpp', 'facility_pose.hpp', 'content.cpp', 'content.hpp', 'performance.hpp')]
    inputs += [ROOT / 'scripts/test_geometry_contract.py', Path(__file__).resolve()]
    inputs += [file for file in sorted((ROOT / 'assets/models').iterdir())
               if file.suffix in ('.eim', '.geom')]
    before = {str(file.relative_to(ROOT)): hashlib.sha256(file.read_bytes()).hexdigest() for file in inputs}
    build = ROOT / 'build/geometry-reuse-review'
    build.mkdir(parents=True, exist_ok=True)
    source, binary = build / 'probe.cpp', build / 'probe'
    source.write_text(SOURCE)
    subprocess.run(shlex.split(os.environ.get('CXX', 'g++')) + [
        '-std=c++23', '-O2', '-Wall', '-Wextra', '-Wpedantic', '-Werror',
        '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections',
        '-I', str(ROOT / 'src'), '-I', str(SDK / 'include'),
        '-isystem', str(SDK / 'third_party/raylib'), str(source),
        *[str(ROOT / 'src' / name) for name in ('scene.cpp', 'world_geometry.cpp',
          'model_geometry.cpp', 'bob_model.cpp', 'game.cpp', 'production_content.cpp', 'content.cpp')],
        str(SDK / 'src/math3d.cpp'), '-o', str(binary)], check=True)
    completed = subprocess.run([str(binary)], cwd=ROOT, text=True, capture_output=True,
                               env={**os.environ, 'ENERGY_ISLAND_PROFILE': '0'})
    (build / 'probe.stderr.log').write_text(completed.stderr)
    if completed.returncode:
        print(completed.stdout, end='')
        print(completed.stderr, end='', file=sys.stderr)
        completed.check_returncode()
    after = {str(file.relative_to(ROOT)): hashlib.sha256(file.read_bytes()).hexdigest() for file in inputs}
    assert before == after, '验证期间源码变化，不能归入最终候选'
    result = json.loads(completed.stdout)
    result.update(sources=after, physical_device=False, actual_gpu=False,
                  scope='真实模型六修复顺序与两升级；候选原缓冲移交、复制隔离、身份/版本/呈现代失效及两mesh上传故障重试')
    (build / 'results.json').write_text(json.dumps(result, ensure_ascii=False, indent=2) + '\n')
    print(json.dumps(result, ensure_ascii=False))


if __name__ == '__main__':
    main()

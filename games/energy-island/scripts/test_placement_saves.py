#!/usr/bin/env python3
"""真实 Main／SDK 原生保存：保留原输入字节，未完成安全放置时拒写。"""
from pathlib import Path
import hashlib
import json
import os
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
SDK = Path(os.environ.get("GIZLET_SDK_DIR", ROOT / "../../sdk")).resolve()
INPUTS = (
    "src/main.cpp", "src/game.cpp", "src/production_content.cpp", "src/production_content.hpp", "src/game.hpp", "src/content.cpp", "src/content.hpp",
    "src/world_geometry.cpp", "src/world_geometry.hpp", "src/model_geometry.cpp",
    "src/model_geometry.hpp", "src/character_geometry.hpp", "src/facility_pose.hpp",
    "src/scene.hpp", "src/bob_model.hpp", "src/camera_geometry.hpp",
    "scripts/test_placement_saves.py",
)
SDK_INPUTS = (
    "src/save.cpp", "src/env.cpp", "src/math3d.cpp", "include/gizlet/save.hpp",
    "include/gizlet/env.hpp", "include/gizlet/math3d.hpp",
    "build/host/libgizlet-sdk.a",
    "build/third_party/device-input/x86_64-unknown-linux-gnu/release/libgizlet_device_input.a",
    "third_party/raylib/host/lib/libraylib.so.600",
)
SOURCE = r'''
// 编译当前Main::Saves及SDK原生后端；测试不创建窗口，不替换保存实现。
#define main energy_island_original_main
#include "main.cpp"
#undef main
#include "character_geometry.hpp"
#include <sstream>
#include <stdexcept>
using namespace energy_island;
using gizlet::Vec3;
namespace
{
int checks{};
void expect(bool ok, const char *message)
{
    ++checks;
    if (!ok)
    {
        throw std::runtime_error(message);
    }
}
std::uint64_t independent_fnv(std::string_view text)
{
    std::uint64_t value = 14695981039346656037ull;
    for (const unsigned char byte : text)
    {
        value ^= byte;
        value *= 1099511628211ull;
    }
    return value;
}
std::string original_input(const Game &game)
{
    const auto canonical = game.encode_snapshot();
    expect(!canonical.empty(), "基础输入合法");
    auto body = canonical.substr(canonical.find('\n') + 1);
    const auto first = body.find(' ') + 1;
    const auto after = body.find(' ', first);
    // 首个浮点改为等值科学计数表示，独立重算长度及FNV。
    body.insert(after, "e0");
    const auto generation = std::to_string(game.state.generation);
    const auto binding = "1 1 " + generation + '\n' + body;
    const auto result = "ENERGY_ISLAND 1 1 " + generation + ' ' +
                        std::to_string(body.size()) + ' ' +
                        std::to_string(independent_fnv(binding)) + '\n' + body;
    Game parsed;
    expect(parsed.restore_snapshot(result) == LoadStatus::Ok,
           "等值科学计数浮点输入FNV有效");
    expect(parsed.encode_snapshot() != result && parsed.state.player.x == game.state.player.x,
           "原输入与规范编码字节不同但浮点事实相同");
    return result;
}
std::filesystem::path root;
void case_directory(std::string_view name)
{
    const auto directory = root / std::string(name);
    std::filesystem::remove_all(directory);
    std::filesystem::create_directories(directory);
    expect(setenv("GIZLET_SAVE_DIR", directory.c_str(), 1) == 0, "隔离保存目录设置");
}
void write(std::string_view name, std::string_view data)
{
    expect(gizlet::save_write_text(gizlet::save_path(std::string(name)), data),
           "SDK真实文件写入");
}
std::string read(std::string_view name)
{
    const auto value = gizlet::save_read_text(gizlet::save_path(std::string(name)));
    expect(value.has_value(), "SDK真实文件读取");
    return *value;
}
std::vector<CharacterTriangle> box(Vec3 center, float extent)
{
    std::array<Vec3, 8> vertices{{{-extent, -extent, -extent}, {extent, -extent, -extent},
                                {extent, extent, -extent}, {-extent, extent, -extent},
                                {-extent, -extent, extent}, {extent, -extent, extent},
                                {extent, extent, extent}, {-extent, extent, extent}}};
    for (auto &point : vertices)
    {
        point += center;
    }
    const std::array<std::array<int, 4>, 6> faces{{{0, 3, 2, 1}, {4, 5, 6, 7}, {0, 4, 7, 3},
                                                {1, 2, 6, 5}, {0, 1, 5, 4}, {3, 7, 6, 2}}};
    std::vector<CharacterTriangle> triangles;
    for (const auto &face : faces)
    {
        triangles.push_back({vertices[face[0]], vertices[face[1]], vertices[face[2]],
                             triangles.size()});
        triangles.push_back({vertices[face[0]], vertices[face[2]], vertices[face[3]],
                             triangles.size()});
    }
    return triangles;
}
Game seed()
{
    Game game;
    game.new_game();
    game.panel = Panel::None;
    game.state.player = places()[0].position;
    game.state.player.y = game.ground_height(game.state.player.x, game.state.player.z);
    return game;
}
void preserve_original(std::string_view name, int source, bool adjust)
{
    case_directory(name);
    const auto start = seed();
    const auto original = original_input(start);
    if (source == 0)
    {
        write("island.save", original);
    }
    else
    {
        write("island.previous", original);
        if (source == 2)
        {
            write("island.save", "damaged-current");
        }
    }
    Saves saves(true);
    Game game;
    saves.load(game);
    expect(game.has_save && !saves.protected_save(), "Saves读取合法原输入");
    const auto normalized = game.encode_snapshot();
    expect(normalized != original, "Main读取后原输入仍具有规范化差异");
    WorldGeometry world;
    expect(world.build(game), "合法场共享支撑世界构建");
    game.set_character_geometry(&world.character_geometry());
    game.set_world_geometry(&world);
    if (adjust)
    {
        // 故障种子仅替换可写世界的实体查询，保留实际共享三角支撑。
        auto &geometry = const_cast<CharacterGeometry &>(world.character_geometry());
        expect(geometry.build(box(game.state.player + Vec3{0, 0.86f, 0}, 1.5f),
                              {{0, 12, {}, {}}}), "人工穿入闭合体就绪");
        const auto before = game.state.player;
        game.reconcile_player_position();
        expect(!game.placement_blocked() && distance_xz(before, game.state.player) > 1,
               "Game真实调位离开旧穿入位置");
        expect(game.state.inventory == start.state.inventory, "调位保持经济事实");
        expect(saves.save_impl(game, false), "调位后Main原生保存成功");
    }
    else
    {
        game.reconcile_player_position();
        expect(!game.placement_pending() && !game.placement_blocked(), "合法场完成生产放置");
        expect(game.perform({CommandType::Rest, 0}), "一次真实Game状态事务");
        expect(saves.save_impl(game, false), "事务后Main原生保存成功");
    }
    expect(read("island.previous") == original, "previous逐字节等于原输入");
    expect(read("island.previous") != normalized, "previous未被重编码替代");
    const auto current = read("island.save");
    expect(current == game.encode_snapshot(), "current等于完整同代新状态");
    Game restored;
    expect(restored.restore_snapshot(current) == LoadStatus::Ok, "新档FNV与状态校验有效");
}
void block_save(std::string_view name, bool no_landing, bool pending_only = false)
{
    case_directory(name);
    const auto start = seed();
    const auto original = original_input(start);
    const auto previous = start.encode_snapshot();
    write("island.save", original);
    write("island.previous", previous);
    Saves saves(true);
    Game game;
    saves.load(game);
    expect(game.has_save && !saves.protected_save(), "保护测试读取合法档");
    WorldGeometry world;
    if (no_landing)
    {
        expect(world.build(game), "实际共享支撑世界就绪");
        auto &geometry = const_cast<CharacterGeometry &>(world.character_geometry());
        expect(geometry.build(box({}, 100), {{0, 12, {}, {}}}), "无落点闭合体就绪");
        game.set_character_geometry(&world.character_geometry());
        game.set_world_geometry(&world);
        game.reconcile_player_position();
    }
    else if (!pending_only)
    {
        game.set_geometry_ready(false);
    }
    expect(game.placement_blocked() || game.placement_pending(),
           "真实无落点或未就绪或未完成放置标志生效");
    if (pending_only)
    {
        expect(!game.placement_blocked() && game.placement_pending(),
               "单独未完成放置拒写条件成立");
    }
    game.save_requested = true;
    expect(saves.save_impl(game, true) && !game.save_requested, "允许结束保存调度但拒写两档");
    expect(read("island.save") == original, "受阻current原字节保留");
    expect(read("island.previous") == previous, "受阻previous原字节保留");
}
} // namespace
int main(int argc, char **argv)
{
    try
    {
        if (argc != 2)
        {
            throw std::runtime_error("需要隔离产物根目录");
        }
        root = std::filesystem::absolute(argv[1]);
        preserve_original("current-transaction", 0, false);
        preserve_original("current-reposition", 0, true);
        preserve_original("missing-current-backup", 1, false);
        preserve_original("corrupt-current-backup", 2, false);
        block_save("geometry-unready", false);
        block_save("no-landing", true);
        block_save("placement-pending", false, true);
        std::printf("{\"checks\":%d,\"cases\":7,\"native_save\":true,"
                    "\"original_previous_bytes\":true,\"failures\":0}\n", checks);
    }
    catch (const std::exception &error)
    {
        std::fprintf(stderr, "保存探针第%d项失败：%s\n", checks, error.what());
        return 1;
    }
}
'''


def digests() -> dict[str, str]:
    result = {name: hashlib.sha256((ROOT / name).read_bytes()).hexdigest() for name in INPUTS}
    result.update({f"sdk/{name}": hashlib.sha256((SDK / name).read_bytes()).hexdigest()
                   for name in SDK_INPUTS})
    return result


def main() -> None:
    before = digests()
    build = ROOT / "build/placement-saves-review"
    build.mkdir(parents=True, exist_ok=True)
    source = build / "probe.cpp"
    source.write_text(SOURCE)
    binary = build / "probe"
    raylib_dir = SDK / "third_party/raylib/host/lib"
    command = [
        os.environ.get("CXX", "g++"), "-std=c++23", "-O2", "-Wall", "-Wextra",
        "-Wpedantic", "-Werror", "-ffunction-sections", "-fdata-sections",
        "-I", str(ROOT / "src"), "-I", str(SDK / "include"),
        "-isystem", str(SDK / "third_party/raylib"), str(source),
        *[str(ROOT / "src" / name) for name in
          ("game.cpp", "production_content.cpp", "content.cpp", "world_geometry.cpp", "model_geometry.cpp")],
        *[str(SDK / "src" / name) for name in ("math3d.cpp", "save.cpp", "env.cpp")],
        str(SDK / "build/host/libgizlet-sdk.a"),
        str(SDK / SDK_INPUTS[-2]), "-L", str(raylib_dir), "-l:libraylib.so.600",
        f"-Wl,-rpath,{raylib_dir}", "-Wl,--gc-sections", "-lpthread", "-ldl", "-lm",
        "-o", str(binary),
    ]
    (build / "compile-command.json").write_text(json.dumps(command, indent=2) + "\n")
    subprocess.run(command, check=True)
    completed = subprocess.run([str(binary), str(build / "files")], cwd=ROOT,
                               text=True, capture_output=True)
    (build / "run.log").write_text(completed.stdout + completed.stderr)
    if completed.returncode:
        print(completed.stdout, end="")
        print(completed.stderr, end="", file=sys.stderr)
        completed.check_returncode()
    after = digests()
    assert before == after, "验证期间源码或SDK发生变化，本场结果不能归入冻结候选"
    result = json.loads(completed.stdout)
    result.update({"sources": after, "source_consistency": True,
                   "cpu_only": True, "physical_device": False,
                   "scope": "真实Main/SDK原生保存，原输入备份字节及未完成安全放置拒写"})
    result["files"] = {str(path.relative_to(build)): hashlib.sha256(path.read_bytes()).hexdigest()
                       for path in sorted((build / "files").rglob("*")) if path.is_file()}
    (build / "results.json").write_text(json.dumps(result, ensure_ascii=False, indent=2) + "\n")
    print(json.dumps({key: value for key, value in result.items()
                      if key not in ("sources", "files")}, ensure_ascii=False))


if __name__ == "__main__":
    main()

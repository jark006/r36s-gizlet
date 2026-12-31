#!/usr/bin/env python3
"""从365850d取独立旧查询树参考，验证局部三角缓存的逐bit等价与建树中位成本。"""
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
REFERENCE_COMMIT = "365850d"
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
#include <utility>
#include <vector>
#include "gizlet/math3d.hpp"
#define private public
#include "character_geometry.hpp"
#include "camera_geometry.hpp"
#include "reference_character_geometry.hpp"
#include "reference_camera_geometry.hpp"
#undef private
using gizlet::Vec3;
namespace now = energy_island;
namespace old = triangle_reference;
std::uint64_t checks{};
int cases{}, queries{}, rejected{}, inside_queries{};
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
bool same(Vec3 a, Vec3 b)
{
    return bits(a.x, b.x) && bits(a.y, b.y) && bits(a.z, b.z);
}
template <class A, class B>
void tree(const A &a, const B &b, bool ids)
{
    expect(a.triangles_.size() == b.triangles_.size() && a.order_ == b.order_ &&
           a.nodes_.size() == b.nodes_.size(), "三角数量/order/BVH节点数量精确相同");
    for (std::size_t i = 0; i < a.triangles_.size(); ++i)
    {
        const auto &x = a.triangles_[i];
        const auto &y = b.triangles_[i];
        expect(same(x.a, y.a) && same(x.b, y.b) && same(x.c, y.c), "原始三角逐bit相同");
        if constexpr (requires { x.id; })
        {
            if (ids)
            {
                expect(x.id == y.id, "原三角稳定身份不变");
            }
        }
    }
    for (std::size_t i = 0; i < a.nodes_.size(); ++i)
    {
        const auto &x = a.nodes_[i];
        const auto &y = b.nodes_[i];
        expect(same(x.minimum, y.minimum) && same(x.maximum, y.maximum) &&
               x.begin == y.begin && x.count == y.count && x.left == y.left && x.right == y.right,
               "BVH包围盒、范围与拓扑逐bit相同");
    }
}
template <class A, class B>
void body(const A &a, const B &b)
{
    tree(a, b, true);
    expect(a.volumes_.size() == b.volumes_.size() && a.volume_order_ == b.volume_order_ &&
           a.volume_nodes_.size() == b.volume_nodes_.size(), "闭合体数量及树序不变");
    for (std::size_t i = 0; i < a.volumes_.size(); ++i)
    {
        const auto &x = a.volumes_[i];
        const auto &y = b.volumes_[i];
        expect(x.first == y.first && x.count == y.count && same(x.minimum, y.minimum) &&
               same(x.maximum, y.maximum), "闭合体范围与包围盒逐bit相同");
    }
    for (std::size_t i = 0; i < a.volume_nodes_.size(); ++i)
    {
        const auto &x = a.volume_nodes_[i];
        const auto &y = b.volume_nodes_[i];
        expect(same(x.minimum, y.minimum) && same(x.maximum, y.maximum) &&
               x.begin == y.begin && x.count == y.count && x.left == y.left && x.right == y.right,
               "闭合体BVH拓扑逐bit相同");
    }
}
template <class T>
std::vector<T> convert(const std::vector<now::CharacterTriangle> &input)
{
    std::vector<T> result;
    for (const auto &triangle : input)
    {
        if constexpr (requires { T{}.id; })
        {
            result.push_back({triangle.a, triangle.b, triangle.c, triangle.id});
        }
        else
        {
            result.push_back({triangle.a, triangle.b, triangle.c});
        }
    }
    return result;
}
std::vector<old::CharacterVolume> convert(const std::vector<now::CharacterVolume> &input)
{
    std::vector<old::CharacterVolume> result;
    for (const auto &volume : input)
    {
        result.push_back({volume.first, volume.count, volume.minimum, volume.maximum});
    }
    return result;
}
template <class A, class B>
bool stats(const A &a, const B &b)
{
    bool result = a.nodes == b.nodes && a.triangles == b.triangles;
    if constexpr (requires { a.advances; })
    {
        result &= a.advances == b.advances;
    }
    return result;
}
template <class A, class B>
bool contact(const A &a, const B &b)
{
    return a.hit == b.hit && a.converged == b.converged && bits(a.fraction, b.fraction) &&
           same(a.point, b.point) && same(a.normal, b.normal) && a.triangle == b.triangle;
}
template <class A, class B>
bool movement(const A &a, const B &b)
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
std::uint32_t random_state = 0x541fe23u;
float random_float(float radius = 16)
{
    random_state = random_state * 1664525u + 1013904223u;
    return (static_cast<float>((random_state >> 8) & 0xffffu) / 65535.0f * 2 - 1) * radius;
}
Vec3 random_point(float radius = 16)
{
    return {random_float(radius), random_float(radius), random_float(radius)};
}
std::vector<now::CharacterTriangle> random_triangles(std::size_t count)
{
    std::vector<now::CharacterTriangle> result;
    for (std::size_t i = 0; i < count; ++i)
    {
        const auto p = random_point();
        result.push_back({p, p + random_point(1), p + random_point(1), 17 + i * 3});
    }
    return result;
}
void query(const now::CharacterGeometry &a, const old::CharacterGeometry &b,
           const now::CameraGeometry &c, const old::CameraGeometry &d,
           const std::vector<now::CharacterTriangle> &triangles)
{
    std::vector<Vec3> points{{}, {0, 0.5f, 0}, {-0.0f, 0, 0}};
    for (int i = 0; i < 24; ++i)
    {
        points.push_back(random_point());
    }
    for (std::size_t i = 0; i < std::min<std::size_t>(triangles.size(), 8); ++i)
    {
        points.push_back(triangles[i].a);
    }
    for (const Vec3 lower : points)
    {
        const Vec3 upper = lower + Vec3{0.08f, 0.9f, -0.12f};
        now::CapsuleSweepStats sa{};
        old::CapsuleSweepStats sb{};
        const auto x = a.proximity(lower, upper, 4, sa);
        const auto y = b.proximity(lower, upper, 4, sb);
        expect(bits(x.distance, y.distance) && same(x.point, y.point) && same(x.normal, y.normal) &&
               x.triangle == y.triangle && stats(sa, sb), "胶囊最近距离/身份/查询数量逐bit一致");
        if (x.distance < 0)
        {
            ++inside_queries;
        }
        sa = {};
        sb = {};
        const Vec3 end = lower + Vec3{1.3f, -0.2f, 0.7f};
        const auto xa = a.sweep(lower, end, 0.28f, 1.72f, sa);
        const auto xb = b.sweep(lower, end, 0.28f, 1.72f, sb);
        expect(contact(xa, xb) && stats(sa, sb), "直立胶囊首交逐bit一致");
        sa = {};
        sb = {};
        const auto ma = a.move(lower, end - lower, 0.28f, 1.72f, sa);
        const auto mb = b.move(lower, end - lower, 0.28f, 1.72f, sb);
        expect(movement(ma, mb) && stats(sa, sb), "有界滑动和完整路径逐bit一致");
        sa = {};
        sb = {};
        const auto sampler = [lower](float t)
        { return std::pair{lower + Vec3{t, 0, t * 0.3f}, lower + Vec3{t * 0.8f, 1, t * 0.6f}}; };
        expect(contact(a.sweep_motion(sampler, 0.28f, 1.3f, sa),
                       b.sweep_motion(sampler, 0.28f, 1.3f, sb)) && stats(sa, sb),
               "任意方向端点连续推进逐bit一致");
        now::CameraSweepStats sc{};
        old::CameraSweepStats sd{};
        expect(bits(c.sweep(lower, end, 0.25f, sc), d.sweep(lower, end, 0.25f, sd)) && stats(sc, sd),
               "镜头/互动射线球扫及节点数量逐bit一致");
        ++queries;
    }
}
void one(const std::vector<now::CharacterTriangle> &triangles,
         const std::vector<now::CharacterVolume> &volumes = {})
{
    now::CharacterGeometry a;
    old::CharacterGeometry b;
    now::CameraGeometry c;
    old::CameraGeometry d;
    expect(a.build(triangles, volumes) && b.build(convert<old::CharacterTriangle>(triangles), convert(volumes)),
           "新旧角色构建成功");
    expect(c.build(convert<now::CameraTriangle>(triangles)) && d.build(convert<old::CameraTriangle>(triangles)),
           "新旧射线构建成功");
    body(a, b);
    tree(c, d, false);
    query(a, b, c, d, triangles);
    ++cases;
}
void fixtures()
{
    for (const std::size_t count : {0u, 1u, 2u, 7u, 8u, 9u, 16u, 65u, 1024u})
    {
        one(random_triangles(count));
    }
    std::vector<now::CharacterTriangle> equal, thin, degenerate, zero, huge;
    for (std::size_t i = 0; i < 65; ++i)
    {
        const float value = static_cast<float>(i + 1) * 0.5f;
        equal.push_back({{-value, 0, 0}, {0, value, 0}, {value, -value, 0}, i});
        thin.push_back({{value, 0, 0}, {value, 1e-12f, 1e-7f}, {value + 32, 1e-12f, 1e-7f}, i});
        degenerate.push_back({{value, 0, 0}, {value, 0, 0}, {value + 1, 0, 0}, i});
        const float z = i & 1 ? -0.0f : 0.0f;
        zero.push_back({{z, -0.0f, 0}, {-0.0f, 0, z}, {0, z, -0.0f}, i});
        const float scale = i & 1 ? 3e38f : -3e38f;
        huge.push_back({{scale, z, scale}, {scale, scale, z}, {z, scale, scale}, i});
    }
    one(equal);
    one(thin);
    one(degenerate);
    one(zero);
    one(huge);
    std::vector<now::CharacterTriangle> boxes;
    std::vector<now::CharacterVolume> closed;
    constexpr std::array<std::array<int, 3>, 12> faces{{{0,2,1},{0,3,2},{4,5,6},{4,6,7},
        {0,1,5},{0,5,4},{3,7,6},{3,6,2},{0,4,7},{0,7,3},{1,2,6},{1,6,5}}};
    for (int index = 0; index < 12; ++index)
    {
        const Vec3 center{static_cast<float>(index % 4) * 3, 0, static_cast<float>(index / 4) * 3};
        const std::array<Vec3, 8> vertices{{center+Vec3{-1,-1,-1},center+Vec3{1,-1,-1},
            center+Vec3{1,1,-1},center+Vec3{-1,1,-1},center+Vec3{-1,-1,1},center+Vec3{1,-1,1},
            center+Vec3{1,1,1},center+Vec3{-1,1,1}}};
        const auto first = boxes.size();
        for (const auto face : faces)
        {
            boxes.push_back({vertices[face[0]], vertices[face[1]], vertices[face[2]], boxes.size()});
        }
        closed.push_back({first, 12, {}, {}});
    }
    one(boxes, closed);
    expect(inside_queries > 0, "闭合体样本包含实际内部查询");
}
void invalid()
{
    const auto original = random_triangles(32);
    now::CharacterGeometry a;
    old::CharacterGeometry b;
    now::CameraGeometry c;
    old::CameraGeometry d;
    expect(a.build(original) && b.build(convert<old::CharacterTriangle>(original)) &&
           c.build(convert<now::CameraTriangle>(original)) && d.build(convert<old::CameraTriangle>(original)),
           "失败前四棵有效哨兵树构建");
    const auto aa = a;
    const auto bb = b;
    const auto cc = c;
    const auto dd = d;
    for (const float value : {std::numeric_limits<float>::quiet_NaN(),
                              std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity()})
    {
        for (int corner = 0; corner < 3; ++corner)
        {
            for (int axis = 0; axis < 3; ++axis)
            {
                auto broken = original;
                auto *point = corner == 0 ? &broken[16].a : corner == 1 ? &broken[16].b : &broken[16].c;
                if (axis == 0) point->x = value;
                if (axis == 1) point->y = value;
                if (axis == 2) point->z = value;
                expect(!a.build(broken) && !b.build(convert<old::CharacterTriangle>(broken)) &&
                       !c.build(convert<now::CameraTriangle>(broken)) && !d.build(convert<old::CameraTriangle>(broken)),
                       "三角每个角/轴的非有限值均原子拒绝");
                body(a, aa); body(b, bb); tree(c, cc, false); tree(d, dd, false);
                ++rejected;
            }
        }
    }
    for (const now::CharacterVolume bad : {now::CharacterVolume{0,0,{},{}},
            now::CharacterVolume{33,1,{},{}}, now::CharacterVolume{31,2,{},{}}})
    {
        expect(!a.build(original, {bad}) && !b.build(convert<old::CharacterTriangle>(original), convert({bad})),
               "非法闭合体范围原子拒绝");
        body(a, aa); body(b, bb);
        ++rejected;
    }
    now::CapsuleSweepStats sa{};
    old::CapsuleSweepStats sb{};
    now::CameraSweepStats sc{};
    old::CameraSweepStats sd{};
    const float nan = std::numeric_limits<float>::quiet_NaN();
    expect(contact(a.sweep({nan,0,0},{1,0,0},.28f,1.72f,sa),
                   b.sweep({nan,0,0},{1,0,0},.28f,1.72f,sb)) && stats(sa,sb), "非法胶囊查询结果保留");
    expect(bits(c.sweep({nan,0,0},{1,0,0},.25f,sc), d.sweep({nan,0,0},{1,0,0},.25f,sd)),
           "非法镜头查询结果保留");
}
template <class Geometry, class Triangles>
double measure(const Triangles &source)
{
    auto work = source;
    Geometry value;
    const auto start = std::chrono::steady_clock::now();
    expect(value.build(std::move(work)), "计时样本完整建树成功");
    const auto end = std::chrono::steady_clock::now();
    return std::chrono::duration<double,std::milli>(end-start).count();
}
double median(std::array<double,5> values)
{
    std::sort(values.begin(),values.end());
    return values[2];
}
void benchmark()
{
    const auto data = random_triangles(24576);
    one(data);
    const auto body_old = convert<old::CharacterTriangle>(data);
    const auto camera_now = convert<now::CameraTriangle>(data);
    const auto camera_old = convert<old::CameraTriangle>(data);
    std::array<double,5> bn{}, bo{}, cn{}, co{};
    for (int round = -1; round < 5; ++round)
    {
        const auto sample = [&]
        {
            const double n=measure<now::CharacterGeometry>(data),o=measure<old::CharacterGeometry>(body_old);
            const double c=measure<now::CameraGeometry>(camera_now),d=measure<old::CameraGeometry>(camera_old);
            if (round >= 0) { bn[round]=n;bo[round]=o;cn[round]=c;co[round]=d; }
        };
        if (round % 2 == 0)
        {
            sample();
        }
        else
        {
            const double o=measure<old::CharacterGeometry>(body_old),n=measure<now::CharacterGeometry>(data);
            const double d=measure<old::CameraGeometry>(camera_old),c=measure<now::CameraGeometry>(camera_now);
            if (round >= 0) { bn[round]=n;bo[round]=o;cn[round]=c;co[round]=d; }
        }
    }
    std::printf("\"benchmark\":{\"triangles\":24576,\"samples\":5,\"character_before_ms\":%.6f,"
                "\"character_after_ms\":%.6f,\"camera_before_ms\":%.6f,\"camera_after_ms\":%.6f}",
                median(bo),median(bn),median(co),median(cn));
}
int main()
{
    try
    {
        expect(sizeof(now::CharacterGeometry) == sizeof(old::CharacterGeometry) &&
               sizeof(now::CameraGeometry) == sizeof(old::CameraGeometry), "缓存不增加持久几何对象布局");
        fixtures();
        invalid();
        std::printf("{");
        benchmark();
        std::printf(",\"checks\":%llu,\"cases\":%d,\"queries\":%d,\"rejected\":%d,"
                    "\"inside_queries\":%d,\"failures\":0}\n",
                    static_cast<unsigned long long>(checks),cases,queries,rejected,inside_queries);
    }
    catch (const std::exception &error)
    {
        std::fprintf(stderr,"三角缓存探针第%llu项失败：%s\n",static_cast<unsigned long long>(checks),error.what());
        return 1;
    }
}
'''


def main():
    build = ROOT / "build/triangle-build-review"
    build.mkdir(parents=True, exist_ok=True)
    references = {}
    for name in ("character_geometry.hpp", "camera_geometry.hpp"):
        data = subprocess.check_output(["git", "show", REFERENCE_COMMIT + ":games/energy-island/src/" + name], cwd=ROOT)
        assert data.count(b"namespace energy_island\n{") == 1
        (build / ("reference_" + name)).write_bytes(data.replace(b"namespace energy_island", b"namespace triangle_reference"))
        references[name] = hashlib.sha256(data).hexdigest()
    inputs = [ROOT / "src" / name for name in ("character_geometry.hpp", "camera_geometry.hpp", "triangle_build.hpp")]
    inputs += [Path(__file__).resolve(), SDK / "src/math3d.cpp", SDK / "include/gizlet/math3d.hpp"]
    hashes = lambda: {str(file): hashlib.sha256(file.read_bytes()).hexdigest() for file in inputs}
    before = hashes()
    (build / "sources-before.json").write_text(json.dumps(before, ensure_ascii=False, indent=2) + "\n")
    source, binary = build / "probe.cpp", build / "probe"
    source.write_text(SOURCE)
    compiled = subprocess.run(shlex.split(os.environ.get("CXX", "g++")) + [
        "-std=c++23", "-O2", "-Wall", "-Wextra", "-Wpedantic", "-Werror",
        "-I", str(build), "-I", str(ROOT / "src"), "-I", str(SDK / "include"),
        "-isystem", str(SDK / "third_party/raylib"),
        str(source), str(SDK / "src/math3d.cpp"), "-o", str(binary)], text=True, capture_output=True)
    (build / "compile.log").write_text(compiled.stdout + compiled.stderr)
    if compiled.returncode:
        print(compiled.stderr, end="", file=sys.stderr)
        compiled.check_returncode()
    completed = subprocess.run([str(binary)], cwd=ROOT, text=True, capture_output=True)
    (build / "probe.log").write_text(completed.stdout)
    (build / "probe.stderr.log").write_text(completed.stderr)
    if completed.returncode:
        print(completed.stderr, end="", file=sys.stderr)
        completed.check_returncode()
    after = hashes()
    (build / "sources-after.json").write_text(json.dumps(after, ensure_ascii=False, indent=2) + "\n")
    assert before == after, "运行期间输入变化，本场不属于冻结源码"
    result = json.loads(completed.stdout)
    result.update(sources=after, reference_commit=REFERENCE_COMMIT, reference_headers=references,
                  reference_change="仅替换namespace，原始Git源码不改", cpu_only=True, physical_device=False,
                  scope="独立旧查询树逐bit等价及5次主机建树中位成本，不证明真机性能或实体品质")
    (build / "results.json").write_text(json.dumps(result, ensure_ascii=False, indent=2) + "\n")
    print(json.dumps(result, ensure_ascii=False))


if __name__ == "__main__":
    main()

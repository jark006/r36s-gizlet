#!/usr/bin/env python3
"""独立检查直立胶囊连续窄相与有界滑动。"""
from pathlib import Path
import os
import subprocess


ROOT = Path(__file__).resolve().parents[1]
SDK = Path(os.environ.get("GIZLET_SDK_DIR", ROOT / "../../sdk")).resolve()

SOURCE = r'''
#include "character_geometry.hpp"
#include <cmath>
#include <cstdio>
#include <limits>
#include <stdexcept>
#include <vector>
using namespace energy_island;
using gizlet::Vec3;

int checks = 0;
void expect(bool value, const char *message)
{
    ++checks;
    if (!value) throw std::runtime_error(message);
}
bool close(float a, float b, float tolerance = 0.0005f)
{
    return std::abs(a - b) <= tolerance;
}
std::vector<CharacterTriangle> wall(float x)
{
    return {{{x, -2, -2}, {x, 2, -2}, {x, 2, 2}, 1},
            {{x, -2, -2}, {x, 2, 2}, {x, -2, 2}, 2}};
}
int main()
{
    CharacterGeometry geometry;
    expect(geometry.build(wall(0)), "墙体建树");
    CapsuleSweepStats stats{};
    auto hit = geometry.sweep({-1, 0, 0}, {1, 0, 0}, 0.28f, 1.72f, stats);
    expect(hit.hit && hit.converged, "垂直墙连续首交");
    expect(close(hit.fraction, 0.36f), "墙体接触比例");
    expect(hit.normal.x < -0.9f, "墙体法线指向角色");
    expect(hit.triangle == 1 || hit.triangle == 2, "返回真实原件三角身份");

    auto outside = geometry.sweep({-1, 0, 4}, {1, 0, 4}, 0.28f, 1.72f, stats);
    expect(!outside.hit, "墙体范围外保持开放");

    CharacterGeometry floor;
    expect(floor.build({{{-4, 0, -4}, {4, 0, -4}, {4, 0, 4}, 3},
                        {{-4, 0, -4}, {4, 0, 4}, {-4, 0, 4}, 4}}), "地面建树");
    auto floor_move = floor.move({0, 0, 0}, {2, 0, 1}, 0.28f, 1.72f, stats);
    expect(close(floor_move.position.x, 2) && close(floor_move.position.z, 1),
           "支撑面切向移动不被反复零时刻阻挡");

    CharacterGeometry corner;
    auto corner_triangles = wall(0);
    auto other = wall(1);
    for (auto &triangle : other)
    {
        triangle.a.z -= 1;
        triangle.b.z -= 1;
        triangle.c.z -= 1;
    }
    corner_triangles.insert(corner_triangles.end(), other.begin(), other.end());
    expect(corner.build(std::move(corner_triangles)), "双墙建树");
    const auto slide = corner.move({-1, 0, -2}, {2, 0, 3}, 0.28f, 1.72f, stats);
    expect(slide.contacts > 0 && slide.contacts <= 4, "双墙有界滑动接触次数");
    expect(slide.position.x < 0, "滑动不穿过第一面墙");
    expect(slide.position.z > 0, "滑动保留切向位移");

    CharacterGeometry plate;
    expect(plate.build({{{0, -2, -2}, {0, 2, -2}, {0, 2, 2}, 5},
                        {{0, -2, -2}, {0, 2, 2}, {0, -2, 2}, 6}}), "薄板建树");
    auto fast = plate.sweep({-5, 0, 0}, {5, 0, 0}, 0.28f, 1.72f, stats);
    expect(fast.hit && fast.fraction > 0.4f && fast.fraction < 0.5f,
           "高速薄板不穿透");

    CharacterGeometry gap;
    expect(gap.build({{{-2, -2, 0}, {-0.5f, -2, 0}, {-0.5f, 2, 0}, 7},
                      {{-2, -2, 0}, {-0.5f, 2, 0}, {-2, 2, 0}, 8},
                      {{0.5f, -2, 0}, {2, -2, 0}, {2, 2, 0}, 9},
                      {{0.5f, -2, 0}, {2, 2, 0}, {0.5f, 2, 0}, 10}}), "开放缝隙建树");
    auto through_gap = gap.sweep({0, 0, -2}, {0, 0, 2}, 0.28f, 1.72f, stats);
    expect(!through_gap.hit, "几何缝隙不被包围盒充实");

    const float nan = std::numeric_limits<float>::quiet_NaN();
    auto invalid = geometry.sweep({nan, 0, 0}, {1, 0, 0}, 0.28f, 1.72f, stats);
    expect(invalid.hit && !invalid.converged && invalid.fraction == 0, "非法输入安全停止");
    expect(geometry.triangle_count() == 2 && geometry.node_count() > 0, "BVH保留原件");
    std::printf("{\"checks\":%d,\"triangles\":%zu,\"nodes\":%zu,\"advances\":%zu,\"failures\":0}\n",
                checks, geometry.triangle_count(), geometry.node_count(), stats.advances);
}
'''


def main() -> None:
    build = ROOT / "build/character-geometry-probe"
    build.mkdir(parents=True, exist_ok=True)
    source = build / "probe.cpp"
    source.write_text(SOURCE)
    binary = build / "probe"
    subprocess.run([
        os.environ.get("CXX", "g++"), "-std=c++23", "-O2", "-Wall", "-Wextra", "-Wpedantic",
        "-Werror", "-I", str(ROOT / "src"), "-I", str(SDK / "include"),
        "-isystem", str(SDK / "third_party/raylib"),
        str(source), str(SDK / "src/math3d.cpp"), "-o", str(binary),
    ], check=True)
    subprocess.run([str(binary)], cwd=ROOT, check=True)


if __name__ == "__main__":
    main()

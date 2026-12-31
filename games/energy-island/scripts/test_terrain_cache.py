#!/usr/bin/env python3
"""独立比较365850d与当前真实地形源码的300000个float原值，生成三平台探针。"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shlex
import subprocess
import sys

ROOT = Path(__file__).resolve().parent.parent
SDK = Path(os.environ.get('GIZLET_SDK_DIR', ROOT / '../../sdk')).resolve()
BASELINE = '365850d'
SOURCE = r'''
#include "content.hpp"
#include "reference_content.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <string_view>
#include <vector>
#ifndef ENERGY_TERRAIN_TARGET
#define ENERGY_TERRAIN_TARGET "host"
#endif
namespace
{
using Clock = std::chrono::steady_clock;
struct Point
{
    float x, z;
};
struct Difference
{
    std::size_t index;
    std::uint32_t x, z, reference, current;
};
constexpr std::size_t kSamples = 300000, kBenchSamples = 524288;
constexpr std::uint64_t kInitial = 14695981039346656037ull;
std::uint32_t random_value(std::uint32_t &seed)
{
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return seed;
}
float random_coordinate(std::uint32_t &seed, int extent, int divisor)
{
    const auto integer = static_cast<int>(random_value(seed) %
                         static_cast<std::uint32_t>(2 * extent + 1)) - extent;
    return static_cast<float>(integer) / static_cast<float>(divisor);
}
std::uint64_t mix(std::uint64_t digest, std::uint32_t bits)
{
    for (int byte = 0; byte < 4; ++byte)
    {
        digest = (digest ^ ((bits >> (byte * 8)) & 255u)) * 1099511628211ull;
    }
    return digest;
}
std::vector<Point> samples(std::size_t &grid_count, std::size_t &boundary_count,
                           std::size_t &special_count)
{
    std::vector<Point> result;
    result.reserve(kSamples);
    for (int x = -90; x <= 90; x += 2)
    {
        for (int z = -68; z <= 68; z += 2)
        {
            result.push_back({static_cast<float>(x), static_cast<float>(z)});
        }
    }
    // 小数网格覆盖玩家、平台和装饰使用的非偶数坐标，不插值参考值。
    for (int x = -192; x <= 192; ++x)
    {
        for (int z = -160; z <= 160; ++z)
        {
            result.push_back({static_cast<float>(x) * 0.5f, static_cast<float>(z) * 0.5f});
        }
    }
    grid_count = result.size();
    const float negative = -std::numeric_limits<float>::infinity();
    const float positive = std::numeric_limits<float>::infinity();
    const auto neighbors = [&](float x, float z)
    {
        for (float a : {std::nextafter(x, negative), x, std::nextafter(x, positive)})
        {
            for (float b : {std::nextafter(z, negative), z, std::nextafter(z, positive)})
            {
                result.push_back({a, b});
            }
        }
    };
    for (const auto &place : energy_island::places())
    {
        neighbors(place.position.x, place.position.z);
        for (float radius : {4.0f, 7.0f})
        {
            for (float sign : {-1.0f, 1.0f})
            {
                neighbors(place.position.x + radius * sign, place.position.z);
                neighbors(place.position.x, place.position.z + radius * sign);
            }
        }
    }
    for (float radius : {0.78f, 0.92f, 0.99f, 1.02f, 1.08f})
    {
        for (float sign : {-1.0f, 1.0f})
        {
            neighbors(88.0f * radius * sign, 0);
            neighbors(0, 65.0f * radius * sign);
        }
    }
    // 两修复矩形边界属于上层规则；基础高度仍覆盖精确边/角和相邻float。
    for (float x : {6.0f, 14.0f, 22.0f, 27.0f})
    {
        for (float z : {-38.0f, -28.0f, 28.0f, 35.0f})
        {
            neighbors(x, z);
        }
    }
    boundary_count = result.size() - grid_count;
    constexpr std::array<std::uint32_t, 18> special{
        0u, 0x80000000u, 1u, 0x80000001u, 0x007fffffu, 0x807fffffu,
        0x00800000u, 0x80800000u, 0x3f800000u, 0xbf800000u,
        0x7f7fffffu, 0xff7fffffu, 0x7f800000u, 0xff800000u,
        0x7fc00000u, 0xffc00000u, 0x7fc12345u, 0xffc12345u};
    for (const auto x : special)
    {
        for (const auto z : special)
        {
            result.push_back({std::bit_cast<float>(x), std::bit_cast<float>(z)});
        }
    }
    special_count = result.size() - grid_count - boundary_count;
    std::uint32_t seed = 0x86431a29u;
    while (result.size() < kSamples)
    {
        result.push_back({random_coordinate(seed, 128000, 997),
                          random_coordinate(seed, 96000, 991)});
    }
    return result;
}
struct Timing
{
    double ms{};
    std::uint64_t digest{kInitial};
};
Timing measure(float (*function)(float, float), const std::vector<Point> &points)
{
    const auto began = Clock::now();
    std::uint64_t digest = kInitial;
    for (const auto &point : points)
    {
        digest = mix(digest, std::bit_cast<std::uint32_t>(function(point.x, point.z)));
    }
    return {std::chrono::duration<double, std::milli>(Clock::now() - began).count(), digest};
}
double median(std::array<double, 3> values)
{
    std::sort(values.begin(), values.end());
    return values[1];
}
} // namespace
int main(int argc, char **argv)
{
    bool benchmark = true;
    for (int i = 1; i < argc; ++i)
    {
        benchmark &= std::string_view{argv[i]} != "--no-benchmark";
    }
    std::size_t grid_count{}, boundary_count{}, special_count{}, point_failures{}, benchmark_failures{};
    std::size_t nonfinite{}, signed_zeros{};
    const auto points = samples(grid_count, boundary_count, special_count);
    std::vector<Difference> differences;
    std::uint64_t reference_digest = kInitial, current_digest = kInitial, query_digest = kInitial;
    double first_current_ms{};
    for (std::size_t index = 0; index < points.size(); ++index)
    {
        const auto &point = points[index];
        const auto reference = energy_island_reference::base_height(point.x, point.z);
        const auto began = index == 0 ? Clock::now() : Clock::time_point{};
        const auto current = energy_island::base_height(point.x, point.z);
        if (index == 0)
        {
            first_current_ms = std::chrono::duration<double, std::milli>(Clock::now() - began).count();
        }
        const auto old_bits = std::bit_cast<std::uint32_t>(reference);
        const auto new_bits = std::bit_cast<std::uint32_t>(current);
        reference_digest = mix(reference_digest, old_bits);
        current_digest = mix(current_digest, new_bits);
        query_digest = mix(mix(query_digest, std::bit_cast<std::uint32_t>(point.x)),
                           std::bit_cast<std::uint32_t>(point.z));
        nonfinite += !std::isfinite(point.x) || !std::isfinite(point.z);
        signed_zeros += std::bit_cast<std::uint32_t>(point.x) == 0x80000000u ||
                        std::bit_cast<std::uint32_t>(point.z) == 0x80000000u;
        if (old_bits != new_bits)
        {
            ++point_failures;
            if (differences.size() < 8)
            {
                differences.push_back({index, std::bit_cast<std::uint32_t>(point.x),
                                       std::bit_cast<std::uint32_t>(point.z), old_bits, new_bits});
            }
        }
    }
    std::array<double, 3> reference_ms{}, current_ms{};
    std::uint64_t benchmark_digest{};
    if (benchmark)
    {
        std::vector<Point> bench_points;
        bench_points.reserve(kBenchSamples);
        std::uint32_t seed = 0xc291fe37u;
        for (std::size_t i = 0; i < kBenchSamples; ++i)
        {
            bench_points.push_back({random_coordinate(seed, 88000, 997),
                                   random_coordinate(seed, 65000, 991)});
        }
        for (int repeat = 0; repeat < 3; ++repeat)
        {
            Timing old, current;
            if (repeat % 2 == 0)
            {
                old = measure(energy_island_reference::base_height, bench_points);
                current = measure(energy_island::base_height, bench_points);
            }
            else
            {
                current = measure(energy_island::base_height, bench_points);
                old = measure(energy_island_reference::base_height, bench_points);
            }
            reference_ms[repeat] = old.ms;
            current_ms[repeat] = current.ms;
            benchmark_failures += old.digest != current.digest;
            benchmark_digest = current.digest;
        }
    }
    const auto failures = point_failures + benchmark_failures;
    std::printf("{\"target\":\"%s\",\"samples\":%zu,\"grid_samples\":%zu,\"boundary_samples\":%zu,"
                "\"special_samples\":%zu,\"nonfinite_inputs\":%zu,\"negative_zero_inputs\":%zu,"
                "\"strict_float_bits\":true,\"failures\":%zu,\"point_failures\":%zu,"
                "\"benchmark_failures\":%zu,\"query_digest\":\"%016llx\","
                "\"reference_digest\":\"%016llx\",\"current_digest\":\"%016llx\","
                "\"first_current_query_ms\":%.6f,\"differences\":[",
                ENERGY_TERRAIN_TARGET, points.size(), grid_count, boundary_count, special_count,
                nonfinite, signed_zeros, failures, point_failures, benchmark_failures,
                static_cast<unsigned long long>(query_digest),
                static_cast<unsigned long long>(reference_digest), static_cast<unsigned long long>(current_digest),
                first_current_ms);
    for (std::size_t i = 0; i < differences.size(); ++i)
    {
        const auto &value = differences[i];
        std::printf("%s{\"index\":%zu,\"x_bits\":\"%08x\",\"z_bits\":\"%08x\","
                    "\"reference_bits\":\"%08x\",\"current_bits\":\"%08x\"}",
                    i == 0 ? "" : ",", value.index, value.x, value.z, value.reference, value.current);
    }
    std::printf("],\"benchmark\":{\"enabled\":%s,\"queries_per_repeat\":%zu,\"repeats\":%d,"
                "\"reference_ms\":[%.6f,%.6f,%.6f],\"current_ms\":[%.6f,%.6f,%.6f],"
                "\"reference_median_ms\":%.6f,\"current_median_ms\":%.6f,\"digest\":\"%016llx\"}}\n",
                benchmark ? "true" : "false", benchmark ? kBenchSamples : 0, benchmark ? 3 : 0,
                reference_ms[0], reference_ms[1], reference_ms[2], current_ms[0], current_ms[1], current_ms[2],
                median(reference_ms), median(current_ms), static_cast<unsigned long long>(benchmark_digest));
    return failures == 0 ? 0 : 1;
}
'''
HTML = '''<!doctype html><html lang="zh-CN"><meta charset="utf-8"><title>地形缓存独立探针</title>
<pre id="result">正在加载独立CPU探针</pre><script src="terrain-probe.js"></script><script>
window.terrain_probe = {status: 'loading', stdout: [], stderr: []};
TerrainCacheProbe({print: line => window.terrain_probe.stdout.push(line),
  printErr: line => window.terrain_probe.stderr.push(line)}).then(module => {
  let exit = 0;
  try { const returned = module.callMain(new URLSearchParams(location.search).has('no-benchmark') ? ['--no-benchmark'] : []);
    if (Number.isInteger(returned)) exit = returned; }
  catch (error) { if (error.name === 'ExitStatus') exit = error.status;
    else { window.terrain_probe.stderr.push(String(error)); exit = 1; } }
  try { window.terrain_probe.result = JSON.parse(window.terrain_probe.stdout.at(-1)); }
  catch (error) { window.terrain_probe.stderr.push(String(error)); exit = 1; }
  window.terrain_probe.exit_code = exit;
  window.terrain_probe.status = exit === 0 && window.terrain_probe.result?.failures === 0 ? 'passed' : 'failed';
  document.querySelector('#result').textContent = JSON.stringify(window.terrain_probe, null, 2);
}).catch(error => { window.terrain_probe.status = 'failed'; window.terrain_probe.stderr.push(String(error)); });
</script></html>
'''


def sha(data):
    return hashlib.sha256(data).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--target', choices=('host', 'aarch64', 'web'), default='host')
    parser.add_argument('--build-only', action='store_true')
    parser.add_argument('--no-benchmark', action='store_true')
    args = parser.parse_args()
    build = ROOT / 'build/terrain-cache-review' / args.target
    build.mkdir(parents=True, exist_ok=True)
    reference = {name: subprocess.check_output(['git', 'show', BASELINE + ':games/energy-island/src/' + name],
                 cwd=ROOT) for name in ('content.cpp', 'content.hpp')}
    inputs = [ROOT / 'src/content.cpp', ROOT / 'src/content.hpp',
              SDK / 'include/gizlet/math3d.hpp', SDK / 'third_party/raylib/raylib.h', Path(__file__).resolve()]
    before = {str(file): sha(file.read_bytes()) for file in inputs}
    for name, data in reference.items():
        source = data.decode()
        assert source.count('namespace energy_island\n{') == 1
        source = source.replace('namespace energy_island\n{', 'namespace energy_island_reference\n{')
        if name.endswith('.cpp'):
            assert source.count('#include "content.hpp"') == 1
            source = source.replace('#include "content.hpp"', '#include "reference_content.hpp"')
        (build / ('reference_' + name)).write_text(source)
    probe = build / 'probe.cpp'
    probe.write_text(SOURCE)
    compiler = {'host': os.environ.get('CXX', 'g++'),
                'aarch64': os.environ.get('AARCH64_CXX', 'aarch64-linux-gnu-g++'),
                'web': os.environ.get('EMXX', '/home/jark006/.cache/energy-island-tools/emsdk/upstream/emscripten/em++')}[args.target]
    flags = shlex.split(os.environ.get('CXXFLAGS', '-O2 -Wall -Wextra -Wpedantic -Werror'))
    output = build / ('terrain-probe.js' if args.target == 'web' else 'terrain-probe')
    command = shlex.split(compiler) + ['-std=c++23', *flags, '-ffunction-sections', '-fdata-sections',
        '-I', str(build), '-I', str(ROOT / 'src'), '-I', str(SDK / 'include'),
        '-isystem', str(SDK / 'third_party/raylib'),
        '-DENERGY_TERRAIN_TARGET="' + args.target + '"', str(probe),
        str(build / 'reference_content.cpp'), str(ROOT / 'src/content.cpp'), '-o', str(output)]
    if args.target == 'web':
        command += ['-sMODULARIZE=1', '-sEXPORT_NAME=TerrainCacheProbe', '-sINVOKE_RUN=0',
                    '-sEXPORTED_RUNTIME_METHODS=callMain', '-sENVIRONMENT=web',
                    '-sEXIT_RUNTIME=1', '-sALLOW_MEMORY_GROWTH=1', '-sINITIAL_MEMORY=33554432']
        (build / 'index.html').write_text(HTML)
    else:
        command += ['-Wl,--gc-sections']
        if args.target == 'aarch64':
            command += ['-DGIZLET_DEVICE_BUILD=1', '-static-libstdc++', '-static-libgcc']
    compilation = subprocess.run(command, cwd=ROOT, text=True, capture_output=True)
    (build / 'compile.stdout.log').write_text(compilation.stdout)
    (build / 'compile.stderr.log').write_text(compilation.stderr)
    if compilation.returncode:
        print(compilation.stderr, end='', file=sys.stderr)
        compilation.check_returncode()
    after = {str(file): sha(file.read_bytes()) for file in inputs}
    assert before == after, '编译期间被测源码改变，不归入冻结候选'
    artifacts = {file.name: sha(file.read_bytes()) for file in sorted(build.iterdir())
                 if file.is_file() and file.suffix not in ('.log', '.json')}
    provenance = {'baseline': BASELINE, 'target': args.target, 'compiler_command': command,
        'reference_inputs': {name: sha(data) for name, data in reference.items()},
        'current_inputs': after, 'artifacts': artifacts, 'physical_device': False,
        'scope': '完整真实旧/新content源码并存编译；host执行，aarch64/web仅生成待实跑探针'}
    (build / 'artifacts.json').write_text(json.dumps(provenance, ensure_ascii=False, indent=2) + '\n')
    if args.target != 'host' or args.build_only:
        print(json.dumps({**provenance, 'executed': False, 'entry': str(output)}, ensure_ascii=False))
        return
    completed = subprocess.run([str(output), *(['--no-benchmark'] if args.no_benchmark else [])],
                               cwd=ROOT, text=True, capture_output=True)
    (build / 'run.stdout.log').write_text(completed.stdout)
    (build / 'run.stderr.log').write_text(completed.stderr)
    result = json.loads(completed.stdout)
    final = {str(file): sha(file.read_bytes()) for file in inputs}
    assert final == after, '运行期间被测源码改变，不归入最终候选'
    result.update(provenance=provenance, executed=True, exit_code=completed.returncode)
    (build / 'results.json').write_text(json.dumps(result, ensure_ascii=False, indent=2) + '\n')
    print(json.dumps(result, ensure_ascii=False))
    completed.check_returncode()
    assert result['samples'] == 300000 and result['failures'] == 0


if __name__ == '__main__':
    main()

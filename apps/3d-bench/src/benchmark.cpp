#include "benchmark.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <numeric>
#include <sstream>

namespace bench {
namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr std::array<Color, 6> kColors{{{66, 200, 214, 255}, {241, 176, 82, 255},
                                     {155, 125, 236, 255}, {232, 108, 136, 255},
                                     {112, 210, 152, 255}, {113, 165, 241, 255}}};

gizlet::Vertex3d vertex(Vector3 p, Vector3 n, Color color)
{
    return {p.x, p.y, p.z, n.x, n.y, n.z, color.r / 255.0f, color.g / 255.0f,
            color.b / 255.0f};
}

std::vector<gizlet::Vertex3d> make_cube()
{
    const std::array<Vector3, 8> points{{{-0.5f, -0.5f, -0.5f}, {0.5f, -0.5f, -0.5f},
                                       {0.5f, 0.5f, -0.5f}, {-0.5f, 0.5f, -0.5f},
                                       {-0.5f, -0.5f, 0.5f}, {0.5f, -0.5f, 0.5f},
                                       {0.5f, 0.5f, 0.5f}, {-0.5f, 0.5f, 0.5f}}};
    const int faces[6][4]{{4, 5, 6, 7}, {1, 0, 3, 2}, {5, 1, 2, 6},
                          {0, 4, 7, 3}, {7, 6, 2, 3}, {0, 1, 5, 4}};
    const Vector3 normals[6]{{0, 0, 1}, {0, 0, -1}, {1, 0, 0}, {-1, 0, 0},
                             {0, 1, 0}, {0, -1, 0}};
    std::vector<gizlet::Vertex3d> result;
    for (int face = 0; face < 6; ++face)
    {
        for (const int corner : {0, 1, 2, 0, 2, 3})
        {
            result.push_back(vertex(points[static_cast<std::size_t>(faces[face][corner])],
                                    normals[face], WHITE));
        }
    }
    return result;
}

Vector3 sphere_point(int ring, int segment)
{
    const float latitude = kPi * static_cast<float>(ring) / 12.0f;
    const float longitude = 2.0f * kPi * static_cast<float>(segment) / 16.0f;
    return {std::sin(latitude) * std::cos(longitude), std::cos(latitude),
            std::sin(latitude) * std::sin(longitude)};
}

std::string json_string(const std::string &value)
{
    std::string output = "\"";
    for (const unsigned char ch : value)
    {
        if (ch == '"' || ch == '\\')
        {
            output += '\\';
            output += static_cast<char>(ch);
        }
        else if (ch < 32)
        {
            char buffer[8];
            std::snprintf(buffer, sizeof(buffer), "\\u%04x", ch);
            output += buffer;
        }
        else
        {
            output += static_cast<char>(ch);
        }
    }
    return output + '"';
}

} // namespace

Geometry make_geometry(int load)
{
    const Load settings = kLoads.at(static_cast<std::size_t>(load));
    Geometry geometry;
    geometry.cube = make_cube();
    geometry.cubes.reserve(static_cast<std::size_t>(settings.cubes) * 36);
    geometry.objects.reserve(static_cast<std::size_t>(settings.cubes));
    const int side = static_cast<int>(std::sqrt(settings.cubes));
    const float spacing = 24.0f / static_cast<float>(side);
    for (int index = 0; index < settings.cubes; ++index)
    {
        const float x = (static_cast<float>(index % side) + 0.5f) * spacing - 12.0f;
        const float z = (static_cast<float>(index / side) + 0.5f) * spacing - 12.0f;
        const float height = 0.5f + 2.2f * (0.5f + 0.5f * std::sin(x * 0.65f) * std::cos(z * 0.55f));
        const float width = spacing * 0.64f;
        const Color color = kColors[static_cast<std::size_t>(index) % kColors.size()];
        geometry.objects.push_back({gizlet::Mat4::translation({x, height * 0.5f, z}) *
                                        gizlet::Mat4::scale(width, height, width), color});
        for (const auto &v : geometry.cube)
        {
            geometry.cubes.push_back(vertex({v.x * width + x, v.y * height + height * 0.5f,
                                            v.z * width + z}, {v.nx, v.ny, v.nz}, color));
        }
    }

    for (int z = -16; z < 16; ++z)
    {
        for (int x = -16; x < 16; ++x)
        {
            const Color color = (x + z) % 2 == 0 ? gizlet::rgb(0x253847) : gizlet::rgb(0x1c2c3a);
            const Vector3 corners[4]{{static_cast<float>(x), -0.02f, static_cast<float>(z)},
                                     {static_cast<float>(x), -0.02f, static_cast<float>(z + 1)},
                                     {static_cast<float>(x + 1), -0.02f, static_cast<float>(z + 1)},
                                     {static_cast<float>(x + 1), -0.02f, static_cast<float>(z)}};
            for (const int corner : {0, 1, 2, 0, 2, 3})
            {
                geometry.ground.push_back(vertex(corners[corner], {0, 1, 0}, color));
            }
        }
    }

    for (int index = 0; index < settings.spheres; ++index)
    {
        const float angle = 2.0f * kPi * static_cast<float>(index) / settings.spheres;
        const Vector3 center{14.0f * std::cos(angle), 2.0f + (index % 3) * 0.55f,
                             14.0f * std::sin(angle)};
        const Color color = kColors[(static_cast<std::size_t>(index) + 1) % kColors.size()];
        const auto push = [&](Vector3 point)
        {
            geometry.spheres.push_back(vertex({center.x + point.x * 0.9f,
                                                center.y + point.y * 0.9f,
                                                center.z + point.z * 0.9f}, point, color));
        };
        for (int ring = 0; ring < 12; ++ring)
        {
            for (int segment = 0; segment < 16; ++segment)
            {
                const Vector3 a = sphere_point(ring, segment);
                const Vector3 b = sphere_point(ring + 1, segment);
                const Vector3 c = sphere_point(ring + 1, segment + 1);
                const Vector3 d = sphere_point(ring, segment + 1);
                if (ring != 11)
                {
                    push(a); push(c); push(b);
                }
                if (ring != 0)
                {
                    push(a); push(d); push(c);
                }
            }
        }
    }
    return geometry;
}

int triangle_count(int load)
{
    const auto settings = kLoads.at(static_cast<std::size_t>(load));
    return settings.cubes * 12 + settings.spheres * kSphereTriangles + 2048;
}

namespace {

struct SubdivisionPlan
{
    int low;
    int high;
    int high_count;
};

SubdivisionPlan subdivision_plan(double density)
{
    density = std::clamp(density, 1.0, 36.0);
    const int low = static_cast<int>(std::sqrt(density));
    const int high = low + 1;
    const double fraction = (density - low * low) / (high * high - low * low);
    return {low, high, static_cast<int>(std::round(fraction * kLoads.back().cubes))};
}

} // namespace

int limit_triangle_count(double density)
{
    const auto plan = subdivision_plan(density);
    return ((kLoads.back().cubes - plan.high_count) * plan.low * plan.low +
            plan.high_count * plan.high * plan.high) * 12 +
           kLoads.back().spheres * kSphereTriangles + 2048;
}

Geometry make_limit_geometry(double density)
{
    auto geometry = make_geometry(kLoadCount - 1);
    const auto plan = subdivision_plan(density);
    geometry.cubes.clear();
    geometry.cubes.reserve(static_cast<std::size_t>(limit_triangle_count(density) - 24576) * 3);
    for (std::size_t object_index = 0; object_index < geometry.objects.size(); ++object_index)
    {
        const auto &object = geometry.objects[object_index];
        // 将高细分方块均匀分散在场景内，保持相同的物体位置、轮廓和颜色。
        const int index = static_cast<int>(object_index);
        const int divisions = (index + 1) * plan.high_count / kLoads.back().cubes >
                              index * plan.high_count / kLoads.back().cubes ? plan.high : plan.low;
        for (std::size_t face = 0; face < 6; ++face)
        {
            const auto &a = geometry.cube[face * 6];
            const auto &b = geometry.cube[face * 6 + 1];
            const auto &d = geometry.cube[face * 6 + 5];
            const auto push = [&](int u, int v)
            {
                const float x = a.x + (b.x - a.x) * u / divisions + (d.x - a.x) * v / divisions;
                const float y = a.y + (b.y - a.y) * u / divisions + (d.y - a.y) * v / divisions;
                const float z = a.z + (b.z - a.z) * u / divisions + (d.z - a.z) * v / divisions;
                const auto &m = object.model.m;
                geometry.cubes.push_back(vertex({m[0] * x + m[12], m[5] * y + m[13],
                                                  m[10] * z + m[14]},
                                                 {a.nx, a.ny, a.nz}, object.color));
            };
            for (int v = 0; v < divisions; ++v)
            {
                for (int u = 0; u < divisions; ++u)
                {
                    push(u, v); push(u + 1, v); push(u + 1, v + 1);
                    push(u, v); push(u + 1, v + 1); push(u, v + 1);
                }
            }
        }
    }
    return geometry;
}

std::vector<double> parse_limit_steps(const std::string &text)
{
    std::string normalized = text;
    std::replace(normalized.begin(), normalized.end(), ',', ' ');
    std::istringstream stream{normalized};
    std::vector<double> steps;
    double density = 0.0;
    while (stream >> density)
    {
        if (!std::isfinite(density) || density < 1.0 || density > 36.0 || steps.size() >= 8)
        {
            return {};
        }
        steps.push_back(density);
    }
    return stream.eof() ? steps : std::vector<double>{};
}

Telemetry read_telemetry()
{
    const auto read_integer = [](const char *path)
    {
        int value = -1;
        std::ifstream file{path};
        file >> value;
        return value;
    };
    Telemetry result;
    result.temperature = read_integer("/sys/class/thermal/thermal_zone0/temp");
    result.gpu_hz = read_integer("/sys/class/devfreq/ff400000.gpu/cur_freq");
    result.cpu_khz = read_integer("/sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq");
    std::ifstream memory{"/proc/meminfo"};
    std::string line;
    while (std::getline(memory, line))
    {
        if (line.starts_with("MemAvailable:"))
        {
            std::istringstream value{line.substr(13)};
            value >> result.available_kb;
            break;
        }
    }
    return result;
}

Stats summarize(const std::vector<double> &frame_seconds)
{
    std::vector<double> sorted;
    for (const double value : frame_seconds)
    {
        if (std::isfinite(value) && value > 0.0)
        {
            sorted.push_back(value);
        }
    }
    Stats stats;
    if (sorted.empty())
    {
        return stats;
    }
    std::sort(sorted.begin(), sorted.end());
    stats.frames = static_cast<int>(sorted.size());
    stats.seconds = std::accumulate(sorted.begin(), sorted.end(), 0.0);
    stats.fps = stats.frames / stats.seconds;
    stats.mean_ms = 1000.0 / stats.fps;
    const auto slow_count = std::max<std::size_t>(1, (sorted.size() + 99) / 100);
    const double slow_seconds = std::accumulate(sorted.end() - static_cast<std::ptrdiff_t>(slow_count),
                                                sorted.end(), 0.0);
    stats.low_fps = static_cast<double>(slow_count) / slow_seconds;
    const auto p95_index = (sorted.size() * 95 + 99) / 100 - 1;
    stats.p95_ms = sorted[p95_index] * 1000.0;
    stats.max_ms = sorted.back() * 1000.0;
    stats.slow_percent = 100.0 * static_cast<double>(std::count_if(sorted.begin(), sorted.end(),
                                            [](double value) { return value > 1.0 / 30.0; })) / stats.frames;
    return stats;
}

StageTimer::StageTimer(double warmup, double duration)
    : warmup_(std::max(0.0, warmup)), duration_(std::max(0.01, duration))
{
    samples_.reserve(10000);
}

void StageTimer::reset()
{
    elapsed_ = 0.0;
    measured_ = 0.0;
    samples_.clear();
}

bool StageTimer::add_frame(double seconds)
{
    if (!std::isfinite(seconds) || seconds <= 0.0)
    {
        return false;
    }
    const bool warm = warming_up();
    elapsed_ += seconds;
    if (!warm)
    {
        samples_.push_back(seconds);
        measured_ += seconds;
    }
    return measured_ >= duration_;
}

double StageTimer::progress() const
{
    return std::clamp(elapsed_ / (warmup_ + duration_), 0.0, 1.0);
}

Stats StageTimer::stats() const
{
    return summarize(samples_);
}

std::string results_json(const std::vector<Result> &results, int screen_width,
                         int screen_height, int render_width, int render_height,
                         double warmup, double duration, const std::string &gpu)
{
    std::ostringstream out;
    out.precision(8);
    const bool limit = !results.empty() && results.front().density > 0.0;
    out << "{\n  \"schema\": 1,\n  \"profile\": \"" << (limit ? "batched-limit" : "comparison")
        << "\",\n  \"screen\": [" << screen_width << ", " << screen_height
        << "],\n  \"render\": [" << render_width << ", " << render_height
        << "],\n  \"gpu\": " << json_string(gpu)
        << ",\n  \"warmup_seconds\": " << warmup << ",\n  \"sample_seconds\": " << duration
        << ",\n  \"requested_fps_cap\": 0,\n  \"requested_vsync\": false,"
        << "\n  \"timing\": \"full frame including input, HUD and presentation; no glFinish\","
        << "\n  \"results\": [\n";
    for (std::size_t index = 0; index < results.size(); ++index)
    {
        const auto &result = results[index];
        const auto &stats = result.stats;
        out << "    {\"load\": " << result.load + 1 << ", \"mode\": \""
            << (result.individual ? "individual" : "batched") << "\", \"cubes\": "
            << kLoads[static_cast<std::size_t>(result.load)].cubes << ", \"spheres\": "
            << kLoads[static_cast<std::size_t>(result.load)].spheres << ", \"triangles\": "
            << (result.triangles > 0 ? result.triangles : triangle_count(result.load))
            << ", \"draw_calls_3d\": " << result.draws
            << ", \"frames\": " << stats.frames << ", \"seconds\": " << stats.seconds
            << ", \"fps\": " << stats.fps << ", \"one_percent_low_fps\": " << stats.low_fps
            << ", \"mean_ms\": " << stats.mean_ms << ", \"p95_ms\": " << stats.p95_ms
            << ", \"max_ms\": " << stats.max_ms << ", \"over_33ms_percent\": " << stats.slow_percent
            << ", \"density\": " << result.density
            << ", \"temperature_start_mc\": " << result.start.temperature
            << ", \"temperature_end_mc\": " << result.end.temperature
            << ", \"gpu_start_hz\": " << result.start.gpu_hz
            << ", \"gpu_end_hz\": " << result.end.gpu_hz
            << ", \"cpu_start_khz\": " << result.start.cpu_khz
            << ", \"cpu_end_khz\": " << result.end.cpu_khz
            << ", \"mem_available_start_kb\": " << result.start.available_kb
            << ", \"mem_available_end_kb\": " << result.end.available_kb
            << "}" << (index + 1 == results.size() ? "\n" : ",\n");
    }
    out << "  ]\n}\n";
    return out.str();
}

bool self_test()
{
    int failures = 0;
    const auto check = [&](bool success, const char *message)
    {
        if (!success)
        {
            std::fprintf(stderr, "自测失败：%s\n", message);
            ++failures;
        }
    };
    for (int load = 0; load < kLoadCount; ++load)
    {
        const auto geometry = make_geometry(load);
        const auto &settings = kLoads[static_cast<std::size_t>(load)];
        check(geometry.objects.size() == static_cast<std::size_t>(settings.cubes), "物体数量");
        check(geometry.cubes.size() == static_cast<std::size_t>(settings.cubes) * 36, "方块顶点");
        check(geometry.spheres.size() == static_cast<std::size_t>(settings.spheres * kSphereTriangles * 3),
              "球体顶点");
        check((geometry.cubes.size() + geometry.spheres.size() + geometry.ground.size()) / 3 ==
              static_cast<std::size_t>(triangle_count(load)), "三角形计数");
        for (std::size_t index = 0; index < geometry.spheres.size(); index += 3)
        {
            const auto &a = geometry.spheres[index];
            const auto &b = geometry.spheres[index + 1];
            const auto &c = geometry.spheres[index + 2];
            const gizlet::Vec3 edge_b{b.x - a.x, b.y - a.y, b.z - a.z};
            const gizlet::Vec3 edge_c{c.x - a.x, c.y - a.y, c.z - a.z};
            const auto normal = gizlet::cross(edge_b, edge_c);
            check(gizlet::length(normal) > 0.0001f, "球体无退化三角形，南北极闭合");
            check(gizlet::dot(normal, {a.nx, a.ny, a.nz}) > 0.0f, "球体三角形朝外");
        }
        for (std::size_t index = 0; index < geometry.cubes.size(); ++index)
        {
            const auto &v = geometry.cube[index % 36];
            const auto &object = geometry.objects[index / 36];
            const auto &m = object.model.m;
            const gizlet::Vec3 p{m[0] * v.x + m[4] * v.y + m[8] * v.z + m[12],
                                m[1] * v.x + m[5] * v.y + m[9] * v.z + m[13],
                                m[2] * v.x + m[6] * v.y + m[10] * v.z + m[14]};
            const auto &batched = geometry.cubes[index];
            check(std::abs(p.x - batched.x) < 0.0001f && std::abs(p.y - batched.y) < 0.0001f &&
                  std::abs(p.z - batched.z) < 0.0001f, "两种模式几何一致");
        }
    }
    const auto stats = summarize({0.01, 0.02, 0.03, 0.04});
    check(limit_triangle_count(1.0) == 73728 && limit_triangle_count(2.0) == 122868 &&
          limit_triangle_count(4.0) == 221184 && limit_triangle_count(32.0) == 1597500,
          "合批细分负载的提交量");
    for (const double density : {1.0, 1.5, 4.0})
    {
        const auto geometry = make_limit_geometry(density);
        check((geometry.cubes.size() + geometry.spheres.size() + geometry.ground.size()) / 3 ==
              static_cast<std::size_t>(limit_triangle_count(density)), "细分后的真实顶点数量");
        for (std::size_t index = 0; index < geometry.cubes.size(); index += 3)
        {
            const auto &a = geometry.cubes[index];
            const auto &b = geometry.cubes[index + 1];
            const auto &c = geometry.cubes[index + 2];
            const auto normal = gizlet::cross({b.x - a.x, b.y - a.y, b.z - a.z},
                                              {c.x - a.x, c.y - a.y, c.z - a.z});
            check(gizlet::dot(normal, {a.nx, a.ny, a.nz}) > 0.0f, "细分面无退化且朝外");
        }
    }
    check(parse_limit_steps("1, 2.5 4") == std::vector<double>({1, 2.5, 4}), "细分档位解析");
    check(parse_limit_steps("0").empty() && parse_limit_steps("37").empty() &&
          parse_limit_steps("1 bad").empty(), "拒绝无效档位");
    check(stats.frames == 4 && std::abs(stats.fps - 40.0) < 0.001, "FPS 为总帧数除以总时间");
    check(std::abs(stats.low_fps - 25.0) < 0.001 && stats.p95_ms == 40.0 && stats.slow_percent == 25.0,
          "慢帧与百分位");
    check(summarize({0.5}).mean_ms == 500.0, "超过 250ms 的帧不得截断");
    check(summarize({0.0, -1.0}).frames == 0, "过滤无效样本");
    StageTimer timer{1.0, 0.5};
    check(!timer.add_frame(0.6) && !timer.add_frame(0.6) && timer.stats().frames == 0, "排除预热边界");
    check(!timer.add_frame(0.25) && timer.add_frame(0.25) && timer.stats().frames == 2, "完成测量");
    timer.reset();
    check(timer.warming_up() && timer.stats().frames == 0, "每档重新预热");
    std::printf("3D 性能测试自测：%s\n", failures == 0 ? "通过" : "失败");
    return failures == 0;
}

} // namespace bench

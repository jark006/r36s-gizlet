#pragma once

#include "gizlet/render3d.hpp"

#include <array>
#include <string>
#include <vector>

namespace bench {

constexpr int kLoadCount = 4;
constexpr int kStageCount = kLoadCount * 2;
constexpr int kSphereTriangles = 352;

struct Load
{
    int cubes;
    int spheres;
};

constexpr std::array<Load, kLoadCount> kLoads{{{64, 8}, {256, 16}, {1024, 32}, {4096, 64}}};

struct Object
{
    gizlet::Mat4 model;
    Color color;
};

struct Geometry
{
    std::vector<gizlet::Vertex3d> cube;
    std::vector<gizlet::Vertex3d> ground;
    std::vector<gizlet::Vertex3d> spheres;
    std::vector<gizlet::Vertex3d> cubes;
    std::vector<Object> objects;
};

Geometry make_geometry(int load);
int triangle_count(int load);
Geometry make_limit_geometry(double density);
int limit_triangle_count(double density);
std::vector<double> parse_limit_steps(const std::string &text);

struct Telemetry
{
    int temperature{-1};
    int gpu_hz{-1};
    int cpu_khz{-1};
    int available_kb{-1};
};

Telemetry read_telemetry();

struct Stats
{
    int frames{};
    double seconds{};
    double fps{};
    double low_fps{};
    double mean_ms{};
    double p95_ms{};
    double max_ms{};
    double slow_percent{};
};

Stats summarize(const std::vector<double> &frame_seconds);

// 每档预热后才收集完整帧；跨越预热边界的那一帧也排除。
class StageTimer
{
public:
    StageTimer(double warmup, double duration);
    void reset();
    bool add_frame(double seconds);
    bool warming_up() const { return elapsed_ < warmup_; }
    double progress() const;
    Stats stats() const;

private:
    double warmup_;
    double duration_;
    double elapsed_{};
    double measured_{};
    std::vector<double> samples_;
};

struct Result
{
    int load{};
    bool individual{};
    int draws{};
    Stats stats;
    int triangles{};
    double density{};
    Telemetry start{};
    Telemetry end{};
};

std::string results_json(const std::vector<Result> &results, int screen_width,
                         int screen_height, int render_width, int render_height,
                         double warmup, double duration, const std::string &gpu);
bool self_test();

} // namespace bench

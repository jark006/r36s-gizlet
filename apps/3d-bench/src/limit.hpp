#pragma once

#include "scene.hpp"
#include "gizlet/display.hpp"
#include "gizlet/clock.hpp"

#include <csignal>
#include <functional>

namespace bench {

struct LimitOptions
{
    std::vector<double> steps{1, 2, 4, 8, 16, 32};
    double warmup{2};
    double duration{5};
    bool exit_after{};
};

int run_limit(const LimitOptions &options, const gizlet::RunOptions &run_options,
               gizlet::Display &display, gizlet::Gfx &gfx, Scene &scene,
               const std::string &gpu, const std::function<void(bool)> &set_power,
               const volatile std::sig_atomic_t &stop_requested);

} // namespace bench

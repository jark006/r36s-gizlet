#pragma once

#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string_view>

namespace energy_island
{

// 诊断开关关闭时不读时钟、不分配内存；GPU字段只表示主线程提交耗时。
class OperationProfile
{
  public:
    explicit OperationProfile(const char *operation, double minimum_ms = 0)
        : operation_(operation), minimum_ms_(minimum_ms)
    {
        if (enabled())
        {
            began_ = last_ = Clock::now();
        }
    }

    static bool enabled()
    {
        static const bool value = []
        {
            const char *setting = std::getenv("ENERGY_ISLAND_PROFILE");
            return setting != nullptr && std::string_view{setting} == "1";
        }();
        return value;
    }

    void step(const char *name)
    {
        if (!enabled())
        {
            return;
        }
        const auto now = Clock::now();
        if (count_ < steps_.size())
        {
            steps_[count_++] = {name, milliseconds(now - last_)};
        }
        last_ = now;
    }

    void finish(int frame = -1, int revision = -1)
    {
        if (!enabled() || finished_)
        {
            return;
        }
        const double total = milliseconds(Clock::now() - began_);
        finished_ = true;
        if (total < minimum_ms_)
        {
            return;
        }
        std::printf("{\"event\":\"operation_profile\",\"operation\":\"%s\","
                    "\"frame\":%d,\"revision\":%d,\"total_ms\":%.6f,\"stages\":[",
                    operation_, frame, revision, total);
        for (std::size_t i = 0; i < count_; ++i)
        {
            std::printf("%s{\"name\":\"%s\",\"ms\":%.6f}", i == 0 ? "" : ",",
                        steps_[i].name, steps_[i].ms);
        }
        std::printf("]}\n");
        std::fflush(stdout);
    }

    ~OperationProfile()
    {
        finish();
    }

  private:
    using Clock = std::chrono::steady_clock;
    static double milliseconds(Clock::duration duration)
    {
        return std::chrono::duration<double, std::milli>(duration).count();
    }
    struct Step
    {
        const char *name;
        double ms;
    };
    const char *operation_;
    double minimum_ms_;
    Clock::time_point began_{}, last_{};
    std::array<Step, 16> steps_{};
    std::size_t count_{};
    bool finished_{};
};

} // namespace energy_island

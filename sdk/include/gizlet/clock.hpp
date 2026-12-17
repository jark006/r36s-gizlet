#pragma once

namespace gizlet {

/* 单调时钟：tick 返回上一帧到当前帧的秒数（上限 0.25 s），同时维护平滑毫秒数用于 FPS。 */
class Clock {
public:
    Clock();
    void reset();
    /* 指定当前单调秒数重置（测试用）。 */
    void reset(double now_seconds);
    double tick();
    /* 以给定的单调秒数计算一帧，便于固定时间步长测试。 */
    double tick_at(double now_seconds);

    double elapsed() const { return elapsed_; }
    double milliseconds() const { return smoothed_ms_; }
    double fps() const { return 1000.0 / smoothed_ms_; }

private:
    double start_{};
    double last_{};
    double elapsed_{};
    double smoothed_ms_{16.0};
};

/* 常用运行与自动测试选项，来自 GIZLET_SDK_* 环境变量。 */
struct RunOptions {
    int frames{};
    int fixed_delta_ms{};
    bool autoplay{};
    bool audio{true};
    bool persist_saves{};
    const char *screenshot{};
    const char *debug_state{};
    int window_width{};
    int window_height{};
};

/* 读取：
 *   GIZLET_SDK_FRAMES         退出前渲染的帧数（0 为不限）
 *   GIZLET_SDK_FIXED_DELTA_MS 固定模拟步长（毫秒）
 *   GIZLET_SDK_AUTOPLAY=1     自动演示
 *   GIZLET_SDK_AUDIO=0        关闭音频
 *   GIZLET_SDK_SCREENSHOT     最后一帧截图路径（建议绝对路径）
 *   GIZLET_SDK_DEBUG_STATE    调试场景名
 *   GIZLET_SDK_WINDOW=WxH     桌面窗口尺寸
 * persist_saves 仅在非自动帧、非自动演示、非调试场景时为 true。 */
RunOptions run_options();

float run_delta(const RunOptions &options, Clock &clock);

} // namespace gizlet

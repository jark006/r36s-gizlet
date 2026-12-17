#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace gizlet {

/* Gizlet 按钮，按位置命名（A 右、B 下、X 上、Y 左），位编号与设备输入规范一致。 */
enum class Button : std::uint8_t {
    Up = 0,
    Down,
    Left,
    Right,
    A,
    B,
    X,
    Y,
    L1,
    R1,
    L2,
    R2,
    Select,
    Start,
    L3,
    R3,
    Count
};

constexpr std::size_t kButtonCount = 16;

constexpr std::uint32_t button_bit(Button button)
{
    return 1u << static_cast<unsigned>(button);
}

/* 语义化动作，方便菜单和旧代码使用。Confirm 对应 A，Back 对应 B，Pause 对应 Start，
 * Menu 对应 Select，Quit 为 Start + Select 或 Start + guide。 */
enum class Action {
    Up,
    Down,
    Left,
    Right,
    Confirm,
    Back,
    Pause,
    Menu,
    ShoulderL,
    ShoulderR,
    TriggerL,
    TriggerR,
    Quit,
    Count
};

/* 一帧原始输入状态，与 gizlet-device-input 的 C ABI 对齐。 */
struct InputSample {
    std::uint32_t buttons{};
    std::uint32_t presses{};
    float left_x{};
    float left_y{};
    float right_x{};
    float right_y{};
    float trigger_l2{};
    float trigger_r2{};
    std::uint8_t extras_held{};
    std::uint8_t extras_presses{};
    std::uint8_t extras_system{};
    bool guide{};
    bool keyboard_is_gamepad{};
};

/* 一帧输入：持续、按下、抬起边沿，摇杆（已过死区），扳机与额外按键。 */
struct Input {
    std::uint32_t held_mask{};
    std::uint32_t pressed_mask{};
    std::uint32_t released_mask{};
    float left_x{};
    float left_y{};
    float right_x{};
    float right_y{};
    float trigger_l2{};
    float trigger_r2{};
    /* 移动向量：左摇杆非零时取摇杆值，否则取方向键 -1..1（+x 右，+y 下）。 */
    float move_x{};
    float move_y{};
    float look_x{};
    float look_y{};
    std::uint8_t extras_held{};
    std::uint8_t extras_presses{};
    std::uint8_t extras_system{};
    bool guide{};
    bool guide_pressed{};
    bool keyboard_is_gamepad{};

    bool down(Button button) const { return (held_mask & button_bit(button)) != 0; }
    bool pressed(Button button) const { return (pressed_mask & button_bit(button)) != 0; }
    bool released(Button button) const { return (released_mask & button_bit(button)) != 0; }
    bool active(Button button) const
    {
        return down(button) || pressed(button);
    }
};

bool action_down(const Input &input, Action action);
bool action_pressed(const Input &input, Action action);

struct LedZone {
    std::uint8_t position{};
    bool rgb{};
    std::uint16_t max_levels{};
    bool writable{};
};

struct InputCapabilities {
    bool rumble{};
    int rumble_devices{};
    std::vector<LedZone> leds;
};

/* 包装官方 gizlet-device-input：读取 GIZLET_INPUT_CONFIG、默认映射与 GIZLET_SWAP_AB。
 * 在 Gizlet OS 交叉构建（GIZLET_DEVICE_BUILD）中通过 evdev 读取掌机设备；
 * 主机桌面构建读取 raylib 键盘与手柄，并通过 gizlet_input_resolve 应用同一套规则。 */
class InputDevice {
public:
    InputDevice();
    ~InputDevice();
    InputDevice(const InputDevice &) = delete;
    InputDevice &operator=(const InputDevice &) = delete;

    /* 每帧调用一次；time_seconds 为单调秒数，用于设备热插拔扫描。 */
    void poll(double time_seconds);
    /* 直接喂入一帧状态（自定义输入源或测试用）。 */
    void apply_sample(const InputSample &sample);
    const Input &input() const;

    InputCapabilities capabilities() const;
    void rumble(float strong, float weak, std::uint32_t duration_ms);
    void stop_rumble();
    void set_led(std::uint8_t r, std::uint8_t g, std::uint8_t b);
    void set_led_zone(std::size_t index, std::uint8_t r, std::uint8_t g, std::uint8_t b);
    void clear_leds();

    /* 控制器的 A/B 是否因 GIZLET_SWAP_AB=1 交换（映射文件存在时不交换）。 */
    bool swap_ab() const;
    /* 返回应显示在屏幕上的按键名（例如 "A"、"B"、"X"、"Y"）。 */
    const char *button_label(Button button) const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace gizlet

#include "gizlet/input.hpp"

#include "gizlet/env.hpp"
#include "gizlet_device_input.h"

#include <raylib.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <string_view>

#if defined(GIZLET_DEVICE_BUILD)
#include <sys/stat.h>
#endif

namespace gizlet {
#if !defined(GIZLET_DEVICE_BUILD)
namespace {

struct KeyBinding {
    const char *code;
    int key;
};

constexpr KeyBinding kKeyBindings[] = {
    {"KeyA", KEY_A}, {"KeyB", KEY_B}, {"KeyC", KEY_C}, {"KeyD", KEY_D},
    {"KeyE", KEY_E}, {"KeyF", KEY_F}, {"KeyG", KEY_G}, {"KeyH", KEY_H},
    {"KeyI", KEY_I}, {"KeyJ", KEY_J}, {"KeyK", KEY_K}, {"KeyL", KEY_L},
    {"KeyM", KEY_M}, {"KeyN", KEY_N}, {"KeyO", KEY_O}, {"KeyP", KEY_P},
    {"KeyQ", KEY_Q}, {"KeyR", KEY_R}, {"KeyS", KEY_S}, {"KeyT", KEY_T},
    {"KeyU", KEY_U}, {"KeyV", KEY_V}, {"KeyW", KEY_W}, {"KeyX", KEY_X},
    {"KeyY", KEY_Y}, {"KeyZ", KEY_Z}, {"Digit0", KEY_ZERO}, {"Digit1", KEY_ONE},
    {"Digit2", KEY_TWO}, {"Digit3", KEY_THREE}, {"Digit4", KEY_FOUR}, {"Digit5", KEY_FIVE},
    {"Digit6", KEY_SIX}, {"Digit7", KEY_SEVEN}, {"Digit8", KEY_EIGHT}, {"Digit9", KEY_NINE},
    {"ArrowUp", KEY_UP}, {"ArrowDown", KEY_DOWN}, {"ArrowLeft", KEY_LEFT},
    {"ArrowRight", KEY_RIGHT}, {"Enter", KEY_ENTER}, {"Space", KEY_SPACE},
    {"Escape", KEY_ESCAPE}, {"Backspace", KEY_BACKSPACE}, {"Tab", KEY_TAB},
    {"Minus", KEY_MINUS}, {"Equal", KEY_EQUAL}, {"BracketLeft", KEY_LEFT_BRACKET},
    {"BracketRight", KEY_RIGHT_BRACKET}, {"Backslash", KEY_BACKSLASH},
    {"Semicolon", KEY_SEMICOLON}, {"Quote", KEY_APOSTROPHE}, {"Backquote", KEY_GRAVE},
    {"Comma", KEY_COMMA}, {"Period", KEY_PERIOD}, {"Slash", KEY_SLASH},
    {"ShiftLeft", KEY_LEFT_SHIFT}, {"ShiftRight", KEY_RIGHT_SHIFT},
    {"ControlLeft", KEY_LEFT_CONTROL}, {"ControlRight", KEY_RIGHT_CONTROL},
    {"AltLeft", KEY_LEFT_ALT}, {"AltRight", KEY_RIGHT_ALT}, {"MetaLeft", KEY_LEFT_SUPER},
    {"MetaRight", KEY_RIGHT_SUPER}, {"F1", KEY_F1}, {"F2", KEY_F2}, {"F3", KEY_F3},
    {"F4", KEY_F4}, {"F5", KEY_F5}, {"F6", KEY_F6}, {"F7", KEY_F7}, {"F8", KEY_F8},
    {"F9", KEY_F9}, {"F10", KEY_F10}, {"F11", KEY_F11}, {"F12", KEY_F12},
};

struct KeySlot {
    int key;
    int index;
};

const std::array<KeySlot, std::size(kKeyBindings)> &key_slots()
{
    static const auto slots = [] {
        std::array<KeySlot, std::size(kKeyBindings)> result{};
        for (std::size_t i = 0; i < result.size(); ++i) {
            result[i] = KeySlot{kKeyBindings[i].key, gizlet_input_key_index(kKeyBindings[i].code)};
        }
        return result;
    }();
    return slots;
}

// gizlet_input_pad.buttons 的位置顺序：south, east, west, north, back, guide, start,
// left_stick, right_stick, left_shoulder, right_shoulder, dpad_up, dpad_down, dpad_left,
// dpad_right, left_trigger, right_trigger。
enum Position : int {
    kSouth = 0,
    kEast = 1,
    kWest = 2,
    kNorth = 3,
    kBack = 4,
    kGuide = 5,
    kStart = 6,
    kLeftStick = 7,
    kRightStick = 8,
    kLeftShoulder = 9,
    kRightShoulder = 10,
    kDpadUp = 11,
    kDpadDown = 12,
    kDpadLeft = 13,
    kDpadRight = 14,
};

struct PadButtonBinding {
    int position;
    int button;
};

constexpr PadButtonBinding kPadButtons[] = {
    {kSouth, GAMEPAD_BUTTON_RIGHT_FACE_DOWN},
    {kEast, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT},
    {kWest, GAMEPAD_BUTTON_RIGHT_FACE_LEFT},
    {kNorth, GAMEPAD_BUTTON_RIGHT_FACE_UP},
    {kBack, GAMEPAD_BUTTON_MIDDLE_LEFT},
    {kGuide, GAMEPAD_BUTTON_MIDDLE},
    {kStart, GAMEPAD_BUTTON_MIDDLE_RIGHT},
    {kLeftStick, GAMEPAD_BUTTON_LEFT_THUMB},
    {kRightStick, GAMEPAD_BUTTON_RIGHT_THUMB},
    {kLeftShoulder, GAMEPAD_BUTTON_LEFT_TRIGGER_1},
    {kRightShoulder, GAMEPAD_BUTTON_RIGHT_TRIGGER_1},
    {kDpadUp, GAMEPAD_BUTTON_LEFT_FACE_UP},
    {kDpadDown, GAMEPAD_BUTTON_LEFT_FACE_DOWN},
    {kDpadLeft, GAMEPAD_BUTTON_LEFT_FACE_LEFT},
    {kDpadRight, GAMEPAD_BUTTON_LEFT_FACE_RIGHT},
};

float raylib_trigger(float axis, bool &seen)
{
    if (axis != 0.0f) {
        seen = true;
    }
    if (!seen) {
        return 0.0f;
    }
    return std::clamp((axis + 1.0f) * 0.5f, 0.0f, 1.0f);
}

} // namespace
#endif

struct InputDevice::Impl {
    gizlet_input *handle{};
    Input input{};
    bool previous_guide{};
    bool swap_ab{};
    std::uint8_t trigger_seen{};
#if defined(GIZLET_DEVICE_BUILD)
    double evdev_checked{-10.0};
    double evdev_scan_time{};
    bool have_mtime{};
    long mtime_sec{};
    long mtime_nsec{};
#endif

    static bool compute_swap_ab()
    {
        const auto *swap = env_string("GIZLET_SWAP_AB");
        if (swap == nullptr || std::string_view{swap} != "1") {
            return false;
        }
        return env_string("GIZLET_INPUT_CONFIG") == nullptr;
    }

#ifdef GIZLET_DEVICE_BUILD
    double read_time(double time_seconds)
    {
        if (time_seconds - evdev_checked >= 2.0) {
            evdev_checked = time_seconds;
            struct stat info {};
            if (::stat("/dev/input", &info) == 0) {
                const long sec = static_cast<long>(info.st_mtim.tv_sec);
                const long nsec = static_cast<long>(info.st_mtim.tv_nsec);
                if (!have_mtime) {
                    have_mtime = true;
                    mtime_sec = sec;
                    mtime_nsec = nsec;
                } else if (sec != mtime_sec || nsec != mtime_nsec) {
                    mtime_sec = sec;
                    mtime_nsec = nsec;
                    evdev_scan_time += 3.0;
                }
            }
        }
        return evdev_scan_time;
    }
#endif
};

InputDevice::InputDevice()
    : impl_(std::make_unique<Impl>())
{
    impl_->handle = gizlet_input_new();
    impl_->swap_ab = Impl::compute_swap_ab();
}

InputDevice::~InputDevice()
{
    if (impl_ != nullptr && impl_->handle != nullptr) {
        gizlet_input_free(impl_->handle);
        impl_->handle = nullptr;
    }
}

void InputDevice::poll(double time_seconds)
{
    if (impl_ == nullptr || impl_->handle == nullptr) {
        return;
    }
    gizlet_input_state state{};
#if defined(GIZLET_DEVICE_BUILD)
    gizlet_input_read(impl_->handle, impl_->read_time(time_seconds), &state);
#else
    (void)time_seconds;
    // 主机路径复用设备输入的 C ABI：读取 raylib 的键盘与手柄后交给官方规则解析。
    std::array<gizlet_input_pad, 4> pads{};
    std::size_t pad_count = 0;
    for (int gamepad = 0; gamepad < 4; ++gamepad) {
        if (!IsGamepadAvailable(gamepad)) {
            continue;
        }
        auto &pad = pads[pad_count];
        for (const auto &binding : kPadButtons) {
            if (IsGamepadButtonDown(gamepad, binding.button)) {
                pad.buttons[binding.position] = 1;
            }
        }
        const auto axis = [&](int which) {
            return std::clamp(GetGamepadAxisMovement(gamepad, which), -1.0f, 1.0f);
        };
        pad.axes[0] = axis(GAMEPAD_AXIS_LEFT_X);
        pad.axes[1] = axis(GAMEPAD_AXIS_LEFT_Y);
        pad.axes[2] = axis(GAMEPAD_AXIS_RIGHT_X);
        pad.axes[3] = axis(GAMEPAD_AXIS_RIGHT_Y);
        bool left_seen = (impl_->trigger_seen & (1u << (2 * gamepad))) != 0;
        pad.axes[4] = raylib_trigger(GetGamepadAxisMovement(gamepad, GAMEPAD_AXIS_LEFT_TRIGGER),
                                     left_seen);
        bool right_seen = (impl_->trigger_seen & (1u << (2 * gamepad + 1))) != 0;
        pad.axes[5] = raylib_trigger(GetGamepadAxisMovement(gamepad, GAMEPAD_AXIS_RIGHT_TRIGGER),
                                     right_seen);
        if (left_seen) {
            impl_->trigger_seen |= static_cast<std::uint8_t>(1u << (2 * gamepad));
        }
        if (right_seen) {
            impl_->trigger_seen |= static_cast<std::uint8_t>(1u << (2 * gamepad + 1));
        }
        ++pad_count;
    }
    std::uint64_t keys_low = 0;
    std::uint64_t keys_high = 0;
    if (pad_count == 0) {
        for (const auto &slot : key_slots()) {
            if (slot.index < 0 || !IsKeyDown(slot.key)) {
                continue;
            }
            if (slot.index < 64) {
                keys_low |= std::uint64_t{1} << slot.index;
            } else {
                keys_high |= std::uint64_t{1} << (slot.index - 64);
            }
        }
    }
    gizlet_input_resolve(impl_->handle, keys_low, keys_high, pads.data(), pad_count, nullptr,
                         &state);
#endif
    InputSample sample{};
    sample.buttons = state.buttons;
    sample.presses = state.presses;
    sample.left_x = state.sticks[0];
    sample.left_y = state.sticks[1];
    sample.right_x = state.sticks[2];
    sample.right_y = state.sticks[3];
    sample.trigger_l2 = state.triggers[0];
    sample.trigger_r2 = state.triggers[1];
    sample.extras_held = state.extras_held;
    sample.extras_presses = state.extras_presses;
    sample.extras_system = state.extras_system;
    sample.guide = state.guide != 0;
    sample.keyboard_is_gamepad = state.keyboard_is_gamepad != 0;
    apply_sample(sample);
}

void InputDevice::apply_sample(const InputSample &sample)
{
    if (impl_ == nullptr) {
        return;
    }
    auto &input = impl_->input;
    const std::uint32_t previous = input.held_mask;
    input.held_mask = sample.buttons & 0xffffu;
    input.pressed_mask = (sample.presses | (input.held_mask & ~previous)) & 0xffffu;
    input.released_mask = (~input.held_mask & previous) & 0xffffu;

    input.left_x = sample.left_x;
    input.left_y = sample.left_y;
    input.right_x = sample.right_x;
    input.right_y = sample.right_y;
    input.trigger_l2 = std::clamp(sample.trigger_l2, 0.0f, 1.0f);
    input.trigger_r2 = std::clamp(sample.trigger_r2, 0.0f, 1.0f);

    input.extras_held = sample.extras_held;
    input.extras_presses = sample.extras_presses;
    input.extras_system = sample.extras_system;
    input.guide = sample.guide;
    input.guide_pressed = sample.guide && !impl_->previous_guide;
    impl_->previous_guide = sample.guide;
    input.keyboard_is_gamepad = sample.keyboard_is_gamepad;

    if (input.left_x != 0.0f || input.left_y != 0.0f) {
        input.move_x = input.left_x;
        input.move_y = input.left_y;
    } else {
        const float x = (input.down(Button::Right) ? 1.0f : 0.0f) -
                        (input.down(Button::Left) ? 1.0f : 0.0f);
        const float y = (input.down(Button::Down) ? 1.0f : 0.0f) -
                        (input.down(Button::Up) ? 1.0f : 0.0f);
        input.move_x = x;
        input.move_y = y;
    }
    input.look_x = input.right_x;
    input.look_y = input.right_y;
}

const Input &InputDevice::input() const
{
    return impl_->input;
}

bool action_down(const Input &input, Action action)
{
    switch (action) {
    case Action::Up: return input.down(Button::Up);
    case Action::Down: return input.down(Button::Down);
    case Action::Left: return input.down(Button::Left);
    case Action::Right: return input.down(Button::Right);
    case Action::Confirm: return input.down(Button::A);
    case Action::Back: return input.down(Button::B);
    case Action::Pause: return input.down(Button::Start);
    case Action::Menu: return input.down(Button::Select);
    case Action::ShoulderL: return input.down(Button::L1);
    case Action::ShoulderR: return input.down(Button::R1);
    case Action::TriggerL: return input.down(Button::L2);
    case Action::TriggerR: return input.down(Button::R2);
    case Action::Quit: return input.down(Button::Start) &&
                               (input.down(Button::Select) || input.guide);
    case Action::Count: break;
    }
    return false;
}

bool action_pressed(const Input &input, Action action)
{
    switch (action) {
    case Action::Up: return input.pressed(Button::Up);
    case Action::Down: return input.pressed(Button::Down);
    case Action::Left: return input.pressed(Button::Left);
    case Action::Right: return input.pressed(Button::Right);
    case Action::Confirm: return input.pressed(Button::A);
    case Action::Back: return input.pressed(Button::B);
    case Action::Pause: return input.pressed(Button::Start);
    case Action::Menu: return input.pressed(Button::Select);
    case Action::ShoulderL: return input.pressed(Button::L1);
    case Action::ShoulderR: return input.pressed(Button::R1);
    case Action::TriggerL: return input.pressed(Button::L2);
    case Action::TriggerR: return input.pressed(Button::R2);
    case Action::Quit:
        return (input.down(Button::Start) && input.down(Button::Select) &&
                (input.pressed(Button::Start) || input.pressed(Button::Select))) ||
               (input.down(Button::Start) && input.guide &&
                (input.pressed(Button::Start) || input.guide_pressed));
    case Action::Count: break;
    }
    return false;
}

InputCapabilities InputDevice::capabilities() const
{
    InputCapabilities result{};
    if (impl_ == nullptr || impl_->handle == nullptr) {
        return result;
    }
    gizlet_input_caps caps{};
    gizlet_input_caps_get(impl_->handle, &caps);
    result.rumble = caps.rumble != 0;
    result.rumble_devices = caps.rumble_devices;
    result.leds.reserve(std::min<int>(caps.led_count, 8));
    for (int i = 0; i < caps.led_count && i < 8; ++i) {
        result.leds.push_back(LedZone{
            caps.leds[i].position,
            caps.leds[i].rgb != 0,
            caps.leds[i].max_levels,
            caps.leds[i].writable != 0,
        });
    }
    return result;
}

void InputDevice::rumble(float strong, float weak, std::uint32_t duration_ms)
{
    if (impl_ != nullptr && impl_->handle != nullptr) {
        gizlet_input_rumble(impl_->handle, strong, weak, duration_ms);
    }
}

void InputDevice::stop_rumble()
{
    if (impl_ != nullptr && impl_->handle != nullptr) {
        gizlet_input_stop_rumble(impl_->handle);
    }
}

void InputDevice::set_led(std::uint8_t r, std::uint8_t g, std::uint8_t b)
{
    if (impl_ != nullptr && impl_->handle != nullptr) {
        gizlet_input_set_led(impl_->handle, r, g, b);
    }
}

void InputDevice::set_led_zone(std::size_t index, std::uint8_t r, std::uint8_t g, std::uint8_t b)
{
    if (impl_ != nullptr && impl_->handle != nullptr && index < 255) {
        gizlet_input_set_led_zone(impl_->handle, static_cast<std::uint8_t>(index), r, g, b);
    }
}

void InputDevice::clear_leds()
{
    if (impl_ != nullptr && impl_->handle != nullptr) {
        gizlet_input_clear_leds(impl_->handle);
    }
}

bool InputDevice::swap_ab() const
{
    return impl_ != nullptr && impl_->swap_ab;
}

const char *InputDevice::button_label(Button button) const
{
    const bool swapped = swap_ab();
    switch (button) {
    case Button::Up: return "Up";
    case Button::Down: return "Down";
    case Button::Left: return "Left";
    case Button::Right: return "Right";
    case Button::A: return swapped ? "B" : "A";
    case Button::B: return swapped ? "A" : "B";
    case Button::X: return "X";
    case Button::Y: return "Y";
    case Button::L1: return "L1";
    case Button::R1: return "R1";
    case Button::L2: return "L2";
    case Button::R2: return "R2";
    case Button::Select: return "Select";
    case Button::Start: return "Start";
    case Button::L3: return "L3";
    case Button::R3: return "R3";
    case Button::Count: break;
    }
    return "";
}

} // namespace gizlet

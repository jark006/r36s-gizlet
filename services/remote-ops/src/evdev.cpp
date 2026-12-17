#include "evdev.hpp"

#include <array>
#include <fcntl.h>
#include <format>
#include <linux/input.h>
#include <span>
#include <string_view>
#include <sys/ioctl.h>

namespace remote_ops {
namespace {

constexpr std::size_t kBitsPerWord = 8 * sizeof(unsigned long);

bool test_bit(std::span<const unsigned long> bits, int bit) noexcept
{
    const auto index = static_cast<std::size_t>(bit);
    if (index >= bits.size() * kBitsPerWord) {
        return false;
    }
    return ((bits[index / kBitsPerWord] >> (index % kBitsPerWord)) & 1UL) != 0;
}

} // namespace

bool GamepadInput::is_gamepad(int fd)
{
    std::array<unsigned long, (EV_MAX / kBitsPerWord) + 1> event_bits{};
    std::array<unsigned long, (KEY_MAX / kBitsPerWord) + 1> key_bits{};
    if (::ioctl(fd, EVIOCGBIT(0, static_cast<int>(sizeof(event_bits))), event_bits.data()) >= 0 &&
        ::ioctl(fd, EVIOCGBIT(EV_KEY, static_cast<int>(sizeof(key_bits))), key_bits.data()) >= 0 &&
        test_bit(event_bits, EV_KEY) &&
        (test_bit(key_bits, BTN_SOUTH) || test_bit(key_bits, BTN_EAST))) {
        return true;
    }

    std::array<char, 128> name{};
    const int length = ::ioctl(fd, EVIOCGNAME(static_cast<int>(name.size() - 1)), name.data());
    if (length > 0) {
        const std::string_view device_name{name.data(), static_cast<std::size_t>(length)};
        return device_name.find("Gamepad") != std::string_view::npos ||
               device_name.find("gamepad") != std::string_view::npos ||
               device_name.find("r36s_Gamepad") != std::string_view::npos;
    }
    return false;
}

std::optional<PadButton> GamepadInput::button_from_code(std::uint16_t code) noexcept
{
    switch (code) {
    case BTN_DPAD_UP:
        return PadButton::Up;
    case BTN_DPAD_DOWN:
        return PadButton::Down;
    case BTN_DPAD_LEFT:
        return PadButton::Left;
    case BTN_DPAD_RIGHT:
        return PadButton::Right;
    case BTN_EAST:
        return PadButton::East;
    case BTN_SOUTH:
        return PadButton::South;
    case BTN_START:
        return PadButton::Start;
    case BTN_SELECT:
        return PadButton::Select;
    default:
        return std::nullopt;
    }
}

void GamepadInput::open_devices()
{
    for (int index = 0; index < 32 && devices_.size() < 16; ++index) {
        const std::string path = std::format("/dev/input/event{}", index);
        FileDescriptor fd{::open(path.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC)};
        if (!fd || !is_gamepad(fd.get())) {
            continue;
        }
        devices_.push_back(Device{std::move(fd), 0, 0});
    }
}

void GamepadInput::rescan()
{
    devices_.clear();
    open_devices();
}

PadState GamepadInput::poll()
{
    PadState state;
    for (Device &device : devices_) {
        struct input_event event {};
        while (::read(device.fd.get(), &event, sizeof(event)) == static_cast<ssize_t>(sizeof(event))) {
            if (event.type == EV_KEY) {
                if (event.value != 1) {
                    continue;
                }
                if (const auto button = button_from_code(event.code)) {
                    state |= *button;
                }
            } else if (event.type == EV_ABS && event.code == ABS_HAT0X) {
                device.hat_x = event.value;
                if (event.value < 0) {
                    state |= PadButton::Left;
                } else if (event.value > 0) {
                    state |= PadButton::Right;
                }
            } else if (event.type == EV_ABS && event.code == ABS_HAT0Y) {
                device.hat_y = event.value;
                if (event.value < 0) {
                    state |= PadButton::Up;
                } else if (event.value > 0) {
                    state |= PadButton::Down;
                }
            }
        }
    }
    return state;
}

} // namespace remote_ops

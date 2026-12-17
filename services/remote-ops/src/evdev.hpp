#pragma once

#include "file_descriptor.hpp"

#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace remote_ops {

enum class PadButton : std::uint8_t {
    Up = 1U << 0,
    Down = 1U << 1,
    Left = 1U << 2,
    Right = 1U << 3,
    East = 1U << 4,
    South = 1U << 5,
    Start = 1U << 6,
    Select = 1U << 7,
};

[[nodiscard]] constexpr PadButton operator|(PadButton lhs, PadButton rhs) noexcept
{
    return static_cast<PadButton>(std::to_underlying(lhs) | std::to_underlying(rhs));
}

class PadState {
public:
    constexpr PadState() noexcept = default;

    constexpr PadState &operator|=(PadButton button) noexcept
    {
        mask_ |= std::to_underlying(button);
        return *this;
    }

    [[nodiscard]] constexpr bool contains(PadButton button) const noexcept
    {
        return (mask_ & std::to_underlying(button)) != 0;
    }

    [[nodiscard]] constexpr bool any() const noexcept
    {
        return mask_ != 0;
    }

    [[nodiscard]] constexpr explicit operator bool() const noexcept
    {
        return any();
    }

private:
    std::uint8_t mask_ = 0;
};

class GamepadInput {
public:
    GamepadInput() = default;
    ~GamepadInput() = default;
    GamepadInput(const GamepadInput &) = delete;
    GamepadInput &operator=(const GamepadInput &) = delete;

    void rescan();
    [[nodiscard]] PadState poll();
    [[nodiscard]] bool empty() const noexcept
    {
        return devices_.empty();
    }

private:
    struct Device {
        FileDescriptor fd;
        int hat_x = 0;
        int hat_y = 0;
    };

    static bool is_gamepad(int fd);
    static std::optional<PadButton> button_from_code(std::uint16_t code) noexcept;
    void open_devices();

    std::vector<Device> devices_;
};

} // namespace remote_ops

#pragma once

#include <raylib.h>

namespace gizlet {

constexpr Color rgba(unsigned char r, unsigned char g, unsigned char b, unsigned char a = 255)
{
    return Color{r, g, b, a};
}

constexpr Color rgb(unsigned int hex, unsigned char a = 255)
{
    return Color{
        static_cast<unsigned char>((hex >> 16) & 0xffu),
        static_cast<unsigned char>((hex >> 8) & 0xffu),
        static_cast<unsigned char>(hex & 0xffu),
        a};
}

inline Color fade(Color color, float alpha)
{
    if (alpha < 0.0f) {
        alpha = 0.0f;
    } else if (alpha > 1.0f) {
        alpha = 1.0f;
    }
    color.a = static_cast<unsigned char>(static_cast<float>(color.a) * alpha + 0.5f);
    return color;
}

inline Color mix(Color a, Color b, float t)
{
    if (t < 0.0f) {
        t = 0.0f;
    } else if (t > 1.0f) {
        t = 1.0f;
    }
    const auto lerp = [t](unsigned char x, unsigned char y) {
        return static_cast<unsigned char>(static_cast<float>(x) +
                                          (static_cast<float>(y) - static_cast<float>(x)) * t + 0.5f);
    };
    return Color{lerp(a.r, b.r), lerp(a.g, b.g), lerp(a.b, b.b), lerp(a.a, b.a)};
}

} // namespace gizlet

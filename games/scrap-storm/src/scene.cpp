#include "game.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <span>

namespace scrap {
namespace {

#ifndef SCRAP_STORM_VERSION
#define SCRAP_STORM_VERSION "dev"
#endif

using Color = ::Color;
using gizlet::GameScreen;
using gizlet::Gfx;

constexpr Color unit_color(float r, float g, float b, float a = 1.0f)
{
    const auto channel = [](float value) {
        return static_cast<unsigned char>(std::clamp(value, 0.0f, 1.0f) * 255.0f + 0.5f);
    };
    return Color{channel(r), channel(g), channel(b), channel(a)};
}

constexpr Color ink = unit_color(0.04f, 0.058f, 0.064f);
constexpr Color deck = unit_color(0.084f, 0.115f, 0.126f);
constexpr Color panel = unit_color(0.073f, 0.101f, 0.113f);
constexpr Color steel = unit_color(0.17f, 0.238f, 0.252f);
constexpr Color text = unit_color(0.91f, 0.95f, 0.93f);
constexpr Color muted = unit_color(0.63f, 0.72f, 0.71f);
constexpr Color mint = unit_color(0.34f, 0.94f, 0.79f);
constexpr Color gold = unit_color(1.0f, 0.75f, 0.34f);
constexpr Color orange = unit_color(0.98f, 0.44f, 0.23f);
constexpr Color red = unit_color(1.0f, 0.29f, 0.33f);
constexpr Color bone = unit_color(0.91f, 0.81f, 0.58f);
constexpr Color blue = unit_color(0.35f, 0.72f, 1.0f);
constexpr Color violet = unit_color(0.77f, 0.57f, 1.0f);
constexpr std::array supply_colors{violet, blue, mint, gold};
constexpr std::array raid_names{"混合编队", "冲撞编队", "炮台编队"};

Color alpha(Color color, float opacity)
{
    color.a = static_cast<unsigned char>(std::clamp(opacity, 0.0f, 1.0f) * 255.0f + 0.5f);
    return color;
}

Vec polar(float angle, float radius)
{
    return {std::cos(angle) * radius, std::sin(angle) * radius};
}

void tile(Gfx &gfx, Vec p, float w, float h, float angle, Color color)
{
    gfx.rect_rotated(p.x, p.y, w, h, angle, color);
}

void line(Gfx &gfx, Vec a, Vec b, float thickness, Color color)
{
    const Vec d = b - a;
    tile(gfx, a + d * 0.5f, std::sqrt(length_sq(d)) + 0.5f, thickness,
         std::atan2(d.y, d.x), color);
}

void ring(Gfx &gfx, Vec p, float radius, float thickness, Color color,
          int segments, float phase = 0, float arc = 1)
{
    const float angle_step = tau / segments;
    for (int i = 0; i < segments; ++i) {
        const float angle = phase + i * angle_step;
        line(gfx, p + polar(angle, radius),
             p + polar(angle + angle_step * arc, radius), thickness, color);
    }
}

void chevrons(Gfx &gfx, float x, float y, int count, Color color)
{
    for (int i = 0; i < count; ++i) {
        tile(gfx, {x + i * 9, y}, 4, 12, -0.56f, color);
    }
}

void bar(Gfx &gfx, float x, float y, float w, float h, float fraction, Color color)
{
    gfx.rect(x, y, w, h, ink);
    gfx.rect(x, y, w * std::clamp(fraction, 0.0f, 1.0f), h, color);
}

/* 按实际字形墨迹的上下边界，计算文字在矩形内垂直居中时的绘制 y 坐标。 */
float box_text_y(Gfx &gfx, float scale, std::string_view label, float box_y, float box_height)
{
    const gizlet::TextBounds bounds = gfx.text_bounds(scale, label);
    return box_y + box_height * 0.5f - (bounds.top + bounds.bottom) * 0.5f;
}

void text_left_in_box(Gfx &gfx, float x, float box_y, float box_height, float scale, Color color,
                      std::string_view label)
{
    gfx.text(x, box_text_y(gfx, scale, label, box_y, box_height), scale, color, label);
}

void text_right_in_box(Gfx &gfx, float right_x, float box_y, float box_height, float scale,
                       Color color, std::string_view label)
{
    gfx.text_right(right_x, box_text_y(gfx, scale, label, box_y, box_height), scale, color, label);
}

void text_centered_in_box(Gfx &gfx, float x, float y, float width, float height, float scale,
                          Color color, std::string_view label)
{
    gfx.text_centered(x + width * 0.5f, box_text_y(gfx, scale, label, y, height), scale, color,
                      label);
}

struct BoxTextLine {
    std::string_view text;
    float scale;
    Color color;
};

/* 将多行文字作为整体在矩形内垂直居中，行间按墨迹高度累加。 */
void stacked_text_in_box(Gfx &gfx, float x, float box_y, float box_height, float gap,
                         std::span<const BoxTextLine> lines)
{
    float total = 0.0f;
    for (const BoxTextLine &line : lines) {
        const gizlet::TextBounds bounds = gfx.text_bounds(line.scale, line.text);
        total += bounds.bottom - bounds.top;
    }
    if (lines.size() > 1) {
        total += gap * static_cast<float>(lines.size() - 1);
    }
    float cursor = box_y + (box_height - total) * 0.5f;
    for (const BoxTextLine &line : lines) {
        const gizlet::TextBounds bounds = gfx.text_bounds(line.scale, line.text);
        gfx.text(x, cursor - bounds.top, line.scale, line.color, line.text);
        cursor += (bounds.bottom - bounds.top) + gap;
    }
}

bool visible(Vec origin, Vec p, float margin)
{
    return p.x >= origin.x - margin && p.x <= origin.x + view_width + margin &&
           p.y >= origin.y - margin && p.y <= origin.y + view_height + margin;
}

void floor(Gfx &gfx, Vec origin, bool cull = true)
{
    constexpr float tile_width = view_width / 10;
    constexpr float tile_height = view_height / 6;
    gfx.rect(left, top, right - left, bottom - top, deck);
    const int first_col = cull ? std::max(0, static_cast<int>((origin.x - left - 5) / tile_width)) : 0;
    const int last_col = cull ? std::min(19, static_cast<int>((origin.x + view_width + 5 - left) / tile_width)) : 19;
    const int first_row = cull ? std::max(0, static_cast<int>((origin.y - top - 5) / tile_height)) : 0;
    const int last_row = cull ? std::min(11, static_cast<int>((origin.y + view_height + 5 - top) / tile_height)) : 11;
    for (int row = first_row; row <= last_row; ++row) {
        for (int col = first_col; col <= last_col; ++col) {
            const float x = left + 1 + tile_width * col;
            const float y = top + tile_height * row;
            const float shade = 0.075f + ((row * 11 + col * 13 + row * col) % 5) * 0.005f;
            gfx.rect(x, y, tile_width - 1, tile_height - 1,
                     unit_color(shade, shade + 0.027f, shade + 0.039f));
            gfx.rect(x + 3, y + 3, 2, 2, alpha(muted, 0.14f));
            if ((row * 7 + col * 3) % 19 == 5) {
                gfx.rect(x + 20, y + 17, 32, 23, steel);
                for (int slat = 0; slat < 4; ++slat) {
                    gfx.rect(x + 24, y + 20 + slat * 5, 24, 2, ink);
                }
            }
        }
    }
    const Color faded = alpha(muted, 0.13f);
    if (!cull || visible(origin, center, 90)) {
        ring(gfx, center, 72, 1.5f, faded, 32);
        for (int i = 0; i < 8; ++i) {
            const float a = i * tau / 8;
            line(gfx, center + polar(a, 75), center + polar(a, 86), 2, faded);
        }
    }
    for (const float y : {top, bottom - 4}) {
        gfx.rect(left, y, right - left, 4, steel);
        for (float x = left + 20; x < right - 68; x += 118) {
            if (!cull || visible(origin, {x, y}, 65)) {
                chevrons(gfx, x, y + (y == top ? 8 : -4), 6, alpha(gold, 0.46f));
            }
        }
    }
    for (const float x : {left, right - 4}) {
        gfx.rect(x, top, 4, bottom - top, steel);
        for (float y = top + 30; y < bottom - 18; y += 57) {
            const float edge = x == left ? x + 6 : x - 15;
            if (!cull || visible(origin, {edge, y}, 10)) {
                gfx.rect(edge, y, 13, 3, faded);
                gfx.rect(edge, y + 4, 8, 1, faded);
            }
        }
    }
}

/* 地面完全静态，首次绘制时烘焙进离屏纹理，之后每帧只画一张贴图。 */
gizlet::RenderTargetPtr floor_cache;

void ensure_floor_cache(Gfx &gfx)
{
    if (floor_cache != nullptr) {
        return;
    }
    auto target = gizlet::create_render_target(static_cast<int>(right - left),
                                               static_cast<int>(bottom - top), true);
    if (target == nullptr || !target->valid()) {
        return;
    }
    BeginTextureMode(target->handle);
    ClearBackground(deck);
    gfx.set_offset(-left, -top);
    floor(gfx, center, false);
    gfx.set_offset(0, 0);
    EndTextureMode();
    floor_cache = std::move(target);
}

void draw_cart(Gfx &gfx, Vec center_point, float angle, float size, float opacity)
{
    const Vec axes = polar(angle, 1);
    const auto shape = [&](float x, float y, float w, float h, Color color) {
        const Vec p = center_point + Vec{axes.x * x - axes.y * y, axes.y * x + axes.x * y} * size;
        tile(gfx, p, w * size, h * size, angle, alpha(color, opacity));
    };
    shape(-2, 3, 29, 27, ink);
    for (const float side : {-10.0f, 10.0f}) {
        shape(-1, side, 25, 6, steel);
        for (int tooth = -8; tooth <= 8; tooth += 4) {
            shape(static_cast<float>(tooth), side, 1.5f, 5, muted);
        }
        shape(11, side * 0.71f, 7, 3, gold);
    }
    shape(-1, 0, 24, 16, mint);
    shape(-3, 0, 13, 11, steel);
    shape(3, 0, 5, 13, ink);
    shape(-5, 0, 6, 7, mint);
    shape(8, 0, 3, 5, text);
}

void draw_blade(Gfx &gfx, Vec p, float a, float size)
{
    tile(gfx, p + Vec{1, 2} * size, 16 * size, 10 * size, a, ink);
    tile(gfx, p, 15 * size, 8 * size, a, gold);
    tile(gfx, p + polar(a, -3 * size), 7 * size, 6 * size, a, bone);
    tile(gfx, p + polar(a, 4 * size), 2.5f * size, 3 * size, a, steel);
    tile(gfx, p + polar(a + 1.57f, 2.5f * size), 13 * size, size, a, text);
}

void draw_salvage(Gfx &gfx, const Game &game, Vec origin)
{
    for (const auto &piece : game.salvage) {
        if (!visible(origin, piece.p, 15)) {
            continue;
        }
        const float turn = (game.elapsed * 1.4f + piece.p.x * 0.11f);
        const float size = 5.0f + std::min(piece.value, 4) * 1.2f;
        tile(gfx, piece.p, size * 2.2f, size * 2.2f, 0.78f, alpha(gold, 0.12f));
        tile(gfx, piece.p, size, size, turn, gold);
        tile(gfx, piece.p, size * 0.40f, size * 0.40f, turn, ink);
    }
}

void draw_enemy(Gfx &gfx, const Enemy &enemy, Paint variant)
{
    const auto &spec = enemy_specs[index(enemy.type)];
    const Vec p = enemy.p;
    const float r = spec.radius;
    const Color signal = enemy.type == EnemyType::Ram ? orange : red;
    if (enemy.entry > 0) {
        const float expansion = 1.12f + enemy.entry * 0.38f;
        ring(gfx, p, r * expansion, 1.7f, alpha(signal, 0.78f), 12, enemy.entry, 0.55f);
        tile(gfx, p, 5, 5, 0.78f, alpha(signal, 0.86f));
        return;
    }
    const float angle = std::atan2(enemy.direction.y, enemy.direction.x);
    constexpr std::array shell_colors{bone, orange, unit_color(0.75f, 0.82f, 0.34f), blue};
    const Color paint = enemy.flash > 0 ? text : shell_colors[index(variant)];
    const auto part = [&](float x, float y, float w, float h, Color color) {
        const Vec direction = enemy.direction;
        const Vec local{direction.x * x - direction.y * y, direction.y * x + direction.x * y};
        tile(gfx, p + local, w, h, angle, color);
    };
    if (enemy.windup > 0) {
        if (enemy.type == EnemyType::Boss && enemy.alternate) {
            ring(gfx, p, r + 17, 2, alpha(signal, 0.70f), 20, -enemy.windup, 0.48f);
        } else {
            for (int i = 0; i < 5; ++i) {
                const Vec start = p + enemy.charge * (r + 4 + i * 19);
                line(gfx, start, start + enemy.charge * 10, 2, alpha(signal, 0.70f));
            }
        }
        ring(gfx, p, r + 6 + enemy.windup * 7, 1.5f, alpha(signal, 0.86f), 14, enemy.windup, 0.61f);
    }
    tile(gfx, p + Vec{1, 4}, r * 1.95f, r * 1.8f, angle, ink);
    switch (enemy.type) {
    case EnemyType::Drone:
        if (variant == Paint::Foundry) {
            part(-3, -8, 17, 5, paint);
            part(-3, 8, 17, 5, paint);
        } else if (variant == Paint::Salvaged) {
            tile(gfx, p, 19, 19, angle + tau / 8, paint);
        } else if (variant == Paint::Patrol) {
            part(-5, 0, 10, 22, paint);
            part(4, 0, 18, 10, paint);
        } else {
            part(-1, -8, 13, 4, steel);
            part(-1, 8, 13, 4, steel);
        }
        part(-1, 0, 15, variant == Paint::Patrol ? 10 : 14, paint);
        part(2, 0, 5, 8, ink);
        part(4, 0, 3, 5, signal);
        break;
    case EnemyType::Ram:
        part(-1, 0, 23, 18, paint);
        part(-1, -8, 23, 5, steel);
        part(-1, 8, 23, 5, steel);
        if (variant == Paint::Foundry) {
            part(7, -10, 17, 5, paint);
            part(7, 10, 17, 5, paint);
        } else if (variant == Paint::Salvaged) {
            tile(gfx, p, 23, 23, angle + tau / 8, paint);
        } else if (variant == Paint::Patrol) {
            part(-5, 0, 11, 27, paint);
            part(5, 0, 20, 10, steel);
        }
        part(7, 0, 9, 13, enemy.rush > 0 ? text : orange);
        part(10, 0, 3, 7, ink);
        break;
    case EnemyType::Sentry:
        if (variant == Paint::Foundry) {
            part(0, -9, 23, 8, paint);
            part(0, 9, 23, 8, paint);
        } else if (variant == Paint::Salvaged) {
            ring(gfx, p, 15, 4, paint, 6, angle);
        } else {
            tile(gfx, p, 21, 21, angle + (variant == Paint::Patrol ? 0 : 0.78f), paint);
        }
        if (variant == Paint::Patrol) {
            part(9, -8, 13, 4, paint);
            part(9, 8, 13, 4, paint);
        }
        part(1, 0, 15, 13, steel);
        part(12, 0, 13, 6, ink);
        part(14, 0, 5, 4, signal);
        break;
    case EnemyType::Boss:
        part(-4, -21, 39, 12, steel);
        part(-4, 21, 39, 12, steel);
        for (const float side : {-20.0f, 20.0f}) {
            for (int i = -19; i <= 15; i += 6) {
                part(static_cast<float>(i), side, 3, 10, paint);
            }
        }
        part(-3, 0, 43, 35, paint);
        if (variant == Paint::Foundry) {
            part(16, -17, 26, 8, paint);
            part(16, 17, 26, 8, paint);
        } else if (variant == Paint::Salvaged) {
            ring(gfx, p, 29, 5, paint, 6, angle);
        } else if (variant == Paint::Patrol) {
            part(-12, 0, 22, 59, paint);
            part(6, 0, 18, 40, steel);
        }
        part(-7, 0, 27, 24, steel);
        part(17, 0, 19, 17, ink);
        part(25, 0, 7, 12, signal);
        tile(gfx, p, 20, 20, 0.78f, ink);
        tile(gfx, p, 12, 12, 0.78f, enemy.health <= enemy.max_health / 2 ? red : orange);
        part(-13, -12, 6, 3, gold);
        part(-13, 12, 6, 3, gold);
        break;
    }
}

void draw_supply(Gfx &gfx, const SupplyDrop &drop, float elapsed)
{
    const Color color = supply_colors[index(drop.type)];
    const float opacity = drop.life < 3 ? 0.68f + 0.30f * std::sin(elapsed * 15) : 1.0f;
    const Vec p = drop.p;
    tile(gfx, p, 35, 35, tau / 8, alpha(color, 0.16f * opacity));
    ring(gfx, p, 19, 2, alpha(color, opacity), 4, 0);
    switch (drop.type) {
    case Supply::Cannon:
        tile(gfx, p, 15, 5, -0.8f, color);
        tile(gfx, p + Vec{-4, 4}, 8, 8, -0.8f, color);
        break;
    case Supply::Shield:
        ring(gfx, p, 9, 2.4f, color, 6, tau / 12);
        break;
    case Supply::Ally:
        draw_cart(gfx, p, -tau / 8, 0.48f, opacity);
        break;
    case Supply::WideOrbit:
        for (const float side : {-1.0f, 1.0f}) {
            const Vec tip = p + Vec{10 * side, 0};
            const Color arrow = alpha(color, opacity);
            line(gfx, p + Vec{2 * side, 0}, tip, 2, arrow);
            line(gfx, tip, p + Vec{6 * side, -4}, 2, arrow);
            line(gfx, tip, p + Vec{6 * side, 4}, 2, arrow);
        }
        break;
    }
}

void draw_fight(const Game &game, Gfx &gfx, Vec origin)
{
    ensure_floor_cache(gfx);
    const float shake = game.shake * 14;
    const Vec shift = Vec{left, top} - origin + polar(game.elapsed * 123, shake);
    gfx.set_offset(shift.x, shift.y);
    if (floor_cache != nullptr) {
        gfx.draw_target(floor_cache.get(), left, top, right - left, bottom - top);
    } else {
        floor(gfx, origin);
    }
    draw_salvage(gfx, game, origin);
    if (game.supply && visible(origin, game.supply->p, 30)) {
        draw_supply(gfx, *game.supply, game.elapsed);
    }
    const bool ready = pulse_available(game) && game.pulse_cooldown <= 0;
    const int count = blade_count(game);
    const float orbit_scale = blade_radius_scale(game);
    ring(gfx, game.player, blade_radius(0) * orbit_scale, 1.4f, alpha(mint, ready ? 0.45f : 0.28f),
         24, game.blade_angle, 0.73f);
    if (count > 4) {
        ring(gfx, game.player, blade_radius(4) * orbit_scale, 1, alpha(gold, 0.29f), 28, -game.blade_angle, 0.52f);
    }
    for (const auto &enemy : game.enemies) {
        if (visible(origin, enemy.p, enemy.windup > 0 ? 120 : 50)) {
            draw_enemy(gfx, enemy, game.paint);
        }
    }
    for (const auto &bolt : game.bolts) {
        if (!visible(origin, bolt.p, 12)) {
            continue;
        }
        const float a = std::atan2(bolt.velocity.y, bolt.velocity.x);
        const Color bolt_color = bolt.kind == BoltKind::BossFan ? orange :
            bolt.kind == BoltKind::BossRing ? violet : red;
        tile(gfx, bolt.p, 16, 8, a, alpha(bolt_color, 0.31f));
        tile(gfx, bolt.p, 10, 4, a, bolt_color);
        tile(gfx, bolt.p + polar(a, 2), 4, 2, a, text);
    }
    if (game.pulse_effect > 0) {
        const float time = 1 - game.pulse_effect / pulse_duration;
        const float radius = 10 + (pulse_radius(game) - 10) * (1 - std::pow(1 - time, 3.2f));
        ring(gfx, game.pulse_origin, radius, 3.0f - time, alpha(mint, 0.78f * (1 - time)), 40);
        ring(gfx, game.pulse_origin, radius * 0.82f, 2, alpha(mint, 0.41f * (1 - time)),
             28, time * 0.6f, 0.68f);
    }
    for (int i = 0; i < count; ++i) {
        const Vec piece = blade_offset(i, game.blade_angle, orbit_scale);
        draw_blade(gfx, game.player + piece, std::atan2(piece.y, piece.x) + 0.9f, 1);
    }
    const float facing = std::atan2(game.facing.y, game.facing.x);
    const bool flicker = game.invulnerable > 0 && static_cast<int>(game.invulnerable * 20) % 2 == 0;
    draw_cart(gfx, game.player, facing, 1, flicker ? 0.58f : 1.0f);
    if (game.boosts[index(Supply::Shield)].life > 0) {
        ring(gfx, game.player, 24, 3, alpha(blue, 0.76f), 24, game.support_angle);
        ring(gfx, game.player, 29, 1.2f, alpha(blue, 0.50f), 12, -game.support_angle, 0.63f);
    }
    if (game.boosts[index(Supply::Ally)].life > 0) {
        const Vec ally = ally_position(game);
        ring(gfx, ally, 14, 1, alpha(mint, 0.58f), 12, game.support_angle, 0.5f);
        draw_cart(gfx, ally, facing, 0.64f, 1);
    }
    for (std::size_t i = 0; i < game.boosts.size(); ++i) {
        const auto &boost = game.boosts[i];
        if (boost.trace > 0) {
            line(gfx, boost.from, boost.to, 5, alpha(supply_colors[i], boost.trace * 5.8f));
            line(gfx, boost.from, boost.to, 1.5f, alpha(text, boost.trace * 6));
        }
    }
    for (const auto &spark : game.sparks) {
        if (!visible(origin, spark.p, 10)) {
            continue;
        }
        const float intensity = std::min(1.0f, spark.life / 0.30f);
        const float a = std::atan2(spark.velocity.y, spark.velocity.x);
        tile(gfx, spark.p, 3 + 5 * intensity, 1.7f, a, alpha(spark.blue ? mint : gold, intensity));
    }
    gfx.set_offset(0, 0);
}

void draw_hud(const Game &game, Gfx &gfx, const gizlet::Clock &clock, bool autoplay)
{
    gfx.rect(0, 0, width, top, ink);
    gfx.rect(0, top + view_height, width, height - top - view_height, ink);
    gfx.rect(0, top, left, view_height, ink);
    gfx.rect(left + view_width, top, width - left - view_width, view_height, ink);
    gfx.rect(16, 61, 608, 1, steel);
    gfx.rect(16, 437, 608, 1, steel);
    char label[96];
    for (std::size_t i = 0; i < game.condition.size(); ++i) {
        const auto part = static_cast<Part>(i);
        const float x = 18 + i * 69;
        const float ratio = condition_ratio(game, part);
        const bool impacted = game.damage_notice > 0 && game.damaged_part == part;
        const Color color = impacted || ratio <= 0.34f ? red : ratio < 1 ? gold : mint;
        const auto condition = static_cast<int>(std::ceil(game.condition[i]));
        std::snprintf(label, sizeof(label), "%s %d", part_names[i], condition);
        gfx.text(x, 8, 0.88f, impacted ? red : muted, label);
        if (part == Part::Weapon) {
            const int capacity = blade_capacity(game.scrap);
            for (int blade = 0; blade < max_blades; ++blade) {
                const Color empty = blade < capacity ? steel : panel;
                gfx.rect(x + blade * 7.25f, 39, 6, 8, blade < condition ? color : empty);
            }
        } else {
            gfx.rect(x, 39, 57, 8, steel);
            gfx.rect(x, 39, 57 * ratio, 8, color);
        }
    }
    const int time = static_cast<int>(game.elapsed);
    std::snprintf(label, sizeof(label), "%02d:%02d", time / 60, time % 60);
    gfx.text_centered(320, -1, 1.85f, text, label);
    const auto boss = std::ranges::find(game.enemies, EnemyType::Boss, &Enemy::type);
    if (boss != game.enemies.end()) {
        bar(gfx, 239, 45, 162, 6, boss->health / boss->max_health, red);
    } else {
        for (int i = 0; i < 5; ++i) {
            gfx.rect(274 + i * 19, 47, 16, 3, i < game.wave ? gold : steel);
        }
    }
    std::snprintf(label, sizeof(label), "第 %u 轮", game.round);
    gfx.text_centered(422, 7, 0.86f, gold, label);
    gfx.text_centered(422, 31, 0.77f, boss == game.enemies.end() ? muted : red,
                      boss == game.enemies.end() ? raid_names[index(game.raid)] : "废场督公");

    const bool pulse_enabled = pulse_available(game);
    const bool ready = game.pulse_cooldown <= 0;
    if (!pulse_enabled) {
        gfx.text_right(622, 7, 1, gold, "磁暴停用");
    } else if (ready) {
        gfx.text_right(622, 7, 1, mint, "A 磁暴就绪");
    } else {
        std::snprintf(label, sizeof(label), "A 磁暴 %.1f 秒", game.pulse_cooldown);
        gfx.text_right(622, 7, 1, muted, label);
    }
    gfx.rect(476, 39, 146, 9, steel);
    if (pulse_enabled) {
        gfx.rect(476, 39, 146 * std::clamp(1 - game.pulse_cooldown / pulse_period(game), 0.0f, 1.0f),
                 9, ready ? mint : alpha(mint, 0.60f));
    }

    std::snprintf(label, sizeof(label), "等级 %d", game.level);
    gfx.text(18, 440, 1, mint, label);
    gfx.rect(89, 450, 124, 10, steel);
    gfx.rect(89, 450, 124.0f * std::min(1.0f, static_cast<float>(game.credit) / next_level(game)),
             10, mint);
    std::snprintf(label, sizeof(label), "废铁 %d", game.scrap);
    gfx.text_centered(329, 440, 1, gold, label);
    if (autoplay) {
        gfx.text_right(551, 441, 0.86f, muted, "自动演示");
    } else {
        std::snprintf(label, sizeof(label), "得分 %d", game.score);
        gfx.text_right(551, 440, 1, muted, label);
    }
    std::snprintf(label, sizeof(label), "%.0f FPS", clock.fps());
    gfx.text_right(622, 443, 0.82f, muted, label);

    if (game.round_notice > 0 || (game.notice > 0 && game.wave > 0)) {
        constexpr std::array names{"拾荒机来袭", "敌群增援", "围堵加剧", "大举进攻", "废场督公"};
        const float visibility = std::min(1.0f, std::max(game.round_notice, game.notice) * 1.8f);
        std::string_view message;
        if (game.round_notice > 0) {
            std::snprintf(label, sizeof(label), "第 %u 轮   %s", game.round, raid_names[index(game.raid)]);
            message = label;
        } else {
            message = names[game.wave - 1];
        }
        gfx.rect(201, 82, 238, 29, alpha(ink, 0.89f * visibility));
        gfx.rect(201, 82, 3, 29, alpha(gold, visibility));
        text_centered_in_box(gfx, 201, 82, 238, 29, 1, alpha(gold, visibility), message);
    }
    float x = 34;
    for (std::size_t i = 0; i < game.boosts.size(); ++i) {
        const auto &boost = game.boosts[i];
        if (boost.life <= 0) {
            continue;
        }
        std::snprintf(label, sizeof(label), "%s %ds", supply_names[i], static_cast<int>(std::ceil(boost.life)));
        gfx.rect(x, 385, 102, 27, alpha(ink, 0.91f));
        text_left_in_box(gfx, x + 5, 385, 27, 0.87f, supply_colors[i], label);
        gfx.rect(x + 5, 407, 92 * (boost.life / supply_duration[i]), 2, supply_colors[i]);
        x += 108;
    }
}

void draw_choices(const Game &game, Gfx &gfx)
{
    gfx.rect(0, 0, width, height, alpha(ink, 0.76f));
    gfx.rect(104, 63, 432, 348, panel);
    gfx.rect(104, 63, 432, 3, mint);
    gfx.text_centered(320, 76, 1.85f, text, "磁车改装");
    for (int i = 0; i < game.choice_count; ++i) {
        const auto choice = game.choices[i];
        const auto &info = upgrades[index(choice)];
        const bool selected = game.selected == i;
        const float y = 136.0f + i * 76;
        gfx.rect(126, y, 388, 65, selected ? unit_color(0.12f, 0.23f, 0.23f) : ink);
        gfx.rect(126, y, 3, 65, selected ? mint : steel);
        const std::array lines{
            BoxTextLine{info.name, 1.18f, selected ? mint : text},
            BoxTextLine{info.description, 1.0f, muted},
        };
        stacked_text_in_box(gfx, 144, y, 65, 9.0f, lines);
        if (info.limit > 0) {
            for (int rank = 0; rank < info.limit; ++rank) {
                const bool applied = game.ranks[index(choice)] > rank;
                const bool next = game.ranks[index(choice)] == rank;
                gfx.rect(497 - (info.limit - rank) * 10, y + 15, 6, 6,
                         applied ? mint : next ? gold : steel);
            }
        }
    }
    gfx.text_centered(320, 377, 1, muted, "上下选择    A 确认");
}

void draw_title(const Game &game, Gfx &gfx)
{
    gfx.rect(16, 43, 608, 383, panel);
    gfx.rect(16, 43, 608, 3, steel);
    constexpr Vec hero{455, 232};
    for (int i = 0; i < 13; ++i) {
        const float y = 79 + i * 25.0f;
        line(gfx, {298, y}, {607, y}, 1, alpha(steel, 0.48f));
    }
    for (int i = 0; i < 13; ++i) {
        const float x = 305 + i * 25.0f;
        line(gfx, {x, 76}, {x, 384}, 1, alpha(steel, 0.48f));
    }
    ring(gfx, hero, 130, 1, alpha(mint, 0.28f), 40);
    ring(gfx, hero, 113, 2, alpha(mint, 0.55f), 36, 0.15f, 0.75f);
    ring(gfx, hero, 78, 2, alpha(gold, 0.39f), 34, -0.35f, 0.54f);
    for (int i = 0; i < 8; ++i) {
        const Vec offset = blade_offset(i, 0.26f) * 2.08f;
        const float angle = std::atan2(offset.y, offset.x);
        draw_blade(gfx, hero + offset, angle + 0.88f, 1.65f);
        line(gfx, hero + polar(angle, 125), hero + polar(angle, 134), 2, alpha(mint, 0.57f));
    }
    draw_cart(gfx, hero, -0.70f, 2.95f, 1);

    chevrons(gfx, 43, 72, 12, gold);
    gfx.text(40, 84, 2.75f, text, "废铁磁暴");
    gfx.text(45, 148, 1.05f, muted, "收废铁，改磁车，迎战督公。");
    constexpr std::array entries{"开始游戏", "操作说明", "设置", "关于", "退出游戏"};
    constexpr float row_height = 32.0f;
    constexpr float label_scale = 1.08f;
    constexpr float key_scale = 1.0f;
    for (std::size_t i = 0; i < entries.size(); ++i) {
        const float y = 182 + static_cast<float>(i) * 35;
        const bool selected = i == game.menu.selected();
        gfx.rect(44, y, 218, row_height, selected ? unit_color(0.13f, 0.26f, 0.26f) : ink);
        gfx.rect(44, y, 4, row_height, selected ? mint : steel);
        text_left_in_box(gfx, 61, y, row_height, label_scale, selected ? mint : muted, entries[i]);
        if (selected) {
            text_right_in_box(gfx, 248, y, row_height, key_scale, mint, "A");
        }
    }
    char label[48];
    std::snprintf(label, sizeof(label), "最高分 %d", game.best);
    gfx.text(45, 370, 1, gold, label);
    gfx.text(45, 438, 0.95f, muted, "上下选择    A 确认    B 退出");
    chevrons(gfx, 529, 409, 8, alpha(gold, 0.7f));
}

void draw_settings(const Game &game, Gfx &gfx)
{
    gfx.rect(0, 0, width, height, alpha(ink, 0.82f));
    gfx.rect(104, 84, 432, 312, panel);
    gfx.rect(104, 84, 432, 3, mint);
    gfx.text_centered(320, 100, 1.85f, text, "设置");
    constexpr std::array names{"背景音乐", "常规音效"};
    for (std::size_t i = 0; i < names.size(); ++i) {
        const bool selected = game.settings_selected == static_cast<int>(i);
        const int value = i == 0 ? game.settings.music : game.settings.sfx;
        const float y = 160.0f + static_cast<float>(i) * 88.0f;
        gfx.rect(126, y, 388, 72, selected ? unit_color(0.12f, 0.23f, 0.23f) : ink);
        gfx.rect(126, y, 3, 72, selected ? mint : steel);
        text_left_in_box(gfx, 144, y + 8, 28, 1.14f, selected ? mint : text, names[i]);
        char label[16];
        std::snprintf(label, sizeof(label), "%d%%", value);
        text_right_in_box(gfx, 496, y + 8, 28, 1.08f, selected ? mint : text, label);
        gfx.rect(144, y + 46, 352, 8, steel);
        gfx.rect(144, y + 46, 352.0f * static_cast<float>(value) / 100.0f, 8,
                 selected ? mint : alpha(mint, 0.62f));
        if (value > 0) {
            gfx.rect(144 + 352.0f * static_cast<float>(value) / 100.0f - 2, y + 42, 4, 16,
                     selected ? text : muted);
        }
    }
    gfx.text_centered(320, 356, 0.95f, muted, "上下选择   左右调节    A 或 B 返回");
}

void draw_about(Gfx &gfx)
{
    gfx.rect(0, 0, width, height, alpha(ink, 0.82f));
    gfx.rect(104, 84, 432, 312, panel);
    gfx.rect(104, 84, 432, 3, mint);
    gfx.text_centered(320, 98, 2.0f, text, "关于");
    char version[32];
    std::snprintf(version, sizeof(version), "v%s", SCRAP_STORM_VERSION);
    gfx.text_right(516, 102, 0.9f, muted, version);
    constexpr std::array lines{
        "驾驶磁铁小车在废车场旋转废铁刀片，",
        "拆解来袭机器人，拾取废铁改装车辆，",
        "每轮 3 分 30 秒迎战废场督公。",
    };
    for (std::size_t i = 0; i < lines.size(); ++i) {
        text_centered_in_box(gfx, 104, 148.0f + static_cast<float>(i) * 28.0f, 432, 28, 1.2f,
                             text, lines[i]);
    }
    gfx.rect(154, 252, 332, 1, steel);
    text_centered_in_box(gfx, 104, 264, 432, 30, 1.2f, muted, "GitHub");
    text_centered_in_box(gfx, 104, 302, 432, 30, 1.2f, mint,
                         "https://github.com/jark006/r36s-gizlet");
    gfx.text_centered(320, 354, 1.2f, muted, "A 或 B 返回");
}

void draw_menu(const Game &game, Gfx &gfx)
{
    static constexpr std::array help{
        std::string_view{"十字键或左摇杆移动，刀片自动攻击"},
        std::string_view{"靠近废铁会自动拾取，积攒后可改装"},
        std::string_view{"按 A 释放磁暴，推开敌人并清除弹丸"},
        std::string_view{"装备优先保护机体和武器的最后一点"},
        std::string_view{"靠近补给    Start 暂停    Start + Select 退出"},
    };
    const gizlet::MenuCopy copy{"废铁磁暴", "击败废场督公，迎战下一轮。", "磁车已报废", help};
    char summary[96];
    if (game.screen == GameScreen::Pause) {
        std::snprintf(summary, sizeof(summary), "第 %u 轮    等级 %d", game.round, game.level);
    } else {
        std::snprintf(summary, sizeof(summary), "第 %u 轮   得分 %d   最高分 %d",
                      game.round, game.score, game.best);
    }
    gizlet::draw_game_menu(gfx, game.screen, game.menu, copy, mint, summary);
}

} // namespace

void warm_render_cache(Gfx &gfx)
{
    ensure_floor_cache(gfx);
}

void free_render_cache()
{
    floor_cache.reset();
}

void render(const Game &game, Gfx &gfx, const gizlet::Clock &clock, bool autoplay)
{
    gfx.begin();
    gfx.clear(ink);
    if (game.screen == GameScreen::Title) {
        draw_title(game, gfx);
    } else {
        draw_fight(game, gfx, camera_origin(game.player));
        draw_hud(game, gfx, clock, autoplay);
    }
    if (game.screen == GameScreen::Play && game.choosing) {
        draw_choices(game, gfx);
    } else if (game.screen != GameScreen::Play &&
               (game.screen != GameScreen::Title || game.menu.dialog() != gizlet::MenuDialog::None)) {
        draw_menu(game, gfx);
    }
    if (game.settings_open) {
        draw_settings(game, gfx);
    }
    if (game.about_open) {
        draw_about(gfx);
    }
    gfx.end();
}

} // namespace scrap

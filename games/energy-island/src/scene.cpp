#include "scene.hpp"

#include "gizlet/color.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdio>
#include <numbers>
#include <string>

namespace energy_island
{
namespace
{
using gizlet::Vec3;
using gizlet::Vertex3d;
using Vertices = std::vector<Vertex3d>;
constexpr float kPi = std::numbers::pi_v<float>;
constexpr Color kInk{24, 49, 61, 255};
constexpr Color kPaper{244, 237, 221, 255};
constexpr Color kGold{241, 184, 79, 255};

void triangle(Vertices &vertices, Vec3 a, Vec3 b, Vec3 c, Color color)
{
    const Vec3 normal = gizlet::normalized(gizlet::cross(b - a, c - a));
    if (gizlet::length(normal) < 0.5f)
    {
        return;
    }
    for (const auto p : {a, b, c})
    {
        vertices.push_back({p.x, p.y, p.z, normal.x, normal.y, normal.z, color.r / 255.0f,
                            color.g / 255.0f, color.b / 255.0f});
    }
}

void quad(Vertices &vertices, Vec3 a, Vec3 b, Vec3 c, Vec3 d, Color color)
{
    triangle(vertices, a, b, c, color);
    triangle(vertices, a, c, d, color);
}

void box(Vertices &vertices, Vec3 p, Vec3 size, Color color, float yaw = 0)
{
    const auto point = [&](float x, float y, float z)
    {
        x *= size.x;
        y *= size.y;
        z *= size.z;
        return p + Vec3{x * std::cos(yaw) + z * std::sin(yaw), y,
                        -x * std::sin(yaw) + z * std::cos(yaw)};
    };
    constexpr float s = 0.5f;
    quad(vertices, point(-s, -s, s), point(s, -s, s), point(s, s, s), point(-s, s, s), color);
    quad(vertices, point(s, -s, -s), point(-s, -s, -s), point(-s, s, -s), point(s, s, -s), color);
    quad(vertices, point(s, -s, s), point(s, -s, -s), point(s, s, -s), point(s, s, s), color);
    quad(vertices, point(-s, -s, -s), point(-s, -s, s), point(-s, s, s), point(-s, s, -s), color);
    quad(vertices, point(-s, s, s), point(s, s, s), point(s, s, -s), point(-s, s, -s), color);
    quad(vertices, point(-s, -s, -s), point(s, -s, -s), point(s, -s, s), point(-s, -s, s), color);
}

void cone(Vertices &vertices, Vec3 p, float radius, float height, Color color, int sides = 7)
{
    for (int i = 0; i < sides; ++i)
    {
        const float a = 2 * kPi * static_cast<float>(i) / static_cast<float>(sides);
        const float b = 2 * kPi * static_cast<float>(i + 1) / static_cast<float>(sides);
        const Vec3 pa = p + Vec3{radius * std::cos(a), -height * 0.5f, radius * std::sin(a)};
        const Vec3 pb = p + Vec3{radius * std::cos(b), -height * 0.5f, radius * std::sin(b)};
        triangle(vertices, p + Vec3{0, height * 0.5f, 0}, pb, pa, color);
        triangle(vertices, p + Vec3{0, -height * 0.5f, 0}, pa, pb, color);
    }
}

Vertices make_stone()
{
    Vertices result;
    const std::array<Vec3, 4> rim{{{0.5f, 0, 0}, {0, 0, 0.5f}, {-0.5f, 0, 0}, {0, 0, -0.5f}}};
    for (int i = 0; i < 4; ++i)
    {
        triangle(result, {0, 0.5f, 0}, rim[(i + 1) % 4], rim[i], WHITE);
        triangle(result, {0, -0.5f, 0}, rim[i], rim[(i + 1) % 4], WHITE);
    }
    return result;
}

Vertices make_cylinder(bool ring)
{
    Vertices result;
    for (int i = 0; i < 16; ++i)
    {
        const float a = 2 * kPi * static_cast<float>(i) / 16;
        const float b = 2 * kPi * static_cast<float>(i + 1) / 16;
        const auto point = [](float angle, float radius, float y)
        { return Vec3{std::cos(angle) * radius, y, std::sin(angle) * radius}; };
        const float h = ring ? 0.08f : 0.5f;
        quad(result, point(a, 0.5f, -h), point(a, 0.5f, h), point(b, 0.5f, h), point(b, 0.5f, -h),
             WHITE);
        if (ring)
        {
            quad(result, point(a, 0.36f, h), point(a, 0.36f, -h), point(b, 0.36f, -h),
                 point(b, 0.36f, h), WHITE);
            quad(result, point(a, 0.5f, h), point(a, 0.36f, h), point(b, 0.36f, h),
                 point(b, 0.5f, h), WHITE);
            quad(result, point(a, 0.36f, -h), point(a, 0.5f, -h), point(b, 0.5f, -h),
                 point(b, 0.36f, -h), WHITE);
        }
        else
        {
            triangle(result, {0, h, 0}, point(b, 0.5f, h), point(a, 0.5f, h), WHITE);
            triangle(result, {0, -h, 0}, point(a, 0.5f, -h), point(b, 0.5f, -h), WHITE);
        }
    }
    return result;
}

float random_unit(std::uint32_t &seed)
{
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return static_cast<float>(seed & 0xffffu) / 65535.0f;
}

std::vector<std::string> wrap_text(gizlet::Gfx &gfx, std::string_view source, float width,
                                   float scale = 1)
{
    std::vector<std::string> result;
    std::string line;
    while (!source.empty())
    {
        const auto before = source;
        const auto cp = gizlet::next_codepoint(source);
        const auto bytes = before.substr(0, before.size() - source.size());
        if (cp == '\n')
        {
            result.push_back(line);
            line.clear();
        }
        else if (cp != '\r')
        {
            const std::string next = line + std::string{bytes};
            if (!line.empty() && gfx.text_width(scale, next) > width)
            {
                const auto space = line.find_last_of(" \t");
                const bool closing_punctuation =
                    cp == 0x3001 || cp == 0x3002 || cp == 0xff0c || cp == 0xff01 ||
                    cp == 0xff1f || cp == 0xff1a || cp == 0xff1b || cp == 0xff09 ||
                    cp == 0x300b || cp == 0x300d || cp == 0x201d;
                const bool word_boundary =
                    cp > 32 && cp < 127 && space != std::string::npos && space > 0 &&
                    std::all_of(line.begin() + static_cast<std::ptrdiff_t>(space + 1), line.end(),
                                [](unsigned char c) { return c > 32 && c < 127; });
                if (closing_punctuation && line.size() > 3)
                {
                    auto last = line.size() - 1;
                    while (last > 0 && (static_cast<unsigned char>(line[last]) & 0xc0) == 0x80)
                    {
                        --last;
                    }
                    result.push_back(line.substr(0, last));
                    line = line.substr(last) + std::string{bytes};
                }
                else if (word_boundary)
                {
                    result.push_back(line.substr(0, space));
                    line = line.substr(space + 1) + std::string{bytes};
                }
                else
                {
                    result.push_back(line);
                    line = cp == ' ' || cp == '\t' ? "" : std::string{bytes};
                }
            }
            else
            {
                line = next;
            }
        }
    }
    if (!line.empty() || result.empty())
    {
        result.push_back(line);
    }
    return result;
}

int revision(const Game &game)
{
    int result = game.state.shelter ? 64 : 0;
    result |= game.state.press ? 128 : 0;
    for (int i = 0; i < kPlaceCount; ++i)
    {
        result |= game.state.places[i].repaired ? 1 << i : 0;
    }
    return result;
}
} // namespace

bool Scene::init()
{
    if (!renderer_.init())
    {
        return false;
    }
    Vertices cube, conical, ocean;
    box(cube, {}, {1, 1, 1}, WHITE);
    cone(conical, {}, 0.5f, 1, WHITE);
    quad(ocean, {-500, 0.12f, 500}, {500, 0.12f, 500}, {500, 0.12f, -500}, {-500, 0.12f, -500},
         gizlet::rgb(0x267f8b));
    return renderer_.upload_mesh(cube, cube_) && renderer_.upload_mesh(conical, cone_) &&
           renderer_.upload_mesh(make_stone(), stone_) &&
           renderer_.upload_mesh(make_cylinder(false), cylinder_) &&
           renderer_.upload_mesh(make_cylinder(true), ring_) && renderer_.upload_mesh(ocean, sea_);
}

void Scene::prepare(const Game &game, int screen_width)
{
    target_width_ = std::clamp(screen_width, 320, 1280);
    target_height_ = std::max(240, target_width_ * 3 / 4);
    target_ = renderer_.create_target(target_width_, target_height_, true);
    rebuild_world(game);
}

void Scene::model(const gizlet::Mesh3d &mesh, Vec3 position, Vec3 size, Color color, float yaw,
                  float roll, float pitch)
{
    const auto transform = gizlet::Mat4::translation(position) * gizlet::Mat4::rotation_y(yaw) *
                           gizlet::Mat4::rotation_z(roll) * gizlet::Mat4::rotation_x(pitch) *
                           gizlet::Mat4::scale(size.x, size.y, size.z);
    renderer_.draw_mesh(mesh, transform, color);
}

void Scene::rebuild_world(const Game &game)
{
    Vertices vertices;
    vertices.reserve(100000);
    const auto point = [&](float x, float z) { return Vec3{x, game.ground_height(x, z), z}; };
    for (int x = -90; x < 90; x += 2)
    {
        for (int z = -68; z < 68; z += 2)
        {
            const float fx = static_cast<float>(x), fz = static_cast<float>(z);
            const float radial =
                std::sqrt((fx + 1) * (fx + 1) / (88 * 88) + (fz + 1) * (fz + 1) / (65 * 65));
            if (radial > 1.08f)
            {
                continue;
            }
            Color color = gizlet::rgb(0x6f9d70);
            const float patch = std::sin(fx * 0.12f) * std::sin(fz * 0.09f) * 0.5f + 0.5f;
            color = gizlet::mix(color, gizlet::rgb(0xa7be78), patch * 0.3f);
            if (radial > 0.78f)
            {
                color = gizlet::rgb(radial > 0.92f ? 0xe0c49f : 0xc49572);
            }
            else if (fz < -27)
            {
                color = gizlet::mix(gizlet::rgb(0xc49572), gizlet::rgb(0x97a083), patch * 0.4f);
            }
            else if (fx > 24 && fz > 8)
            {
                color = gizlet::rgb(0x698f85);
            }
            if (path_distance(fx + 1, fz + 1) < 2.3f)
            {
                color = gizlet::rgb(0xd2b28b);
            }
            quad(vertices, point(fx, fz + 2), point(fx + 2, fz + 2), point(fx + 2, fz),
                 point(fx, fz), color);
        }
    }
    std::uint32_t seed = 0x71deca23u;
    for (int i = 0; i < 420; ++i)
    {
        const float x = (random_unit(seed) * 2 - 1) * 82;
        const float z = (random_unit(seed) * 2 - 1) * 59;
        const float height = game.ground_height(x, z);
        if (!on_island(x, z) || height < 0.8f || path_distance(x, z) < 6)
        {
            continue;
        }
        const Vec3 position{x, height, z};
        bool blocked = false;
        for (const auto &place : places())
        {
            blocked |= distance_xz(position, place.position) < 9;
        }
        for (const auto &node : nodes())
        {
            blocked |= distance_xz(position, node.position) < 2.3f;
        }
        for (const auto &record : records())
        {
            blocked |= distance_xz(position, record.position) < 3;
        }
        if (blocked)
        {
            continue;
        }
        const float size = 0.8f + random_unit(seed) * 1.1f;
        if (i % 5 == 0)
        {
            box(vertices, position + Vec3{0, size * 0.4f, 0}, {size * 1.4f, size * 0.8f, size},
                gizlet::rgb(0xc49572), random_unit(seed) * kPi);
        }
        else
        {
            box(vertices, position + Vec3{0, size, 0}, {0.22f * size, 2 * size, 0.22f * size},
                gizlet::rgb(0x816849));
            cone(vertices, position + Vec3{0, size * 2, 0}, size, size * 2, gizlet::rgb(0x54846d));
            cone(vertices, position + Vec3{0, size * 2.8f, 0}, size * 0.7f, size * 1.7f,
                 gizlet::rgb(0x7fa378));
        }
    }
    // 预设营地模型不占住手动台的交互点与三种自举入口。
    for (int place_index : {0, 1})
    {
        Vec3 p = places()[place_index].position;
        p.y = game.ground_height(p.x, p.z);
        const Color wood = gizlet::rgb(0x9a714f);
        box(vertices, p + Vec3{2.1f, 0.75f, -1}, {1.5f, 0.18f, 0.8f}, wood);
        for (float x : {1.5f, 2.7f})
        {
            box(vertices, p + Vec3{x, 0.35f, -1}, {0.12f, 0.7f, 0.65f}, wood);
        }
        box(vertices, p + Vec3{-2.8f, 1.6f, -1.8f}, {0.12f, 3.2f, 0.12f}, wood);
        box(vertices, p + Vec3{-2.8f, 2.7f, -1.8f}, {1.1f, 0.32f, 0.15f}, gizlet::rgb(0x344e61));
        if (place_index == 1 || game.state.shelter)
        {
            box(vertices, p + Vec3{1.5f, 1.9f, 3.5f}, {3.3f, 0.16f, 2.7f}, gizlet::rgb(0x344e61));
            for (float dx : {0.1f, 2.9f})
            {
                box(vertices, p + Vec3{dx, 0.9f, 3.5f}, {0.12f, 1.8f, 2.4f}, wood);
            }
            box(vertices, p + Vec3{1.5f, 0.18f, 3.5f}, {2.3f, 0.18f, 1.6f}, gizlet::rgb(0xd2b28b));
        }
        if (place_index == 0 && game.state.press)
        {
            box(vertices, p + Vec3{3.7f, 1.1f, -1.0f}, {0.85f, 1.5f, 0.7f}, gizlet::rgb(0x344e61));
            box(vertices, p + Vec3{3.7f, 1.85f, -1.0f}, {1.1f, 0.18f, 0.9f}, gizlet::rgb(0xdeddd0));
        }
    }
    // 渡桥与低水步道的面与碰撞同时从永久修复事实取得。
    if (game.state.places[3].repaired)
    {
        for (float x = 14; x <= 27; x += 0.75f)
        {
            const float z = -33.0f;
            const float y = game.ground_height(x, z);
            box(vertices, {x, y + 0.03f, z}, {0.68f, 0.1f, 4.3f}, gizlet::rgb(0xc6a278));
            for (float side : {-2.0f, 2.0f})
            {
                box(vertices, {x, y + 0.65f, z + side}, {0.08f, 1.3f, 0.08f},
                    gizlet::rgb(0x344e61));
            }
        }
    }
    if (game.state.places[4].repaired)
    {
        for (float x = 6; x <= 22; x += 1.4f)
        {
            box(vertices, {x, game.ground_height(x, 31.5f) + 0.03f, 31.5f}, {1.3f, 0.12f, 4.8f},
                gizlet::rgb(0xe0c49f));
        }
    }
    // 苗圃的成熟树仍在，修复只恢复水渠与护理条件。
    Vec3 sun = places()[2].position;
    sun.y = game.ground_height(sun.x, sun.z);
    for (int row = 0; row < 3; ++row)
    {
        box(vertices, sun + Vec3{-3, 0.1f, 3.0f + row}, {5, 0.16f, 0.7f}, gizlet::rgb(0x916d50));
        if (game.state.places[2].repaired)
        {
            for (int plant = 0; plant < 6; ++plant)
            {
                cone(vertices, sun + Vec3{-5 + plant * 0.8f, 0.5f, 3.0f + row}, 0.23f, 0.7f,
                     gizlet::rgb(0xa7be78));
            }
        }
    }
    if (game.state.places[2].repaired)
    {
        box(vertices, sun + Vec3{-3, 0.18f, 6.1f}, {7, 0.06f, 0.4f}, gizlet::rgb(0x46a4a2));
    }
    std::uint64_t digest = 14695981039346656037ull;
    for (const auto &vertex : vertices)
    {
        const std::array values{vertex.x,  vertex.y, vertex.z, vertex.nx, vertex.ny,
                                vertex.nz, vertex.r, vertex.g, vertex.b};
        for (float value : values)
        {
            if (!std::isfinite(value))
            {
                std::fprintf(stderr, "能源岛：模型包含非有限顶点\n");
                return;
            }
            const auto bits = std::bit_cast<std::uint32_t>(value);
            for (int byte = 0; byte < 4; ++byte)
            {
                digest ^= (bits >> (byte * 8)) & 0xffu;
                digest *= 1099511628211ull;
            }
        }
        if (vertex.r < 0 || vertex.r > 1 || vertex.g < 0 || vertex.g > 1 || vertex.b < 0 ||
            vertex.b > 1)
        {
            std::fprintf(stderr, "能源岛：模型顶点色超出范围\n");
            return;
        }
    }
    if (!renderer_.upload_mesh(vertices, world_))
    {
        std::fprintf(stderr, "能源岛：模型上传失败\n");
        return;
    }
    triangles_ = static_cast<int>(vertices.size() / 3);
    world_digest_ = digest;
    world_revision_ = revision(game);
}

void Scene::draw_character(const Game &game)
{
    const auto p = game.state.player;
    const auto forward = game.facing_direction();
    const Vec3 right{-forward.z, 0, forward.x};
    const float facing = std::atan2(-forward.x, -forward.z);
    const float swing = std::sin(game.walk_phase) * 0.45f;
    const auto relative = [&](Vec3 q)
    {
        return p + right * q.x + Vec3{0, q.y, 0} - forward * q.z;
    };
    model(cylinder_, p + Vec3{0, 0.025f, 0}, {0.9f, 0.03f, 0.7f}, gizlet::rgb(0x5b705c));
    model(cube_, relative({0, 0.93f, 0}), {0.5f, 0.64f, 0.3f}, gizlet::rgb(0xd9904c), facing);
    model(stone_, relative({0, 1.46f, -0.01f}), {0.4f, 0.44f, 0.42f}, gizlet::rgb(0xe4c1a0),
          facing);
    model(cube_, relative({0, 1.56f, 0.025f}), {0.42f, 0.16f, 0.42f}, gizlet::rgb(0x344e61),
          facing);
    model(cube_, relative({0, 1.43f, -0.22f}), {0.08f, 0.10f, 0.07f}, gizlet::rgb(0xe4c1a0),
          facing);
    for (float side : {-1.0f, 1.0f})
    {
        model(cube_, relative({side * 0.09f, 1.50f, -0.215f}), {0.04f, 0.04f, 0.02f},
              gizlet::rgb(0x344e61), facing);
    }
    model(cube_, relative({0, 1.17f, -0.18f}), {0.35f, 0.11f, 0.07f}, gizlet::rgb(0x46a4a2),
          facing);
    model(cube_, relative({0.1f, 1.0f, -0.19f}), {0.09f, 0.32f, 0.06f}, gizlet::rgb(0x46a4a2),
          facing, 0.1f);
    model(cube_, relative({0, 0.98f, 0.25f}), {0.34f, 0.4f, 0.22f}, gizlet::rgb(0x715b48), facing);
    for (float side : {-1.0f, 1.0f})
    {
        model(cube_, relative({side * 0.15f, 0.36f, 0}), {0.18f, 0.55f, 0.19f},
              gizlet::rgb(0x344e61), facing, 0, side * swing);
        model(cube_, relative({side * 0.15f, 0.08f, -0.04f}), {0.21f, 0.16f, 0.32f},
              gizlet::rgb(0x4c4940), facing);
        const float arm = game.collect_progress > 0
                              ? -0.8f + std::sin(game.collect_progress * 13) * 0.3f
                              : -side * swing;
        model(cube_, relative({side * 0.35f, 0.94f, 0}), {0.16f, 0.5f, 0.17f},
              gizlet::rgb(0xd9904c), facing, side * 0.07f, arm);
        model(cube_, relative({side * 0.35f, 0.66f, -0.015f}), {0.15f, 0.13f, 0.16f},
              gizlet::rgb(0xdeddd0), facing);
    }
    const float rx = p.x - 1.0f, rz = p.z + 1.1f;
    const float ground = game.ground_height(rx, rz);
    const Vec3 robot{rx, ground > 0.2f ? ground : p.y, rz};
    model(stone_, robot + Vec3{0, 0.39f, 0}, {0.65f, 0.43f, 0.55f}, gizlet::rgb(0xdfded0), facing);
    model(cube_, robot + Vec3{-0.18f, 0.14f, 0}, {0.09f, 0.26f, 0.14f}, gizlet::rgb(0x344e61),
          facing, 0, swing);
    model(cube_, robot + Vec3{0.18f, 0.14f, 0}, {0.09f, 0.26f, 0.14f}, gizlet::rgb(0x344e61),
          facing, 0, -swing);
    model(stone_,
          robot +
              Vec3{std::sin(game.state.facing) * 0.22f, 0.4f, -std::cos(game.state.facing) * 0.22f},
          {0.16f, 0.17f, 0.07f}, gizlet::rgb(0x46a4a2), facing);
    model(ring_, robot + Vec3{0, 0.66f, 0}, {0.25f, 0.25f, 0.25f}, kGold, 0, kPi * 0.5f);
}

void Scene::draw_places(const Game &game)
{
    const auto active = game.active_boosts();
    const float time = game.state.game_seconds;
    for (int i = 0; i < kPlaceCount; ++i)
    {
        const auto &place = places()[i];
        if (distance_xz(place.position, game.state.player) > 85)
        {
            continue;
        }
        Vec3 p = place.position;
        p.y = game.ground_height(p.x, p.z);
        const bool repaired = game.state.places[i].repaired;
        const Color frame = gizlet::rgb(0x344e61), shell = gizlet::rgb(0xdfded0);
        model(ring_, p + Vec3{0, 0.06f, 0}, {1.5f, 1, 1.5f},
              game.state.places[i].discovered ? kGold : shell);
        if (i == 2)
        {
            for (int leaf = 0; leaf < 3; ++leaf)
            {
                const Vec3 q = p + Vec3{static_cast<float>(leaf - 1) * 2, 1.7f, -2.5f};
                model(cylinder_, q + Vec3{0, -0.7f, 0}, {0.18f, 1.4f, 0.18f}, frame);
                const float angle =
                    repaired ? 0.35f + std::sin(time * 0.3f + leaf) * 0.12f : -0.7f + leaf * 0.4f;
                model(cube_, q, {1.75f, 0.12f, 1.8f}, repaired ? shell : gizlet::rgb(0xa4a596), 0,
                      angle);
                model(stone_, q + Vec3{0, -0.1f, 0}, {0.32f, 0.32f, 0.32f},
                      repaired ? kGold : frame);
            }
        }
        else if (i == 3)
        {
            const Vec3 tower = p + Vec3{2.7f, 3, -1};
            model(cylinder_, tower, {0.5f, 6, 0.5f}, shell);
            const Vec3 hub = tower + Vec3{0, 2.4f, -0.4f};
            model(stone_, hub, {0.6f, 0.6f, 0.6f}, kGold);
            for (int blade = 0; blade < 3; ++blade)
            {
                const float angle = blade * 2 * kPi / 3 + (repaired ? time * 0.21f : 0.45f);
                const Vec3 q =
                    hub + Vec3{-std::sin(angle) * 1.25f, std::cos(angle) * 1.25f, -0.05f};
                model(cube_, q, {0.28f, 2.3f, 0.18f}, shell, 0, angle);
            }
            model(cube_, p + Vec3{-2, 0.15f, -1}, {2, 0.2f, 2.5f}, frame);
            model(ring_, p + Vec3{-2, 0.29f, -1}, {1.6f, 1, 1.6f}, active[2] ? kGold : shell);
        }
        else if (i == 4)
        {
            model(cube_, p + Vec3{2.2f, 1.3f, -1}, {0.35f, 2.6f, 0.35f}, shell);
            model(cube_, p + Vec3{-2.2f, 1.3f, -1}, {0.35f, 2.6f, 0.35f}, shell);
            model(cube_, p + Vec3{0, 2.6f, -1}, {4.8f, 0.28f, 0.5f}, frame);
            model(cube_, p + Vec3{0, repaired ? 1.9f : 1.0f, -1}, {4, 1.3f, 0.18f}, shell);
            model(ring_, p + Vec3{3, 1.6f, 0}, {1.7f, 1.7f, 1.7f}, kGold, 0, kPi * 0.5f,
                  repaired ? time * 0.15f : 0);
            for (int mark = 0; mark < 5; ++mark)
            {
                model(cube_, p + Vec3{-2.4f, 0.5f + mark * 0.35f, -0.7f}, {0.25f, 0.05f, 0.12f},
                      frame);
            }
        }
        else if (i == 5)
        {
            model(cylinder_, p + Vec3{2.5f, 4.0f, -2}, {0.65f, 8, 0.65f}, shell);
            model(stone_, p + Vec3{2.5f, 8, -2}, {1, 1.3f, 1}, repaired ? kGold : frame);
            model(ring_, p + Vec3{-1.3f, 1.8f, -2}, {3.3f, 3.3f, 3.3f}, shell, 0, kPi * 0.5f);
            for (int dot = 0; dot < 6; ++dot)
            {
                const float angle = dot * kPi / 3;
                const Vec3 q =
                    p + Vec3{-1.3f + std::sin(angle) * 1.4f, 1.8f + std::cos(angle) * 1.4f, -2.1f};
                model(stone_, q, {0.32f, 0.32f, 0.32f}, repaired ? kGold : gizlet::rgb(0x91aaa6));
            }
        }
        if (i >= 2 && i <= 4)
        {
            model(stone_, p + Vec3{0, 0.6f, 0}, {0.45f, 0.45f, 0.45f},
                  repaired ? kGold : gizlet::rgb(0x9aa998));
        }
    }
    for (std::size_t i = 0; i < records().size(); ++i)
    {
        Vec3 p = records()[i].position;
        if (distance_xz(p, game.state.player) > 35)
        {
            continue;
        }
        p.y = game.ground_height(p.x, p.z);
        const bool read = (game.state.read_records & (1u << i)) != 0;
        const Color record_color = read ? gizlet::rgb(0xc4cbb1) : kGold;
        if (i == 0)
        {
            model(cube_, p + Vec3{0, 0.2f, 0}, {0.85f, 0.35f, 0.65f}, gizlet::rgb(0x9a714f));
            model(cube_, p + Vec3{0, 0.4f, 0.25f}, {0.85f, 0.06f, 0.4f}, record_color, 0, 0, -0.6f);
            for (float x : {-0.22f, 0.0f, 0.22f})
            {
                model(stone_, p + Vec3{x, 0.4f, -0.1f}, {0.12f, 0.16f, 0.12f},
                      gizlet::rgb(0xa7be78));
            }
        }
        else if (i == 1)
        {
            model(cube_, p + Vec3{0, 1.0f, 0}, {0.1f, 2.0f, 0.1f}, gizlet::rgb(0x9a714f));
            model(cube_, p + Vec3{0.3f, 1.9f, 0}, {0.7f, 0.1f, 0.1f}, gizlet::rgb(0x9a714f));
            model(ring_, p + Vec3{0.5f, 1.6f, 0}, {0.5f, 0.5f, 0.5f}, record_color, 0, kPi * 0.5f);
            model(cylinder_, p + Vec3{0.5f, 1.2f, 0}, {0.12f, 0.65f, 0.12f}, record_color);
        }
        else if (i == 2)
        {
            model(cube_, p + Vec3{0, 0.75f, 0}, {0.55f, 1.5f, 0.22f}, gizlet::rgb(0xdfded0));
            for (int mark = 0; mark < 5; ++mark)
            {
                model(cube_, p + Vec3{0, 0.3f + mark * 0.23f, -0.13f}, {0.42f, 0.05f, 0.06f},
                      record_color);
            }
        }
        else
        {
            model(cube_, p + Vec3{0, 0.6f, 0}, {0.12f, 1.2f, 0.12f}, gizlet::rgb(0x9a714f));
            model(cube_, p + Vec3{-0.2f, 1.0f, 0}, {0.8f, 0.32f, 0.12f}, record_color);
            model(stone_, p + Vec3{-0.75f, 1.0f, 0}, {0.6f, 0.5f, 0.16f}, record_color);
        }
    }
    for (const auto &hazard : hazards())
    {
        if (distance_xz(hazard.position, game.state.player) > 40)
        {
            continue;
        }
        Vec3 p = hazard.position;
        p.y = game.ground_height(p.x, p.z) + 0.05f;
        const float cycle = std::fmod(time, 5.0f);
        const Color color = cycle >= 3 ? gizlet::rgb(0xd87458) : gizlet::rgb(0x887f6c);
        model(ring_, p, {hazard.radius * 2, 0.7f, hazard.radius * 2}, color);
        if (cycle >= 2)
        {
            for (int i = 0; i < 5; ++i)
            {
                const float angle = i * 2 * kPi / 5;
                model(stone_, p + Vec3{std::cos(angle) * 1.3f, 0.2f, std::sin(angle) * 1.3f},
                      {0.22f, 0.5f, 0.22f}, color);
            }
        }
    }
}

void Scene::draw_nodes(const Game &game)
{
    const auto active = game.active_boosts();
    for (std::size_t i = 0; i < nodes().size(); ++i)
    {
        const auto &node = nodes()[i];
        const float distance = distance_xz(node.position, game.state.player);
        if (distance > 35 || (i < game.state.node_progress.size() &&
                              game.state.node_progress[i] < 90 && !node.bootstrap))
        {
            continue;
        }
        Vec3 p = node.position;
        p.y = game.ground_height(p.x, p.z);
        const bool selected =
            game.target.kind == TargetKind::Node && game.target.index == static_cast<int>(i);
        if (selected || node.bootstrap)
        {
            model(ring_, p + Vec3{0, 0.03f, 0}, {1.2f, 0.5f, 1.2f},
                  selected ? kGold : gizlet::rgb(0xa7be78));
        }
        if (node.item == Item::Wood)
        {
            model(cylinder_, p + Vec3{0, 0.22f, 0}, {0.27f, 1.25f, 0.27f}, gizlet::rgb(0x936c47),
                  0.35f, kPi * 0.5f);
            model(cylinder_, p + Vec3{0.2f, 0.4f, 0.15f}, {0.23f, 1.05f, 0.23f},
                  gizlet::rgb(0xb59062), -0.3f, kPi * 0.5f);
        }
        else if (node.item == Item::Stone)
        {
            model(stone_, p + Vec3{-0.2f, 0.2f, 0}, {0.9f, 0.46f, 0.7f}, gizlet::rgb(0xb9bba7));
            model(stone_, p + Vec3{0.25f, 0.34f, 0.1f}, {0.65f, 0.7f, 0.6f}, gizlet::rgb(0xdeddd0));
        }
        else
        {
            const Color color =
                active[3] && node.region == Place::Tide ? kGold : gizlet::rgb(0x76c5bc);
            model(stone_, p + Vec3{0, 0.65f, 0}, {0.55f, 1.3f, 0.5f}, color, 0, 0.15f);
            model(stone_, p + Vec3{-0.3f, 0.35f, 0.1f}, {0.36f, 0.7f, 0.34f}, gizlet::rgb(0x46a4a2),
                  0, -0.35f);
        }
    }
}

void Scene::draw_map(const Game &game, gizlet::Gfx &gfx)
{
    const float cx = 220, cy = 258, scale = 1.45f;
    gfx.rect(34, 122, 356, 286, gizlet::rgba(38, 127, 139, 255));
    for (int i = 0; i < 64; ++i)
    {
        const float a = i * 2 * kPi / 64, b = (i + 1) * 2 * kPi / 64;
        gfx.line(cx + std::cos(a) * 88 * scale, cy + std::sin(a) * 65 * scale,
                 cx + std::cos(b) * 88 * scale, cy + std::sin(b) * 65 * scale, 3,
                 gizlet::rgb(0xc9b18b));
    }
    const auto position = [&](Vec3 p) { return Vector2{cx + p.x * scale, cy + p.z * scale}; };
    for (int i = 0; i < kPlaceCount; ++i)
    {
        if (i == 1)
        {
            continue;
        }
        const auto a = position(places()[1].position), b = position(places()[i].position);
        gfx.line(a.x, a.y, b.x, b.y, 2, gizlet::rgb(0x93b9a4));
    }
    for (int i = 0; i < kPlaceCount; ++i)
    {
        const auto p = position(places()[i].position);
        const auto &state = game.state.places[i];
        gfx.circle(p.x, p.y, i == game.selection ? 8 : 5, state.repaired ? kGold : kPaper);
        if (state.discovered)
        {
            const auto label = game.chinese ? places()[i].zh : places()[i].en;
            gfx.text(p.x + 8, p.y - 8, 0.9f, kPaper, label);
        }
    }
    const auto player = position(game.state.player);
    gfx.circle(player.x, player.y, 5, gizlet::rgb(0xd87458));
    gfx.line(player.x, player.y, player.x + std::sin(game.state.facing) * 12,
             player.y - std::cos(game.state.facing) * 12, 2, kPaper);
}

void Scene::draw_panel(Game &game, gizlet::Gfx &gfx, const gizlet::InputDevice &input)
{
    const auto lines = game.panel_lines();
    if (lines.empty())
    {
        return;
    }
    const bool title = game.panel == Panel::Title;
    gfx.rect(0, 0, 640, 480, gizlet::rgba(12, 33, 40, title ? 100 : 160));
    if (title)
    {
        gfx.text_centered(320, 54, 2.4f, kPaper, game.chinese ? "能源岛：回澜" : "ENERGY ISLAND",
                          gizlet::FontWeight::Bold);
        gfx.text_centered(320, 111, 1, kGold,
                          game.chinese ? "给每一处，留下自己的余量"
                                       : "A reserve of its own. A way home.");
    }
    else
    {
        gfx.rect(22, 58, 596, 376, gizlet::rgba(24, 49, 61, 246));
        gfx.rect(22, 58, 4, 376, kGold);
        gfx.text(42, 76, 1.35f, kGold, lines[0], gizlet::FontWeight::Bold);
    }
    const bool map = game.panel == Panel::Journal && game.tab == 0;
    if (map)
    {
        draw_map(game, gfx);
    }
    const int action_count = game.panel_action_count();
    float y = title ? 205 : 124;
    const float x = map ? 410 : title ? 215 : 46;
    const float width = map ? 185 : title ? 220 : 548;
    const float row_height = title ? 42 : map ? 44 : 28;
    const int visible_actions = map ? 6 : 8;
    const int first =
        action_count > visible_actions ? std::max(0, game.selection - visible_actions + 1) : 0;
    for (int i = first;
         i < action_count && i < first + visible_actions && i + 1 < static_cast<int>(lines.size());
         ++i)
    {
        const bool selected = i == game.selection;
        if (selected)
        {
            gfx.rect(x - 6, y - 3, width + 8, row_height - 1, gizlet::rgba(241, 184, 79, 42));
            gfx.rect(x - 6, y - 3, 3, row_height - 1, kGold);
        }
        const auto wrapped = wrap_text(gfx, lines[i + 1], width - 12, map ? 0.9f : 1.0f);
        gfx.text(x + 4, y, map ? 0.9f : 1.0f, selected ? kGold : kPaper, wrapped[0]);
        if (map && wrapped.size() > 1)
        {
            gfx.text(x + 4, y + 20, 0.9f, selected ? kGold : kPaper, wrapped[1]);
        }
        y += row_height;
    }
    if (!map && !title)
    {
        if (action_count > 0)
        {
            y += 7;
            gfx.line(x, y - 4, x + width, y - 4, 1, gizlet::rgba(165, 206, 202, 90));
        }
        std::vector<std::string> paragraphs;
        for (int i = action_count + 1; i < static_cast<int>(lines.size()); ++i)
        {
            for (const auto &line : wrap_text(gfx, lines[i], width))
            {
                paragraphs.push_back(line);
            }
        }
        const bool scrollable = action_count == 0;
        const int available = std::max(1, static_cast<int>((401 - y) / 26));
        const int start =
            scrollable ? std::clamp(game.text_scroll, 0,
                                    std::max(0, static_cast<int>(paragraphs.size()) - available))
                       : 0;
        if (scrollable)
        {
            game.text_scroll = start;
        }
        for (int i = start; i < static_cast<int>(paragraphs.size()) && y <= 400; ++i)
        {
            gfx.text(x, y, 1, kPaper, paragraphs[i]);
            y += paragraphs[i].empty() ? 9 : 26;
        }
        if (scrollable && static_cast<int>(paragraphs.size()) > available)
        {
            gfx.text_right(596, 407, 0.8f, kGold,
                           game.chinese ? "上下滚动阅读" : "Up/Down: scroll");
        }
    }
    const std::string hint = std::string{input.button_label(gizlet::Button::A)} +
                             (game.chinese ? " 确认   " : " Confirm   ") +
                             input.button_label(gizlet::Button::B) +
                             (game.chinese ? " 返回" : " Back");
    gfx.text_centered(320, 446, 0.94f, kPaper, hint);
    if (game.panel == Panel::Journal)
    {
        gfx.text(38, 104, 0.88f, gizlet::rgb(0xa5ceca),
                 game.chinese ? "L1/R1  地图 · 笔记 · 背包 · 能源"
                              : "L1/R1  Map · Notes · Pack · Energy");
    }
}

void Scene::draw(Game &game, gizlet::Gfx &gfx, const gizlet::InputDevice &input, int screen_width,
                 int screen_height, float fps, bool debug)
{
    const int width = std::clamp(screen_width, 320, 1280);
    const int height = std::max(240, width * 3 / 4);
    (void)screen_height;
    if (!target_ || width != target_width_ || height != target_height_)
    {
        target_ = renderer_.create_target(width, height, true);
        target_width_ = width;
        target_height_ = height;
    }
    if (world_revision_ != revision(game))
    {
        rebuild_world(game);
    }
    Vec3 shoulder = game.state.player + Vec3{0, 1.1f, 0};
    const float yaw = game.state.camera_yaw, pitch = game.state.camera_pitch;
    float distance = game.state.camera_distance;
    Vec3 eye;
    for (int attempt = 0; attempt < 8; ++attempt)
    {
        eye =
            shoulder + Vec3{std::sin(yaw) * std::cos(pitch) * distance, std::sin(pitch) * distance,
                            std::cos(yaw) * std::cos(pitch) * distance};
        if (eye.y >= game.ground_height(eye.x, eye.z) + 0.4f || distance < 2)
        {
            break;
        }
        distance *= 0.8f;
    }
    const auto camera =
        gizlet::Render3d::make_camera(gizlet::to_raylib(eye), gizlet::to_raylib(shoulder), 55);
    const bool title = game.panel == Panel::Title;
    const auto title_camera = gizlet::Render3d::make_camera({95, 75, 115}, {0, 5, 0}, 52);
    renderer_.begin_target(target_.get(), title ? title_camera : camera, {0.45f, 0.85f, 0.4f});
    renderer_.clear(gizlet::rgb(0xb5dad7));
    renderer_.set_fog(gizlet::rgb(0xa5ceca), title ? 100 : 42, title ? 260 : 105);
    renderer_.set_blend(gizlet::Blend::Opaque);
    renderer_.draw_mesh(sea_, gizlet::Mat4::identity());
    renderer_.draw_mesh(world_, gizlet::Mat4::identity());
    draw_places(game);
    draw_nodes(game);
    draw_character(game);
    if (game.repair_flash > 0)
    {
        Vertices sparkles;
        for (int i = 0; i < 24; ++i)
        {
            const float angle = i * 2 * kPi / 24;
            const float radius = (1.3f - game.repair_flash) * 2;
            const auto p =
                game.state.player +
                Vec3{std::sin(angle) * radius, 0.4f + game.repair_flash, std::cos(angle) * radius};
            triangle(sparkles, p + Vec3{0, 0.12f, 0}, p + Vec3{-0.07f, -0.05f, 0},
                     p + Vec3{0.07f, -0.05f, 0}, kGold);
        }
        renderer_.set_blend(gizlet::Blend::Additive);
        renderer_.draw_triangles(sparkles, gizlet::Mat4::identity(), WHITE, false);
    }
    renderer_.end();
    gfx.begin();
    gfx.clear(kInk);
    gfx.draw_target(target_.get(), 0, 0, 640, 480);
    gfx.letterbox(kInk);
    if (game.panel != Panel::Title)
    {
        gfx.rect(18, 16, 314, 64, gizlet::rgba(24, 49, 61, 212));
        const auto goal = wrap_text(gfx, game.objective(), 292);
        for (std::size_t i = 0; i < std::min<std::size_t>(goal.size(), 2); ++i)
        {
            gfx.text(28, 23 + static_cast<float>(i) * 24, 1, kPaper, goal[i]);
        }
        int repaired = 0;
        for (int i = 2; i <= 4; ++i)
        {
            repaired += game.state.places[i].repaired ? 1 : 0;
        }
        char summary[96];
        std::snprintf(summary, sizeof(summary),
                      game.chinese ? "修复 %d/3   余量 %d" : "Restored %d/3  Reserve %d", repaired,
                      game.energy_capacity());
        gfx.rect(402, 16, 220, 38, gizlet::rgba(24, 49, 61, 212));
        gfx.text(412, 24, 1, kGold, summary);
        gfx.rect(18, 387, 155, 54, gizlet::rgba(24, 49, 61, 200));
        gfx.text(27, 392, 0.82f, kPaper, game.chinese ? "体力   稳定度" : "Stamina   Stability");
        gfx.rect(28, 416, 60, 7, gizlet::rgb(0x476069));
        gfx.rect(28, 416, 60 * game.state.stamina / game.maximum_stamina(), 7, kGold);
        gfx.rect(102, 416, 60, 7, gizlet::rgb(0x476069));
        gfx.rect(102, 416, 60 * game.state.stability / 100, 7, gizlet::rgb(0xa7be78));
        if (game.panel == Panel::None)
        {
            const auto interaction = game.interaction_label();
            if (!interaction.empty())
            {
                gfx.rect(190, 392, 432, 45, gizlet::rgba(24, 49, 61, 224));
                const std::string text =
                    std::string{input.button_label(gizlet::Button::A)} + "  " + interaction;
                gfx.text(204, 400, 1, kGold, text);
                if (game.collect_progress > 0)
                {
                    const bool bootstrap = game.target.kind == TargetKind::Node &&
                                           game.target.index >= 0 &&
                                           nodes()[game.target.index].bootstrap;
                    gfx.rect(202, 428,
                             402 *
                                 std::min(1.0f, game.collect_progress / (bootstrap ? 3.0f : 0.8f)),
                             3, kGold);
                }
            }
            const std::string controls =
                std::string{input.button_label(gizlet::Button::B)} +
                (game.chinese ? " 疾行 · X 小跳 · SELECT 笔记 · START 暂停"
                              : " Sprint · X Hop · SELECT Journal · START Pause");
            if (game.state.hints)
            {
                gfx.text_centered(320, 451, 0.88f, kPaper, controls);
            }
        }
    }
    if (game.panel != Panel::None)
    {
        draw_panel(game, gfx, input);
    }
    if (!game.notice.empty() && game.notice_time > 0)
    {
        const auto message = wrap_text(gfx, game.notice, 450, 0.95f);
        const auto count = std::min<std::size_t>(message.size(), 3);
        const float top = 378 - static_cast<float>(count) * 24 - 16;
        gfx.rect(82, top, 476, static_cast<float>(count) * 24 + 16,
                 gizlet::rgba(24, 49, 61, 242));
        for (std::size_t i = 0; i < count; ++i)
        {
            gfx.text_centered(320, top + 8 + static_cast<float>(i) * 24, 0.95f, kGold, message[i]);
        }
    }
    if (debug)
    {
        char metrics[96];
        std::snprintf(metrics, sizeof(metrics), "%.1f FPS · %d calls · %d tris", fps,
                      renderer_.draw_calls(), triangles_);
        gfx.text(20, 83, 0.75f, kInk, metrics);
    }
    gfx.end();
}

int Scene::draw_calls() const
{
    return renderer_.draw_calls();
}

} // namespace energy_island

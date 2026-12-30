#include "world_geometry.hpp"

#include "gizlet/color.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <map>
#include <numbers>
#include <set>

namespace energy_island
{
namespace
{
using gizlet::Vec3;
using Vertices = std::vector<ModelVertex>;
constexpr float kPi = std::numbers::pi_v<float>;
constexpr std::uint32_t kSolid =
    kGeometryCamera | kGeometryCharacter | kGeometrySupport | kGeometryInteraction;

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

void beam(Vertices &vertices, Vec3 begin, Vec3 end, float width, Color color)
{
    const Vec3 forward = gizlet::normalized(end - begin);
    const Vec3 right = gizlet::normalized(gizlet::cross(forward, {0, 1, 0})) * (width * 0.5f);
    const Vec3 up = gizlet::normalized(gizlet::cross(right, forward)) * (width * 0.5f);
    quad(vertices, begin - right - up, end - right - up, end + right - up, begin + right - up,
         color);
    quad(vertices, begin + right + up, end + right + up, end - right + up, begin - right + up,
         color);
    quad(vertices, begin + right - up, end + right - up, end + right + up, begin + right + up,
         color);
    quad(vertices, begin - right + up, end - right + up, end - right - up, begin - right - up,
         color);
    quad(vertices, begin - right - up, begin + right - up, begin + right + up, begin - right + up,
         color);
    quad(vertices, end + right - up, end - right - up, end - right + up, end + right + up, color);
}

float random_unit(std::uint32_t &seed)
{
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return static_cast<float>(seed & 0xffffu) / 65535.0f;
}

struct Builder
{
    Vertices vertices;
    std::vector<WorldPart> parts;
    std::string prefix;
    std::uint32_t mask{};
    std::map<std::string, std::size_t> counts;

    void tag(std::string value, std::uint32_t semantic)
    {
        prefix = std::move(value);
        mask = semantic;
    }
    void record(std::size_t begin, bool closed)
    {
        parts.push_back({prefix + "_" + std::to_string(counts[prefix]++), begin / 3,
                         (vertices.size() - begin) / 3,
                         mask | (closed && (mask & kGeometryCharacter) ? kGeometryVolume : 0),
                         closed});
    }
    void quad(Vec3 a, Vec3 b, Vec3 c, Vec3 d, Color color)
    {
        const auto begin = vertices.size();
        energy_island::quad(vertices, a, b, c, d, color);
        record(begin, false);
    }
    void box(Vec3 p, Vec3 size, Color color, float yaw = 0)
    {
        const auto begin = vertices.size();
        energy_island::box(vertices, p, size, color, yaw);
        record(begin, true);
    }
    void cone(Vec3 p, float radius, float height, Color color, int sides = 7)
    {
        const auto begin = vertices.size();
        energy_island::cone(vertices, p, radius, height, color, sides);
        record(begin, true);
    }
    void beam(Vec3 begin, Vec3 end, float width, Color color)
    {
        const auto first = vertices.size();
        energy_island::beam(vertices, begin, end, width, color);
        record(first, true);
    }
};
} // namespace

int WorldGeometry::revision(const State &state)
{
    int result = state.shelter ? 64 : 0;
    result |= state.press ? 128 : 0;
    for (int i = 0; i < kPlaceCount; ++i)
    {
        result |= state.places[i].repaired ? 1 << i : 0;
    }
    return result;
}

bool WorldGeometry::build(const Game &game)
{
    Builder builder;
    auto &vertices = builder.vertices;
    vertices.reserve(100000);
    builder.tag("terrain",
                kGeometryCamera | kGeometryCharacter | kGeometrySupport | kGeometryInteraction);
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
            builder.quad(point(fx, fz + 2), point(fx + 2, fz + 2), point(fx + 2, fz), point(fx, fz),
                         color);
        }
    }
    const auto terrain_end = vertices.size();
    std::vector<WorldDecor> decor;
    builder.tag("decor", 0);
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
            const float yaw = random_unit(seed) * kPi;
            decor.push_back({position, size * 0.7f, yaw, true});
            builder.box(position + Vec3{0, size * 0.4f, 0}, {size * 1.4f, size * 0.8f, size},
                        gizlet::rgb(0xc49572), yaw);
        }
        else
        {
            decor.push_back({position, 0.65f + size * 0.3f, x + z, false});
            builder.box(position + Vec3{0, size, 0}, {0.22f * size, 2 * size, 0.22f * size},
                        gizlet::rgb(0x816849));
            builder.cone(position + Vec3{0, size * 2, 0}, size, size * 2, gizlet::rgb(0x54846d));
            builder.cone(position + Vec3{0, size * 2.8f, 0}, size * 0.7f, size * 1.7f,
                         gizlet::rgb(0x7fa378));
        }
    }
    const auto decor_end = vertices.size();
    builder.tag("evacuation_rope", kGeometryCamera);
    // 撤离蓝绳沿归家路标接到旧渡口，让工具与自举入口保持开放。
    const Vec3 home_direction = gizlet::normalized(places()[0].position - records()[3].position);
    const Vec3 rope_side{-home_direction.z * 1.4f, 0, home_direction.x * 1.4f};
    const Vec3 rope_begin = records()[3].position + rope_side;
    const Vec3 rope_end = places()[0].position + rope_side;
    const auto rope_point = [&](float fraction, float sag)
    {
        Vec3 p = rope_begin + (rope_end - rope_begin) * fraction;
        p.y = game.ground_height(p.x, p.z) + 0.72f - sag;
        return p;
    };
    for (int i = 0; i <= 6; ++i)
    {
        const float fraction = static_cast<float>(i) / 6;
        const Vec3 p = rope_point(fraction, 0);
        builder.box(p + Vec3{0, -0.32f, 0}, {0.09f, 0.8f, 0.09f}, gizlet::rgb(0x9a714f));
        if (i < 6)
        {
            const Vec3 middle = rope_point(fraction + 1.0f / 12, 0.13f);
            builder.beam(p, middle, 0.065f, gizlet::rgb(0x397eb6));
            builder.beam(middle, rope_point(fraction + 1.0f / 6, 0), 0.065f, gizlet::rgb(0x397eb6));
        }
    }
    // 预设营地模型不占住手动台的交互点与三种自举入口。
    for (int place_index : {0, 1})
    {
        Vec3 p = places()[place_index].position;
        p.y = game.ground_height(p.x, p.z);
        const std::string camp = "camp_" + std::to_string(place_index);
        builder.tag(camp + "_table", kSolid);
        const Color wood = gizlet::rgb(0x9a714f);
        builder.box(p + Vec3{2.1f, 0.75f, -1}, {1.5f, 0.18f, 0.8f}, wood);
        for (float x : {1.5f, 2.7f})
        {
            builder.box(p + Vec3{x, 0.35f, -1}, {0.12f, 0.7f, 0.65f}, wood);
        }
        builder.tag(camp + "_sign", kSolid);
        builder.box(p + Vec3{-2.8f, 1.6f, -1.8f}, {0.12f, 3.2f, 0.12f}, wood);
        builder.box(p + Vec3{-2.8f, 2.7f, -1.8f}, {1.1f, 0.32f, 0.15f}, gizlet::rgb(0x344e61));
        if (place_index == 1 || game.state.shelter)
        {
            builder.tag(camp + "_shelter_roof", kSolid);
            builder.box(p + Vec3{4.9f, 2.2f, 3.5f}, {3.3f, 0.16f, 2.7f}, gizlet::rgb(0x344e61));
            builder.tag(camp + "_shelter_pillar", kSolid);
            for (float dx : {3.5f, 6.3f})
            {
                builder.box(p + Vec3{dx, 1.05f, 3.5f}, {0.12f, 2.1f, 2.4f}, wood);
            }
            builder.tag(camp + "_shelter_platform", kSolid);
            builder.box(p + Vec3{4.9f, 0.18f, 3.5f}, {2.3f, 0.18f, 1.6f}, gizlet::rgb(0xd2b28b));
        }
        if (place_index == 0 && game.state.press)
        {
            builder.tag(camp + "_press", kSolid);
            builder.box(p + Vec3{3.7f, 1.1f, -1.0f}, {0.85f, 1.5f, 0.7f}, gizlet::rgb(0x344e61));
            builder.box(p + Vec3{3.7f, 1.85f, -1.0f}, {1.1f, 0.18f, 0.9f}, gizlet::rgb(0xdeddd0));
        }
    }
    // 渡桥与低水步道的面与碰撞同时从永久修复事实取得。
    if (game.state.places[3].repaired)
    {
        builder.tag("wind_bridge", kSolid);
        for (float x = 14; x <= 27; x += 0.75f)
        {
            const float z = -33.0f;
            const float y = game.ground_height(x, z);
            builder.box({x, y + 0.03f, z}, {0.68f, 0.1f, 4.3f}, gizlet::rgb(0xc6a278));
            for (float side : {-2.0f, 2.0f})
            {
                builder.box({x, y + 0.65f, z + side}, {0.08f, 1.3f, 0.08f}, gizlet::rgb(0x344e61));
            }
        }
    }
    if (game.state.places[4].repaired)
    {
        builder.tag("tide_walkway", kSolid);
        for (float x = 6; x <= 22; x += 1.4f)
        {
            builder.box({x, game.ground_height(x, 31.5f) + 0.03f, 31.5f}, {1.3f, 0.12f, 4.8f},
                        gizlet::rgb(0xe0c49f));
        }
    }
    // 苗圃的成熟树仍在，修复只恢复水渠与护理条件。
    Vec3 sun = places()[2].position;
    sun.y = game.ground_height(sun.x, sun.z);
    for (int row = 0; row < 3; ++row)
    {
        builder.tag("sun_bed_" + std::to_string(row), kSolid);
        builder.box(sun + Vec3{-3, 0.1f, 3.0f + row}, {5, 0.16f, 0.7f}, gizlet::rgb(0x916d50));
        if (game.state.places[2].repaired)
        {
            builder.tag("sun_plant_" + std::to_string(row), kGeometryCamera);
            for (int plant = 0; plant < 6; ++plant)
            {
                builder.cone(sun + Vec3{-5 + plant * 0.8f, 0.5f, 3.0f + row}, 0.23f, 0.7f,
                             gizlet::rgb(0xa7be78));
            }
        }
    }
    // 干渠的两岸始终存在，浅水由永久修复事实决定，停供不撤销本地灌溉。
    builder.tag("sun_channel", kSolid);
    builder.box(sun + Vec3{-3, -0.18f, 6.1f}, {7.2f, 0.66f, 0.75f}, gizlet::rgb(0x916d50));
    for (float side : {-0.3f, 0.3f})
    {
        builder.box(sun + Vec3{-3, 0.18f, 6.1f + side}, {7.2f, 0.24f, 0.16f},
                    gizlet::rgb(0xc4a47f));
    }
    if (game.state.places[2].repaired)
    {
        builder.tag("sun_water", kGeometryCamera);
        builder.box(sun + Vec3{-3, 0.18f, 6.1f}, {7, 0.06f, 0.4f}, gizlet::rgb(0x46a4a2));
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
                return false;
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
            return false;
        }
    }
    std::set<std::string> identities;
    std::size_t covered = 0;
    for (const auto &part : builder.parts)
    {
        if (!identities.insert(part.id).second || part.first_triangle != covered ||
            part.triangle_count == 0)
        {
            return false;
        }
        covered += part.triangle_count;
    }
    if (covered * 3 != vertices.size())
    {
        return false;
    }
    std::vector<CharacterTriangle> character_triangles;
    std::vector<SupportTriangle> support_triangles;
    for (const auto &part : builder.parts)
    {
        const std::size_t first = part.first_triangle * 3;
        const std::size_t end = first + part.triangle_count * 3;
        for (std::size_t i = first; i < end; i += 3)
        {
            const auto point = [&](std::size_t index)
            { return Vec3{vertices[index].x, vertices[index].y, vertices[index].z}; };
            const auto a = point(i), b = point(i + 1), c = point(i + 2);
            if ((part.semantic_mask & kGeometryVolume) != 0)
            {
                character_triangles.push_back({a, b, c, i / 3});
            }
            if ((part.semantic_mask & kGeometrySupport) != 0)
            {
                const auto normal = gizlet::cross(b - a, c - a);
                const float normal_length = gizlet::length(normal);
                if (normal_length > 0.000001f && normal.y / normal_length >= 0.7880108f)
                {
                    support_triangles.push_back({a, b, c});
                }
            }
        }
    }
    constexpr float kMinimumX = -90, kMinimumZ = -68, kCellSize = 2;
    constexpr int kColumns = 90, kRows = 68;
    std::vector<std::vector<std::size_t>> support_cells(kColumns * kRows);
    const auto cell_column = [](float value)
    {
        return std::clamp(static_cast<int>(std::floor((value - kMinimumX) / kCellSize)), 0,
                          kColumns - 1);
    };
    const auto cell_row = [](float value)
    {
        return std::clamp(static_cast<int>(std::floor((value - kMinimumZ) / kCellSize)), 0,
                          kRows - 1);
    };
    for (std::size_t index = 0; index < support_triangles.size(); ++index)
    {
        const auto &support = support_triangles[index];
        const float min_x = std::min({support.a.x, support.b.x, support.c.x});
        const float max_x = std::max({support.a.x, support.b.x, support.c.x});
        const float min_z = std::min({support.a.z, support.b.z, support.c.z});
        const float max_z = std::max({support.a.z, support.b.z, support.c.z});
        for (int row = cell_row(min_z); row <= cell_row(max_z); ++row)
        {
            for (int column = cell_column(min_x); column <= cell_column(max_x); ++column)
            {
                support_cells[static_cast<std::size_t>(row * kColumns + column)].push_back(index);
            }
        }
    }
    CharacterGeometry character_geometry;
    if (!character_geometry.build(std::move(character_triangles)))
    {
        return false;
    }
    Vertices near_vertices(vertices.begin(),
                           vertices.begin() + static_cast<std::ptrdiff_t>(terrain_end));
    near_vertices.insert(near_vertices.end(),
                         vertices.begin() + static_cast<std::ptrdiff_t>(decor_end), vertices.end());
    vertices_ = std::move(vertices);
    near_vertices_ = std::move(near_vertices);
    parts_ = std::move(builder.parts);
    decor_ = std::move(decor);
    character_geometry_ = std::move(character_geometry);
    support_triangles_ = std::move(support_triangles);
    support_cells_ = std::move(support_cells);
    digest_ = digest;
    terrain_end_ = terrain_end;
    decor_end_ = decor_end;
    revision_ = revision(game.state);
    return true;
}

} // namespace energy_island

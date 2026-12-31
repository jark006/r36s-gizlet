#include "world_geometry.hpp"
#include "performance.hpp"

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
    return build_base(game, true);
}

bool WorldGeometry::build_with_models(const Game &game,
                                     const std::array<const ModelGeometry *, 5> &models)
{
    OperationProfile profile{"combined_world"};
    WorldGeometry next;
    // 中间世界仅在局部使用；附加模型后才建立最终查询树并交付。
    if (!next.build_base(game, false))
    {
        return false;
    }
    profile.step("base_geometry");
    if (!next.attach_models(game, models))
    {
        return false;
    }
    profile.step("models_and_queries");
    *this = std::move(next);
    profile.step("publish_world");
    profile.finish(-1, revision_);
    return true;
}

bool WorldGeometry::build_base(const Game &game, bool finalize_queries)
{
    OperationProfile profile{"world_base"};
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
    profile.step("terrain_vertices");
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
    profile.step("decor_vertices");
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
    profile.step("facilities_vertices");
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
    profile.step("vertex_validation");
    std::vector<CharacterTriangle> character_triangles;
    std::vector<CharacterVolume> character_volumes;
    std::vector<CharacterTriangle> shoulder_triangles;
    std::vector<CharacterVolume> shoulder_volumes;
    std::vector<SupportTriangle> support_triangles;
    std::vector<CharacterTriangle> interaction_triangles;
    std::vector<InteractionIdentity> interaction_identities;
    std::array<InteractionMount, kPlaceCount> mounts{};
    for (const auto &part : builder.parts)
    {
        const auto character_begin = character_triangles.size();
        const auto shoulder_begin = shoulder_triangles.size();
        const std::size_t first = part.first_triangle * 3;
        const std::size_t end = first + part.triangle_count * 3;
        for (std::size_t i = first; i < end; i += 3)
        {
            const auto point = [&](std::size_t index)
            { return Vec3{vertices[index].x, vertices[index].y, vertices[index].z}; };
            const auto a = point(i), b = point(i + 1), c = point(i + 2);
            if ((part.semantic_mask & kGeometryCamera) != 0)
            {
                shoulder_triangles.push_back({a, b, c, i / 3});
            }
            if ((part.semantic_mask & kGeometryInteraction) != 0)
            {
                interaction_triangles.push_back({a, b, c, i / 3});
                interaction_identities.push_back({i / 3, part.first_triangle + 1});
                const auto normal = gizlet::normalized(gizlet::cross(b - a, c - a));
                for (int place : {0, 1})
                {
                    if (!mounts[place].valid &&
                        part.id == "camp_" + std::to_string(place) + "_table_0" &&
                        normal.y > 0.999f)
                    {
                        mounts[place] = {true, (a + b + c) * (1.0f / 3), part.first_triangle + 1,
                                         part.id};
                    }
                }
            }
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
                    support_triangles.push_back({a, b, c,
                                                 (part.semantic_mask & kGeometryVolume) != 0});
                }
            }
        }
        if ((part.semantic_mask & kGeometryVolume) != 0 && part.closed)
        {
            character_volumes.push_back(
                {character_begin, character_triangles.size() - character_begin, {}, {}});
        }
        if ((part.semantic_mask & kGeometryCamera) != 0 && part.closed)
        {
            shoulder_volumes.push_back(
                {shoulder_begin, shoulder_triangles.size() - shoulder_begin, {}, {}});
        }
    }
    profile.step("triangle_classification");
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
    profile.step("support_index");
    CharacterGeometry character_geometry;
    CharacterGeometry shoulder_geometry;
    CharacterGeometry interaction_geometry;
    CameraGeometry interaction_rays;
    if (finalize_queries)
    {
        if (!character_geometry.build(character_triangles, character_volumes) ||
            !shoulder_geometry.build(shoulder_triangles, shoulder_volumes) ||
            !interaction_geometry.build(interaction_triangles))
        {
            return false;
        }
        std::vector<CameraTriangle> interaction_ray_triangles;
        interaction_ray_triangles.reserve(interaction_triangles.size());
        for (const auto &triangle : interaction_triangles)
        {
            interaction_ray_triangles.push_back({triangle.a, triangle.b, triangle.c});
        }
        if (!interaction_rays.build(std::move(interaction_ray_triangles)))
        {
            return false;
        }
    }
    profile.step(finalize_queries ? "query_trees" : "query_trees_skipped");
    Vertices near_vertices(vertices.begin(),
                           vertices.begin() + static_cast<std::ptrdiff_t>(terrain_end));
    near_vertices.insert(near_vertices.end(),
                         vertices.begin() + static_cast<std::ptrdiff_t>(decor_end), vertices.end());
    vertices_ = std::move(vertices);
    near_vertices_ = std::move(near_vertices);
    parts_ = std::move(builder.parts);
    decor_ = std::move(decor);
    character_geometry_ = std::move(character_geometry);
    character_triangles_ = std::move(character_triangles);
    character_volumes_ = std::move(character_volumes);
    shoulder_geometry_ = std::move(shoulder_geometry);
    shoulder_base_triangles_ = std::move(shoulder_triangles);
    shoulder_base_volumes_ = std::move(shoulder_volumes);
    interaction_base_triangles_ = std::move(interaction_triangles);
    interaction_geometry_ = std::move(interaction_geometry);
    interaction_rays_ = std::move(interaction_rays);
    interaction_identities_ = interaction_identities;
    interaction_base_identities_ = std::move(interaction_identities);
    interaction_mounts_ = std::move(mounts);
    moving_interactions_.clear();
    moving_components_.clear();
    moving_shoulder_components_.clear();
    model_sources_ = {};
    models_attached_ = false;
    support_triangles_ = std::move(support_triangles);
    support_cells_ = std::move(support_cells);
    digest_ = digest;
    terrain_end_ = terrain_end;
    decor_end_ = decor_end;
    revision_ = revision(game.state);
    profile.step("publish_base");
    profile.finish(-1, revision_);
    return true;
}

bool WorldGeometry::attach_models(const Game &game,
                                  const std::array<const ModelGeometry *, 5> &models)
{
    OperationProfile profile{"world_models"};
    auto triangles = character_triangles_;
    auto volumes = character_volumes_;
    auto shoulder_triangles = shoulder_base_triangles_;
    auto shoulder_volumes = shoulder_base_volumes_;
    std::vector<MovingComponent> moving;
    std::vector<MovingComponent> moving_shoulder;
    auto interaction_triangles = interaction_base_triangles_;
    auto interaction_identities = interaction_base_identities_;
    std::vector<MovingInteraction> moving_interactions;
    auto mounts = interaction_mounts_;
    for (int place = 2; place < kPlaceCount; ++place)
    {
        mounts[place] = {};
    }
    // 固定检修原件来自Bob侧车，不把设施中心或活动转件当作挂点。
    constexpr std::array<const char *, kPlaceCount> kMountNames{
        "core__bench_top", "core__bench_top", "core__instrument_dial",
        "core__service_face", "core__pump_gauge_face", "core__service_handle"};
    for (int place = 0; place < kPlaceCount; ++place)
    {
        const auto *model = models[place < 2 ? 0 : place - 1];
        if (model == nullptr)
        {
            continue;
        }
        if (model->components().size() >= 1000000)
        {
            return false;
        }
        for (const auto &component : model->components())
        {
            if ((component.semantic_mask & kGeometryCamera) == 0)
            {
                continue;
            }
            const auto &part = model->parts()[component.group];
            const bool dynamic = part.name == "rotor" || part.name == "gate";
            std::vector<CharacterTriangle> local;
            const auto matrix = facility_part_transform(game, place, part.name);
            const std::size_t first = shoulder_triangles.size();
            for (const auto index : component.triangle_indices)
            {
                const auto point = [&](std::size_t corner)
                {
                    const auto &v = part.vertices[static_cast<std::size_t>(index) * 3 + corner];
                    const Vec3 p{v.x, v.y, v.z};
                    return dynamic ? p : transformed_point(matrix, p);
                };
                const std::size_t id = 1000000 + static_cast<std::size_t>(place) * 6400000 +
                                       component.group * 200000 + index;
                (dynamic ? local : shoulder_triangles).push_back({point(0), point(1), point(2), id});
            }
            if (dynamic)
            {
                MovingComponent obstacle;
                obstacle.place = place;
                obstacle.part = part.name;
                if (!local.empty())
                {
                    obstacle.minimum = obstacle.maximum = local[0].a;
                    for (const auto &triangle : local)
                    {
                        for (const auto point : {triangle.a, triangle.b, triangle.c})
                        {
                            obstacle.minimum = character_detail::vec3(character_detail::minimum(
                                character_detail::vector(obstacle.minimum),
                                character_detail::vector(point)));
                            obstacle.maximum = character_detail::vec3(character_detail::maximum(
                                character_detail::vector(obstacle.maximum),
                                character_detail::vector(point)));
                        }
                    }
                    obstacle.bounded = true;
                    const auto [center, radius] = motion_bounds(game, obstacle);
                    obstacle.motion_center = center;
                    obstacle.motion_radius = radius;
                    obstacle.motion_bounds_ready = true;
                }
                std::vector<CharacterVolume> closed;
                if (component.closed)
                {
                    closed.push_back({0, local.size(), {}, {}});
                }
                if (!obstacle.geometry.build(std::move(local), std::move(closed)))
                {
                    return false;
                }
                moving_shoulder.push_back(std::move(obstacle));
            }
            else if (component.closed)
            {
                shoulder_volumes.push_back({first, shoulder_triangles.size() - first, {}, {}});
            }
        }
        for (std::size_t ordinal = 0; ordinal < model->components().size(); ++ordinal)
        {
            const auto &component = model->components()[ordinal];
            if ((component.semantic_mask & kGeometryInteraction) == 0)
            {
                continue;
            }
            const auto &part = model->parts()[component.group];
            const bool dynamic = part.name == "rotor" || part.name == "gate";
            const auto matrix = facility_part_transform(game, place, part.name);
            // 全组件列表顺序区分同一节点的primitive／闭合分量，也可完整表示于Wasm32。
            const std::size_t component_id = 10000000 + static_cast<std::size_t>(place) * 1000000 +
                                            ordinal;
            std::vector<CharacterTriangle> local;
            float best_alignment = -2, best_area = -1;
            for (const auto index : component.triangle_indices)
            {
                const auto local_point = [&](std::size_t corner)
                {
                    const auto &v = part.vertices[static_cast<std::size_t>(index) * 3 + corner];
                    return Vec3{v.x, v.y, v.z};
                };
                const auto a = local_point(0), b = local_point(1), c = local_point(2);
                const std::size_t id = 1000000 + static_cast<std::size_t>(place) * 6400000 +
                                       component.group * 200000 + index;
                if (dynamic)
                {
                    local.push_back({a, b, c, id});
                }
                else
                {
                    interaction_triangles.push_back({transformed_point(matrix, a),
                                                     transformed_point(matrix, b),
                                                     transformed_point(matrix, c), id});
                    interaction_identities.push_back({id, component_id});
                }
                if (!dynamic && place >= 2 && component.node_name == kMountNames[place])
                {
                    Vec3 normal{};
                    for (std::size_t corner = 0; corner < 3; ++corner)
                    {
                        const auto &v = part.vertices[static_cast<std::size_t>(index) * 3 + corner];
                        normal += Vec3{v.nx, v.ny, v.nz};
                    }
                    const Vec3 desired = place < 2 ? Vec3{0, 1, 0} : Vec3{0, 0, -1};
                    const float alignment = gizlet::dot(gizlet::normalized(normal), desired);
                    const float area = gizlet::length(gizlet::cross(b - a, c - a));
                    if (alignment > best_alignment + 0.0001f ||
                        (std::abs(alignment - best_alignment) <= 0.0001f && area > best_area))
                    {
                        best_alignment = alignment;
                        best_area = area;
                        mounts[place] = {true, transformed_point(matrix, (a + b + c) * (1.0f / 3)),
                                         component_id, component.node_name};
                    }
                }
            }
            if (dynamic)
            {
                MovingInteraction obstacle;
                obstacle.place = place;
                obstacle.part = part.name;
                std::vector<CameraTriangle> ray_triangles;
                ray_triangles.reserve(local.size());
                for (const auto &triangle : local)
                {
                    ray_triangles.push_back({triangle.a, triangle.b, triangle.c});
                }
                if (!obstacle.rays.build(std::move(ray_triangles)))
                {
                    return false;
                }
                if (!obstacle.geometry.build(std::move(local)))
                {
                    return false;
                }
                moving_interactions.push_back(std::move(obstacle));
            }
        }
        for (const auto &component : model->components())
        {
            if ((component.semantic_mask & kGeometryCharacter) == 0)
            {
                continue;
            }
            const auto &part = model->parts()[component.group];
            const bool dynamic = part.name == "rotor" || part.name == "gate";
            std::vector<CharacterTriangle> local;
            const auto matrix = facility_part_transform(game, place, part.name);
            const std::size_t first = triangles.size();
            for (const auto index : component.triangle_indices)
            {
                const auto point = [&](std::size_t corner)
                {
                    const auto &v = part.vertices[static_cast<std::size_t>(index) * 3 + corner];
                    const Vec3 p{v.x, v.y, v.z};
                    return dynamic ? p : transformed_point(matrix, p);
                };
                // 身份绑定模型原三角及地点；动态分件还由组件下标区分。
                const std::size_t id = 1000000 + static_cast<std::size_t>(place) * 6400000 +
                                       component.group * 200000 + index;
                (dynamic ? local : triangles).push_back({point(0), point(1), point(2), id});
            }
            if (dynamic)
            {
                MovingComponent obstacle;
                obstacle.place = place;
                obstacle.part = part.name;
                if (!local.empty())
                {
                    obstacle.minimum = obstacle.maximum = local[0].a;
                    for (const auto &triangle : local)
                    {
                        for (const auto point : {triangle.a, triangle.b, triangle.c})
                        {
                            obstacle.minimum = character_detail::vec3(character_detail::minimum(
                                character_detail::vector(obstacle.minimum),
                                character_detail::vector(point)));
                            obstacle.maximum = character_detail::vec3(character_detail::maximum(
                                character_detail::vector(obstacle.maximum),
                                character_detail::vector(point)));
                        }
                    }
                    obstacle.bounded = true;
                    const auto [center, radius] = motion_bounds(game, obstacle);
                    obstacle.motion_center = center;
                    obstacle.motion_radius = radius;
                    obstacle.motion_bounds_ready = true;
                }
                std::vector<CharacterVolume> closed;
                if (component.closed)
                {
                    closed.push_back({0, local.size(), {}, {}});
                }
                if (!obstacle.geometry.build(std::move(local), std::move(closed)))
                {
                    return false;
                }
                moving.push_back(std::move(obstacle));
            }
            else if (component.closed)
            {
                volumes.push_back({first, triangles.size() - first, {}, {}});
            }
        }
    }
    profile.step("model_geometry_and_dynamic_trees");
    CharacterGeometry geometry;
    CharacterGeometry shoulder_geometry;
    if (!geometry.build(std::move(triangles), std::move(volumes)) ||
        !shoulder_geometry.build(std::move(shoulder_triangles), std::move(shoulder_volumes)))
    {
        return false;
    }
    CharacterGeometry interaction_geometry;
    std::vector<CameraTriangle> ray_triangles;
    ray_triangles.reserve(interaction_triangles.size());
    for (const auto &triangle : interaction_triangles)
    {
        ray_triangles.push_back({triangle.a, triangle.b, triangle.c});
    }
    CameraGeometry interaction_rays;
    if (!interaction_rays.build(std::move(ray_triangles)) ||
        !interaction_geometry.build(std::move(interaction_triangles)))
    {
        return false;
    }
    profile.step("final_query_trees");
    std::sort(interaction_identities.begin(), interaction_identities.end(),
              [](const auto &a, const auto &b) { return a.triangle < b.triangle; });
    character_geometry_ = std::move(geometry);
    shoulder_geometry_ = std::move(shoulder_geometry);
    moving_components_ = std::move(moving);
    moving_shoulder_components_ = std::move(moving_shoulder);
    interaction_geometry_ = std::move(interaction_geometry);
    interaction_rays_ = std::move(interaction_rays);
    interaction_identities_ = std::move(interaction_identities);
    moving_interactions_ = std::move(moving_interactions);
    interaction_mounts_ = std::move(mounts);
    model_sources_ = models;
    models_attached_ = true;
    profile.step("publish_models");
    profile.finish(-1, revision_);
    return true;
}

bool WorldGeometry::build_candidate(const Game &game, WorldGeometry &candidate) const
{
    OperationProfile profile{"transaction_world"};
    WorldGeometry next;
    if (models_attached_)
    {
        if (!next.build_with_models(game, model_sources_))
        {
            return false;
        }
        profile.step("cpu_world_and_models");
    }
    else
    {
        if (!next.build(game))
        {
            return false;
        }
        profile.step("cpu_world_build");
    }
    // 完整CPU几何就绪后一次交付；失败保留原世界和调用方已有候选。
    candidate = std::move(next);
    profile.step("publish_candidate");
    profile.finish(-1, candidate.revision());
    return true;
}

std::pair<Vec3, double> WorldGeometry::motion_bounds(const Game &game,
                                                    const MovingComponent &component)
{
    Vec3 center{};
    double reach = 0;
    if (component.part == "gate")
    {
        center = (component.minimum + component.maximum) * 0.5f + Vec3{0, 0.5f, 0};
        const auto extent = character_detail::vector(component.maximum) -
                            character_detail::vector(component.minimum);
        reach = std::sqrt(character_detail::dot(extent, extent)) * 0.5 + 0.5;
    }
    else
    {
        center = component.place == 3   ? Vec3{0, 4.6f, -0.25f}
                 : component.place == 2 ? Vec3{0, 2.1f, 1.1f}
                                        : Vec3{0, 3, 0};
        for (const float x : {component.minimum.x, component.maximum.x})
        {
            for (const float y : {component.minimum.y, component.maximum.y})
            {
                for (const float z : {component.minimum.z, component.maximum.z})
                {
                    const auto offset = character_detail::vector(Vec3{x, y, z}) -
                                        character_detail::vector(center);
                    reach = std::max(reach, std::sqrt(character_detail::dot(offset, offset)));
                }
            }
        }
    }
    const auto root = facility_part_transform(game, component.place, "core");
    // 覆盖旋转整圈或闸板完整行程，包含未修坏位；保留浮点刚体变换的向外余量。
    return {transformed_point(root, center), reach + reach * 0.000001 + 0.001};
}

bool WorldGeometry::outside_motion_bounds(const Game &game, const MovingComponent &component,
                                          Vec3 lower, Vec3 upper, float radius) const
{
    if (!component.bounded || !character_detail::finite(lower) ||
        !character_detail::finite(upper) || !std::isfinite(radius))
    {
        return false;
    }
    const auto [center, reach] = component.motion_bounds_ready && revision_ == revision(game.state)
                                    ? std::pair{component.motion_center, component.motion_radius}
                                    : motion_bounds(game, component);
    const auto line = character_detail::vector(upper) - character_detail::vector(lower);
    const auto offset = character_detail::vector(center) - character_detail::vector(lower);
    const double squared = character_detail::dot(line, line);
    const double along = squared > 0 ? std::clamp(character_detail::dot(offset, line) / squared,
                                                 0.0, 1.0)
                                     : 0;
    const auto distance = offset - line * along;
    const double limit = reach + static_cast<double>(radius) + 0.001;
    // 包络只拒绝确定分离的远处原件；相交、无边界或非有限值都继续真实三角检查。
    return character_detail::dot(distance, distance) > limit * limit;
}

namespace
{
constexpr float kRadius = 0.28f, kHeight = 1.72f;

std::pair<Vec3, Vec3> capsule_segment(Vec3 position)
{
    return {position + Vec3{0, kRadius, 0}, position + Vec3{0, kHeight - kRadius, 0}};
}

float phase_speed(const FacilityPhase &begin, const FacilityPhase &end, int place,
                  const std::string &part, Vec3 lower, Vec3 upper, Vec3 movement)
{
    const float seconds = std::abs(end.seconds - begin.seconds);
    const float elapsed = std::abs(end.elapsed[place] - begin.elapsed[place]);
    float translation = part == "gate" ? 1.25f * elapsed : 0;
    float angle = 0;
    if (part == "rotor" && begin.repaired[place])
    {
        // smoothstep的导数至多1.5，归位时长1.2秒；风轮偏移至多π，
        // 其余转件目标幅度0.12、坏位-0.45，正常角速度至多0.036。
        angle = place == 3 ? 0.21f * seconds + 1.25f * elapsed * kPi
                           : 0.036f * seconds + 1.25f * elapsed * 0.57f;
    }
    const Vec3 pivot = place == 3   ? Vec3{0, 4.6f, -0.25f}
                       : place == 2 ? Vec3{0, 2.1f, 1.1f}
                                    : Vec3{0, 3, 0};
    const float reach = std::max(gizlet::length(lower - pivot), gizlet::length(upper - pivot)) +
                        gizlet::length(movement) + translation;
    return gizlet::length(movement) + translation + angle * reach + 0.0002f;
}
} // namespace

bool WorldGeometry::clear_character(const Game &game, Vec3 position, const FacilityPhase &phase,
                                    CapsuleSweepStats &stats, float margin) const
{
    const auto [lower, upper] = capsule_segment(position);
    if (character_geometry_.proximity(lower, upper, kRadius + margin + 0.001f, stats).distance <
        kRadius + margin - 0.00001f)
    {
        return false;
    }
    for (const auto &component : moving_components_)
    {
        if (outside_motion_bounds(game, component, lower, upper, kRadius + margin + 0.001f))
        {
            continue;
        }
        const auto matrix = facility_part_transform(game, phase, component.place, component.part);
        if (component.geometry
                .proximity(inverse_rigid_point(matrix, lower), inverse_rigid_point(matrix, upper),
                           kRadius + margin + 0.001f, stats)
                .distance < kRadius + margin - 0.00001f)
        {
            return false;
        }
    }
    return true;
}

bool WorldGeometry::safe_character(const Game &game, Vec3 position,
                                    CapsuleSweepStats &stats) const
{
    if (revision_ != revision(game.state) || !character_detail::finite(position) ||
        !clear_character(game, position, facility_phase(game), stats))
    {
        return false;
    }
    const auto shoulder = position + Vec3{0, 1.1f, 0};
    if (shoulder_geometry_.proximity(shoulder, shoulder, 0.251f, stats).distance < 0.24999f)
    {
        return false;
    }
    const auto [lower, upper] = capsule_segment(position);
    return clear_dynamic_envelope(game, lower, upper, kRadius, stats) &&
           clear_dynamic_envelope(game, shoulder, shoulder, 0.25f, stats, true);
}

bool WorldGeometry::clear_dynamic_envelope(const Game &game, Vec3 lower, Vec3 upper,
                                           float radius, CapsuleSweepStats &stats,
                                           bool shoulder) const
{
    const auto &components = shoulder ? moving_shoulder_components_ : moving_components_;
    for (const auto &component : components)
    {
        if (outside_motion_bounds(game, component, lower, upper, radius))
        {
            continue;
        }
        if (!game.state.places[component.place].repaired)
        {
            // 未修活动分件保持坏位，但仍属于当前实体／镜头障碍。
            const auto transform = facility_part_transform(game, facility_phase(game),
                                                           component.place, component.part);
            if (component.geometry
                    .proximity(inverse_rigid_point(transform, lower),
                               inverse_rigid_point(transform, upper), radius + 0.001f, stats)
                    .distance < radius - 0.00001f)
            {
                return false;
            }
            continue;
        }
        auto begin = facility_phase(game), end = begin;
        // 风轮稳定运行覆盖整圈，其余转件覆盖坏位至最大正角的连续区间。
        // 闸板同样覆盖完整0～1米行程。每次扫掠只使用该独立原件的真实局部树。
        if (component.part == "rotor" && component.place == 3)
        {
            begin.elapsed.fill(1.2f);
            end = begin;
            begin.seconds = 0;
            end.seconds = 2 * kPi / 0.21f;
        }
        else
        {
            begin.seconds = kPi / 0.6f;
            begin.elapsed[component.place] = 0;
            end = begin;
            end.elapsed[component.place] = 1.2f;
        }
        const auto initial = facility_part_transform(game, begin, component.place, component.part);
        const float bound = phase_speed(begin, end, component.place, component.part,
                                        inverse_rigid_point(initial, lower),
                                        inverse_rigid_point(initial, upper), {});
        const auto sampler = [&](float fraction)
        {
            const auto phase = interpolate_phase(begin, end, fraction);
            const auto transform = facility_part_transform(game, phase, component.place,
                                                           component.part);
            return std::pair{inverse_rigid_point(transform, lower),
                             inverse_rigid_point(transform, upper)};
        };
        const auto hit = component.geometry.sweep_motion(sampler, radius, bound, stats);
        if (hit.hit || !hit.converged)
        {
            return false;
        }
    }
    return true;
}

InteractionMount WorldGeometry::interaction_mount(const Game &game, Target target) const
{
    if (revision_ != revision(game.state))
    {
        return {};
    }
    if (target.kind == TargetKind::Place && target.index >= 0 && target.index < kPlaceCount)
    {
        if (models_attached_)
        {
            return interaction_mounts_[target.index];
        }
        if (interaction_mounts_[target.index].valid)
        {
            return interaction_mounts_[target.index];
        }
        auto point = places()[target.index].position;
        point.y = game.ground_height(point.x, point.z) + 1.1f;
        return {true, point, 0, "content_place"};
    }
    if (target.kind == TargetKind::Node && target.index >= 0 &&
        target.index < static_cast<int>(nodes().size()))
    {
        auto point = nodes()[target.index].position;
        point.y = game.ground_height(point.x, point.z) + 0.65f;
        return {true, point, 0, "content_node"};
    }
    if (target.kind == TargetKind::Record && target.index >= 0 &&
        target.index < static_cast<int>(records().size()))
    {
        auto point = records()[target.index].position;
        point.y = game.ground_height(point.x, point.z) + 0.85f;
        return {true, point, 0, "content_record"};
    }
    return {};
}

bool WorldGeometry::interaction_visible(const Game &game, Target target, Vec3 position,
                                         CapsuleSweepStats &stats) const
{
    const auto mount = interaction_mount(game, target);
    if (!mount.valid || !character_detail::finite(position) ||
        !clear_character(game, position, facility_phase(game), stats))
    {
        return false;
    }
    const auto shoulder = position + Vec3{0, 1.1f, 0};
    const auto movement = mount.point - shoulder;
    const float distance = gizlet::length(movement);
    if (!std::isfinite(distance))
    {
        return false;
    }
    CameraSweepStats ray_stats{};
    // 精确双面线段扫保留近水平检修面的交点；不用全局推进逼近掠射终点。
    const float fraction = interaction_rays_.sweep(shoulder, mount.point, 0, ray_stats);
    stats.nodes += ray_stats.nodes;
    stats.triangles += ray_stats.triangles;
    if (fraction < 1)
    {
        const auto point = shoulder + movement * fraction;
        const auto nearest = interaction_geometry_.proximity(point, point, 0.0002f, stats);
        const auto identity = std::lower_bound(
            interaction_identities_.begin(), interaction_identities_.end(), nearest.triangle,
            [](const auto &value, std::size_t id) { return value.triangle < id; });
        // 只允许最后2厘米内触碰正确检修原件，柜背与同设施其它原件仍遮挡。
        if (mount.component_id == 0 || identity == interaction_identities_.end() ||
            identity->triangle != nearest.triangle || identity->component != mount.component_id ||
            distance * (1 - fraction) > 0.02f)
        {
            return false;
        }
    }
    const auto phase = facility_phase(game);
    for (const auto &component : moving_interactions_)
    {
        const auto transform = facility_part_transform(game, phase, component.place,
                                                       component.part);
        CameraSweepStats moving_stats{};
        const float obstruction = component.rays.sweep(inverse_rigid_point(transform, shoulder),
                                                        inverse_rigid_point(transform, mount.point),
                                                        0, moving_stats);
        stats.nodes += moving_stats.nodes;
        stats.triangles += moving_stats.triangles;
        if (obstruction < 1)
        {
            return false;
        }
    }
    return true;
}

bool WorldGeometry::walk_segment(const Game &game, Vec3 from, Vec3 &to,
                                  CapsuleSweepStats &stats) const
{
    if (revision_ != revision(game.state) || !character_detail::finite(from) ||
        !character_detail::finite(to))
    {
        return false;
    }
    const float distance = distance_xz(from, to);
    if (distance > 3.0001f || !safe_character(game, from, stats))
    {
        return false;
    }
    const Vec3 horizontal{to.x - from.x, 0, to.z - from.z};
    const float horizontal_squared = gizlet::dot(horizontal, horizontal);
    for (const auto &hazard : hazards())
    {
        const Vec3 offset{hazard.position.x - from.x, 0, hazard.position.z - from.z};
        const float fraction = horizontal_squared > 0
                                   ? std::clamp(gizlet::dot(offset, horizontal) / horizontal_squared,
                                                0.0f, 1.0f)
                                   : 0;
        if (gizlet::length(offset - horizontal * fraction) <= hazard.radius + kRadius)
        {
            return false;
        }
    }
    const int steps = std::max(1, static_cast<int>(std::ceil(distance / 0.25f)));
    Vec3 previous = from;
    const auto clear_segment = [&](Vec3 a, Vec3 b)
    {
        const auto hit = character_geometry_.sweep(a, b, kRadius, kHeight, stats, true);
        if (!hit.converged || hit.hit)
        {
            return false;
        }
        // r=.25、总高=.5的退化胶囊即肩点球，连续覆盖两次支撑采样间的静态细件。
        const auto shoulder_hit = shoulder_geometry_.sweep(a + Vec3{0, 0.85f, 0},
                                                           b + Vec3{0, 0.85f, 0}, 0.25f, 0.5f,
                                                           stats, true);
        if (!shoulder_hit.converged || shoulder_hit.hit)
        {
            return false;
        }
        // 中点胶囊按半段位移膨胀，包住该直线段上每一个真实胶囊位置。
        // 再扫完整机械周期，因此离散支撑采样不会漏过路径中的活动薄件。
        const auto middle = (a + b) * 0.5f;
        const auto [lower, upper] = capsule_segment(middle);
        const auto shoulder = middle + Vec3{0, 1.1f, 0};
        if (!clear_dynamic_envelope(game, shoulder, shoulder,
                                    0.25f + gizlet::length(b - a) * 0.5f, stats, true))
        {
            return false;
        }
        return clear_dynamic_envelope(game, lower, upper,
                                      kRadius + gizlet::length(b - a) * 0.5f, stats);
    };
    for (int step = 1; step <= steps; ++step)
    {
        const float fraction = static_cast<float>(step) / static_cast<float>(steps);
        Vec3 candidate = from + (to - from) * fraction;
        const auto landing = support(candidate, previous.y, 0.18f, 0.3f);
        if (!landing.hit || landing.height < -0.1f ||
            !on_island(candidate.x, candidate.z) ||
            game.ground_height(candidate.x, candidate.z) < -0.1f)
        {
            return false;
        }
        candidate.y = landing.height;
        const float horizontal = distance_xz(candidate, previous);
        const float rise = candidate.y - previous.y;
        if (rise > horizontal * 0.781286f + 0.002f)
        {
            const auto raised = previous + Vec3{0, rise + 0.015f, 0};
            const auto across = candidate + Vec3{0, 0.015f, 0};
            if (rise > 0.1801f || !clear_segment(previous, raised) ||
                !clear_segment(raised, across) || !clear_segment(across, candidate))
            {
                return false;
            }
        }
        else if (rise < -horizontal * 0.781286f - 0.002f ||
                 !clear_segment(previous, candidate))
        {
            return false;
        }
        if (!safe_character(game, candidate, stats))
        {
            return false;
        }
        previous = candidate;
    }
    to = previous;
    return true;
}

bool WorldGeometry::escape_character(const Game &game, Vec3 &position, const FacilityPhase &phase,
                                     CharacterDynamicsStats &stats) const
{
    const auto deepest = [&](Vec3 p)
    {
        const auto [lower, upper] = capsule_segment(p);
        auto result = character_geometry_.proximity(lower, upper, kRadius + 0.02f, stats.sweep);
        for (const auto &component : moving_components_)
        {
            const auto matrix =
                facility_part_transform(game, phase, component.place, component.part);
            auto candidate = component.geometry.proximity(inverse_rigid_point(matrix, lower),
                                                          inverse_rigid_point(matrix, upper),
                                                          kRadius + 0.02f, stats.sweep);
            if (candidate.distance < result.distance)
            {
                candidate.normal = transformed_direction(matrix, candidate.normal);
                result = candidate;
            }
        }
        return result;
    };
    Vec3 candidate = position;
    for (int attempt = 0; attempt < 8; ++attempt)
    {
        const auto contact = deepest(candidate);
        if (contact.distance >= kRadius - 0.00001f)
        {
            position = candidate;
            return true;
        }
        const float distance = kRadius - contact.distance + 0.015f;
        if (!std::isfinite(distance) || stats.escape_distance + distance > 0.5f ||
            stats.escapes >= 8 || gizlet::length(contact.normal) < 0.5f)
        {
            return false;
        }
        const auto next = candidate + contact.normal * distance;
        if (deepest(next).distance <= contact.distance + 0.00001f)
        {
            return false;
        }
        candidate = next;
        ++stats.escapes;
        stats.escape_distance += distance;
    }
    if (clear_character(game, candidate, phase, stats.sweep))
    {
        position = candidate;
        return true;
    }
    return false;
}

CapsuleMove WorldGeometry::move_dynamic(const Game &game, const FacilityPhase &begin_phase,
                                        Vec3 begin, Vec3 end, CharacterDynamicsStats &stats,
                                        std::span<const Vec3> path) const
{
    const auto end_phase = facility_phase(game);
    if (path.empty())
    {
        return move_dynamic_segment(game, begin_phase, end_phase, begin, end, stats);
    }
    float length = 0;
    Vec3 previous = begin;
    for (const auto point : path)
    {
        length += gizlet::length(point - previous);
        previous = point;
    }
    if (length <= 0.00001f)
    {
        return move_dynamic_segment(game, begin_phase, end_phase, begin, end, stats);
    }
    float travelled = 0;
    previous = begin;
    CapsuleMove result{begin};
    for (const auto point : path)
    {
        const float distance = gizlet::length(point - previous);
        if (distance > 0)
        {
            const auto phase0 = interpolate_phase(begin_phase, end_phase, travelled / length);
            travelled += distance;
            const auto phase1 = interpolate_phase(begin_phase, end_phase, travelled / length);
            result = move_dynamic_segment(game, phase0, phase1, result.position, point, stats);
            if (!result.converged)
            {
                return result;
            }
        }
        previous = point;
    }
    return result;
}

CapsuleMove WorldGeometry::move_dynamic_segment(const Game &game, const FacilityPhase &begin_phase,
                                                const FacilityPhase &end_phase, Vec3 begin,
                                                Vec3 end, CharacterDynamicsStats &stats) const
{
    CapsuleMove result{begin};
    if (!escape_character(game, result.position, begin_phase, stats))
    {
        result.converged = false;
        return result;
    }
    float time = 0;
    Vec3 destination = end + (result.position - begin);
    for (int attempt = 0; attempt < 4; ++attempt)
    {
        CapsuleContact closest;
        const MovingComponent *obstacle = nullptr;
        const auto start_phase = interpolate_phase(begin_phase, end_phase, time);
        const Vec3 movement = destination - result.position;
        if (gizlet::length(movement) > 0.000001f)
        {
            const auto static_hit = character_geometry_.sweep(result.position, destination, kRadius,
                                                              kHeight, stats.sweep, true);
            if (static_hit.hit || !static_hit.converged)
            {
                result.converged = false;
                return result;
            }
        }
        for (const auto &component : moving_components_)
        {
            const auto matrix =
                facility_part_transform(game, start_phase, component.place, component.part);
            const auto [lower, upper] = capsule_segment(result.position);
            const float bound = phase_speed(start_phase, end_phase, component.place, component.part,
                                            inverse_rigid_point(matrix, lower),
                                            inverse_rigid_point(matrix, upper), movement);
            const auto sampler = [&](float fraction)
            {
                const auto phase = interpolate_phase(start_phase, end_phase, fraction);
                const auto pose =
                    facility_part_transform(game, phase, component.place, component.part);
                const auto [a, b] = capsule_segment(result.position + movement * fraction);
                return std::pair{inverse_rigid_point(pose, a), inverse_rigid_point(pose, b)};
            };
            ++stats.queries;
            const auto hit = component.geometry.sweep_motion(sampler, kRadius, bound, stats.sweep);
            if (hit.hit && (hit.fraction < closest.fraction || !closest.hit))
            {
                closest = hit;
                obstacle = &component;
            }
        }
        if (!closest.hit)
        {
            result.position = destination;
            result.converged = clear_character(game, result.position, end_phase, stats.sweep);
            return result;
        }
        if (!closest.converged || obstacle == nullptr)
        {
            result.converged = false;
            return result;
        }
        time = std::lerp(time, 1.0f, closest.fraction);
        result.position += movement * closest.fraction;
        const auto pose = facility_part_transform(
            game, interpolate_phase(begin_phase, end_phase, time), obstacle->place, obstacle->part);
        const Vec3 normal = gizlet::normalized(transformed_direction(pose, closest.normal));
        const Vec3 remaining = movement * (1 - closest.fraction);
        const auto [lower, upper] = capsule_segment(result.position);
        const auto contact_phase = interpolate_phase(begin_phase, end_phase, time);
        const float allowance =
            phase_speed(contact_phase, end_phase, obstacle->place, obstacle->part,
                        inverse_rigid_point(pose, lower), inverse_rigid_point(pose, upper), {}) +
            0.015f;
        if (stats.push_distance + allowance > 0.5f || stats.contacts >= 4)
        {
            result.converged = false;
            return result;
        }
        // 先在首交时相让出数值余量，再连续查询到最终时相，不能只检查帧末。
        const auto offset = character_geometry_.move(result.position, normal * allowance, kRadius,
                                                     kHeight, stats.sweep);
        if (!offset.converged)
        {
            result.converged = false;
            return result;
        }
        if (gizlet::length(offset.position - result.position) + 0.0001f < allowance)
        {
            result.converged = false;
            return result;
        }
        for (const auto &component : moving_components_)
        {
            const auto matrix =
                facility_part_transform(game, contact_phase, component.place, component.part);
            const auto sampler = [&](float fraction)
            {
                const auto p =
                    result.position + normal * (0.0001f + (allowance - 0.0001f) * fraction);
                const auto [a, b] = capsule_segment(p);
                return std::pair{inverse_rigid_point(matrix, a), inverse_rigid_point(matrix, b)};
            };
            ++stats.queries;
            const auto hit =
                component.geometry.sweep_motion(sampler, kRadius, allowance, stats.sweep);
            if (hit.hit || !hit.converged)
            {
                result.converged = false;
                return result;
            }
        }
        destination = offset.position + remaining - normal * gizlet::dot(remaining, normal);
        result.position = offset.position;
        ++stats.contacts;
        stats.push_distance += allowance;
        ++result.contacts;
    }
    result.converged = false;
    return result;
}

} // namespace energy_island

#include "scene.hpp"
#include "scene_hud.hpp"
#include "scene_pose.hpp"
#include "world_geometry.hpp"
#include "facility_pose.hpp"
#include "performance.hpp"

#include "gizlet/color.hpp"
#include "gizlet/env.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <chrono>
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

bool segment_hits_box(Vec3 begin, Vec3 end, Vec3 minimum, Vec3 maximum)
{
    const std::array starts{begin.x, begin.y, begin.z};
    const std::array ends{end.x, end.y, end.z};
    const std::array lows{minimum.x, minimum.y, minimum.z};
    const std::array highs{maximum.x, maximum.y, maximum.z};
    float enter = 0, leave = 1;
    for (std::size_t axis = 0; axis < starts.size(); ++axis)
    {
        const float delta = ends[axis] - starts[axis];
        if (std::abs(delta) < 0.000001f)
        {
            if (starts[axis] < lows[axis] || starts[axis] > highs[axis])
            {
                return false;
            }
            continue;
        }
        const float first = (lows[axis] - starts[axis]) / delta;
        const float last = (highs[axis] - starts[axis]) / delta;
        enter = std::max(enter, std::min(first, last));
        leave = std::min(leave, std::max(first, last));
        if (enter > leave)
        {
            return false;
        }
    }
    return true;
}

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

Vertices make_arrow()
{
    // 实体箭头沿本地+X，正反两面和侧边都有几何，不依赖镜头朝向。
    Vertices result;
    box(result, {-0.23f, 0, 0}, {0.7f, 0.18f, 0.12f}, WHITE);
    const Vec3 a{0.12f, -0.26f, 0.06f}, b{0.65f, 0, 0.06f}, c{0.12f, 0.26f, 0.06f};
    const Vec3 depth{0, 0, 0.12f};
    triangle(result, a, b, c, WHITE);
    triangle(result, c - depth, b - depth, a - depth, WHITE);
    quad(result, a - depth, b - depth, b, a, WHITE);
    quad(result, b - depth, c - depth, c, b, WHITE);
    quad(result, c - depth, a - depth, a, c, WHITE);
    return result;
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
                const bool closing_punctuation = cp == 0x3001 || cp == 0x3002 || cp == 0xff0c ||
                                                 cp == 0xff01 || cp == 0xff1f || cp == 0xff1a ||
                                                 cp == 0xff1b || cp == 0xff09 || cp == 0x300b ||
                                                 cp == 0x300d || cp == 0x201d;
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
    const auto load = [&](BobModel &model, const char *name)
    {
        const auto path = gizlet::asset_path(std::string{"assets/models/"} + name + ".eim");
        if (!model.load(renderer_, path))
        {
            std::fprintf(stderr, "能源岛：Bob模型读取失败 %s\n", name);
            return false;
        }
        return true;
    };
    bob_ready_ = load(lin_, "lin-zhou") && load(li_, "li") && load(pine_, "pine") &&
                 load(rock_, "rock") && load(wood_, "wood-bundle") && load(crystal_, "crystal") &&
                 load(workshop_, "workshop");
    const std::array names{"sun-garden", "windmill", "tide-gate", "island-core"};
    for (std::size_t i = 0; i < names.size(); ++i)
    {
        bob_ready_ &= load(facilities_[i], names[i]);
    }
    return bob_ready_ && renderer_.upload_mesh(cube, cube_) &&
           renderer_.upload_mesh(conical, cone_) && renderer_.upload_mesh(make_stone(), stone_) &&
           renderer_.upload_mesh(make_cylinder(false), cylinder_) &&
           renderer_.upload_mesh(make_cylinder(true), ring_) &&
           renderer_.upload_mesh(make_arrow(), arrow_) && renderer_.upload_mesh(ocean, sea_);
}

void Scene::prepare(Game &game, int screen_width)
{
    camera_cached_ = false;
    target_width_ = std::clamp(screen_width, 320, 1280);
    target_height_ = std::max(240, target_width_ * 3 / 4);
    target_ = renderer_.create_target(target_width_, target_height_, true);
    rebuild_world(game);
}

void Scene::sync_geometry(Game &game)
{
    const int requested_revision = WorldGeometry::revision(game.state);
    if (world_revision_ != requested_revision)
    {
        rebuild_world(game);
    }
    if (world_revision_ != requested_revision)
    {
        game.set_geometry_ready(false);
        return;
    }
    game.set_geometry_ready(true);
    game.set_character_geometry(&world_geometry_.character_geometry());
    game.set_world_geometry(&world_geometry_);
    if (bound_collision_revision_ != requested_revision || game.placement_pending())
    {
        bound_collision_revision_ = requested_revision;
        game.reconcile_player_position();
    }
}

void Scene::model(const gizlet::Mesh3d &mesh, Vec3 position, Vec3 size, Color color, float yaw,
                  float roll, float pitch)
{
    const auto transform = gizlet::Mat4::translation(position) * gizlet::Mat4::rotation_y(yaw) *
                           gizlet::Mat4::rotation_z(roll) * gizlet::Mat4::rotation_x(pitch) *
                           gizlet::Mat4::scale(size.x, size.y, size.z);
    renderer_.draw_mesh(mesh, transform, color);
    submitted_triangles_ += &mesh == &cube_       ? 12
                            : &mesh == &stone_    ? 8
                            : &mesh == &ring_     ? 128
                            : &mesh == &cylinder_ ? 64
                            : &mesh == &arrow_    ? 20
                                                  : 14;
}

void Scene::rebuild_world(Game &game)
{
    OperationProfile profile{"scene_world"};
    const std::array<const ModelGeometry *, 5> models{
        &workshop_.geometry(), &facilities_[0].geometry(), &facilities_[1].geometry(),
        &facilities_[2].geometry(), &facilities_[3].geometry()};
    const auto *prepared = game.prepared_world(world_geometry_, models);
    profile.step(prepared == nullptr ? "candidate_miss" : "candidate_reuse");
    WorldGeometry generated;
    if (prepared == nullptr && !generated.build(game))
    {
        std::fprintf(stderr, "能源岛：CPU世界生成失败\n");
        return;
    }
    profile.step("cpu_world_build");
    if (prepared == nullptr && !generated.attach_models(game, models))
    {
        std::fprintf(stderr, "能源岛：角色设施几何生成失败\n");
        return;
    }
    profile.step("cpu_models_attach");
    const auto &candidate = prepared == nullptr ? generated : *prepared;
    const auto upload_vertices = [](const std::vector<ModelVertex> &source)
    {
        Vertices result;
        result.reserve(source.size());
        for (const auto &v : source)
        {
            result.push_back({v.x, v.y, v.z, v.nx, v.ny, v.nz, v.r, v.g, v.b});
        }
        return result;
    };
    const auto vertices = upload_vertices(candidate.vertices());
    const auto near_vertices = upload_vertices(candidate.near_vertices());
    profile.step("vertex_conversion");
    gizlet::Mesh3d world, near_world;
    if (!renderer_.upload_mesh(vertices, world) ||
        !renderer_.upload_mesh(near_vertices, near_world))
    {
        std::fprintf(stderr, "能源岛：模型上传失败\n");
        return;
    }
    profile.step("mesh_upload_submit");
    if (!rebuild_camera_geometry(game, near_vertices))
    {
        std::fprintf(stderr, "能源岛：相机几何生成失败\n");
        return;
    }
    profile.step("camera_build");
    world_ = std::move(world);
    near_world_ = std::move(near_world);
    triangles_ = static_cast<int>(vertices.size() / 3);
    world_digest_ = candidate.digest();
    near_triangles_ = static_cast<int>(near_vertices.size() / 3);
    decor_ = candidate.decor();
    world_revision_ = candidate.revision();
    if (prepared != nullptr)
    {
        // 上传与镜头全部成功后才消费候选；失败路径保留它以便同代重试。
        game.take_prepared_world(world_geometry_, models);
    }
    else
    {
        world_geometry_ = std::move(generated);
    }
    bound_collision_revision_ = -1;
    profile.step("publish_world");
    profile.finish(-1, world_revision_);
}

bool Scene::rebuild_camera_geometry(const Game &game, const Vertices &vertices)
{
    std::vector<CameraTriangle> triangles;
    const auto append = [&](const Vertices &source, const gizlet::Mat4 &transform,
                            std::vector<CameraTriangle> &destination)
    {
        for (std::size_t i = 0; i + 2 < source.size(); i += 3)
        {
            const auto point = [&](std::size_t offset)
            {
                const auto &v = source[i + offset];
                return transformed_point(transform, {v.x, v.y, v.z});
            };
            destination.push_back({point(0), point(1), point(2)});
        }
    };
    // near_world不含按视线隐藏的树石；营地与地形沿用绘制的真实三角。
    append(vertices, gizlet::Mat4::identity(), triangles);
    std::vector<CameraObstacle> obstacles;
    for (int i = 0; i < kPlaceCount; ++i)
    {
        Vec3 p = places()[i].position;
        p.y = game.ground_height(p.x, p.z);
        if (i < 2)
        {
            const auto transform = facility_part_transform(game, i, "core");
            for (const auto &part : workshop_.parts())
            {
                append(part.vertices, transform, triangles);
            }
            continue;
        }
        for (const auto &part : facilities_[i - 2].parts())
        {
            if (part.name == "water" && !game.state.places[i].repaired)
            {
                continue;
            }
            if (part.name == "rotor" || part.name == "gate")
            {
                CameraObstacle obstacle;
                obstacle.place = i;
                obstacle.part = part.name;
                std::vector<CameraTriangle> local;
                append(part.vertices, gizlet::Mat4::identity(), local);
                if (!obstacle.geometry.build(std::move(local)))
                {
                    return false;
                }
                obstacles.push_back(std::move(obstacle));
            }
            else
            {
                append(part.vertices, facility_part_transform(game, i, part.name), triangles);
            }
        }
    }
    CameraGeometry geometry;
    if (!geometry.build(std::move(triangles)))
    {
        return false;
    }
    camera_geometry_ = std::move(geometry);
    camera_obstacles_ = std::move(obstacles);
    return true;
}

float Scene::sweep_camera(const Game &game, Vec3 begin, Vec3 end, float radius)
{
    const auto started = std::chrono::steady_clock::now();
    CameraSweepStats stats;
    float fraction = camera_geometry_.sweep(begin, end, radius, stats);
    for (const auto &obstacle : camera_obstacles_)
    {
        const auto matrix = facility_part_transform(game, obstacle.place, obstacle.part);
        fraction = std::min(fraction, obstacle.geometry.sweep(inverse_rigid_point(matrix, begin),
                                                              inverse_rigid_point(matrix, end),
                                                              radius, stats));
    }
    ++camera_stats_.queries;
    camera_stats_.nodes += stats.nodes;
    camera_stats_.triangles += stats.triangles;
    camera_stats_.query_us +=
        std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - started)
            .count();
    return fraction;
}

CameraView Scene::resolve_camera(const Game &game)
{
    camera_stats_ = {};
    const Vec3 shoulder = game.state.player + Vec3{0, 1.1f, 0};
    const float yaw = game.state.camera_yaw, pitch = game.state.camera_pitch;
    const Vec3 direction{std::sin(yaw) * std::cos(pitch), std::sin(pitch),
                         std::cos(yaw) * std::cos(pitch)};
    const float requested = game.state.camera_distance;
    constexpr float radius = 0.25f, margin = 0.05f;
    const auto safe_distance = [&](float distance)
    {
        const float fraction =
            sweep_camera(game, shoulder, shoulder + direction * distance, radius);
        return fraction < 1 ? std::max(0.001f, distance * fraction - margin) : distance;
    };
    float extra = 0, lift = 0;
    Vec3 core = places()[5].position;
    core.y = game.ground_height(core.x, core.z);
    const float core_distance = distance_xz(core, game.state.player);
    const bool facing_core =
        gizlet::dot(gizlet::normalized(core - shoulder), direction * -1) > 0.6f;
    if (game.state.places[5].discovered && core_distance >= 2 && core_distance <= 12 && facing_core)
    {
        float best = 1000;
        // 距离最多+2米、总距不超过10米、目标最多+1.2米；固定12组候选。
        for (float increase : {0.0f, 1.0f, 2.0f})
        {
            const float distance = std::min(10.0f, requested + increase);
            const float safe = safe_distance(distance);
            if (safe < distance - 0.001f)
            {
                continue;
            }
            for (float height : {0.0f, 0.4f, 0.8f, 1.2f})
            {
                const Vec3 eye = shoulder + direction * distance;
                const Vec3 target = shoulder + Vec3{0, height, 0};
                if (sweep_camera(game, target, eye, radius) < 1)
                {
                    continue;
                }
                const auto fits = [&](Vec3 point)
                {
                    const auto projected = project_to_canvas(point, eye, target, 640, 480);
                    return projected && projected->x >= 24 && projected->x <= 616 &&
                           projected->y >= 22 && projected->y <= 418;
                };
                bool visible = fits(core + Vec3{0, 6.21f, 1.07f}) &&
                               fits(game.state.player + Vec3{0, 0.05f, 0}) &&
                               fits(game.state.player + Vec3{0, 1.8f, 0});
                const float turn = facility_rotor_angle(game, 5);
                for (int i = 0; i < 4 && visible; ++i)
                {
                    const float angle = turn + static_cast<float>(i) * kPi * 0.5f;
                    const Vec3 node =
                        core + Vec3{std::sin(angle) * 1.58f, 3.17f, std::cos(angle) * 1.58f};
                    visible = fits(node + Vec3{0, 0.22f, 0}) && fits(node - Vec3{0, 0.22f, 0});
                }
                const float score =
                    (distance - requested) * (distance - requested) + height * height;
                if (visible && score < best)
                {
                    best = score;
                    extra = distance - requested;
                    lift = height;
                }
            }
        }
    }
    const float time = game.state.game_seconds;
    const bool reset = !camera_cached_ || camera_epoch_ != game.presentation_epoch() ||
                       time < camera_time_ ||
                       gizlet::length(game.state.player - camera_player_) > 3;
    const float delta = reset ? 0 : std::clamp(time - camera_time_, 0.0f, 0.1f);
    const float blend = 1 - std::exp(-8 * delta);
    camera_extra_ = reset ? extra : camera_extra_ + (extra - camera_extra_) * blend;
    camera_lift_ = reset ? lift : camera_lift_ + (lift - camera_lift_) * blend;
    const float safe = safe_distance(std::min(10.0f, requested + camera_extra_));
    // 碰撞立即向内；向外按世界时间恢复。平滑后的距离再次球扫验证。
    const float distance = reset || safe <= camera_distance_
                               ? safe
                               : camera_distance_ + (safe - camera_distance_) * blend;
    camera_distance_ = safe_distance(distance);
    camera_time_ = time;
    camera_player_ = game.state.player;
    camera_epoch_ = game.presentation_epoch();
    camera_cached_ = true;
    const Vec3 target = shoulder + Vec3{0, camera_lift_, 0};
    Vec3 eye = shoulder + direction * camera_distance_;
    // 抬高目标和滤波后复查真实渲染线段；沿该线段截到首接触之前。
    const float final_fraction = sweep_camera(game, target, eye, radius);
    if (final_fraction < 1)
    {
        const float length = gizlet::length(eye - target);
        const float fraction = std::max(0.001f / std::max(length, 0.001f),
                                        final_fraction - margin / std::max(length, 0.001f));
        eye = target + (eye - target) * fraction;
    }
    camera_view_ = {eye, target, camera_lift_ > 0.001f || camera_extra_ > 0.001f,
                    camera_distance_ <= 0.0011f || final_fraction <= 0};
    return camera_view_;
}

void Scene::bob(const BobModel &model, Vec3 position, float yaw, float scale)
{
    const auto transform = gizlet::Mat4::translation(position) * gizlet::Mat4::rotation_y(yaw) *
                           gizlet::Mat4::scale(scale, scale, scale);
    for (const auto &part : model.parts())
    {
        renderer_.draw_mesh(part.mesh, transform);
        submitted_triangles_ += static_cast<int>(part.vertices.size() / 3);
    }
}

void Scene::draw_decor(const Game &game, Vec3 eye, Vec3 shoulder)
{
    for (const auto &decor : decor_)
    {
        if (distance_xz(decor.position, game.state.player) > 34)
        {
            continue;
        }
        const auto &model = decor.rock ? rock_ : pine_;
        // 使用地形避让后的实际视线，包围盒与模型一起旋转／缩放。
        const float cosine = std::cos(decor.yaw), sine = std::sin(decor.yaw);
        const auto local = [&](Vec3 point)
        {
            const Vec3 offset = point - decor.position;
            return Vec3{offset.x * cosine - offset.z * sine, offset.y,
                        offset.x * sine + offset.z * cosine} *
                   (1 / decor.scale);
        };
        const float margin = 0.35f / decor.scale;
        const Vec3 padding{margin, margin, margin};
        if (gizlet::length(eye - shoulder) > 0.001f &&
            segment_hits_box(local(eye), local(shoulder), model.bounds_min() - padding,
                             model.bounds_max() + padding))
        {
            continue;
        }
        bob(model, decor.position, decor.yaw, decor.scale);
    }
}

void Scene::draw_character(const Game &game)
{
    const auto forward = game.facing_direction();
    const float yaw = std::atan2(-forward.x, -forward.z);
    const auto root = gizlet::Mat4::translation(game.state.player) * gizlet::Mat4::rotation_y(yaw);
    const auto pose = character_pose(game);
    model(cylinder_, game.state.player + Vec3{0, 0.025f, 0}, {0.9f, 0.03f, 0.7f},
          gizlet::rgb(0x5b705c));
    for (const auto &part : lin_.parts())
    {
        Vec3 pivot{};
        float angle = 0;
        if (part.name == "left_arm" || part.name == "right_arm")
        {
            const float side = part.name == "left_arm" ? -1.0f : 1.0f;
            pivot = {side * 0.245f, 1.28f, 0};
            angle = side < 0 ? pose.left_arm : pose.right_arm;
        }
        else if (part.name == "left_leg" || part.name == "right_leg")
        {
            const float side = part.name == "left_leg" ? -1.0f : 1.0f;
            pivot = {side * 0.108f, 0.83f, 0};
            angle = side < 0 ? pose.left_leg : pose.right_leg;
        }
        const auto transform = root * gizlet::Mat4::translation(pivot) *
                               gizlet::Mat4::rotation_x(angle) *
                               gizlet::Mat4::translation(pivot * -1);
        renderer_.draw_mesh(part.mesh, transform);
        submitted_triangles_ += static_cast<int>(part.vertices.size() / 3);
    }
    const Vec3 right{-forward.z, 0, forward.x};
    auto position = game.state.player - forward * 1.1f - right * 0.8f;
    const float ground = game.ground_height(position.x, position.z);
    position.y = ground > 0.2f ? ground : game.state.player.y;
    const auto robot_root = gizlet::Mat4::translation(position) * gizlet::Mat4::rotation_y(yaw);
    for (const auto &part : li_.parts())
    {
        Vec3 pivot{};
        float angle = 0;
        if (part.name == "left_leg" || part.name == "right_leg")
        {
            const float side = part.name == "left_leg" ? -1.0f : 1.0f;
            pivot = {side * 0.126f, 0.195f, 0};
            angle = side * pose.robot_swing;
        }
        renderer_.draw_mesh(part.mesh, robot_root * gizlet::Mat4::translation(pivot) *
                                           gizlet::Mat4::rotation_x(angle) *
                                           gizlet::Mat4::translation(pivot * -1));
        submitted_triangles_ += static_cast<int>(part.vertices.size() / 3);
    }
}

void Scene::draw_places(const Game &game)
{
    const auto active = game.active_boosts();
    const float time = game.state.game_seconds;
    for (int i = 0; i < kPlaceCount; ++i)
    {
        Vec3 p = places()[i].position;
        if (game.panel != Panel::Title && distance_xz(p, game.state.player) > 34)
        {
            continue;
        }
        p.y = game.ground_height(p.x, p.z);
        if (i < 2)
        {
            const auto transform = facility_part_transform(game, i, "core");
            for (const auto &part : workshop_.parts())
            {
                renderer_.draw_mesh(part.mesh, transform);
                submitted_triangles_ += static_cast<int>(part.vertices.size() / 3);
            }
            continue;
        }
        const bool repaired = game.state.places[i].repaired;
        for (const auto &part : facilities_[i - 2].parts())
        {
            if (part.name == "water" && !repaired)
            {
                continue;
            }
            const auto transform = facility_part_transform(game, i, part.name);
            renderer_.draw_mesh(part.mesh, transform, repaired ? WHITE : gizlet::rgb(0xb4b8b0));
            submitted_triangles_ += static_cast<int>(part.vertices.size() / 3);
        }
        model(ring_, p + Vec3{0, 0.05f, 0}, {2.2f, 0.4f, 2.2f},
              repaired ? kGold : gizlet::rgb(0x9aa998));
        if (i == 3)
        {
            model(ring_, p + Vec3{-2, 0.1f, -1}, {1.6f, 0.4f, 1.6f}, active[2] ? kGold : kPaper);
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
            const float sway = game.state.places[3].repaired ? std::sin(time * 1.4f) * 0.09f : 0;
            const auto hanging = [&](float length)
            { return p + Vec3{0.5f + std::sin(sway) * length, 1.9f - std::cos(sway) * length, 0}; };
            model(ring_, hanging(0.3f), {0.5f, 0.5f, 0.5f}, record_color, 0, kPi * 0.5f + sway);
            model(cylinder_, hanging(0.7f), {0.12f, 0.65f, 0.12f}, record_color, 0, sway);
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
            const Vec3 direction = gizlet::normalized(places()[0].position - records()[i].position);
            model(arrow_, p + Vec3{0, 1.0f, 0}, {1, 1, 1}, record_color,
                  std::atan2(-direction.z, direction.x));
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

void Scene::draw_activity(const Game &game)
{
    Vertices vertices;
    vertices.reserve(252);
    const float time = game.state.game_seconds;
    Vec3 sun = places()[2].position;
    if (game.state.places[2].repaired && distance_xz(sun, game.state.player) <= 34)
    {
        sun.y = game.ground_height(sun.x, sun.z);
        for (int i = 0; i < 12; ++i)
        {
            const float phase = std::fmod(time * 0.65f + static_cast<float>(i) * 7 / 12, 7.0f);
            const float x = -6.4f + phase * (6.8f / 7);
            const float z = 6.1f + std::sin(time * 0.8f + i) * 0.015f;
            quad(vertices, sun + Vec3{x - 0.04f, 0.217f, z + 0.16f},
                 sun + Vec3{x + 0.04f, 0.217f, z + 0.16f}, sun + Vec3{x + 0.04f, 0.217f, z - 0.16f},
                 sun + Vec3{x - 0.04f, 0.217f, z - 0.16f}, gizlet::rgb(0xa5ceca));
        }
    }
    Vec3 core = places()[5].position;
    if (distance_xz(core, game.state.player) <= 34)
    {
        core.y = game.ground_height(core.x, core.z);
        const bool repaired = game.state.places[5].repaired;
        const float turn = facility_rotor_angle(game, 5);
        const float cycle = std::fmod(time, 6.0f);
        const float weak_pulse = cycle < 1.2f ? std::sin(cycle * kPi / 1.2f) * 0.2f : 0;
        for (int i = 0; i < 4; ++i)
        {
            const float phase = static_cast<float>(i) * kPi * 0.5f;
            const float brightness =
                repaired ? 0.65f + 0.3f * (0.5f + 0.5f * std::cos(time * 0.9f - phase))
                         : 0.06f + weak_pulse;
            const float angle = phase + turn;
            box(vertices, core + Vec3{std::sin(angle) * 1.58f, 3.17f, std::cos(angle) * 1.58f},
                {0.44f, 0.07f, 0.28f}, gizlet::mix(gizlet::rgb(0x344e61), kGold, brightness),
                angle);
        }
        const float beacon = repaired ? 0.78f + 0.12f * std::sin(time * 0.9f) : 0.06f + weak_pulse;
        box(vertices, core + Vec3{0, 5.99f, 1.07f}, {0.25f, 0.25f, 0.25f},
            gizlet::mix(gizlet::rgb(0x344e61), kGold, beacon));
    }
    if (!vertices.empty())
    {
        // 水纹与缓冲灯只查询世界时间与修复事实；无透明层、额外音源或存档字段。
        renderer_.draw_triangles(vertices, gizlet::Mat4::identity(), WHITE, false);
        submitted_triangles_ += static_cast<int>(vertices.size() / 3);
    }
}

void Scene::draw_nodes(const Game &game)
{
    const auto active = game.active_boosts();
    for (std::size_t i = 0; i < nodes().size(); ++i)
    {
        const auto &node = nodes()[i];
        const float distance = distance_xz(node.position, game.state.player);
        if (distance > 28 || (game.state.node_progress[i] < 90 && !node.bootstrap))
        {
            continue;
        }
        Vec3 p = node.position;
        p.y = game.ground_height(p.x, p.z);
        const bool selected =
            game.target.kind == TargetKind::Node && game.target.index == static_cast<int>(i);
        if (selected || node.bootstrap)
        {
            model(ring_, p + Vec3{0, 0.03f, 0}, {1.2f, 0.5f, 1.2f}, selected ? kGold : kPaper);
        }
        if (node.item == Item::Wood)
        {
            bob(wood_, p, 0, 0.55f);
        }
        else if (node.item == Item::Stone)
        {
            bob(rock_, p, 0, 0.38f);
        }
        else
        {
            bob(crystal_, p);
            if (active[3] && node.region == Place::Tide && distance <= 24)
            {
                model(ring_, p + Vec3{0, 1.6f, 0}, {0.7f, 0.7f, 0.7f}, kGold, 0, kPi * 0.5f);
            }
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
    const std::string hint = game.panel == Panel::Companion
                                 ? std::string{input.button_label(gizlet::Button::B)} +
                                       (game.chinese ? " 返回笔记" : " Back to journal")
                                 : std::string{input.button_label(gizlet::Button::A)} +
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

void Scene::draw_companion_notice(const Game &game, gizlet::Gfx &gfx, const HudRect &bounds)
{
    if (game.panel != Panel::None || !game.state.hints || game.companion_notice.empty() ||
        game.companion_notice_time <= 0 || game.repair_flash > 0 ||
        (!game.notice.empty() && game.notice_time > 0))
    {
        return;
    }
    constexpr float width = 242, scale = 0.9f;
    const auto lines = wrap_text(gfx, game.companion_notice, width - 24, scale);
    const float height = 34 + static_cast<float>(lines.size()) * 22;
    // 留出画面中央给人物与设施，修复／重要通知结束后再呈现砾的完整回应。
    gfx.rect(bounds.x, bounds.y, width, height, gizlet::rgba(24, 49, 61, 224));
    gfx.rect(bounds.x, bounds.y, 3, height, gizlet::rgb(0xa5ceca));
    gfx.text(bounds.x + 12, bounds.y + 7, 0.8f, gizlet::rgb(0xa5ceca),
             game.chinese ? "砾的观察" : "Li's observation");
    for (std::size_t i = 0; i < lines.size(); ++i)
    {
        gfx.text(bounds.x + 12, bounds.y + 30 + static_cast<float>(i) * 22, scale, kPaper,
                 lines[i]);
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
    if (world_revision_ != WorldGeometry::revision(game.state))
    {
        rebuild_world(game);
    }
    const bool geometry_ready = world_revision_ == WorldGeometry::revision(game.state);
    game.set_geometry_ready(geometry_ready);
    if (geometry_ready)
    {
        game.set_character_geometry(&world_geometry_.character_geometry());
        game.set_world_geometry(&world_geometry_);
        if (bound_collision_revision_ != world_revision_ || game.placement_pending())
        {
            bound_collision_revision_ = world_revision_;
            game.reconcile_player_position();
        }
    }
    const Vec3 shoulder = game.state.player + Vec3{0, 1.1f, 0};
    const auto view = resolve_camera(game);
    const Vec3 eye = view.eye, target = view.target;
    const float yaw = game.state.camera_yaw;
    const auto camera =
        gizlet::Render3d::make_camera(gizlet::to_raylib(eye), gizlet::to_raylib(target), 55);
    const bool title = game.panel == Panel::Title;
    const auto title_camera = gizlet::Render3d::make_camera({95, 75, 115}, {0, 5, 0}, 52);
    submitted_triangles_ = 2 + (title ? triangles_ : near_triangles_);
    renderer_.begin_target(target_.get(), title ? title_camera : camera, {0.45f, 0.85f, 0.4f});
    renderer_.clear(gizlet::rgb(0xb5dad7));
    renderer_.set_fog(gizlet::rgb(0xa5ceca), title ? 100 : 18, title ? 260 : 42);
    renderer_.set_blend(gizlet::Blend::Opaque);
    renderer_.draw_mesh(sea_, gizlet::Mat4::identity());
    renderer_.draw_mesh(title ? world_ : near_world_, gizlet::Mat4::identity());
    if (!title)
    {
        draw_decor(game, eye, shoulder);
    }
    draw_places(game);
    if (!title)
    {
        draw_activity(game);
    }
    draw_nodes(game);
    if (!title)
    {
        draw_character(game);
    }
    if (game.panel == Panel::None && game.repair_flash > 0 && game.repair_place >= 0 &&
        game.repair_place < kPlaceCount)
    {
        Vec3 center = places()[game.repair_place].position;
        center.y = game.ground_height(center.x, center.z) + 1.8f;
        const Vec3 view = gizlet::normalized(eye - target);
        const Vec3 right{std::cos(yaw), 0, -std::sin(yaw)};
        const Vec3 up = gizlet::normalized(gizlet::cross(view, right));
        Vertices sparkles;
        sparkles.reserve(24 * 3);
        for (int i = 0; i < 24; ++i)
        {
            const float angle = i * 2 * kPi / 24;
            const float radius = (1.3f - game.repair_flash) * 2;
            const auto p = center + Vec3{std::sin(angle) * radius, 0.4f + game.repair_flash,
                                         std::cos(angle) * radius};
            triangle(sparkles, p + up * 0.12f, p - right * 0.07f - up * 0.05f,
                     p + right * 0.07f - up * 0.05f, kGold);
        }
        renderer_.set_blend(gizlet::Blend::Additive);
        renderer_.draw_triangles(sparkles, gizlet::Mat4::identity(), WHITE, false);
        submitted_triangles_ += static_cast<int>(sparkles.size() / 3);
    }
    renderer_.end();
    gfx.begin();
    gfx.clear(kInk);
    gfx.draw_target(target_.get(), 0, 0, 640, 480);
    gfx.letterbox(kInk);
    std::vector<HudRect> landmarks;
    if (!title && distance_xz(places()[5].position, game.state.player) <= 34)
    {
        Vec3 core = places()[5].position;
        core.y = game.ground_height(core.x, core.z);
        const auto right = gizlet::normalized(gizlet::cross(target - eye, {0, 1, 0}));
        const auto up = gizlet::normalized(gizlet::cross(right, target - eye));
        const auto protect = [&](Vec3 point, float radius)
        {
            const auto center = project_to_canvas(point, eye, target, width, height);
            if (!center)
            {
                return;
            }
            float horizontal = 12, vertical = 12;
            if (const auto edge =
                    project_to_canvas(point + right * radius, eye, target, width, height))
            {
                horizontal += std::abs(edge->x - center->x);
            }
            if (const auto edge =
                    project_to_canvas(point + up * radius, eye, target, width, height))
            {
                vertical += std::abs(edge->y - center->y);
            }
            landmarks.push_back(
                {center->x - horizontal, center->y - vertical, horizontal * 2, vertical * 2});
        };
        protect(core + Vec3{0, 5.99f, 1.07f}, 0.22f);
        const float turn = facility_rotor_angle(game, 5);
        for (int i = 0; i < 4; ++i)
        {
            const float angle = static_cast<float>(i) * kPi * 0.5f + turn;
            protect(core + Vec3{std::sin(angle) * 1.58f, 3.17f, std::cos(angle) * 1.58f}, 0.3f);
        }
        // 移下的目标栏也要让开人物和砾，不能用另一处遮挡代替塔灯遮挡。
        protect(game.state.player + Vec3{0, 1.65f, 0}, 0.4f);
        protect(game.state.player + Vec3{0, 0.45f, 0}, 0.4f);
        const auto facing = game.facing_direction();
        const Vec3 companion_right{-facing.z, 0, facing.x};
        Vec3 companion = game.state.player - facing * 1.1f - companion_right * 0.8f;
        const float ground = game.ground_height(companion.x, companion.z);
        companion.y = (ground > 0.2f ? ground : game.state.player.y) + 0.3f;
        protect(companion, 0.4f);
    }
    const bool important_notice = !game.notice.empty() && game.notice_time > 0;
    const bool landmark_notice =
        important_notice && game.panel == Panel::None && !landmarks.empty();
    const auto compact_notice =
        landmark_notice ? wrap_text(gfx, game.notice, 218, 0.95f) : std::vector<std::string>{};
    float companion_height = 0;
    if (game.panel == Panel::None && game.state.hints && !game.companion_notice.empty() &&
        game.companion_notice_time > 0 && game.repair_flash == 0 && !important_notice)
    {
        companion_height =
            34 + static_cast<float>(wrap_text(gfx, game.companion_notice, 218, 0.9f).size()) * 22;
    }
    // 中枢旁的重要通知占用砾栏的侧边位置，保留完整正文与修复优先级。
    const float side_height =
        landmark_notice ? static_cast<float>(compact_notice.size()) * 24 + 16 : companion_height;
    const auto hud =
        choose_hud_layout(landmarks, side_height, important_notice && !landmark_notice);
    float notice_bottom = 378;
    if (game.panel != Panel::Title)
    {
        gfx.rect(hud.goal.x, hud.goal.y, 314, 64, gizlet::rgba(24, 49, 61, 212));
        const auto goal = wrap_text(gfx, game.objective(), 292);
        for (std::size_t i = 0; i < std::min<std::size_t>(goal.size(), 2); ++i)
        {
            gfx.text(hud.goal.x + 10, hud.goal.y + 7 + static_cast<float>(i) * 24, 1, kPaper,
                     goal[i]);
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
        gfx.rect(hud.summary.x, hud.summary.y, 220, 38, gizlet::rgba(24, 49, 61, 212));
        gfx.text(hud.summary.x + 10, hud.summary.y + 8, 1, kGold, summary);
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
                const std::string text =
                    std::string{input.button_label(gizlet::Button::A)} + "  " + interaction;
                float text_scale = 1;
                auto rows = wrap_text(gfx, text, 404, text_scale);
                while (rows.size() > 2 && text_scale > 0.8f)
                {
                    text_scale = std::max(0.8f, text_scale - 0.05f);
                    rows = wrap_text(gfx, text, 404, text_scale);
                }
                // 当前文案最多两行；额外长按钮标签仍完整显示并把通知向上让开。
                const float height = std::max(62.0f, static_cast<float>(rows.size()) * 24 + 14);
                const float top = 440 - height;
                notice_bottom = std::min(notice_bottom, top - 8);
                gfx.rect(190, top, 432, height, gizlet::rgba(24, 49, 61, 224));
                for (std::size_t i = 0; i < rows.size(); ++i)
                {
                    gfx.text(204, top + 6 + static_cast<float>(i) * 24, text_scale, kGold, rows[i]);
                }
                if (game.collect_progress > 0)
                {
                    const bool bootstrap = game.target.kind == TargetKind::Node &&
                                           game.target.index >= 0 &&
                                           nodes()[game.target.index].bootstrap;
                    gfx.rect(202, 436,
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
    draw_companion_notice(game, gfx, hud.companion);
    if (game.panel != Panel::None)
    {
        draw_panel(game, gfx, input);
    }
    if (!game.notice.empty() && game.notice_time > 0)
    {
        const auto message =
            landmark_notice ? compact_notice : wrap_text(gfx, game.notice, 450, 0.95f);
        const auto count =
            landmark_notice ? message.size() : std::min<std::size_t>(message.size(), 3);
        const float top =
            landmark_notice ? hud.companion.y : notice_bottom - static_cast<float>(count) * 24 - 16;
        const float left = landmark_notice ? hud.companion.x : 82;
        gfx.rect(left, top, landmark_notice ? 242 : 476, static_cast<float>(count) * 24 + 16,
                 gizlet::rgba(24, 49, 61, 242));
        for (std::size_t i = 0; i < count; ++i)
        {
            if (landmark_notice)
            {
                gfx.text(left + 12, top + 8 + static_cast<float>(i) * 24, 0.95f, kGold, message[i]);
            }
            else
            {
                gfx.text_centered(320, top + 8 + static_cast<float>(i) * 24, 0.95f, kGold,
                                  message[i]);
            }
        }
    }
    if (debug)
    {
        char metrics[96];
        std::snprintf(metrics, sizeof(metrics), "%.1f FPS · %d calls · %d tris", fps,
                      renderer_.draw_calls(), submitted_triangles_);
        gfx.text(20, 83, 0.75f, kInk, metrics);
    }
    gfx.end();
}

int Scene::draw_calls() const
{
    return renderer_.draw_calls();
}

} // namespace energy_island

#pragma once

#include "character_geometry.hpp"
#include "camera_geometry.hpp"
#include "game.hpp"
#include "model_geometry.hpp"
#include "facility_pose.hpp"

#include <cstddef>
#include <cstdint>
#include <cmath>
#include <limits>
#include <string>
#include <span>
#include <utility>
#include <vector>

namespace energy_island
{

struct WorldPart
{
    std::string id;
    std::size_t first_triangle{}, triangle_count{};
    std::uint32_t semantic_mask{};
    bool closed{};
};

struct WorldDecor
{
    gizlet::Vec3 position;
    float scale{}, yaw{};
    bool rock{};
};

struct SupportHit
{
    bool hit{};
    float height{};
    gizlet::Vec3 normal{};
    std::size_t candidates{};
    bool solid{};
};

struct CharacterDynamicsStats
{
    CapsuleSweepStats sweep{};
    std::size_t queries{}, contacts{}, escapes{};
    float escape_distance{};
    float push_distance{};
    bool fallback{};
};

struct InteractionMount
{
    bool valid{};
    gizlet::Vec3 point{};
    std::size_t component_id{};
    std::string component_name;
};

// 世界顶点、原件范围与近景来自同一次CPU生成；不读取显示或GPU状态。
class WorldGeometry
{
  public:
    bool build(const Game &game);
    bool build_with_models(const Game &game,
                           const std::array<const ModelGeometry *, 5> &models);
    bool attach_models(const Game &game, const std::array<const ModelGeometry *, 5> &models);
    bool build_candidate(const Game &game, WorldGeometry &candidate) const;
    bool matches_models(const std::array<const ModelGeometry *, 5> &models) const
    {
        return models_attached_ && model_sources_ == models;
    }
    CapsuleMove move_dynamic(const Game &game, const FacilityPhase &begin_phase, gizlet::Vec3 begin,
                             gizlet::Vec3 end, CharacterDynamicsStats &stats,
                             std::span<const gizlet::Vec3> path = {}) const;
    bool clear_character(const Game &game, gizlet::Vec3 position, const FacilityPhase &phase,
                         CapsuleSweepStats &stats, float margin = 0) const;
    bool escape_character(const Game &game, gizlet::Vec3 &position, const FacilityPhase &phase,
                          CharacterDynamicsStats &stats) const;
    bool safe_character(const Game &game, gizlet::Vec3 position, CapsuleSweepStats &stats) const;
    InteractionMount interaction_mount(const Game &game, Target target) const;
    bool interaction_visible(const Game &game, Target target, gizlet::Vec3 position,
                             CapsuleSweepStats &stats) const;
    bool walk_segment(const Game &game, gizlet::Vec3 from, gizlet::Vec3 &to,
                      CapsuleSweepStats &stats) const;
    static int revision(const State &state);
    const std::vector<ModelVertex> &vertices() const
    {
        return vertices_;
    }
    const std::vector<ModelVertex> &near_vertices() const
    {
        return near_vertices_;
    }
    const std::vector<WorldPart> &parts() const
    {
        return parts_;
    }
    const std::vector<WorldDecor> &decor() const
    {
        return decor_;
    }
    const CharacterGeometry &character_geometry() const
    {
        return character_geometry_;
    }
    SupportHit support(gizlet::Vec3 position, float reference_y, float max_rise,
                       float max_drop) const
    {
        SupportHit result;
        if (!std::isfinite(position.x) || !std::isfinite(position.z) ||
            !std::isfinite(reference_y) || !std::isfinite(max_rise) || !std::isfinite(max_drop) ||
            max_rise < 0 || max_drop < 0)
        {
            return result;
        }
        const double x = position.x, z = position.z;
        constexpr double kEpsilon = 1e-7;
        constexpr float kMinimumX = -90, kMinimumZ = -68, kCellSize = 2;
        constexpr int kColumns = 90, kRows = 68;
        const int column = static_cast<int>(std::floor((position.x - kMinimumX) / kCellSize));
        const int row = static_cast<int>(std::floor((position.z - kMinimumZ) / kCellSize));
        if (column < 0 || column >= kColumns || row < 0 || row >= kRows)
        {
            return result;
        }
        const auto cell = static_cast<std::size_t>(row * kColumns + column);
        if (cell >= support_cells_.size())
        {
            return result;
        }
        for (const std::size_t index : support_cells_[cell])
        {
            ++result.candidates;
            const auto &triangle = support_triangles_[index];
            const auto ab = triangle.b - triangle.a;
            const auto ac = triangle.c - triangle.a;
            const auto normal = gizlet::cross(ab, ac);
            const double denominator =
                static_cast<double>(ab.x) * ac.z - static_cast<double>(ab.z) * ac.x;
            if (std::abs(denominator) <= kEpsilon)
            {
                continue;
            }
            const double dx = x - triangle.a.x, dz = z - triangle.a.z;
            const double u = (dx * ac.z - dz * ac.x) / denominator;
            const double v =
                (static_cast<double>(ab.x) * dz - static_cast<double>(ab.z) * dx) / denominator;
            if (u < -kEpsilon || v < -kEpsilon || u + v > 1 + kEpsilon)
            {
                continue;
            }
            const float height =
                triangle.a.y + static_cast<float>(u) * ab.y + static_cast<float>(v) * ac.y;
            if (height < reference_y - max_drop - 0.0001f ||
                height > reference_y + max_rise + 0.0001f)
            {
                continue;
            }
            if (!result.hit || height > result.height)
            {
                result.hit = true;
                result.height = height;
                result.normal = gizlet::normalized(normal);
                result.solid = triangle.solid;
            }
        }
        return result;
    }
    std::uint64_t digest() const
    {
        return digest_;
    }
    std::size_t terrain_end() const
    {
        return terrain_end_;
    }
    std::size_t decor_end() const
    {
        return decor_end_;
    }
    int revision() const
    {
        return revision_;
    }

  private:
    bool build_base(const Game &game, bool finalize_queries);
    struct MovingComponent;
    bool clear_dynamic_envelope(const Game &game, gizlet::Vec3 lower, gizlet::Vec3 upper,
                                float radius, CapsuleSweepStats &stats, bool shoulder = false) const;
    static std::pair<gizlet::Vec3, double> motion_bounds(const Game &game,
                                                       const MovingComponent &component);
    bool outside_motion_bounds(const Game &game, const MovingComponent &component,
                               gizlet::Vec3 lower, gizlet::Vec3 upper, float radius) const;
    CapsuleMove move_dynamic_segment(const Game &game, const FacilityPhase &begin_phase,
                                     const FacilityPhase &end_phase, gizlet::Vec3 begin,
                                     gizlet::Vec3 end, CharacterDynamicsStats &stats) const;
    std::vector<ModelVertex> vertices_, near_vertices_;
    std::vector<WorldPart> parts_;
    std::vector<WorldDecor> decor_;
    CharacterGeometry character_geometry_;
    std::vector<CharacterTriangle> character_triangles_;
    std::vector<CharacterVolume> character_volumes_;
    CharacterGeometry shoulder_geometry_;
    std::vector<CharacterTriangle> shoulder_base_triangles_;
    std::vector<CharacterVolume> shoulder_base_volumes_;
    CharacterGeometry interaction_geometry_;
    CameraGeometry interaction_rays_;
    std::vector<CharacterTriangle> interaction_base_triangles_;
    struct InteractionIdentity
    {
        std::size_t triangle{}, component{};
    };
    std::vector<InteractionIdentity> interaction_identities_;
    std::vector<InteractionIdentity> interaction_base_identities_;
    std::array<InteractionMount, kPlaceCount> interaction_mounts_{};
    // 模型由Scene或CPU探针持有，须覆盖世界及事务候选的使用期；这里只借用同源输入。
    std::array<const ModelGeometry *, 5> model_sources_{};
    bool models_attached_{};
    struct MovingComponent
    {
        int place{};
        std::string part;
        CharacterGeometry geometry;
        gizlet::Vec3 minimum{}, maximum{};
        bool bounded{};
        gizlet::Vec3 motion_center{};
        double motion_radius{};
        bool motion_bounds_ready{};
    };
    std::vector<MovingComponent> moving_components_;
    std::vector<MovingComponent> moving_shoulder_components_;
    struct MovingInteraction
    {
        int place{};
        std::string part;
        CharacterGeometry geometry;
        CameraGeometry rays;
    };
    std::vector<MovingInteraction> moving_interactions_;
    struct SupportTriangle
    {
        gizlet::Vec3 a, b, c;
        bool solid{};
    };
    std::vector<SupportTriangle> support_triangles_;
    std::vector<std::vector<std::size_t>> support_cells_;
    std::uint64_t digest_{};
    std::size_t terrain_end_{}, decor_end_{};
    int revision_{-1};
};

} // namespace energy_island

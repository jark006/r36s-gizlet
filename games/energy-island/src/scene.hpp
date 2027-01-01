#pragma once

#include "game.hpp"
#include "bob_model.hpp"
#include "camera_geometry.hpp"
#include "world_geometry.hpp"
#include "gizlet/gfx.hpp"
#include "gizlet/render3d.hpp"

#include <vector>
#include <array>

namespace energy_island
{

struct HudRect;

struct CameraView
{
    gizlet::Vec3 eye{}, target{};
    bool framed{}, blocked{};
};

struct CameraFrameStats
{
    std::size_t queries{}, nodes{}, triangles{};
    double query_us{};
};

class Scene
{
  public:
    bool init();
    void prepare(Game &game, int screen_width);
    void sync_geometry(Game &game);
    void draw(Game &game, gizlet::Gfx &gfx, const gizlet::InputDevice &input, int screen_width,
              int screen_height, float fps, bool debug);
    int draw_calls() const;
    CameraView camera_view() const
    {
        return camera_view_;
    }
    CameraFrameStats camera_stats() const
    {
        return camera_stats_;
    }
    bool ready() const
    {
        return world_.valid() && near_world_.valid() && bob_ready_ && target_ && target_->valid();
    }
    std::uint64_t world_digest() const
    {
        return world_digest_;
    }
    const CharacterGeometry &character_geometry() const
    {
        return world_geometry_.character_geometry();
    }
    int triangles() const
    {
        return triangles_;
    }
    int submitted_triangles() const
    {
        return submitted_triangles_;
    }

  private:
    void rebuild_world(Game &game);
    bool rebuild_camera_geometry(const Game &game, const std::vector<gizlet::Vertex3d> &vertices);
    float sweep_camera(const Game &game, gizlet::Vec3 begin, gizlet::Vec3 end, float radius);
    CameraView resolve_camera(const Game &game);
    void model(const gizlet::Mesh3d &mesh, gizlet::Vec3 position, gizlet::Vec3 size, Color color,
               float yaw = 0, float roll = 0, float pitch = 0);
    void draw_character(const Game &game);
    void draw_places(const Game &game);
    void draw_activity(const Game &game);
    void draw_nodes(const Game &game);
    void draw_decor(const Game &game, gizlet::Vec3 eye, gizlet::Vec3 shoulder);
    void bob(const BobModel &model, gizlet::Vec3 position, float yaw = 0, float scale = 1);
    void draw_map(const Game &game, gizlet::Gfx &gfx);
    void draw_panel(Game &game, gizlet::Gfx &gfx, const gizlet::InputDevice &input);
    void draw_companion_notice(const Game &game, gizlet::Gfx &gfx, const HudRect &bounds);

    gizlet::Render3d renderer_;
    gizlet::Mesh3d cube_, cone_, stone_, cylinder_, ring_, arrow_, world_, near_world_, sea_;
    BobModel lin_, li_, pine_, rock_, wood_, crystal_, workshop_;
    std::array<BobModel, 4> facilities_;
    std::array<BobModel, 4> memories_;
    using Decor = WorldDecor;
    std::vector<Decor> decor_;
    WorldGeometry world_geometry_;
    bool bob_ready_{};
    gizlet::RenderTargetPtr target_;
    int target_width_{}, target_height_{}, world_revision_{-1}, triangles_{};
    int near_triangles_{}, submitted_triangles_{};
    std::uint64_t world_digest_{};
    CameraGeometry camera_geometry_;
    struct CameraObstacle
    {
        int place{};
        std::string part;
        CameraGeometry geometry;
    };
    std::vector<CameraObstacle> camera_obstacles_;
    CameraView camera_view_;
    CameraFrameStats camera_stats_;
    bool camera_cached_{};
    int bound_collision_revision_{-1};
    float camera_time_{}, camera_distance_{}, camera_extra_{}, camera_lift_{};
    gizlet::Vec3 camera_player_{};
    std::uint64_t camera_epoch_{};
};

} // namespace energy_island

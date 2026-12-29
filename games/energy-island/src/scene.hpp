#pragma once

#include "game.hpp"
#include "gizlet/gfx.hpp"
#include "gizlet/render3d.hpp"

#include <vector>

namespace energy_island
{

class Scene
{
  public:
    bool init();
    void prepare(const Game &game, int screen_width);
    void draw(Game &game, gizlet::Gfx &gfx, const gizlet::InputDevice &input, int screen_width,
              int screen_height, float fps, bool debug);
    int draw_calls() const;
    bool ready() const
    {
        return world_.valid() && target_ && target_->valid();
    }
    std::uint64_t world_digest() const
    {
        return world_digest_;
    }
    int triangles() const
    {
        return triangles_;
    }

  private:
    void rebuild_world(const Game &game);
    void model(const gizlet::Mesh3d &mesh, gizlet::Vec3 position, gizlet::Vec3 size, Color color,
               float yaw = 0, float roll = 0, float pitch = 0);
    void draw_character(const Game &game);
    void draw_places(const Game &game);
    void draw_nodes(const Game &game);
    void draw_map(const Game &game, gizlet::Gfx &gfx);
    void draw_panel(Game &game, gizlet::Gfx &gfx, const gizlet::InputDevice &input);

    gizlet::Render3d renderer_;
    gizlet::Mesh3d cube_, cone_, stone_, cylinder_, ring_, world_, sea_;
    gizlet::RenderTargetPtr target_;
    int target_width_{}, target_height_{}, world_revision_{-1}, triangles_{};
    std::uint64_t world_digest_{};
};

} // namespace energy_island

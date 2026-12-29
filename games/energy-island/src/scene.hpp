#pragma once

#include "game.hpp"
#include "bob_model.hpp"
#include "gizlet/gfx.hpp"
#include "gizlet/render3d.hpp"

#include <vector>
#include <array>

namespace energy_island
{

struct HudRect;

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
        return world_.valid() && near_world_.valid() && bob_ready_ && target_ && target_->valid();
    }
    std::uint64_t world_digest() const
    {
        return world_digest_;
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
    void rebuild_world(const Game &game);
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
    struct Decor
    {
        gizlet::Vec3 position;
        float scale{}, yaw{};
        bool rock{};
    };
    std::vector<Decor> decor_;
    bool bob_ready_{};
    gizlet::RenderTargetPtr target_;
    int target_width_{}, target_height_{}, world_revision_{-1}, triangles_{};
    int near_triangles_{}, submitted_triangles_{};
    std::uint64_t world_digest_{};
};

} // namespace energy_island

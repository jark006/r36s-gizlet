#pragma once

#include "game.hpp"

#include "gizlet/clock.hpp"
#include "gizlet/gfx.hpp"
#include "gizlet/render3d.hpp"

#include <memory>
#include <string_view>
#include <vector>

namespace sdk_demo {

struct LocalizedStrings {
    std::string_view title;
    std::string_view subtitle;
    std::string_view goal;
    std::string_view result_win;
    std::string_view result_lose;
    std::string_view summary;
    std::string_view hud_hint;
    std::vector<std::string_view> help;
};

const LocalizedStrings &strings(bool chinese);

class Scene {
public:
    bool init();
    void shutdown();
    void draw(Game &game, gizlet::Gfx &gfx, const gizlet::GameMenu &menu,
              const gizlet::Clock &clock, bool show_fps);

private:
    gizlet::Render3d renderer_;
    gizlet::Mesh3d cube_;
    gizlet::RenderTargetPtr target_;
    std::vector<gizlet::Vertex3d> stream_;
};

} // namespace sdk_demo

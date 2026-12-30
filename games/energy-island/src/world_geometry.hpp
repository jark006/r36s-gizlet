#pragma once

#include "character_geometry.hpp"
#include "game.hpp"
#include "model_geometry.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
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

// 世界顶点、原件范围与近景来自同一次CPU生成；不读取显示或GPU状态。
class WorldGeometry
{
  public:
    bool build(const Game &game);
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
    std::vector<ModelVertex> vertices_, near_vertices_;
    std::vector<WorldPart> parts_;
    std::vector<WorldDecor> decor_;
    CharacterGeometry character_geometry_;
    std::uint64_t digest_{};
    std::size_t terrain_end_{}, decor_end_{};
    int revision_{-1};
};

} // namespace energy_island

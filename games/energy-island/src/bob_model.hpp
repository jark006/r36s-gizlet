#pragma once

#include "gizlet/render3d.hpp"

#include <string>
#include <vector>

namespace energy_island
{
struct BobPart
{
    std::string name;
    std::vector<gizlet::Vertex3d> vertices;
    gizlet::Mesh3d mesh;
};

class BobModel
{
  public:
    bool load(gizlet::Render3d &renderer, const std::string &path);
    const std::vector<BobPart> &parts() const
    {
        return parts_;
    }
    int triangles() const
    {
        return triangles_;
    }

  private:
    std::vector<BobPart> parts_;
    int triangles_{};
};
} // namespace energy_island

#pragma once

#include "gizlet/render3d.hpp"
#include "model_geometry.hpp"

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
    const ModelGeometry &geometry() const
    {
        return geometry_;
    }
    gizlet::Vec3 bounds_min() const
    {
        return bounds_min_;
    }
    gizlet::Vec3 bounds_max() const
    {
        return bounds_max_;
    }

  private:
    std::vector<BobPart> parts_;
    ModelGeometry geometry_;
    int triangles_{};
    gizlet::Vec3 bounds_min_{}, bounds_max_{};
};
} // namespace energy_island

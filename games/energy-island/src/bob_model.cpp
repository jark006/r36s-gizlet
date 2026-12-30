#include "bob_model.hpp"

#include <utility>

namespace energy_island
{
bool BobModel::load(gizlet::Render3d &renderer, const std::string &path)
{
    ModelGeometry geometry;
    if (!geometry.load(path))
    {
        return false;
    }
    std::vector<BobPart> candidate;
    candidate.reserve(geometry.parts().size());
    for (const auto &source : geometry.parts())
    {
        BobPart part;
        part.name = source.name;
        part.vertices.reserve(source.vertices.size());
        for (const auto &v : source.vertices)
        {
            part.vertices.push_back({v.x, v.y, v.z, v.nx, v.ny, v.nz, v.r, v.g, v.b});
        }
        if (!renderer.upload_mesh(part.vertices, part.mesh))
        {
            return false;
        }
        candidate.push_back(std::move(part));
    }
    const auto minimum = geometry.bounds_min(), maximum = geometry.bounds_max();
    triangles_ = geometry.triangles();
    bounds_min_ = {minimum.x, minimum.y, minimum.z};
    bounds_max_ = {maximum.x, maximum.y, maximum.z};
    parts_ = std::move(candidate);
    geometry_ = std::move(geometry);
    return true;
}
} // namespace energy_island

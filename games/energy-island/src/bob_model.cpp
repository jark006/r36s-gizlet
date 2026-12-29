#include "bob_model.hpp"

#include <array>
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <limits>
#include <set>

namespace energy_island
{
bool BobModel::load(gizlet::Render3d &renderer, const std::string &path)
{
    static_assert(sizeof(gizlet::Vertex3d) == 9 * sizeof(float));
    static_assert(std::endian::native == std::endian::little);
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    if (!input || input.tellg() > 16 * 1024 * 1024)
    {
        return false;
    }
    input.seekg(0);
    std::array<char, 8> magic{};
    input.read(magic.data(), magic.size());
    std::uint32_t count{};
    input.read(reinterpret_cast<char *>(&count), sizeof(count));
    if (!input || std::memcmp(magic.data(), "EIMODEL1", 8) != 0 || count == 0 || count > 32)
    {
        return false;
    }
    std::vector<BobPart> candidate;
    std::set<std::string> names;
    int triangles = 0;
    constexpr float limit = std::numeric_limits<float>::max();
    gizlet::Vec3 bounds_min{limit, limit, limit}, bounds_max{-limit, -limit, -limit};
    for (std::uint32_t index = 0; index < count; ++index)
    {
        std::uint32_t name_size{}, vertex_count{};
        input.read(reinterpret_cast<char *>(&name_size), sizeof(name_size));
        input.read(reinterpret_cast<char *>(&vertex_count), sizeof(vertex_count));
        if (!input || name_size == 0 || name_size >= 128 || vertex_count == 0 ||
            vertex_count > 200000 || vertex_count % 3 != 0)
        {
            return false;
        }
        BobPart part;
        part.name.resize(name_size);
        part.vertices.resize(vertex_count);
        input.read(part.name.data(), name_size);
        input.read(reinterpret_cast<char *>(part.vertices.data()),
                   static_cast<std::streamsize>(vertex_count * sizeof(gizlet::Vertex3d)));
        if (!input || !names.insert(part.name).second ||
            !std::all_of(part.name.begin(), part.name.end(), [](unsigned char c)
                         { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; }))
        {
            return false;
        }
        for (const auto &v : part.vertices)
        {
            const std::array values{v.x, v.y, v.z, v.nx, v.ny, v.nz, v.r, v.g, v.b};
            for (float value : values)
            {
                if (!std::isfinite(value))
                {
                    return false;
                }
            }
            const float normal = v.nx * v.nx + v.ny * v.ny + v.nz * v.nz;
            if (std::abs(v.x) >= 512 || std::abs(v.y) >= 512 || std::abs(v.z) >= 512 ||
                normal < 0.8f || normal > 1.2f || v.r < 0 || v.r > 1 || v.g < 0 || v.g > 1 ||
                v.b < 0 || v.b > 1)
            {
                return false;
            }
            bounds_min.x = std::min(bounds_min.x, v.x);
            bounds_min.y = std::min(bounds_min.y, v.y);
            bounds_min.z = std::min(bounds_min.z, v.z);
            bounds_max.x = std::max(bounds_max.x, v.x);
            bounds_max.y = std::max(bounds_max.y, v.y);
            bounds_max.z = std::max(bounds_max.z, v.z);
        }
        triangles += static_cast<int>(vertex_count / 3);
        candidate.push_back(std::move(part));
    }
    if (input.peek() != std::ifstream::traits_type::eof())
    {
        return false;
    }
    for (auto &part : candidate)
    {
        if (!renderer.upload_mesh(part.vertices, part.mesh))
        {
            return false;
        }
    }
    parts_ = std::move(candidate);
    triangles_ = triangles;
    bounds_min_ = bounds_min;
    bounds_max_ = bounds_max;
    return true;
}
} // namespace energy_island

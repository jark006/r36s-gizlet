#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace energy_island
{
// CPU几何不包含渲染对象；同一顶点数据供上传与空间查询使用。
struct ModelVertex
{
    float x, y, z, nx, ny, nz, r, g, b;
};

struct ModelPoint
{
    float x{}, y{}, z{};
};

inline constexpr std::uint32_t kGeometryCamera = 1;
inline constexpr std::uint32_t kGeometryCharacter = 2;
inline constexpr std::uint32_t kGeometrySupport = 4;
inline constexpr std::uint32_t kGeometryInteraction = 8;
inline constexpr std::uint32_t kGeometryVolume = 16;

struct ModelPart
{
    std::string name;
    std::vector<ModelVertex> vertices;
};

struct ModelComponent
{
    std::uint32_t group{}, node_index{}, primitive_index{}, component_index{};
    std::string node_name;
    std::uint32_t primitive_first{}, primitive_count{}, semantic_mask{};
    bool closed{};
    // 索引指向group中的三角；一个源primitive可包含多个独立闭合原件。
    std::vector<std::uint32_t> triangle_indices;
};

class ModelGeometry
{
  public:
    // .eim.geom必需且绑定EIM SHA256；任何错误均保留原对象。
    bool load(const std::string &path);
    const std::vector<ModelPart> &parts() const
    {
        return parts_;
    }
    const std::vector<ModelComponent> &components() const
    {
        return components_;
    }
    int triangles() const
    {
        return triangles_;
    }
    ModelPoint bounds_min() const
    {
        return bounds_min_;
    }
    ModelPoint bounds_max() const
    {
        return bounds_max_;
    }
    const std::string &model_name() const
    {
        return model_name_;
    }

  private:
    std::vector<ModelPart> parts_;
    std::vector<ModelComponent> components_;
    int triangles_{};
    ModelPoint bounds_min_{}, bounds_max_{};
    std::string model_name_;
};
} // namespace energy_island

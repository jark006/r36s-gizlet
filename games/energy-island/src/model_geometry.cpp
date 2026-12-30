#include "model_geometry.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstring>
#include <fstream>
#include <filesystem>
#include <limits>
#include <map>
#include <numeric>
#include <set>
#include <span>
#include <tuple>

namespace energy_island
{
namespace
{
using Bytes = std::vector<unsigned char>;
using Position = std::array<float, 3>;
using Edge = std::pair<Position, Position>;

bool read_file(const std::string &path, Bytes &data)
{
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    const auto size = input.tellg();
    if (!input || size <= 0 || size > 16 * 1024 * 1024)
    {
        return false;
    }
    data.resize(static_cast<std::size_t>(size));
    input.seekg(0);
    input.read(reinterpret_cast<char *>(data.data()), size);
    return static_cast<bool>(input);
}

struct Reader
{
    const Bytes &data;
    std::size_t offset{};
    bool valid{true};

    bool read(void *destination, std::size_t size)
    {
        if (!valid || size > data.size() - offset)
        {
            valid = false;
            return false;
        }
        std::memcpy(destination, data.data() + offset, size);
        offset += size;
        return true;
    }

    std::uint32_t integer()
    {
        std::uint32_t value{};
        read(&value, sizeof(value));
        return value;
    }

    std::string string(bool hyphen = false)
    {
        const auto size = integer();
        if (!valid || size == 0 || size >= 128)
        {
            valid = false;
            return {};
        }
        std::string result(size, '\0');
        if (!read(result.data(), size) || !std::all_of(result.begin(), result.end(),
                                                       [hyphen](unsigned char c)
                                                       {
                                                           return (c >= 'a' && c <= 'z') ||
                                                                  (c >= '0' && c <= '9') ||
                                                                  c == '_' || (hyphen && c == '-');
                                                       }))
        {
            valid = false;
            return {};
        }
        return result;
    }
};

// SHA256只用于只读资源绑定，不依赖平台加密库或渲染器。
std::array<unsigned char, 32> sha256(const Bytes &source)
{
    constexpr std::array<std::uint32_t, 64> constants{
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4,
        0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe,
        0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f,
        0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7,
        0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc,
        0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b,
        0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116,
        0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7,
        0xc67178f2};
    std::array<std::uint32_t, 8> state{0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                                       0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    Bytes bytes(source);
    bytes.push_back(0x80);
    while (bytes.size() % 64 != 56)
    {
        bytes.push_back(0);
    }
    const auto bits = static_cast<std::uint64_t>(source.size()) * 8;
    for (int index = 7; index >= 0; --index)
    {
        bytes.push_back(static_cast<unsigned char>(bits >> (index * 8)));
    }
    for (std::size_t offset = 0; offset < bytes.size(); offset += 64)
    {
        std::array<std::uint32_t, 64> words{};
        for (std::size_t index = 0; index < 16; ++index)
        {
            const auto at = offset + index * 4;
            words[index] = static_cast<std::uint32_t>(bytes[at]) << 24 |
                           static_cast<std::uint32_t>(bytes[at + 1]) << 16 |
                           static_cast<std::uint32_t>(bytes[at + 2]) << 8 | bytes[at + 3];
        }
        for (std::size_t index = 16; index < words.size(); ++index)
        {
            const auto a = words[index - 15], b = words[index - 2];
            words[index] = words[index - 16] + (std::rotr(a, 7) ^ std::rotr(a, 18) ^ (a >> 3)) +
                           words[index - 7] + (std::rotr(b, 17) ^ std::rotr(b, 19) ^ (b >> 10));
        }
        auto work = state;
        for (std::size_t index = 0; index < words.size(); ++index)
        {
            const auto a = work[0], e = work[4];
            const auto t1 = work[7] + (std::rotr(e, 6) ^ std::rotr(e, 11) ^ std::rotr(e, 25)) +
                            ((e & work[5]) ^ (~e & work[6])) + constants[index] + words[index];
            const auto t2 = (std::rotr(a, 2) ^ std::rotr(a, 13) ^ std::rotr(a, 22)) +
                            ((a & work[1]) ^ (a & work[2]) ^ (work[1] & work[2]));
            for (std::size_t shift = 7; shift > 0; --shift)
            {
                work[shift] = work[shift - 1];
            }
            work[4] += t1;
            work[0] = t1 + t2;
        }
        for (std::size_t index = 0; index < state.size(); ++index)
        {
            state[index] += work[index];
        }
    }
    std::array<unsigned char, 32> result{};
    for (std::size_t index = 0; index < state.size(); ++index)
    {
        for (std::size_t byte = 0; byte < 4; ++byte)
        {
            result[index * 4 + byte] = static_cast<unsigned char>(state[index] >> (24 - byte * 8));
        }
    }
    return result;
}

std::uint32_t semantics(const std::string &model, const std::string &name, const std::string &group,
                        bool closed)
{
    const std::set<std::string> facilities{"workshop", "sun-garden", "windmill", "tide-gate",
                                           "island-core"};
    if (!facilities.contains(model) || group == "water")
    {
        return 0;
    }
    const auto detail = name.substr(name.find("__") + 2);
    constexpr std::array fine{
        "plant_",          "seed_label",    "rope",       "cable",          "needle",
        "chain",           "hammer",        "wrench",     "driver",         "tool_hook",
        "waterlevel_mark", "service_rivet", "gauge_face", "instrument_dial"};
    std::uint32_t mask = kGeometryCamera | kGeometryInteraction;
    if (std::none_of(fine.begin(), fine.end(), [&detail](const char *word)
                     { return detail.find(word) != std::string::npos; }))
    {
        mask |= kGeometryCharacter;
        if (group == "core")
        {
            mask |= kGeometrySupport;
        }
        if (closed)
        {
            mask |= kGeometryVolume;
        }
    }
    return mask;
}

struct Topology
{
    std::vector<std::uint32_t> indices;
    bool closed{};
};

std::vector<Topology> topology(const ModelPart &part, std::uint32_t first, std::uint32_t count)
{
    std::vector<std::uint32_t> parent(count);
    std::iota(parent.begin(), parent.end(), 0);
    const auto root = [&parent](std::uint32_t index)
    {
        while (parent[index] != index)
        {
            parent[index] = parent[parent[index]];
            index = parent[index];
        }
        return index;
    };
    std::map<Edge, std::vector<std::pair<std::uint32_t, bool>>> edges;
    for (std::uint32_t index = 0; index < count; ++index)
    {
        std::array<Position, 3> triangle{};
        for (std::size_t corner = 0; corner < 3; ++corner)
        {
            const auto &v = part.vertices[(first + index) * 3 + corner];
            triangle[corner] = {v.x, v.y, v.z};
        }
        for (std::size_t corner = 0; corner < 3; ++corner)
        {
            const auto a = triangle[corner], b = triangle[(corner + 1) % 3];
            auto &members = edges[{std::min(a, b), std::max(a, b)}];
            if (!members.empty())
            {
                parent[root(index)] = root(members.front().first);
            }
            members.emplace_back(index, a < b);
        }
    }
    std::map<std::uint32_t, Topology> components;
    for (std::uint32_t index = 0; index < count; ++index)
    {
        components[root(index)].indices.push_back(first + index);
    }
    for (auto &[id, component] : components)
    {
        (void)id;
        component.closed = true;
    }
    for (const auto &[edge, members] : edges)
    {
        components[root(members.front().first)].closed &= edge.first != edge.second &&
                                                          members.size() == 2 &&
                                                          members[0].second != members[1].second;
    }
    for (auto &[id, component] : components)
    {
        (void)id;
        bool closed = component.closed;
        double volume = 0;
        for (auto index : component.indices)
        {
            const auto &a = part.vertices[index * 3], &b = part.vertices[index * 3 + 1],
                       &c = part.vertices[index * 3 + 2];
            const std::array<double, 3> ab{b.x - double(a.x), b.y - double(a.y), b.z - double(a.z)},
                ac{c.x - double(a.x), c.y - double(a.y), c.z - double(a.z)};
            const std::array area{ab[1] * ac[2] - ab[2] * ac[1], ab[2] * ac[0] - ab[0] * ac[2],
                                  ab[0] * ac[1] - ab[1] * ac[0]};
            closed &= area[0] * area[0] + area[1] * area[1] + area[2] * area[2] > 1e-24;
            volume += double(a.x) * (double(b.y) * c.z - double(b.z) * c.y) +
                      double(a.y) * (double(b.z) * c.x - double(b.x) * c.z) +
                      double(a.z) * (double(b.x) * c.y - double(b.y) * c.x);
        }
        component.closed = closed && std::abs(volume) > 1e-15;
    }
    std::vector<Topology> result;
    for (auto &[id, component] : components)
    {
        (void)id;
        result.push_back(std::move(component));
    }
    std::sort(result.begin(), result.end(), [](const Topology &a, const Topology &b)
              { return a.indices.front() < b.indices.front(); });
    return result;
}
} // namespace

bool ModelGeometry::load(const std::string &path)
{
    static_assert(sizeof(ModelVertex) == 9 * sizeof(float));
    static_assert(std::endian::native == std::endian::little);
    Bytes bytes, metadata;
    if (!read_file(path, bytes) || !read_file(path + ".geom", metadata))
    {
        return false;
    }
    Reader input{bytes};
    std::array<char, 8> magic{};
    input.read(magic.data(), magic.size());
    const auto count = input.integer();
    if (!input.valid || std::memcmp(magic.data(), "EIMODEL1", 8) != 0 || count == 0 || count > 32)
    {
        return false;
    }
    ModelGeometry candidate;
    std::set<std::string> names;
    constexpr float limit = std::numeric_limits<float>::max();
    candidate.bounds_min_ = {limit, limit, limit};
    candidate.bounds_max_ = {-limit, -limit, -limit};
    for (std::uint32_t index = 0; index < count; ++index)
    {
        const auto name_size = input.integer(), vertex_count = input.integer();
        if (!input.valid || name_size == 0 || name_size >= 128 || vertex_count == 0 ||
            vertex_count > 200000 || vertex_count % 3 != 0 ||
            name_size + static_cast<std::size_t>(vertex_count) * sizeof(ModelVertex) >
                bytes.size() - input.offset)
        {
            return false;
        }
        ModelPart part;
        part.name.resize(name_size);
        part.vertices.resize(vertex_count);
        input.read(part.name.data(), name_size);
        input.read(part.vertices.data(), vertex_count * sizeof(ModelVertex));
        if (!input.valid || !names.insert(part.name).second ||
            !std::all_of(part.name.begin(), part.name.end(), [](unsigned char c)
                         { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; }))
        {
            return false;
        }
        for (const auto &v : part.vertices)
        {
            const std::array values{v.x, v.y, v.z, v.nx, v.ny, v.nz, v.r, v.g, v.b};
            const auto normal = v.nx * v.nx + v.ny * v.ny + v.nz * v.nz;
            if (!std::all_of(values.begin(), values.end(),
                             [](float value) { return std::isfinite(value); }) ||
                std::abs(v.x) >= 512 || std::abs(v.y) >= 512 || std::abs(v.z) >= 512 ||
                normal < 0.8f || normal > 1.2f || v.r < 0 || v.r > 1 || v.g < 0 || v.g > 1 ||
                v.b < 0 || v.b > 1)
            {
                return false;
            }
            candidate.bounds_min_.x = std::min(candidate.bounds_min_.x, v.x);
            candidate.bounds_min_.y = std::min(candidate.bounds_min_.y, v.y);
            candidate.bounds_min_.z = std::min(candidate.bounds_min_.z, v.z);
            candidate.bounds_max_.x = std::max(candidate.bounds_max_.x, v.x);
            candidate.bounds_max_.y = std::max(candidate.bounds_max_.y, v.y);
            candidate.bounds_max_.z = std::max(candidate.bounds_max_.z, v.z);
        }
        candidate.triangles_ += static_cast<int>(vertex_count / 3);
        candidate.parts_.push_back(std::move(part));
    }
    if (input.offset != bytes.size())
    {
        return false;
    }
    Reader geometry{metadata};
    geometry.read(magic.data(), magic.size());
    std::array<unsigned char, 32> metadata_digest{};
    geometry.read(metadata_digest.data(), metadata_digest.size());
    if (!geometry.valid || std::memcmp(magic.data(), "EIGEOM1\0", 8) != 0 ||
        metadata_digest != sha256(Bytes(metadata.begin() + 40, metadata.end())))
    {
        return false;
    }
    std::array<unsigned char, 32> digest{};
    geometry.read(digest.data(), digest.size());
    candidate.model_name_ = geometry.string(true);
    const auto component_count = geometry.integer();
    if (!geometry.valid || digest != sha256(bytes) ||
        candidate.model_name_ != std::filesystem::path(path).stem().string() ||
        component_count == 0 || component_count > static_cast<unsigned>(candidate.triangles_))
    {
        return false;
    }
    std::vector<std::vector<bool>> covered;
    for (const auto &part : candidate.parts_)
    {
        covered.emplace_back(part.vertices.size() / 3, false);
    }
    using Primitive = std::tuple<std::uint32_t, std::uint32_t, std::uint32_t>;
    std::map<Primitive, std::vector<std::size_t>> primitives;
    std::map<std::uint32_t, std::pair<std::uint32_t, std::string>> nodes;
    std::set<std::string> node_names;
    for (std::uint32_t index = 0; index < component_count; ++index)
    {
        ModelComponent component;
        component.group = geometry.integer();
        component.node_index = geometry.integer();
        component.primitive_index = geometry.integer();
        component.component_index = geometry.integer();
        component.primitive_first = geometry.integer();
        component.primitive_count = geometry.integer();
        component.semantic_mask = geometry.integer();
        const auto closed = geometry.integer();
        component.closed = closed != 0;
        component.node_name = geometry.string();
        const auto triangle_count = geometry.integer();
        if (!geometry.valid || component.group >= count || closed > 1 || triangle_count == 0 ||
            triangle_count > covered[component.group].size() || component.node_index > 65535 ||
            component.primitive_index > 65535 || component.primitive_count == 0 ||
            component.primitive_first >= covered[component.group].size() ||
            component.primitive_count >
                covered[component.group].size() - component.primitive_first ||
            !component.node_name.starts_with(candidate.parts_[component.group].name + "__") ||
            component.node_name.size() <= candidate.parts_[component.group].name.size() + 2 ||
            component.semantic_mask != semantics(candidate.model_name_, component.node_name,
                                                 candidate.parts_[component.group].name,
                                                 component.closed) ||
            triangle_count * sizeof(std::uint32_t) > metadata.size() - geometry.offset)
        {
            return false;
        }
        const auto identity = std::pair{component.group, component.node_name};
        auto [node, inserted] = nodes.emplace(component.node_index, identity);
        if (node->second != identity ||
            (inserted && !node_names.insert(component.node_name).second))
        {
            return false;
        }
        component.triangle_indices.resize(triangle_count);
        for (auto &triangle : component.triangle_indices)
        {
            triangle = geometry.integer();
            if (!geometry.valid || triangle < component.primitive_first ||
                triangle - component.primitive_first >= component.primitive_count ||
                covered[component.group][triangle])
            {
                return false;
            }
            covered[component.group][triangle] = true;
        }
        if (!std::is_sorted(component.triangle_indices.begin(), component.triangle_indices.end()))
        {
            return false;
        }
        primitives[{component.group, component.node_index, component.primitive_index}].push_back(
            candidate.components_.size());
        candidate.components_.push_back(std::move(component));
    }
    if (!geometry.valid || geometry.offset != metadata.size() ||
        std::any_of(covered.begin(), covered.end(), [](const auto &group)
                    { return std::find(group.begin(), group.end(), false) != group.end(); }))
    {
        return false;
    }
    for (const auto &[key, indices] : primitives)
    {
        (void)key;
        const auto &first = candidate.components_[indices.front()];
        const auto actual =
            topology(candidate.parts_[first.group], first.primitive_first, first.primitive_count);
        if (actual.size() != indices.size())
        {
            return false;
        }
        for (std::size_t index = 0; index < indices.size(); ++index)
        {
            const auto &component = candidate.components_[indices[index]];
            if (component.primitive_first != first.primitive_first ||
                component.primitive_count != first.primitive_count ||
                component.component_index != index || component.closed != actual[index].closed ||
                component.triangle_indices != actual[index].indices)
            {
                return false;
            }
        }
    }
    *this = std::move(candidate);
    return true;
}
} // namespace energy_island

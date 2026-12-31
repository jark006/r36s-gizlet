#include "content.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace energy_island
{

const std::array<PlaceDef, kPlaceCount> &places()
{
    static const std::array<PlaceDef, kPlaceCount> value{
        {{"landing_workshop", "旧渡口", "Landing workshop", {-12, 0, 36}, {}},
         {"meadow_camp", "草甸营地", "Meadow camp", {0, 0, 4}, {}},
         {"sun_garden", "向阳育苗场", "Sun garden", {-36, 0, -12}, {4, 2, 0, 1, 1}},
         {"wind_crossing", "风轮渡桥", "Wind crossing", {38, 0, -26}, {3, 4, 0, 1, 2}},
         {"tide_gate", "潮汐水闸", "Tidal gate", {38, 0, 24}, {2, 5, 0, 1, 2}},
         {"island_core", "山脊中枢", "Island core", {0, 0, -42}, {0, 6, 0, 2, 3}}}};
    return value;
}

float distance_xz(gizlet::Vec3 a, gizlet::Vec3 b)
{
    return std::hypot(a.x - b.x, a.z - b.z);
}

bool on_island(float x, float z)
{
    return std::isfinite(x) && std::isfinite(z) && x * x / (88 * 88) + z * z / (65 * 65) < 0.99f;
}

namespace
{
float natural_height(float x, float z)
{
    const float north = std::exp(-((z + 39) * (z + 39) / 280 + x * x / 3200));
    return 2.0f + 1.1f * std::sin(x * 0.063f) * std::cos(z * 0.055f) + north * 9.0f;
}

float segment_distance(float x, float z, gizlet::Vec3 a, gizlet::Vec3 b)
{
    const float dx = b.x - a.x, dz = b.z - a.z;
    const float t = std::clamp(((x - a.x) * dx + (z - a.z) * dz) / (dx * dx + dz * dz), 0.0f, 1.0f);
    return std::hypot(x - a.x - t * dx, z - a.z - t * dz);
}
} // namespace

float base_height(float x, float z)
{
    float height = natural_height(x, z);
    // 仅缓存六个固定地点的自然高度，保留原来的顺序与全部乘加。
    static const std::array<float, kPlaceCount> place_heights = []
    {
        std::array<float, kPlaceCount> values{};
        for (std::size_t i = 0; i < values.size(); ++i)
        {
            const auto &position = places()[i].position;
            // Web编译期数学折叠可能与运行库差一位；只在首次缓存时强制运行时计算。
            volatile float place_x = position.x;
            volatile float place_z = position.z;
            values[i] = natural_height(place_x, place_z);
        }
        return values;
    }();
    for (std::size_t i = 0; i < places().size(); ++i)
    {
        const auto &place = places()[i];
        const float distance = std::hypot(x - place.position.x, z - place.position.z);
        const float weight = std::clamp((7.0f - distance) / 3.0f, 0.0f, 1.0f);
        height =
            height * (1.0f - weight) + place_heights[i] * weight;
    }
    const float radius = std::sqrt(x * x / (88 * 88) + z * z / (65 * 65));
    const float coast = std::clamp((radius - 0.78f) / 0.24f, 0.0f, 1.0f);
    return height * (1.0f - coast) - 2.0f * coast;
}

float path_distance(float x, float z)
{
    float distance = 1000;
    const auto &p = places();
    for (int i = 0; i < kPlaceCount; ++i)
    {
        if (i == 1)
        {
            continue;
        }
        distance = std::min(distance, segment_distance(x, z, p[1].position, p[i].position));
    }
    return distance;
}

const std::vector<NodeDef> &nodes()
{
    static const std::vector<NodeDef> value = []
    {
        std::vector<NodeDef> result;
        result.push_back({"bootstrap_wood", Item::Wood, {-16, 0, 35}, true, Place::Landing});
        result.push_back({"bootstrap_stone", Item::Stone, {-12, 0, 40}, true, Place::Landing});
        result.push_back({"bootstrap_crystal", Item::Crystal, {-8, 0, 35}, true, Place::Landing});
        for (int route = 0; route < kPlaceCount; ++route)
        {
            if (route == 1)
            {
                continue;
            }
            const auto a = places()[1].position, b = places()[route].position;
            const float dx = b.x - a.x, dz = b.z - a.z, magnitude = std::hypot(dx, dz);
            for (int index = 0; index < 10; ++index)
            {
                const float t = 0.15f + static_cast<float>(index) * 0.065f;
                const float side =
                    (index % 2 == 0 ? -1 : 1) * (3.0f + static_cast<float>(index % 3));
                const float x = a.x + t * dx - dz / magnitude * side;
                const float z = a.z + t * dz + dx / magnitude * side;
                Item item = static_cast<Item>(index % 3);
                if (route == 2 && index % 2 == 0)
                {
                    item = Item::Wood;
                }
                else if (route == 4 && index % 2 == 0)
                {
                    item = Item::Crystal;
                }
                char id[48];
                std::snprintf(id, sizeof(id), "route_%d_node_%02d", route, index);
                result.push_back({id, item, {x, 0, z}, false, static_cast<Place>(route)});
            }
        }
        result.push_back({"wetland_crystal_bonus", Item::Crystal, {46, 0, 8}, false, Place::Tide});
        return result;
    }();
    return value;
}

const std::array<RecordDef, 4> &records()
{
    static const std::array<RecordDef, 4> value{
        {{"memory_seed",
          "留下的种子",
          "Seeds for tomorrow",
          "护苗者把种子收在阴凉处。\n“苗床也需要它自己的余量。\n等水回来，就能再种下希望。”",
          "The gardener kept seeds in the shade.\nEach seedbed needs a reserve of its own.\nWhen water returns, hope can take root.",
          {-43, 0, -8},
          Place::Sun},
         {"memory_chime",
          "沉默的风铃",
          "The quiet chime",
          "工匠在观风处留下了铜铃。\n“桥开了，也要让回去的路留着。”\n风没有离开，轮片只是等待修理。",
          "A craftsperson left a copper chime.\nWhen the bridge opens, keep a way home.\nThe wind never left. The blades need care.",
          {45, 0, -22},
          Place::Wind},
         {"memory_tide",
          "给下一班看护者",
          "For the next keeper",
          "刻度柱的旧水位高于现在。\n中枢曾抽走这里的储备。\n看护者写道：“先照顾眼前的水。”",
          "The old water mark stands above this pool.\nThe core once drained its reserves.\nCare for the water in front of you first.",
          {46, 0, 17},
          Place::Tide},
         {"memory_home",
          "最后一张路标",
          "A sign pointing home",
          "这块路标朝向渡口，而非中枢。\n蓝绳通向救援船。\n“回来的人，先把工具晾干。\n手摇台还能用，我们都在等你。”",
          "This sign points to the landing, not the core.\nBlue rope led everyone to the rescue boat.\nDry your tools first. The hand bench still works.\nWe are waiting for you.",
          {-21, 0, 25},
          Place::Landing}}};
    return value;
}

const std::array<HazardDef, 2> &hazards()
{
    static const std::array<HazardDef, 2> value{{{{30, 0, -14}, 2.6f}, {{46, 0, 8}, 2.6f}}};
    return value;
}

std::string_view item_name(Item item, bool chinese)
{
    static constexpr std::array<std::string_view, kItemCount> zh{"木料", "石料", "潮晶", "支架",
                                                                 "导线"};
    static constexpr std::array<std::string_view, kItemCount> en{"Wood", "Stone", "Crystal",
                                                                 "Brace", "Wire"};
    const int index = static_cast<int>(item);
    return index >= 0 && index < kItemCount ? (chinese ? zh[index] : en[index]) : "?";
}

std::string_view boost_name(Boost boost, bool chinese)
{
    static constexpr std::array<std::string_view, kBoostCount> zh{"工作台增产", "苗圃补给",
                                                                  "风路接驳", "潮闸勘测"};
    static constexpr std::array<std::string_view, kBoostCount> en{
        "Workshop yield", "Garden regrowth", "Wind shuttle", "Tidal survey"};
    const int index = static_cast<int>(boost);
    return index >= 0 && index < kBoostCount ? (chinese ? zh[index] : en[index]) : "?";
}

} // namespace energy_island

#pragma once

#include "gizlet/math3d.hpp"

#include <array>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace energy_island
{

enum class Item : int
{
    Wood,
    Stone,
    Crystal,
    Brace,
    Wire,
    Count
};
enum class Place : int
{
    Landing,
    Meadow,
    Sun,
    Wind,
    Tide,
    Core,
    Count
};
enum class Boost : int
{
    Workshop,
    Garden,
    Wind,
    Tide,
    Count
};
constexpr int kItemCount = 5;
constexpr int kPlaceCount = 6;
constexpr int kBoostCount = 4;
using Inventory = std::array<int, kItemCount>;

struct PlaceDef
{
    std::string_view id, zh, en;
    gizlet::Vec3 position;
    Inventory cost;
};
struct NodeDef
{
    std::string id;
    Item item;
    gizlet::Vec3 position;
    bool bootstrap{};
    Place region{Place::Meadow};
};
struct RecordDef
{
    std::string_view id, zh, en, text_zh, text_en;
    gizlet::Vec3 position;
    Place region;
};
struct HazardDef
{
    gizlet::Vec3 position;
    float radius;
};

const std::array<PlaceDef, kPlaceCount> &places();
const std::vector<NodeDef> &nodes();
const std::array<RecordDef, 4> &records();
const std::array<HazardDef, 2> &hazards();
std::string_view item_name(Item item, bool chinese);
std::string_view boost_name(Boost boost, bool chinese);
float base_height(float x, float z);
bool on_island(float x, float z);
float distance_xz(gizlet::Vec3 a, gizlet::Vec3 b);
float path_distance(float x, float z);

} // namespace energy_island

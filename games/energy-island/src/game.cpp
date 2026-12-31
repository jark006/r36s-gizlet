#include "game.hpp"

#include "character_geometry.hpp"
#include "world_geometry.hpp"
#include "performance.hpp"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>

namespace energy_island
{
namespace
{

constexpr float kPi = 3.14159265358979323846f;
constexpr float kCharacterRadius = 0.28f;
constexpr float kCharacterHeight = 1.72f;
constexpr std::array<std::string_view, kItemCount> kItemIds{"wood", "stone", "crystal", "brace",
                                                            "wire"};
constexpr std::array<std::string_view, kBoostCount> kBoostIds{"workshop", "garden", "wind", "tide"};

std::string localized(const Game &game, std::string_view zh, std::string_view en)
{
    return std::string(game.chinese ? zh : en);
}

bool source(int index)
{
    return index >= 2 && index <= 4;
}
float world_height(const State &state, float x, float z)
{
    if (!state.places[3].repaired && x >= 14 && x <= 27 && z >= -38 && z <= -28)
    {
        return -2.0f;
    }
    if (!state.places[4].repaired && x >= 6 && x <= 22 && z >= 28 && z <= 35)
    {
        return -1.8f;
    }
    return base_height(x, z);
}
bool boost_available(const State &state, int index)
{
    return index == 0 ? state.places[0].discovered
                      : index >= 1 && index < kBoostCount && state.places[index + 1].repaired;
}

bool commit_state(Game &game, State candidate)
{
    if (game.state.generation >= std::numeric_limits<std::uint64_t>::max() - 1)
    {
        return false;
    }
    candidate.generation = game.state.generation + 1;
    if (!game.valid_state(candidate))
    {
        return false;
    }
    game.state = std::move(candidate);
    game.save_requested = true;
    return true;
}

int facility_place(const Game &game)
{
    return game.target.kind == TargetKind::Place ? game.target.index : game.tab;
}

std::vector<int> return_targets(const Game &game)
{
    std::vector<int> result{game.state.last_safe};
    if (game.active_boosts()[2])
    {
        for (const int index : {0, 3})
        {
            if (game.state.places[index].discovered &&
                std::find(result.begin(), result.end(), index) == result.end())
            {
                result.push_back(index);
            }
        }
    }
    return result;
}

std::uint64_t checksum(std::string_view text)
{
    std::uint64_t value = 14695981039346656037ull;
    for (const unsigned char byte : text)
    {
        value ^= byte;
        value *= 1099511628211ull;
    }
    return value;
}

std::string checksum_input(int schema, int content, std::uint64_t generation, std::string_view body)
{
    return std::to_string(schema) + " " + std::to_string(content) + " " +
           std::to_string(generation) + "\n" + std::string(body);
}

bool take_word(std::istream &input, std::string_view expected)
{
    std::string word;
    return static_cast<bool>(input >> word) && word == expected;
}

bool take_bool(std::istream &input, bool &result)
{
    int value = -1;
    if (!(input >> value) || (value != 0 && value != 1))
    {
        return false;
    }
    result = value != 0;
    return true;
}

bool take_unsigned(std::istream &input, std::uint64_t &result)
{
    std::string token;
    if (!(input >> token) || token.empty() ||
        !std::all_of(token.begin(), token.end(),
                     [](char value) { return value >= '0' && value <= '9'; }))
    {
        return false;
    }
    const auto parsed = std::from_chars(token.data(), token.data() + token.size(), result);
    return parsed.ec == std::errc{} && parsed.ptr == token.data() + token.size();
}

} // namespace

Game::Game()
{
    new_game();
    panel = Panel::Title;
    save_requested = false;
}

void Game::new_game()
{
    state = State{};
    state.places[0].discovered = true;
    state.node_progress.assign(nodes().size(), 90.0f);
    state.player = places()[0].position + gizlet::Vec3{0, 0, 2};
    state.player.y = ground_height(state.player.x, state.player.z);
    const bool placed = find_safe_position(0, state.player);
    panel = Panel::None;
    selection = tab = page = 0;
    text_scroll = 0;
    target = {};
    collecting_ = {};
    collect_progress = repair_flash = vertical_speed = walk_phase = 0;
    hurt_cooldown_ = peaceful_seconds_ = repeat_time_ = step_time_ = 0;
    held_direction_ = 0;
    sprint_locked_ = false;
    notice.clear();
    notice_time = 0;
    quit_requested = false;
    save_requested = true;
    events_ = {};
    clear_presentation();
    placement_blocked_ = !placed && world_geometry_ != nullptr;
    placement_pending_ = true;
}

void Game::clear_presentation()
{
    prepared_world_ = {};
    last_legal_valid_ = false;
    ++presentation_epoch_;
    motion = {};
    companion_notice.clear();
    companion_notice_time = 0;
    repair_flash = 0;
    repair_place = -1;
    repair_pending_ = false;
    ambient_time_ = 2.5f;
    warning_cycles_.fill(-1);
}

void Game::show_companion(std::string text)
{
    if (!state.hints)
    {
        return;
    }
    companion_notice = std::move(text);
    companion_notice_time = companion_notice.empty() ? 0 : 6;
}

void Game::begin_repair_feedback()
{
    if (repair_pending_)
    {
        repair_pending_ = false;
        repair_flash = 1.2f;
        repair_start_seconds_ = state.game_seconds;
        events_.repair_started = true;
    }
}

void Game::update_motion(float delta, bool moved, bool sprinting, bool landed)
{
    const auto approach = [delta](float value, float target, float rate)
    {
        const float step = rate * delta;
        return value < target ? std::min(target, value + step) : std::max(target, value - step);
    };
    const bool airborne = vertical_speed != 0 ||
                          state.player.y > ground_height(state.player.x, state.player.z) + 0.03f;
    motion.gait = approach(motion.gait, moved && !airborne ? 1.0f : 0.0f, 7.0f);
    motion.sprint = approach(motion.sprint, moved && sprinting ? 1.0f : 0.0f, 8.0f);
    const bool working = collect_progress > 0 || repair_flash > 0;
    motion.tool = approach(motion.tool, working ? 1.0f : 0.0f, 8.0f);
    if (working || motion.tool > 0)
    {
        // 采集与修复共享前进时钟，不随一个进度递增、另一个递减而反向摆动。
        motion.tool_phase = std::remainder(motion.tool_phase + delta * 13, 2 * kPi);
    }
    motion.jump = approach(motion.jump, airborne ? 1.0f : 0.0f, 10.0f);
    motion.landing = landed ? 1.0f : std::max(0.0f, motion.landing - delta * 5);
}

std::string Game::companion_place_line(int index) const
{
    if (index < 0 || index >= kPlaceCount || !state.places[index].discovered)
    {
        return {};
    }
    switch (index)
    {
    case 0:
        return localized(*this, "手摇台还能用。先把工具晾干，再决定往哪边走。",
                         "The hand bench still works. Dry your tools, then choose a path.");
    case 1:
        return localized(
            *this, "草甸连着三条地方路。我们可以自己选择先照顾哪一处。",
            "Three local paths meet here. We can choose which place to care for first.");
    case 2:
        return state.places[index].repaired
                   ? localized(
                         *this, "水渠回来了。苗床有自己的余量，补给停供也不会断掉灌溉。",
                         "The channel flows again. The seedbeds keep their own reserve, even without surplus supply.")
                   : localized(
                         *this, "阳光还在，水渠却安静了。先看看采光器和储备装置。",
                         "There is sunlight, but the channel is quiet. Check the collector and reserve.");
    case 3:
        return state.places[index].repaired
                   ? localized(
                         *this, "轮片转起来了，渡桥也稳了。停掉接驳供能，回家的路仍然在。",
                         "The blades turn and the bridge is safe. The way home remains without transit supply.")
                   : localized(
                         *this, "风没有离开。轮片卡住了，桥的安全锁还没打开。",
                         "The wind never left. The blades are jammed and the bridge is still locked.");
    case 4:
        return state.places[index].repaired
                   ? localized(
                         *this, "泵轮在工作，低水步道能走了。勘测只是便利，不是水道的开关。",
                         "The pump turns and the low path is safe. Survey supply is a comfort, not a switch for the waterway.")
                   : localized(
                         *this, "先照顾眼前的水。修好泵轮和本地储备，水道才会安稳。",
                         "Care for this water first. Repair the pump and local reserve to make the waterway safe.");
    case 5:
        return state.places[index].repaired
                   ? localized(*this, "塔上的灯稳下来了。去听听远方的回应吧。",
                               "The tower light is steady. Let's listen for a reply.")
                   : localized(
                         *this, "旧干线断开了。先让三处地方有自己的余量，再来连接它们。",
                         "The old line is disconnected. Give each local source a reserve before linking them.");
    default:
        return {};
    }
}

std::vector<std::string> Game::companion_lines() const
{
    std::vector<std::string> lines{
        localized(*this, "砾的巡路笔记", "Li's trail notes"),
        localized(
            *this, "我会陪你观察已经走过的地方。手动工具不依赖电力，失误也不会带走材料和成果。",
            "I'll help you observe the places we know. Hand tools need no electricity, and mistakes keep materials and progress.")};
    for (int index = 0; index < kPlaceCount; ++index)
    {
        const auto text = companion_place_line(index);
        if (!text.empty())
        {
            lines.push_back(std::string(chinese ? places()[index].zh : places()[index].en) +
                            localized(*this, "：", ": ") + text);
        }
    }
    if ((state.read_records & (1u << 2)) != 0)
    {
        lines.push_back(localized(
            *this, "你读到的水位记录说明：旧中枢曾抽走本地储备。我们这次先保护眼前的地方。",
            "The water-level record you read says the old core drained local reserves. This time we protect each place first."));
    }
    if (state.ending_seen)
    {
        lines.push_back(localized(
            *this, "云岚与岛民都平安。灯会等回来的人，岛上还有值得慢慢照顾的地方。",
            "Yun Lan and the islanders are safe. The lights will welcome them, and there is still room to care for the island."));
    }
    return lines;
}

float Game::maximum_stamina() const
{
    return state.shelter ? 140.0f : 100.0f;
}
float Game::ground_height(float x, float z) const
{
    return world_height(state, x, z);
}

gizlet::Vec3 Game::facing_direction() const
{
    return {std::sin(state.facing), 0, -std::cos(state.facing)};
}

void Game::set_geometry_ready(bool ready)
{
    if (!ready)
    {
        last_legal_valid_ = false;
        if (geometry_ready_)
        {
            notice = localized(*this, "岛屿场景尚未准备好，存档已保留",
                               "The island scene is not ready. Your save is retained.");
            notice_time = 6;
        }
    }
    geometry_ready_ = ready;
}

const WorldGeometry *Game::prepared_world(
    const WorldGeometry &source, const std::array<const ModelGeometry *, 5> &models) const
{
    const auto &candidate = prepared_world_.value;
    return candidate && world_geometry_ == &source && prepared_world_.source == &source &&
                   prepared_world_.epoch == presentation_epoch_ &&
                   candidate->revision() == WorldGeometry::revision(state) &&
                   candidate->matches_models(models)
               ? candidate.get()
               : nullptr;
}

bool Game::take_prepared_world(WorldGeometry &destination,
                               const std::array<const ModelGeometry *, 5> &models)
{
    if (prepared_world(destination, models) == nullptr)
    {
        return false;
    }
    destination = std::move(*prepared_world_.value);
    prepared_world_ = {};
    return true;
}

bool Game::legal_character_position(gizlet::Vec3 &position) const
{
    if (!geometry_ready_ || !std::isfinite(position.x) || !std::isfinite(position.y) ||
        !std::isfinite(position.z) || !on_island(position.x, position.z))
    {
        return false;
    }
    auto candidate = position;
    candidate.y = ground_height(candidate.x, candidate.z);
    if (candidate.y < -0.1f)
    {
        return false;
    }
    if (world_geometry_ != nullptr)
    {
        if (world_geometry_->revision() != WorldGeometry::revision(state))
        {
            return false;
        }
        const auto support = world_geometry_->support(candidate, candidate.y, 0.18f, 0.3f);
        if (!support.hit)
        {
            return false;
        }
        candidate.y = support.height;
        CapsuleSweepStats stats{};
        if (!world_geometry_->safe_character(*this, candidate, stats))
        {
            return false;
        }
    }
    if (world_geometry_ == nullptr && character_geometry_ != nullptr)
    {
        CapsuleSweepStats stats{};
        if (character_geometry_->sweep(candidate, candidate, kCharacterRadius, kCharacterHeight,
                                       stats).hit)
        {
            return false;
        }
    }
    for (const auto &hazard : hazards())
    {
        if (distance_xz(candidate, hazard.position) <= hazard.radius + kCharacterRadius)
        {
            return false;
        }
    }
    position = candidate;
    return true;
}

bool Game::can_interact(Target candidate) const
{
    return can_interact(candidate, state.player);
}

bool Game::can_interact(Target candidate, gizlet::Vec3 position) const
{
    gizlet::Vec3 center;
    switch (candidate.kind)
    {
    case TargetKind::Place:
        if (candidate.index < 0 || candidate.index >= kPlaceCount)
        {
            return false;
        }
        center = places()[candidate.index].position;
        break;
    case TargetKind::Node:
        if (candidate.index < 0 || candidate.index >= static_cast<int>(nodes().size()))
        {
            return false;
        }
        center = nodes()[candidate.index].position;
        break;
    case TargetKind::Record:
        if (candidate.index < 0 || candidate.index >= static_cast<int>(records().size()))
        {
            return false;
        }
        center = records()[candidate.index].position;
        break;
    default:
        return false;
    }
    if (!geometry_ready_ || !std::isfinite(position.x) || !std::isfinite(position.y) ||
        !std::isfinite(position.z) || distance_xz(position, center) > 2.4f)
    {
        return false;
    }
    if (world_geometry_ == nullptr)
    {
        return true;
    }
    if (world_geometry_->revision() != WorldGeometry::revision(state))
    {
        return false;
    }
    CapsuleSweepStats stats{};
    return world_geometry_->interaction_visible(*this, candidate, position, stats);
}

bool Game::find_interaction_position(Target candidate, gizlet::Vec3 &position) const
{
    const auto positions = interaction_positions(candidate);
    if (positions.empty())
    {
        return false;
    }
    position = positions.front();
    return true;
}

bool Game::interaction_position(Target candidate, int sample, gizlet::Vec3 &position) const
{
    if (sample < 0 || sample >= 33)
    {
        return false;
    }
    gizlet::Vec3 center;
    if (candidate.kind == TargetKind::Place && candidate.index >= 0 &&
        candidate.index < kPlaceCount)
    {
        center = places()[candidate.index].position;
    }
    else if (candidate.kind == TargetKind::Node && candidate.index >= 0 &&
             candidate.index < static_cast<int>(nodes().size()))
    {
        center = nodes()[candidate.index].position;
    }
    else if (candidate.kind == TargetKind::Record && candidate.index >= 0 &&
             candidate.index < static_cast<int>(records().size()))
    {
        center = records()[candidate.index].position;
    }
    else
    {
        return false;
    }
    const float near_radius = candidate.kind == TargetKind::Place ? 2.0f : 0.75f;
    const float far_radius = candidate.kind == TargetKind::Place ? 2.3f : 1.6f;
    const float angle = sample == 0 ? kPi * 0.5f
                                   : 2 * kPi * static_cast<float>((sample - 1) % 16) / 16;
    const float radius = sample <= 16 ? near_radius : far_radius;
    auto point = center + gizlet::Vec3{std::cos(angle) * radius, 0, std::sin(angle) * radius};
    point.y = ground_height(point.x, point.z);
    if (!on_island(point.x, point.z) || point.y < -0.1f)
    {
        return false;
    }
    if (world_geometry_ != nullptr)
    {
        const auto support = world_geometry_->support(point, point.y, 0.3f, 0.3f);
        if (!support.hit)
        {
            return false;
        }
        point.y = support.height;
    }
    if (!can_interact(candidate, point))
    {
        return false;
    }
    position = point;
    return true;
}

std::vector<gizlet::Vec3> Game::interaction_positions(Target candidate) const
{
    std::vector<gizlet::Vec3> positions;
    for (int sample = 0; sample < 33; ++sample)
    {
        gizlet::Vec3 point;
        if (interaction_position(candidate, sample, point))
        {
            positions.push_back(point);
        }
    }
    return positions;
}

bool Game::find_safe_position(int index, gizlet::Vec3 &position) const
{
    index = std::clamp(index, 0, kPlaceCount - 1);
    const auto origin = places()[index].position;
    const std::array<gizlet::Vec3, 33> candidates = [&]()
    {
        std::array<gizlet::Vec3, 33> values{};
        values[0] = origin + gizlet::Vec3{0, 0, 2};
        int cursor = 1;
        for (const float radius : {2.0f, 2.3f})
        {
            for (int direction = 0; direction < 16; ++direction)
            {
                const float angle = 2 * kPi * static_cast<float>(direction) / 16.0f;
                values[static_cast<std::size_t>(cursor++)] =
                    origin + gizlet::Vec3{std::cos(angle) * radius, 0, std::sin(angle) * radius};
            }
        }
        return values;
    }();
    for (auto candidate : candidates)
    {
        if (legal_character_position(candidate) &&
            (world_geometry_ == nullptr || can_interact({TargetKind::Place, index}, candidate)))
        {
            position = candidate;
            return true;
        }
    }
    return false;
}

gizlet::Vec3 Game::safe_position(int index) const
{
    gizlet::Vec3 position;
    if (find_safe_position(index, position) || (index != 0 && find_safe_position(0, position)))
    {
        return position;
    }
    // 所有候选失效时保留原位置，由完整几何绑定入口阻止开放世界输入。
    return state.player;
}

void Game::reconcile_player_position()
{
    last_legal_valid_ = false;
    if (!geometry_ready_ || character_geometry_ == nullptr || !std::isfinite(state.player.x) ||
        !std::isfinite(state.player.y) || !std::isfinite(state.player.z))
    {
        return;
    }
    CapsuleSweepStats stats{};
    const auto contact = character_geometry_->proximity(
        state.player + gizlet::Vec3{0, kCharacterRadius, 0},
        state.player + gizlet::Vec3{0, kCharacterHeight - kCharacterRadius, 0},
        kCharacterRadius + 0.02f, stats);
    const float ground = ground_height(state.player.x, state.player.z);
    const bool dynamic_overlap =
        world_geometry_ != nullptr &&
        !world_geometry_->safe_character(*this, state.player, stats);
    auto placed = state.player;
    const auto support = world_geometry_ != nullptr
                             ? world_geometry_->support(placed, placed.y, 0.03f, 100)
                             : SupportHit{};
    placed.y = support.hit ? support.height : ground;
    // 合法平台脚点以自己的高度查脚下最高面；落脚后再次检查完整实体。
    const bool landing_overlap =
        world_geometry_ != nullptr &&
        (!support.hit ||
         !world_geometry_->safe_character(*this, placed, stats));
    const auto landing_contact = character_geometry_->proximity(
        placed + gizlet::Vec3{0, kCharacterRadius, 0},
        placed + gizlet::Vec3{0, kCharacterHeight - kCharacterRadius, 0},
        kCharacterRadius + 0.02f, stats);
    if ((!on_island(state.player.x, state.player.z) || ground < -0.1f ||
         contact.distance < kCharacterRadius - 0.00001f || dynamic_overlap || landing_overlap ||
         landing_contact.distance < kCharacterRadius - 0.00001f) &&
        state.last_safe >= 0 && state.last_safe < kPlaceCount)
    {
        clear_presentation();
        gizlet::Vec3 position;
        if (!find_safe_position(state.last_safe, position) && !find_safe_position(0, position))
        {
            placement_blocked_ = true;
            notice = localized(*this, "当前场景没有安全落点，存档仍保留",
                               "No safe landing in this scene. Your save is retained.");
            notice_time = 6;
            return;
        }
        state.player = position;
        vertical_speed = 0;
        placement_blocked_ = false;
        notice = localized(
            *this, "检测到旧位置与新岛屿几何重叠，已调到最近安全点",
            "The old position overlapped updated island geometry. Moved to a safe point.");
        notice_time = 6;
        save_requested = true;
    }
    else
    {
        state.player = placed;
        placement_blocked_ = false;
    }
    placement_pending_ = false;
}

bool Game::close_to_place(int index) const
{
    return can_interact({TargetKind::Place, index});
}

bool Game::checkpoint_reachable(int index) const
{
    if (world_geometry_ == nullptr)
    {
        return close_to_place(index);
    }
    if (!close_to_place(index))
    {
        return false;
    }
    gizlet::Vec3 landing;
    if (!find_safe_position(index, landing))
    {
        return false;
    }
    auto midpoint = (state.player + landing) * 0.5f;
    auto destination = landing;
    CapsuleSweepStats stats{};
    return world_geometry_->walk_segment(*this, state.player, midpoint, stats) &&
           world_geometry_->walk_segment(*this, midpoint, destination, stats);
}

bool Game::can_craft() const
{
    return close_to_place(0) || (state.places[1].discovered && close_to_place(1));
}

int Game::energy_capacity() const
{
    int capacity = 0;
    for (int i = 2; i <= 4; ++i)
    {
        capacity += state.places[i].repaired && state.places[i].export_enabled;
    }
    return capacity;
}

std::array<bool, kBoostCount> Game::active_boosts() const
{
    std::array<bool, kBoostCount> result{};
    int capacity = energy_capacity();
    for (const int index : state.boost_order)
    {
        if (index >= 0 && index < kBoostCount && capacity > 0 && !result[index] &&
            boost_available(state, index))
        {
            result[index] = true;
            --capacity;
        }
    }
    return result;
}

int Game::crafted_quantity() const
{
    return (state.press ? 2 : 1) + (active_boosts()[0] ? 1 : 0);
}

bool Game::valid_state(const State &candidate) const
{
    const auto finite_range = [](float value, float lower, float upper)
    { return std::isfinite(value) && value >= lower && value <= upper; };
    if (!finite_range(candidate.player.x, -2048, 2048) ||
        !finite_range(candidate.player.z, -2048, 2048) ||
        !finite_range(candidate.player.y, -32, 128) ||
        !finite_range(candidate.facing, -1000, 1000) ||
        !finite_range(candidate.camera_yaw, -1000, 1000) ||
        !finite_range(candidate.camera_pitch, 0.3f, 0.97f) ||
        !finite_range(candidate.camera_distance, 4, 10) ||
        !finite_range(candidate.stamina, 0, candidate.shelter ? 140.0f : 100.0f) ||
        !finite_range(candidate.stability, 0, 100) ||
        !finite_range(candidate.game_seconds, 0, 1.0e9f) || candidate.last_safe < 0 ||
        candidate.last_safe >= kPlaceCount || !candidate.places[candidate.last_safe].discovered ||
        candidate.pinned_place < -1 || candidate.pinned_place >= kPlaceCount ||
        candidate.node_progress.size() != nodes().size() || candidate.read_records >= 16 ||
        candidate.generation == std::numeric_limits<std::uint64_t>::max())
    {
        return false;
    }
    for (const int quantity : candidate.inventory)
    {
        if (quantity < 0 || quantity > 999)
        {
            return false;
        }
    }
    for (const float progress : candidate.node_progress)
    {
        if (!finite_range(progress, 0, 90))
        {
            return false;
        }
    }
    if (!candidate.places[0].discovered)
    {
        return false;
    }
    for (int i = 0; i < kPlaceCount; ++i)
    {
        const auto &place = candidate.places[i];
        if ((place.repaired && !place.discovered) ||
            (place.export_enabled && (!source(i) || !place.repaired)) || (i < 2 && place.repaired))
        {
            return false;
        }
    }
    if (candidate.places[5].repaired &&
        (!candidate.places[2].repaired || !candidate.places[3].repaired ||
         !candidate.places[4].repaired))
    {
        return false;
    }
    if (candidate.ending_seen && !candidate.places[5].repaired)
    {
        return false;
    }
    std::array<bool, kBoostCount> seen{};
    bool ended = false;
    for (const int index : candidate.boost_order)
    {
        if (index == -1)
        {
            ended = true;
            continue;
        }
        if (ended || index < 0 || index >= kBoostCount || seen[index] ||
            !boost_available(candidate, index))
        {
            return false;
        }
        seen[index] = true;
    }
    return true;
}

bool Game::perform(Command command)
{
    const auto fail = [&](std::string_view zh, std::string_view en)
    {
        notice = localized(*this, zh, en);
        notice_time = 3.5f;
        return false;
    };
    if (!valid_state(state))
    {
        return fail("状态无效，操作未提交", "Invalid state. No changes made.");
    }
    if (!geometry_ready_ ||
        (world_geometry_ != nullptr &&
         world_geometry_->revision() != WorldGeometry::revision(state)))
    {
        return fail("场景几何未就绪，材料与存档保留",
                    "Scene geometry is not ready. Materials and saves retained.");
    }
    if (placement_blocked_ && command.type != CommandType::Return)
    {
        return fail("当前场景没有安全落点，操作未提交",
                    "No safe landing in this scene. Operation rejected.");
    }
    if (static_cast<int>(command.type) < 0 ||
        static_cast<int>(command.type) > static_cast<int>(CommandType::Ending))
    {
        return fail("操作类型无效，状态未改变", "Invalid command. State unchanged.");
    }
    State candidate = state;
    Inventory cost{};
    std::string success;
    bool collected = false, crafted = false, repaired = false, ending = false;
    const int index = command.index;
    switch (command.type)
    {
    case CommandType::Collect:
    {
        if (index < 0 || index >= static_cast<int>(nodes().size()))
        {
            return fail("采集目标无效", "Invalid resource target.");
        }
        const auto &node = nodes()[index];
        if (!can_interact({TargetKind::Node, index}))
        {
            return fail("请靠近并看清采集点", "Move closer with a clear view of the resource.");
        }
        if (!node.bootstrap && state.node_progress[index] < 90)
        {
            return fail("资源正在恢复", "This resource is replenishing.");
        }
        const int quantity = node.bootstrap
                                 ? 1
                                 : 2 + (node.item == Item::Crystal && node.region == Place::Tide &&
                                        active_boosts()[3]);
        auto &amount = candidate.inventory[static_cast<int>(node.item)];
        if (amount + quantity > 999)
        {
            return fail("背包已满，本次未采集", "Stack full. Nothing collected.");
        }
        amount += quantity;
        if (!node.bootstrap)
        {
            candidate.node_progress[index] = 0;
        }
        success = std::string(item_name(node.item, chinese)) + " +" + std::to_string(quantity);
        collected = true;
        break;
    }
    case CommandType::Craft:
        if (!can_craft())
        {
            return fail("请到渡口或已发现的草甸手动台制造",
                        "Craft at the landing or discovered meadow workbench.");
        }
        if (index < 0 || index > 1)
        {
            return fail("配方无效", "Invalid recipe.");
        }
        cost = index == 0 ? Inventory{2, 1, 0, 0, 0} : Inventory{0, 0, 2, 0, 0};
        if (candidate.inventory[index + 3] + crafted_quantity() > 999)
        {
            return fail("零件已满，本次未制造", "Component stack full. Nothing crafted.");
        }
        candidate.inventory[index + 3] += crafted_quantity();
        success = std::string(item_name(static_cast<Item>(index + 3), chinese)) + " +" +
                  std::to_string(crafted_quantity());
        crafted = true;
        break;
    case CommandType::Repair:
        if (index < 2 || index >= kPlaceCount || !close_to_place(index))
        {
            return fail("请从检修面靠近设施", "Approach the facility's service panel.");
        }
        if (candidate.places[index].repaired)
        {
            return fail("已经修复，无需再次投入", "Already repaired. No materials spent.");
        }
        if (index == 5 &&
            (!state.places[2].repaired || !state.places[3].repaired || !state.places[4].repaired))
        {
            return fail("先完成采光、风轮与潮闸的安全修复",
                        "Repair the garden, windmill and tide gate first.");
        }
        cost = places()[index].cost;
        candidate.places[index].discovered = true;
        candidate.places[index].repaired = true;
        candidate.places[index].export_enabled = source(index);
        success = localized(*this, "修复完成：本地功能与安全通路已恢复",
                            "Repaired: local services and safe paths restored.");
        repaired = true;
        break;
    case CommandType::Shelter:
    case CommandType::Press:
        if (!close_to_place(0))
        {
            return fail("请到渡口营地建设", "Build at the landing camp.");
        }
        if (command.type == CommandType::Shelter)
        {
            if (candidate.shelter)
            {
                return fail("棚屋已建成", "Shelter already built.");
            }
            cost = {6, 4, 0, 0, 0};
            candidate.shelter = true;
            success = localized(*this, "棚屋建成，体力上限提高到140",
                                "Shelter built. Stamina limit is now 140.");
        }
        else
        {
            if (candidate.press)
            {
                return fail("压机已建成", "Press already built.");
            }
            cost = {0, 4, 0, 2, 2};
            candidate.press = true;
            success = localized(*this, "压机建成，基础零件每批产出2",
                                "Press built. Base component yield is now 2.");
        }
        repaired = true;
        break;
    case CommandType::Export:
        if (!source(index) || !close_to_place(index) || !state.places[index].repaired)
        {
            return fail("请在已修能源设施调整余量", "Adjust surplus at a repaired source.");
        }
        candidate.places[index].export_enabled = !candidate.places[index].export_enabled;
        success = localized(*this, "共享余量已调整，本地安全功能保留",
                            "Surplus adjusted. Local safety remains active.");
        break;
    case CommandType::BoostToggle:
    {
        if (index < 0 || index >= kBoostCount || !boost_available(state, index))
        {
            return fail("对应设施尚未修复", "Repair the related facility first.");
        }
        auto found = std::find(candidate.boost_order.begin(), candidate.boost_order.end(), index);
        if (found != candidate.boost_order.end())
        {
            std::move(found + 1, candidate.boost_order.end(), found);
            candidate.boost_order.back() = -1;
        }
        else
        {
            auto empty = std::find(candidate.boost_order.begin(), candidate.boost_order.end(), -1);
            if (empty == candidate.boost_order.end())
            {
                return fail("增益列表已满", "All boost slots are requested.");
            }
            *empty = index;
        }
        success = localized(*this, "供能请求已更新，按优先顺序分配",
                            "Boost request updated. Supply follows priority.");
        break;
    }
    case CommandType::BoostMoveUp:
    {
        auto found = std::find(candidate.boost_order.begin(), candidate.boost_order.end(), index);
        if (index < 0 || found == candidate.boost_order.end() ||
            found == candidate.boost_order.begin())
        {
            return fail("先启用该增益，首项无需上移",
                        "Request this boost first; the first entry cannot move up.");
        }
        std::iter_swap(found, found - 1);
        success = localized(*this, "供能优先顺序已调整", "Supply priority updated.");
        break;
    }
    case CommandType::Rest:
        if (!checkpoint_reachable(index))
        {
            return fail("请靠近安全检查点休息", "Rest near a safe checkpoint.");
        }
        candidate.places[index].discovered = true;
        candidate.last_safe = index;
        candidate.stamina = maximum_stamina();
        candidate.stability = 100;
        success = localized(*this, "休息完成，体力与稳定度已恢复",
                            "Rested. Stamina and stability restored.");
        break;
    case CommandType::Return:
    {
        const auto allowed = return_targets(*this);
        if (std::find(allowed.begin(), allowed.end(), index) == allowed.end())
        {
            return fail("只能返回最后安全点；风路供能可选择接驳",
                        "Return to the last checkpoint, or use powered wind transit.");
        }
        Game landing_game = *this;
        landing_game.clear_presentation();
        int destination = index;
        if (!landing_game.find_safe_position(destination, candidate.player))
        {
            destination = 0;
            if (!landing_game.find_safe_position(destination, candidate.player))
            {
                placement_blocked_ = true;
                last_legal_valid_ = false;
                return fail("当前场景没有安全落点，存档仍保留",
                            "No safe landing in this scene. Your save is retained.");
            }
        }
        candidate.last_safe = destination;
        candidate.stamina = maximum_stamina();
        candidate.stability = 100;
        success = localized(*this, "已到安全点，材料与成果完整保留",
                            "Reached safety. Materials and progress retained.");
        break;
    }
    case CommandType::ReadRecord:
        if (index < 0 || index >= static_cast<int>(records().size()))
        {
            return fail("记录无效", "Invalid record.");
        }
        if ((state.read_records & (1u << index)) != 0)
        {
            return fail("记录已保存在笔记中", "This record is already in your journal.");
        }
        if (!can_interact({TargetKind::Record, index}))
        {
            return fail("请靠近并看清记录", "Move closer with a clear view of this record.");
        }
        candidate.read_records |= 1u << index;
        success = localized(*this, "记录已加入笔记", "Record added to your journal.");
        break;
    case CommandType::Ending:
        if (!state.places[5].repaired)
        {
            return fail("中枢尚未恢复通信", "Restore the core's communication first.");
        }
        if (state.ending_seen)
        {
            return fail("回应可随时重看，岛仍向你敞开",
                        "Revisit the reply anytime. The island remains open.");
        }
        if (world_geometry_ != nullptr && !close_to_place(5))
        {
            return fail("请到中枢的检修面确认通信", "Confirm communication at the core's service panel.");
        }
        candidate.ending_seen = true;
        success =
            localized(*this, "云岚与岛民平安。岛的灯会等你回来。",
                      "Yun Lan and the islanders are safe. The lights will welcome you home.");
        ending = true;
        break;
    }
    for (int item = 0; item < kItemCount; ++item)
    {
        if (state.inventory[item] < cost[item])
        {
            return fail("材料不足，本次未扣料", "Insufficient materials. Nothing spent.");
        }
        candidate.inventory[item] -= cost[item];
    }
    bool relocated = false;
    std::shared_ptr<WorldGeometry> prepared;
    if (world_geometry_ != nullptr &&
        WorldGeometry::revision(candidate) != WorldGeometry::revision(state))
    {
        OperationProfile profile{"transaction_geometry"};
        // 先在独立CPU世界证明新事实与角色可以一起提交；失败不触碰原世界。
        Game candidate_game = *this;
        candidate_game.state = candidate;
        candidate_game.repair_place = command.type == CommandType::Repair ? index : 0;
        candidate_game.repair_flash = 0;
        candidate_game.repair_pending_ = true;
        prepared = std::make_shared<WorldGeometry>();
        if (!world_geometry_->build_candidate(candidate_game, *prepared))
        {
            return fail("新场景几何未就绪，本次未扣料",
                        "Updated scene geometry is not ready. Nothing spent.");
        }
        profile.step("candidate_build");
        candidate_game.set_world_geometry(prepared.get());
        candidate_game.set_character_geometry(&prepared->character_geometry());
        auto position = candidate.player;
        if (!candidate_game.legal_character_position(position))
        {
            if (!candidate_game.find_safe_position(candidate.last_safe, position) &&
                !candidate_game.find_safe_position(0, position))
            {
                return fail("新场景没有安全落点，本次未扣料",
                            "No safe landing in the updated scene. Nothing spent.");
            }
        }
        relocated = gizlet::length(position - candidate.player) > 0.00001f;
        candidate.player = position;
        profile.step("placement_validation");
        profile.finish(-1, WorldGeometry::revision(candidate));
    }
    if (!commit_state(*this, std::move(candidate)))
    {
        return fail("操作未提交，材料与状态未改变",
                    "Operation rejected. Materials and state unchanged.");
    }
    events_.changed = true;
    events_.collected |= collected;
    events_.crafted |= crafted;
    events_.repaired |= repaired;
    events_.ending |= ending;
    if (relocated)
    {
        clear_presentation();
        vertical_speed = 0;
        last_legal_valid_ = false;
        success += localized(*this, "；已移到安全站位", "; moved to a safe position");
    }
    if (repaired)
    {
        repair_place = command.type == CommandType::Repair ? index : 0;
        repair_flash = 0;
        repair_pending_ = true;
        show_companion(
            command.type == CommandType::Shelter
                ? localized(*this, "棚屋挡住了风。需要歇一歇的时候，我们就回这里。",
                            "The shelter keeps out the wind. We can come back when we need a rest.")
            : command.type == CommandType::Press
                ? localized(*this, "压机能省下重复加工的力气。工具也需要被照顾。",
                            "The press saves repeated work. Tools need care too.")
                : companion_place_line(index));
    }
    if (command.type == CommandType::Return)
    {
        ++presentation_epoch_;
        placement_blocked_ = false;
        last_legal_valid_ = false;
        motion = {};
        walk_phase = 0;
        repair_pending_ = false;
        repair_flash = 0;
        repair_place = -1;
        vertical_speed = 0;
        cancel_collect();
    }
    if (command.type == CommandType::Rest)
    {
        show_companion(localized(
            *this, "工具和人都缓过来了。成果还在，不必急着赶路。",
            "You and your tools have recovered. Our progress stays; there is no need to rush."));
    }
    if (ending)
    {
        show_companion(
            localized(*this, "远方终于回答了。我们给每一处留下的余量，会等他们回来。",
                      "At last, a reply. The reserves we left will welcome everyone home."));
    }
    if (prepared)
    {
        prepared_world_.value = std::move(prepared);
        prepared_world_.source = world_geometry_;
        prepared_world_.epoch = presentation_epoch_;
    }
    notice = std::move(success);
    notice_time = 3.5f;
    return true;
}

void Game::cancel_collect()
{
    collect_progress = 0;
    collecting_ = {};
}

void Game::suspend_input()
{
    cancel_collect();
    repeat_time_ = 0;
    held_direction_ = 0;
}

void Game::recover()
{
    ++presentation_epoch_;
    motion = {};
    walk_phase = 0;
    repair_pending_ = false;
    repair_flash = 0;
    repair_place = -1;
    events_.repair_started = false;
    events_.ambient_place = -1;
    companion_notice.clear();
    companion_notice_time = 0;
    State candidate = state;
    bool found = find_safe_position(candidate.last_safe, candidate.player);
    if (!found)
    {
        found = find_safe_position(0, candidate.player);
        if (found)
        {
            candidate.last_safe = 0;
        }
    }
    if (!found)
    {
        placement_blocked_ = true;
        last_legal_valid_ = false;
        cancel_collect();
        vertical_speed = 0;
        notice = localized(*this, "当前场景没有安全落点，存档仍保留",
                           "No safe landing in this scene. Your save is retained.");
        notice_time = 6;
        return;
    }
    candidate.stamina = maximum_stamina();
    candidate.stability = 100;
    if (commit_state(*this, std::move(candidate)))
    {
        events_.changed = true;
        events_.rescued = true;
        placement_blocked_ = false;
        last_legal_valid_ = false;
    }
    else
    {
        placement_blocked_ = true;
        last_legal_valid_ = false;
        cancel_collect();
        vertical_speed = 0;
        notice = localized(*this, "安全返回未提交，存档仍保留",
                           "Safety return was not committed. Your save is retained.");
        notice_time = 6;
        return;
    }
    vertical_speed = 0;
    hurt_cooldown_ = 1.5f;
    peaceful_seconds_ = 0;
    cancel_collect();
    notice = localized(*this, "回到安全点，材料与修复成果都还在",
                       "Back at safety. Materials and repairs are retained.");
    notice_time = 4;
}

void Game::update_target()
{
    Target best;
    float best_score = 2.65f;
    const auto consider = [&](Target candidate, gizlet::Vec3 position)
    {
        const float distance = distance_xz(state.player, position);
        if (!can_interact(candidate))
        {
            return;
        }
        const float dx = position.x - state.player.x, dz = position.z - state.player.z;
        const float dot =
            distance > 0.01f
                ? (dx * std::sin(state.facing) - dz * std::cos(state.facing)) / distance
                : 1;
        float score = distance - dot * 0.15f;
        if (candidate.kind == target.kind && candidate.index == target.index)
        {
            score -= 0.25f;
        }
        if (score < best_score)
        {
            best_score = score;
            best = candidate;
        }
    };
    for (int i = 0; i < kPlaceCount; ++i)
    {
        consider({TargetKind::Place, i}, places()[i].position);
    }
    for (int i = 0; i < static_cast<int>(records().size()); ++i)
    {
        consider({TargetKind::Record, i}, records()[i].position);
    }
    for (int i = 0; i < static_cast<int>(nodes().size()); ++i)
    {
        consider({TargetKind::Node, i}, nodes()[i].position);
    }
    target = best;
}

Events Game::update(const gizlet::Input &input, float delta)
{
    events_ = {};
    character_stats = {};
    const float dt = std::isfinite(delta) ? std::clamp(delta, 0.0f, 0.05f) : 0;
    notice_time = std::max(0.0f, notice_time - dt);
    if (!state.hints)
    {
        companion_notice.clear();
        companion_notice_time = 0;
    }
    if (panel != Panel::None)
    {
        update_panel(input, dt);
        if (panel == Panel::Title)
        {
            clear_presentation();
        }
        else if (panel == Panel::None)
        {
            begin_repair_feedback();
        }
        return events_;
    }
    if (input.pressed(gizlet::Button::Start) || input.pressed(gizlet::Button::Select) ||
        input.pressed(gizlet::Button::Y))
    {
        cancel_collect();
        panel = input.pressed(gizlet::Button::Start)    ? Panel::Pause
                : input.pressed(gizlet::Button::Select) ? Panel::Journal
                                                        : Panel::Return;
        selection = tab = page = 0;
        return events_;
    }
    if (placement_blocked())
    {
        character_stats.blocked = true;
        return events_;
    }
    const auto phase_begin = facility_phase(*this);
    const auto player_begin = state.player;
    if (repair_pending_)
    {
        begin_repair_feedback();
    }
    else
    {
        repair_flash = std::max(0.0f, repair_flash - dt);
        if (repair_flash == 0)
        {
            repair_place = -1;
        }
    }
    if (repair_flash == 0 && notice_time == 0)
    {
        companion_notice_time = std::max(0.0f, companion_notice_time - dt);
    }
    if (companion_notice_time == 0)
    {
        companion_notice.clear();
    }
    state.game_seconds = std::min(1.0e9f, state.game_seconds + dt);
    hurt_cooldown_ = std::max(0.0f, hurt_cooldown_ - dt);
    peaceful_seconds_ += dt;
    if (dt > 0)
    {
        const float cycle = std::fmod(state.game_seconds, 5.0f);
        const int cycle_index = static_cast<int>(std::floor(state.game_seconds / 5.0f));
        if (cycle >= 2 && cycle < 3)
        {
            for (std::size_t index = 0; index < hazards().size(); ++index)
            {
                if (distance_xz(state.player, hazards()[index].position) <= 8 &&
                    warning_cycles_[index] != cycle_index)
                {
                    warning_cycles_[index] = cycle_index;
                    events_.warning = true;
                }
            }
        }
        ambient_time_ = std::min(2.5f, ambient_time_ + dt);
        if (ambient_time_ >= 2.5f)
        {
            float closest = 14;
            for (int index = 2; index <= 4; ++index)
            {
                const float distance = distance_xz(state.player, places()[index].position);
                if (state.places[index].repaired && distance < closest)
                {
                    closest = distance;
                    events_.ambient_place = index;
                }
            }
            if (events_.ambient_place >= 0)
            {
                ambient_time_ = 0;
            }
        }
    }
    const auto active = active_boosts();
    for (std::size_t i = 0; i < nodes().size(); ++i)
    {
        const bool garden =
            active[1] && nodes()[i].item == Item::Wood && nodes()[i].region == Place::Sun;
        state.node_progress[i] = std::min(90.0f, state.node_progress[i] + dt * (garden ? 2 : 1));
    }
    const auto axis = [](float value)
    { return std::isfinite(value) ? std::clamp(value, -1.0f, 1.0f) : 0; };
    state.camera_yaw = std::remainder(
        state.camera_yaw +
            (-axis(input.look_x) * 1.8f +
             (input.down(gizlet::Button::R1) - input.down(gizlet::Button::L1)) * 1.5f) *
                dt,
        2 * kPi);
    state.camera_pitch =
        std::clamp(state.camera_pitch - axis(input.look_y) * 1.2f * dt, 0.315f, 0.96f);
    state.camera_distance = std::clamp(
        state.camera_distance +
            (input.down(gizlet::Button::R2) - input.down(gizlet::Button::L2)) * 4.0f * dt,
        4.0f, 10.0f);
    float mx = axis(input.move_x), my = axis(input.move_y);
    const float length = std::hypot(mx, my);
    if (length > 1)
    {
        mx /= length;
        my /= length;
    }
    const bool moving = length > 0.05f;
    if (state.stamina >= 25)
    {
        sprint_locked_ = false;
    }
    const bool sprinting =
        moving && input.down(gizlet::Button::B) && !sprint_locked_ && state.stamina > 0;
    const float speed = sprinting ? 5.0f : 3.2f;
    if (sprinting)
    {
        state.stamina = std::max(0.0f, state.stamina - 20 * dt);
        if (state.stamina == 0)
        {
            sprint_locked_ = true;
        }
    }
    else
    {
        state.stamina = std::min(maximum_stamina(), state.stamina + (moving ? 18 : 24) * dt);
    }
    const auto support_at = [&](float x, float z, float reference_y, float max_rise, float max_drop)
    {
        if (world_geometry_ != nullptr)
        {
            const auto hit =
                world_geometry_->support({x, reference_y, z}, reference_y, max_rise, max_drop);
            if (hit.hit)
            {
                return hit.height;
            }
        }
        return ground_height(x, z);
    };
    const float old_ground =
        support_at(state.player.x, state.player.z, state.player.y, 0.03f, 0.18f);
    const bool grounded = vertical_speed == 0 && state.player.y <= old_ground + 0.18f &&
                          state.player.y >= old_ground - 0.03f;
    bool displaced = false;
    bool stepped_up = false;
    std::vector<gizlet::Vec3> movement_path;
    const auto record_move = [&](const CapsuleMove &move)
    {
        movement_path.insert(movement_path.end(), move.path.begin(),
                             move.path.begin() + static_cast<std::ptrdiff_t>(move.path_count));
    };
    if (moving)
    {
        const float vx = mx * std::cos(state.camera_yaw) + my * std::sin(state.camera_yaw);
        const float vz = -mx * std::sin(state.camera_yaw) + my * std::cos(state.camera_yaw);
        const gizlet::Vec3 requested{vx * speed * dt, 0, vz * speed * dt};
        gizlet::Vec3 resolved = state.player + requested;
        const float horizontal_distance = std::hypot(requested.x, requested.z);
        const float probe_distance = horizontal_distance > 0 ? kCharacterRadius + 0.02f : 0;
        float destination_ground =
            support_at(state.player.x + requested.x,
                       state.player.z + requested.z, state.player.y, 0.18f,
                       grounded ? 0.18f : 100.0f);
        bool platform_step = false;
        bool destination_supported = true;
        if (world_geometry_ != nullptr)
        {
            const auto center = world_geometry_->support(
                state.player + requested, state.player.y, 0.18f, grounded ? 0.18f : 100.0f);
            const auto front = world_geometry_->support(
                state.player + requested + gizlet::Vec3{vx * probe_distance, 0, vz * probe_distance},
                state.player.y, 0.18f, grounded ? 0.18f : 100.0f);
            destination_supported = center.hit;
            destination_ground = center.hit ? center.height : old_ground;
            platform_step = front.hit && front.solid &&
                            front.height > destination_ground + 0.001f &&
                            front.height - state.player.y <= 0.1801f;
            if (platform_step)
            {
                destination_ground = front.height;
            }
        }
        constexpr float kStepClearance = 0.02f;
        const bool continuing_step = state.player.y > destination_ground + 0.001f &&
                                     state.player.y <= destination_ground + kStepClearance + 0.003f;
        // 连续坡面按实际位移与38度坡限；前缘只用于实体平台的0.18米低台阶。
        const bool acceptable_step = !grounded ||
            (destination_supported &&
             destination_ground - old_ground <=
                 (platform_step ? 0.1801f : horizontal_distance * 0.781286f + 0.002f));
        if (grounded && !acceptable_step)
        {
            resolved = state.player;
        }
        else if (character_geometry_ != nullptr && world_geometry_ != nullptr && grounded &&
                 (destination_ground > state.player.y + 0.001f || continuing_step))
        {
            // 低台阶分成抬脚、前移、落脚三段，避免把桌沿或棚柱当成可攀爬墙面。
            CapsuleSweepStats collision_stats{};
            const auto lifted = character_geometry_->move(
                state.player, {0, destination_ground + kStepClearance - state.player.y, 0},
                kCharacterRadius, kCharacterHeight, collision_stats);
            if (lifted.converged &&
                lifted.position.y >= destination_ground + kStepClearance - 0.002f)
            {
                const auto walked =
                    character_geometry_->move(lifted.position, {requested.x, 0, requested.z},
                                              kCharacterRadius, kCharacterHeight, collision_stats);
                const auto centered_support =
                    world_geometry_->support(walked.position, destination_ground, 0.03f, 0.18f);
                const gizlet::Vec3 direction{vx, 0, vz};
                const auto trailing_support = world_geometry_->support(
                    walked.position - direction * (kCharacterRadius + 0.05f), destination_ground,
                    0.03f, 0.18f);
                const auto matches_step = [destination_ground](const SupportHit &support)
                { return support.hit && std::abs(support.height - destination_ground) <= 0.03f; };
                const bool settled_on_step =
                    matches_step(centered_support) && matches_step(trailing_support);
                if (walked.converged)
                {
                    record_move(lifted);
                    record_move(walked);
                    resolved = walked.position;
                    resolved.y =
                        settled_on_step ? destination_ground : destination_ground + kStepClearance;
                    stepped_up = true;
                }
                else
                {
                    resolved = state.player;
                }
            }
            else
            {
                resolved = state.player;
            }
        }
        else if (character_geometry_ != nullptr)
        {
            CapsuleSweepStats collision_stats{};
            const auto moved = character_geometry_->move(state.player, requested, kCharacterRadius,
                                                         kCharacterHeight, collision_stats);
            resolved = moved.position;
            record_move(moved);
        }
        const float x = resolved.x, z = resolved.z;
        const float rise = support_at(x, z, state.player.y, 0.03f, 0.18f) - old_ground;
        if (!grounded || stepped_up ||
            rise <= std::hypot(x - state.player.x, z - state.player.z) * 0.781286f + 0.002f)
        {
            const float actual_x = x - state.player.x, actual_z = z - state.player.z;
            const float actual_distance = std::hypot(actual_x, actual_z);
            displaced = dt > 0 && actual_distance > 0.00001f;
            state.player.x = x;
            state.player.z = z;
            if (stepped_up)
            {
                state.player.y = resolved.y;
            }
            if (displaced)
            {
                state.facing = std::atan2(actual_x, -actual_z);
                walk_phase = std::remainder(walk_phase + actual_distance * 2.4f, 2 * kPi);
                step_time_ += dt;
            }
            if (step_time_ >= (sprinting ? 0.26f : 0.4f))
            {
                step_time_ = 0;
                events_.step = true;
            }
        }
        else
        {
            movement_path.clear();
        }
        cancel_collect();
    }
    movement_path.push_back(state.player);
    float ground = support_at(state.player.x, state.player.z, state.player.y, 0, 100.0f);
    if (stepped_up)
    {
        // 第三段落脚前，脚点可能尚在低台阶边缘外侧，支撑查询按足部前缘保持台阶高度。
        ground = state.player.y;
    }
    const bool was_airborne = vertical_speed != 0 || state.player.y > ground + 0.03f;
    if (input.pressed(gizlet::Button::X) && grounded && vertical_speed == 0 && state.stamina >= 15)
    {
        vertical_speed = 4;
        state.stamina -= 15;
    }
    bool landed = false;
    if (vertical_speed != 0 || state.player.y > ground + 0.03f)
    {
        const float next_speed = vertical_speed - 10 * dt;
        const float requested_y = next_speed * dt;
        const float old_y = state.player.y;
        bool blocked = false;
        if (character_geometry_ != nullptr && std::abs(requested_y) > 0.000001f)
        {
            CapsuleSweepStats collision_stats{};
            const auto resolved =
                character_geometry_->move(state.player, {0, requested_y, 0}, kCharacterRadius,
                                          kCharacterHeight, collision_stats);
            if (!resolved.converged ||
                std::abs(resolved.position.y - state.player.y) + 0.00001f < std::abs(requested_y))
            {
                blocked = true;
            }
            state.player.y = resolved.position.y;
            record_move(resolved);
        }
        else
        {
            state.player.y += requested_y;
        }
        vertical_speed = blocked ? 0 : next_speed;
        if (blocked && requested_y < 0)
        {
            landed = true;
        }
        if (requested_y <= 0 && state.player.y <= ground + 0.015f)
        {
            state.player.y = ground;
            vertical_speed = 0;
            landed = old_y > ground + 0.03f;
        }
    }
    else
    {
        state.player.y = ground;
    }
    if (world_geometry_ != nullptr && dt > 0)
    {
        movement_path.push_back(state.player);
        const auto started = std::chrono::steady_clock::now();
        CharacterDynamicsStats stats;
        const auto resolved = world_geometry_->move_dynamic(*this, phase_begin, player_begin,
                                                            state.player, stats, movement_path);
        if (resolved.converged)
        {
            state.player = resolved.position;
        }
        else
        {
            stats.fallback = true;
            // 调位清除过时反馈会立即完成归位，必须按这个最终时相验证新位置。
            const bool cached = last_legal_valid_;
            const auto cached_position = last_legal_position_;
            clear_presentation();
            gizlet::Vec3 position;
            CapsuleSweepStats check{};
            bool found =
                cached && world_geometry_->safe_character(*this, cached_position, check);
            if (found)
            {
                position = cached_position;
            }
            else
            {
                found = find_safe_position(state.last_safe, position) ||
                        find_safe_position(0, position);
            }
            if (found)
            {
                state.player = position;
                vertical_speed = 0;
                cancel_collect();
                motion = {};
                ++presentation_epoch_;
                notice = localized(
                    *this, "活动设施挤住了站位，已移到安全位置，材料与成果保留",
                    "A moving facility blocked your position. Moved to safety; materials and progress retained.");
                notice_time = 4;
                save_requested = true;
            }
            else
            {
                state.player = player_begin;
                placement_blocked_ = true;
                notice = localized(*this, "当前场景没有安全落点，存档仍保留",
                                   "No safe landing in this scene. Your save is retained.");
                notice_time = 6;
            }
            last_legal_valid_ = false;
        }
        character_stats = {
            stats.queries,
            stats.sweep.nodes,
            stats.sweep.triangles,
            stats.sweep.advances,
            stats.contacts,
            stats.escapes,
            stats.escape_distance,
            std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - started)
                .count(),
            stats.fallback,
            placement_blocked_};
        if (placement_blocked_)
        {
            return events_;
        }
        const auto support = world_geometry_->support(state.player, state.player.y, 0.03f, 100);
        ground = support.hit ? support.height : ground_height(state.player.x, state.player.z);
        CapsuleSweepStats check{};
        const bool away_from_hazards = std::none_of(
            hazards().begin(), hazards().end(), [&](const auto &hazard)
            { return distance_xz(state.player, hazard.position) <= hazard.radius + kCharacterRadius; });
        if (on_island(state.player.x, state.player.z) && ground >= -0.1f && away_from_hazards &&
            world_geometry_->safe_character(*this, state.player, check))
        {
            last_legal_position_ = state.player;
            last_legal_valid_ = true;
        }
    }
    if (!on_island(state.player.x, state.player.z) || ground < -0.1f || state.player.y < -1)
    {
        recover();
        update_target();
        return events_;
    }
    if (std::fmod(state.game_seconds, 5.0f) >= 3.0f && hurt_cooldown_ == 0)
    {
        for (const auto &hazard : hazards())
        {
            if (distance_xz(state.player, hazard.position) < hazard.radius)
            {
                state.stability = std::max(0.0f, state.stability - 25);
                hurt_cooldown_ = 1.5f;
                peaceful_seconds_ = 0;
                events_.hurt = true;
                notice = localized(*this, "漏能带正在活跃，等间歇或绕路",
                                   "Energy surge active. Wait for a gap or take a detour.");
                notice_time = 3;
                break;
            }
        }
    }
    if (state.stability == 0)
    {
        recover();
        update_target();
        return events_;
    }
    if (peaceful_seconds_ >= 5)
    {
        state.stability = std::min(100.0f, state.stability + 5 * dt);
    }
    int nearest = -1;
    float nearest_distance = 4.5f;
    for (int i = 0; i < kPlaceCount; ++i)
    {
        const float distance = distance_xz(state.player, places()[i].position);
        if (distance < nearest_distance)
        {
            nearest = i;
            nearest_distance = distance;
        }
    }
    if (nearest >= 0 && (!state.places[nearest].discovered || state.last_safe != nearest))
    {
        const bool discovered = state.places[nearest].discovered;
        State candidate = state;
        candidate.places[nearest].discovered = true;
        const bool checkpoint = world_geometry_ == nullptr || checkpoint_reachable(nearest);
        if (checkpoint)
        {
            candidate.last_safe = nearest;
        }
        if ((!discovered || (checkpoint && state.last_safe != nearest)) &&
            commit_state(*this, std::move(candidate)))
        {
            events_.changed = true;
            if (!discovered)
            {
                show_companion(companion_place_line(nearest));
            }
        }
    }
    update_target();
    if (input.pressed(gizlet::Button::A))
    {
        if (target.kind == TargetKind::Node)
        {
            const auto &node = nodes()[target.index];
            const int yield = node.bootstrap
                                  ? 1
                                  : 2 + (node.item == Item::Crystal && node.region == Place::Tide &&
                                         active_boosts()[3]);
            if ((!node.bootstrap && state.node_progress[target.index] < 90) ||
                state.inventory[static_cast<int>(node.item)] + yield > 999)
            {
                perform({CommandType::Collect, target.index});
            }
            else
            {
                collecting_ = target;
                collect_progress = 0;
            }
        }
        else if (target.kind == TargetKind::Place)
        {
            panel = Panel::Facility;
            tab = target.index;
            selection = page = 0;
            preview_generation_ = state.generation;
            preview_quantity_ = crafted_quantity();
        }
        else if (target.kind == TargetKind::Record)
        {
            panel = Panel::Record;
            page = -1;
            selection = 0;
        }
    }
    if (collecting_.kind == TargetKind::Node)
    {
        if (input.pressed(gizlet::Button::B) || moving || target.kind != TargetKind::Node ||
            target.index != collecting_.index)
        {
            cancel_collect();
        }
        else
        {
            collect_progress += dt;
            if (collect_progress >= (nodes()[collecting_.index].bootstrap ? 3.0f : 0.8f))
            {
                perform({CommandType::Collect, collecting_.index});
                cancel_collect();
            }
        }
    }
    update_motion(dt, displaced, sprinting,
                  landed ||
                      (was_airborne && vertical_speed == 0 && state.player.y <= ground + 0.03f));
    return events_;
}

void Game::update_panel(const gizlet::Input &input, float delta)
{
    const auto back = [&]()
    {
        const int return_selection = panel == Panel::Companion               ? 5
                                     : panel == Panel::Record && page == 100 ? target.index + 1
                                                                             : 0;
        if (panel == Panel::Help || panel == Panel::NewGame)
        {
            panel = Panel::Title;
        }
        else if (panel == Panel::Settings)
        {
            panel = Panel::Pause;
        }
        else if (panel == Panel::Craft)
        {
            panel = Panel::Facility;
            tab = std::clamp(tab, 0, 1);
            target = {TargetKind::Place, tab};
        }
        else if (panel == Panel::Record && page == 100)
        {
            panel = Panel::Journal;
            tab = 1;
        }
        else if ((panel == Panel::Intro && page == 100) || panel == Panel::Companion)
        {
            panel = Panel::Journal;
            tab = 1;
        }
        else if (panel == Panel::Record && page >= 0)
        {
            panel = Panel::Facility;
            target = {TargetKind::Place, tab};
        }
        else if (panel == Panel::Ending)
        {
            panel = Panel::Facility;
            target = {TargetKind::Place, 5};
            tab = 5;
        }
        else
        {
            panel = Panel::None;
        }
        selection = return_selection;
        text_scroll = 0;
        cancel_collect();
    };
    if (input.pressed(gizlet::Button::B) || input.pressed(gizlet::Button::Y))
    {
        back();
        return;
    }
    if (input.pressed(gizlet::Button::Start) && panel == Panel::Pause)
    {
        back();
        return;
    }
    if (input.pressed(gizlet::Button::Select) && panel == Panel::Journal)
    {
        back();
        return;
    }
    if (panel == Panel::Journal &&
        (input.pressed(gizlet::Button::L1) || input.pressed(gizlet::Button::R1)))
    {
        tab = (tab + (input.pressed(gizlet::Button::R1) ? 1 : 3)) % 4;
        selection = 0;
        return;
    }
    int count = 1;
    switch (panel)
    {
    case Panel::Title:
        count = 4;
        break;
    case Panel::Pause:
        count = 5;
        break;
    case Panel::NewGame:
    case Panel::Settings:
    case Panel::Craft:
        count = 2;
        break;
    case Panel::Journal:
        count = tab == 0 || tab == 1 ? 6 : tab == 2 ? 5 : 4;
        break;
    case Panel::Facility:
        count = facility_place(*this) == 0 ? 4 : facility_place(*this) == 1 ? 2 : 3;
        break;
    case Panel::Return:
        count = static_cast<int>(return_targets(*this).size());
        break;
    default:
        break;
    }
    selection = std::clamp(selection, 0, count - 1);
    const bool text_only = panel == Panel::Intro || panel == Panel::Help ||
                           panel == Panel::Record || panel == Panel::Ending ||
                           panel == Panel::Companion;
    const auto move_focus = [&](int direction)
    {
        if (text_only)
        {
            text_scroll = std::clamp(text_scroll + direction, 0, 200);
        }
        else
        {
            selection = (selection + direction + count) % count;
        }
    };
    const int direction = (input.move_y > 0.4f || input.down(gizlet::Button::Down))  ? 1
                          : (input.move_y < -0.4f || input.down(gizlet::Button::Up)) ? -1
                                                                                     : 0;
    if (direction == 0)
    {
        held_direction_ = 0;
        repeat_time_ = 0;
    }
    else if (direction != held_direction_ || input.pressed(gizlet::Button::Down) ||
             input.pressed(gizlet::Button::Up))
    {
        move_focus(direction);
        held_direction_ = direction;
        repeat_time_ = text_only ? 0.12f : 0.35f;
    }
    else
    {
        repeat_time_ -= delta;
        if (repeat_time_ <= 0)
        {
            move_focus(direction);
            repeat_time_ = 0.12f;
        }
    }
    if (panel == Panel::Journal && tab == 3 && input.pressed(gizlet::Button::X))
    {
        perform({CommandType::BoostMoveUp, selection});
        return;
    }
    if (!input.pressed(gizlet::Button::A))
    {
        return;
    }
    switch (panel)
    {
    case Panel::Title:
        if (selection == 0)
        {
            if (has_save)
            {
                panel = Panel::None;
            }
            else
            {
                notice = localized(*this, "尚无可继续的存档", "No saved game to continue.");
                notice_time = 3;
            }
        }
        else if (selection == 1)
        {
            if (has_save)
            {
                panel = Panel::NewGame;
                selection = 0;
            }
            else
            {
                new_game();
            }
        }
        else if (selection == 2)
        {
            panel = Panel::Help;
            selection = 0;
        }
        else
        {
            quit_requested = true;
        }
        break;
    case Panel::NewGame:
        if (selection == 1)
        {
            new_game();
        }
        else
        {
            panel = Panel::Title;
            selection = 0;
        }
        break;
    case Panel::Pause:
        if (selection == 0)
        {
            panel = Panel::None;
        }
        else if (selection == 1)
        {
            save_requested = true;
            notice = localized(*this, "已请求保存当前完整状态",
                               "Requested a save of the complete current state.");
            notice_time = 3;
        }
        else if (selection == 2)
        {
            panel = Panel::Settings;
            selection = 0;
        }
        else if (selection == 3)
        {
            save_requested = true;
            panel = Panel::Title;
            selection = 0;
        }
        else
        {
            save_requested = true;
            quit_requested = true;
        }
        break;
    case Panel::Settings:
    {
        State candidate = state;
        if (selection == 0)
        {
            candidate.hints = !candidate.hints;
        }
        else
        {
            candidate.muted = !candidate.muted;
        }
        if (commit_state(*this, std::move(candidate)))
        {
            events_.changed = true;
        }
        break;
    }
    case Panel::Help:
        back();
        break;
    case Panel::Intro:
    case Panel::Companion:
        back();
        break;
    case Panel::Facility:
    {
        const int place = facility_place(*this);
        const bool consumes =
            (place == 0 && (selection == 1 || selection == 2)) || (place >= 2 && selection == 0);
        if (consumes && preview_generation_ != state.generation)
        {
            preview_generation_ = state.generation;
            notice = localized(*this, "状态已变化，请查看新预览后再确认",
                               "State changed. Review the new preview and confirm again.");
            notice_time = 3;
            break;
        }
        if (place == 0)
        {
            if (selection == 0)
            {
                panel = Panel::Craft;
                selection = 0;
                preview_generation_ = state.generation;
                preview_quantity_ = crafted_quantity();
            }
            else if (selection == 1)
            {
                perform({CommandType::Shelter});
            }
            else if (selection == 2)
            {
                perform({CommandType::Press});
            }
            else
            {
                perform({CommandType::Rest, 0});
            }
        }
        else if (place == 1)
        {
            if (selection == 0)
            {
                panel = Panel::Craft;
                selection = 0;
                preview_generation_ = state.generation;
                preview_quantity_ = crafted_quantity();
            }
            else
            {
                perform({CommandType::Rest, 1});
            }
        }
        else if (selection == 0)
        {
            perform({CommandType::Repair, place});
        }
        else if (place == 5 && selection == 1)
        {
            if (state.places[5].repaired)
            {
                panel = Panel::Ending;
                page = 0;
                selection = 0;
            }
            else
            {
                notice = localized(*this, "先修复中枢，再接听回应",
                                   "Repair the core before receiving the reply.");
                notice_time = 3;
            }
        }
        else if (selection == 1 || place == 5)
        {
            panel = Panel::Record;
            target = {TargetKind::Record, place == 5 ? -1 : -place};
            page = 0;
            selection = 0;
        }
        else
        {
            perform({CommandType::Export, place});
        }
        preview_generation_ = state.generation;
        break;
    }
    case Panel::Craft:
        if (preview_quantity_ != crafted_quantity() || preview_generation_ != state.generation)
        {
            preview_quantity_ = crafted_quantity();
            preview_generation_ = state.generation;
            notice = localized(*this, "状态或产量已变化，请查看新预览后再确认",
                               "State or yield changed. Review the new preview and confirm again.");
            notice_time = 3;
        }
        else
        {
            perform({CommandType::Craft, selection});
            preview_quantity_ = crafted_quantity();
            preview_generation_ = state.generation;
        }
        break;
    case Panel::Journal:
        if (tab == 0)
        {
            State candidate = state;
            candidate.pinned_place = state.pinned_place == selection ? -1 : selection;
            if (commit_state(*this, std::move(candidate)))
            {
                events_.changed = true;
            }
        }
        else if (tab == 1)
        {
            if (selection == 0)
            {
                panel = Panel::Intro;
                page = 100;
                text_scroll = 0;
            }
            else if (selection == 5)
            {
                panel = Panel::Companion;
                text_scroll = 0;
            }
            else if ((state.read_records & (1u << (selection - 1))) != 0)
            {
                target = {TargetKind::Record, selection - 1};
                panel = Panel::Record;
                page = 100;
                text_scroll = 0;
            }
            else
            {
                notice = localized(*this, "探索相应地点后可阅读记录",
                                   "Discover this record at its location.");
                notice_time = 3;
            }
        }
        else if (tab == 3)
        {
            perform({CommandType::BoostToggle, selection});
        }
        break;
    case Panel::Return:
        if (perform({CommandType::Return, return_targets(*this)[selection]}))
        {
            panel = Panel::None;
        }
        break;
    case Panel::Record:
        if (target.index >= 0 && target.index < 4 && page != 100 &&
            (state.read_records & (1u << target.index)) == 0)
        {
            perform({CommandType::ReadRecord, target.index});
        }
        back();
        break;
    case Panel::Ending:
        if (page == 0)
        {
            ++page;
            text_scroll = 0;
        }
        else
        {
            if (!state.ending_seen)
            {
                perform({CommandType::Ending});
            }
            back();
        }
        break;
    default:
        break;
    }
}

std::string Game::objective() const
{
    if (state.ending_seen)
    {
        return localized(*this, "岛已恢复联系：回访、营地与新发现仍在等你",
                         "Contact restored. Revisit the island and improve your camp.");
    }
    if (state.places[5].repaired)
    {
        return localized(*this, "到北脊通信塔接听云岚的回应",
                         "Receive Yun Lan's reply at the northern tower.");
    }
    const int repaired =
        state.places[2].repaired + state.places[3].repaired + state.places[4].repaired;
    if (repaired == 3)
    {
        return localized(*this, "三处安全改造完成，前往北脊修复中枢",
                         "Three sources are safe. Repair the northern core.");
    }
    std::string text = localized(*this, "自由选择地方修复：", "Choose a local repair: ") +
                       std::to_string(repaired) + "/3";
    if (state.pinned_place >= 0)
    {
        text += " · " + std::string(chinese ? places()[state.pinned_place].zh
                                            : places()[state.pinned_place].en);
    }
    return text;
}

std::string Game::interaction_label() const
{
    if (target.kind == TargetKind::Place && target.index >= 0 && target.index < kPlaceCount)
    {
        return std::string(chinese ? places()[target.index].zh : places()[target.index].en) +
               localized(*this, " · 查看设施", " · View facility");
    }
    if (target.kind == TargetKind::Record && target.index >= 0 && target.index < 4)
    {
        return std::string(chinese ? records()[target.index].zh : records()[target.index].en) +
               localized(*this, " · 阅读", " · Read");
    }
    if (target.kind == TargetKind::Node && target.index >= 0 &&
        target.index < static_cast<int>(nodes().size()))
    {
        const auto &node = nodes()[target.index];
        std::string name(item_name(node.item, chinese));
        if (!node.bootstrap && state.node_progress[target.index] < 90)
        {
            return name + localized(*this, " · 正在恢复", " · Replenishing");
        }
        return name + localized(*this, node.bootstrap ? " · 整拾3秒，取得1" : " · 采集",
                                node.bootstrap ? " · Gather 3s for 1" : " · Gather");
    }
    return localized(*this, "寻找地标与资源；SELECT 查看目标",
                     "Explore landmarks and resources; SELECT opens your journal");
}

int Game::panel_action_count() const
{
    switch (panel)
    {
    case Panel::Title:
        return 4;
    case Panel::Pause:
        return 5;
    case Panel::Settings:
    case Panel::NewGame:
    case Panel::Craft:
        return 2;
    case Panel::Facility:
        return facility_place(*this) == 0 ? 4 : facility_place(*this) == 1 ? 2 : 3;
    case Panel::Journal:
        return tab == 0 || tab == 1 ? 6 : tab == 2 ? 5 : 4;
    case Panel::Return:
        return static_cast<int>(return_targets(*this).size());
    default:
        return 0;
    }
}

std::vector<std::string> Game::panel_lines() const
{
    const auto tr = [&](std::string_view zh, std::string_view en)
    { return localized(*this, zh, en); };
    const auto assemble = [&]() -> std::vector<std::string>
    {
        std::vector<std::string> lines;
        switch (panel)
        {
        case Panel::Title:
            return {tr("能源岛：回澜", "Energy Island: Returning Tide"),
                    tr(has_save ? "继续探索" : "继续（暂无存档）",
                       has_save ? "Continue" : "Continue (no save)"),
                    tr("新游戏", "New game"), tr("操作与帮助", "Controls and help"),
                    tr("退出", "Quit")};
        case Panel::Pause:
            return {tr("暂停 · 成果会等你回来", "Paused · Your progress awaits"),
                    tr("继续", "Resume"),
                    tr("保存", "Save"),
                    tr("设置", "Settings"),
                    tr("保存并返回标题", "Save and return to title"),
                    tr("保存并退出", "Save and quit"),
                    objective()};
        case Panel::Settings:
            return {tr("设置", "Settings"),
                    tr(state.hints ? "探索提示：开" : "探索提示：关",
                       state.hints ? "Hints: on" : "Hints: off"),
                    tr(state.muted ? "声音：关" : "声音：开",
                       state.muted ? "Audio: muted" : "Audio: on")};
        case Panel::NewGame:
            return {tr("开始新游戏将替换当前进度", "A new game replaces current progress"),
                    tr("保留进度，返回", "Keep progress and return"),
                    tr("确认开始新游戏", "Confirm new game")};
        case Panel::Help:
            return {tr("探索、修复，让岛恢复联系", "Explore and restore the island"),
                    tr("左摇杆/方向键移动，右摇杆或L1/R1转镜头",
                       "Move: left stick/d-pad. Look: right stick or L1/R1."),
                    tr("确认键互动；返回键疾行/取消；X小跳",
                       "Confirm interacts; Back sprints/cancels; X hops."),
                    tr("SELECT地图笔记；START暂停；Y安全返回",
                       "SELECT journal; START pause; Y safe return."),
                    tr("先采木料、石料、潮晶，在渡口制造零件",
                       "Gather wood, stone and crystal. Craft at the landing."),
                    tr("地方设施可任意顺序修复，之后修复中枢",
                       "Repair local sources in any order, then restore the core."),
                    tr("失误不丢材料；能源余量只影响可选便利",
                       "Mistakes retain materials. Surplus powers optional comforts.")};
        case Panel::Intro:
            return {
                tr("渡口与砾", "The landing and Li"),
                tr("你是维修员林舟。离岛学艺后，你收到家乡回澜岛的自动求援，回来确认导师云岚与岛民的情况。",
                   "You are Lin Zhou, a repairer returning from training. An automatic call brought you home to check on Yun Lan and the islanders."),
                tr("砾：我叫砾，是巡路机。灯不亮了，路还在。蓝绳通向救援船；我们留下工具，等回来的人。",
                   "Li: I am Li, the trail guide. The lights are out, but the paths remain. Blue rope led to the rescue boat. We left tools for whoever came home."),
                tr("自然的阳光、风和潮汐仍在。手动台可以制造支架与导线，普通采集不需要电力。",
                   "Sunlight, wind and tides remain. The hand bench makes braces and wire. Basic gathering needs no electricity."),
                tr("自行选择先修育苗场、风轮或潮闸，完成地方安全改造后再修中枢。失误保留材料与成果。",
                   "Choose the garden, windmill or tide gate first. Make local sources safe, then restore the core. Mistakes keep materials and progress."),
                tr("这份说明随时可在笔记重看；确认/返回立即开始探索。",
                   "Revisit this introduction in your journal. Confirm/Back leaves you free to explore.")};
        case Panel::Companion:
            return companion_lines();
        case Panel::Craft:
            lines = {tr("手动制造 · 本次产出", "Crafting · Batch yield"),
                     std::string(item_name(Item::Brace, chinese)) + " ×" +
                         std::to_string(crafted_quantity()),
                     std::string(item_name(Item::Wire, chinese)) + " ×" +
                         std::to_string(crafted_quantity())};
            if (selection == 0)
            {
                lines.push_back(tr("木料 ", "Wood ") + std::to_string(state.inventory[0]) + "/2");
                lines.push_back(tr("石料 ", "Stone ") + std::to_string(state.inventory[1]) + "/1");
            }
            else
            {
                lines.push_back(tr("潮晶 ", "Crystal ") + std::to_string(state.inventory[2]) +
                                "/2");
            }
            lines.push_back(tr("确认制造一批；缺料或满量不扣料",
                               "Confirm one batch; low stock/full stacks spend nothing."));
            break;
        case Panel::Facility:
        {
            const int place = std::clamp(facility_place(*this), 0, kPlaceCount - 1);
            lines.emplace_back(chinese ? places()[place].zh : places()[place].en);
            if (place == 0)
            {
                lines.push_back(tr("手动制造", "Manual crafting"));
                lines.push_back(tr(state.shelter ? "棚屋已建成" : "建棚屋",
                                   state.shelter ? "Shelter built" : "Build shelter"));
                lines.push_back(tr(state.press ? "压机已建成" : "建压机",
                                   state.press ? "Press built" : "Build press"));
                lines.push_back(tr("免费休息", "Rest (free)"));
                const Inventory cost = selection == 1   ? Inventory{6, 4, 0, 0, 0}
                                       : selection == 2 ? Inventory{0, 4, 0, 2, 2}
                                                        : Inventory{};
                for (int i = 0; i < kItemCount; ++i)
                {
                    if (cost[i])
                    {
                        lines.push_back(std::string(item_name(static_cast<Item>(i), chinese)) +
                                        " " + std::to_string(state.inventory[i]) + "/" +
                                        std::to_string(cost[i]));
                    }
                }
                if (selection == 0)
                {
                    lines.push_back(
                        tr("制造支架与导线，不需要供能", "Craft braces and wire without power."));
                }
                if (selection == 1)
                {
                    lines.push_back(tr("体力上限：140；基础休息始终免费",
                                       "Stamina limit: 140; basic rest stays free."));
                    if (state.shelter)
                    {
                        lines.push_back(tr("已建成；重复确认不扣料",
                                           "Built; repeat confirmation spends nothing."));
                    }
                }
                if (selection == 2)
                {
                    lines.push_back(
                        tr("零件基础产出：每批2", "Base component yield: 2 per batch."));
                    lines.push_back(
                        tr(state.press ? "供能时再加1；已建成，再确认不扣料" : "供能时：每批再加1",
                           state.press ? "When powered: +1; built, no repeat cost."
                                       : "When powered: +1 per batch."));
                }
                if (selection == 3)
                {
                    lines.push_back(tr("恢复体力与稳定度，设为安全点",
                                       "Restore stamina/stability; set checkpoint."));
                }
            }
            else if (place == 1)
            {
                lines.push_back(tr("手动制造", "Manual crafting"));
                lines.push_back(tr("免费休息", "Rest (free)"));
                lines.push_back(tr(selection == 0 ? "制造支架与导线，不需要供能"
                                                  : "恢复体力与稳定度，设为安全点",
                                   selection == 0 ? "Craft braces and wire without power."
                                                  : "Restore stamina/stability; set checkpoint."));
            }
            else
            {
                lines.push_back(tr(state.places[place].repaired ? "已修复" : "安全修复",
                                   state.places[place].repaired ? "Repaired" : "Safe repair"));
                lines.push_back(place == 5 ? tr("接听/重看回应", "Receive/revisit reply")
                                           : tr("检查说明", "Inspection"));
                lines.push_back(
                    place == 5
                        ? tr("中枢说明", "Core instructions")
                        : tr(state.places[place].export_enabled ? "共享余量：开" : "共享余量：关",
                             state.places[place].export_enabled ? "Surplus: on" : "Surplus: off"));
                for (int i = 0; i < kItemCount; ++i)
                {
                    if (places()[place].cost[i] != 0)
                    {
                        lines.push_back(std::string(item_name(static_cast<Item>(i), chinese)) +
                                        " " + std::to_string(state.inventory[i]) + "/" +
                                        std::to_string(places()[place].cost[i]));
                    }
                }
                if (place == 5)
                {
                    lines.push_back(
                        tr("前置：三处地方设施安全修复", "Requires all three local repairs."));
                    lines.push_back(tr(state.places[place].repaired
                                           ? "通信已恢复；重复确认不扣料"
                                           : "收益：通信与共享协调，可接听回应",
                                       state.places[place].repaired
                                           ? "Contact restored; no repeat cost."
                                           : "Restores contact/coordination; receive the reply."));
                }
                else
                {
                    lines.push_back(tr(state.places[place].repaired
                                           ? "功能/安全通路已恢复；再确认不扣料"
                                           : "恢复本地功能、安全通路，提供1份余量",
                                       state.places[place].repaired
                                           ? "Local service/paths restored; no repeat cost."
                                           : "Restores local service, safe paths and 1 surplus."));
                }
            }
            break;
        }
        case Panel::Journal:
        {
            static constexpr std::array<std::string_view, 4> zh{"地图与目标", "岛的记录", "背包",
                                                                "能源余量"};
            static constexpr std::array<std::string_view, 4> en{
                "Map and objectives", "Island records", "Inventory", "Energy surplus"};
            const int current_tab = std::clamp(tab, 0, 3);
            lines.emplace_back(chinese ? zh[current_tab] : en[current_tab]);
            if (current_tab == 0)
            {
                const std::array<std::string_view, kPlaceCount> short_en{
                    "Landing", "Meadow", "Sun garden", "Wind crossing", "Tide gate", "Core"};
                for (int i = 0; i < kPlaceCount; ++i)
                {
                    lines.push_back(std::string(chinese ? places()[i].zh : short_en[i]) +
                                    tr(state.places[i].repaired     ? " · 已修复"
                                       : state.places[i].discovered ? " · 已发现"
                                                                    : " · 地标",
                                       state.places[i].repaired     ? " · repaired"
                                       : state.places[i].discovered ? " · found"
                                                                    : " · clue") +
                                    (state.pinned_place == i ? tr(" · 标记", " · pin") : ""));
                }
                lines.push_back(objective());
            }
            else if (current_tab == 1)
            {
                lines.push_back(tr("渡口与砾 · 随时重看", "The landing and Li · revisit"));
                for (int i = 0; i < 4; ++i)
                {
                    lines.push_back(
                        std::string(chinese ? records()[i].zh : records()[i].en) +
                        tr((state.read_records & (1u << i)) ? " · 已读" : " · 待发现",
                           (state.read_records & (1u << i)) ? " · read" : " · undiscovered"));
                }
                lines.push_back(tr("砾的巡路笔记 · 随时重看", "Li's trail notes · revisit"));
            }
            else if (current_tab == 2)
            {
                for (int i = 0; i < kItemCount; ++i)
                {
                    lines.push_back(std::string(item_name(static_cast<Item>(i), chinese)) + " ×" +
                                    std::to_string(state.inventory[i]));
                }
            }
            else
            {
                const auto active = active_boosts();
                for (int i = 0; i < kBoostCount; ++i)
                {
                    const auto found =
                        std::find(state.boost_order.begin(), state.boost_order.end(), i);
                    const bool requested = found != state.boost_order.end();
                    lines.push_back(
                        std::string(boost_name(static_cast<Boost>(i), chinese)) +
                        tr(active[i]   ? " · 正在供能"
                           : requested ? " · 等待供能"
                                       : " · 未请求",
                           active[i]   ? " · supplied"
                           : requested ? " · awaiting supply"
                                       : " · not requested") +
                        (requested ? " #" + std::to_string(found - state.boost_order.begin() + 1)
                                   : ""));
                }
                lines.push_back(tr("共享余量：", "Surplus capacity: ") +
                                std::to_string(energy_capacity()) + "/3");
                lines.push_back(tr("确认启停 · X上移 · 每项需1余量",
                                   "Confirm toggles · X priority · 1 unit each"));
                const int focus = std::clamp(selection, 0, 3);
                const std::array<std::string_view, 4> effect_zh{
                    "供能时：每批零件额外+1；无电可手动制造", "供能时苗圃木料45秒恢复；停供90秒",
                    "供能时接驳已发现的渡口/风轮；步行桥安全",
                    "供能时：湿地晶簇24米标记，普通产量2→3"};
                const std::array<std::string_view, 4> effect_en{
                    "When powered: yield +1 per batch. Manual craft always works.",
                    "When powered: garden wood 45s; otherwise 90s.",
                    "When powered: transit to found landing/wind sites. Paths stay safe.",
                    "When powered: mark wetland crystals within 24m; ordinary yield 2 to 3."};
                lines.emplace_back(chinese ? effect_zh[focus] : effect_en[focus]);
            }
            lines.push_back(tr("L1/R1换页 · 返回键/Y返回", "L1/R1 tabs · Back/Y closes"));
            break;
        }
        case Panel::Return:
            lines.push_back(tr("安全返回 · 成果保留", "Safe return · Keep all progress"));
            for (const int index : return_targets(*this))
            {
                lines.push_back(
                    std::string(chinese ? places()[index].zh : places()[index].en) +
                    tr(index == state.last_safe ? " · 最后安全点" : " · 风路接驳",
                       index == state.last_safe ? " · last checkpoint" : " · wind transit"));
            }
            break;
        case Panel::Record:
            if (target.index >= 0 && target.index < 4)
            {
                const auto &record = records()[target.index];
                lines.emplace_back(chinese ? record.zh : record.en);
                lines.emplace_back(chinese ? record.text_zh : record.text_en);
                if (state.places[static_cast<int>(record.region)].repaired)
                {
                    lines.push_back(
                        tr("你已经让这里恢复了功能，这份记录解释了它的过去。",
                           "You have restored this place. The record explains its past."));
                }
                if (state.ending_seen)
                {
                    lines.push_back(tr(
                        "云岚已经回应：岛民平安，返岛准备正在继续。",
                        "Yun Lan has replied: everyone is safe, and preparations to return continue."));
                }
                lines.push_back(
                    tr("确认记入笔记/关闭；返回键返回", "Confirm records/closes; Back returns"));
            }
            else if (target.index == -2)
            {
                return {
                    tr("采光器检查说明", "Garden inspection"),
                    tr("阳光还在，歪斜叶片与损坏缓冲让灌溉停止。手动制造零件后，完成安全修复。",
                       "Sunlight remains. Misaligned panels and a broken reserve stopped irrigation. Craft components and complete the safe repair."),
                    tr("恢复后水渠与苗床重新工作。共享余量只改善附近木料补给，不维持基础灌溉。",
                       "Repair restores the water channel and seedbeds. Optional surplus improves nearby wood supply; basic irrigation is protected."),
                    tr("旧网络抽取过多储备。护苗者的个人记录仍需在附近独立探索。",
                       "The old network drew too much reserve. Explore nearby to discover the gardener's personal record."),
                    tr("确认/返回键关闭检查说明", "Confirm/Back closes inspection")};
            }
            else if (target.index == -3)
            {
                return {
                    tr("风轮与渡桥检查说明", "Wind crossing inspection"),
                    tr("风没有离开，轮片卡住，桥的安全锁闭合。修复包括轮轴、缓冲和桥的机械安全位。",
                       "The wind never left. The blades are jammed and the bridge is locked. Repair includes the axle, reserve and safe bridge position."),
                    tr("已修桥永久安全。停掉可选余量只关闭接驳，北脊基础徒步路始终可走。",
                       "The repaired bridge stays safe. Disabling surplus stops transit only; the northern walking route remains open."),
                    tr("旧网络未给地方留下足够余量。工匠的风铃与留言需要在观风处发现。",
                       "The old network left too little local reserve. Discover the chime and personal message at the lookout."),
                    tr("确认/返回键关闭检查说明", "Confirm/Back closes inspection")};
            }
            else if (target.index == -4)
            {
                return {
                    tr("潮闸检查说明", "Tide gate inspection"),
                    tr("旧刻度高于现在的储备水位：中枢曾抽空本地蓄能池，水闸随后保护停机。",
                       "The old mark stands above the reserve level: the core drained this local pool, and the gate shut down for safety."),
                    tr("修复本地潮泵与缓冲后，安全水道永久开放。勘测供能只改善晶簇发现与产量。",
                       "Repairing the pump and reserve permanently opens the safe waterway. Survey supply only improves crystal discovery and yield."),
                    tr("按手动配方准备零件，完成安全修复。值班者个人留言在刻度柱附近，需独立探索。",
                       "Craft the needed components and repair safely. Discover the keeper's personal message near the marker."),
                    tr("确认/返回键关闭检查说明", "Confirm/Back closes inspection")};
            }
            else
            {
                return {
                    tr("中枢：不要照原样重启", "Core: do not simply restart the old network"),
                    tr("自然能源仍在。旧网络抽空地方储备，保护装置才切断了线路。",
                       "Natural energy remains. The old network drained local reserves, triggering a safety shutdown."),
                    tr("先让采光、风轮与潮闸独立安全运行，再恢复中枢协调。日志和营地升级不是前置。",
                       "Make the garden, windmill and tide gate safe, then restore coordination. Records and camp upgrades are optional."),
                    tr("共享余量只供便利，基础安全与通信有独立保底回路。",
                       "Surplus powers comforts. Local safety and communication have protected circuits.")};
            }
            break;
        case Panel::Ending:
            return page == 0
                       ? std::vector<
                             std::
                                 string>{tr("远方终于传来回应 · 1/2",
                                            "A reply from beyond the island · 1/2"),
                                         tr("云岚：林舟，我们都平安。是我断开的旧网络；我想让它撑住一切，却忘了给每一处留下余量。",
                                            "Yun Lan: Lin Zhou, we are all safe. I disconnected the old network. I wanted it to carry everything, but forgot to leave each place a reserve."),
                                         tr("你让地方先照顾好自己，再重新接住彼此。岛已经有了重新生活的条件。",
                                            "You let each place care for itself, then reconnect. The island is ready for life to return."),
                                         tr("确认继续；返回暂时离开，回应仍可重看",
                                            "Confirm continues; Back leaves the reply available")}
                       : std::vector<std::string>{
                             tr("岛的灯会等你回来 · 2/2", "The lights will welcome you home · 2/2"),
                             tr("云岚与岛民正在准备返岛。砾：这一次，灯会等我们回来。",
                                "Yun Lan and the islanders are preparing to return. Li: this time, the lights will be waiting."),
                             tr("故事在这里结束，岛仍向你敞开。可以继续探索、回访与建设营地。",
                                "The story ends here, and the island remains open. Keep exploring, revisiting and improving your camp."),
                             tr("确认看完；所有材料与修复成果保留",
                                "Confirm completes the reply; materials and repairs remain")};
        default:
            break;
        }
        return lines;
    };
    auto lines = assemble();
    const auto actions = static_cast<std::size_t>(panel_action_count());
    if (actions != 0 && lines.size() > actions + 1)
    {
        lines.insert(lines.begin() + static_cast<std::ptrdiff_t>(actions + 1), "");
    }
    return lines;
}

std::string Game::encode_snapshot() const
{
    if (!valid_state(state))
    {
        return {};
    }
    std::ostringstream body;
    body.imbue(std::locale::classic());
    body << std::setprecision(std::numeric_limits<float>::max_digits10);
    body << "player " << state.player.x << ' ' << state.player.y << ' ' << state.player.z << ' '
         << state.facing << ' ' << state.camera_yaw << ' ' << state.camera_pitch << ' '
         << state.camera_distance << ' ' << state.stamina << ' ' << state.stability << ' '
         << state.game_seconds << ' ' << places()[state.last_safe].id << ' '
         << (state.pinned_place < 0 ? "-" : places()[state.pinned_place].id) << '\n';
    body << "inventory";
    for (int i = 0; i < kItemCount; ++i)
    {
        body << ' ' << kItemIds[i] << ' ' << state.inventory[i];
    }
    body << "\nplaces " << kPlaceCount << '\n';
    for (int i = 0; i < kPlaceCount; ++i)
    {
        body << "place " << places()[i].id << ' ' << state.places[i].discovered << ' '
             << state.places[i].repaired << ' ' << state.places[i].export_enabled << '\n';
    }
    body << "boosts";
    for (const int index : state.boost_order)
    {
        body << ' ' << (index < 0 ? "-" : kBoostIds[index]);
    }
    body << "\nnodes " << nodes().size() << '\n';
    for (std::size_t i = 0; i < nodes().size(); ++i)
    {
        body << "node " << nodes()[i].id << ' ' << state.node_progress[i] << '\n';
    }
    int read_count = 0;
    for (int i = 0; i < 4; ++i)
    {
        read_count += (state.read_records & (1u << i)) != 0;
    }
    body << "records " << read_count;
    for (int i = 0; i < 4; ++i)
    {
        if ((state.read_records & (1u << i)) != 0)
        {
            body << ' ' << records()[i].id;
        }
    }
    body << "\nupgrades " << state.shelter << ' ' << state.press << "\nending " << state.ending_seen
         << "\nsettings " << state.hints << ' ' << state.muted << '\n';
    const auto payload = body.str();
    return "ENERGY_ISLAND 1 1 " + std::to_string(state.generation) + ' ' +
           std::to_string(payload.size()) + ' ' +
           std::to_string(checksum(checksum_input(1, 1, state.generation, payload))) + '\n' +
           payload;
}

LoadStatus Game::restore_snapshot(std::string_view text)
{
    if (text.size() > 1024 * 1024)
    {
        return LoadStatus::Corrupt;
    }
    const auto end_header = text.find('\n');
    if (end_header == std::string_view::npos || end_header > 200)
    {
        return LoadStatus::Corrupt;
    }
    std::istringstream header{std::string(text.substr(0, end_header))};
    header.imbue(std::locale::classic());
    int schema = 0, content = 0;
    std::uint64_t generation = 0, expected_checksum = 0;
    std::uint64_t length = 0;
    if (!take_word(header, "ENERGY_ISLAND") || !(header >> schema >> content) ||
        !take_unsigned(header, generation) || !take_unsigned(header, length) ||
        !take_unsigned(header, expected_checksum))
    {
        return LoadStatus::Corrupt;
    }
    header >> std::ws;
    if (!header.eof())
    {
        return LoadStatus::Corrupt;
    }
    if (schema > 1 || content > 1)
    {
        return LoadStatus::Future;
    }
    if (schema != 1 || content < 0)
    {
        return LoadStatus::Corrupt;
    }
    const auto payload = text.substr(end_header + 1);
    if (payload.size() != length ||
        checksum(checksum_input(schema, content, generation, payload)) != expected_checksum)
    {
        return LoadStatus::Corrupt;
    }
    State candidate;
    candidate.generation = generation;
    candidate.node_progress.assign(nodes().size(), 90);
    std::istringstream input{std::string(payload)};
    input.imbue(std::locale::classic());
    std::string checkpoint_id, pinned_id;
    if (!take_word(input, "player") ||
        !(input >> candidate.player.x >> candidate.player.y >> candidate.player.z >>
          candidate.facing >> candidate.camera_yaw >> candidate.camera_pitch >>
          candidate.camera_distance >> candidate.stamina >> candidate.stability >>
          candidate.game_seconds >> checkpoint_id >> pinned_id))
    {
        return LoadStatus::Corrupt;
    }
    const auto place_index = [&](const std::string &id)
    {
        for (int i = 0; i < kPlaceCount; ++i)
        {
            if (places()[i].id == id || (content == 0 && std::to_string(i) == id))
            {
                return i;
            }
        }
        return -1;
    };
    candidate.last_safe = place_index(checkpoint_id);
    const bool empty_pin = pinned_id == "-" || (content == 0 && pinned_id == "-1");
    candidate.pinned_place = empty_pin ? -1 : place_index(pinned_id);
    if (candidate.last_safe < 0 || (candidate.pinned_place < 0 && !empty_pin))
    {
        return LoadStatus::Corrupt;
    }
    if (!take_word(input, "inventory"))
    {
        return LoadStatus::Corrupt;
    }
    for (int i = 0; i < kItemCount; ++i)
    {
        if (!take_word(input, kItemIds[i]) || !(input >> candidate.inventory[i]))
        {
            return LoadStatus::Corrupt;
        }
    }
    int count = -1;
    if (!take_word(input, "places") || !(input >> count) || count != kPlaceCount)
    {
        return LoadStatus::Corrupt;
    }
    std::array<bool, kPlaceCount> place_seen{};
    for (int i = 0; i < count; ++i)
    {
        std::string id;
        PlaceState value;
        if (!take_word(input, "place") || !(input >> id) || !take_bool(input, value.discovered) ||
            !take_bool(input, value.repaired) || !take_bool(input, value.export_enabled))
        {
            return LoadStatus::Corrupt;
        }
        const auto found = std::find_if(places().begin(), places().end(),
                                        [&](const PlaceDef &place) { return place.id == id; });
        if (found == places().end())
        {
            return LoadStatus::Corrupt;
        }
        const auto index = static_cast<std::size_t>(found - places().begin());
        if (place_seen[index])
        {
            return LoadStatus::Corrupt;
        }
        place_seen[index] = true;
        candidate.places[index] = value;
    }
    if (!take_word(input, "boosts"))
    {
        return LoadStatus::Corrupt;
    }
    for (int &index : candidate.boost_order)
    {
        std::string id;
        if (!(input >> id))
        {
            return LoadStatus::Corrupt;
        }
        if (id == "-")
        {
            index = -1;
        }
        else
        {
            const auto found = std::find(kBoostIds.begin(), kBoostIds.end(), id);
            if (found == kBoostIds.end())
            {
                return LoadStatus::Corrupt;
            }
            index = static_cast<int>(found - kBoostIds.begin());
        }
    }
    if (!take_word(input, "nodes") || !(input >> count) || count < 0 || count > 4096 ||
        (content == 1 && count != static_cast<int>(nodes().size())))
    {
        return LoadStatus::Corrupt;
    }
    std::vector<std::string> node_seen;
    for (int i = 0; i < count; ++i)
    {
        std::string id;
        float progress = 0;
        if (!take_word(input, "node") || !(input >> id >> progress) || !std::isfinite(progress) ||
            progress < 0 || progress > 90 ||
            std::find(node_seen.begin(), node_seen.end(), id) != node_seen.end())
        {
            return LoadStatus::Corrupt;
        }
        node_seen.push_back(id);
        const auto found = std::find_if(nodes().begin(), nodes().end(),
                                        [&](const NodeDef &node) { return node.id == id; });
        if (found == nodes().end())
        {
            if (content != 0)
            {
                return LoadStatus::Corrupt;
            }
        }
        else
        {
            candidate.node_progress[static_cast<std::size_t>(found - nodes().begin())] = progress;
        }
    }
    int record_count = -1;
    std::string record_list;
    if (!take_word(input, "records") || !(input >> record_count))
    {
        return LoadStatus::Corrupt;
    }
    std::getline(input, record_list);
    std::istringstream record_input(record_list);
    record_input >> std::ws;
    if (content == 0 && record_input.eof())
    {
        if (record_count < 0 || record_count >= 16)
        {
            return LoadStatus::Corrupt;
        }
        candidate.read_records = static_cast<std::uint32_t>(record_count);
    }
    else
    {
        if (record_count < 0 || record_count > 4)
        {
            return LoadStatus::Corrupt;
        }
        for (int i = 0; i < record_count; ++i)
        {
            std::string id;
            if (!(record_input >> id))
            {
                return LoadStatus::Corrupt;
            }
            const auto found =
                std::find_if(records().begin(), records().end(),
                             [&](const RecordDef &record) { return record.id == id; });
            if (found == records().end())
            {
                return LoadStatus::Corrupt;
            }
            const auto bit = 1u << static_cast<unsigned>(found - records().begin());
            if ((candidate.read_records & bit) != 0)
            {
                return LoadStatus::Corrupt;
            }
            candidate.read_records |= bit;
        }
        record_input >> std::ws;
        if (!record_input.eof())
        {
            return LoadStatus::Corrupt;
        }
    }
    if (!take_word(input, "upgrades") || !take_bool(input, candidate.shelter) ||
        !take_bool(input, candidate.press) || !take_word(input, "ending") ||
        !take_bool(input, candidate.ending_seen) || !take_word(input, "settings") ||
        !take_bool(input, candidate.hints) || !take_bool(input, candidate.muted))
    {
        return LoadStatus::Corrupt;
    }
    input >> std::ws;
    if (!input.eof() || !valid_state(candidate))
    {
        return LoadStatus::Corrupt;
    }
    // 位置可以来自旧地形；先使用完整世界，再修正到安全落点。
    const float ground = world_height(candidate, candidate.player.x, candidate.player.z);
    if (!on_island(candidate.player.x, candidate.player.z) || ground < -0.1f ||
        candidate.player.y < ground - 0.3f || candidate.player.y > ground + 2)
    {
        candidate.player = safe_position(candidate.last_safe);
    }
    // 合法脚点可能在棚台或桥面；保留输入高度，等待共享几何完成放置。
    if (content == 0)
    {
        if (generation >= std::numeric_limits<std::uint64_t>::max() - 1)
        {
            return LoadStatus::Corrupt;
        }
        ++candidate.generation;
        if (!valid_state(candidate))
        {
            return LoadStatus::Corrupt;
        }
    }
    state = std::move(candidate);
    has_save = true;
    save_requested = content == 0;
    panel = Panel::Title;
    selection = tab = page = 0;
    text_scroll = 0;
    vertical_speed = 0;
    hurt_cooldown_ = peaceful_seconds_ = repeat_time_ = step_time_ = 0;
    held_direction_ = 0;
    sprint_locked_ = false;
    events_ = {};
    repair_flash = walk_phase = 0;
    clear_presentation();
    placement_pending_ = true;
    cancel_collect();
    target = {};
    return content == 0 ? LoadStatus::Migrated : LoadStatus::Ok;
}

} // namespace energy_island

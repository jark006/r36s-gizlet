#pragma once

#include "content.hpp"
#include "gizlet/input.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace energy_island
{

class CharacterGeometry;
class WorldGeometry;
class ModelGeometry;

struct CharacterFrameStats
{
    std::size_t queries{}, nodes{}, triangles{}, advances{}, contacts{}, escapes{};
    float escape_distance{};
    double query_us{};
    bool fallback{}, blocked{};
};

struct PlaceState
{
    bool discovered{}, repaired{}, export_enabled{};
};
struct State
{
    std::uint64_t generation{};
    gizlet::Vec3 player{};
    float facing{}, camera_yaw{}, camera_pitch{0.38f}, camera_distance{7.0f};
    float stamina{100}, stability{100}, game_seconds{};
    int last_safe{}, pinned_place{-1};
    Inventory inventory{};
    std::array<PlaceState, kPlaceCount> places{};
    std::array<int, kBoostCount> boost_order{-1, -1, -1, -1};
    std::vector<float> node_progress;
    std::uint32_t read_records{};
    bool shelter{}, press{}, ending_seen{};
    bool hints{true}, muted{};
};
// 仅用于分件姿势；暂停冻结，不进入权威世界或任何存档。
struct MotionState
{
    float gait{}, sprint{}, tool{}, jump{}, landing{}, tool_phase{};
};
enum class Panel
{
    None,
    Title,
    Pause,
    Journal,
    Facility,
    Craft,
    Record,
    Return,
    Ending,
    NewGame,
    Settings,
    Help,
    Intro,
    Companion,
    Task
};
enum class TargetKind
{
    None,
    Node,
    Place,
    Record
};
struct Target
{
    TargetKind kind{TargetKind::None};
    int index{-1};
};
enum class CommandType
{
    Collect,
    Craft,
    Repair,
    Shelter,
    Press,
    Export,
    BoostToggle,
    BoostMoveUp,
    Rest,
    Return,
    ReadRecord,
    Ending
};
struct Command
{
    CommandType type;
    int index{};
};
struct Events
{
    bool changed{}, collected{}, crafted{}, repaired{}, hurt{}, rescued{}, ending{}, step{};
    bool repair_started{}, warning{};
    int ambient_place{-1};
};
enum class LoadStatus
{
    Ok,
    Migrated,
    Corrupt,
    Future
};

class Game
{
  public:
    Game();
    void new_game();
    void suspend_input();
    Events update(const gizlet::Input &input, float delta);
    bool perform(Command command);
    bool valid_state(const State &candidate) const;
    std::array<bool, kBoostCount> active_boosts() const;
    int energy_capacity() const;
    int crafted_quantity() const;
    float maximum_stamina() const;
    gizlet::Vec3 facing_direction() const;
    float ground_height(float x, float z) const;
    gizlet::Vec3 safe_position(int index) const;
    bool find_safe_position(int index, gizlet::Vec3 &position) const;
    bool can_interact(Target candidate) const;
    bool can_interact(Target candidate, gizlet::Vec3 position) const;
    bool find_interaction_position(Target candidate, gizlet::Vec3 &position) const;
    bool interaction_position(Target candidate, int sample, gizlet::Vec3 &position) const;
    std::vector<gizlet::Vec3> interaction_positions(Target candidate) const;
    const WorldGeometry *world_geometry() const
    {
        return world_geometry_;
    }
    const WorldGeometry *prepared_world(
        const WorldGeometry &source, const std::array<const ModelGeometry *, 5> &models) const;
    bool take_prepared_world(WorldGeometry &destination,
                             const std::array<const ModelGeometry *, 5> &models);
    std::string objective() const;
    std::string interaction_label() const;
    std::vector<std::string> companion_lines() const;
    int panel_action_count() const;
    std::vector<std::string> panel_lines() const;
    std::string encode_snapshot() const;
    LoadStatus restore_snapshot(std::string_view text);
    std::uint64_t presentation_epoch() const
    {
        return presentation_epoch_;
    }
    bool repair_feedback_pending() const
    {
        return repair_pending_;
    }
    float repair_start_seconds() const
    {
        return repair_start_seconds_;
    }
    void set_character_geometry(const CharacterGeometry *geometry)
    {
        character_geometry_ = geometry;
    }
    void set_world_geometry(const WorldGeometry *geometry)
    {
        world_geometry_ = geometry;
    }
    void reconcile_player_position();
    bool placement_pending() const
    {
        return placement_pending_;
    }
    bool placement_blocked() const
    {
        return placement_blocked_ || !geometry_ready_;
    }
    void set_geometry_ready(bool ready);

    State state;
    MotionState motion;
    CharacterFrameStats character_stats;
    bool chinese{true}, has_save{}, save_requested{}, quit_requested{};
    Panel panel{Panel::Title};
    int selection{}, tab{}, page{}, text_scroll{};
    Target target;
    std::string notice;
    std::string companion_notice;
    float notice_time{}, collect_progress{}, repair_flash{}, walk_phase{}, vertical_speed{};
    float companion_notice_time{};
    int repair_place{-1};

  private:
    void update_target();
    void update_panel(const gizlet::Input &input, float delta);
    void cancel_collect();
    void recover();
    void clear_presentation();
    std::uint64_t presentation_epoch_{};
    void begin_repair_feedback();
    void update_motion(float delta, bool moved, bool sprinting, bool landed);
    void show_companion(std::string text);
    std::string companion_place_line(int index) const;
    bool can_craft() const;
    bool close_to_place(int index) const;
    bool checkpoint_reachable(int index) const;
    bool legal_character_position(gizlet::Vec3 &position) const;
    Events events_;
    float hurt_cooldown_{}, peaceful_seconds_{}, repeat_time_{}, step_time_{};
    int held_direction_{};
    bool sprint_locked_{};
    const CharacterGeometry *character_geometry_{};
    const WorldGeometry *world_geometry_{};
    // 候选只属于发起事务的Game；保存副本与探针副本不保留或消费该大对象。
    struct PreparedWorld
    {
        std::shared_ptr<WorldGeometry> value;
        const WorldGeometry *source{};
        std::uint64_t epoch{};
        PreparedWorld() = default;
        PreparedWorld(const PreparedWorld &)
        {
        }
        PreparedWorld &operator=(const PreparedWorld &)
        {
            value.reset();
            source = nullptr;
            epoch = 0;
            return *this;
        }
        PreparedWorld(PreparedWorld &&) = default;
        PreparedWorld &operator=(PreparedWorld &&) = default;
    };
    PreparedWorld prepared_world_;
    gizlet::Vec3 last_legal_position_{};
    bool last_legal_valid_{}, placement_blocked_{};
    bool geometry_ready_{true};
    bool placement_pending_{};
    std::uint64_t preview_generation_{};
    int preview_quantity_{-1};
    Target collecting_;
    bool repair_pending_{};
    float repair_start_seconds_{};
    float ambient_time_{2.5f};
    std::array<int, 2> warning_cycles_{-1, -1};
};

bool game_self_test();

} // namespace energy_island

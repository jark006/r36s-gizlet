#pragma once

#include "content.hpp"
#include "gizlet/input.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace energy_island
{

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
    Intro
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
    std::string objective() const;
    std::string interaction_label() const;
    int panel_action_count() const;
    std::vector<std::string> panel_lines() const;
    std::string encode_snapshot() const;
    LoadStatus restore_snapshot(std::string_view text);

    State state;
    bool chinese{true}, has_save{}, save_requested{}, quit_requested{};
    Panel panel{Panel::Title};
    int selection{}, tab{}, page{}, text_scroll{};
    Target target;
    std::string notice;
    float notice_time{}, collect_progress{}, repair_flash{}, walk_phase{}, vertical_speed{};

  private:
    void update_target();
    void update_panel(const gizlet::Input &input, float delta);
    void cancel_collect();
    void recover();
    bool can_craft() const;
    bool close_to_place(int index) const;
    Events events_;
    float hurt_cooldown_{}, peaceful_seconds_{}, repeat_time_{}, step_time_{};
    int held_direction_{};
    bool sprint_locked_{};
    std::uint64_t preview_generation_{};
    int preview_quantity_{-1};
    Target collecting_;
};

bool game_self_test();

} // namespace energy_island

#include "game.hpp"

#include "character_geometry.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <sstream>

namespace energy_island
{
namespace
{

gizlet::Input press(gizlet::Button button)
{
    gizlet::Input input;
    input.pressed_mask = gizlet::button_bit(button);
    input.held_mask = input.pressed_mask;
    return input;
}

void at_place(Game &game, int index)
{
    game.state.player = places()[index].position;
    game.state.player.y = game.ground_height(game.state.player.x, game.state.player.z);
}

void at_node(Game &game, int index)
{
    game.state.player = nodes()[index].position;
    game.state.player.y = game.ground_height(game.state.player.x, game.state.player.z);
}

std::string envelope(std::string payload, int content = 1, std::uint64_t generation = 0,
                     int schema = 1)
{
    const auto input = std::to_string(schema) + " " + std::to_string(content) + " " +
                       std::to_string(generation) + "\n" + payload;
    std::uint64_t value = 14695981039346656037ull;
    for (const unsigned char byte : input)
    {
        value ^= byte;
        value *= 1099511628211ull;
    }
    return "ENERGY_ISLAND " + std::to_string(schema) + ' ' + std::to_string(content) + ' ' +
           std::to_string(generation) + ' ' + std::to_string(payload.size()) + ' ' +
           std::to_string(value) + '\n' + payload;
}

std::string body_of(const Game &game)
{
    const auto snapshot = game.encode_snapshot();
    return snapshot.substr(snapshot.find('\n') + 1);
}

std::string replace_first(std::string value, std::string_view before, std::string_view after)
{
    const auto position = value.find(before);
    if (position != std::string::npos)
    {
        value.replace(position, before.size(), after);
    }
    return value;
}

} // namespace

bool game_self_test()
{
    int checks = 0, failed = 0;
    const auto check = [&](bool ok, const char *expression, int line)
    {
        ++checks;
        if (!ok)
        {
            ++failed;
            std::fprintf(stderr, "能源岛自测失败，第%d行：%s\n", line, expression);
        }
    };
#define CHECK(expression) check(static_cast<bool>(expression), #expression, __LINE__)
    Game initial;
    CHECK(initial.valid_state(initial.state));
    CHECK(initial.panel == Panel::Title);
    CHECK(initial.state.inventory == Inventory{});
    CHECK(initial.state.node_progress.size() == nodes().size());
    CHECK(initial.energy_capacity() == 0);
    CHECK(initial.crafted_quantity() == 1);
    CHECK(std::abs(initial.state.camera_pitch - 0.38f) < 0.001f);
    CHECK(!initial.encode_snapshot().empty());

    // 双轴反向只作用于右摇杆；肩键、实际移动正面和常规菜单退出保持明确。
    Game look;
    look.new_game();
    gizlet::Input right_stick;
    right_stick.look_x = right_stick.look_y = 1;
    const float original_pitch = look.state.camera_pitch;
    look.update(right_stick, 0.03f);
    CHECK(look.state.camera_yaw < 0 && look.state.camera_pitch < original_pitch);
    look.new_game();
    right_stick.look_x = right_stick.look_y = -1;
    look.update(right_stick, 0.03f);
    CHECK(look.state.camera_yaw > 0 && look.state.camera_pitch > original_pitch);
    look.new_game();
    look.update(press(gizlet::Button::R1), 0.03f);
    CHECK(look.state.camera_yaw > 0);
    for (float yaw : {0.0f, 0.8f, 1.5707963f})
    {
        for (const auto movement : {gizlet::Vec3{1, 0, 0}, gizlet::Vec3{-1, 0, 0},
                                    gizlet::Vec3{0, 0, 1}, gizlet::Vec3{0, 0, -1}})
        {
            Game walking;
            walking.new_game();
            at_place(walking, 1);
            walking.state.camera_yaw = yaw;
            const auto start = walking.state.player;
            gizlet::Input stick;
            stick.move_x = movement.x;
            stick.move_y = movement.z;
            walking.update(stick, 0.03f);
            const auto displacement = walking.state.player - start;
            const auto horizontal = gizlet::normalized(gizlet::Vec3{displacement.x, 0,
                                                                  displacement.z});
            CHECK(gizlet::dot(horizontal, walking.facing_direction()) > 0.999f);
        }
    }
    CharacterGeometry character_wall;
    CHECK(character_wall.build({{{0, -10, -10}, {0, 10, -10}, {0, 10, 10}, 1},
                                {{0, -10, -10}, {0, 10, 10}, {0, -10, 10}, 2}}));
    Game collision_walk;
    collision_walk.new_game();
    collision_walk.state.player = {-1, collision_walk.ground_height(-1, 0), 0};
    collision_walk.set_character_geometry(&character_wall);
    gizlet::Input toward_wall;
    toward_wall.move_x = 1;
    for (int frame = 0; frame < 20; ++frame)
    {
        collision_walk.update(toward_wall, 0.05f);
    }
    CHECK(collision_walk.state.player.x < -0.27f);
    const float blocked_x = collision_walk.state.player.x;
    collision_walk.update(toward_wall, 0.05f);
    CHECK(collision_walk.state.player.x <= blocked_x + 0.001f);
    Game exit_menu;
    exit_menu.new_game();
    auto combination = press(gizlet::Button::Start);
    combination.held_mask |= gizlet::button_bit(gizlet::Button::Select);
    combination.pressed_mask |= gizlet::button_bit(gizlet::Button::Select);
    combination.guide = combination.guide_pressed = true;
    exit_menu.update(combination, 0.03f);
    CHECK(exit_menu.panel == Panel::Pause && !exit_menu.quit_requested);
    exit_menu.selection = 4;
    exit_menu.update(press(gizlet::Button::A), 0.03f);
    CHECK(exit_menu.quit_requested && exit_menu.save_requested);

    // 从零背包取得基础材料，六种主线顺序均能到结尾。
    std::array<int, 3> order{2, 3, 4};
    int permutations = 0;
    do
    {
        Game game;
        game.new_game();
        for (int item = 0; item < 3; ++item)
        {
            const int quantity = std::array<int, 3>{19, 22, 16}[item];
            at_node(game, item);
            for (int n = 0; n < quantity; ++n)
            {
                CHECK(game.perform({CommandType::Collect, item}));
            }
        }
        at_place(game, 0);
        for (int n = 0; n < 5; ++n)
        {
            CHECK(game.perform({CommandType::Craft, 0}));
        }
        for (int n = 0; n < 8; ++n)
        {
            CHECK(game.perform({CommandType::Craft, 1}));
        }
        at_place(game, 5);
        auto before = game.encode_snapshot();
        CHECK(!game.perform({CommandType::Repair, 5}));
        CHECK(game.encode_snapshot() == before);
        for (const int index : order)
        {
            at_place(game, index);
            CHECK(game.perform({CommandType::Repair, index}));
            before = game.encode_snapshot();
            CHECK(!game.perform({CommandType::Repair, index}));
            CHECK(game.encode_snapshot() == before);
        }
        CHECK(game.energy_capacity() == 3);
        at_place(game, 5);
        CHECK(game.perform({CommandType::Repair, 5}));
        CHECK(game.state.inventory == Inventory{});
        CHECK(!game.state.ending_seen);
        Game restored;
        CHECK(restored.restore_snapshot(game.encode_snapshot()) == LoadStatus::Ok);
        CHECK(restored.state.places[5].repaired && !restored.state.ending_seen);
        CHECK(restored.perform({CommandType::Ending}));
        const auto ending_before = restored.encode_snapshot();
        CHECK(!restored.perform({CommandType::Ending}));
        CHECK(restored.encode_snapshot() == ending_before);
        CHECK(restored.valid_state(restored.state));
        ++permutations;
    } while (std::next_permutation(order.begin(), order.end()));
    CHECK(permutations == 6);

    Game transaction;
    transaction.new_game();
    at_place(transaction, 0);
    auto before = transaction.encode_snapshot();
    CHECK(!transaction.perform({CommandType::Craft, 0}));
    CHECK(!transaction.perform({CommandType::Shelter}));
    CHECK(!transaction.perform({CommandType::Press}));
    CHECK(transaction.encode_snapshot() == before);
    CHECK(!transaction.perform({static_cast<CommandType>(999), 0}));
    CHECK(transaction.encode_snapshot() == before);
    at_place(transaction, 2);
    before = transaction.encode_snapshot();
    CHECK(!transaction.perform({CommandType::Repair, 2}));
    CHECK(transaction.encode_snapshot() == before);
    transaction.state.inventory = {999, 999, 999, 999, 999};
    at_node(transaction, 0);
    before = transaction.encode_snapshot();
    CHECK(!transaction.perform({CommandType::Collect, 0}));
    CHECK(transaction.encode_snapshot() == before);
    at_place(transaction, 0);
    before = transaction.encode_snapshot();
    CHECK(!transaction.perform({CommandType::Craft, 1}));
    CHECK(transaction.encode_snapshot() == before);
    transaction.state.inventory = {30, 30, 30, 10, 10};
    CHECK(transaction.perform({CommandType::Shelter}));
    CHECK(transaction.maximum_stamina() == 140);
    CHECK(transaction.state.inventory[0] == 24 && transaction.state.inventory[1] == 26);
    before = transaction.encode_snapshot();
    CHECK(!transaction.perform({CommandType::Shelter}));
    CHECK(transaction.encode_snapshot() == before);
    CHECK(transaction.perform({CommandType::Press}));
    CHECK(transaction.crafted_quantity() == 2);
    CHECK(transaction.perform({CommandType::Craft, 0}));

    // 供能竞争、停供保护和请求顺序。
    Game energy;
    energy.new_game();
    energy.state.inventory.fill(100);
    for (int i = 2; i <= 4; ++i)
    {
        at_place(energy, i);
        CHECK(energy.perform({CommandType::Repair, i}));
    }
    for (int i = 0; i < 4; ++i)
    {
        CHECK(energy.perform({CommandType::BoostToggle, i}));
    }
    CHECK((energy.active_boosts() == std::array<bool, 4>{true, true, true, false}));
    CHECK(energy.perform({CommandType::BoostMoveUp, 3}));
    CHECK((energy.active_boosts() == std::array<bool, 4>{true, true, false, true}));
    CHECK(energy.perform({CommandType::BoostToggle, 1}));
    CHECK((energy.state.boost_order == std::array<int, 4>{0, 3, 2, -1}));
    CHECK(energy.crafted_quantity() == 2);
    for (int i = 2; i <= 4; ++i)
    {
        at_place(energy, i);
        CHECK(energy.perform({CommandType::Export, i}));
    }
    CHECK(energy.energy_capacity() == 0);
    CHECK((energy.active_boosts() == std::array<bool, 4>{}));
    CHECK(energy.ground_height(20, -32) > 0 && energy.ground_height(12, 31) > 0);
    at_place(energy, 5);
    CHECK(energy.perform({CommandType::Repair, 5}));
    CHECK(energy.perform({CommandType::Ending}));
    CHECK(energy.state.ending_seen);

    Game geometry;
    geometry.new_game();
    CHECK(geometry.ground_height(20, -32) == -2);
    CHECK(geometry.ground_height(12, 31) == -1.8f);
    for (int place = 0; place < kPlaceCount; ++place)
    {
        if (place == 1)
        {
            continue;
        }
        for (int sample = 0; sample <= 100; ++sample)
        {
            const float t = static_cast<float>(sample) / 100;
            const auto a = places()[1].position, b = places()[place].position;
            CHECK(geometry.ground_height(a.x + t * (b.x - a.x), a.z + t * (b.z - a.z)) > 0);
        }
    }
    const auto kept_inventory = Inventory{10, 7, 4, 2, 1};
    geometry.state.inventory = kept_inventory;
    geometry.state.player = {20, -2, -32};
    CHECK(geometry.update({}, 0.05f).rescued);
    CHECK(geometry.state.inventory == kept_inventory);
    CHECK(distance_xz(geometry.state.player, geometry.safe_position(0)) < 0.01f);
    Game damage;
    damage.new_game();
    damage.state.inventory = kept_inventory;
    damage.state.player = hazards()[0].position;
    damage.state.player.y = damage.ground_height(damage.state.player.x, damage.state.player.z);
    damage.state.game_seconds = 3.1f;
    damage.state.stability = 25;
    const auto hurt = damage.update({}, 0.05f);
    CHECK(hurt.hurt && hurt.rescued);
    CHECK(damage.state.inventory == kept_inventory && damage.state.stability == 100);

    // 输入边沿、定时采集、面板冻结与准确预览。
    Game control;
    control.new_game();
    at_node(control, 0);
    control.update(press(gizlet::Button::A), 0.05f);
    for (int frame = 0; frame < 60; ++frame)
    {
        control.update({}, 0.05f);
    }
    CHECK(control.state.inventory[0] == 1);
    const auto collected_count = control.state.inventory[0];
    gizlet::Input held_a;
    held_a.held_mask = gizlet::button_bit(gizlet::Button::A);
    for (int frame = 0; frame < 80; ++frame)
    {
        control.update(held_a, 0.05f);
    }
    CHECK(control.state.inventory[0] == collected_count);
    Game focus;
    focus.new_game();
    at_node(focus, 0);
    focus.update(press(gizlet::Button::A), 0.05f);
    for (int frame = 0; frame < 4; ++frame)
    {
        focus.update({}, 0.05f);
    }
    CHECK(focus.collect_progress > 0);
    before = focus.encode_snapshot();
    focus.suspend_input();
    CHECK(focus.collect_progress == 0 && focus.encode_snapshot() == before);
    for (int frame = 0; frame < 70; ++frame)
    {
        focus.update(held_a, 0.05f);
    }
    CHECK(focus.state.inventory[0] == 0);
    focus.update(press(gizlet::Button::A), 0.05f);
    for (int frame = 0; frame < 60; ++frame)
    {
        focus.update({}, 0.05f);
    }
    CHECK(focus.state.inventory[0] == 1);
    control.update(press(gizlet::Button::A), 0.05f);
    control.update(press(gizlet::Button::B), 0.05f);
    for (int frame = 0; frame < 70; ++frame)
    {
        control.update({}, 0.05f);
    }
    CHECK(control.state.inventory[0] == collected_count);
    control.state.player = geometry.safe_position(1);
    const float z_before = control.state.player.z;
    gizlet::Input up;
    up.move_y = -1;
    control.update(up, 0.05f);
    CHECK(control.state.player.z < z_before);
    control.update(press(gizlet::Button::Start), 0.05f);
    before = control.encode_snapshot();
    control.update(up, 0.05f);
    CHECK(control.panel == Panel::Pause && control.encode_snapshot() == before);
    control.update(press(gizlet::Button::B), 0.05f);
    CHECK(control.panel == Panel::None);
    control.update(press(gizlet::Button::Select), 0.05f);
    control.update(press(gizlet::Button::Y), 0.05f);
    CHECK(control.panel == Panel::None);
    at_place(control, 0);
    control.update({}, 0.01f);
    control.update(press(gizlet::Button::A), 0.01f);
    CHECK(control.panel == Panel::Facility);
    control.update(press(gizlet::Button::A), 0.01f);
    CHECK(control.panel == Panel::Craft);
    control.state.inventory = {20, 20, 20, 0, 0};
    control.state.press = true;
    before = control.encode_snapshot();
    control.update(press(gizlet::Button::A), 0.01f);
    CHECK(control.encode_snapshot() == before);
    control.update(press(gizlet::Button::A), 0.01f);
    CHECK(control.state.inventory[3] == 2 && control.state.inventory[0] == 18);

    // 普通节点耗尽、增益只改再生速率，不重置进度。
    Game regeneration;
    regeneration.new_game();
    const auto normal = std::find_if(
        nodes().begin(), nodes().end(), [](const NodeDef &node)
        { return !node.bootstrap && node.item == Item::Wood && node.region == Place::Sun; });
    CHECK(normal != nodes().end());
    if (normal != nodes().end())
    {
        const int index = static_cast<int>(normal - nodes().begin());
        at_node(regeneration, index);
        CHECK(regeneration.perform({CommandType::Collect, index}));
        CHECK(regeneration.state.node_progress[index] == 0);
        before = regeneration.encode_snapshot();
        CHECK(!regeneration.perform({CommandType::Collect, index}));
        CHECK(regeneration.encode_snapshot() == before);
        regeneration.state.places[2] = {true, true, true};
        CHECK(regeneration.perform({CommandType::BoostToggle, 1}));
        for (int frame = 0; frame < 20; ++frame)
        {
            regeneration.update({}, 0.05f);
        }
        CHECK(std::abs(regeneration.state.node_progress[index] - 2) < 0.001f);
        CHECK(regeneration.perform({CommandType::BoostToggle, 1}));
        for (int frame = 0; frame < 20; ++frame)
        {
            regeneration.update({}, 0.05f);
        }
        CHECK(std::abs(regeneration.state.node_progress[index] - 3) < 0.001f);
    }

    Game records_game;
    records_game.new_game();
    records_game.state.inventory.fill(20);
    at_place(records_game, 2);
    CHECK(records_game.perform({CommandType::Repair, 2}));
    before = records_game.encode_snapshot();
    CHECK(!records_game.perform({CommandType::ReadRecord, 0}));
    CHECK(records_game.encode_snapshot() == before);
    records_game.panel = Panel::Facility;
    records_game.tab = 2;
    records_game.target = {TargetKind::Place, 2};
    records_game.selection = 1;
    records_game.update(press(gizlet::Button::A), 0.01f);
    CHECK(records_game.panel == Panel::Record && records_game.target.index == -2);
    CHECK(records_game.panel_lines()[0].find("检查") != std::string::npos);
    records_game.update(press(gizlet::Button::A), 0.01f);
    CHECK(records_game.state.read_records == 0 && records_game.encode_snapshot() == before);
    records_game.state.player = records()[0].position;
    records_game.state.player.y =
        records_game.ground_height(records()[0].position.x, records()[0].position.z);
    CHECK(records_game.perform({CommandType::ReadRecord, 0}));
    before = records_game.encode_snapshot();
    CHECK(!records_game.perform({CommandType::ReadRecord, 0}));
    CHECK(records_game.encode_snapshot() == before && records_game.state.read_records == 1);
    Game read_saved;
    CHECK(read_saved.restore_snapshot(before) == LoadStatus::Ok);
    CHECK(read_saved.state.read_records == 1);
    CHECK(before.find("records 1 memory_seed") != std::string::npos);
    CHECK(before.find("landing_workshop -") != std::string::npos);
    CHECK(read_saved.restore_snapshot(envelope(replace_first(
              body_of(records_game), "memory_seed", "missing_record"))) == LoadStatus::Corrupt);
    CHECK(read_saved.restore_snapshot(
              envelope(replace_first(body_of(records_game), "records 1 memory_seed",
                                     "records 2 memory_seed memory_seed"))) == LoadStatus::Corrupt);
    CHECK(read_saved.restore_snapshot(envelope(
              replace_first(body_of(records_game), "records 1 memory_seed", "records 1"), 0)) ==
          LoadStatus::Migrated);
    CHECK(read_saved.state.read_records == 1);
    Game return_game;
    return_game.new_game();
    return_game.state.places[3] = {true, true, true};
    CHECK(!return_game.perform({CommandType::Return, 3}));
    CHECK(return_game.perform({CommandType::BoostToggle, 2}));
    CHECK(return_game.perform({CommandType::Return, 3}));
    CHECK(return_game.state.last_safe == 3);
    CHECK(return_game.perform({CommandType::BoostToggle, 2}));
    CHECK(!return_game.perform({CommandType::Return, 0}));
    CHECK(return_game.perform({CommandType::Return, 3}));

    // 同代快照、完整性、稳定ID、版本迁移与拒绝不覆盖。
    Game persistence;
    persistence.new_game();
    persistence.state.inventory = {13, 9, 7, 2, 3};
    persistence.state.muted = true;
    persistence.state.hints = false;
    persistence.state.node_progress.back() = 37.5f;
    const auto snapshot = persistence.encode_snapshot();
    const auto payload = body_of(persistence);
    Game loaded;
    CHECK(loaded.restore_snapshot(snapshot) == LoadStatus::Ok);
    CHECK(loaded.encode_snapshot() == snapshot);
    before = loaded.encode_snapshot();
    for (std::size_t length = 0; length < snapshot.size(); length += 97)
    {
        CHECK(loaded.restore_snapshot(snapshot.substr(0, length)) == LoadStatus::Corrupt);
        CHECK(loaded.encode_snapshot() == before);
    }
    CHECK(loaded.restore_snapshot(snapshot.substr(0, snapshot.size() - 1)) == LoadStatus::Corrupt);
    CHECK(loaded.restore_snapshot(snapshot + "x") == LoadStatus::Corrupt);
    auto altered = snapshot;
    altered.back() = 'X';
    CHECK(loaded.restore_snapshot(altered) == LoadStatus::Corrupt);
    CHECK(loaded.restore_snapshot(envelope(payload, 2)) == LoadStatus::Future);
    CHECK(loaded.restore_snapshot(envelope(payload, 1, 0, 2)) == LoadStatus::Future);
    CHECK(loaded.encode_snapshot() == before);
    CHECK(loaded.restore_snapshot(envelope(replace_first(payload, "wood 13", "wood -1"))) ==
          LoadStatus::Corrupt);
    CHECK(loaded.restore_snapshot(envelope(replace_first(payload, "wood 13", "wood 1000"))) ==
          LoadStatus::Corrupt);
    CHECK(loaded.restore_snapshot(envelope(replace_first(
              payload, "bootstrap_wood", "unknown_resource"))) == LoadStatus::Corrupt);
    CHECK(loaded.restore_snapshot(envelope(
              replace_first(payload, "bootstrap_wood", "bootstrap_stone"))) == LoadStatus::Corrupt);
    CHECK(loaded.restore_snapshot(envelope(replace_first(payload, "ending 0", "ending 1"))) ==
          LoadStatus::Corrupt);
    CHECK(loaded.restore_snapshot(envelope(
              replace_first(payload, "settings 0 1", "settings 2 1"))) == LoadStatus::Corrupt);
    CHECK(loaded.restore_snapshot(envelope(
              payload, 1, std::numeric_limits<std::uint64_t>::max())) == LoadStatus::Corrupt);
    Game last_generation;
    CHECK(last_generation.restore_snapshot(envelope(
              payload, 1, std::numeric_limits<std::uint64_t>::max() - 1)) == LoadStatus::Ok);
    at_place(last_generation, 0);
    const auto last_snapshot = last_generation.encode_snapshot();
    CHECK(!last_generation.perform({CommandType::Craft, 0}));
    CHECK(last_generation.encode_snapshot() == last_snapshot &&
          last_generation.valid_state(last_generation.state));
    CHECK(loaded.encode_snapshot() == before);
    Game migrated;
    CHECK(migrated.restore_snapshot(envelope(payload, 0, 12)) == LoadStatus::Migrated);
    CHECK(migrated.state.generation == 13 && migrated.save_requested);
    before = migrated.encode_snapshot();
    CHECK(migrated.restore_snapshot(envelope(
              payload, 0, std::numeric_limits<std::uint64_t>::max() - 1)) == LoadStatus::Corrupt);
    CHECK(migrated.encode_snapshot() == before && migrated.valid_state(migrated.state));
    CHECK(migrated.state.inventory == persistence.state.inventory);
    auto old_payload = replace_first(payload, "nodes " + std::to_string(nodes().size()),
                                     "nodes " + std::to_string(nodes().size() - 1));
    const auto first_node = old_payload.find("node bootstrap_wood ");
    CHECK(first_node != std::string::npos);
    if (first_node != std::string::npos)
    {
        old_payload.erase(first_node, old_payload.find('\n', first_node) - first_node + 1);
    }
    CHECK(migrated.restore_snapshot(envelope(old_payload, 0)) == LoadStatus::Migrated);
    CHECK(migrated.state.node_progress[0] == 90);
    CHECK(migrated.state.node_progress.back() == 37.5f);
    CHECK(migrated.restore_snapshot(envelope(replace_first(payload, "landing_workshop -", "0 -1"),
                                             0)) == LoadStatus::Migrated);
    CHECK(migrated.restore_snapshot(envelope(replace_first(payload, "landing_workshop -", "0 -1"),
                                             1)) == LoadStatus::Corrupt);
    auto bad = persistence.state;
    bad.inventory[0] = 1000;
    CHECK(!persistence.valid_state(bad));
    bad = persistence.state;
    bad.player.x = std::numeric_limits<float>::quiet_NaN();
    CHECK(!persistence.valid_state(bad));
    bad = persistence.state;
    bad.places[2].export_enabled = true;
    CHECK(!persistence.valid_state(bad));
    bad = persistence.state;
    bad.places[5] = {true, true, false};
    CHECK(!persistence.valid_state(bad));
    bad = persistence.state;
    bad.boost_order = {0, 0, -1, -1};
    CHECK(!persistence.valid_state(bad));
    bad = persistence.state;
    bad.node_progress[0] = std::numeric_limits<float>::infinity();
    CHECK(!persistence.valid_state(bad));
    persistence.state.player = {1000, 0, 1000};
    CHECK(loaded.restore_snapshot(persistence.encode_snapshot()) == LoadStatus::Ok);
    CHECK(distance_xz(loaded.state.player, loaded.safe_position(0)) < 0.01f);
    Game nonfinite;
    nonfinite.new_game();
    gizlet::Input invalid_axes;
    invalid_axes.move_x = invalid_axes.move_y = invalid_axes.look_x = invalid_axes.look_y =
        std::numeric_limits<float>::quiet_NaN();
    nonfinite.update(invalid_axes, 0.05f);
    CHECK(nonfinite.valid_state(nonfinite.state));
    at_place(nonfinite, 1);
    nonfinite.state.places[1].discovered = true;
    nonfinite.state.inventory = {2, 1, 0, 0, 0};
    CHECK(nonfinite.perform({CommandType::Craft, 0}));

    // 开场可关闭/回看，阅读滚动只改变显示，不改变成果。
    Game intro;
    intro.new_game();
    CHECK(intro.panel == Panel::None);
    intro.panel = Panel::Intro;
    before = intro.encode_snapshot();
    CHECK(intro.panel_action_count() == 0 && intro.panel_lines().size() >= 5);
    intro.update(press(gizlet::Button::Down), 0.01f);
    CHECK(intro.text_scroll == 1 && intro.encode_snapshot() == before);
    intro.update(press(gizlet::Button::B), 0.01f);
    CHECK(intro.panel == Panel::None && intro.text_scroll == 0 &&
          intro.encode_snapshot() == before);
    intro.panel = Panel::Journal;
    intro.tab = 1;
    CHECK(intro.panel_action_count() == 6);
    intro.update(press(gizlet::Button::A), 0.01f);
    CHECK(intro.panel == Panel::Intro && intro.page == 100 && intro.encode_snapshot() == before);
    intro.update(press(gizlet::Button::A), 0.01f);
    CHECK(intro.panel == Panel::Journal && intro.tab == 1 && intro.selection == 0);
    intro.selection = 1;
    intro.update(press(gizlet::Button::A), 0.01f);
    CHECK(intro.panel == Panel::Journal && intro.state.read_records == 0);
    intro.state.read_records = 1u << 2;
    intro.selection = 3;
    before = intro.encode_snapshot();
    intro.update(press(gizlet::Button::A), 0.01f);
    CHECK(intro.panel == Panel::Record && intro.target.index == 2 && intro.page == 100);
    intro.update(press(gizlet::Button::Down), 0.01f);
    CHECK(intro.text_scroll == 1 && intro.encode_snapshot() == before);
    intro.update(press(gizlet::Button::B), 0.01f);
    CHECK(intro.panel == Panel::Journal && intro.selection == 3 && intro.text_scroll == 0);

    // 砾的笔记只展示已知事实；阅读与滚动不成为新的世界事务。
    Game companion;
    companion.new_game();
    const auto text_of = [](const Game &game)
    {
        std::string text;
        for (const auto &line : game.companion_lines())
        {
            text += line + '\n';
        }
        return text;
    };
    CHECK(text_of(companion).find("向阳育苗场") == std::string::npos);
    CHECK(text_of(companion).find("旧中枢曾抽走") == std::string::npos);
    companion.state.places[2].discovered = true;
    CHECK(text_of(companion).find("向阳育苗场") != std::string::npos);
    companion.state.hints = false;
    companion.panel = Panel::Journal;
    companion.tab = 1;
    companion.selection = 5;
    before = companion.encode_snapshot();
    companion.update(press(gizlet::Button::A), 0.01f);
    CHECK(companion.panel == Panel::Companion && companion.panel_action_count() == 0);
    CHECK(companion.panel_lines() == companion.companion_lines());
    companion.update(press(gizlet::Button::Down), 0.01f);
    CHECK(companion.text_scroll == 1 && companion.encode_snapshot() == before);
    companion.update(press(gizlet::Button::B), 0.01f);
    CHECK(companion.panel == Panel::Journal && companion.tab == 1 &&
          companion.selection == 5 && companion.encode_snapshot() == before);

    // 正常确认只扣料一次，面板不耗尽首次反馈，关闭时开始一次。
    Game feedback;
    feedback.new_game();
    feedback.state.places[2].discovered = true;
    feedback.state.last_safe = 2;
    feedback.state.inventory.fill(100);
    at_place(feedback, 2);
    feedback.panel = Panel::Facility;
    feedback.target = {TargetKind::Place, 2};
    auto feedback_event = feedback.update(press(gizlet::Button::A), 0.01f);
    CHECK(feedback_event.repaired && !feedback_event.repair_started);
    CHECK(feedback.state.places[2].repaired && feedback.repair_place == 2 &&
          feedback.repair_flash == 0 && !feedback.companion_notice.empty());
    before = feedback.encode_snapshot();
    const auto materials = feedback.state.inventory;
    for (int frame = 0; frame < 80; ++frame)
    {
        feedback_event = feedback.update({}, 0.05f);
    }
    CHECK(!feedback_event.repair_started && feedback.repair_flash == 0 &&
          feedback.encode_snapshot() == before);
    feedback_event = feedback.update(press(gizlet::Button::B), 0.01f);
    CHECK(feedback.panel == Panel::None && feedback_event.repair_started &&
          feedback.repair_flash == 1.2f && feedback.encode_snapshot() == before);
    feedback.update(press(gizlet::Button::Start), 0.01f);
    feedback.update({}, 0.05f);
    CHECK(feedback.panel == Panel::Pause && feedback.repair_flash == 1.2f);
    feedback_event = feedback.update(press(gizlet::Button::B), 0.01f);
    CHECK(!feedback_event.repair_started && feedback.repair_flash == 1.2f);
    feedback_event = feedback.update({}, 0.05f);
    CHECK(!feedback_event.repair_started && feedback.repair_flash < 1.2f &&
          feedback.state.inventory == materials);
    CHECK(!feedback.perform({CommandType::Repair, 2}) && feedback.state.inventory == materials);
    feedback_event = feedback.update({}, 0.05f);
    CHECK(!feedback_event.repair_started);
    Game feedback_loaded;
    CHECK(feedback_loaded.restore_snapshot(feedback.encode_snapshot()) == LoadStatus::Ok);
    feedback_loaded.panel = Panel::None;
    CHECK(!feedback_loaded.update({}, 0.01f).repair_started &&
          feedback_loaded.repair_place == -1 && feedback_loaded.companion_notice.empty());

    // 先兆允许中途靠近，同一周期不重播，面板不推进声音节拍。
    Game warning;
    warning.new_game();
    warning.state.player = hazards()[0].position + gizlet::Vec3{7.9f, 0, 0};
    warning.state.player.y = warning.ground_height(warning.state.player.x, warning.state.player.z);
    warning.state.game_seconds = 2.4f;
    CHECK(warning.update({}, 0.01f).warning);
    CHECK(!warning.update({}, 0.01f).warning);
    warning.panel = Panel::Pause;
    before = warning.encode_snapshot();
    CHECK(!warning.update({}, 0.05f).warning && warning.encode_snapshot() == before);
    warning.panel = Panel::None;
    warning.state.game_seconds = 7.4f;
    CHECK(warning.update({}, 0.01f).warning);
    warning.state.player.x += 1;
    warning.state.game_seconds = 12.4f;
    CHECK(!warning.update({}, 0.01f).warning);

    Game ending_game;
    ending_game.new_game();
    ending_game.state.inventory.fill(100);
    for (int i = 2; i <= 5; ++i)
    {
        at_place(ending_game, i);
        CHECK(ending_game.perform({CommandType::Repair, i}));
    }
    ending_game.panel = Panel::Ending;
    const auto pending_ending = ending_game.encode_snapshot();
    ending_game.update(press(gizlet::Button::Down), 0.01f);
    CHECK(ending_game.text_scroll == 1 && ending_game.page == 0 &&
          ending_game.encode_snapshot() == pending_ending);
    ending_game.update(press(gizlet::Button::A), 0.01f);
    CHECK(ending_game.page == 1 && !ending_game.state.ending_seen && ending_game.text_scroll == 0);
    ending_game.update(press(gizlet::Button::B), 0.01f);
    CHECK(!ending_game.state.ending_seen);
    ending_game.panel = Panel::Ending;
    ending_game.page = 1;
    ending_game.update(press(gizlet::Button::A), 0.01f);
    CHECK(ending_game.state.ending_seen && ending_game.panel == Panel::Facility);
    for (int panel = 0; panel <= static_cast<int>(Panel::Help); ++panel)
    {
        ending_game.panel = static_cast<Panel>(panel);
        ending_game.target = {TargetKind::Place, 5};
        ending_game.tab = 0;
        CHECK(panel == 0 || !ending_game.panel_lines().empty());
        ending_game.chinese = false;
        CHECK(panel == 0 || !ending_game.panel_lines().empty());
        ending_game.chinese = true;
    }
#undef CHECK
    std::printf("能源岛自测：%d项检查，%d失败；六种主线顺序、事务、供能、输入、恢复与快照。\n",
                checks, failed);
    return failed == 0;
}

} // namespace energy_island

#ifdef ENERGY_ISLAND_SELF_TEST_MAIN
int main()
{
    return energy_island::game_self_test() ? 0 : 1;
}
#endif

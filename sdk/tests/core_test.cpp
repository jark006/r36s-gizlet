#include "test_harness.hpp"

#include "gizlet/clock.hpp"
#include "gizlet/env.hpp"
#include "gizlet/gfx.hpp"
#include "gizlet/input.hpp"
#include "gizlet/math3d.hpp"
#include "gizlet/menu.hpp"
#include "gizlet/save.hpp"
#include "gizlet_device_input.h"

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string_view>
#include <string>
#include <unistd.h>

namespace {

std::filesystem::path make_temp_dir()
{
    char pattern[] = "/tmp/gizlet-sdk-test-XXXXXX";
    const char *created = mkdtemp(pattern);
    CHECK(created != nullptr);
    return std::filesystem::path{created};
}

gizlet::InputSample sample_with(std::uint32_t buttons = 0, std::uint32_t presses = 0)
{
    gizlet::InputSample sample{};
    sample.buttons = buttons;
    sample.presses = presses;
    return sample;
}

} // namespace

TEST(env_helpers)
{
    setenv("GIZLET_SDK_TEST_INT", "42", 1);
    CHECK_EQ(gizlet::env_int("GIZLET_SDK_TEST_INT", 0, 0, 100), 42);
    CHECK_EQ(gizlet::env_int("GIZLET_SDK_TEST_INT", 7, 50, 100), 7);
    setenv("GIZLET_SDK_TEST_INT", "+12x", 1);
    CHECK_EQ(gizlet::env_int("GIZLET_SDK_TEST_INT", 9, 0, 100), 9);
    unsetenv("GIZLET_SDK_TEST_INT");
    CHECK_EQ(gizlet::env_int("GIZLET_SDK_TEST_INT", 9, 0, 100), 9);

    unsetenv("GIZLET_SDK_TEST_FLAG");
    CHECK(!gizlet::env_flag("GIZLET_SDK_TEST_FLAG"));
    setenv("GIZLET_SDK_TEST_FLAG", "0", 1);
    CHECK(!gizlet::env_flag("GIZLET_SDK_TEST_FLAG"));
    setenv("GIZLET_SDK_TEST_FLAG", "1", 1);
    CHECK(gizlet::env_flag("GIZLET_SDK_TEST_FLAG"));
    unsetenv("GIZLET_SDK_TEST_FLAG");

    setenv("GIZLET_LANG", "en-US", 1);
    CHECK_EQ(gizlet::language(), "en");
    CHECK(!gizlet::prefer_chinese());
    setenv("GIZLET_LANG", "zh-CN", 1);
    CHECK_EQ(gizlet::language(), "zh");
    CHECK(gizlet::prefer_chinese());
    unsetenv("GIZLET_LANG");
}

TEST(clock_fixed_delta)
{
    gizlet::Clock clock;
    clock.reset(100.0);
    CHECK(std::abs(clock.tick_at(100.5) - 0.25) < 1e-9);
    CHECK(std::abs(clock.elapsed() - 0.5) < 1e-9);

    setenv("GIZLET_SDK_FIXED_DELTA_MS", "20", 1);
    setenv("GIZLET_SDK_FRAMES", "5", 1);
    setenv("GIZLET_SDK_AUDIO", "0", 1);
    unsetenv("GIZLET_SDK_AUTOPLAY");
    unsetenv("GIZLET_SDK_SCREENSHOT");
    unsetenv("GIZLET_SDK_DEBUG_STATE");
    const auto options = gizlet::run_options();
    CHECK_EQ(options.frames, 5);
    CHECK_EQ(options.fixed_delta_ms, 20);
    CHECK(!options.audio);
    CHECK(!options.persist_saves);
    const float delta = gizlet::run_delta(options, clock);
    CHECK(std::abs(delta - 0.02f) < 1e-6f);
    unsetenv("GIZLET_SDK_FIXED_DELTA_MS");
    unsetenv("GIZLET_SDK_FRAMES");
    unsetenv("GIZLET_SDK_AUDIO");
}

TEST(save_atomic_and_score)
{
    const auto dir = make_temp_dir();
    setenv("GIZLET_SAVE_DIR", dir.c_str(), 1);
    const auto path = gizlet::save_path("progress.txt");
    CHECK(path == dir / "progress.txt");
    CHECK(gizlet::save_write_text(path, "line1\nline2"));
    const auto loaded = gizlet::save_read_text(path);
    CHECK(loaded.has_value());
    CHECK_EQ(*loaded, std::string{"line1\nline2"});

    const gizlet::ScoreSignature signature{'T', 'E', 'S', 'T'};
    const auto score_path = gizlet::save_path("score.bin");
    CHECK(!gizlet::load_high_score(score_path, signature).has_value());
    CHECK(!gizlet::save_high_score(score_path, signature, -1));
    CHECK(gizlet::save_high_score(score_path, signature, 12345));
    CHECK_EQ(gizlet::load_high_score(score_path, signature).value_or(-1), 12345);
    CHECK(!gizlet::load_high_score(score_path, signature, 100).has_value());
    const gizlet::ScoreSignature wrong{'X', 'E', 'S', 'T'};
    CHECK(!gizlet::load_high_score(score_path, wrong).has_value());

    // 绝对路径不受 GIZLET_SAVE_DIR 影响。
    const auto explicit_path = dir / "explicit.txt";
    CHECK(gizlet::save_path(explicit_path) == explicit_path);
    unsetenv("GIZLET_SAVE_DIR");
    std::filesystem::remove_all(dir);
}

TEST(math3d_matrices)
{
    const auto identity = gizlet::Mat4::identity();
    const auto translated = gizlet::Mat4::translation({1.0f, 2.0f, 3.0f});
    const auto product = translated * identity;
    CHECK(product.m[12] == 1.0f);
    CHECK(product.m[13] == 2.0f);
    CHECK(product.m[14] == 3.0f);
    const auto round_trip = gizlet::Mat4::from_raylib(translated.to_raylib());
    for (std::size_t i = 0; i < 16; ++i) {
        CHECK(round_trip.m[i] == translated.m[i]);
    }
    const auto perspective = gizlet::Mat4::perspective(1.0f, 4.0f / 3.0f, 0.1f, 100.0f);
    CHECK(perspective.m[11] == -1.0f);
    const auto look = gizlet::Mat4::look_at({0.0f, 0.0f, 5.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f});
    CHECK(look.m[14] == -5.0f);
}

TEST(input_samples_and_actions)
{
    gizlet::InputDevice device;
    device.apply_sample(sample_with(0, 0));
    CHECK(!device.input().down(gizlet::Button::A));
    CHECK(!device.input().down(gizlet::Button::Up));

    // 按下边沿与快速点击（presses）均产生 pressed。
    auto sample = sample_with(gizlet::button_bit(gizlet::Button::A));
    device.apply_sample(sample);
    CHECK(device.input().down(gizlet::Button::A));
    CHECK(device.input().pressed(gizlet::Button::A));
    CHECK(gizlet::action_pressed(device.input(), gizlet::Action::Confirm));

    device.apply_sample(sample_with(0, gizlet::button_bit(gizlet::Button::B)));
    CHECK(!device.input().down(gizlet::Button::A));
    CHECK(device.input().released(gizlet::Button::A));
    CHECK(device.input().pressed(gizlet::Button::B));

    // 方向键合成移动向量；摇杆优先。
    device.apply_sample(sample_with(gizlet::button_bit(gizlet::Button::Right)));
    CHECK(device.input().move_x == 1.0f);
    CHECK(device.input().move_y == 0.0f);
    sample = sample_with(0, 0);
    sample.left_x = 0.5f;
    sample.left_y = -0.25f;
    sample.right_x = 0.75f;
    device.apply_sample(sample);
    CHECK(device.input().move_x == 0.5f);
    CHECK(device.input().move_y == -0.25f);
    CHECK(device.input().look_x == 0.75f);

    // 退出由菜单决定，Start + Select 与系统guide均不产生游戏退出动作。
    device.apply_sample(sample_with(gizlet::button_bit(gizlet::Button::Start) |
                                    gizlet::button_bit(gizlet::Button::Select)));
    CHECK(!gizlet::action_down(device.input(), gizlet::Action::Quit));
    CHECK(!gizlet::action_pressed(device.input(), gizlet::Action::Quit));

    device.apply_sample(sample_with(0, 0));
    sample = sample_with(gizlet::button_bit(gizlet::Button::Start));
    sample.guide = true;
    device.apply_sample(sample);
    CHECK(!gizlet::action_down(device.input(), gizlet::Action::Quit));
    CHECK(!gizlet::action_pressed(device.input(), gizlet::Action::Quit));
    CHECK(device.input().guide_pressed);

    // 按钮标签遵循默认映射。
    unsetenv("GIZLET_SWAP_AB");
    unsetenv("GIZLET_INPUT_CONFIG");
    gizlet::InputDevice fresh;
    CHECK(!fresh.swap_ab());
    CHECK_EQ(std::string{fresh.button_label(gizlet::Button::A)}, std::string{"A"});
    setenv("GIZLET_SWAP_AB", "1", 1);
    gizlet::InputDevice swapped;
    CHECK(swapped.swap_ab());
    CHECK_EQ(std::string{swapped.button_label(gizlet::Button::A)}, std::string{"B"});
    CHECK_EQ(std::string{swapped.button_label(gizlet::Button::B)}, std::string{"A"});
    unsetenv("GIZLET_SWAP_AB");
}

TEST(device_input_rules_via_c_abi)
{
    // 默认映射：K 是 A，J 是 B。
    gizlet_input *defaults = gizlet_input_new_mapping(nullptr, 0);
    CHECK(defaults != nullptr);
    std::uint64_t low = 0;
    const int key_k = gizlet_input_key_index("KeyK");
    const int key_j = gizlet_input_key_index("KeyJ");
    CHECK(key_k >= 0 && key_j >= 0);
    low |= std::uint64_t{1} << key_k;
    gizlet_input_state state{};
    gizlet_input_resolve(defaults, low, 0, nullptr, 0, nullptr, &state);
    CHECK((state.buttons & (1u << GIZLET_INPUT_A)) != 0);
    CHECK((state.buttons & (1u << GIZLET_INPUT_B)) == 0);
    CHECK(state.keyboard_is_gamepad != 0);

    // 自定义映射把 KeyK 改到 B；保留键 Escape 不生效。
    const char *json = R"json({"version":1,"keyboard":{"a":["Space","Enter"],"b":["Escape","KeyK"]}})json";
    gizlet_input *custom = gizlet_input_new_mapping(json, 0);
    CHECK(custom != nullptr);
    gizlet_input_resolve(custom, low, 0, nullptr, 0, nullptr, &state);
    CHECK((state.buttons & (1u << GIZLET_INPUT_A)) == 0);
    CHECK((state.buttons & (1u << GIZLET_INPUT_B)) != 0);

    // 摇杆：死区外按比例缩放，死区内为 0。
    gizlet_input_pad pad{};
    pad.axes[0] = 0.1f;
    gizlet_input_resolve(defaults, 0, 0, &pad, 1, nullptr, &state);
    CHECK(state.sticks[0] == 0.0f);
    pad.axes[0] = 0.6f;
    gizlet_input_resolve(defaults, 0, 0, &pad, 1, nullptr, &state);
    CHECK(std::abs(state.sticks[0] - 0.5f) < 1e-5f);

    // 手柄存在时键盘不再充当虚拟手柄，且 A/B 交换作用于手柄位置。
    pad = {};
    pad.buttons[1] = 1; // east（默认 A）
    gizlet_input *swapped = gizlet_input_new_mapping(nullptr, 1);
    gizlet_input_resolve(swapped, 0, 0, &pad, 1, nullptr, &state);
    CHECK(state.keyboard_is_gamepad == 0);
    CHECK((state.buttons & (1u << GIZLET_INPUT_A)) == 0);
    CHECK((state.buttons & (1u << GIZLET_INPUT_B)) != 0);
    pad.buttons[1] = 0;
    pad.buttons[0] = 1; // south 交换后成为 A
    gizlet_input_resolve(swapped, 0, 0, &pad, 1, nullptr, &state);
    CHECK((state.buttons & (1u << GIZLET_INPUT_A)) != 0);
    CHECK_EQ(std::string{gizlet_input_version()}, std::string{"2.1.0"});
    gizlet_input_free(defaults);
    gizlet_input_free(custom);
    gizlet_input_free(swapped);
}

TEST(game_menu_state_machine)
{
    gizlet::GameMenu menu;
    gizlet::InputDevice device;
    unsetenv("GIZLET_SWAP_AB");
    unsetenv("GIZLET_INPUT_CONFIG");
    auto press = [&](gizlet::Button button) {
        device.apply_sample(sample_with(gizlet::button_bit(button)));
        const auto command =
            menu.update(gizlet::GameScreen::Title, device.input(), 0.016f);
        device.apply_sample(sample_with(0, 0));
        return command;
    };
    CHECK_EQ(std::string{menu.dialog() == gizlet::MenuDialog::None ? "none" : "other"},
             std::string{"none"});
    CHECK(press(gizlet::Button::A) == gizlet::MenuCommand::Start);

    // 标题页下移到操作说明并打开帮助。
    menu = gizlet::GameMenu{};
    device.apply_sample(sample_with(gizlet::button_bit(gizlet::Button::Down)));
    menu.update(gizlet::GameScreen::Title, device.input(), 0.016f);
    device.apply_sample(sample_with(0, 0));
    device.apply_sample(sample_with(gizlet::button_bit(gizlet::Button::A)));
    menu.update(gizlet::GameScreen::Title, device.input(), 0.016f);
    CHECK(menu.dialog() == gizlet::MenuDialog::Help);
    device.apply_sample(sample_with(0, 0));
    device.apply_sample(sample_with(gizlet::button_bit(gizlet::Button::B)));
    menu.update(gizlet::GameScreen::Title, device.input(), 0.016f);
    CHECK(menu.dialog() == gizlet::MenuDialog::None);
    device.apply_sample(sample_with(0, 0));
    menu.show_help();
    device.apply_sample(sample_with(gizlet::button_bit(gizlet::Button::A)));
    CHECK(menu.update(gizlet::GameScreen::Title, device.input(), 0.016f) ==
          gizlet::MenuCommand::None);
    CHECK(menu.dialog() == gizlet::MenuDialog::None);
    device.apply_sample(sample_with(0, 0));

    // 暂停页 B 继续，Start 也继续。
    menu = gizlet::GameMenu{};
    device.apply_sample(sample_with(gizlet::button_bit(gizlet::Button::B)));
    CHECK(menu.update(gizlet::GameScreen::Pause, device.input(), 0.016f) ==
          gizlet::MenuCommand::Resume);
    device.apply_sample(sample_with(0, 0));
    device.apply_sample(sample_with(gizlet::button_bit(gizlet::Button::Start)));
    CHECK(menu.update(gizlet::GameScreen::Pause, device.input(), 0.016f) ==
          gizlet::MenuCommand::Resume);

    // 暂停页选择退出需要确认弹窗。
    menu = gizlet::GameMenu{};
    for (int i = 0; i < 4; ++i) {
        device.apply_sample(sample_with(gizlet::button_bit(gizlet::Button::Down)));
        menu.update(gizlet::GameScreen::Pause, device.input(), 0.5f);
        device.apply_sample(sample_with(0, 0));
    }
    device.apply_sample(sample_with(gizlet::button_bit(gizlet::Button::A)));
    CHECK(menu.update(gizlet::GameScreen::Pause, device.input(), 0.016f) ==
          gizlet::MenuCommand::None);
    CHECK(menu.dialog() == gizlet::MenuDialog::Quit);
    device.apply_sample(sample_with(0, 0));
    device.apply_sample(sample_with(gizlet::button_bit(gizlet::Button::Down)));
    menu.update(gizlet::GameScreen::Pause, device.input(), 0.016f);
    device.apply_sample(sample_with(0, 0));
    device.apply_sample(sample_with(gizlet::button_bit(gizlet::Button::A)));
    CHECK(menu.update(gizlet::GameScreen::Pause, device.input(), 0.016f) ==
          gizlet::MenuCommand::Exit);

    // 启用设置条目后，标题页第三项返回 Settings 命令。
    menu = gizlet::GameMenu{};
    menu.set_settings_enabled(true);
    CHECK(menu.settings_enabled());
    for (int i = 0; i < 2; ++i) {
        device.apply_sample(sample_with(gizlet::button_bit(gizlet::Button::Down)));
        menu.update(gizlet::GameScreen::Title, device.input(), 0.5f);
        device.apply_sample(sample_with(0, 0));
    }
    device.apply_sample(sample_with(gizlet::button_bit(gizlet::Button::A)));
    CHECK(menu.update(gizlet::GameScreen::Title, device.input(), 0.016f) ==
          gizlet::MenuCommand::Settings);
    device.apply_sample(sample_with(0, 0));

    // 同时启用设置与关于时，标题页依次为开始、帮助、设置、关于、退出。
    menu = gizlet::GameMenu{};
    menu.set_settings_enabled(true);
    menu.set_about_enabled(true);
    for (int i = 0; i < 3; ++i) {
        device.apply_sample(sample_with(gizlet::button_bit(gizlet::Button::Down)));
        menu.update(gizlet::GameScreen::Title, device.input(), 0.5f);
        device.apply_sample(sample_with(0, 0));
    }
    device.apply_sample(sample_with(gizlet::button_bit(gizlet::Button::A)));
    CHECK(menu.update(gizlet::GameScreen::Title, device.input(), 0.016f) ==
          gizlet::MenuCommand::About);
    device.apply_sample(sample_with(0, 0));
}

TEST(icon_map_and_utf8)
{
    const auto dir = make_temp_dir();
    const auto icon_path = dir / "phosphor-icons.json";
    {
        std::ofstream file{icon_path};
        file << "{\n  \"gear\": 57635,\n  \"play\": 57486\n}\n";
    }
    std::string config_path = icon_path.string();
    gizlet::GfxConfig config{};
    config.icon_map = config_path.c_str();
    gizlet::Gfx gfx;
    CHECK(gfx.init(config));
    CHECK(gfx.icon_codepoint("gear") == std::optional<int>{57635});
    CHECK(gfx.icon_codepoint("play") == std::optional<int>{57486});
    CHECK(!gfx.icon_codepoint("missing").has_value());
    gfx.shutdown();
    std::filesystem::remove_all(dir);

    std::string_view invalid{"\xffx"};
    CHECK(gizlet::next_codepoint(invalid) == 0xfffdu);
    CHECK_EQ(invalid, std::string_view{"x"});
    std::string_view emoji{"\xf0\x9f\x98\x80"};
    CHECK(gizlet::next_codepoint(emoji) == 0x1f600u);
    CHECK(emoji.empty());
}

int main()
{
    return run_tests();
}

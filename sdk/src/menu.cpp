#include "gizlet/menu.hpp"

#include "gizlet/color.hpp"
#include "gizlet/env.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <string>
#include <string_view>

namespace gizlet {
namespace {

enum class Choice {
    Start,
    Resume,
    Help,
    Settings,
    About,
    Restart,
    Title,
    Exit,
    Back,
    Accept
};

std::span<const Choice> rows(GameScreen screen, MenuDialog dialog, bool settings_enabled,
                             bool about_enabled)
{
    using enum Choice;
    static constexpr std::array<Choice, 3> title{Start, Help, Exit};
    static constexpr std::array<Choice, 4> title_settings{Start, Help, Settings, Exit};
    static constexpr std::array<Choice, 4> title_about{Start, Help, About, Exit};
    static constexpr std::array<Choice, 5> title_all{Start, Help, Settings, About, Exit};
    static constexpr std::array<Choice, 5> pause{Resume, Restart, Help, Title, Exit};
    static constexpr std::array<Choice, 6> pause_settings{Resume, Restart, Help, Settings, Title, Exit};
    static constexpr std::array<Choice, 3> over{Start, Title, Exit};
    static constexpr std::array<Choice, 1> back{Back};
    static constexpr std::array<Choice, 2> confirm{Back, Accept};
    switch (dialog) {
    case MenuDialog::Help: return back;
    case MenuDialog::Restart:
    case MenuDialog::ReturnToTitle:
    case MenuDialog::Quit: return confirm;
    case MenuDialog::None: break;
    }
    switch (screen) {
    case GameScreen::Title:
        if (settings_enabled && about_enabled) {
            return title_all;
        }
        if (settings_enabled) {
            return title_settings;
        }
        if (about_enabled) {
            return title_about;
        }
        return title;
    case GameScreen::Pause:
        return settings_enabled ? std::span<const Choice>{pause_settings}
                                : std::span<const Choice>{pause};
    case GameScreen::Over: return over;
    case GameScreen::Play: return {};
    }
    return {};
}

const char *choice_label(Choice choice, MenuDialog dialog, bool chinese)
{
    using enum Choice;
    switch (choice) {
    case Start: return chinese ? "开始游戏" : "Start Game";
    case Resume: return chinese ? "继续游戏" : "Resume";
    case Help: return chinese ? "操作说明" : "How to Play";
    case Settings: return chinese ? "设置" : "Settings";
    case About: return chinese ? "关于" : "About";
    case Restart: return chinese ? "重新开始" : "Restart";
    case Title: return chinese ? "返回主菜单" : "Main Menu";
    case Exit: return chinese ? "退出游戏" : "Quit Game";
    case Back:
        return dialog == MenuDialog::None ? (chinese ? "返回" : "Back")
                                          : (chinese ? "取消" : "Cancel");
    case Accept:
        switch (dialog) {
        case MenuDialog::Restart: return chinese ? "重新开始" : "Restart";
        case MenuDialog::ReturnToTitle: return chinese ? "返回主菜单" : "Main Menu";
        case MenuDialog::Quit: return chinese ? "退出游戏" : "Quit Game";
        case MenuDialog::None:
        case MenuDialog::Help: break;
        }
        return chinese ? "确定" : "Confirm";
    }
    return "";
}

bool swapped_ab()
{
    const auto *swap = env_string("GIZLET_SWAP_AB");
    return swap != nullptr && std::string_view{swap} == "1" &&
           env_string("GIZLET_INPUT_CONFIG") == nullptr;
}

std::string hint_text(GameScreen screen, MenuDialog dialog, bool chinese)
{
    const bool swap = swapped_ab();
    const char *confirm = swap ? "B" : "A";
    const char *back = swap ? "A" : "B";
    if (dialog == MenuDialog::Help) {
        return chinese ? (std::string{confirm} + " 或 " + back + " 返回")
                       : (std::string{confirm} + " or " + back + ": Back");
    }
    if (dialog != MenuDialog::None) {
        return chinese ? (std::string{"方向键 选择  "} + confirm + " 确认  " + back + " 取消")
                       : (std::string{"D-pad: Select  "} + confirm + ": Confirm  " + back + ": Cancel");
    }
    if (screen == GameScreen::Title) {
        return chinese ? (std::string{"上下选择  "} + confirm + " 确认  " + back + " 退出")
                       : (std::string{"Up/Down: Select  "} + confirm + ": Confirm  " + back + ": Quit");
    }
    if (screen == GameScreen::Pause) {
        return chinese ? (std::string{"上下选择  "} + confirm + " 确认  " + back + " 继续")
                       : (std::string{"Up/Down: Select  "} + confirm + ": Confirm  " + back + ": Resume");
    }
    return chinese ? (std::string{"上下选择  "} + confirm + " 确认  " + back + " 返回")
                   : (std::string{"Up/Down: Select  "} + confirm + ": Confirm  " + back + ": Back");
}

} // namespace

void GameMenu::open(MenuDialog dialog)
{
    dialog_ = dialog;
    dialog_selected_ = 0;
    held_direction_ = 0;
}

void GameMenu::move(float axis, float delta, std::size_t count)
{
    if (count < 2) {
        return;
    }
    const int direction = axis < -0.55f ? -1 : axis > 0.55f ? 1 : 0;
    if (direction == 0) {
        held_direction_ = 0;
        return;
    }
    if (direction == held_direction_) {
        repeat_after_ -= delta;
        if (repeat_after_ > 0.0f) {
            return;
        }
        repeat_after_ = 0.11f;
    } else {
        held_direction_ = direction;
        repeat_after_ = 0.33f;
    }
    auto &selection = dialog_ == MenuDialog::None ? selected_ : dialog_selected_;
    selection = (selection + (direction < 0 ? count - 1 : 1)) % count;
}

MenuCommand GameMenu::update(GameScreen screen, const Input &input, float delta)
{
    if (screen == GameScreen::Play) {
        return MenuCommand::None;
    }
    if (action_pressed(input, Action::Back)) {
        if (dialog_ != MenuDialog::None) {
            open(MenuDialog::None);
            return MenuCommand::None;
        }
        switch (screen) {
        case GameScreen::Title: return MenuCommand::Exit;
        case GameScreen::Pause: return MenuCommand::Resume;
        case GameScreen::Over: return MenuCommand::Title;
        case GameScreen::Play: break;
        }
    }
    if (screen == GameScreen::Pause && dialog_ == MenuDialog::None &&
        action_pressed(input, Action::Pause)) {
        return MenuCommand::Resume;
    }

    const auto choices = rows(screen, dialog_, settings_enabled_, about_enabled_);
    move(input.move_y, delta, choices.size());
    if (!action_pressed(input, Action::Confirm) || choices.empty()) {
        return MenuCommand::None;
    }
    switch (choices[selected()]) {
    case Choice::Start: return MenuCommand::Start;
    case Choice::Resume: return MenuCommand::Resume;
    case Choice::Help: open(MenuDialog::Help); break;
    case Choice::Settings: return MenuCommand::Settings;
    case Choice::About: return MenuCommand::About;
    case Choice::Restart: open(MenuDialog::Restart); break;
    case Choice::Title:
        if (screen != GameScreen::Pause) {
            return MenuCommand::Title;
        }
        open(MenuDialog::ReturnToTitle);
        break;
    case Choice::Exit:
        if (screen != GameScreen::Pause) {
            return MenuCommand::Exit;
        }
        open(MenuDialog::Quit);
        break;
    case Choice::Back: open(MenuDialog::None); break;
    case Choice::Accept:
        switch (dialog_) {
        case MenuDialog::Restart: return MenuCommand::Start;
        case MenuDialog::ReturnToTitle: return MenuCommand::Title;
        case MenuDialog::Quit: return MenuCommand::Exit;
        case MenuDialog::None:
        case MenuDialog::Help: break;
        }
        break;
    }
    return MenuCommand::None;
}

void draw_game_menu(Gfx &gfx, GameScreen screen, const GameMenu &menu, const MenuCopy &copy,
                    Color accent, std::string_view summary)
{
    const auto choices = rows(screen, menu.dialog(), menu.settings_enabled(), menu.about_enabled());
    if (choices.empty()) {
        return;
    }
    const bool chinese = prefer_chinese();
    const float width = gfx.width();
    const float height = gfx.height();
    const float s = std::max(std::min(width / 640.0f, height / 480.0f), 0.25f);
    const float ox = (width - 640.0f * s) * 0.5f;
    const float oy = (height - 480.0f * s) * 0.5f;
    const auto X = [&](float value) { return ox + value * s; };
    const auto Y = [&](float value) { return oy + value * s; };
    const auto S = [&](float value) { return value * s; };

    constexpr Color kText{237, 245, 250, 255};
    constexpr Color kMuted{173, 189, 209, 255};
    constexpr Color kPanel{15, 23, 38, 250};
    constexpr Color kRow{31, 43, 61, 255};

    std::string_view heading = copy.title;
    std::string_view detail = summary;
    if (screen == GameScreen::Pause) {
        heading = chinese ? "游戏暂停" : "Paused";
    } else if (screen == GameScreen::Over) {
        heading = copy.result_title;
    }
    switch (menu.dialog()) {
    case MenuDialog::Help:
        heading = chinese ? "操作说明" : "How to Play";
        detail = copy.goal;
        break;
    case MenuDialog::Restart:
        heading = chinese ? "重新开始？" : "Restart?";
        detail = chinese ? "本局进度将被清除。" : "Current progress will be lost.";
        break;
    case MenuDialog::ReturnToTitle:
        heading = chinese ? "返回主菜单？" : "Return to Main Menu?";
        detail = chinese ? "本局游戏将结束。" : "The current game will end.";
        break;
    case MenuDialog::Quit:
        heading = chinese ? "退出游戏？" : "Quit Game?";
        detail = chinese ? "本局游戏将结束。" : "The current game will end.";
        break;
    case MenuDialog::None: break;
    }

    const bool help = menu.dialog() == MenuDialog::Help;
    const std::string hint = hint_text(screen, menu.dialog(), chinese);
    float panel_x = X(84.0f);
    float panel_y = Y(49.0f);
    float panel_w = S(472.0f);
    float panel_h = S(371.0f);
    const float hint_y = help ? 173.0f + static_cast<float>(copy.help.size()) * 32.0f + 15.0f
                              : 383.0f;
    if (help) {
        const auto width_of = [&](std::string_view text, float scale,
                                  FontWeight weight = FontWeight::Regular) {
            const TextBounds bounds = gfx.text_bounds(scale * s, text, weight);
            return bounds.right - bounds.left;
        };
        float content_w = width_of(heading, 2.08f, FontWeight::Bold);
        content_w = std::max(content_w, width_of(detail, 1.0f));
        for (const auto &line : copy.help) {
            content_w = std::max(content_w, width_of(line, 1.0f));
        }
        content_w = std::max(content_w, width_of(hint, 0.92f));
        panel_w = std::clamp(content_w + S(88.0f), S(300.0f), std::min(S(560.0f), width - S(24.0f)));
        panel_x = (width - panel_w) * 0.5f;
        panel_h = S(hint_y + 37.0f - 49.0f);
    }
    gfx.rect(0.0f, 0.0f, width, height, Color{1, 2, 4, 161});
    gfx.rect(panel_x, panel_y, panel_w, panel_h, kPanel);
    gfx.rect(panel_x, panel_y, panel_w, S(3.0f), accent);
    gfx.text_centered(X(320.0f), Y(66.0f), 2.08f * s, kText, heading, FontWeight::Bold);
    gfx.text_centered(X(320.0f), Y(124.0f), 1.0f * s, kMuted, detail);
    if (help) {
        for (std::size_t index = 0; index < copy.help.size(); ++index) {
            gfx.text_centered(X(320.0f), Y(173.0f + static_cast<float>(index) * 32.0f), 1.0f * s,
                              kText, copy.help[index]);
        }
    }
    const float first = 166.0f + (5.0f - static_cast<float>(choices.size())) * 19.0f;
    const float spacing = choices.size() > 5 ? 35.0f : 39.0f;
    if (!help) {
        for (std::size_t index = 0; index < choices.size(); ++index) {
            const float y = first + static_cast<float>(index) * spacing;
            const bool selected = menu.selected() == index;
            gfx.rect(X(128.0f), Y(y), S(384.0f), S(34.0f), kRow);
            if (selected) {
                gfx.rect(X(128.0f), Y(y), S(384.0f), S(34.0f), fade(accent, 0.24f));
                gfx.rect(X(128.0f), Y(y), S(4.0f), S(34.0f), accent);
            }
            const std::string_view label = choice_label(choices[index], menu.dialog(), chinese);
            const FontWeight weight = selected ? FontWeight::Bold : FontWeight::Regular;
            const float label_scale = 1.0f * s;
            const TextBounds bounds = gfx.text_bounds(label_scale, label, weight);
            const float box_center = Y(y) + S(34.0f) * 0.5f;
            const float label_y = box_center - (bounds.top + bounds.bottom) * 0.5f;
            gfx.text_centered(X(320.0f), label_y, label_scale, selected ? kText : kMuted, label, weight);
        }
    }
    gfx.text_centered(X(320.0f), Y(hint_y), 0.92f * s, kMuted, hint);
}

void draw_game_fps(Gfx &gfx, const Clock &clock, Color accent)
{
    char text[24];
    std::snprintf(text, sizeof(text), "%.0f FPS", clock.fps());
    const float width = gfx.width();
    const float height = gfx.height();
    const float s = std::max(std::min(width / 640.0f, height / 480.0f), 0.25f);
    const float box_w = 110.0f * s;
    const float box_h = 28.0f * s;
    const float x = width - 24.0f * s - box_w;
    const float y = height - 30.0f * s - box_h;
    gfx.rect(x, y, box_w, box_h, Color{15, 23, 38, 242});
    gfx.text_centered(x + box_w * 0.5f, y + 1.0f * s, 1.0f * s, accent, text);
}

} // namespace gizlet

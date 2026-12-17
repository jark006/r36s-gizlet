#pragma once

#include "gizlet/clock.hpp"
#include "gizlet/gfx.hpp"
#include "gizlet/input.hpp"

#include <cstddef>
#include <span>
#include <string_view>

namespace gizlet {

enum class GameScreen {
    Title,
    Play,
    Pause,
    Over
};

enum class MenuDialog {
    None,
    Help,
    Restart,
    ReturnToTitle,
    Quit
};

enum class MenuCommand {
    None,
    Start,
    Resume,
    Title,
    Exit,
    Settings,
    About
};

/* 标题、暂停、结算与确认弹窗的统一菜单状态机；文案默认按 GIZLET_LANG 显示中/英文。 */
class GameMenu {
public:
    MenuCommand update(GameScreen screen, const Input &input, float delta);
    void show_help() { open(MenuDialog::Help); }
    MenuDialog dialog() const { return dialog_; }
    std::size_t selected() const { return dialog_ == MenuDialog::None ? selected_ : dialog_selected_; }
    /* 是否在标题与暂停菜单中显示“设置”条目（返回 MenuCommand::Settings）；默认关闭。 */
    void set_settings_enabled(bool enabled) { settings_enabled_ = enabled; }
    bool settings_enabled() const { return settings_enabled_; }
    /* 是否在标题菜单中显示“关于”条目（返回 MenuCommand::About）；默认关闭。 */
    void set_about_enabled(bool enabled) { about_enabled_ = enabled; }
    bool about_enabled() const { return about_enabled_; }

private:
    void open(MenuDialog dialog);
    void move(float axis, float delta, std::size_t count);

    MenuDialog dialog_{};
    std::size_t selected_{};
    std::size_t dialog_selected_{};
    int held_direction_{};
    float repeat_after_{};
    bool settings_enabled_{};
    bool about_enabled_{};
};

struct MenuCopy {
    std::string_view title;
    std::string_view goal;
    std::string_view result_title;
    std::span<const std::string_view> help;
};

void draw_game_menu(Gfx &gfx, GameScreen screen, const GameMenu &menu, const MenuCopy &copy,
                    Color accent, std::string_view summary);
void draw_game_fps(Gfx &gfx, const Clock &clock, Color accent);

} // namespace gizlet

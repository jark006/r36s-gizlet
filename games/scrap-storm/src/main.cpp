#include "game.hpp"

#include "gizlet/gizlet.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#ifndef SCRAP_STORM_VERSION
#define SCRAP_STORM_VERSION "dev"
#endif

namespace {

constexpr gizlet::ScoreSignature kSignature{'S', 'C', 'R', 'P'};
constexpr float kMusicBase = 0.35f;

class SoundSlot {
public:
    void load(gizlet::Audio &audio, const char *asset, int voices)
    {
        const std::string path = gizlet::asset_path(asset);
        for (int i = 0; i < voices; ++i) {
            gizlet::Sound sound;
            if (!audio.load_sound(path.c_str(), sound)) {
                if (i == 0) {
                    std::fprintf(stderr, "scrap-storm: could not load %s\n", path.c_str());
                }
                break;
            }
            voices_.push_back(std::move(sound));
        }
    }

    void play(float volume, float pitch = 1.0f, float pan = 0.0f)
    {
        if (voices_.empty() || volume <= 0.0f) {
            return;
        }
        std::size_t chosen = next_ % voices_.size();
        for (std::size_t i = 0; i < voices_.size(); ++i) {
            const std::size_t candidate = (next_ + i) % voices_.size();
            if (!voices_[candidate].playing()) {
                chosen = candidate;
                break;
            }
        }
        next_ = (chosen + 1) % voices_.size();
        voices_[chosen].play(std::clamp(volume, 0.0f, 4.0f), pitch, pan);
    }

private:
    std::vector<gizlet::Sound> voices_;
    std::size_t next_{};
};

class Effects {
public:
    Effects(gizlet::Audio &audio, gizlet::Music &music, gizlet::Music &boss_music,
            bool music_loaded, bool boss_loaded)
        : audio_(audio), music_(&music), boss_music_(&boss_music), music_loaded_(music_loaded),
          boss_loaded_(boss_loaded)
    {
        if (!audio_.ready()) {
            return;
        }
        pulse_.load(audio_, "assets/sfx_pulse.wav", 1);
        kill_.load(audio_, "assets/sfx_kill.wav", 3);
        pickup_.load(audio_, "assets/sfx_pickup.wav", 4);
        upgrade_.load(audio_, "assets/sfx_upgrade.wav", 1);
        supply_.load(audio_, "assets/sfx_supply.wav", 1);
        blocked_.load(audio_, "assets/sfx_blocked.wav", 2);
        hit_.load(audio_, "assets/sfx_hit.wav", 1);
        round_.load(audio_, "assets/sfx_round.wav", 1);
        over_.load(audio_, "assets/sfx_over.wav", 1);
        sentry_fire_.load(audio_, "assets/sfx_sentry_fire.wav", 4);
        ram_rush_.load(audio_, "assets/sfx_ram_rush.wav", 3);
        boss_fan_.load(audio_, "assets/sfx_boss_fan.wav", 1);
        boss_ring_.load(audio_, "assets/sfx_boss_ring.wav", 1);
    }

    void set_music_gain(float gain)
    {
        music_gain_ = std::clamp(gain, 0.0f, 1.0f);
        apply_music_volume();
    }

    void set_sfx_gain(float gain)
    {
        sfx_gain_ = std::clamp(gain, 0.0f, 1.0f);
    }

    void update(const scrap::Events &events, const scrap::Game &game, float delta)
    {
        metal_after_ = std::max(0.0f, metal_after_ - delta);
        collect_after_ = std::max(0.0f, collect_after_ - delta);
        barrier_after_ = std::max(0.0f, barrier_after_ - delta);

        if (events.sfx_preview) {
            play(pickup_, 0.50f, 1.0f);
        }
        if (events.pulse) {
            play(pulse_, 0.68f);
        }
        if (events.kills > 0 && metal_after_ <= 0.0f) {
            play(kill_, 0.56f, 0.94f + 0.04f * std::min(events.kills, 4) + 0.015f * jitter());
            metal_after_ = 0.07f;
        }
        if (events.pickups > 0 && collect_after_ <= 0.0f) {
            play(pickup_, 0.42f, 0.94f + 0.055f * (game.scrap % 5) + 0.02f * jitter());
            collect_after_ = 0.065f;
        }
        if (events.upgrade) {
            play(upgrade_, 0.56f);
        }
        if (events.supplied) {
            play(supply_, 0.56f);
        }
        if (events.blocked && barrier_after_ <= 0.0f) {
            play(blocked_, 0.48f, 0.97f + 0.05f * jitter());
            barrier_after_ = 0.24f;
        }
        if (events.hit) {
            play(hit_, 0.70f, 0.97f + 0.04f * jitter());
        }
        if (events.sentry_shots > 0) {
            play(sentry_fire_, 0.42f,
                 0.96f + 0.035f * std::min(events.sentry_shots - 1, 3) + 0.025f * jitter());
        }
        if (events.ram_rushes > 0) {
            play(ram_rush_, 0.54f,
                 0.95f + 0.04f * std::min(events.ram_rushes - 1, 2) + 0.02f * jitter());
        }
        if (events.boss_fan_shots > 0) {
            play(boss_fan_, 0.72f);
        }
        if (events.boss_ring_shots > 0) {
            play(boss_ring_, 0.72f);
        }
        if (events.boss && !boss_loaded_) {
            audio_.play_tone(70.0f, 0.66f, 0.28f * sfx_gain_);
            audio_.play_tone(105.0f, 0.52f, 0.17f * sfx_gain_);
        }
        if (events.advanced) {
            play(round_, 0.62f);
        } else if (events.ended) {
            play(over_, 0.68f);
        }
        sync_music(game);
    }

private:
    void play(SoundSlot &slot, float volume, float pitch = 1.0f, float pan = 0.0f)
    {
        slot.play(volume * sfx_gain_, pitch, pan);
    }

    float jitter()
    {
        rng_ = rng_ * 1664525u + 1013904223u;
        return static_cast<float>((rng_ >> 8) & 0xffffu) / 32767.5f - 1.0f;
    }

    void apply_music_volume()
    {
        if (music_loaded_ && music_ != nullptr) {
            music_->set_volume(music_gain_ * kMusicBase);
        }
        if (boss_loaded_ && boss_music_ != nullptr) {
            boss_music_->set_volume(music_gain_ * kMusicBase);
        }
    }

    void sync_music(const scrap::Game &game)
    {
        const bool in_run = game.screen == gizlet::GameScreen::Play ||
                            game.screen == gizlet::GameScreen::Pause;
        const bool want_boss = boss_loaded_ && in_run && game.boss_spawned;
        if (want_boss != boss_track_active_) {
            boss_track_active_ = want_boss;
            if (want_boss) {
                if (music_loaded_ && music_ != nullptr) {
                    music_->stop();
                }
                boss_music_->set_volume(music_gain_ * kMusicBase);
                boss_music_->set_loop(true);
                boss_music_->seek(0.0f);
                boss_music_->play();
            } else {
                if (boss_loaded_ && boss_music_ != nullptr) {
                    boss_music_->stop();
                }
                if (music_loaded_ && music_ != nullptr) {
                    music_->set_volume(music_gain_ * kMusicBase);
                    music_->set_loop(true);
                    music_->seek(0.0f);
                    music_->play();
                }
            }
        }
        if (boss_track_active_) {
            boss_music_->update();
        } else if (music_loaded_ && music_ != nullptr) {
            music_->update();
        }
    }

    gizlet::Audio &audio_;
    gizlet::Music *music_;
    gizlet::Music *boss_music_;
    bool music_loaded_;
    bool boss_loaded_;
    bool boss_track_active_{};
    SoundSlot pulse_;
    SoundSlot kill_;
    SoundSlot pickup_;
    SoundSlot upgrade_;
    SoundSlot supply_;
    SoundSlot blocked_;
    SoundSlot hit_;
    SoundSlot round_;
    SoundSlot over_;
    SoundSlot sentry_fire_;
    SoundSlot ram_rush_;
    SoundSlot boss_fan_;
    SoundSlot boss_ring_;
    float music_gain_{0.7f};
    float sfx_gain_{0.8f};
    float metal_after_{};
    float collect_after_{};
    float barrier_after_{};
    std::uint32_t rng_{0x5eed1234u};
};

bool load_boss_music(gizlet::Audio &audio, gizlet::Music &music)
{
    std::string path;
    if (const char *override_path = gizlet::env_string("GIZLET_SCRAP_STORM_BOSS_MUSIC")) {
        path = override_path;
    } else {
        path = gizlet::asset_path("assets/boss.wav");
    }
    if (!audio.load_music(path.c_str(), music)) {
        std::fprintf(stderr, "music: could not load %s\n", path.c_str());
        return false;
    }
    music.set_loop(true);
    music.set_volume(0.0f);
    return true;
}

void usage(const char *program)
{
    std::printf(
        "usage: %s [--self-test] [--version] [--help]\n"
        "  env GIZLET_SDK_DEBUG_STATE=title|help|settings|about|play|pause|upgrade|boss|over|round|supply|edge|last-blade|wide-orbit\n"
        "  env GIZLET_SDK_AUTOPLAY=1  GIZLET_SDK_FRAMES=N  GIZLET_SDK_FIXED_DELTA_MS=N\n"
        "  env GIZLET_SDK_SCREENSHOT=frame.png  GIZLET_SDK_AUDIO=0\n"
        "  env GIZLET_SDK_WINDOW=WxH  GIZLET_SCRAP_STORM_MUSIC=path  GIZLET_SCRAP_STORM_BOSS_MUSIC=path\n",
        program);
}

} // namespace

int main(int argc, char **argv)
{
    for (int index = 1; index < argc; ++index) {
        const std::string_view argument{argv[index]};
        if (argc == 2 && argument == "--self-test") {
            return scrap::self_test();
        }
        if (argc == 2 && argument == "--version") {
            std::printf("scrap-storm %s\n", SCRAP_STORM_VERSION);
            return 0;
        }
        if (argc == 2 && (argument == "--help" || argument == "-h")) {
            usage(argv[0]);
            return 0;
        }
        usage(argv[0]);
        return 2;
    }

    const gizlet::RunOptions options = gizlet::run_options();
    scrap::Game game;
    if (options.persist_saves) {
        const auto ticks = std::chrono::steady_clock::now().time_since_epoch().count();
        game.rng = static_cast<std::uint32_t>(ticks) | 1u;
    }
    const auto score_path = gizlet::save_path("scrap-storm.sav");
    const auto settings_path = gizlet::save_path("scrap-storm.cfg");
    if (options.persist_saves) {
        if (const auto text = gizlet::save_read_text(settings_path)) {
            game.settings = scrap::parse_settings(*text);
        }
    }
    int saved_best = gizlet::load_high_score(score_path, kSignature).value_or(0);
    game.best = saved_best;
    if (options.debug_state && !scrap::debug_state(game, options.debug_state)) {
        std::fprintf(stderr, "unknown debug state: %s\n", options.debug_state);
        return 2;
    }

    gizlet::DisplayConfig display_config;
    display_config.title = "废铁磁暴";
    display_config.width = options.window_width;
    display_config.height = options.window_height;
    gizlet::Display display;
    if (!display.open(display_config)) {
        std::fprintf(stderr, "scrap-storm: cannot open display\n");
        return 1;
    }
    gizlet::GfxConfig gfx_config;
    gfx_config.base_font_size = 17;
    gizlet::Gfx gfx;
    if (!gfx.init(gfx_config)) {
        std::fprintf(stderr, "scrap-storm: cannot initialize fonts\n");
        return 1;
    }

    // 字形图集按字符串惰性光栅化，中途首次出现新字会卡顿一帧；启动时一次备齐。
    constexpr std::string_view k_ui_glyphs =
        "0123456789%:.+-/ ()ABCGHzabcdefghijklmnopqrstuvwxyz"
        "，。、废铁磁暴机体武器装备最高分上下选择确认退出暂停继续设置背景音乐常规音效关于"
        "驾驶磁铁小车在废车场旋转刀片拆解来袭机器人拾取废铁改装车辆每轮分秒迎战废场督公第等级得分"
        "停用就绪自动演示拾荒机敌群增援围堵加剧大举进攻混合编队冲撞炮台合金刀口高速转子强磁线圈"
        "快充电容增压轻型履带加厚底盘应急维修护盾僚机电弧扩轨器返回开始新游戏击败下一轮"
        "片伤害转速吸取废铁的范围磁暴充能时间缩短移速机体上限修复级三个部件各";
    for (const float scale : {0.5f, 0.77f, 0.82f, 0.86f, 0.87f, 0.88f, 0.92f, 0.95f, 1.0f,
                              1.05f, 1.08f, 1.14f, 1.2f, 1.85f, 2.0f, 2.08f, 2.75f}) {
        gfx.preload_text(k_ui_glyphs, scale, gizlet::FontWeight::Regular);
    }
    gfx.preload_text(k_ui_glyphs, 1.0f, gizlet::FontWeight::Bold);
    gfx.preload_text(k_ui_glyphs, 2.08f, gizlet::FontWeight::Bold);

    gizlet::Audio audio;
    gizlet::Music music;
    gizlet::Music boss_music;
    const bool audio_open = options.audio && audio.open();
    const bool music_playing = audio_open && gizlet::run_music(
        audio, "GIZLET_SCRAP_STORM_MUSIC", static_cast<float>(game.settings.music) / 100.0f * kMusicBase,
        music);
    const bool boss_music_loaded = audio_open && load_boss_music(audio, boss_music);
    Effects effects(audio, music, boss_music, music_playing, boss_music_loaded);
    effects.set_music_gain(static_cast<float>(game.settings.music) / 100.0f);
    effects.set_sfx_gain(static_cast<float>(game.settings.sfx) / 100.0f);

    struct FrameStats {
        struct Spike { int frame; float elapsed; float render; };
        int frames{};
        int over_16{};
        int over_33{};
        double update_sum{};
        double render_sum{};
        double frame_sum{};
        float update_max{};
        float render_max{};
        float frame_max{};
        Spike spikes[8]{};
        int spike_count{};
    } stats{};

    gizlet::GameLoop loop(options, display);
    const auto result = loop.run([&](const gizlet::Input &input, const gizlet::Clock &clock,
                                     float delta) {
        const auto frame_start = std::chrono::steady_clock::now();
        const auto events = scrap::update(game, input, delta, options.autoplay);
        const auto update_end = std::chrono::steady_clock::now();
        if (events.settings_changed) {
            effects.set_music_gain(static_cast<float>(game.settings.music) / 100.0f);
            effects.set_sfx_gain(static_cast<float>(game.settings.sfx) / 100.0f);
            if (options.persist_saves &&
                !gizlet::save_write_text(settings_path, scrap::format_settings(game.settings))) {
                std::fprintf(stderr, "could not save settings\n");
            }
        }
        if (audio_open) {
            effects.update(events, game, delta);
        }
        if ((events.advanced || events.ended) && options.persist_saves &&
            game.best > saved_best) {
            if (gizlet::save_high_score(score_path, kSignature, game.best)) {
                saved_best = game.best;
            } else {
                std::fprintf(stderr, "could not save high score\n");
            }
        }
        scrap::render(game, gfx, clock, options.autoplay);
        if (audio_open) {
            audio.update();
        }
        const auto frame_end = std::chrono::steady_clock::now();
        const float update_ms = std::chrono::duration<float, std::milli>(update_end - frame_start).count();
        const float render_ms = std::chrono::duration<float, std::milli>(frame_end - update_end).count();
        const float frame_ms = std::chrono::duration<float, std::milli>(frame_end - frame_start).count();
        ++stats.frames;
        stats.update_sum += update_ms;
        stats.render_sum += render_ms;
        stats.frame_sum += frame_ms;
        stats.update_max = std::max(stats.update_max, update_ms);
        stats.render_max = std::max(stats.render_max, render_ms);
        stats.frame_max = std::max(stats.frame_max, frame_ms);
        stats.over_16 += frame_ms > 16.7f ? 1 : 0;
        stats.over_33 += frame_ms > 33.0f ? 1 : 0;
        if (frame_ms > 33.0f && stats.spike_count < 8) {
            stats.spikes[stats.spike_count++] = {stats.frames, game.elapsed, render_ms};
        }
        return game.quit;
    });
    if (options.frames > 0 && stats.frames > 0) {
        const float count = static_cast<float>(stats.frames);
        std::printf("scrap-storm stats frames=%d update_avg=%.2f render_avg=%.2f frame_avg=%.2f "
                    "update_max=%.2f render_max=%.2f frame_max=%.2f over16=%d over33=%d\n",
                    stats.frames, stats.update_sum / count, stats.render_sum / count,
                    stats.frame_sum / count, stats.update_max, stats.render_max, stats.frame_max,
                    stats.over_16, stats.over_33);
        for (int i = 0; i < stats.spike_count; ++i) {
            std::printf("scrap-storm spike frame=%d elapsed=%.2f render=%.2f\n",
                        stats.spikes[i].frame, stats.spikes[i].elapsed, stats.spikes[i].render);
        }
    }
    scrap::free_render_cache();
    if (options.frames > 0 || options.autoplay) {
        std::printf("scrap-storm frames=%d round=%u time=%.2f wave=%d kills=%d scrap=%d level=%d "
                    "score=%d chassis=%.2f weapon=%.2f equipment=%.2f over=%d audio=%d music=%d "
                    "boss_music=%d\n",
                    result.frames, game.round, game.elapsed, game.wave, game.kills, game.scrap,
                    game.level, game.score, game.condition[scrap::index(scrap::Part::Chassis)],
                    game.condition[scrap::index(scrap::Part::Weapon)],
                    game.condition[scrap::index(scrap::Part::Equipment)],
                    game.screen == gizlet::GameScreen::Over, audio_open, music_playing,
                    boss_music_loaded);
    }
    return result.screenshot_ok ? 0 : 1;
}

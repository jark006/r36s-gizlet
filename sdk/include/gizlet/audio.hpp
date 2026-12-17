#pragma once

#include <raylib.h>

#include <memory>

namespace gizlet {

class Audio;

/* 音效句柄（非循环）；随所属 Audio 打开而有效。 */
class Sound {
public:
    Sound() = default;
    ~Sound();
    Sound(Sound &&other) noexcept;
    Sound &operator=(Sound &&other) noexcept;
    Sound(const Sound &) = delete;
    Sound &operator=(const Sound &) = delete;

    bool valid() const { return valid_; }
    bool playing() const;
    void play(float volume = 1.0f, float pitch = 1.0f, float pan = 0.0f);
    void stop();
    void set_volume(float volume);
    void set_pitch(float pitch);
    void set_pan(float pan);

private:
    friend class Audio;
    void unload();
    ::Sound sound_{};
    bool valid_{};
};

/* 流式音乐（miniaudio/raylib）；支持循环，需要每帧调用 update() 以持续解码。 */
class Music {
public:
    Music() = default;
    ~Music();
    Music(Music &&other) noexcept;
    Music &operator=(Music &&other) noexcept;
    Music(const Music &) = delete;
    Music &operator=(const Music &) = delete;

    bool valid() const { return valid_; }
    bool playing() const;
    void play();
    void pause();
    void resume();
    void stop();
    void update();
    void set_volume(float volume);
    void set_loop(bool loop);
    void set_pitch(float pitch);
    void seek(float seconds);
    float length() const;

private:
    friend class Audio;
    void unload();
    ::Music music_{};
    bool valid_{};
    bool loop_{true};
};

/* 音频子系统：raylib 设备、WAV/OGG 等格式音效与流式音乐，以及合成音调/噪声。
 * 建议先声明 Audio 再声明 Sound/Music，使句柄先于设备析构。 */
class Audio {
public:
    Audio();
    ~Audio();
    Audio(const Audio &) = delete;
    Audio &operator=(const Audio &) = delete;

    bool open();
    void close();
    bool ready() const;

    void set_master_volume(float volume);

    bool load_sound(const char *path, Sound &sound);
    bool load_wav(const char *path, Sound &sound);
    bool load_music(const char *path, Music &music);
    bool play_sound(const Sound &sound, float volume = 1.0f);

    /* 合成并播放短音效（单声道 48 kHz S16，带淡入淡出）。 */
    bool play_tone(float frequency_hz, float seconds, float volume);
    bool play_noise(float seconds, float volume);

    /* 停止并释放所有合成为一次性音效的声部。 */
    void flush();
    /* 清理已播放完的一次性音效；可每帧调用。 */
    void update();
    int active_voices() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

/* 加载并循环播放音乐：优先使用环境变量 variable 指定的路径，否则依次查找
 * $GIZLET_APP_DIR 与当前目录下的 music.{wav,ogg,mp3}、assets/music.{wav,ogg,mp3}。 */
bool run_music(Audio &audio, const char *variable, float volume, Music &music);

} // namespace gizlet

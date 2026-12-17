#include "gizlet/audio.hpp"

#include "gizlet/env.hpp"

#include <raylib.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace gizlet {
namespace {

constexpr int kSampleRate = 48000;
constexpr double kTwoPi = 6.28318530717958647692;

std::vector<std::int16_t> synthesize_tone(float frequency_hz, float seconds)
{
    const float clamped_seconds = std::clamp(seconds, 0.01f, 10.0f);
    const int frames = static_cast<int>(clamped_seconds * static_cast<float>(kSampleRate));
    std::vector<std::int16_t> samples(static_cast<std::size_t>(frames));
    const int fade = std::min(frames / 4, kSampleRate * 5 / 1000);
    for (int i = 0; i < frames; ++i) {
        float envelope = 1.0f;
        if (fade > 0) {
            const int edge = std::min(i, frames - 1 - i);
            envelope = static_cast<float>(edge) / static_cast<float>(fade);
        }
        const double phase =
            kTwoPi * static_cast<double>(frequency_hz) * static_cast<double>(i) / kSampleRate;
        const double value = std::sin(phase) * static_cast<double>(envelope) * 0.8 * 32767.0;
        samples[static_cast<std::size_t>(i)] = static_cast<std::int16_t>(std::clamp(value, -32768.0, 32767.0));
    }
    return samples;
}

std::vector<std::int16_t> synthesize_noise(float seconds)
{
    const float clamped_seconds = std::clamp(seconds, 0.01f, 10.0f);
    const int frames = static_cast<int>(clamped_seconds * static_cast<float>(kSampleRate));
    std::vector<std::int16_t> samples(static_cast<std::size_t>(frames));
    const int fade = std::min(frames / 4, kSampleRate * 5 / 1000);
    std::uint32_t state = 0x1234abcdu;
    for (int i = 0; i < frames; ++i) {
        state = state * 1664525u + 1013904223u;
        float envelope = 1.0f;
        if (fade > 0) {
            const int edge = std::min(i, frames - 1 - i);
            envelope = static_cast<float>(edge) / static_cast<float>(fade);
        }
        const double raw = static_cast<double>((state >> 8) & 0xffffu) / 32767.5 - 1.0;
        const double value = raw * static_cast<double>(envelope) * 0.6 * 32767.0;
        samples[static_cast<std::size_t>(i)] = static_cast<std::int16_t>(std::clamp(value, -32768.0, 32767.0));
    }
    return samples;
}

} // namespace

Sound::~Sound()
{
    unload();
}

Sound::Sound(Sound &&other) noexcept
    : sound_(other.sound_), valid_(other.valid_)
{
    other.sound_ = {};
    other.valid_ = false;
}

Sound &Sound::operator=(Sound &&other) noexcept
{
    if (this != &other) {
        unload();
        sound_ = other.sound_;
        valid_ = other.valid_;
        other.sound_ = {};
        other.valid_ = false;
    }
    return *this;
}

bool Sound::playing() const
{
    return valid_ && IsSoundPlaying(sound_);
}

void Sound::play(float volume, float pitch, float pan)
{
    if (!valid_) {
        return;
    }
    SetSoundVolume(sound_, std::clamp(volume, 0.0f, 4.0f));
    SetSoundPitch(sound_, std::max(pitch, 0.01f));
    SetSoundPan(sound_, std::clamp(pan, -1.0f, 1.0f));
    PlaySound(sound_);
}

void Sound::stop()
{
    if (valid_) {
        StopSound(sound_);
    }
}

void Sound::set_volume(float volume)
{
    if (valid_) {
        SetSoundVolume(sound_, std::clamp(volume, 0.0f, 4.0f));
    }
}

void Sound::set_pitch(float pitch)
{
    if (valid_) {
        SetSoundPitch(sound_, std::max(pitch, 0.01f));
    }
}

void Sound::set_pan(float pan)
{
    if (valid_) {
        SetSoundPan(sound_, std::clamp(pan, -1.0f, 1.0f));
    }
}

void Sound::unload()
{
    if (valid_) {
        UnloadSound(sound_);
    }
    sound_ = {};
    valid_ = false;
}

Music::~Music()
{
    unload();
}

Music::Music(Music &&other) noexcept
    : music_(other.music_), valid_(other.valid_), loop_(other.loop_)
{
    other.music_ = {};
    other.valid_ = false;
}

Music &Music::operator=(Music &&other) noexcept
{
    if (this != &other) {
        unload();
        music_ = other.music_;
        valid_ = other.valid_;
        loop_ = other.loop_;
        other.music_ = {};
        other.valid_ = false;
    }
    return *this;
}

bool Music::playing() const
{
    return valid_ && IsMusicStreamPlaying(music_);
}

void Music::play()
{
    if (valid_) {
        PlayMusicStream(music_);
    }
}

void Music::pause()
{
    if (valid_) {
        PauseMusicStream(music_);
    }
}

void Music::resume()
{
    if (valid_) {
        ResumeMusicStream(music_);
    }
}

void Music::stop()
{
    if (valid_) {
        StopMusicStream(music_);
    }
}

void Music::update()
{
    if (valid_) {
        UpdateMusicStream(music_);
    }
}

void Music::set_volume(float volume)
{
    if (valid_) {
        SetMusicVolume(music_, std::clamp(volume, 0.0f, 4.0f));
    }
}

void Music::set_loop(bool loop)
{
    loop_ = loop;
    if (valid_) {
        music_.looping = loop;
    }
}

void Music::set_pitch(float pitch)
{
    if (valid_) {
        SetMusicPitch(music_, std::max(pitch, 0.01f));
    }
}

void Music::seek(float seconds)
{
    if (valid_) {
        SeekMusicStream(music_, std::max(seconds, 0.0f));
    }
}

float Music::length() const
{
    return valid_ ? GetMusicTimeLength(music_) : 0.0f;
}

void Music::unload()
{
    if (valid_) {
        UnloadMusicStream(music_);
    }
    music_ = {};
    valid_ = false;
}

struct Audio::Impl {
    bool ready{};
    std::vector<::Sound> oneshots{};

    void prune()
    {
        for (auto it = oneshots.begin(); it != oneshots.end();) {
            if (!IsSoundPlaying(*it)) {
                UnloadSound(*it);
                it = oneshots.erase(it);
            } else {
                ++it;
            }
        }
    }

    bool play_wave(const std::vector<std::int16_t> &samples, float volume)
    {
        if (!ready || samples.empty()) {
            return false;
        }
        prune();
        Wave wave{};
        wave.frameCount = static_cast<unsigned int>(samples.size());
        wave.sampleRate = kSampleRate;
        wave.sampleSize = 16;
        wave.channels = 1;
        wave.data = const_cast<std::int16_t *>(samples.data());
        const ::Sound sound = LoadSoundFromWave(wave);
        if (!IsSoundValid(sound)) {
            return false;
        }
        SetSoundVolume(sound, std::clamp(volume, 0.0f, 4.0f));
        PlaySound(sound);
        oneshots.push_back(sound);
        return true;
    }
};

Audio::Audio()
    : impl_(std::make_unique<Impl>())
{
}

Audio::~Audio()
{
    close();
}

bool Audio::open()
{
    if (impl_ == nullptr) {
        return false;
    }
    if (impl_->ready) {
        return true;
    }
    InitAudioDevice();
    if (!IsAudioDeviceReady()) {
        std::fprintf(stderr, "gizlet: audio device is not available\n");
        return false;
    }
    impl_->ready = true;
    SetMasterVolume(1.0f);
    return true;
}

void Audio::close()
{
    if (impl_ == nullptr || !impl_->ready) {
        return;
    }
    flush();
    impl_->ready = false;
    CloseAudioDevice();
}

bool Audio::ready() const
{
    return impl_ != nullptr && impl_->ready;
}

void Audio::set_master_volume(float volume)
{
    if (impl_ != nullptr && impl_->ready) {
        SetMasterVolume(std::clamp(volume, 0.0f, 4.0f));
    }
}

bool Audio::load_sound(const char *path, Sound &sound)
{
    if (impl_ == nullptr || !impl_->ready || path == nullptr || *path == '\0') {
        return false;
    }
    sound.unload();
    const ::Sound loaded = LoadSound(path);
    if (!IsSoundValid(loaded)) {
        return false;
    }
    sound.sound_ = loaded;
    sound.valid_ = true;
    return true;
}

bool Audio::load_wav(const char *path, Sound &sound)
{
    return load_sound(path, sound);
}

bool Audio::load_music(const char *path, Music &music)
{
    if (impl_ == nullptr || !impl_->ready || path == nullptr || *path == '\0') {
        return false;
    }
    music.unload();
    const ::Music loaded = LoadMusicStream(path);
    if (!IsMusicValid(loaded)) {
        return false;
    }
    music.music_ = loaded;
    music.music_.looping = music.loop_;
    music.valid_ = true;
    return true;
}

bool Audio::play_sound(const Sound &sound, float volume)
{
    if (impl_ == nullptr || !impl_->ready || !sound.valid_) {
        return false;
    }
    SetSoundVolume(sound.sound_, std::clamp(volume, 0.0f, 4.0f));
    PlaySound(sound.sound_);
    return true;
}

bool Audio::play_tone(float frequency_hz, float seconds, float volume)
{
    if (impl_ == nullptr || !impl_->ready) {
        return false;
    }
    const auto samples = synthesize_tone(std::clamp(frequency_hz, 20.0f, 20000.0f), seconds);
    return impl_->play_wave(samples, volume);
}

bool Audio::play_noise(float seconds, float volume)
{
    if (impl_ == nullptr || !impl_->ready) {
        return false;
    }
    const auto samples = synthesize_noise(seconds);
    return impl_->play_wave(samples, volume);
}

void Audio::flush()
{
    if (impl_ == nullptr) {
        return;
    }
    for (auto &sound : impl_->oneshots) {
        StopSound(sound);
        UnloadSound(sound);
    }
    impl_->oneshots.clear();
}

void Audio::update()
{
    if (impl_ != nullptr) {
        impl_->prune();
    }
}

int Audio::active_voices() const
{
    if (impl_ == nullptr) {
        return 0;
    }
    int count = 0;
    for (const auto &sound : impl_->oneshots) {
        if (IsSoundPlaying(sound)) {
            ++count;
        }
    }
    return count;
}

bool run_music(Audio &audio, const char *variable, float volume, Music &music)
{
    const char *override_path = variable != nullptr ? env_string(variable) : nullptr;
    std::string chosen;
    if (override_path != nullptr) {
        if (file_exists(override_path)) {
            chosen = override_path;
        } else {
            std::fprintf(stderr, "music: could not find %s\n", override_path);
            return false;
        }
    } else {
        const std::array<const char *, 3> names{"music.wav", "music.ogg", "music.mp3"};
        const std::array<const char *, 3> asset_names{
            "assets/music.wav", "assets/music.ogg", "assets/music.mp3"};
        const std::string base = app_dir();
        for (const char *name : names) {
            const std::string candidate = (std::filesystem::path{base} / name).string();
            if (file_exists(candidate)) {
                chosen = candidate;
                break;
            }
            const std::string cwd = (std::filesystem::path{"."} / name).string();
            if (file_exists(cwd)) {
                chosen = cwd;
                break;
            }
        }
        if (chosen.empty()) {
            for (const char *name : asset_names) {
                const std::string candidate = asset_path(name);
                if (file_exists(candidate)) {
                    chosen = candidate;
                    break;
                }
            }
        }
        if (chosen.empty()) {
            std::fprintf(stderr, "music: could not find music.wav/music.ogg/music.mp3\n");
            return false;
        }
    }
    if (!audio.load_music(chosen.c_str(), music)) {
        std::fprintf(stderr, "music: could not load %s\n", chosen.c_str());
        return false;
    }
    music.set_loop(true);
    music.set_volume(volume);
    music.play();
    music.update();
    return true;
}

} // namespace gizlet

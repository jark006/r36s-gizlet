#!/usr/bin/env python3
"""Regenerate the original looping music, boss theme and synthesized sound effects."""

from array import array
import math
from pathlib import Path
import random
import sys
import wave

GAME = Path(__file__).resolve().parents[1]
ASSETS = GAME / "assets"
SAMPLE_RATE = 22050
TAU = math.tau


def midi_hz(note):
    return 440.0 * 2.0 ** ((note - 69) / 12.0)


def add_into(buffer, offset, samples, gain=1.0, wrap=False):
    size = len(buffer)
    if wrap:
        start = offset % size
        for index, value in enumerate(samples):
            buffer[(start + index) % size] += value * gain
    else:
        if offset < 0:
            samples = samples[-offset:]
            offset = 0
        count = min(len(samples), size - offset)
        for index in range(count):
            buffer[offset + index] += samples[index] * gain


def envelope(index, frames, attack, decay, release):
    t = index / SAMPLE_RATE
    env = min(1.0, t / attack) if attack > 0 else 1.0
    if decay > 0:
        env *= math.exp(-t * decay)
    if release > 0:
        remaining = frames - index - 1
        edge = release * SAMPLE_RATE
        if remaining < edge:
            env *= remaining / edge
    return env


def synth(duration, frequency, amplitude=1.0, *, end_frequency=None, decay=0.0,
          attack=0.004, release=0.012, wave_kind="sine", vibrato_hz=0.0,
          vibrato_depth=0.0):
    frames = max(1, int(duration * SAMPLE_RATE))
    out = [0.0] * frames
    phase = 0.0
    ratio = (end_frequency / frequency) if end_frequency else None
    for index in range(frames):
        t = index / SAMPLE_RATE
        if ratio is None:
            freq = frequency
        else:
            freq = frequency * ratio ** (index / max(1, frames - 1))
        if vibrato_depth:
            freq *= 1.0 + vibrato_depth * math.sin(TAU * vibrato_hz * t)
        phase += TAU * freq / SAMPLE_RATE
        if wave_kind == "sine":
            value = math.sin(phase)
        elif wave_kind == "sine2":
            value = math.sin(phase) + 0.35 * math.sin(phase * 2.0)
        elif wave_kind == "organ":
            value = (math.sin(phase) + 0.38 * math.sin(phase * 2.0) +
                     0.18 * math.sin(phase * 3.0))
        elif wave_kind == "triangle":
            value = 2.0 / math.pi * math.asin(math.sin(phase))
        elif wave_kind == "square":
            value = 0.75 if math.sin(phase) >= 0 else -0.75
            value += 0.25 * math.sin(phase)
        elif wave_kind == "saw":
            value = 2.0 * ((phase / TAU) % 1.0) - 1.0
        else:
            value = math.sin(phase)
        out[index] = value * amplitude * envelope(index, frames, attack, decay, release)
    return out


def noise(duration, amplitude=1.0, *, decay=0.0, attack=0.002, release=0.012,
          cutoff_start=8000.0, cutoff_end=None, seed=1):
    frames = max(1, int(duration * SAMPLE_RATE))
    rng = random.Random(seed)
    out = [0.0] * frames
    state = 0.0
    end = cutoff_start if cutoff_end is None else cutoff_end
    for index in range(frames):
        fraction = index / max(1, frames - 1)
        cutoff = cutoff_start * (end / cutoff_start) ** fraction
        alpha = 1.0 - math.exp(-TAU * cutoff / SAMPLE_RATE)
        raw = rng.uniform(-1.0, 1.0)
        state += alpha * (raw - state)
        out[index] = state * amplitude * envelope(index, frames, attack, decay, release)
    return out


def write_wav(name, buffer, peak=0.88, fade_out=0.0):
    highest = max((abs(value) for value in buffer), default=0.0)
    scale = peak / highest if highest > 1e-9 else 0.0
    samples = array("h")
    frames = len(buffer)
    fade_frames = int(fade_out * SAMPLE_RATE)
    for index, value in enumerate(buffer):
        value *= scale
        if fade_frames > 0:
            remaining = frames - index - 1
            if remaining < fade_frames:
                value *= remaining / fade_frames
        samples.append(round(32767.0 * max(-1.0, min(1.0, value))))
    if sys.byteorder != "little":
        samples.byteswap()
    path = ASSETS / name
    with wave.open(str(path), "wb") as output:
        output.setparams((1, 2, SAMPLE_RATE, 0, "NONE", "not compressed"))
        output.writeframes(samples.tobytes())


def make_sfx(name, duration, builder):
    buffer = [0.0] * int(duration * SAMPLE_RATE)
    builder(buffer)
    write_wav(name, buffer, fade_out=0.012)


# ---------------------------------------------------------------------------
# Music loops (all tails wrap modulo the loop length for a seamless join)
# ---------------------------------------------------------------------------

def generate_music():
    bpm = 120
    step_seconds = 60.0 / bpm / 4.0
    steps_per_bar = 16
    bars = 8
    bar_seconds = step_seconds * steps_per_bar
    total = int(round(bar_seconds * bars * SAMPLE_RATE))
    buffer = [0.0] * total
    step_frames = int(round(step_seconds * SAMPLE_RATE))
    bar_frames = step_frames * steps_per_bar

    roots = (38, 34, 41, 36, 38, 34, 43, 45)
    minor = (0, 3, 7)
    major = (0, 4, 7)
    chords = (minor, major, major, major, minor, major, minor, major)

    # Bass: steady eighth-note pump with octave and fifth accents.
    bass_pattern = (0, None, 0, 12, None, 0, 7, None, 0, 12, 0, None, 7, 0, None, 5)
    for bar, root in enumerate(roots):
        for step in range(steps_per_bar):
            note = bass_pattern[step]
            if note is None:
                continue
            freq = midi_hz(root + note)
            tone = synth(step_seconds * 1.15, freq, 0.34, decay=10.0, attack=0.003,
                         release=0.02, wave_kind="sine2")
            add_into(buffer, bar * bar_frames + step * step_frames, tone, wrap=True)

    # Kick, snare/clap and hi-hat groove.
    kick = synth(0.20, 58.0, 0.62, end_frequency=38.0, decay=22.0, attack=0.001,
                 release=0.02, wave_kind="sine2")
    snare = noise(0.16, 0.42, decay=26.0, cutoff_start=5200.0, cutoff_end=2200.0, seed=11)
    clap = noise(0.05, 0.22, decay=48.0, cutoff_start=3200.0, seed=17)
    hat = noise(0.045, 0.11, decay=70.0, cutoff_start=9000.0, seed=23)
    open_hat = noise(0.11, 0.12, decay=32.0, cutoff_start=8200.0, seed=29)
    for bar in range(bars):
        base = bar * bar_frames
        for step in (0, 6, 8, 14):
            add_into(buffer, base + step * step_frames, kick, wrap=True)
        for step in (4, 12):
            add_into(buffer, base + step * step_frames, snare, wrap=True)
            add_into(buffer, base + step * step_frames + 2, clap, wrap=True)
        for step in range(0, steps_per_bar, 2):
            add_into(buffer, base + step * step_frames, open_hat if step == 14 else hat,
                     wrap=True)
        for step in (3, 7, 11):
            add_into(buffer, base + step * step_frames, hat, 0.55, wrap=True)

    # Warm chord pad, one bar per chord.
    for bar, root in enumerate(roots):
        for interval in chords[bar]:
            for octave_gain, octave in ((1.0, 12), (0.35, 24)):
                tone = synth(bar_seconds, midi_hz(root + octave + interval), 0.05 * octave_gain,
                             attack=0.22, release=0.25, wave_kind="triangle")
                add_into(buffer, bar * bar_frames, tone, wrap=True)

    # Lead melody over the D-minor progression.
    melody = (
        (0, 0, 74, 2), (0, 2, 77, 2), (0, 4, 81, 3), (0, 7, 79, 1), (0, 8, 77, 2), (0, 10, 74, 4),
        (1, 0, 77, 2), (1, 2, 81, 2), (1, 4, 84, 3), (1, 7, 81, 1), (1, 8, 79, 2), (1, 10, 77, 4),
        (2, 0, 76, 2), (2, 2, 79, 2), (2, 4, 81, 2), (2, 6, 84, 2), (2, 8, 81, 4), (2, 12, 79, 2),
        (3, 0, 79, 2), (3, 2, 76, 2), (3, 4, 74, 2), (3, 6, 72, 2), (3, 8, 74, 6),
        (4, 0, 74, 2), (4, 2, 77, 2), (4, 4, 81, 3), (4, 7, 79, 1), (4, 8, 77, 2), (4, 10, 74, 4),
        (5, 0, 77, 2), (5, 2, 81, 2), (5, 4, 84, 3), (5, 7, 81, 1), (5, 8, 82, 2), (5, 10, 79, 4),
        (6, 0, 74, 2), (6, 2, 79, 2), (6, 4, 82, 2), (6, 6, 81, 2), (6, 8, 79, 2), (6, 10, 77, 2),
        (6, 12, 79, 4),
        (7, 0, 73, 2), (7, 2, 76, 2), (7, 4, 81, 2), (7, 6, 79, 2), (7, 8, 76, 2), (7, 10, 73, 2),
        (7, 12, 69, 4),
    )
    for bar, step, note, length in melody:
        tone = synth(length * step_seconds, midi_hz(note), 0.17, decay=2.6, attack=0.01,
                     release=0.03, wave_kind="organ", vibrato_hz=5.2, vibrato_depth=0.004)
        add_into(buffer, bar * bar_frames + step * step_frames, tone, wrap=True)

    # Light arpeggio sparkle in the second half.
    for bar in range(4, bars):
        root = roots[bar]
        chord = chords[bar]
        for index, interval in enumerate((chord[0], chord[2], chord[1] + 12, chord[2] + 12)):
            for repeat in range(4):
                step = repeat * 4 + index
                note = root + 12 + interval
                tone = synth(step_seconds * 0.85, midi_hz(note), 0.06, decay=16.0, attack=0.002,
                             release=0.02, wave_kind="triangle")
                add_into(buffer, bar * bar_frames + step * step_frames, tone, wrap=True)

    write_wav("music.wav", buffer, peak=0.84)


def generate_boss_music():
    bpm = 150
    step_seconds = 60.0 / bpm / 4.0
    steps_per_bar = 16
    bars = 8
    bar_seconds = step_seconds * steps_per_bar
    total = int(round(bar_seconds * bars * SAMPLE_RATE))
    buffer = [0.0] * total
    step_frames = int(round(step_seconds * SAMPLE_RATE))
    bar_frames = step_frames * steps_per_bar

    roots = (38, 38, 39, 38, 41, 39, 36, 33)
    minor = (0, 3, 7)
    major = (0, 4, 7)
    chords = (minor, minor, major, minor, minor, major, major, major)

    # Opening impact and driving low bass.
    add_into(buffer, 0, synth(1.2, 92.0, 0.55, end_frequency=34.0, decay=3.8, attack=0.002,
                              release=0.08, wave_kind="sine2"), wrap=True)
    add_into(buffer, 0, noise(0.9, 0.42, decay=5.0, cutoff_start=4200.0, cutoff_end=600.0,
                              seed=101), wrap=True)

    for bar, root in enumerate(roots):
        base = bar * bar_frames
        for step in range(steps_per_bar):
            if step in (0, 3, 6, 8, 11, 14):
                note = root + (12 if step in (3, 11) else 0)
                tone = synth(step_seconds * 1.05, midi_hz(note), 0.30, decay=13.0,
                             attack=0.002, release=0.015, wave_kind="organ")
                add_into(buffer, base + step * step_frames, tone, wrap=True)
            else:
                tone = synth(step_seconds * 0.8, midi_hz(root + 12), 0.10, decay=22.0,
                             attack=0.002, release=0.01, wave_kind="sine2")
                add_into(buffer, base + step * step_frames, tone, wrap=True)

    kick = synth(0.18, 74.0, 0.66, end_frequency=37.0, decay=24.0, attack=0.001,
                 release=0.02, wave_kind="sine2")
    snare = noise(0.15, 0.46, decay=24.0, cutoff_start=4600.0, cutoff_end=1600.0, seed=131)
    tom_low = synth(0.19, 92.0, 0.38, end_frequency=58.0, decay=20.0, attack=0.001,
                    wave_kind="sine")
    tom_high = synth(0.15, 132.0, 0.32, end_frequency=82.0, decay=24.0, attack=0.001,
                     wave_kind="sine")
    hat = noise(0.035, 0.10, decay=90.0, cutoff_start=9500.0, seed=139)
    crash = noise(0.55, 0.28, decay=8.0, cutoff_start=5200.0, cutoff_end=1800.0, seed=149)
    for bar in range(bars):
        base = bar * bar_frames
        for step in (0, 3, 6, 8, 11, 14):
            add_into(buffer, base + step * step_frames, kick, wrap=True)
        for step in (4, 12):
            add_into(buffer, base + step * step_frames, snare, wrap=True)
        add_into(buffer, base + 10 * step_frames, tom_low, wrap=True)
        add_into(buffer, base + 15 * step_frames, tom_high, wrap=True)
        for step in range(0, steps_per_bar, 2):
            add_into(buffer, base + step * step_frames, hat, wrap=True)
        if bar in (0, 4):
            add_into(buffer, base, crash, wrap=True)

    # Dark sustained pads.
    for bar, root in enumerate(roots):
        for interval in chords[bar]:
            tone = synth(bar_seconds, midi_hz(root + 12 + interval), 0.055, attack=0.12,
                         release=0.18, wave_kind="saw")
            add_into(buffer, bar * bar_frames, tone, wrap=True)

    # Aggressive brass-like riff.
    riff = (
        (0, 0, 62, 3), (0, 3, 65, 3), (0, 6, 69, 2), (0, 8, 70, 2), (0, 10, 69, 2),
        (0, 12, 65, 4),
        (1, 0, 62, 3), (1, 3, 65, 3), (1, 6, 69, 2), (1, 8, 72, 2), (1, 10, 69, 2),
        (1, 12, 67, 4),
        (2, 0, 63, 3), (2, 3, 67, 3), (2, 6, 70, 2), (2, 8, 75, 2), (2, 10, 70, 2),
        (2, 12, 67, 4),
        (3, 0, 62, 3), (3, 3, 65, 3), (3, 6, 69, 2), (3, 8, 74, 4), (3, 12, 69, 4),
        (4, 0, 65, 2), (4, 2, 69, 2), (4, 4, 72, 2), (4, 6, 77, 2), (4, 8, 72, 4),
        (4, 12, 69, 4),
        (5, 0, 63, 2), (5, 2, 67, 2), (5, 4, 70, 2), (5, 6, 75, 2), (5, 8, 70, 4),
        (5, 12, 67, 4),
        (6, 0, 60, 2), (6, 2, 64, 2), (6, 4, 67, 2), (6, 6, 72, 2), (6, 8, 67, 4),
        (6, 12, 64, 4),
        (7, 0, 57, 2), (7, 2, 61, 2), (7, 4, 64, 2), (7, 6, 69, 2), (7, 8, 73, 2),
        (7, 10, 69, 2), (7, 12, 61, 4),
    )
    for bar, step, note, length in riff:
        tone = synth(length * step_seconds, midi_hz(note), 0.20, decay=3.4, attack=0.006,
                     release=0.025, wave_kind="square", vibrato_hz=6.5, vibrato_depth=0.006)
        add_into(buffer, bar * bar_frames + step * step_frames, tone, wrap=True)

    # High tension stabs in the second half.
    for bar in range(4, bars):
        for step in (2, 5, 10, 13):
            note = roots[bar] + 24 + chords[bar][2]
            tone = synth(step_seconds * 0.9, midi_hz(note), 0.11, decay=18.0, attack=0.004,
                         release=0.015, wave_kind="triangle")
            add_into(buffer, bar * bar_frames + step * step_frames, tone, wrap=True)

    write_wav("boss.wav", buffer, peak=0.86)


# ---------------------------------------------------------------------------
# Sound effects
# ---------------------------------------------------------------------------

def generate_sfx():
    def pulse(buffer):
        add_into(buffer, 0, synth(0.42, 148.0, 0.85, end_frequency=46.0, decay=7.0,
                                  attack=0.006, release=0.04, wave_kind="sine2"))
        add_into(buffer, 0, noise(0.36, 0.46, decay=9.0, attack=0.008,
                                  cutoff_start=3600.0, cutoff_end=260.0, seed=201))
        add_into(buffer, 0, synth(0.30, 1350.0, 0.14, end_frequency=720.0, decay=14.0,
                                  attack=0.004, release=0.03, wave_kind="triangle",
                                  vibrato_hz=31.0, vibrato_depth=0.03))

    def kill(buffer):
        add_into(buffer, 0, noise(0.22, 0.72, decay=22.0, cutoff_start=6200.0,
                                  cutoff_end=1200.0, seed=211))
        add_into(buffer, 0, synth(0.20, 168.0, 0.62, end_frequency=52.0, decay=16.0,
                                  attack=0.001, release=0.03, wave_kind="sine2"))
        for index, (freq, amp) in enumerate(((1170.0, 0.17), (1560.0, 0.13), (2230.0, 0.09))):
            add_into(buffer, 0, synth(0.16, freq, amp, decay=32.0, attack=0.001,
                                      release=0.03, wave_kind="sine", vibrato_hz=47.0,
                                      vibrato_depth=0.02))

    def pickup(buffer):
        add_into(buffer, 0, synth(0.085, 1180.0, 0.58, decay=30.0, attack=0.002,
                                  release=0.015, wave_kind="sine2"))
        add_into(buffer, int(0.032 * SAMPLE_RATE),
                 synth(0.085, 1570.0, 0.50, decay=30.0, attack=0.002, release=0.015,
                       wave_kind="sine2"))

    def upgrade(buffer):
        for index, note in enumerate((72, 76, 79, 84)):
            offset = int(index * 0.062 * SAMPLE_RATE)
            add_into(buffer, offset, synth(0.34, midi_hz(note), 0.42, decay=9.0,
                                           attack=0.004, release=0.04, wave_kind="organ",
                                           vibrato_hz=5.5, vibrato_depth=0.004))

    def supply(buffer):
        add_into(buffer, 0, synth(0.34, 440.0, 0.48, end_frequency=1320.0, decay=4.0,
                                  attack=0.01, release=0.04, wave_kind="triangle",
                                  vibrato_hz=18.0, vibrato_depth=0.015))
        add_into(buffer, int(0.22 * SAMPLE_RATE),
                 synth(0.18, 1760.0, 0.30, decay=16.0, attack=0.002, release=0.03,
                       wave_kind="sine2"))
        add_into(buffer, int(0.22 * SAMPLE_RATE),
                 synth(0.18, 2217.0, 0.22, decay=18.0, attack=0.002, release=0.03,
                       wave_kind="sine"))

    def blocked(buffer):
        add_into(buffer, 0, synth(0.16, 980.0, 0.55, decay=20.0, attack=0.001,
                                  release=0.025, wave_kind="sine2"))
        add_into(buffer, 0, synth(0.14, 1960.0, 0.28, decay=28.0, attack=0.001,
                                  release=0.025, wave_kind="sine"))
        add_into(buffer, 0, noise(0.05, 0.22, decay=70.0, cutoff_start=7000.0, seed=221))

    def hit(buffer):
        add_into(buffer, 0, synth(0.29, 188.0, 0.78, end_frequency=44.0, decay=8.5,
                                  attack=0.001, release=0.04, wave_kind="square"))
        add_into(buffer, 0, noise(0.26, 0.58, decay=17.0, cutoff_start=2400.0,
                                  cutoff_end=420.0, seed=231))
        add_into(buffer, 0, synth(0.22, 410.0, 0.30, end_frequency=118.0, decay=12.0,
                                  attack=0.002, release=0.03, wave_kind="saw"))

    def round_clear(buffer):
        for index, note in enumerate((62, 66, 69, 74)):
            offset = int(index * 0.105 * SAMPLE_RATE)
            add_into(buffer, offset, synth(0.46, midi_hz(note), 0.42, decay=6.0,
                                           attack=0.004, release=0.06, wave_kind="organ"))
        add_into(buffer, int(0.33 * SAMPLE_RATE),
                 synth(0.42, midi_hz(78), 0.22, decay=7.0, attack=0.004, release=0.06,
                       wave_kind="triangle"))

    def game_over(buffer):
        for index, note in enumerate((69, 65, 62, 58)):
            offset = int(index * 0.16 * SAMPLE_RATE)
            add_into(buffer, offset, synth(0.48, midi_hz(note), 0.42, decay=4.6,
                                           attack=0.01, release=0.07, wave_kind="organ",
                                           vibrato_hz=4.0, vibrato_depth=0.008))
        add_into(buffer, 0, synth(0.80, 74.0, 0.28, end_frequency=40.0, decay=4.0,
                                  attack=0.01, release=0.1, wave_kind="sine2"))

    def sentry_fire(buffer):
        add_into(buffer, 0, synth(0.15, 1480.0, 0.62, end_frequency=520.0, decay=10.0,
                                  attack=0.001, release=0.025, wave_kind="square"))
        add_into(buffer, 0, noise(0.04, 0.18, decay=80.0, cutoff_start=6500.0, seed=241))
        add_into(buffer, 0, synth(0.10, 740.0, 0.18, end_frequency=320.0, decay=20.0,
                                  attack=0.001, release=0.02, wave_kind="sine"))

    def ram_rush(buffer):
        add_into(buffer, 0, synth(0.30, 180.0, 0.62, end_frequency=680.0, decay=5.8,
                                  attack=0.035, release=0.04, wave_kind="saw",
                                  vibrato_hz=27.0, vibrato_depth=0.04))
        add_into(buffer, 0, synth(0.24, 240.0, 0.46, end_frequency=820.0, decay=7.5,
                                  attack=0.045, release=0.03, wave_kind="square"))
        add_into(buffer, 0, noise(0.30, 0.50, decay=8.0, attack=0.05,
                                  cutoff_start=700.0, cutoff_end=5200.0, seed=271))
        add_into(buffer, 0, synth(0.20, 96.0, 0.42, end_frequency=48.0, decay=14.0,
                                  attack=0.002, release=0.03, wave_kind="sine2"))

    def boss_fan(buffer):
        add_into(buffer, 0, synth(0.32, 470.0, 0.76, end_frequency=132.0, decay=7.2,
                                  attack=0.002, release=0.04, wave_kind="saw"))
        add_into(buffer, 0, synth(0.28, 112.0, 0.66, end_frequency=44.0, decay=10.0,
                                  attack=0.002, release=0.04, wave_kind="sine2"))
        add_into(buffer, 0, noise(0.20, 0.58, decay=20.0, cutoff_start=3600.0,
                                  cutoff_end=700.0, seed=251))
        add_into(buffer, int(0.025 * SAMPLE_RATE),
                 synth(0.25, 392.0, 0.34, end_frequency=118.0, decay=10.0, attack=0.002,
                       release=0.03, wave_kind="square"))

    def boss_ring(buffer):
        add_into(buffer, 0, synth(0.44, 280.0, 0.58, end_frequency=760.0, decay=5.2,
                                  attack=0.01, release=0.05, wave_kind="sine2",
                                  vibrato_hz=24.0, vibrato_depth=0.09))
        add_into(buffer, int(0.02 * SAMPLE_RATE),
                 synth(0.40, 320.0, 0.45, end_frequency=850.0, decay=5.6, attack=0.01,
                       release=0.05, wave_kind="triangle", vibrato_hz=31.0,
                       vibrato_depth=0.07))
        add_into(buffer, 0, noise(0.40, 0.36, decay=6.0, attack=0.02,
                                  cutoff_start=900.0, cutoff_end=5200.0, seed=261))

    make_sfx("sfx_pulse.wav", 0.44, pulse)
    make_sfx("sfx_kill.wav", 0.24, kill)
    make_sfx("sfx_pickup.wav", 0.13, pickup)
    make_sfx("sfx_upgrade.wav", 0.46, upgrade)
    make_sfx("sfx_supply.wav", 0.42, supply)
    make_sfx("sfx_blocked.wav", 0.18, blocked)
    make_sfx("sfx_hit.wav", 0.31, hit)
    make_sfx("sfx_round.wav", 0.78, round_clear)
    make_sfx("sfx_over.wav", 0.86, game_over)
    make_sfx("sfx_sentry_fire.wav", 0.16, sentry_fire)
    make_sfx("sfx_ram_rush.wav", 0.32, ram_rush)
    make_sfx("sfx_boss_fan.wav", 0.34, boss_fan)
    make_sfx("sfx_boss_ring.wav", 0.46, boss_ring)


if __name__ == "__main__":
    ASSETS.mkdir(parents=True, exist_ok=True)
    generate_music()
    generate_boss_music()
    generate_sfx()
    print(f"generated assets in {ASSETS}")

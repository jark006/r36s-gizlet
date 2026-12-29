#!/usr/bin/env python3
"""生成确定性原创72 BPM五声音阶音频；可选调用store美术管线。"""
from array import array
import argparse
import hashlib
import json
import math
from pathlib import Path
import random
import subprocess
import sys
import wave

ROOT = Path(__file__).resolve().parent.parent
RATE = 44100
BPM = 72
BEAT = 60 / BPM
SEED = 36072
REPORT = {}
SLICE_EFFECTS = {
    'garden': {'seconds': 1.25, 'seed_offset': 701, 'purpose': '苗圃水滴与本地灌溉'},
    'wind': {'seconds': 2 * BEAT, 'seed_offset': 702, 'purpose': '风轮机械脉动与低声风铃'},
    'tide': {'seconds': 1.25, 'seed_offset': 703, 'purpose': '水闸低声水流与泵轮'},
    'warning': {'seconds': BEAT / 4, 'seed_offset': 704, 'purpose': '漏能先兆双脉冲'},
    'ending': {'seconds': 2.40, 'seed_offset': 705, 'purpose': '首次结尾的同主题回答'},
}


def envelope(t, duration, attack=0.012, release=0.10):
    return min(1, t / attack) * min(1, max(0, (duration - t) / release))


def note(frequency, t):
    return math.sin(2 * math.pi * frequency * t) + 0.19 * math.sin(4 * math.pi * frequency * t)


def write_wav(name, samples):
    values = array('h')
    peak = dc = 0.0
    for value in samples:
        if not math.isfinite(value):
            raise ValueError(f'{name} 含非有限样本')
        peak = max(peak, abs(value))
        dc += value
        values.append(round(max(-1, min(1, value)) * 32767))
    if peak >= 0.90:
        raise ValueError(f'{name} 峰值超过设计上限: {peak}')
    if not values:
        raise ValueError(f'{name} 没有有效样本')
    kind = name.removeprefix('sfx-').removesuffix('.wav')
    if kind in SLICE_EFFECTS and peak > 0.35:
        raise ValueError(f'{name} 超过切片短音0.35峰值上限: {peak}')
    path = ROOT / 'assets' / name
    path.parent.mkdir(parents=True, exist_ok=True)
    with wave.open(str(path), 'wb') as output:
        output.setnchannels(1)
        output.setsampwidth(2)
        output.setframerate(RATE)
        output.writeframes(values.tobytes())
    REPORT[name] = {'rate': RATE, 'channels': 1, 'seconds': len(values) / RATE,
                    'peak': round(peak, 6), 'dc': round(dc / len(values), 6),
                    'sha256': hashlib.sha256(path.read_bytes()).hexdigest(),
                    'license': 'CC-BY-4.0', 'author': 'JARK006'}
    if kind in SLICE_EFFECTS:
        edge_count = min(round(0.005 * RATE), len(values))
        pcm_rms = math.sqrt(sum(value * value for value in values) / len(values)) / 32767
        first_rms = math.sqrt(sum(value * value for value in values[:edge_count]) / edge_count) / 32767
        last_rms = math.sqrt(sum(value * value for value in values[-edge_count:]) / edge_count) / 32767
        REPORT[name].update({'source': 'tools/gen_assets.py::slice_effect',
                             'purpose': SLICE_EFFECTS[kind]['purpose'],
                             'seed_offset': SLICE_EFFECTS[kind]['seed_offset'],
                             'pcm_peak': round(max(abs(value) for value in values) / 32767, 6),
                             'pcm_dc': round(sum(values) / len(values) / 32767, 6),
                             'pcm_rms': round(pcm_rms, 6),
                             'first_5ms_rms': round(first_rms, 6),
                             'last_5ms_rms': round(last_rms, 6)})


def music(restored):
    # D 大调五声音阶；恢复版提高明度并加轻琶音，保留同一节拍和调性。
    scale = [293.6648, 329.6276, 369.9944, 440.0, 493.8833]
    melody = [0, 2, 3, 2, 1, 0, 4, 3, 2, 1, 3, 4, 3, 2, 1, 0]
    duration = 32 * BEAT
    chords = [[146.8324, 220.0, 293.6648], [123.4708, 184.9972, 246.9416],
              [110.0, 164.8138, 220.0], [146.8324, 220.0, 293.6648]]
    for i in range(round(duration * RATE)):
        t = i / RATE
        phrase = int(t / (8 * BEAT)) % 4
        local = t % (8 * BEAT)
        pad = sum(math.sin(2 * math.pi * f * t) for f in chords[phrase]) / 3
        pad *= 0.16 * envelope(local, 8 * BEAT, 0.5, 0.5)
        slot = int(t / (2 * BEAT)) % len(melody)
        pluck_t = t % (2 * BEAT)
        pluck = note(scale[melody[slot]], pluck_t) * math.exp(-pluck_t * 2.0)
        pluck *= 0.15 * envelope(pluck_t, 2 * BEAT)
        arp = 0.0
        if restored:
            local_arp = t % BEAT
            arp = note(scale[(int(t / BEAT) * 2) % 5] * 2, local_arp)
            arp *= 0.055 * math.exp(-local_arp * 4) * envelope(local_arp, BEAT)
        yield (pad + pluck + arp) * envelope(t, duration, 0.08, 0.08)


def sea():
    rng = random.Random(SEED)
    duration = 16.0
    filtered = 0.0
    for i in range(round(duration * RATE)):
        t = i / RATE
        filtered = 0.975 * filtered + 0.025 * rng.uniform(-1, 1)
        swell = 0.48 + 0.35 * math.sin(2 * math.pi * t / 8)
        yield 0.28 * filtered * swell * envelope(t, duration, 0.5, 0.5)


def effect(kind):
    durations = {'collect': 0.30, 'craft': 0.48, 'repair': 1.70, 'hurt': 0.22,
                 'rescue': 1.12, 'step': 0.10, 'ui': 0.10}
    duration = durations[kind]
    rng = random.Random(SEED + len(kind))
    for i in range(round(duration * RATE)):
        t = i / RATE
        if kind == 'collect':
            value = 0.30 * note(659.255 if t < 0.13 else 880, t)
        elif kind == 'craft':
            value = 0.18 * note(293.6648 if t < 0.18 else 440, t)
            value += 0.08 * rng.uniform(-1, 1) * math.exp(-t * 18)
        elif kind == 'repair':
            value = sum(note(f, t) for f in [293.6648, 369.9944, 440]) * 0.10
            value += 0.07 * note(587.3296, t) * max(0, 1 - abs(t - 0.65) / 0.65)
        elif kind == 'hurt':
            value = 0.20 * note(146.8324 - t * 80, t) + 0.04 * rng.uniform(-1, 1)
        elif kind == 'rescue':
            value = 0.17 * note(220 + 220 * t / duration, t)
        elif kind == 'step':
            value = 0.065 * rng.uniform(-1, 1) * math.exp(-t * 30)
        else:
            value = 0.15 * note(493.8833, t)
        yield value * envelope(t, duration, 0.008, min(0.20, duration / 2))


def pluck(frequency, t, duration, amplitude, decay=4.0):
    # 每次起音使用局部时间和包络；音符切换不直接跳变当前波形。
    if t < 0 or t >= duration:
        return 0.0
    return amplitude * note(frequency, t) * math.exp(-t * decay) * envelope(t, duration, 0.018, 0.10)


def slice_effect(kind):
    settings = SLICE_EFFECTS[kind]
    duration = settings['seconds']
    rng = random.Random(SEED + settings['seed_offset'])
    filtered = 0.0
    scale = [293.6648, 329.6276, 369.9944, 440.0, 493.8833]
    for i in range(round(duration * RATE)):
        t = i / RATE
        if kind == 'garden':
            filtered = 0.965 * filtered + 0.035 * rng.uniform(-1, 1)
            value = 0.18 * filtered * (0.65 + 0.25 * math.sin(2 * math.pi * t / BEAT))
            value += pluck(scale[0] * 2, t - BEAT / 4, 0.38, 0.10, 6.0)
            value += pluck(scale[3] * 2, t - BEAT, 0.36, 0.08, 6.0)
            fade = envelope(t, duration, 0.025, 0.08)
        elif kind == 'wind':
            filtered = 0.98 * filtered + 0.02 * rng.uniform(-1, 1)
            value = 0.035 * filtered
            value += 0.025 * math.sin(2 * math.pi * scale[0] / 2 * t) * (0.6 + 0.4 * math.cos(2 * math.pi * t / BEAT))
            for offset, index in enumerate([0, 2, 3]):
                value += pluck(scale[index], t - offset * BEAT / 2, 0.72, 0.075)
            fade = envelope(t, duration, 0.025, 0.12)
        elif kind == 'tide':
            filtered = 0.99 * filtered + 0.01 * rng.uniform(-1, 1)
            value = 0.22 * filtered
            for onset in [0, BEAT]:
                value += pluck(scale[0] / 2, t - onset, 0.38, 0.085, 5.0)
            fade = envelope(t, duration, 0.04, 0.12)
        elif kind == 'warning':
            value = 0.0
            for onset, frequency in [(0, scale[0]), (BEAT / 8, scale[3])]:
                local = t - onset
                pulse_duration = BEAT / 10
                if 0 <= local < pulse_duration:
                    value += 0.245 * note(frequency, local) * envelope(local, pulse_duration, 0.010, 0.020)
            fade = envelope(t, duration, 0.012, 0.03)
        else:
            value = 0.035 * math.sin(2 * math.pi * scale[0] / 2 * t) * envelope(t, duration, 0.08, 0.30)
            for offset, index in enumerate([0, 2, 3, 1, 0]):
                onset = offset * BEAT / 2
                length = duration - onset if offset == 4 else 0.62
                value += pluck(scale[index], t - onset, length, 0.14 if offset == 4 else 0.10, 2.5)
            fade = envelope(t, duration, 0.025, 0.16)
        yield value * fade


def main():
    parser = argparse.ArgumentParser(description='生成确定性原创声音与商店插画')
    parser.add_argument('--audio-only', action='store_true', help='只重生成音频，不写商店插画')
    args = parser.parse_args()
    REPORT.clear()
    write_wav('music-explore.wav', music(False))
    write_wav('music-restored.wav', music(True))
    write_wav('sea.wav', sea())
    for kind in ['collect', 'craft', 'repair', 'hurt', 'rescue', 'step', 'ui']:
        write_wav(f'sfx-{kind}.wav', effect(kind))
    for kind in SLICE_EFFECTS:
        write_wav(f'sfx-{kind}.wav', slice_effect(kind))
    if not args.audio_only:
        subprocess.run([sys.executable, str(ROOT / 'store/gen_art.py')], check=True)
    report = {'bpm': BPM, 'seed': SEED, 'source': 'tools/gen_assets.py',
              'source_sha256': hashlib.sha256(Path(__file__).read_bytes()).hexdigest(), 'assets': REPORT}
    (ROOT / 'assets' / 'audio-report.json').write_text(json.dumps(report, ensure_ascii=False, indent=2) + '\n')
    print(f'生成 {len(REPORT)} 项原创音频' + ('' if args.audio_only else '与两张原创商店插画'))


if __name__ == '__main__':
    main()

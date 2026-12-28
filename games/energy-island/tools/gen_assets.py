#!/usr/bin/env python3
"""生成原创 72 BPM 五声音阶音乐与音效；统一调用 store/ 美术管线。"""
from array import array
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


def envelope(t, duration, attack=0.012, release=0.10):
    return min(1, t / attack) * min(1, max(0, (duration - t) / release))


def note(frequency, t):
    return math.sin(2 * math.pi * frequency * t) + 0.19 * math.sin(4 * math.pi * frequency * t)


def write_wav(name, samples):
    values = array('h')
    peak = dc = 0.0
    for value in samples:
        peak = max(peak, abs(value))
        dc += value
        values.append(round(max(-1, min(1, value)) * 32767))
    if peak >= 0.90:
        raise ValueError(f'{name} 峰值超过设计上限: {peak}')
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


def main():
    write_wav('music-explore.wav', music(False))
    write_wav('music-restored.wav', music(True))
    write_wav('sea.wav', sea())
    for kind in ['collect', 'craft', 'repair', 'hurt', 'rescue', 'step', 'ui']:
        write_wav(f'sfx-{kind}.wav', effect(kind))
    subprocess.run([sys.executable, str(ROOT / 'store/gen_art.py')], check=True)
    (ROOT / 'assets' / 'audio-report.json').write_text(json.dumps({'bpm': BPM, 'seed': SEED, 'assets': REPORT}, ensure_ascii=False, indent=2) + '\n')
    print(f'生成 {len(REPORT)} 项音频与两张原创商店插画')


if __name__ == '__main__':
    main()

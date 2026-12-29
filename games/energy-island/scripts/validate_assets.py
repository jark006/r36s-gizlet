#!/usr/bin/env python3
"""检查实际声音峰值、循环边缘、完整许可与字体，而非只校验生成函数。"""
from array import array
import hashlib
import json
import math
from pathlib import Path
import struct
import wave

ROOT = Path(__file__).resolve().parent.parent
report = json.loads((ROOT/'assets/audio-report.json').read_text())
assert report['bpm'] == 72
slice_names = {f'sfx-{name}.wav' for name in ['garden', 'wind', 'tide', 'warning', 'ending']}
expected_names = {'music-explore.wav', 'music-restored.wav', 'sea.wav'} | slice_names
expected_names |= {f'sfx-{name}.wav' for name in ['collect', 'craft', 'repair', 'hurt', 'rescue', 'step', 'ui']}
assert set(report['assets']) == expected_names, '音源索引必须完整列出15项'
assert {path.name for path in (ROOT/'assets').glob('*.wav')} == expected_names, 'WAV与索引必须一致'
for name, expected in report['assets'].items():
    path = ROOT/'assets'/name
    assert hashlib.sha256(path.read_bytes()).hexdigest() == expected['sha256'], name
    with wave.open(str(path)) as source:
        assert source.getnchannels() == 1 and source.getsampwidth() == 2 and source.getframerate() == 44100
        assert source.getnframes() > 0, name+' 空音源'
        samples = array('h',source.readframes(source.getnframes()))
        seconds = source.getnframes() / source.getframerate()
    assert abs(seconds - expected['seconds']) < 1 / 44100, name+' 索引时长不一致'
    peak = max(abs(x) for x in samples)/32767
    dc = sum(samples)/len(samples)/32767
    assert peak <= 0.85 and abs(dc) < 0.02, name
    if name in slice_names:
        assert 0 < seconds < 2.5 and peak <= 0.35 and abs(dc) <= 0.001, name+' 切片短音预算'
        rms = math.sqrt(sum(x*x for x in samples)/len(samples))/32767
        assert rms > 0.003, name+' 有效信号过低'
        assert abs(samples[0]) <= 1 and abs(samples[-1]) <= 1, name+' 首尾未收束'
        edge_count = round(0.005 * 44100)
        first_rms = math.sqrt(sum(x*x for x in samples[:edge_count])/edge_count)/32767
        last_rms = math.sqrt(sum(x*x for x in samples[-edge_count:])/edge_count)/32767
        assert first_rms <= rms * 0.25 + 1/32767, name+' 缺少淡入'
        assert last_rms <= rms * 0.25 + 1/32767, name+' 缺少淡出'
    if name.startswith('music') or name == 'sea.wav':
        assert abs(samples[0])/32767 < 0.005 and abs(samples[-1])/32767 < 0.005, name+' 循环边缘'
font = ROOT/'assets/fonts/fallback.otf'
assert font.is_file() and font.read_bytes()[:4] == b'OTTO'
font_report = json.loads((ROOT/'assets/fonts/font-report.json').read_text())
assert hashlib.sha256(font.read_bytes()).hexdigest() == font_report['sha256']
for name, minimum in [('icon.png',(512,512)),('cover.png',(1280,720))]:
    data=(ROOT/'store'/name).read_bytes()
    assert data[:8] == b'\x89PNG\r\n\x1a\n'
    width,height=struct.unpack('!II',data[16:24])
    assert (width,height)==minimum
assert 'Attribution 4.0 International' in (ROOT/'packaging/licenses/CC-BY-4.0.txt').read_text()[:1000]
assert 'SIL OPEN FONT LICENSE Version 1.1' in (ROOT/'packaging/licenses/Noto-CJK-OFL-1.1.txt').read_text()
print(f'资产校验通过：{len(report["assets"])} 项音频、OFL 字体、全出血图标与封面')

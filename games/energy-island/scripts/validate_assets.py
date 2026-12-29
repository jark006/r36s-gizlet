#!/usr/bin/env python3
"""检查实际声音峰值、循环边缘、完整许可与字体，而非只校验生成函数。"""
from array import array
import hashlib
import json
from pathlib import Path
import struct
import wave

ROOT = Path(__file__).resolve().parent.parent
report = json.loads((ROOT/'assets/audio-report.json').read_text())
assert report['bpm'] == 72
for name, expected in report['assets'].items():
    path = ROOT/'assets'/name
    assert hashlib.sha256(path.read_bytes()).hexdigest() == expected['sha256'], name
    with wave.open(str(path)) as source:
        assert source.getnchannels() == 1 and source.getsampwidth() == 2 and source.getframerate() == 44100
        samples = array('h',source.readframes(source.getnframes()))
    peak = max(abs(x) for x in samples)/32767
    assert peak < 0.90 and abs(sum(samples)/len(samples)/32767) < 0.02, name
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

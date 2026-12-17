#!/usr/bin/env python3
"""生成示例应用使用的循环音乐 assets/music.wav（原创合成，22050 Hz 单声道 16-bit）。"""
import math
import struct
import wave
from pathlib import Path

RATE = 22050
SECONDS = 4.0
NOTES = [220.00, 261.63, 329.63, 392.00, 440.00, 392.00, 329.63, 261.63]


def envelope(t: float, length: float) -> float:
    edge = 0.04
    if t < edge:
        return t / edge
    if t > length - edge:
        return (length - t) / edge
    return 1.0


def main() -> int:
    frames = int(RATE * SECONDS)
    note_len = SECONDS / len(NOTES)
    samples = []
    for i in range(frames):
        t = i / RATE
        index = min(int(t / note_len), len(NOTES) - 1)
        local = t - index * note_len
        env = envelope(local, note_len)
        freq = NOTES[index]
        tone = (
            math.sin(2.0 * math.pi * freq * t) * 0.45
            + math.sin(2.0 * math.pi * freq * 2.0 * t) * 0.12
            + math.sin(2.0 * math.pi * freq * 0.5 * t) * 0.18
        )
        pad = math.sin(2.0 * math.pi * 110.0 * t) * 0.10
        value = (tone * env + pad) * 0.55
        samples.append(max(-1.0, min(1.0, value)))
    data = b"".join(struct.pack("<h", int(s * 32767)) for s in samples)
    out = Path(__file__).resolve().parent.parent / "assets" / "music.wav"
    out.parent.mkdir(parents=True, exist_ok=True)
    with wave.open(str(out), "wb") as wav:
        wav.setnchannels(1)
        wav.setsampwidth(2)
        wav.setframerate(RATE)
        wav.writeframes(data)
    print(out)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

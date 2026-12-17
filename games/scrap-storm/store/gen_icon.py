#!/usr/bin/env python3
"""生成废铁磁暴图标 store/icon.png（512×512、全出血、无圆角）。

仅使用 Python 标准库：用有向距离场以 2× 超采样绘制并合成 RGB PNG。
运行：python3 store/gen_icon.py
"""
from __future__ import annotations

import math
import struct
import zlib
from pathlib import Path

SIZE = 512
SUPERSAMPLE = 2
W = SIZE * SUPERSAMPLE
H = SIZE * SUPERSAMPLE
AA = float(SUPERSAMPLE)

INK = (10, 15, 16)
DECK = (21, 29, 32)
STEEL = (43, 61, 64)
TEXT = (232, 242, 237)
MUTED = (161, 184, 181)
MINT = (87, 240, 201)
GOLD = (255, 191, 87)
ORANGE = (250, 112, 59)
BONE = (232, 207, 148)
BLUE = (89, 184, 255)


def mix(a: tuple[int, int, int], b: tuple[int, int, int], t: float) -> tuple[int, int, int]:
    return (
        int(a[0] + (b[0] - a[0]) * t),
        int(a[1] + (b[1] - a[1]) * t),
        int(a[2] + (b[2] - a[2]) * t),
    )


class Canvas:
    def __init__(self) -> None:
        self.pixels = bytearray(W * H * 3)

    def background(self) -> None:
        buf = self.pixels
        center = SIZE / 2.0
        for py in range(H):
            y = (py + 0.5) / SUPERSAMPLE
            for px in range(W):
                x = (px + 0.5) / SUPERSAMPLE
                dx = x - center
                dy = y - center
                distance = math.hypot(dx, dy) / 330.0
                glow = max(0.0, 1.0 - distance)
                base = mix(DECK, INK, min(1.0, distance * 0.95))
                r = int(base[0] + (MINT[0] - base[0]) * glow * 0.16)
                g = int(base[1] + (MINT[1] - base[1]) * glow * 0.16)
                b = int(base[2] + (MINT[2] - base[2]) * glow * 0.16)
                # 轻微斜向明暗条带，让画面在全出血边缘仍有层次。
                stripe = math.sin((x + y) * 0.030) * 0.5 + 0.5
                shade = 1.0 + (stripe - 0.5) * 0.10
                r = min(255, int(r * shade))
                g = min(255, int(g * shade))
                b = min(255, int(b * shade))
                index = (py * W + px) * 3
                buf[index] = r
                buf[index + 1] = g
                buf[index + 2] = b

    def _blend(self, px: int, py: int, color: tuple[int, int, int], alpha: float) -> None:
        if alpha <= 0.0:
            return
        if alpha > 1.0:
            alpha = 1.0
        index = (py * W + px) * 3
        buf = self.pixels
        inv = 1.0 - alpha
        buf[index] = int(buf[index] * inv + color[0] * alpha + 0.5)
        buf[index + 1] = int(buf[index + 1] * inv + color[1] * alpha + 0.5)
        buf[index + 2] = int(buf[index + 2] * inv + color[2] * alpha + 0.5)

    def round_box(
        self,
        cx: float,
        cy: float,
        half_w: float,
        half_h: float,
        angle: float,
        radius: float,
        color: tuple[int, int, int],
        alpha: float = 1.0,
    ) -> None:
        cos_a = math.cos(angle)
        sin_a = math.sin(angle)
        extent_x = abs(half_w * cos_a) + abs(half_h * sin_a) + 2.0
        extent_y = abs(half_w * sin_a) + abs(half_h * cos_a) + 2.0
        x0 = max(0, int((cx - extent_x) * SUPERSAMPLE))
        x1 = min(W, int((cx + extent_x) * SUPERSAMPLE) + 1)
        y0 = max(0, int((cy - extent_y) * SUPERSAMPLE))
        y1 = min(H, int((cy + extent_y) * SUPERSAMPLE) + 1)
        inner_w = max(half_w - radius, 0.0)
        inner_h = max(half_h - radius, 0.0)
        for py in range(y0, y1):
            y = (py + 0.5) / SUPERSAMPLE - cy
            for px in range(x0, x1):
                x = (px + 0.5) / SUPERSAMPLE - cx
                local_x = x * cos_a + y * sin_a
                local_y = -x * sin_a + y * cos_a
                qx = abs(local_x) - inner_w
                qy = abs(local_y) - inner_h
                outside = math.hypot(max(qx, 0.0), max(qy, 0.0))
                inside = min(max(qx, qy), 0.0)
                distance = outside + inside - radius
                coverage = 0.5 - distance * AA
                if coverage > 0.0:
                    self._blend(px, py, color, coverage * alpha)

    def circle(
        self,
        cx: float,
        cy: float,
        radius: float,
        color: tuple[int, int, int],
        alpha: float = 1.0,
    ) -> None:
        x0 = max(0, int((cx - radius - 2.0) * SUPERSAMPLE))
        x1 = min(W, int((cx + radius + 2.0) * SUPERSAMPLE) + 1)
        y0 = max(0, int((cy - radius - 2.0) * SUPERSAMPLE))
        y1 = min(H, int((cy + radius + 2.0) * SUPERSAMPLE) + 1)
        for py in range(y0, y1):
            y = (py + 0.5) / SUPERSAMPLE - cy
            for px in range(x0, x1):
                x = (px + 0.5) / SUPERSAMPLE - cx
                distance = math.hypot(x, y) - radius
                coverage = 0.5 - distance * AA
                if coverage > 0.0:
                    self._blend(px, py, color, coverage * alpha)

    def ring(
        self,
        cx: float,
        cy: float,
        radius: float,
        thickness: float,
        color: tuple[int, int, int],
        alpha: float = 1.0,
        start_angle: float | None = None,
        span: float | None = None,
    ) -> None:
        outer = radius + thickness * 0.5 + 2.0
        x0 = max(0, int((cx - outer) * SUPERSAMPLE))
        x1 = min(W, int((cx + outer) * SUPERSAMPLE) + 1)
        y0 = max(0, int((cy - outer) * SUPERSAMPLE))
        y1 = min(H, int((cy + outer) * SUPERSAMPLE) + 1)
        half_span = None
        if start_angle is not None and span is not None:
            half_span = span * 0.5
            mid_angle = start_angle + half_span
        for py in range(y0, y1):
            y = (py + 0.5) / SUPERSAMPLE - cy
            for px in range(x0, x1):
                x = (px + 0.5) / SUPERSAMPLE - cx
                r = math.hypot(x, y)
                distance = abs(r - radius) - thickness * 0.5
                coverage = 0.5 - distance * AA
                if coverage <= 0.0:
                    continue
                if half_span is not None:
                    delta = math.atan2(y, x) - mid_angle
                    while delta > math.pi:
                        delta -= math.tau
                    while delta < -math.pi:
                        delta += math.tau
                    if abs(delta) > half_span:
                        continue
                    # 在弧线端点处用距离柔和收口。
                    edge = (half_span - abs(delta)) * r
                    coverage *= min(1.0, max(0.0, edge * 0.5 + 0.5))
                self._blend(px, py, color, coverage * alpha)

    def save_png(self, path: Path) -> None:
        rows = bytearray()
        for y in range(SIZE):
            rows.append(0)
            for x in range(SIZE):
                r = g = b = 0
                for sy in range(SUPERSAMPLE):
                    for sx in range(SUPERSAMPLE):
                        index = ((y * SUPERSAMPLE + sy) * W + x * SUPERSAMPLE + sx) * 3
                        r += self.pixels[index]
                        g += self.pixels[index + 1]
                        b += self.pixels[index + 2]
                total = SUPERSAMPLE * SUPERSAMPLE
                rows.extend((r // total, g // total, b // total))

        def chunk(kind: bytes, data: bytes) -> bytes:
            return struct.pack(">I", len(data)) + kind + data + struct.pack(
                ">I", zlib.crc32(kind + data) & 0xFFFFFFFF
            )

        header = struct.pack(">IIBBBBB", SIZE, SIZE, 8, 2, 0, 0, 0)
        png = b"\x89PNG\r\n\x1a\n"
        png += chunk(b"IHDR", header)
        png += chunk(b"IDAT", zlib.compress(bytes(rows), 9))
        png += chunk(b"IEND", b"")
        path.write_bytes(png)


def polar(angle: float, radius: float) -> tuple[float, float]:
    return math.cos(angle) * radius, math.sin(angle) * radius


def draw_blade(canvas: Canvas, cx: float, cy: float, angle: float) -> None:
    cos_a = math.cos(angle)
    sin_a = math.sin(angle)
    # 阴影与主体叶片。
    canvas.round_box(cx + 5.0, cy + 8.0, 53.0, 21.0, angle, 8.0, INK, 0.92)
    canvas.round_box(cx, cy, 51.0, 19.0, angle, 7.0, GOLD)
    # 内嵌骨色刀面与深色缺口。
    canvas.round_box(cx + cos_a * 11.0, cy + sin_a * 11.0, 25.0, 10.0, angle, 4.0, BONE)
    canvas.round_box(cx - cos_a * 21.0, cy - sin_a * 21.0, 12.0, 4.5, angle, 2.0, STEEL)
    canvas.round_box(cx + cos_a * 27.0, cy + sin_a * 27.0, 8.0, 3.0, angle, 1.5, GOLD)
    # 叶片铆钉。
    px, py = cx - sin_a * 9.0, cy + cos_a * 9.0
    canvas.circle(px, py, 4.2, INK)
    canvas.circle(px, py, 1.8, TEXT)


def draw_cart(canvas: Canvas) -> None:
    cx = cy = 256.0
    angle = -0.24
    cos_a = math.cos(angle)
    sin_a = math.sin(angle)
    scale = 6.3

    def point(local_x: float, local_y: float) -> tuple[float, float]:
        return (
            cx + (local_x * cos_a - local_y * sin_a) * scale,
            cy + (local_x * sin_a + local_y * cos_a) * scale,
        )

    # 机体阴影与深色外轮廓。
    sx, sy = point(-1.4, 1.3)
    canvas.round_box(sx, sy, 15.0 * scale, 13.5 * scale, angle, 2.4 * scale, INK, 0.92)
    bx, by = point(-1.0, 0.0)
    canvas.round_box(bx, by, 14.5 * scale, 11.5 * scale, angle, 2.2 * scale, INK)
    # 两条履带。
    for side in (-10.0, 10.0):
        tx, ty = point(-1.0, side)
        canvas.round_box(tx, ty, 12.5 * scale, 3.1 * scale, angle, 1.0 * scale, STEEL)
        for tooth in (-8.0, -2.1, 3.8):
            px, py = point(tooth, side)
            canvas.round_box(px, py, 0.85 * scale, 2.3 * scale, angle, 0.4 * scale, INK, 0.86)
        hub_x, hub_y = point(11.0, side * 0.71)
        canvas.round_box(hub_x, hub_y, 3.5 * scale, 1.7 * scale, angle, 0.8 * scale, GOLD)
    # 主车体与磁芯。
    mx, my = point(-1.0, 0.0)
    canvas.round_box(mx, my, 12.0 * scale, 8.0 * scale, angle, 1.8 * scale, MINT)
    ix, iy = point(-3.0, 0.0)
    canvas.round_box(ix, iy, 6.5 * scale, 5.5 * scale, angle, 1.1 * scale, STEEL)
    kx, ky = point(3.0, 0.0)
    canvas.round_box(kx, ky, 2.5 * scale, 6.5 * scale, angle, 0.6 * scale, INK)
    ex, ey = point(-5.0, 0.0)
    canvas.round_box(ex, ey, 3.0 * scale, 3.5 * scale, angle, 0.7 * scale, MINT)
    fx, fy = point(8.0, 0.0)
    canvas.round_box(fx, fy, 1.5 * scale, 2.5 * scale, angle, 0.5 * scale, TEXT)
    # 前部两块金色磁极护板。
    for side in (-6.8, 6.8):
        px, py = point(11.8, side)
        canvas.round_box(px, py, 1.4 * scale, 1.0 * scale, angle, 0.5 * scale, GOLD)


def render() -> Canvas:
    canvas = Canvas()
    canvas.background()

    # 背景中的大块废车场暗纹，增加全出血画面的层次。
    for row in range(-1, 8):
        for col in range(-1, 8):
            x = col * 96.0 + (row % 2) * 48.0
            y = row * 96.0
            if (col + row) % 3 == 0:
                canvas.round_box(x, y, 34.0, 24.0, 0.0, 4.0, STEEL, 0.10)

    # 外围旋转风暴环。
    canvas.ring(256.0, 256.0, 224.0, 11.0, MINT, 0.52, -0.55, 1.85)
    canvas.ring(256.0, 256.0, 224.0, 11.0, MINT, 0.62, 1.75, 1.55)
    canvas.ring(256.0, 256.0, 203.0, 9.0, GOLD, 0.55, 0.85, 1.70)
    canvas.ring(256.0, 256.0, 203.0, 9.0, GOLD, 0.62, 3.10, 1.45)
    canvas.ring(256.0, 256.0, 170.0, 5.0, MINT, 0.38)

    # 刀片轨道与磁暴光环。
    canvas.ring(256.0, 256.0, 140.0, 4.0, MINT, 0.42)
    canvas.ring(256.0, 256.0, 120.0, 12.0, MINT, 0.78)
    canvas.ring(256.0, 256.0, 104.0, 3.0, MINT, 0.38)

    # 四片绕车废铁刀片。
    for index in range(4):
        orbit = 0.32 + index * (math.tau / 4.0)
        ox, oy = polar(orbit, 170.0)
        draw_blade(canvas, 256.0 + ox, 256.0 + oy, orbit + 0.92)

    # 磁车主体。
    draw_cart(canvas)

    # 磁暴火花。
    sparks = [
        (0.05, 226.0, 6.5, GOLD),
        (0.82, 244.0, 5.0, MINT),
        (1.67, 222.0, 7.0, BONE),
        (2.48, 242.0, 5.5, GOLD),
        (3.25, 224.0, 6.0, MINT),
        (4.04, 244.0, 5.0, ORANGE),
        (4.92, 226.0, 6.5, GOLD),
        (5.68, 240.0, 4.5, BLUE),
    ]
    for angle, radius, dot, color in sparks:
        sx, sy = polar(angle, radius)
        canvas.circle(256.0 + sx, 256.0 + sy, dot, color)

    return canvas


def main() -> int:
    output = Path(__file__).resolve().parent / "icon.png"
    render().save_png(output)
    print(output)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

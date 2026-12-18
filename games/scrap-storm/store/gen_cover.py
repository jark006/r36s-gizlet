#!/usr/bin/env python3
"""生成废铁磁暴商店封面 store/cover.png（1920×1080、16:9 全出血）。

封面由项目自己的配色、磁车、刀片、废铁与机器人元素构成，使用 Pillow 绘制并以
2× 超采样导出。运行：python3 store/gen_cover.py
"""
from __future__ import annotations

import math
import random
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter, ImageFont

OUT_W, OUT_H = 1920, 1080
SS = 2
W, H = OUT_W * SS, OUT_H * SS

INK = (10, 15, 16)
DECK = (21, 29, 32)
STEEL = (43, 61, 64)
TEXT = (232, 242, 237)
MUTED = (161, 184, 181)
MINT = (87, 240, 201)
GOLD = (255, 191, 87)
ORANGE = (250, 112, 59)
BONE = (232, 207, 148)
RED = (255, 74, 84)
BLUE = (89, 184, 255)

HERO = (1260.0, 560.0)


def rgba(color: tuple[int, int, int], alpha: int) -> tuple[int, int, int, int]:
    return (color[0], color[1], color[2], alpha)


def mix(a: tuple[int, int, int], b: tuple[int, int, int], t: float) -> tuple[int, int, int]:
    return tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3))  # type: ignore[return-value]


def sp(x: float, y: float) -> tuple[int, int]:
    return (round(x * SS), round(y * SS))


def rounded_rect_points(
    cx: float,
    cy: float,
    w: float,
    h: float,
    radius: float,
    angle: float,
) -> list[tuple[int, int]]:
    radius = min(radius, w * 0.5, h * 0.5)
    corners = (
        (w * 0.5 - radius, -h * 0.5 + radius, -90.0, 0.0),
        (w * 0.5 - radius, h * 0.5 - radius, 0.0, 90.0),
        (-w * 0.5 + radius, h * 0.5 - radius, 90.0, 180.0),
        (-w * 0.5 + radius, -h * 0.5 + radius, 180.0, 270.0),
    )
    cos_a = math.cos(angle)
    sin_a = math.sin(angle)
    points: list[tuple[int, int]] = []
    for ox, oy, start, end in corners:
        for step in range(7):
            theta = math.radians(start + (end - start) * step / 6.0)
            local_x = ox + math.cos(theta) * radius
            local_y = oy + math.sin(theta) * radius
            x = cx + local_x * cos_a - local_y * sin_a
            y = cy + local_x * sin_a + local_y * cos_a
            points.append(sp(x, y))
    return points


def poly_rect(
    draw: ImageDraw.ImageDraw,
    cx: float,
    cy: float,
    w: float,
    h: float,
    angle: float,
    radius: float,
    color: tuple[int, int, int, int] | tuple[int, int, int],
) -> None:
    draw.polygon(rounded_rect_points(cx, cy, w, h, radius, angle), fill=color)


def circle(draw: ImageDraw.ImageDraw, cx: float, cy: float, radius: float, color) -> None:
    draw.ellipse(
        [round((cx - radius) * SS), round((cy - radius) * SS),
         round((cx + radius) * SS), round((cy + radius) * SS)],
        fill=color,
    )


def arc(
    draw: ImageDraw.ImageDraw,
    cx: float,
    cy: float,
    radius: float,
    width: float,
    color,
    start: float,
    end: float,
) -> None:
    draw.arc(
        [round((cx - radius) * SS), round((cy - radius) * SS),
         round((cx + radius) * SS), round((cy + radius) * SS)],
        start=start,
        end=end,
        fill=color,
        width=max(1, round(width * SS)),
    )


def segment(draw: ImageDraw.ImageDraw, a: tuple[float, float], b: tuple[float, float], width: float, color) -> None:
    draw.line([sp(*a), sp(*b)], fill=color, width=max(1, round(width * SS)))


def polar(angle: float, radius: float) -> tuple[float, float]:
    return (math.cos(angle) * radius, math.sin(angle) * radius)


def background() -> Image.Image:
    image = Image.new("RGB", (W, H))
    draw = ImageDraw.Draw(image)
    dark = (6, 10, 11)
    light = (15, 24, 26)
    for y in range(H):
        t = y / (H - 1)
        draw.line((0, y, W, y), fill=mix(dark, light, t))

    # 斜向涂层和废车场地面暗纹，让全出血背景有层次。
    overlay = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    od = ImageDraw.Draw(overlay)
    for index in range(-4, 8):
        x = index * 280
        od.polygon(
            [sp(x, 0), sp(x + 120, 0), sp(x - 380, OUT_H), sp(x - 500, OUT_H)],
            fill=rgba(STEEL, 18),
        )
    for row in range(0, 12):
        for col in range(0, 21):
            x = col * 96.0
            y = row * 96.0
            if (row * 7 + col * 3) % 11 == 4:
                poly_rect(od, x + 20, y + 16, 74, 46, 0.0, 4.0, rgba(STEEL, 52))
                for slat in range(4):
                    segment(od, (x - 8, y + 6 + slat * 7), (x + 46, y + 6 + slat * 7), 2.0, rgba(INK, 150))
    image = Image.alpha_composite(image.convert("RGBA"), overlay)

    # 细网格与中央磁暴底光。
    grid = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    gd = ImageDraw.Draw(grid)
    for x in range(0, OUT_W + 1, 96):
        segment(gd, (x, 0), (x, OUT_H), 1.0, rgba(STEEL, 36))
    for y in range(0, OUT_H + 1, 96):
        segment(gd, (0, y), (OUT_W, y), 1.0, rgba(STEEL, 36))

    glow = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    glm = ImageDraw.Draw(glow)
    circle(glm, HERO[0], HERO[1], 560, rgba(MINT, 46))
    circle(glm, HERO[0] + 20, HERO[1] - 10, 330, rgba(MINT, 55))
    circle(glm, HERO[0] - 30, HERO[1] + 20, 190, rgba(GOLD, 32))
    glow = glow.filter(ImageFilter.GaussianBlur(130))

    image = Image.alpha_composite(image, glow)
    image = Image.alpha_composite(image, grid)
    return image


def left_scrim(image: Image.Image) -> Image.Image:
    mask = Image.new("L", (OUT_W, 1))
    mask.putdata([max(0, round(205 * (1.0 - x / 940.0))) for x in range(OUT_W)])
    mask = mask.resize((W, H))
    scrim = Image.new("RGBA", (W, H), rgba(INK, 255))
    scrim.putalpha(mask)
    return Image.alpha_composite(image, scrim)


def draw_blade(draw: ImageDraw.ImageDraw, cx: float, cy: float, angle: float, size: float) -> None:
    poly_rect(draw, cx + 8, cy + 10, 17 * size, 11 * size, angle, 3.4 * size, rgba(INK, 235))
    poly_rect(draw, cx, cy, 15.5 * size, 8.2 * size, angle, 2.8 * size, GOLD)
    poly_rect(draw, cx + math.cos(angle) * 2.8 * size, cy + math.sin(angle) * 2.8 * size,
              7.6 * size, 5.2 * size, angle, 1.6 * size, BONE)
    poly_rect(draw, cx - math.cos(angle) * 4.6 * size, cy - math.sin(angle) * 4.6 * size,
              3.0 * size, 3.2 * size, angle, 1.0 * size, STEEL)
    px = cx - math.sin(angle) * 2.9 * size
    py = cy + math.cos(angle) * 2.9 * size
    circle(draw, px, py, 1.55 * size, INK)
    circle(draw, px, py, 0.72 * size, TEXT)


def draw_cart(draw: ImageDraw.ImageDraw, cx: float, cy: float, angle: float, size: float) -> None:
    cos_a = math.cos(angle)
    sin_a = math.sin(angle)

    def local(x: float, y: float) -> tuple[float, float]:
        return (cx + (x * cos_a - y * sin_a) * size, cy + (x * sin_a + y * cos_a) * size)

    def part(x: float, y: float, w: float, h: float, color, radius: float = 0.0) -> None:
        px, py = local(x, y)
        poly_rect(draw, px, py, w * size, h * size, angle, radius * size, color)

    # 投影与履带。
    part(-2.1, 3.3, 30.0, 28.0, rgba(INK, 220), 3.2)
    for side in (-10.0, 10.0):
        part(-1.0, side, 25.5, 6.1, STEEL, 0.8)
        for tooth in (-8.0, -4.0, 0.0, 4.0, 8.0):
            part(tooth, side, 1.7, 5.0, rgba(INK, 205), 0.4)
        part(11.0, side * 0.71, 6.2, 3.1, GOLD, 0.8)

    # 机身、磁芯与前灯。
    part(-1.0, 0.0, 24.5, 16.5, MINT, 1.8)
    part(-3.0, 0.0, 13.0, 11.2, STEEL, 1.2)
    part(3.0, 0.0, 5.0, 13.0, INK, 0.9)
    part(-5.0, 0.0, 5.8, 7.0, MINT, 0.8)
    part(8.0, 0.0, 3.0, 5.0, TEXT, 0.6)
    for side in (-6.7, 6.7):
        part(12.1, side, 3.2, 2.2, GOLD, 0.5)


def draw_enemy(
    draw: ImageDraw.ImageDraw,
    kind: str,
    px: float,
    py: float,
    angle: float,
    size: float,
    shell,
) -> None:
    cos_a = math.cos(angle)
    sin_a = math.sin(angle)

    def local(x: float, y: float) -> tuple[float, float]:
        return (px + (x * cos_a - y * sin_a) * size, py + (x * sin_a + y * cos_a) * size)

    def part(x: float, y: float, w: float, h: float, color, radius: float = 0.6) -> None:
        ox, oy = local(x, y)
        poly_rect(draw, ox, oy, w * size, h * size, angle, radius * size, color)

    part(0.7, 2.4, 23, 21, rgba(INK, 215), 2.4)
    if kind == "ram":
        part(-1, 0, 23, 18, shell, 1.2)
        part(-1, -8, 23, 5, STEEL, 0.8)
        part(-1, 8, 23, 5, STEEL, 0.8)
        part(7.5, 0, 9, 13, ORANGE, 0.8)
        part(10.5, 0, 3.2, 7, INK, 0.5)
    elif kind == "sentry":
        part(0, 0, 21, 21, shell, 1.2)
        part(1, 0, 15, 13, STEEL, 0.8)
        part(11.5, 0, 13, 6, INK, 0.8)
        part(14, 0, 5, 4, RED, 0.5)
        part(9, -8, 12, 4, shell, 0.6)
        part(9, 8, 12, 4, shell, 0.6)
    else:
        part(-1, -8, 13, 4, STEEL, 0.6)
        part(-1, 8, 13, 4, STEEL, 0.6)
        part(-1, 0, 15, 14, shell, 1.0)
        part(2.5, 0, 5, 8, INK, 0.5)
        part(4.5, 0, 3.2, 5, RED, 0.4)


def draw_storm(draw: ImageDraw.ImageDraw, glow_draw: ImageDraw.ImageDraw) -> None:
    hx, hy = HERO
    for radius, width, color, segments in (
        (475, 8, rgba(MINT, 92), ((188, 312), (18, 128), (328, 356))),
        (438, 5, rgba(GOLD, 90), ((252, 338), (72, 164))),
        (338, 6, rgba(MINT, 82), ((0, 112), (132, 238), (258, 348))),
        (286, 13, rgba(MINT, 146), ((204, 330), (34, 142))),
        (238, 3, rgba(MINT, 72), ((0, 360),)),
    ):
        for start, end in segments:
            arc(draw, hx, hy, radius, width, color, start, end)
            arc(glow_draw, hx, hy, radius, width * 2.4, rgba(color[:3], 100), start, end)
    for index in range(24):
        angle = math.radians(index * 15.0)
        inner = 456.0 if index % 3 else 452.0
        outer = 492.0 if index % 3 else 505.0
        segment(draw, (hx + polar(angle, inner)[0], hy + polar(angle, inner)[1]),
                (hx + polar(angle, outer)[0], hy + polar(angle, outer)[1]),
                2.0 if index % 3 else 3.0, rgba(GOLD if index % 6 == 0 else MINT, 105))

    # 绕车刀片与旋转尾迹。
    blades = [
        (0.22, 286, 4.5),
        (1.79, 286, 4.5),
        (3.36, 286, 4.5),
        (4.93, 286, 4.5),
        (1.03, 438, 5.4),
        (2.60, 438, 5.4),
        (4.17, 438, 5.4),
        (5.74, 438, 5.4),
    ]
    for angle, radius, size in blades:
        degrees = math.degrees(angle)
        trail_start = degrees - 34.0
        if radius > 300:
            arc(glow_draw, hx, hy, radius, 10, rgba(GOLD, 90), trail_start, degrees - 4)
            arc(draw, hx, hy, radius, 4, rgba(GOLD, 125), trail_start, degrees - 7)
        else:
            arc(glow_draw, hx, hy, radius, 9, rgba(MINT, 90), trail_start, degrees - 4)
            arc(draw, hx, hy, radius, 3.5, rgba(MINT, 130), trail_start, degrees - 7)
        dx, dy = polar(angle, radius)
        draw_blade(draw, hx + dx, hy + dy, angle + 0.92, size)

    draw_cart(draw, hx, hy, -0.19, 11.6)


def draw_action(draw: ImageDraw.ImageDraw) -> None:
    hx, hy = HERO
    enemies = (
        ("drone", 1630, 210, BONE, 2.7),
        ("ram", 1735, 470, ORANGE, 2.8),
        ("drone", 1710, 790, BONE, 2.7),
        ("sentry", 1470, 935, BLUE, 2.7),
        ("ram", 1070, 930, ORANGE, 2.8),
        ("drone", 790, 820, BONE, 2.7),
        ("drone", 845, 330, BONE, 2.7),
        ("ram", 1055, 320, ORANGE, 2.8),
    )
    for kind, x, y, color, size in enemies:
        angle = math.atan2(hy - y, hx - x)
        draw_enemy(draw, kind, x, y, angle, size, color)

    # 被刀片撕开的冲撞机与飞散废铁。
    impact_x, impact_y = 1055, 320
    for index in range(10):
        angle = index * math.tau / 10 + 0.17
        length = 24 + (index % 3) * 16
        start = (impact_x + polar(angle, 16)[0], impact_y + polar(angle, 16)[1])
        end = (impact_x + polar(angle, 16 + length)[0], impact_y + polar(angle, 16 + length)[1])
        segment(draw, start, end, 4.0 if index % 2 else 2.5,
                GOLD if index % 3 else MINT)

    rng = random.Random(20261218)
    for _ in range(34):
        angle = rng.uniform(0, math.tau)
        radius = rng.uniform(120, 650)
        x = hx + polar(angle, radius)[0]
        y = hy + polar(angle, radius)[1]
        if x < 760 or y < 70 or y > 1020 or x > 1870:
            continue
        size = rng.uniform(9, 19)
        turn = rng.uniform(0, math.tau)
        poly_rect(draw, x, y, size * 1.25, size * 1.25, turn, 2.2, rgba(GOLD, 215))
        poly_rect(draw, x, y, size * 0.48, size * 0.48, turn, 1.0, INK)

    colors = (GOLD, MINT, BONE, ORANGE, TEXT)
    for _ in range(46):
        angle = rng.uniform(0, math.tau)
        radius = rng.uniform(150, 700)
        x = hx + polar(angle, radius)[0]
        y = hy + polar(angle, radius)[1]
        if x < 780 or y < 40 or y > 1040:
            continue
        circle(draw, x, y, rng.uniform(2.0, 5.5), colors[rng.randrange(len(colors))])


def find_font(candidates: list[tuple[str, int]], size: int) -> ImageFont.FreeTypeFont:
    for path, index in candidates:
        if Path(path).is_file():
            return ImageFont.truetype(path, size, index=index)
    raise SystemExit("gen_cover.py: 找不到可用的中文字体")


def draw_tracked_text(
    draw: ImageDraw.ImageDraw,
    xy: tuple[float, float],
    text: str,
    font: ImageFont.FreeTypeFont,
    fill,
    tracking: float,
) -> None:
    x, y = xy
    for char in text:
        draw.text(sp(x, y), char, font=font, fill=fill)
        x += draw.textlength(char, font=font) / SS + tracking


def draw_text(image: Image.Image) -> Image.Image:
    cn_font = find_font(
        [
            ("/usr/share/fonts/opentype/noto/NotoSansCJK-Bold.ttc", 2),
            ("/usr/share/fonts/truetype/wqy/wqy-zenhei.ttc", 0),
        ],
        round(174 * SS),
    )
    latin_font = find_font(
        [
            ("/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf", 0),
            ("/usr/share/fonts/truetype/noto/NotoSansMono-Bold.ttf", 0),
        ],
        round(56 * SS),
    )
    tag_font = find_font(
        [
            ("/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc", 2),
            ("/usr/share/fonts/truetype/wqy/wqy-microhei.ttc", 0),
        ],
        round(44 * SS),
    )

    shadow = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    sd = ImageDraw.Draw(shadow)
    draw_tracked_text(sd, (145, 280), "废铁磁暴", cn_font, rgba(INK, 225), 0)
    draw_tracked_text(sd, (149, 526), "SCRAP STORM", latin_font, rgba(INK, 225), 10)
    draw_tracked_text(sd, (148, 638), "收废铁，改磁车，迎战督公。", tag_font, rgba(INK, 210), 1)
    shadow = shadow.filter(ImageFilter.GaussianBlur(11))
    image = Image.alpha_composite(image, shadow)

    text = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    td = ImageDraw.Draw(text)
    # 标题上方的警示条纹。
    for index in range(11):
        x = 150.0 + index * 39.0
        poly_rect(td, x, 222.0, 15.0, 48.0, -0.56, 1.5, rgba(GOLD, 235))

    draw_tracked_text(td, (138, 274), "废铁磁暴", cn_font, TEXT, 0)
    draw_tracked_text(td, (144, 520), "SCRAP STORM", latin_font, GOLD, 10)
    segment(td, (145, 608), (738, 608), 3.0, rgba(MINT, 150))
    draw_tracked_text(td, (144, 632), "收废铁，改磁车，迎战督公。", tag_font, MUTED, 1)

    # 右下角呼应标题页的警示条纹。
    for index in range(9):
        x = 1650.0 + index * 27.0
        poly_rect(td, x, 1014.0, 10.0, 32.0, -0.56, 1.0, rgba(GOLD, 190))
    return Image.alpha_composite(image, text)


def vignette(image: Image.Image) -> Image.Image:
    radius = Image.radial_gradient("L").resize((W, H))
    mask = radius.point(lambda value: int(value * 0.50))
    shade = Image.new("RGBA", (W, H), rgba(INK, 255))
    shade.putalpha(mask)
    return Image.alpha_composite(image, shade)


def render() -> Image.Image:
    image = background()
    image = left_scrim(image)

    glow = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    glow_draw = ImageDraw.Draw(glow)
    art = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    draw = ImageDraw.Draw(art)
    draw_storm(draw, glow_draw)
    draw_action(draw)

    glow = glow.filter(ImageFilter.GaussianBlur(24))
    image = Image.alpha_composite(image, glow)
    image = Image.alpha_composite(image, art)
    image = vignette(image)
    image = draw_text(image)
    return image.convert("RGB").resize((OUT_W, OUT_H), Image.Resampling.LANCZOS)


def main() -> int:
    output = Path(__file__).resolve().parent / "cover.png"
    render().save(output, optimize=True)
    print(output)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

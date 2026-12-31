#!/usr/bin/env python3
"""生成启动器图标 icon_patchmanager.png (180x180) 与按钮图 loading_patchmanager.png (96x96)。
图案与界面左上角品牌标一致：蓝底圆角方块 + 2x2 白色四格。"""
import os
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "webapp", "tesla.patchmanager")


def lerp(a, b, t):
    return tuple(int(round(a[i] + (b[i] - a[i]) * t)) for i in range(3))


def draw_icon(size, box_ratio, ss=4):
    S = size * ss
    img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    b = int(S * box_ratio)
    off = (S - b) // 2
    rad = int(b * 0.26)
    # 纵向渐变蓝底
    top, bot = (94, 160, 255), (44, 92, 222)
    grad = Image.new("RGBA", (b, b), (0, 0, 0, 0))
    gd = ImageDraw.Draw(grad)
    for y in range(b):
        gd.line([(0, y), (b, y)], fill=lerp(top, bot, y / max(1, b - 1)) + (255,))
    mask = Image.new("L", (b, b), 0)
    ImageDraw.Draw(mask).rounded_rectangle([0, 0, b - 1, b - 1], radius=rad, fill=255)
    img.paste(grad, (off, off), mask)
    # 2x2 白色圆角四格
    cell = b * 0.235
    gap = b * 0.095
    total = cell * 2 + gap
    x0 = (S - total) / 2
    y0 = (S - total) / 2
    cr = cell * 0.24
    for r in range(2):
        for c in range(2):
            x = x0 + c * (cell + gap)
            y = y0 + r * (cell + gap)
            d.rounded_rectangle([x, y, x + cell, y + cell], radius=cr, fill=(255, 255, 255, 255))
    return img.resize((size, size), Image.LANCZOS)


def main():
    os.makedirs(OUT, exist_ok=True)
    draw_icon(180, 0.58).save(os.path.join(OUT, "icon_patchmanager.png"))
    draw_icon(96, 0.68).save(os.path.join(OUT, "loading_patchmanager.png"))
    print("icons written to", os.path.abspath(OUT))


if __name__ == "__main__":
    main()

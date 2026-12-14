#!/usr/bin/python3
"""逐帧生成「允许改色」蒙版：只罩头发芯与上衣芯（中性黑 / 灰色的内部像素，含亮部高光）。
其余一律贴回原图：黑色描边（蒙版边界上的深色像素）、偏红的深色（裤子 / 靴子 / 腿部阴影）、奶白袖子、肤色、
绿色发带与腰带、红色暗器、白色特效、棋盘格阴影。
用法：mask.py <fight002.zip> <输出目录> [帧,帧,...]     输出 {n}.png：白色 = 允许改，透明 = 贴回原图
"""
import os, sys, zipfile
from io import BytesIO
from PIL import Image


def neutral_dark(c):
    r, g, b, a = c
    # 中性灰 / 黑：头发与上衣（含 #505050 / #606060 这类亮部高光）；纯白的眼睛与特效（>= 0xa8）不算
    return a > 0 and max(r, g, b) < 0xA8 and abs(r - b) <= 0x12 and abs(r - g) <= 0x12


def allow_set(im):
    W, H = im.size
    px = im.load()
    dark = {(x, y) for y in range(H) for x in range(W) if neutral_dark(px[x, y])}
    inner = {p for p in dark if all((p[0] + dx, p[1] + dy) in dark for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)))}
    return inner, dark


def main():
    zf, out = zipfile.ZipFile(sys.argv[1]), sys.argv[2]
    frames = [int(v) for v in sys.argv[3].split(",")] if len(sys.argv) > 3 else range(72)
    os.makedirs(out, exist_ok=True)
    counts = {}
    for n in frames:
        im = Image.open(BytesIO(zf.read(f"{n}.png"))).convert("RGBA")
        inner, dark = allow_set(im)
        m = Image.new("RGBA", im.size, (0, 0, 0, 0))
        mp = m.load()
        for x, y in inner:
            mp[x, y] = (255, 255, 255, 255)
        m.save(f"{out}/{n}.png")
        counts[n] = (len(inner), len(dark))
    if len(sys.argv) > 3:
        print("允许 / 深色像素数：", counts)


if __name__ == "__main__":
    main()

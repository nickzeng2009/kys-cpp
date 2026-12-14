#!/usr/bin/python3
"""Snapback v5：只有蒙版内（头发芯 / 上衣芯）的像素会变，其余一律贴回原帧。
颜色以**原帧自身的明暗**为底（原画师的着色逐帧一致，动画不会忽明忽暗），Ideogram 出图在该处的明暗
（中值取样，剔除刀光类近白与背景；全 72 帧共用一组亮度基准）只占三成、用来叠加鳞纹一类的局部纹理；
最后量化成 5 档平涂 → 巨蟒绿色阶（头发更暗、上衣更亮）。
用法：snap5.py <fight002.zip> <画布目录> <出图目录> <蒙版目录> <输出目录> <帧,帧,...|all>   （纯标准库 + Pillow）
对齐：出图的前景覆盖罩与原帧 alpha 做相关，±3 像素内取最佳。"""
import json, os, sys, zipfile
from io import BytesIO
from PIL import Image
Z, S = 10, 576
VEST = [(0x0e, 0x4a, 0x08), (0x14, 0x58, 0x08), (0x1c, 0x68, 0x10), (0x28, 0x78, 0x18), (0x38, 0x88, 0x24)]    # 鳞绿：取自巨蟒 / 程靈素调色板里的绿（#145808 #1c6810 #287818）
# 最暗一档也要看得出是绿：原帧里背心的大面积、肩甲是纯黑，底色映射后落在最暗档——第一版最暗档是 #083808，主人看是「整个都是黑色」（2026-12-13）
HAIR = [(0x04, 0x1c, 0x0c), (0x06, 0x30, 0x0e), (0x0a, 0x48, 0x16), (0x10, 0x5c, 0x1a), (0x18, 0x70, 0x20)]    # 墨绿
ORIG_RANGE = {"vest": (12, 70), "hair": (12, 60)}    # 原帧两个区里黑（#0c0c0c）到最亮高光的亮度范围
W_IDEO = 0.3                                             # Ideogram 明暗的权重
VEST_FLOOR = 0.5                                          # 上衣底色映射的下限（0 = 纯黑映射到最暗档；主人看是「整个都是黑色」）
HAIR_ROWS = 0.26          # 人物上部这一比例以内算头发区


def frame_box(im):
    w, h = im.width * Z, im.height * Z
    return (S - w) // 2, S - h - 12, w, h


def luma(c):
    return (c[0] * 299 + c[1] * 587 + c[2] * 114) // 1000


def measure(n, zf, canvas_unused, ai, masks):
    orig = Image.open(BytesIO(zf.read(f"{n}.png"))).convert("RGBA")
    W, H = orig.size
    op = orig.load()
    mk = Image.open(f"{masks}/{n}.png").convert("RGBA").load()
    allow = [(x, y) for y in range(H) for x in range(W) if mk[x, y][3]]
    src = next((f"{ai}/{name}" for name in (f"f{n:02d}.png", f"f{n:02d}_k0.png") if os.path.exists(f"{ai}/{name}")), None)
    assert src, f"缺出图：帧 {n}"
    out = Image.open(src).convert("RGB")
    opx = out.load()
    bg = opx[2, 2]
    x0, y0, w, h = frame_box(orig)
    crop = out.crop((x0, y0, x0 + w, y0 + h))
    cpx = crop.load()
    cover = Image.new("L", crop.size, 0)
    cp = cpx; vp = cover.load()
    for y in range(h):
        for x in range(w):
            r, g, b = cp[x, y]
            if abs(r - bg[0]) + abs(g - bg[1]) + abs(b - bg[2]) > 90:
                vp[x, y] = 255
    cov = cover.resize((W, H), Image.BOX).load()
    solid = [(x, y) for y in range(H) for x in range(W) if op[x, y][3] > 0]
    best = None
    for dy in range(-3, 4):
        for dx in range(-3, 4):
            s = sum(cov[x - dx, y - dy] for x, y in solid if 0 <= x - dx < W and 0 <= y - dy < H)
            if best is None or s > best[0]:
                best = (s, dx, dy)
    _, dx, dy = best
    lum, fallback = {}, 0
    for x, y in allow:
        sx, sy = min(max(x - dx, 0), W - 1), min(max(y - dy, 0), H - 1)
        bx, by = sx * Z, sy * Z
        vals = sorted(luma(cpx[bx + i, by + j]) for i in range(0, Z, 2) for j in range(0, Z, 2)
                      if cov[sx, sy] >= 100 and luma(cpx[bx + i, by + j]) < 0xE0)
        if vals:
            lum[(x, y)] = vals[len(vals) // 2]
        else:
            lum[(x, y)] = luma(op[x, y]); fallback += 1
    ys = [p[1] for p in solid]
    cut = min(ys) + HAIR_ROWS * (max(ys) - min(ys) + 1)
    zone = {p: ("hair" if p[1] <= cut else "vest") for p in allow}
    return orig, zone, lum, (dx, dy), fallback


def main():
    zf, ai, masks, outdir = zipfile.ZipFile(sys.argv[1]), sys.argv[3], sys.argv[4], sys.argv[5]
    frames = [n for n in range(72) if os.path.exists(f"{masks}/{n}.png")] if sys.argv[6] == "all" else [int(v) for v in sys.argv[6].split(",")]
    os.makedirs(outdir, exist_ok=True)
    data = {n: measure(n, zf, None, ai, masks) for n in frames}
    # 全帧共用的亮度基准：每个区取全部像素的 5% / 95% 分位
    anchors = {}
    for z in ("hair", "vest"):
        vals = sorted(l for n in frames for p, l in data[n][2].items() if data[n][1][p] == z)
        anchors[z] = (vals[len(vals) * 5 // 100], vals[len(vals) * 95 // 100])
    report = {}
    for n in frames:
        orig, zone, lum, off, fallback = data[n]
        new = orig.copy(); np_ = new.load(); op = orig.load()
        for p, z in zone.items():
            lo, hi = anchors[z]
            ni = min(max((lum[p] - lo) / float(hi - lo), 0.0), 1.0)          # Ideogram 的明暗（全帧共用基准）
            a, b = ORIG_RANGE[z]
            base = min(max((luma(op[p]) - a) / float(b - a), 0.0), 1.0)      # 原帧自身的明暗
            if z == "vest":
                base = VEST_FLOOR + (1 - VEST_FLOOR) * base               # 上衣：原帧大面积是纯黑，底色抬半档——纯黑也落在看得出是绿的中档，高光落更亮的档
            t = (1 - W_IDEO) * base + W_IDEO * ni
            np_[p] = (HAIR if z == "hair" else VEST)[round(t * 4)] + (op[p][3],)
        new.save(f"{outdir}/{n}.png")
        report[n] = {"align": list(off), "hair_px": sum(1 for v in zone.values() if v == "hair"),
                     "vest_px": sum(1 for v in zone.values() if v == "vest"), "fallback": fallback}
    json.dump({"anchors": anchors, "frames": report}, open(f"{outdir}/meta.json", "w"), indent=1)
    print("亮度基准（5% / 95% 分位）：", anchors)
    print("对齐偏移：", sorted({tuple(m["align"]) for m in report.values()}), "| 退回原帧明暗的像素：", sum(m["fallback"] for m in report.values()))


if __name__ == "__main__":
    main()

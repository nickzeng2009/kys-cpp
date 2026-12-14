#!/usr/bin/python3
"""Ideogram 版整批收尾：72 帧蒙版 → Snapback 合成 → 独立核对 → 装进 pic_python 目录 → 出前后对照拼板。

用法：finalize_ideo.py <fight002.zip> <画布目录> <出图目录> <pic_python 目录>
独立核对（不依赖 snap3 自己的判断）：72 帧齐全；尺寸与原帧相同；alpha 逐像素相同；
蒙版外的像素颜色与原帧逐像素相同（手臂 / 裤子 / 描边 / 阴影 / 特效全部没动）；
蒙版内的像素全部变成了绿色且与原帧不同（上衣 / 头发确实改了色）。
"""
import json, os, shutil, subprocess, sys, zipfile
from io import BytesIO
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))            # 脚本所在目录（同目录的 mask.py / snap5.py）
WORK = os.environ.get("PYTHON_ART_DIR", "/tmp/ideo")          # 工作目录：蒙版、合成结果、拼板写在这下面
zf = zipfile.ZipFile(sys.argv[1])
canvas, ai, pic = sys.argv[2], sys.argv[3], sys.argv[4]
missing = [n for n in range(72) if not os.path.exists(f"{ai}/f{n:02d}.png")]
assert not missing, f"Ideogram 出图不全，缺 {missing}"
shutil.rmtree(f"{WORK}/masks", ignore_errors=True)
shutil.rmtree(f"{WORK}/final", ignore_errors=True)
subprocess.run([sys.executable, "-E", f"{HERE}/mask.py", sys.argv[1], f"{WORK}/masks"], check=True)
subprocess.run([sys.executable, "-E", f"{HERE}/snap5.py", sys.argv[1], canvas, ai, f"{WORK}/masks", f"{WORK}/final",
                ",".join(str(n) for n in range(72))], check=True, stdout=subprocess.DEVNULL)
bad, kept, changed, hair, vest, fallback = [], 0, 0, 0, 0, 0
for n in range(72):
    a = Image.open(BytesIO(zf.read(f"{n}.png"))).convert("RGBA")
    b = Image.open(f"{HERE}/final/{n}.png").convert("RGBA")
    mk = Image.open(f"{HERE}/masks/{n}.png").convert("RGBA")
    if a.size != b.size or mk.size != a.size:
        bad.append((n, "size")); continue
    pa, pb, pm = a.load(), b.load(), mk.load()
    for y in range(a.height):
        for x in range(a.width):
            ra, ga, ba_, al = pa[x, y]
            rb, gb, bb, bl = pb[x, y]
            if al != bl:
                bad.append((n, "alpha", x, y)); break
            if al == 0:
                continue
            if pm[x, y][3]:
                if not (gb > rb + 8 and gb > bb + 8): bad.append((n, "蒙版内不是绿色", x, y)); break
                if (ra, ga, ba_) == (rb, gb, bb): bad.append((n, "蒙版内颜色没变", x, y)); break
                changed += 1
            else:
                if (ra, ga, ba_) != (rb, gb, bb): bad.append((n, "蒙版外被改动", x, y)); break
                kept += 1
        if bad and bad[-1][0] == n:
            break
assert not bad, f"核对失败 {bad[:3]}"
meta = json.load(open(f"{HERE}/final/meta.json"))["frames"]
hair = sum(m["hair_px"] for m in meta.values()); vest = sum(m["vest_px"] for m in meta.values())
fallback = sum(m["fallback"] for m in meta.values())
colors = set()
for n in range(72):
    colors |= {p[:3] for p in Image.open(f"{HERE}/final/{n}.png").convert("RGBA").getdata() if p[3] > 0}
os.makedirs(f"{pic}/fight", exist_ok=True)
for n in range(72):
    shutil.copy2(f"{HERE}/final/{n}.png", f"{pic}/fight/{n}.png")
print(f"独立核对通过：72 帧齐全、尺寸一致、alpha 逐像素一致；蒙版外 {kept} 个像素与原帧相同；蒙版内 {changed} 个像素变成了绿色（头发 {hair} / 上衣 {vest}）；"
      f"对齐偏移 {sorted({tuple(m['align']) for m in meta.values()})}；退回原帧明暗的像素 {fallback}；全包颜色数 {len(colors)}")
# 前后对照拼板：每张 18 帧（上原版、下人形），共 4 张
Z = 6
CW, CH, COLS = 38 * Z, 64 * Z, 9
for page in range(4):
    sheet = Image.new("RGB", (CW * COLS, CH * 4), (60, 70, 60)); dr = ImageDraw.Draw(sheet)
    for k, n in enumerate(range(page * 18, page * 18 + 18)):
        cx, cy = (k % COLS) * CW, (k // COLS) * CH * 2
        for j, im in enumerate((Image.open(BytesIO(zf.read(f"{n}.png"))).convert("RGBA"), Image.open(f"{HERE}/final/{n}.png").convert("RGBA"))):
            big = im.resize((im.width * Z, im.height * Z), Image.NEAREST)
            sheet.paste(big, (cx + (CW - big.width) // 2, cy + j * CH + CH - 14 - big.height), big)
        dr.text((cx + 2, cy + CH - 13), str(n), fill=(255, 255, 0))
    sheet.save(f"{HERE}/final_sheet_{page}.png")
print("拼板", [f"{HERE}/final_sheet_{p}.png" for p in range(4)])

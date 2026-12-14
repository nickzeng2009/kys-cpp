#!/usr/bin/python3
"""fight002 的 72 帧逐张送 Ideogram 改色（576 画布，count=1），逐帧质检，不合格换种子重试。
用法：batch_ideo.py <画布目录>   输出 /tmp/ideo/out/f{帧:02d}.png（已存在的跳过，可断点续跑）
画布目录里是 batch.py 生成的 f{帧:02d}.png（原帧最近邻放大 10 倍、贴 576×576 白底）。"""
import json, os, subprocess, sys, time
from PIL import Image
D = os.environ.get("PYTHON_ART_DIR", "/tmp/ideo")    # 工作目录：out/ masks/ final/ 都在这下面
S = 576
canvas_dir = sys.argv[1]

def bbox(im, tol=60):
    px = im.load(); xs = []; ys = []
    for y in range(0, S, 2):
        for x in range(0, S, 2):
            r, g, b = px[x, y]
            if abs(r - 255) + abs(g - 255) + abs(b - 255) > tol: xs.append(x); ys.append(y)
    return (min(xs), min(ys), max(xs), max(ys)) if xs else None

report = {}
t_all = time.time()
for n in range(72):
    out = f"{D}/out/f{n:02d}.png"
    if os.path.exists(out):
        continue
    src = f"{canvas_dir}/f{n:02d}.png"
    want = bbox(Image.open(src).convert("RGB"))
    ok = None
    for attempt in range(3):
        seed = str(20261212 + attempt)
        subprocess.run([sys.executable, "-E", f"{D}/edit_ideo.py", src, f"{D}/out/try", "1", seed, "12", str(S)],
                       cwd=D, check=True, stdout=subprocess.DEVNULL)
        res = Image.open(f"{D}/out/try_k0.png").convert("RGB"); res.load()
        got = bbox(res)
        corner = res.getpixel((2, 2))
        white_bg = abs(corner[0] - 255) + abs(corner[1] - 255) + abs(corner[2] - 255) < 30
        near = got is not None and all(abs(a - b) <= 30 for a, b in zip(got, want))
        if white_bg and near:
            ok = {"seed": seed, "bbox_in": want, "bbox_out": got}
            break
        print(f"  f{n:02d} attempt {attempt}: bg={corner} bbox={got} want={want} → 重试", flush=True)
    os.replace(f"{D}/out/try_k0.png", out)
    if ok is None:
        ok = {"seed": seed, "bbox_in": want, "bbox_out": got, "warn": "三次都没过质检，先留着人工看"}
    report[n] = ok
    done = len([f for f in os.listdir(f"{D}/out") if f.startswith("f") and f.endswith(".png")])
    print(f"f{n:02d} ok seed={ok['seed']} bbox {want} → {ok['bbox_out']} | 已完成 {done}/72 | 用时 {int(time.time() - t_all) // 60} 分"
          + (" ⚠ " + ok["warn"] if "warn" in ok else ""), flush=True)
json.dump(report, open(f"{D}/out/report.json", "w"), indent=1)
print(f"batch done: {len(report)} frames this run, {int(time.time() - t_all) // 60} min")

#!/usr/bin/python3
"""调本机 SenseNova GUI 的 /api/edit，用 Ideogram 4.6（本地 MLX）给一张画布改色，取回 count 张结果。
用法：edit_ideo.py <输入png> <输出前缀> <count> [seed] [steps] [边长]   提示词读同目录 prompt.txt"""
import json, os, sys, time, urllib.request, uuid
from io import BytesIO
from PIL import Image
GUI = "http://127.0.0.1:7862"
src, prefix, count = sys.argv[1], sys.argv[2], int(sys.argv[3])
seed = sys.argv[4] if len(sys.argv) > 4 else "20261212"
steps = sys.argv[5] if len(sys.argv) > 5 else "12"
side = sys.argv[6] if len(sys.argv) > 6 else "576"
PROMPT = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "prompt.txt"), encoding="utf-8").read().strip()

def hist():
    h = json.load(urllib.request.urlopen(f"{GUI}/api/history", timeout=10))
    return h if isinstance(h, list) else h.get("items", h.get("history", []))

def status():
    return json.load(urllib.request.urlopen(f"{GUI}/api/status", timeout=10))

def get(url):
    return urllib.request.urlopen(url, timeout=60).read()

before = {it.get("file") for it in hist()[:count + 2]}
err0 = status().get("error") or ""
b = uuid.uuid4().hex
body = bytearray()
for k, v in {"prompt": PROMPT, "count": str(count), "steps": steps, "cfg": "1.0", "imgcfg": "1.0", "seed": seed, "w": side, "h": side, "model": "ideogram"}.items():
    body += f"--{b}\r\nContent-Disposition: form-data; name=\"{k}\"\r\n\r\n{v}\r\n".encode()
body += (f"--{b}\r\nContent-Disposition: form-data; name=\"images\"; filename=\"{os.path.basename(src)}\"\r\nContent-Type: image/png\r\n\r\n").encode()
body += open(src, "rb").read() + b"\r\n" + f"--{b}--\r\n".encode()
t0 = time.time()
get(urllib.request.Request(f"{GUI}/api/edit", data=bytes(body), headers={"Content-Type": f"multipart/form-data; boundary={b}"}))
while True:
    s = status()
    if s.get("error") and s["error"] != err0:
        print("ERROR:", s["error"]); sys.exit(1)
    fresh = [it for it in hist()[:count + 2] if it.get("file") not in before]
    if not s.get("running") and not s.get("queued") and len(fresh) >= count:
        break
    time.sleep(3)
for k, it in enumerate(fresh[:count]):
    out = f"{prefix}_k{k}.png"
    for t in range(20):
        try:
            blob = get(f"{GUI}/gallery/{it['file']}")
            im = Image.open(BytesIO(blob)); im.load()
            open(out, "wb").write(blob)
            break
        except Exception:
            if t == 19: raise
            time.sleep(1.5)
    print(" saved", out, f"{it.get('w')}x{it.get('h')}", f"{it.get('secs')}s", "model", it.get("model"), flush=True)
print(f"done in {time.time() - t0:.0f}s")

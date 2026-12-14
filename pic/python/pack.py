#!/usr/bin/env python3
"""巨蟒化形（2026-12-12）的人形成品：fight998.zip（72 帧）与占位头像 998。

用法：python3 -I pic/python/pack.py [--game <游戏目录>] [--dry-run]
  默认游戏目录 resources/game/（仓库内 4in1 解压副本）；--dry-run 只校验不写。
做的事：
  resource/fight/fight998.zip ← fight/0-71.png + index/（index.txt / index.ka / fightframe.txt，取自 fight002.zip）
  resource/head/998.png      ← head/998.png（占位：程靈素头像的调色版，正式头像另做）
来源：fight002（程靈素）逐帧经 SenseNova 图生图改色，轮廓 / 黑色描边 / 头发 / 棋盘格阴影沿用原帧，只换取色。
注意：资源包 *.zip 受 .gitignore 忽略，本仓库只发布散图与 index；目标已存在且内容不同时先备份到
      resource/backup_before_python_pack/。 iOS 打包资源不在本脚本范围内（冻结期不动）。
"""
import os, shutil, struct, sys, zipfile

HERE = os.path.dirname(os.path.abspath(__file__))


def png_size(blob):
    """PNG IHDR 里的宽高（纯标准库）；不是 PNG 返回 (0, 0)。"""
    return struct.unpack(">II", blob[16:24]) if blob[:8] == b"\x89PNG\r\n\x1a\n" else (0, 0)
game = sys.argv[sys.argv.index("--game") + 1] if "--game" in sys.argv else os.path.join(HERE, "..", "..", "resources", "game")
DRY = "--dry-run" in sys.argv
RES = os.path.join(game, "resource")
FIGHT = os.path.join(RES, "fight", "fight998.zip")
HEAD = os.path.join(RES, "head", "998.png")
BAK = os.path.join(RES, "backup_before_python_pack")
FRAMES = list(range(72))
EXTRA = ("index.txt", "index.ka", "fightframe.txt")


def build():
    """按包内条目名返回 {名字: 字节}。"""
    data = {f"{n}.png": open(os.path.join(HERE, "fight", f"{n}.png"), "rb").read() for n in FRAMES}
    for name in EXTRA:
        data[name] = open(os.path.join(HERE, "index", name), "rb").read()
    return data


def zip_bytes(data):
    import io
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w", zipfile.ZIP_DEFLATED) as z:
        for n in FRAMES:
            z.write(os.path.join(HERE, "fight", f"{n}.png"), f"{n}.png")
        for name in EXTRA:
            z.writestr(name, data[name])
    return buf.getvalue()


def same_zip(path, data):
    try:
        with zipfile.ZipFile(path) as z:
            return z.testzip() is None and sorted(z.namelist()) == sorted(data) and all(z.read(n) == data[n] for n in data)
    except (OSError, zipfile.BadZipFile):
        return False


def main():
    missing = [n for n in FRAMES if not os.path.exists(os.path.join(HERE, "fight", f"{n}.png"))]
    missing += [f"index/{n}" for n in EXTRA if not os.path.exists(os.path.join(HERE, "index", n))]
    missing += [n for n in ("head/998.png",) if not os.path.exists(os.path.join(HERE, n))]
    assert not missing, f"缺文件 {missing[:5]}"
    data = build()
    head = open(os.path.join(HERE, "head", "998.png"), "rb").read()
    with zipfile.ZipFile(os.path.join(RES, "fight", "fight002.zip")) as z2:    # 尺寸必须与原帧一致（沿用原帧轮廓，锚点才对得上）
        for n in FRAMES:
            a, b = png_size(z2.read(f"{n}.png")), png_size(data[f"{n}.png"])
            assert a == b and a != (0, 0), f"帧 {n} 尺寸 {b} != fight002 的 {a}"
    print(f"fight998: {len(FRAMES)} 帧 + {len(EXTRA)} 个配置；head/998.png {len(head)} 字节 → {FIGHT}")
    if DRY:
        print("[dry] 未写")
        return
    os.makedirs(os.path.dirname(FIGHT), exist_ok=True)
    os.makedirs(os.path.dirname(HEAD), exist_ok=True)
    if os.path.exists(FIGHT) and not same_zip(FIGHT, data):
        os.makedirs(BAK, exist_ok=True)
        bak = os.path.join(BAK, "fight998.zip")
        if not os.path.exists(bak):
            shutil.copy2(FIGHT, bak)
    if os.path.exists(HEAD) and open(HEAD, "rb").read() != head:
        os.makedirs(BAK, exist_ok=True)
        bak = os.path.join(BAK, "998.png")
        if not os.path.exists(bak):
            shutil.copy2(HEAD, bak)
    with open(FIGHT + ".new", "wb") as f:
        f.write(zip_bytes(data))
    os.replace(FIGHT + ".new", FIGHT)
    with open(HEAD + ".new", "wb") as f:
        f.write(head)
    os.replace(HEAD + ".new", HEAD)
    # 写后读回：包内每一条 == 散图 / index，头像逐字节一致
    with zipfile.ZipFile(FIGHT) as z:
        assert z.testzip() is None
        assert sorted(z.namelist()) == sorted(data)
        for n in data:
            assert z.read(n) == data[n], n
    assert open(HEAD, "rb").read() == head
    print("写入并读回核对 OK")


if __name__ == "__main__":
    main()

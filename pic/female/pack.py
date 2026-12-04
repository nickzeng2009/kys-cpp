#!/usr/bin/env python3
"""把本目录的女主成品图打包进游戏资源包（散图 → zip），并校验。

用法：python3 -I pic/female/pack.py [--game <资源目录>] [--dry-run]
  默认资源目录 resources/game/（仓库内 4in1 解压副本）；--dry-run 只校验不写。
做的事：
  mmap.zip 3501-3552 / smap.zip 3501-3528 与 4987-5982 / fight999.zip 0-235 ← 对应 png
  三个包的 index.txt ← index/ 目录（已含扩画布后的锚点；fight999 另带 index/fightframe.txt）
  原有非目标条目逐字节不变；写前备份到 <资源目录>/resource/backup_before_female_pack/
注意：资源包 *.zip 本身受 .gitignore 忽略，本仓库只发布散图与 index。
"""
import os, shutil, sys, zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
game = sys.argv[sys.argv.index("--game") + 1] if "--game" in sys.argv else os.path.join(HERE, "..", "..", "resources", "game")
DRY = "--dry-run" in sys.argv
RES = os.path.join(game, "resource")
BAK = os.path.join(RES, "backup_before_female_pack")
PLAN = {   # zip 路径: [(包内帧号, 散图路径)], index 来源
    "mmap.zip": ([(f, f"mmap/{f}.png") for f in range(3501, 3553)], "index/mmap.txt"),
    "smap.zip": ([(f, f"smap/{f}.png") for f in range(3501, 3529)] + [(f, f"story/{f}.png") for f in range(4987, 5983) if os.path.exists(os.path.join(HERE, f"story/{f}.png"))], "index/smap.txt"),
    "fight/fight999.zip": ([(f, f"fight/{f}.png") for f in range(0, 236)], "index/fight999.txt"),
}

def repack(rel, entries, index_src, extra):
    path = os.path.join(RES, rel)
    missing = [p for _, p in entries if not os.path.exists(os.path.join(HERE, p))]
    assert not missing, f"缺散图 {missing[:3]}"
    new_index = open(os.path.join(HERE, index_src), "rb").read()
    if os.path.exists(path):
        with zipfile.ZipFile(path) as z:
            infos = z.infolist(); data = {i.filename: z.read(i.filename) for i in infos}
    else:
        assert rel.endswith("fight999.zip"), f"{path} 不存在"
        infos, data = [], {}
    frames = {str(n) for n, _ in entries}
    changed = [i.filename for i in infos if i.filename in frames or i.filename == "index.txt"]
    print(f"[{rel}] 目标 {len(entries)} 张，index {'更新' if 'index.txt' in data else '新建'}，{len(infos)} 原有条目保留")
    if DRY: return
    if infos:
        os.makedirs(BAK, exist_ok=True)
        bak = os.path.join(BAK, os.path.basename(rel))
        if not os.path.exists(bak): shutil.copy(path, bak)
    with zipfile.ZipFile(path + ".new", "w", zipfile.ZIP_DEFLATED) as zout:
        for i in infos:
            n = i.filename
            if n in frames: zout.writestr(i, open(os.path.join(HERE, dict((str(a), b) for a, b in entries)[n]), "rb").read())
            elif n == "index.txt": zout.writestr(i, new_index)
            else: zout.writestr(i, data[n])
        have = set(data)
        for n, p in entries:
            if f"{n}.png" not in have: zout.write(os.path.join(HERE, p), f"{n}.png")    # 已有条目在上面按原序替换，只追加缺的
        if "index.txt" not in have: zout.writestr("index.txt", new_index)
        for name, src in extra:
            if name not in have: zout.write(os.path.join(HERE, src), name)
    os.replace(path + ".new", path)
    # 校验：目标条目==散图，index==index/，非目标逐字节不变
    with zipfile.ZipFile(path) as z:
        assert z.testzip() is None
        for n, p in entries: assert z.read(f"{n}.png") == open(os.path.join(HERE, p), "rb").read(), n
        assert z.read("index.txt") == new_index
        for i in infos:
            if i.filename not in frames and i.filename != "index.txt": assert z.read(i.filename) == data[i.filename], i.filename
    print(f"[{rel}] 写入并校验通过")

if __name__ == "__main__":
    assert os.path.isdir(RES), f"资源目录不存在：{RES}（用 --game 指定）"
    repack("mmap.zip", *PLAN["mmap.zip"], extra=[])
    repack("smap.zip", *PLAN["smap.zip"], extra=[])
    repack("fight/fight999.zip", *PLAN["fight/fight999.zip"], extra=[("fightframe.txt", "index/fightframe.txt")])
    print("模式:", "DRY-RUN" if DRY else "WRITE")

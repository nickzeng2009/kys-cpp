#!/usr/bin/env python3
"""ccjh 剧情脚本的发布目录同步（开发者用）：把游戏目录里「我们新增或改过」的脚本收进 script/event-cifa/。

判定一个脚本是否收进（按顺序）：
  1. 已被 git 跟踪（resources/game/script/event-cifa/ 下）→ 不收。它已在仓库里，install.py 会直接从那里装
  2. 哈希在 original.sha256（原版基线）→ 不收。它是上游资源包自带、从未动过的原版脚本
  3. 其余 → 收进本目录。本目录里已过时的副本（游戏目录里没有了，或已被恢复成原版）会被移除
基线不靠修改时间做日常判断；只在 --rebuild-baseline 时用修改时间（早于 2026-11-01 且未被 git 跟踪）重建一次，
并对基线脚本做交叉校验：内容里出现扩展 API 的不进基线并单独列出。

用法（在仓库根目录运行，游戏目录默认本机的 resources/game）：
  python3 script/sync.py                      同步
  python3 script/sync.py --check              只报告差异，不写任何文件
  python3 script/sync.py --rebuild-baseline    重建原版基线 original.sha256
  任一命令都可加 --game <游戏目录>
"""
import hashlib
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PUB = ROOT / "script" / "event-cifa"
BASE = ROOT / "script" / "original.sha256"
TRACKED_DIR = ROOT / "resources/game/script/event-cifa"
BASELINE_BEFORE = time.mktime((2026, 11, 1, 0, 0, 0, 0, 0, -1))
# 只在我们的扩展脚本里出现的 API / 注释特征：原版脚本命中说明基线混进了改过的文件
OURS_MARKERS = ("callevent(", "getsect(", "setsect(", "getrole(0", "addcontribution(", "inteam(", "leaveteam(",
                "trybattlescale(", "learnsectmagic(", "getevent(", "2026-1", "teammate", "CheckRoleSexual(0")


def sha256_file(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def tracked_names():
    """仓库里已跟踪的脚本文件名；不在 git 仓库内时返回 None。"""
    try:
        out = subprocess.run(["git", "ls-files", "resources/game/script/event-cifa"], cwd=ROOT,
                             capture_output=True, text=True, check=True).stdout
    except (OSError, subprocess.CalledProcessError):
        return None
    return {Path(line).name for line in out.splitlines() if line}


def load_baseline():
    if not BASE.exists():
        raise SystemExit(f"[FATAL] 找不到原版基线 {BASE}，先运行 --rebuild-baseline")
    base = {}
    for line in BASE.read_text(encoding="utf-8").splitlines():
        if line.strip():
            digest, name = line.split(None, 1)
            base[name.strip()] = digest
    return base


def rebuild_baseline(game, tracked):
    base, suspicious = {}, []
    for p in sorted(game.glob("*.cifa")):
        if p.name in (tracked or set()) or p.stat().st_mtime >= BASELINE_BEFORE:
            continue
        text = p.read_text(encoding="utf-8", errors="replace")
        if any(m in text for m in OURS_MARKERS):
            suspicious.append(p.name)
            continue
        base[p.name] = sha256_file(p)
    BASE.write_text("".join(f"{d}  {n}\n" for n, d in sorted(base.items(), key=lambda kv: int(kv[0].split(".")[0]))), encoding="utf-8")
    print(f"原版基线已重建：{len(base)} 个脚本（修改时间早于 2026-11-01、未被 git 跟踪、内容不含扩展 API）→ {BASE}")
    if suspicious:
        print("以下脚本修改时间是原版日期但内容含扩展特征，未进基线（请人工确认）：", " ".join(suspicious))
    return base


def sync(game, base, tracked, check):
    tracked = tracked or set()
    files = sorted(game.glob("*.cifa"))
    keep, to_add, to_update = {}, [], []
    original = 0
    for p in files:
        if p.name in tracked:
            continue
        digest = sha256_file(p)
        if base.get(p.name) == digest:
            original += 1
            continue
        keep[p.name] = digest
        cur = PUB / p.name
        if not cur.exists():
            to_add.append(p.name)
        elif sha256_file(cur) != digest:
            to_update.append(p.name)
    stale = sorted(p.name for p in PUB.glob("*.cifa") if p.name not in keep) if PUB.exists() else []
    print(f"游戏目录 {len(files)} 个脚本：原版未动 {original}，已随仓库入库 {sum(p.name in tracked for p in files)}，"
          f"应进发布目录 {len(keep)}（新增 {len(to_add)}，内容更新 {len(to_update)}），发布目录里过时 {len(stale)}")
    for name in to_add + to_update + stale:
        print("  ", "新增" if name in to_add else "更新" if name in to_update else "移除", name)
    if check:
        print("[check] 未写任何文件" if (to_add or to_update or stale) else "[check] 发布目录已是最新")
        return 0 if not (to_add or to_update or stale) else 1
    PUB.mkdir(parents=True, exist_ok=True)
    for name in to_add + to_update:
        (PUB / name).write_bytes((game / name).read_bytes())
        assert sha256_file(PUB / name) == keep[name], f"写入后校验失败：{name}"
    for name in stale:
        (PUB / name).unlink()
    # 写后复核：发布目录应恰等于应收录集合，且逐个与游戏目录一致
    got = {p.name for p in PUB.glob("*.cifa")}
    assert got == set(keep), f"写后集合不符：多 {sorted(got - set(keep))[:3]} 少 {sorted(set(keep) - got)[:3]}"
    bad = [n for n in keep if sha256_file(PUB / n) != keep[n]]
    assert not bad, f"写后与游戏目录不一致：{bad[:3]}"
    print(f"已同步：发布目录 {len(got)} 个脚本，逐个与游戏目录一致")
    return 0


def main():
    args = sys.argv[1:]
    game = TRACKED_DIR
    if "--game" in args:
        game = Path(args[args.index("--game") + 1]).resolve()
    if not game.is_dir():
        raise SystemExit(f"[FATAL] 游戏脚本目录不存在：{game}")
    tracked = tracked_names()
    if tracked is None:
        print("[提示] 当前不在 git 仓库内：无法识别已跟踪脚本，发布会把本机目录下全部脚本当作未入库处理")
    if "--rebuild-baseline" in args:
        rebuild_baseline(game, tracked)
    base = load_baseline()
    sys.exit(sync(game, base, tracked, "--check" in args))


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""把 ccjh 扩展的剧情脚本装进游戏目录（使用者用）。

来源：
  ① script/event-cifa/ 下全部脚本——新增或改过、没有随资源目录入库的那批
  ② 仓库 resources/game/script/event-cifa/ 下随仓库发布的脚本——在 git 仓库内按 git ls-files 取；否则取该目录下全部 .cifa
目标：<游戏目录>/script/event-cifa/。内容不同的已有文件先备份到 <游戏目录>/script/event-cifa_backup_<时间>/，再覆盖；
     每个写入的文件都读回校验。幂等：重复运行只会显示「相同，跳过」。
只动 <游戏目录>/script/event-cifa/ 下的 .cifa 文件和大地图投放清单 <游戏目录>/script/mainmap-npc.txt，不碰其它任何东西。

用法：
  python3 script/install.py <游戏目录>            安装（是具体游戏目录本身，不是上一级打包目录）
  python3 script/install.py <游戏目录> --dry-run  只报告将要新增 / 覆盖 / 跳过多少，不写任何文件
  python3 script/install.py --self-test [<游戏目录>]  在临时目录模拟「只有原版脚本」的使用者环境，端到端自检；不碰真实游戏目录。
                                                  原版脚本取自该游戏目录（默认本机的 resources/game）；仓库里没有原版脚本，纯净克隆后请指定一份
"""
import hashlib
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PUB = ROOT / "script" / "event-cifa"
LIST_SRC = ROOT / "script" / "mainmap-npc.txt"          # 大地图投放清单（人物 / 明雷），与 event-cifa 同级
LIST_NAME = LIST_SRC.name
REPO_DIR = ROOT / "resources/game/script/event-cifa"


def sha256_file(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def repo_sources():
    """来源 ②：{文件名: 路径}。优先 git ls-files（只取随仓库发布的），不在仓库内时退化为目录下全部。"""
    files = {}
    try:
        out = subprocess.run(["git", "ls-files", "resources/game/script/event-cifa"], cwd=ROOT,
                             capture_output=True, text=True, check=True).stdout
        for line in out.splitlines():
            if line.strip():
                p = ROOT / line.strip()
                if p.is_file():
                    files[p.name] = p
    except (OSError, subprocess.CalledProcessError):
        for p in REPO_DIR.glob("*.cifa"):
            files[p.name] = p
    return files


def collect():
    """-> ({文件名: 来源路径}, 冲突名单)。同一文件名两个来源都有时以来源 ① 为准。"""
    sources, clash = {}, []
    for name, p in sorted(repo_sources().items()):
        sources[name] = p
    for p in sorted(PUB.glob("*.cifa")):
        if p.name in sources:
            clash.append(p.name)
        sources[p.name] = p
    return sources, clash


def install_list(game, dry_run):
    """大地图投放清单 → <游戏目录>/script/mainmap-npc.txt。相同跳过；内容不同先备份再覆盖；读回校验。"""
    dst = game / "script" / LIST_NAME
    if dst.exists() and sha256_file(dst) == sha256_file(LIST_SRC):
        print(f"大地图清单 {LIST_NAME}：相同，跳过")
        return
    existed = dst.exists()
    if dry_run:
        print(f"   将{'覆盖（先备份）' if existed else '新增'}: script/{LIST_NAME}")
        return
    if existed:
        shutil.copy2(dst, game / "script" / f"{LIST_NAME}.bak_{time.strftime('%Y%m%d_%H%M%S')}")
    shutil.copy2(LIST_SRC, dst)
    assert sha256_file(dst) == sha256_file(LIST_SRC), f"写入后校验失败：{LIST_NAME}"
    print(f"大地图清单 {LIST_NAME}：已{'覆盖（旧版已备份）' if existed else '写入'}并读回校验")


def install(game, dry_run):
    script_dir = game / "script"
    if not script_dir.is_dir():
        raise SystemExit(f"[FATAL] {game / 'script'} 不存在——请传入具体的游戏资源目录本身（里面有 script、resource、font 等），不是上一级打包目录")
    sources, clash = collect()
    if clash:
        print(f"[提示] 以下脚本两处都有，以 {PUB} 为准：{' '.join(clash)}")
    target = script_dir / "event-cifa"
    new, same, overwrite = [], [], []
    for name, src in sources.items():
        dst = target / name
        if not dst.exists():
            new.append(name)
        elif sha256_file(dst) == sha256_file(src):
            same.append(name)
        else:
            overwrite.append(name)
    print(f"来源 {len(sources)} 个脚本（发布目录 {sum(1 for n in sources if sources[n].parent == PUB)}，"
          f"随仓库 {len(sources) - sum(1 for n in sources if sources[n].parent == PUB)}）→ {target}")
    print(f"新增 {len(new)}，覆盖 {len(overwrite)}，相同跳过 {len(same)}")
    if dry_run:
        for name in overwrite[:20]:
            print("   将覆盖（先备份）:", name)
        if LIST_SRC.exists():
            install_list(game, True)
        print("[dry-run] 未写任何文件")
        return 0
    target.mkdir(parents=True, exist_ok=True)
    backup = None
    if overwrite:
        backup = script_dir / f"event-cifa_backup_{time.strftime('%Y%m%d_%H%M%S')}"
        backup.mkdir()
        for name in overwrite:
            shutil.copy2(target / name, backup / name)
    for name in new + overwrite:
        shutil.copy2(sources[name], target / name)
        assert sha256_file(target / name) == sha256_file(sources[name]), f"写入后校验失败：{name}"
    print(f"完成：写入 {len(new) + len(overwrite)} 个文件并逐个读回校验" + (f"；被覆盖的旧文件已备份到 {backup}" if backup else ""))
    if LIST_SRC.exists():
        install_list(game, False)
    print("剧情脚本每次触发时从磁盘读取，无需重启游戏；新人物与新剧情要新开档才会出现（旧存档里没有这些数据）。")
    return 0


def self_test(game):
    """模拟使用者环境：临时游戏目录里只放「原版脚本」，安装后应恰为「原版 + 全部发布脚本」；
    重复运行应全部跳过；旧版文件应先备份再覆盖。原版脚本取自 game（一份含原版资源的游戏目录）。"""
    if not PUB.exists():
        raise SystemExit("[FATAL] 发布目录不存在，先运行 script/sync.py")
    src_dir = game / "script" / "event-cifa"
    baseline = {}
    for line in (ROOT / "script/original.sha256").read_text(encoding="utf-8").splitlines():
        if line.strip():
            digest, name = line.split(None, 1)
            baseline[name.strip()] = digest
    results = []

    def check(name, ok):
        results.append(bool(ok))
        print(("PASS " if ok else "FAIL ") + name)

    original = [p for p in src_dir.glob("*.cifa") if baseline.get(p.name) == sha256_file(p)]
    if not original:
        raise SystemExit(f"[FATAL] {src_dir} 里没有命中原版基线的脚本——自检需要一份带原版资源的游戏目录："
                         "python3 script/install.py --self-test <游戏目录>")
    print(f"测试素材：{src_dir} 里命中原版基线的脚本 {len(original)} 个")
    with tempfile.TemporaryDirectory() as td:
        fake = Path(td) / "game"
        (fake / "script/event-cifa").mkdir(parents=True)
        (fake / "resource").mkdir()
        for p in original:
            shutil.copy2(p, fake / "script/event-cifa" / p.name)
        check("测试环境：只放入原版脚本", len(list((fake / "script/event-cifa").glob("*.cifa"))) == len(original))
        print("  （以下为安装过程的正常输出）")
        rc = install(fake, False)
        check("安装返回 0", rc == 0)
        sources, _ = collect()
        expect = {p.name: sha256_file(p) for p in original}
        expect.update({n: sha256_file(p) for n, p in sources.items()})
        got = {p.name: sha256_file(p) for p in (fake / "script/event-cifa").glob("*.cifa")}
        check(f"安装后 = 原版 {len(original)} + 发布 {len(sources)}，脚本集合相同", set(got) == set(expect))
        check("安装后逐个文件内容一致", got == expect)
        check("大地图清单已安装且内容一致",
              (fake / "script" / LIST_NAME).is_file() and sha256_file(fake / "script" / LIST_NAME) == sha256_file(LIST_SRC))
        print("  （重复安装）")
        rc = install(fake, False)
        check("重复安装返回 0", rc == 0)
        check("重复安装不产生备份目录", not list((fake / "script").glob("event-cifa_backup_*")))
        check("重复安装时大地图清单不产生备份", not list((fake / "script").glob(f"{LIST_NAME}.bak_*")))
        (fake / "script" / LIST_NAME).write_text("# 过时的旧版本\n", encoding="utf-8")
        (fake / "script/event-cifa/512.cifa").write_text("// 过时的旧版本\n", encoding="utf-8")
        print("  （存在旧版本时安装）")
        install(fake, False)
        bak = list((fake / "script").glob("event-cifa_backup_*"))
        check("旧版本先备份再覆盖", len(bak) == 1 and (bak[0] / "512.cifa").read_text(encoding="utf-8") == "// 过时的旧版本\n"
              and sha256_file(fake / "script/event-cifa/512.cifa") == expect["512.cifa"])
        list_bak = list((fake / "script").glob(f"{LIST_NAME}.bak_*"))
        check("大地图清单旧版本先备份再覆盖",
              len(list_bak) == 1 and list_bak[0].read_text(encoding="utf-8") == "# 过时的旧版本\n"
              and sha256_file(fake / "script" / LIST_NAME) == sha256_file(LIST_SRC))
    failed = results.count(False)
    print(f"自检 {len(results) - failed}/{len(results)} 通过" + ("" if not failed else "；有失败"))
    return 1 if failed else 0


def main():
    args = sys.argv[1:]
    if "--self-test" in args:
        rest = [a for a in args if a != "--self-test"]
        game = Path(rest[0]).expanduser().resolve() if rest else REPO_DIR.parent.parent
        if not (game / "script/event-cifa").is_dir():
            raise SystemExit("[FATAL] 自检需要一份含原版脚本的游戏目录：python3 script/install.py --self-test <游戏目录>")
        sys.exit(self_test(game))
    if not args or args[0].startswith("--"):
        raise SystemExit(__doc__)
    game = Path(args[0]).expanduser().resolve()
    if not game.is_dir():
        raise SystemExit(f"[FATAL] 目录不存在：{game}")
    sys.exit(install(game, "--dry-run" in args))


if __name__ == "__main__":
    main()

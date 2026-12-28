from pathlib import Path

cwd = Path.cwd()

if cwd.name == "ryu-lang":
    modules_dir = cwd / "import" / "modules"
    if modules_dir.is_dir():
        dirs = sorted(p.name for p in modules_dir.iterdir() if p.is_dir())
        for name in dirs:
            print(name)
    else:
        print(f"ディレクトリが見つかりません: {modules_dir}")
else:
    print(f"カレンドディレクトリが ryu-lang ではありません: {cwd.name}")

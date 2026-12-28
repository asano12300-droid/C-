from pathlib import Path
import re

root = Path(".")
MODULES_DIR = root / "import/modules"
out = root / "build/embedded_assets.hpp"


def collect_modules(modules_dir: Path = MODULES_DIR) -> list[tuple[str, Path]]:
    """import/modules/<name>/<name>.hpp を自動収集する。"""
    modules: list[tuple[str, Path]] = []
    if not modules_dir.exists():
        return modules

    for mod_dir in sorted(p for p in modules_dir.iterdir() if p.is_dir()):
        hpp = mod_dir / f"{mod_dir.name}.hpp"
        if hpp.is_file():
            modules.append((mod_dir.name, hpp))
    return modules


def to_c_bytes(data: bytes, per_line: int = 24) -> str:
    """バイト配列を per_line ごとに改行した C++ 初期化子文字列に変換する。"""
    items = [str(b) for b in data]
    lines = [
        "    " + ", ".join(items[i : i + per_line])
        for i in range(0, len(items), per_line)
    ]
    return "\n" + ",\n".join(lines) + "\n"


def has_exports_fn(mod_name: str, hpp_path: Path) -> bool:
    """ヘッダ内に import_sys::modules::<mod_name> かつ exports( が定義されているか簡易判定する。"""
    text = hpp_path.read_text(encoding="utf-8", errors="ignore")
    return (
        re.search(
            rf"namespace\s+(?:ryu::)?import_sys::modules::{re.escape(mod_name)}\b",
            text,
        )
        is not None
        and "exports(" in text
    )


modules = collect_modules()
exported_modules: list[tuple[str, Path]] = []

print("[gen_embedded] collected modules:")
for name, path in modules:
    ok = has_exports_fn(name, path)
    status = "exports() OK" if ok else "exports() NOT FOUND (skipped from dispatch)"
    print(f"  - {name}: {path.as_posix()} [{status}]")
    if ok:
        exported_modules.append((name, path))

assets: list[tuple[str, Path]] = [(f"{name}_hpp", path) for name, path in modules]
assets.extend([
    ("import_hpp", root / "import/import.hpp"),
    ("runtime_hpp", root / "runtime/ryu_runtime.hpp"),
])

include_lines = [
    f'#include "../{path.as_posix()}"\n'
    for name, path in exported_modules
]

lines = [
    "#pragma once\n",
    "#include <string>\n",
    "#include <unordered_map>\n",
    "#include <vector>\n",
    *include_lines,
    "\n",
    "namespace ryu_embedded {\n",
]

for sym, path in assets:
    if not path.exists():
        raise FileNotFoundError(f"missing asset: {path}")
    text = path.read_text(encoding="utf-8")
    text = re.sub(r"^\s*#pragma\s+once\s*\n?", "", text, flags=re.MULTILINE)
    if sym in ("import_hpp", "runtime_hpp"):
        # ryu_temp.cpp では各モジュールが既に直前に埋め込まれているため、相対 #include を除去する
        text = re.sub(
            r'^\s*#include\s+"(?:\.\./import/)?modules/[^"]+"\s*\n?',
            "",
            text,
            flags=re.MULTILINE,
        )
    raw = text.encode("utf-8") + b"\x00"
    lines.append(f"static const unsigned char {sym}_bytes[] = {{{to_c_bytes(raw)}}};\n")
    lines.append(
        f"inline const char* {sym}_src() {{ return reinterpret_cast<const char*>({sym}_bytes); }}\n"
    )

lines.append("} // namespace ryu_embedded\n\n")

# モジュールごとの exports() 呼び出しと is_builtin_module() の分岐を自動生成
is_builtin_cond = " || ".join(f'name == "{name}"' for name, _ in exported_modules) or "false"

dispatch_code = "\n".join(
    f'    if (module_name == "{name}") return &ryu::import_sys::modules::{name}::exports<BuiltinFuncSig, TypeKind>();'
    for name, _ in exported_modules
)

lines.append(f"""namespace ryu::import_sys {{

enum class TypeKind {{
    Void,
    Int,
    String,
    List,
    Module,
    Unknown,
}};

struct BuiltinFuncSig {{
    std::string cpp_symbol;
    std::vector<TypeKind> params;
    TypeKind ret;
}};

inline bool is_builtin_module(const std::string& name) {{
    return {is_builtin_cond};
}}

inline const std::unordered_map<std::string, BuiltinFuncSig>*
get_module_exports(const std::string& module_name) {{
{dispatch_code}
    return nullptr;
}}

inline std::string resolve_module_symbol(const std::string& module_name,
                                         const std::string& func_name) {{
    if (const auto* exp = get_module_exports(module_name)) {{
        auto it = exp->find(func_name);
        if (it != exp->end()) return it->second.cpp_symbol;
    }}
    return "";
}}

}} // namespace ryu::import_sys
""")

out.parent.mkdir(parents=True, exist_ok=True)
out.write_text("".join(lines), encoding="utf-8")
print(f"[gen_embedded] generated: {out.as_posix()} ({len(exported_modules)} exported modules)")

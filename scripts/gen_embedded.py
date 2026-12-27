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


def to_c_bytes(data: bytes) -> str:
    return ", ".join(str(b) for b in data)


def has_exports_fn(mod_name: str, hpp_path: Path) -> bool:
    """ヘッダ内に import_sys::modules::<mod_name> かつ exports( が定義されているか簡易判定する。"""
    text = hpp_path.read_text(encoding="utf-8", errors="ignore")
    return (
        re.search(rf"namespace\s+(?:ryu::)?import_sys::modules::{re.escape(mod_name)}\b", text) is not None
        and "exports(" in text
    )


modules = collect_modules()

assets: list[tuple[str, Path]] = [
    (f"{name}_hpp", path) for name, path in modules
]
assets.extend([
    ("import_hpp",  root / "import/import.hpp"),
    ("runtime_hpp", root / "runtime/ryu_runtime.hpp"),
])

include_lines = [
    f'#include "../{path.as_posix()}"\n'
    for name, path in modules
    if has_exports_fn(name, path)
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
    text = re.sub(r'^\s*#pragma\s+once\s*\n?', "", text, flags=re.MULTILINE)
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
    lines.append(f"inline const char* {sym}_src() {{ return reinterpret_cast<const char*>({sym}_bytes); }}\n")

lines.append("} // namespace ryu_embedded\n\n")

# モジュールごとの exports() 呼び出しと is_builtin_module() の分岐を自動生成
is_builtin_cond = " || ".join(f'name == "{name}"' for name, _ in modules) or "false"

dispatch_lines = []
for name, path in modules:
    if has_exports_fn(name, path):
        dispatch_lines.append(
            f'    if (module_name == "{name}") return &ryu::import_sys::modules::{name}::exports<BuiltinFuncSig, TypeKind>();'
        )
dispatch_code = "\n".join(dispatch_lines)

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

    static const std::unordered_map<std::string, BuiltinFuncSig> os_table = {{
        {{"getcwd",          {{"ryu_rt::ryu_os_getcwd",          {{}},               TypeKind::String}}}},
        {{"getenv",          {{"ryu_rt::ryu_os_getenv",          {{TypeKind::String}}, TypeKind::String}}}},
        {{"system",          {{"ryu_rt::ryu_os_system",          {{TypeKind::String}}, TypeKind::Int}}}},
        {{"path.exists",     {{"ryu_rt::ryu_os_path_exists",     {{TypeKind::String}}, TypeKind::Int}}}},
        {{"path.isfile",     {{"ryu_rt::ryu_os_path_isfile",     {{TypeKind::String}}, TypeKind::Int}}}},
        {{"path.isdir",      {{"ryu_rt::ryu_os_path_isdir",      {{TypeKind::String}}, TypeKind::Int}}}},
        {{"path.splitext",   {{"ryu_rt::ryu_os_path_splitext",   {{TypeKind::String}}, TypeKind::String}}}},
        {{"path.abspath",    {{"ryu_rt::ryu_os_path_abspath",    {{TypeKind::String}}, TypeKind::String}}}},
        {{"path.expanduser", {{"ryu_rt::ryu_os_path_expanduser", {{TypeKind::String}}, TypeKind::String}}}},
    }};
    static const std::unordered_map<std::string, BuiltinFuncSig> json_table = {{
        {{"load",      {{"ryu_rt::ryu_json_load",      {{TypeKind::Unknown}}, TypeKind::Unknown}}}},
        {{"dump",      {{"ryu_rt::ryu_json_dump",      {{TypeKind::Unknown, TypeKind::Unknown}}, TypeKind::Void}}}},
        {{"load_file", {{"ryu_rt::ryu_json_load_file", {{TypeKind::String}},  TypeKind::Int}}}},
        {{"get_int",   {{"ryu_rt::ryu_json_get_int",   {{TypeKind::Int, TypeKind::String}}, TypeKind::Int}}}},
        {{"get_str",   {{"ryu_rt::ryu_json_get_str",   {{TypeKind::Int, TypeKind::String}}, TypeKind::String}}}},
        {{"print_str", {{"ryu_rt::ryu_json_print_str", {{TypeKind::String}},  TypeKind::Void}}}},
    }};
    static const std::unordered_map<std::string, BuiltinFuncSig> datetime_table = {{
        {{"now",  {{"ryu_rt::ryu_datetime_now",  {{}}, TypeKind::String}}}},
        {{"date", {{"ryu_rt::ryu_datetime_date", {{}}, TypeKind::String}}}},
        {{"time", {{"ryu_rt::ryu_datetime_time", {{}}, TypeKind::String}}}},
        {{"strfttime", {{"ryu_rt::ryu_datetime_strftime", {{TypeKind::String}}, TypeKind::String}}}},
    }};
    static const std::unordered_map<std::string, BuiltinFuncSig> time_table = {{
        {{"sleep", {{"ryu_rt::ryu_time_sleep", {{TypeKind::Int}}, TypeKind::Void}}}},
    }};

    if (module_name == "os")       return &os_table;
    if (module_name == "json")     return &json_table;
    if (module_name == "datetime") return &datetime_table;
    if (module_name == "time")     return &time_table;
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

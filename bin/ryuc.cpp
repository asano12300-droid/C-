#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "ast.hpp"
#include "codegen_cpp.hpp"
#include "ryu_frontend.hpp"
#include "type_checker.hpp"
#include "pkg_manager.hpp"

#if defined(_WIN32)
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#else
#include <limits.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;

#ifndef RYU_VERSION
#define RYU_VERSION "0.2.9"
#endif

static std::string get_self_executable_path() {
#if defined(_WIN32)
    char buf[MAX_PATH];
    DWORD len = GetModuleFileNameA(nullptr, buf, MAX_PATH);
    return (len > 0) ? std::string(buf, len) : std::string("");
#elif defined(__APPLE__)
    char buf[4096];
    uint32_t size = sizeof(buf);
    if (_NSGetExecutablePath(buf, &size) == 0) {
        return std::string(buf);
    }
    return "";
#else
    char buf[PATH_MAX];
    ssize_t len = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (len != -1) {
        buf[len] = '\0';
        return std::string(buf);
    }
    return "";
#endif
}

// シェル引数のクォート処理（cmd.exe / sh 両対応）
static std::string shell_quote(const std::string& s) {
#ifdef _WIN32
    std::string out = "\"";
    for (char c : s) {
        if (c == '"') out += "\\\"";
        else out.push_back(c);
    }
    out.push_back('"');
    return out;
#else
    std::string out = "'";
    for (char c : s) {
        out += (c == '\'') ? "'\\''" : std::string(1, c);
    }
    out.push_back('\'');
    return out;
#endif
}

static std::string read_file(const fs::path& path) {
    std::ifstream ifs(path);
    if (!ifs) {
        throw std::runtime_error("ファイルを開けません: " + path.string());
    }
    std::ostringstream oss;
    oss << ifs.rdbuf();
    return oss.str();
}

static void print_basic_modules() {
    std::cout << "Standard Modules:\n"
              << "  datetime\n"
              << "  json\n"
              << "  os\n"
              << "  pathlib\n"
              << "  random\n"
              << "  re\n"
              << "  sys\n"
              << "  time\n"
              << "  typing\n"
              << "  zoneinfo\n"
              << "\nUsage: ryuc -b <module_name> to see functions.\n";
}

static bool print_module_functions(const std::string& mod) {
    if (mod == "datetime") {
        std::cout << "datetime:\n"
                  << "  - now() -> str\n"
                  << "  - date() -> str\n"
                  << "  - time() -> str\n"
                  << "  - UTC\n"
                  << "  - timedelta()\n"
                  << "  - timezone()\n";
        return true;
    }
    if (mod == "json") {
        std::cout << "json:\n"
                  << "  - load(f) -> int/str\n"
                  << "  - dump(data, f, ensure_ascii=false, indent=4) -> void\n";
        return true;
    }
    if (mod == "os") {
        std::cout << "os:\n"
                  << "  - getcwd() -> str\n"
                  << "  - getenv(key: str) -> str\n"
                  << "  - chdir(path: str) -> void\n"
                  << "  - name() -> str\n"
                  << "  - path\n"
                  << "      - exists(path: str) -> int\n"
                  << "      - expanduser(path: str) -> str\n"
                  << "      - abspath(path: str) -> str\n"
                  << "  - system(cmd: str) -> int\n";
        return true;
    }
    if (mod == "pathlib") {
        std::cout << "pathlib:\n"
                  << "  - Path\n";
        return true;
    }
    if (mod == "random") {
        std::cout << "random:\n"
                  << "  - randict(num1: int, num2: int) -> int\n";
        return true;
    }
    if (mod == "re") {
        std::cout << "re\n"
                  << "  - search(pattern, s) -> Match || None\n"
                  << "  - match(pattern, s) -> Match || None\n"
                  << "  - findall(pattern, s) -> list\n"
                  << "  - sub(pattern, repl, s) -> str\n"
                  << "  - split(pattern, s) -> list\n";
        return true;
    }
    if (mod == "sys") {
        std::cout << "sys:\n"
                  << "  - executable() -> str\n"
                  << "  - version() -> str\n"
                  << "  - platform() -> str\n"
                  << "  - exit(code: str or int) -> void\n"
                  << "  - argv() -> list\n";
        return true;
    }    
    if (mod == "time") {
        std::cout << "time:\n"
                  << "  - sleep(seconds: int) ->  void\n";
        return true;
    }
    if (mod == "typing") {
        std::cout << "typing\n"
                  << "  - Any -> Any\n";
        return true;
    }
    if (mod == "zoneinfo") {
        std::cout << "zoneinfo\n"
                  << "  - ZoneInfo() -> \n";
        return true;
    }
    std::cerr << "エラー: モジュール '" << mod << "' は見つかりません。\n";
    return false;
}

static bool print_full_module_functions(const std::string& mod) {
    if (mod == "datetime") {
        std::cout << "datetime (full):\n"
                  << "  - now() -> str\n"
                  << "  - UTC() -> str\n"
                  << "  - strftime('%Y/%m/%d') -> str\n"
                  << "  - timedelta() -> str\n"
                  << "  - timezone(td, 'JST') -> str\n";
        return true;
    }
    if (mod == "json") {
        std::cout << "json (full):\n"
                  << "  - load(f) -> str/str\n"
                  << "  - dump(data, f, ensure_ascii=falsem indent=4) -> void\n";
        return true;
    }
    if (mod == "os") {
        std::cout << "os (full):\n"
                  << "  - getcwd() -> str\n"
                  << "  - getenv(key: str) -> str\n"
                  << "  - chdir(path: str) -> void\n"
                  << "  - name() -> str\n"
                  << "  - path\n"
                  << "      - exists(path: str) -> int\n"
                  << "      - expanduser(path: str) -> str\n"
                  << "      - abspath(path: str) -> str\n"
                  << "  - system(cmd: str) -> int\n";
       return true;
    }
    if (mod == "pathlib") {
        std::cout << "pathlib (full):\n"
                  << "  - Path()\n";
        return true;
    }
    if (mod == "random") {
        std::cout << "random (full):\n"
                  << "  - randict(num1: int, num2: int) -> int\n";
        return true;
    }
    if (mod == "re") {
        std::cout << "re (full):\n"
                  << "  - search(pattern, s) -> Match || None\n"
                  << "  - match(pattern, s) -> Match || None\n"
                  << "  - findall(pattern, s) -> list\n"
                  << "  - sub(pattern, repl, s) -> str\n"
                  << "  - split(pattern, s) -> list\n";
        return true;
    }
    if (mod == "sys") {
        std::cout << "sys (full):\n"
                  << "  - argv() -> list\n"
                  << "  - executable() -> str\n"
                  << "  - platform() -> str\n"
                  << "  - version() -> str\n"
                  << "  - exit(code: str or int) -> void\n";
        return true;
    }
    
    if (mod == "time") {
        std::cout << "time (full):\n"
                  << "  - sleep(seconds: int) -> void\n";
        return true;
    }
    if (mod == "typing") {
        std::cout << "typing (full):\n"
                  << "  - Any -> Any\n";
        return true;
    }
    if (mod == "zoneinfo") {
        std::cout << "zoneinfo (full):\n"
                  << "  - ZoneInfo \n";
        return true;
    }
    std::cerr << "エラー: モジュール '" << mod << "' は見つかりません。\n";
    return false;
}
static void print_full_basic_modules() {
    std::cout << "Full Basic Modules:\n"
              << "  datetime\n"
              << "  json\n"
              << "  os\n"
              << "  pathlib\n"
              << "  random\n"
              << "  re\n"
              << "  sys\n"
              << "  time\n"
              << "  typing\n"
              << "  zoneinfo\n"
              << "\nUsage: ryuc -b -f <module_name> to see full functions.\n";
}

static void print_planned_to_be_modules() {
    std::cout << "Planned to be modules:\n"
              << "  None\n";
}

static void print_usage() {
    std::cout << "Usage:\n"
              << "  ryuc <file.ryu>\n"
              << "  ryuc -o <out> <file.ryu>\n"
              << "  ryuc --emit-cpp <file.ryu>\n"
              << "  ryuc --dump-ast <file.ryu>\n"
              << "  ryuc -b, --basic                         -> Standard modules list\n"
              << "  ryuc -b, --basic <module_name>           -> Functions in <module_name>\n"
              << "  ryuc -b -f, --basic --full               -> Fully usable modules list\n"
              << "  ryuc -b -f, --basic --full <module_name> -> Fully usable functions in <module_name>\n"
              << "  ryuc -b -p, --basic --plan               -> Planned Standard modules list\n"
              << "  ryuc -v, --version\n"
              << "  ryuc -h, --help\n"
              << "  ryuc pkg install <source>\n"
              << "  ryuc pkg list\n";
}

int main(int argc, char** argv) {
    if (argc < 2) {
        print_usage();
        return 1;
    }

    std::string arg1 = argv[1];
    if (arg1 == "--version" || arg1 == "-v") {
        std::cout << "ryuc " << RYU_VERSION << "\n";
        return 0;
    }
    if (arg1 == "--help" || arg1 == "-h") {
        print_usage();
        return 0;
    }
    if (arg1 == "--basic" || arg1 == "-b") {
        if (argc == 2) {
            print_basic_modules();
            return 0;
        }
        std::string arg2  = argv[2];
        if (arg2 == "--full" || arg2 == "-f") {
            if (argc >= 4) {
                return print_full_module_functions(argv[3]) ? 0 : 1;
            }
            print_full_basic_modules();
            return 0;
        }
        if (arg2 == "--plan" || arg2 == "-p") {
            print_planned_to_be_modules();
            return 0;
        }
        return print_module_functions(arg2) ? 0 : 1;
    }
    if (arg1 == "pkg") {
        return ryu::pkg::run_pkg_cli(argc - 2, argv + 2, "");
    }

    bool emit_cpp = false;
    bool dump_ast = false;
    std::string output_path;
    std::string input_path;

    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--emit-cpp") {
            emit_cpp = true;
        } else if (a == "--dump-ast") {
            dump_ast = true;
        } else if (a == "-o" && i + 1 < argc) {
            output_path = argv[++i];
        } else {
            input_path = a;
        }
    }

    if (input_path.empty()) {
        std::cerr << "エラー: 入力ファイルが指定されていません。\n";
        return 1;
    }

    try {
        std::string source = read_file(input_path);

        ryu::Lexer lexer(source);
        auto tokens = lexer.tokenize();

        ryu::Parser parser(std::move(tokens));
        ryu::Program prog = parser.parse_program("__main__");

        if (dump_ast) {
            ryu::dump_program(prog, std::cout);
            return 0;
        }

        ryu::TypeChecker checker;
        checker.check(prog);

        ryu::CppCodeGen codegen;
        std::string cpp_code = codegen.generate(prog, &checker, nullptr);

        if (emit_cpp) {
            std::cout << cpp_code;
            return 0;
        }

        fs::path temp_dir = fs::temp_directory_path() / "ryu_build";
        fs::create_directories(temp_dir);
        fs::path temp_cpp = temp_dir / "ryu_temp.cpp";
        {
            std::ofstream ofs(temp_cpp);
            ofs << cpp_code;
        }

#ifdef _WIN32
        const fs::path default_bin = temp_dir / "ryu_out.exe";
#else
        const fs::path default_bin = temp_dir / "ryu_out";
#endif
        const fs::path out_bin = output_path.empty() ? default_bin : fs::path(output_path);

        // 単一バイナリ化済みのため外部ディレクトリへの -I は渡さない
        std::string script_name = fs::path(input_path).filename().string();
        std::string ryuc_path = get_self_executable_path();
        std::ostringstream cmd;
        cmd << "g++ -std=c++20 -O2 -Wno-free-nonheap-object "
            << "-DRYU_VERSION=\\\"" << RYU_VERSION << "\\\" "
            << "-DRYU_SCRIPT_NAME=\\\"" << script_name << "\\\" "
            << "-DRYU_EXECUTABLE_PATH=\\\"" << ryuc_path << "\\\" "
            << shell_quote(temp_cpp.string()) << " "
            << "-o " << shell_quote(out_bin.string());

        int ret = std::system(cmd.str().c_str());
        if (ret != 0) {
            std::cerr << "コンパイルに失敗しました。\n";
            return ret;
        }

        if (output_path.empty()) {
            return std::system(shell_quote(out_bin.string()).c_str());
        }
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "エラー: " << e.what() << "\n";
        return 1;
    }
}

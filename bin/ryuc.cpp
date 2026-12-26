#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

#include "ast.hpp"
#include "codegen_cpp.hpp"
#include "ryu_frontend.hpp"
#include "type_checker.hpp"
#include "pkg_manager.hpp"

namespace fs = std::filesystem;

#ifndef RYU_VERSION
#define RYU_VERSION "0.2.9"
#endif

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
              << "    - now() -> str\n"
              << "    - date() -> str\n"
              << "    - time() -> str\n"
              << "  json\n"
              << "    - load(f) -> int/str\n"
              << "    - dump(data, f, ensure_ascii=false, indent=4) -> void\n"
              << "  os\n"
              << "    - getcwd() -> str\n"
              << "    - getenv(key: str) -> str\n"
              << "    - path\n"
              << "        - exists(path: str) -> int\n"
              << "        - expanduser(path: str) -> str\n"
              << "        - isfile(path: str) -> int\n"
              << "        - isdir(path: str) -> int\n"
              << "        - splittext(path: str) -> str\n"
              << "        - abspath(path: str) -> str\n"
              << "    - system(cmd: str) -> int\n"
              << "  time\n"
              << "    - sleep(seconds: int) -> void\n";
}

static void print_full_basic_modules() {
    std::cout << "Full Basic Modules:\n"
              << "  datetime\n"
              << "    - now() -> str\n"
              << "  json\n"
              << "    - load(f) -> str/str\n"
              << "    - dump(data, f, ensure_ascii=false, indent=4) -> void\n"
              << "  os\n"
              << "    - getcwd() -> str\n"
              << "    - path\n"
              << "       - exists(path: str) -> int\n"
              << "       - expanduser(path: str) -> str\n"
              << "  time\n"
              << "    - sleep(seconds: int) -> void\n";
}

static void print_planned_to_be_modules() {
    std::cout << "Planned to be modules\n"
              << "  None\n";
}

static void print_usage() {
    std::cout << "Usage:\n"
              << "  ryuc <file.ryu>\n"
              << "  ryuc -o <out> <file.ryu>\n"
              << "  ryuc --emit-cpp <file.ryu>\n"
              << "  ryuc --dump-ast <file.ryu>\n"
              << "  ryuc -b, --basic\n"
              << "       < --- options menu --- >\n"
              << "         None ( ) -> Usable modules\n"
              << "         full (F) -> Full usable modules\n"
              << "         add (A)  -> Planned to be add modules\n"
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
        print_basic_modules();
        return 0;
    }
    if (arg1 == "--fullbasic" || arg1 == "-Fb") {
        print_full_basic_modules();
        return 0;
    }
    if (arg1 == "--addbasic" || arg1 == "-Ab") {
        print_planned_to_be_modules();
        return 0;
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
        std::ostringstream cmd;
        cmd << "g++ -std=c++20 -O2 -Wno-free-nonheap-object "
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

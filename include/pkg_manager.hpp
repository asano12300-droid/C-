#pragma once

#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

namespace ryu::pkg {

namespace fs = std::filesystem;

#ifndef RYU_DEFAULT_PACKAGE_DIR
#define RYU_DEFAULT_PACKAGE_DIR "/usr/local/share/ryuc/package"
#endif

struct InstallOptions {
    bool force = false;
    bool global = false;
    std::string name_override;
};

inline bool is_valid_pkg_name(const std::string& name) {
    if (name.empty()) return false;
    for (unsigned char c : name) {
        if (!std::isalnum(static_cast<unsigned char>(c)) && c != '_' && c != '-') return false;
    }
    return true;
}

inline fs::path get_exe_dir() {
#ifdef _WIN32
    wchar_t buf[MAX_PATH];
    DWORD len = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    if (len > 0 && len < MAX_PATH) {
        return fs::path(buf).parent_path();
    }
    return fs::current_path();
#else
    std::error_code ec;
    fs::path exe = fs::read_symlink("/proc/self/exe", ec);
    return (!ec && !exe.empty()) ? exe.parent_path() : fs::current_path();
#endif
}

inline fs::path resolve_global_package_dir() {
    std::error_code ec;
    if (const char* env_dir = std::getenv("RYU_GLOBAL_PACKAGE_DIR"); env_dir && *env_dir) {
        return fs::path(env_dir);
    }
    const fs::path exe_pkg = get_exe_dir() / "package";
    if (fs::exists(exe_pkg, ec) && fs::is_directory(exe_pkg, ec)) {
        return exe_pkg;
    }
    return fs::path(RYU_DEFAULT_PACKAGE_DIR);
}

inline fs::path resolve_target_package_dir(const std::string& explicit_venv) {
    if (!explicit_venv.empty()) {
        return fs::path(explicit_venv) / "lib" / "packages";
    }
    if (const char* env_venv = std::getenv("RYU_VENV"); env_venv && *env_venv) {
        return fs::path(env_venv) / "lib" / "packages";
    }
    return resolve_global_package_dir();
}

inline int pkg_install_to_dir(const fs::path& pkg_dir,
                              const fs::path& source,
                              const InstallOptions& opts,
                              bool require_venv_cfg) {
    std::error_code ec;
    if (require_venv_cfg) {
        const fs::path venv_root = pkg_dir.parent_path().parent_path();
        if (!fs::exists(venv_root / "ryu-venv.cfg", ec) || !fs::exists(pkg_dir, ec)) {
            std::cerr << "error: not a valid ryu venv: " << venv_root.string() << "\n";
            return 1;
        }
    } else {
        if (!fs::create_directories(pkg_dir, ec) && ec) {
            std::cerr << "error: failed to create package dir: "
                      << pkg_dir.string() << " (" << ec.message() << ")\n";
            return 1;
        }
    }

    if (!fs::exists(source, ec)) {
        std::cerr << "error: source not found: " << source.string() << "\n";
        return 1;
    }

    std::string pkg_name = opts.name_override.empty() ? source.stem().string() : opts.name_override;
    if (!is_valid_pkg_name(pkg_name)) {
        std::cerr << "error: invalid package name: " << pkg_name << "\n";
        return 1;
    }

    if (fs::is_regular_file(source, ec)) {
        const fs::path dst = pkg_dir / (pkg_name + ".ryu");
        if (fs::exists(dst, ec) && !opts.force) {
            std::cerr << "error: already installed (use --force): " << pkg_name << "\n";
            return 1;
        }
        fs::copy_file(source, dst, fs::copy_options::overwrite_existing, ec);
        if (ec) {
            std::cerr << "error: failed to install file: " << ec.message() << "\n";
            return 1;
        }
    } else if (fs::is_directory(source, ec)) {
        if (!fs::exists(source / "__init__.ryu", ec)) {
            std::cerr << "error: directory package missing __init__.ryu\n";
            return 1;
        }
        const fs::path dst = pkg_dir / pkg_name;
        if (fs::exists(dst, ec) && !opts.force) {
            std::cerr << "error: already installed (use --force): " << pkg_name << "\n";
            return 1;
        }
        fs::remove_all(dst, ec);
        fs::copy(source, dst, fs::copy_options::recursive | fs::copy_options::overwrite_existing, ec);
        if (ec) {
            std::cerr << "error: failed to install directory: " << ec.message() << "\n";
            return 1;
        }
    } else {
        std::cerr << "error: unsupported source type: " << source.string() << "\n";
        return 1;
    }

    std::cout << "installed " << pkg_name << " -> " << pkg_dir.string() << "\n";
    return 0;
}

inline int pkg_list_dir(const fs::path& pkg_dir, bool as_json) {
    std::error_code ec;
    if (!fs::exists(pkg_dir, ec)) {
        if (as_json) {
            std::cout << "[]\n";
            return 0;
        }
        std::cerr << "error: packages directory not found: " << pkg_dir.string() << "\n";
        return 1;
    }

    struct Entry { std::string name; std::string kind; };
    std::vector<Entry> entries;

    for (const auto& it : fs::directory_iterator(pkg_dir, ec)) {
        const std::string fname = it.path().filename().string();
        if (!fname.empty() && fname[0] == '.') continue;
        if (it.is_regular_file(ec) && it.path().extension() == ".ryu") {
            entries.push_back({it.path().stem().string(), "file"});
        } else if (it.is_directory(ec) && fs::exists(it.path() / "__init__.ryu", ec)) {
            entries.push_back({fname, "package"});
        }
    }

    if (as_json) {
        std::cout << "[";
        for (size_t i = 0; i < entries.size(); ++i) {
            if (i > 0) std::cout << ",";
            std::cout << "{\"name\":\"" << entries[i].name << "\",\"kind\":\"" << entries[i].kind << "\"}";
        }
        std::cout << "]\n";
        return 0;
    }

    for (const auto& e : entries) {
        std::cout << e.name << "\t" << e.kind << "\n";
    }
    return 0;
}

inline int run_pkg_cli(int argc, char** argv, const std::string& explicit_venv) {
    if (argc < 1) {
        std::cerr << "usage: ryuc pkg <install|list> [options]\n";
        return 1;
    }
    const std::string sub = argv[0];
    std::string local_venv = explicit_venv;

    if (sub == "install") {
        InstallOptions opts;
        std::string source;
        for (int i = 1; i < argc; ++i) {
            std::string a = argv[i];
            if (a == "--force") opts.force = true;
            else if (a == "--global") opts.global = true;
            else if (a == "--name" && i + 1 < argc) opts.name_override = argv[++i];
            else if (a == "--venv" && i + 1 < argc) local_venv = argv[++i];
            else source = a;
        }
        if (source.empty()) {
            std::cerr << "usage: ryuc pkg install <source> [--force] [--name <pkg>] [--venv <dir>]\n";
            return 1;
        }
        const fs::path pkg_dir = opts.global ? resolve_global_package_dir()
                                             : resolve_target_package_dir(local_venv);
        return pkg_install_to_dir(pkg_dir, source, opts, false);
    }

    if (sub == "list") {
        bool as_json = false;
        bool global = false;
        for (int i = 1; i < argc; ++i) {
            std::string a = argv[i];
            if (a == "--json") as_json = true;
            else if (a == "--global") global = true;
            else if (a == "--venv" && i + 1 < argc) local_venv = argv[++i];
        }
        const fs::path pkg_dir = global ? resolve_global_package_dir()
                                        : resolve_target_package_dir(local_venv);
        return pkg_list_dir(pkg_dir, as_json);
    }

    std::cerr << "unknown pkg subcommand: " << sub << "\n";
    return 1;
}

} // namespace ryu::pkg


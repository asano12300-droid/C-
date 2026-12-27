#pragma once

#include <cstdlib>
#include <iostream>
#include <string>
#include <unordered_map>
#include <vector>

namespace ryu_rt {

inline std::vector<std::string>& ryu_sys_argv_storage() {
    static std::vector<std::string> args;
    return args;
}

inline void ryu_sys_init_argv(int argc, char** argv) {
    auto& args = ryu_sys_argv_storage();
    args.clear();
#ifdef RYU_SCRIPT_NAME
    args.emplace_back(RYU_SCRIPT_NAME);
    for (int i = 0; i < argc; ++i) {
        args.emplace_back(argv[i]);
    }
#else
    for (int i = 0; i < argc; ++i) {
        args.emplace_back(argv[i]);
    }
#endif
}

inline std::vector<std::string> ryu_sys_argv() {
    return ryu_sys_argv_storage();
}

inline std::string ryu_sys_platform() {
#if defined(_WIN32)
    return "win32";
#elif defined(__APPLE__)
    return "darwin";
#else
    return "linux";
#endif
}

inline std::string ryu_sys_version() {
#ifdef RYU_VERSION
    return RYU_VERSION;
#else
    return "1.2.0";
#endif
}

inline void ryu_sys_exit() {
    std::exit(0);
}

inline void ryu_sys_exit(long long code) {
    std::exit(static_cast<int>(code));
}

inline void ryu_sys_exit(const std::string& msg) {
    std::cerr << msg << "\n";
    std::exit(1);
}

} // namespace ryu_rt

namespace ryu::import_sys::modules::sys {

template <typename Sig, typename Kind>
inline const std::unordered_map<std::string, Sig>& exports() {
    static const std::unordered_map<std::string, Sig> table = {
        {"argv",     {"ryu_rt::ryu_sys_argv",     {},               Kind::List}},
        {"platform", {"ryu_rt::ryu_sys_platform", {},               Kind::String}},
        {"version",  {"ryu_rt::ryu_sys_version",  {},               Kind::String}},
        {"exit",     {"ryu_rt::ryu_sys_exit",     {Kind::Unknown},  Kind::Void}},
    };
    return table;
}

} // namespace ryu::import_sys::modules::sys

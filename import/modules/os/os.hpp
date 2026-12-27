#pragma once

#include <cstdlib>
#include <filesystem>
#include <string>
#include <unordered_map>

namespace ryu_rt {

inline std::string ryu_os_getcwd() {
    std::error_code ec;
    auto p = std::filesystem::current_path(ec);
    return ec ? std::string("") : p.string();
}

inline void ryu_os_chdir(const std::string& path) {
    std::error_code ec;
    std::filesystem::current_path(path, ec);
}

inline std::string ryu_os_name() {
#if defined(_WIN32)
    return "nt";
#else
    return "posix";
#endif
}

inline std::string ryu_os_getenv(const std::string& key) {
    const char* v = std::getenv(key.c_str());
    return v ? std::string(v) : std::string("");
}

inline long long ryu_os_system(const std::string& cmd) {
    return static_cast<long long>(std::system(cmd.c_str()));
}

inline long long ryu_os_path_exists(const std::string& path) {
    std::error_code ec;
    return std::filesystem::exists(path, ec) ? 1LL : 0LL;
}

inline long long ryu_os_path_isfile(const std::string& path) {
    std::error_code ec;
    return std::filesystem::is_regular_file(path, ec) ? 1LL : 0LL;
}

inline long long ryu_os_path_isdir(const std::string& path) {
    std::error_code ec;
    return std::filesystem::is_directory(path, ec) ? 1LL : 0LL;
}

inline std::string ryu_os_path_splitext(const std::string& path) {
    std::filesystem::path p(path);
    return p.extension().string();
}

inline std::string ryu_os_path_abspath(const std::string& path) {
    std::error_code ec;
    auto abs_path = std::filesystem::absolute(path, ec);
    if (ec) return path;
    return abs_path.lexically_normal().string();
}

inline std::string ryu_os_path_expanduser(const std::string& path) {
    std::string expanded = path;
    if (!expanded.empty() && expanded[0] == '~') {
        const char* home = std::getenv("HOME");
        if (home && *home) {
            if (expanded.size() == 1) {
                expanded = home;
            } else if (expanded[1] == '/' || expanded[1] == '\\') {
                expanded = std::string(home) + expanded.substr(1);
            }
        }
    }
    std::error_code ec;
    auto abs_path = std::filesystem::weakly_canonical(expanded, ec);
    if (!ec) return abs_path.string();
    auto fallback = std::filesystem::absolute(expanded, ec);
    return ec ? expanded : fallback.string();
}

} // namespace ryu_rt

namespace ryu::import_sys::modules::os {

template <typename Sig, typename Kind>
inline const std::unordered_map<std::string, Sig>& exports() {
    static const std::unordered_map<std::string, Sig> table = {
        {"getcwd",          {"ryu_rt::ryu_os_getcwd",          {},               Kind::String}},
        {"chdir",           {"ryu_rt::ryu_os_chdir",           {Kind::String},   Kind::Void}},
        {"name",            {"ryu_rt::ryu_os_name",            {},               Kind::String}},
        {"getenv",          {"ryu_rt::ryu_os_getenv",          {Kind::String},   Kind::String}},
        {"system",          {"ryu_rt::ryu_os_system",          {Kind::String},   Kind::Int}},
        {"path.exists",     {"ryu_rt::ryu_os_path_exists",     {Kind::String},   Kind::Int}},
        {"path.isfile",     {"ryu_rt::ryu_os_path_isfile",     {Kind::String},   Kind::Int}},
        {"path.isdir",      {"ryu_rt::ryu_os_path_isdir",      {Kind::String},   Kind::Int}},
        {"path.splitext",   {"ryu_rt::ryu_os_path_splitext",   {Kind::String},   Kind::String}},
        {"path.abspath",    {"ryu_rt::ryu_os_path_abspath",    {Kind::String},   Kind::String}},
        {"path.expanduser", {"ryu_rt::ryu_os_path_expanduser", {Kind::String},   Kind::String}},
    };
    return table;
}

} // namespace ryu::import_sys::modules::os

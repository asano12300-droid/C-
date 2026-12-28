#pragma once

#include <regex>
#include <string>
#include <unordered_map>
#include <vector>

namespace ryu_rt {

inline long long ryu_re_search(const std::string& pattern, const std::string& text) {
    std::regex re(pattern);
    return std::regex_search(text, re) ? 1LL : 0LL;
}

inline long long ryu_re_match(const std::string& pattern, const std::string& text) {
    std::regex re(pattern);
    std::smatch m;
    return (std::regex_search(text, m, re) && m.position() == 0) ? 1LL : 0LL;
}

inline std::string ryu_re_sub(const std::string& pattern,
                              const std::string& repl,
                              const std::string& text) {
    std::regex re(pattern);
    return std::regex_replace(text, re, repl);
}

inline std::vector<std::string> ryu_re_findall(const std::string& pattern,
                                               const std::string& text) {
    std::regex re(pattern);
    std::vector<std::string> results;
    auto begin = std::sregex_iterator(text.begin(), text.end(), re);
    auto end = std::sregex_iterator();
    for (auto it = begin; it != end; ++it) {
        results.push_back(it->str());
    }
    return results;
}

} // namespace ryu_rt

namespace ryu::import_sys::modules::re {

template <typename Sig, typename Kind>
inline const std::unordered_map<std::string, Sig>& exports() {
    static const std::unordered_map<std::string, Sig> table = {
        {"search",  {"ryu_rt::ryu_re_search",  {Kind::String, Kind::String},               Kind::Int}},
        {"match",   {"ryu_rt::ryu_re_match",   {Kind::String, Kind::String},               Kind::Int}},
        {"sub",     {"ryu_rt::ryu_re_sub",     {Kind::String, Kind::String, Kind::String}, Kind::String}},
        {"findall", {"ryu_rt::ryu_re_findall", {Kind::String, Kind::String},               Kind::List}},
    };
    return table;
}

} // namespace ryu::import_sys::modules::re

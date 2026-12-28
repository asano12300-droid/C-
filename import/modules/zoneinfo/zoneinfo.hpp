#pragma once

#include <string>
#include <unordered_map>

namespace ryu_rt {

struct RyuZoneInfo {
    std::string key;

    explicit RyuZoneInfo(std::string k) : key(std::move(k)) {}
    std::string str() const { return key; }
};

inline std::string ryu_zoneinfo_ZoneInfo(const std::string& key) {
    return RyuZoneInfo(key).str();
}

} // namespace ryu_rt

namespace ryu::import_sys::modules::zoneinfo {

template <typename Sig, typename Kind>
inline const std::unordered_map<std::string, Sig>& exports() {
    static const std::unordered_map<std::string, Sig> table = {
        {"ZoneInfo", {"ryu_rt::ryu_zoneinfo_ZoneInfo", {Kind::String}, Kind::String}},
    };
    return table;
}

} // namespace ryu::import_sys::modules::zoneinfo

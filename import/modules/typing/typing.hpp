#pragma once

#include <string>
#include <unordered_map>

namespace ryu_rt {

inline std::string ryu_typing_Any() {
    return "Any";
}

} // namespace ryu_rt

namespace ryu::import_sys::modules::typing {

template <typename Sig, typename Kind>
inline const std::unordered_map<std::string, Sig>& exports() {
    static const std::unordered_map<std::string, Sig> table = {
        {"Any", {"ryu_rt::ryu_typing_Any", {}, Kind::Unknown}},
    };
    return table;
}

} // namespace ryu::import_sys::modules::typing

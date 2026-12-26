#pragma once

#include <chrono>
#include <string>
#include <thread>
#include <unordered_map>

namespace ryu_rt {

inline void ryu_time_sleep(double seconds) {
    if (seconds > 0.0) {
        std::this_thread::sleep_for(std::chrono::duration<double>(seconds));
    }
}

inline void ryu_time_sleep(long long seconds) {
    if (seconds > 0) {
        std::this_thread::sleep_for(std::chrono::seconds(seconds));
    }
}

} // namespace ryu_rt

namespace ryu::import_sys::modules::time {

template <typename Sig, typename Kind>
inline const std::unordered_map<std::string, Sig>& exports() {
    static const std::unordered_map<std::string, Sig> table = {
        {"sleep", {"ryu_rt::ryu_time_sleep", {Kind::Int}, Kind::Void}},
    };
    return table;
}

} // namespace ryu::import_sys::modules::time

#pragma once

#include <ctime>
#include <iomanip>
#include <sstream>
#include <string>
#include <unordered_map>

namespace ryu_rt {

namespace detail {
inline std::tm current_local_tm() {
    std::time_t t = std::time(nullptr);
    std::tm tm_buf{};
#if defined(_WIN32)
    localtime_s(&tm_buf, &t);
#else
    localtime_r(&t, &tm_buf);
#endif
    return tm_buf;
}
} // namespace detail

inline std::string ryu_datetime_now() {
    std::tm tm_buf = detail::current_local_tm();
    std::ostringstream oss;
    oss << std::put_time(&tm_buf, "%Y-%m-%d %H:%M:%S");
    return oss.str();
}

inline std::string ryu_datetime_date() {
    std::tm tm_buf = detail::current_local_tm();
    std::ostringstream oss;
    oss << std::put_time(&tm_buf, "%Y-%m-%d");
    return oss.str();
}

inline std::string ryu_datetime_time() {
    std::tm tm_buf = detail::current_local_tm();
    std::ostringstream oss;
    oss << std::put_time(&tm_buf, "%H:%M:%S");
    return oss.str();
}

} // namespace ryu_rt

namespace ryu::import_sys::modules::datetime {

template <typename Sig, typename Kind>
inline const std::unordered_map<std::string, Sig>& exports() {
    static const std::unordered_map<std::string, Sig> table = {
        {"now",  {"ryu_rt::ryu_datetime_now",  {}, Kind::String}},
        {"date", {"ryu_rt::ryu_datetime_date", {}, Kind::String}},
        {"time", {"ryu_rt::ryu_datetime_time", {}, Kind::String}},
    };
    return table;
}

} // namespace ryu::import_sys::modules::datetime

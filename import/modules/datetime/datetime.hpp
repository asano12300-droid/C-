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

inline bool parse_datetime_string(const std::string& s, std::tm& out_tm) {
    out_tm = {};
    // "YYYY-MM-DD HH:MM:SS"
    {
        std::istringstream iss(s);
        iss >> std::get_time(&out_tm, "%Y-%m-%d %H:%M:%S");
        if (!iss.fail()) return true;
    }
    // "YYYY-MM-DD"
    out_tm = {};
    {
        std::istringstream iss(s);
        iss >> std::get_time(&out_tm, "%Y-%m-%d");
        if (!iss.fail()) return true;
    }
    // "HH:MM:SS"
    out_tm = current_local_tm();
    {
        std::istringstream iss(s);
        iss >> std::get_time(&out_tm, "%H:%M:%S");
        if (!iss.fail()) return true;
    }
    return false;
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

// 1引数: 現在時刻を指定フォーマットで文字列化
inline std::string ryu_datetime_strftime(const std::string& fmt) {
    std::tm tm_buf = detail::current_local_tm();
    std::ostringstream oss;
    oss << std::put_time(&tm_buf, fmt.c_str());
    return oss.str();
}

// 2引数: datetime文字列を指定フォーマットで文字列化
inline std::string ryu_datetime_strftime(const std::string& dt_str, const std::string& fmt) {
    std::tm tm_buf{};
    if (!detail::parse_datetime_string(dt_str, tm_buf)) {
        return dt_str;
    }
    std::ostringstream oss;
    oss << std::put_time(&tm_buf, fmt.c_str());
    return oss.str();
}

} // namespace ryu_rt

namespace ryu::import_sys::modules::datetime {

template <typename Sig, typename Kind>
inline const std::unordered_map<std::string, Sig>& exports() {
    static const std::unordered_map<std::string, Sig> table = {
        {"now",      {"ryu_rt::ryu_datetime_now",      {},             Kind::String}},
        {"date",     {"ryu_rt::ryu_datetime_date",     {},             Kind::String}},
        {"time",     {"ryu_rt::ryu_datetime_time",     {},             Kind::String}},
        {"strftime", {"ryu_rt::ryu_datetime_strftime", {Kind::String}, Kind::String}},
    };
    return table;
}

} // namespace ryu::import_sys::modules::datetime

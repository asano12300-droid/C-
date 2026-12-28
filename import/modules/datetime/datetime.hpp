#pragma once

#include <cmath>
#include <cstdio>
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

inline std::tm current_utc_tm() {
    std::time_t t = std::time(nullptr);
    std::tm tm_buf{};
#if defined(_WIN32)
    gmtime_s(&tm_buf, &t);
#else
    gmtime_r(&t, &tm_buf);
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

inline std::string format_offset_iso(long long total_seconds) {
    if (total_seconds == 0) {
        return "UTC";
    }
    char sign = total_seconds >= 0 ? '+' : '-';
    long long abs_sec = total_seconds >= 0 ? total_seconds : -total_seconds;
    long long h = abs_sec / 3600;
    long long m = (abs_sec % 3600) / 60;
    std::ostringstream oss;
    oss << "UTC" << sign
        << std::setw(2) << std::setfill('0') << h << ":"
        << std::setw(2) << std::setfill('0') << m;
    return oss.str();
}

// "JST", "UTC", "UTC+09:00", "UTC-05:30" 等を秒オフセットへ変換
inline long long parse_tz_offset_seconds(const std::string& tz) {
    if (tz.empty() || tz == "UTC" || tz == "GMT") return 0;
    if (tz == "JST") return 9LL * 3600LL;

    // "UTC+HH:MM" / "UTC-HH:MM" 形式
    if (tz.size() >= 6 && tz.rfind("UTC", 0) == 0 && (tz[3] == '+' || tz[3] == '-')) {
        long long sign = (tz[3] == '+') ? 1LL : -1LL;
        long long h = 0, m = 0;
        if (std::sscanf(tz.c_str() + 4, "%lld:%lld", &h, &m) >= 1) {
            return sign * (h * 3600LL + m * 60LL);
        }
    }
    return 0;
}

inline std::string format_tz_suffix(long long offset_seconds) {
    char sign = offset_seconds >= 0 ? '+' : '-';
    long long abs_sec = offset_seconds >= 0 ? offset_seconds : -offset_seconds;
    long long h = abs_sec / 3600;
    long long m = (abs_sec % 3600) / 60;
    std::ostringstream oss;
    oss << sign
        << std::setw(2) << std::setfill('0') << h << ":"
        << std::setw(2) << std::setfill('0') << m;
    return oss.str();
}

} // namespace detail

// 引数なし: ローカル時刻
inline std::string ryu_datetime_now() {
    std::tm tm_buf = detail::current_local_tm();
    std::ostringstream oss;
    oss << std::put_time(&tm_buf, "%Y-%m-%d %H:%M:%S");
    return oss.str();
}

// 引数あり: datetime.now(tz)
inline std::string ryu_datetime_now(const std::string& tz) {
    long long offset_sec = detail::parse_tz_offset_seconds(tz);
    std::time_t now_utc = std::time(nullptr) + offset_sec;
    std::tm tm_buf{};
#if defined(_WIN32)
    gmtime_s(&tm_buf, &now_utc);
#else
    gmtime_r(&now_utc, &tm_buf);
#endif
    std::ostringstream oss;
    oss << std::put_time(&tm_buf, "%Y-%m-%d %H:%M:%S")
        << detail::format_tz_suffix(offset_sec);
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

// datetime.timedelta(days=0, seconds=0, microseconds=0, milliseconds=0, minutes=0, hours=0, weeks=0)
// ryu では合計秒数(int)として扱い、演算や timezone への引き渡しに使えるようにする
inline long long ryu_datetime_timedelta(long long days = 0,
                                        long long seconds = 0,
                                        long long microseconds = 0,
                                        long long milliseconds = 0,
                                        long long minutes = 0,
                                        long long hours = 0,
                                        long long weeks = 0) {
    (void)microseconds;
    (void)milliseconds;
    return weeks * 7LL * 86400LL +
           days * 86400LL +
           hours * 3600LL +
           minutes * 60LL +
           seconds;
}

// datetime.timezone(offset, name="")
inline std::string ryu_datetime_timezone(long long offset_seconds) {
    return detail::format_offset_iso(offset_seconds);
}

inline std::string ryu_datetime_timezone(long long offset_seconds, const std::string& name) {
    return name.empty() ? detail::format_offset_iso(offset_seconds) : name;
}

// datetime.UTC
inline std::string ryu_datetime_UTC() {
    return "UTC";
}

} // namespace ryu_rt

namespace ryu::import_sys::modules::datetime {

template <typename Sig, typename Kind>
inline const std::unordered_map<std::string, Sig>& exports() {
    static const std::unordered_map<std::string, Sig> table = {
        {"now",       {"ryu_rt::ryu_datetime_now",       {},             Kind::String}},
        {"date",      {"ryu_rt::ryu_datetime_date",      {},             Kind::String}},
        {"time",      {"ryu_rt::ryu_datetime_time",      {},             Kind::String}},
        {"strftime",  {"ryu_rt::ryu_datetime_strftime",  {Kind::String}, Kind::String}},
        {"timedelta", {"ryu_rt::ryu_datetime_timedelta", {Kind::Int},    Kind::Int}},
        {"timezone",  {"ryu_rt::ryu_datetime_timezone",  {Kind::Int},    Kind::String}},
        {"UTC",       {"ryu_rt::ryu_datetime_UTC",       {},             Kind::String}},
    };
    return table;
}

} // namespace ryu::import_sys::modules::datetime

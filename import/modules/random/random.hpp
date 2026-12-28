#pragma once

#include <algorithm>
#include <random>
#include <string>
#include <unordered_map>

namespace ryu_rt {

inline long long ryu_random_randict(long long num1, long long num2) {
    if (num1 > num2) {
        std::swap(num1, num2);
    }
    thread_local std::mt19937_64 gen([]() {
        std::random_device rd;
        std::seed_seq seq{rd(), rd(), rd(), rd()};
        return std::mt19937_64(seq);
    }());
    std::uniform_int_distribution<long long> dist(num1, num2);
    return dist(gen);
}

} // namespace ryu_rt

namespace ryu::import_sys::modules::random {

template <typename Sig, typename Kind>
inline const std::unordered_map<std::string, Sig>& exports() {
    static const std::unordered_map<std::string, Sig> table = {
        {"randict", {"ryu_rt::ryu_random_randict", {Kind::Int, Kind::Int}, Kind::Int}},
    };
    return table;
}

} // namespace ryu::import_sys::modules::random

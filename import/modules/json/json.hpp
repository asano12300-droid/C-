#pragma once

#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

namespace ryu {

namespace fs = std::filesystem;

struct JsonValue {
    using Null = std::nullptr_t;
    using Bool = bool;
    using Number = double;
    using String = std::string;
    using Array = std::vector<JsonValue>;
    using Object = std::unordered_map<std::string, JsonValue>;

    std::variant<Null, Bool, Number, String, Array, Object> data;

    bool is_object() const { return std::holds_alternative<Object>(data); }
    bool is_array() const { return std::holds_alternative<Array>(data); }
    bool is_string() const { return std::holds_alternative<String>(data); }
    bool is_number() const { return std::holds_alternative<Number>(data); }
    bool is_bool() const { return std::holds_alternative<Bool>(data); }

    const Object& as_object() const {
        if (!is_object()) throw std::runtime_error("json error: expected object");
        return std::get<Object>(data);
    }

    const JsonValue* get(const std::string& key) const {
        const auto& obj = as_object();
        auto it = obj.find(key);
        return (it != obj.end()) ? &it->second : nullptr;
    }
};

class JsonParser {
public:
    explicit JsonParser(std::string src) : src_(std::move(src)) {}

    JsonValue parse() {
        skip_utf8_bom();
        skip_ws();
        JsonValue val = parse_value();
        skip_ws();
        if (pos_ != src_.size()) {
            throw std::runtime_error(
                "json error: trailing characters at pos " + std::to_string(pos_)
            );
        }
        return val;
    }

private:
    std::string src_;
    size_t pos_ = 0;

    void skip_utf8_bom() {
        if (src_.size() >= 3 &&
            static_cast<unsigned char>(src_[0]) == 0xEF &&
            static_cast<unsigned char>(src_[1]) == 0xBB &&
            static_cast<unsigned char>(src_[2]) == 0xBF) {
            pos_ = 3;
        }
    }

    void skip_ws() {
        while (pos_ < src_.size()) {
            unsigned char c = static_cast<unsigned char>(src_[pos_]);
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                ++pos_;
            } else {
                break;
            }
        }
    }

    char peek() const {
        if (pos_ >= src_.size()) throw std::runtime_error("json error: unexpected EOF");
        return src_[pos_];
    }

    JsonValue parse_value() {
        skip_ws();
        char c = peek();
        if (c == '{') return parse_object();
        if (c == '[') return parse_array();
        if (c == '"') return JsonValue{parse_string()};
        if (c == 't') { expect("true"); return JsonValue{true}; }
        if (c == 'f') { expect("false"); return JsonValue{false}; }
        if (c == 'n') { expect("null"); return JsonValue{nullptr}; }
        if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) {
            return JsonValue{parse_number()};
        }
        throw std::runtime_error(
            "json error: unexpected char '" + std::string(1, c) +
            "' (code " + std::to_string(static_cast<unsigned char>(c)) +
            ") at pos " + std::to_string(pos_)
        );
    }

    void expect(const char* lit) {
        for (const char* p = lit; *p; ++p) {
            if (pos_ >= src_.size() || src_[pos_] != *p) {
                throw std::runtime_error(
                    std::string("json error: expected ") + lit + " at pos " + std::to_string(pos_)
                );
            }
            ++pos_;
        }
    }

    static void append_utf8(std::string& out, uint32_t cp) {
        if (cp <= 0x7F) {
            out.push_back(static_cast<char>(cp));
        } else if (cp <= 0x7FF) {
            out.push_back(static_cast<char>(0xC0 | ((cp >> 6) & 0x1F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else if (cp <= 0xFFFF) {
            out.push_back(static_cast<char>(0xE0 | ((cp >> 12) & 0x0F)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else {
            out.push_back(static_cast<char>(0xF0 | ((cp >> 18) & 0x07)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }
    }

    uint32_t parse_hex4() {
        if (pos_ + 4 > src_.size()) {
            throw std::runtime_error("json error: incomplete \\u escape");
        }
        uint32_t val = 0;
        for (int i = 0; i < 4; ++i) {
            char c = src_[pos_++];
            val <<= 4;
            if (c >= '0' && c <= '9') val |= static_cast<uint32_t>(c - '0');
            else if (c >= 'a' && c <= 'f') val |= static_cast<uint32_t>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') val |= static_cast<uint32_t>(c - 'A' + 10);
            else throw std::runtime_error("json error: invalid hex digit in \\u escape");
        }
        return val;
    }

    std::string parse_string() {
        expect("\"");
        std::string out;
        while (pos_ < src_.size()) {
            unsigned char uc = static_cast<unsigned char>(src_[pos_++]);
            if (uc == '"') return out;
            if (uc < 0x20) {
                throw std::runtime_error("json error: unescaped control char in string");
            }
            if (uc == '\\') {
                if (pos_ >= src_.size()) {
                    throw std::runtime_error("json error: bad escape");
                }
                char e = src_[pos_++];
                switch (e) {
                    case '"':  out.push_back('"'); break;
                    case '\\': out.push_back('\\'); break;
                    case '/':  out.push_back('/'); break;
                    case 'b':  out.push_back('\b'); break;
                    case 'f':  out.push_back('\f'); break;
                    case 'n':  out.push_back('\n'); break;
                    case 'r':  out.push_back('\r'); break;
                    case 't':  out.push_back('\t'); break;
                    case 'u': {
                        uint32_t cp = parse_hex4();
                        if (cp >= 0xD800 && cp <= 0xDBFF) {
                            if (pos_ + 2 <= src_.size() && src_[pos_] == '\\' && src_[pos_ + 1] == 'u') {
                                pos_ += 2;
                                uint32_t low = parse_hex4();
                                if (low >= 0xDC00 && low <= 0xDFFF) {
                                    cp = 0x10000 + (((cp - 0xD800) << 10) | (low - 0xDC00));
                                } else {
                                    throw std::runtime_error("json error: invalid UTF-16 surrogate pair");
                                }
                            } else {
                                throw std::runtime_error("json error: missing low surrogate");
                            }
                        }
                        append_utf8(out, cp);
                        break;
                    }
                    default:
                        throw std::runtime_error(
                            std::string("json error: unsupported escape '\\") + e + "'"
                        );
                }
            } else {
                out.push_back(static_cast<char>(uc));
            }
        }
        throw std::runtime_error("json error: unterminated string");
    }

    double parse_number() {
        size_t start = pos_;
        if (src_[pos_] == '-') ++pos_;
        if (pos_ >= src_.size() || !std::isdigit(static_cast<unsigned char>(src_[pos_]))) {
            throw std::runtime_error("json error: invalid number");
        }
        if (src_[pos_] == '0') {
            ++pos_;
        } else {
            while (pos_ < src_.size() && std::isdigit(static_cast<unsigned char>(src_[pos_]))) {
                ++pos_;
            }
        }
        if (pos_ < src_.size() && src_[pos_] == '.') {
            ++pos_;
            if (pos_ >= src_.size() || !std::isdigit(static_cast<unsigned char>(src_[pos_]))) {
                throw std::runtime_error("json error: invalid fraction in number");
            }
            while (pos_ < src_.size() && std::isdigit(static_cast<unsigned char>(src_[pos_]))) {
                ++pos_;
            }
        }
        if (pos_ < src_.size() && (src_[pos_] == 'e' || src_[pos_] == 'E')) {
            ++pos_;
            if (pos_ < src_.size() && (src_[pos_] == '+' || src_[pos_] == '-')) ++pos_;
            if (pos_ >= src_.size() || !std::isdigit(static_cast<unsigned char>(src_[pos_]))) {
                throw std::runtime_error("json error: invalid exponent in number");
            }
            while (pos_ < src_.size() && std::isdigit(static_cast<unsigned char>(src_[pos_]))) {
                ++pos_;
            }
        }

        const std::string token = src_.substr(start, pos_ - start);
        char* end_ptr = nullptr;
        double value = std::strtod(token.c_str(), &end_ptr);
        if (end_ptr == token.c_str() || *end_ptr != '\0') {
            throw std::runtime_error("json error: failed to parse number: " + token);
        }
        return value;
    }

    JsonValue parse_array() {
        expect("[");
        JsonValue::Array arr;
        skip_ws();
        if (peek() == ']') {
            ++pos_;
            return JsonValue{std::move(arr)};
        }
        while (true) {
            arr.push_back(parse_value());
            skip_ws();
            char c = peek();
            if (c == ']') {
                ++pos_;
                break;
            }
            if (c != ',') {
                throw std::runtime_error(
                    "json error: expected ',' or ']' at pos " + std::to_string(pos_) +
                    " (got char code " + std::to_string(static_cast<unsigned char>(c)) + ")"
                );
            }
            ++pos_;
        }
        return JsonValue{std::move(arr)};
    }

    JsonValue parse_object() {
        expect("{");
        JsonValue::Object obj;
        skip_ws();
        if (peek() == '}') {
            ++pos_;
            return JsonValue{std::move(obj)};
        }
        while (true) {
            skip_ws();
            std::string key = parse_string();
            skip_ws();
            expect(":");
            JsonValue val = parse_value();
            obj.emplace(std::move(key), std::move(val));
            skip_ws();
            char c = peek();
            if (c == '}') {
                ++pos_;
                break;
            }
            if (c != ',') {
                throw std::runtime_error(
                    "json error: expected ',' or '}' at pos " + std::to_string(pos_) +
                    " (got char code " + std::to_string(static_cast<unsigned char>(c)) + ")"
                );
            }
            ++pos_;
        }
        return JsonValue{std::move(obj)};
    }
};

inline JsonValue load_json_file(const fs::path& path) {
    if (path.extension() != ".json") {
        throw std::runtime_error("json error: expected .json file, got: " + path.string());
    }
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs) {
        throw std::runtime_error("json error: failed to open " + path.string());
    }
    std::ostringstream buf;
    buf << ifs.rdbuf();
    return JsonParser(buf.str()).parse();
}

namespace import_sys::modules::json {

template <typename Sig, typename Kind>
inline const std::unordered_map<std::string, Sig>& exports() {
    static const std::unordered_map<std::string, Sig> table = {
        {"load",      {"ryu_rt::ryu_json_load",      {Kind::Unknown}, Kind::Unknown}},
        {"dump",      {"ryu_rt::ryu_json_dump",      {Kind::Unknown, Kind::Unknown}, Kind::Void}},
        {"load_file", {"ryu_rt::ryu_json_load_file", {Kind::String}, Kind::Int}},
        {"get_int",   {"ryu_rt::ryu_json_get_int",   {Kind::Int, Kind::String}, Kind::Int}},
        {"get_str",   {"ryu_rt::ryu_json_get_str",   {Kind::Int, Kind::String}, Kind::String}},
        {"print_str", {"ryu_rt::ryu_json_print_str", {Kind::String}, Kind::Void}},
    };
    return table;
}

} // namespace import_sys::modules::json

} // namespace ryu

#pragma once

#include "../import/modules/json/json.hpp"
#include "../import/modules/os/os.hpp"
#include "../import/modules/datetime/datetime.hpp"
#include "../import/modules/time/time.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace ryu_rt {

using RyuList = std::vector<std::string>;

struct FileHandle {
    FileHandle() = default;

    FileHandle(std::string path, std::string mode = "r", std::string encoding = "utf-8")
        : path_(std::move(path)),
          mode_(std::move(mode)),
          encoding_(std::move(encoding)) {
        std::ios::openmode open_flags = std::ios::binary;
        if (mode_.find('r') != std::string::npos) {
            open_flags |= std::ios::in;
        }
        if (mode_.find('w') != std::string::npos) {
            open_flags |= std::ios::out | std::ios::trunc;
        }
        if (mode_.find('a') != std::string::npos) {
            open_flags |= std::ios::out | std::ios::app;
        }
        if (mode_.find('+') != std::string::npos) {
            open_flags |= std::ios::in | std::ios::out;
        }

        stream_.open(path_, open_flags);
        if (!stream_.is_open()) {
            throw std::runtime_error("runtime error: failed to open file: " + path_);
        }
    }

    FileHandle(const FileHandle&) = delete;
    FileHandle& operator=(const FileHandle&) = delete;

    FileHandle(FileHandle&& other) noexcept
        : path_(std::move(other.path_)),
          mode_(std::move(other.mode_)),
          encoding_(std::move(other.encoding_)),
          stream_(std::move(other.stream_)),
          buffer_(std::move(other.buffer_)),
          closed_(other.closed_) {
        other.closed_ = true;
    }

    FileHandle& operator=(FileHandle&& other) noexcept {
        if (this != &other) {
            close();
            path_ = std::move(other.path_);
            mode_ = std::move(other.mode_);
            encoding_ = std::move(other.encoding_);
            stream_ = std::move(other.stream_);
            buffer_ = std::move(other.buffer_);
            closed_ = other.closed_;
            other.closed_ = true;
        }
        return *this;
    }

    const std::string& path() const {
        return path_;
    }

    void write(const std::string& text) {
        if (closed_) {
            throw std::runtime_error("runtime error: I/O operation on closed file");
        }
        buffer_ << text;
    }

    std::string read_all() {
        if (closed_) {
            throw std::runtime_error("runtime error: I/O operation on closed file");
        }
        if (!stream_.is_open()) {
            return "";
        }
        std::ostringstream out;
        out << stream_.rdbuf();
        return out.str();
    }

    void close() {
        if (closed_) return;
        closed_ = true;

        if (stream_.is_open()) {
            const std::string data = buffer_.str();
            if (!data.empty()) {
                stream_.write(data.data(), static_cast<std::streamsize>(data.size()));
            }
            stream_.flush();
            stream_.close();
        }
    }

    ~FileHandle() {
        try {
            close();
        } catch (...) {
        }
    }

private:
    std::string path_;
    std::string mode_;
    std::string encoding_;
    std::fstream stream_;
    std::ostringstream buffer_;
    bool closed_ = false;
};

inline FileHandle open_file(const std::string& path,
                            const std::string& mode = "r",
                            const std::string& encoding = "utf-8") {
    return FileHandle(path, mode, encoding);
}

inline void file_write(FileHandle& f, const std::string& text) {
    f.write(text);
}

inline void file_write_int(FileHandle& f, long long value) {
    f.write(std::to_string(value));
}

inline long long ryu_int(const std::string& s) {
    size_t idx = 0;
    long long v = std::stoll(s, &idx, 10);
    if (idx == 0) {
        throw std::runtime_error("runtime error: int() invalid literal: " + s);
    }
    return v;
}

inline long long ryu_int(long long v) {
    return v;
}

inline std::string ryu_str(long long v) {
    return std::to_string(v);
}

inline std::string ryu_str(const std::string& s) {
    return s;
}

inline RyuList ryu_list(const std::string& text) {
    RyuList lines;
    std::istringstream iss(text);
    std::string line;
    while (std::getline(iss, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        lines.push_back(std::move(line));
    }
    return lines;
}

inline const std::string& ryu_list_at(const RyuList& list, long long index) {
    if (index < 0 || static_cast<size_t>(index) >= list.size()) {
        throw std::runtime_error("runtime error: list index out of range");
    }
    return list[static_cast<size_t>(index)];
}

inline long long ryu_len(const std::string& s) {
    return static_cast<long long>(s.size());
}

template <typename T>
inline long long ryu_len(const std::vector<T>& v) {
    return static_cast<long long>(v.size());
}

inline std::string ryu_input(const std::string& prompt = "") {
    if (!prompt.empty()) {
        std::cout << prompt << std::flush;
    }
    std::string line;
    if (!std::getline(std::cin, line)) {
        return "";
    }
    return line;
}

namespace detail {

inline std::unordered_map<long long, ryu::JsonValue>& json_docs() {
    static std::unordered_map<long long, ryu::JsonValue> docs;
    return docs;
}

inline const ryu::JsonValue& get_json_doc(long long doc_id) {
    auto& docs = json_docs();
    auto it = docs.find(doc_id);
    if (it == docs.end()) {
        throw std::runtime_error("runtime error: invalid json doc_id: " + std::to_string(doc_id));
    }
    return it->second;
}

} // namespace detail

inline long long ryu_json_load_file(const std::string& path) {
    static long long next_id = 1;
    ryu::JsonValue doc = ryu::load_json_file(ryu::fs::path(path));
    long long id = next_id++;
    detail::json_docs().emplace(id, std::move(doc));
    return id;
}

inline long long ryu_json_load(const FileHandle& f) {
    return ryu_json_load_file(f.path());
}

inline long long ryu_json_load_file(const FileHandle& f) {
    return ryu_json_load_file(f.path());
}

inline long long ryu_json_get_int(long long doc_id, const std::string& key) {
    const ryu::JsonValue& doc = detail::get_json_doc(doc_id);
    const ryu::JsonValue* v = doc.get(key);
    if (v == nullptr) {
        throw std::runtime_error("runtime error: json key not found: " + key);
    }
    if (!v->is_number()) {
        throw std::runtime_error("runtime error: json key is not a number: " + key);
    }
    return static_cast<long long>(std::get<ryu::JsonValue::Number>(v->data));
}

inline std::string ryu_json_get_str(long long doc_id, const std::string& key) {
    const ryu::JsonValue& doc = detail::get_json_doc(doc_id);
    const ryu::JsonValue* v = doc.get(key);
    if (v == nullptr) {
        throw std::runtime_error("runtime error: json key not found: " + key);
    }
    if (!v->is_string()) {
        throw std::runtime_error("runtime error: json key is not a string: " + key);
    }
    return std::get<ryu::JsonValue::String>(v->data);
}

// data["name"] が ryu_rt::ryu_list_at(doc_id, "name") として出力された場合用
inline std::string ryu_list_at(long long doc_id, const std::string& key) {
    return ryu_json_get_str(doc_id, key);
}

inline void ryu_json_print_str(const std::string& s) {
    std::cout << s << "\n";
}

} // namespace ryu_rt

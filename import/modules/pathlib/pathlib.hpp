#pragma once

#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>

namespace ryu_rt {

struct RyuPath {
    std::filesystem::path p;

    RyuPath() : p(".") {}
    explicit RyuPath(const std::string& path_str) : p(path_str) {}
    explicit RyuPath(std::filesystem::path path_obj) : p(std::move(path_obj)) {}

    std::string str() const { return p.string(); }
    std::string name() const { return p.filename().string(); }
    std::string stem() const { return p.stem().string(); }
    std::string suffix() const { return p.extension().string(); }

    RyuPath parent() const { return RyuPath(p.parent_path()); }

    bool exists() const {
        std::error_code ec;
        return std::filesystem::exists(p, ec);
    }

    bool is_file() const {
        std::error_code ec;
        return std::filesystem::is_regular_file(p, ec);
    }

    bool is_dir() const {
        std::error_code ec;
        return std::filesystem::is_directory(p, ec);
    }

    RyuPath resolve() const {
        std::error_code ec;
        auto r = std::filesystem::weakly_canonical(p, ec);
        return ec ? RyuPath(std::filesystem::absolute(p, ec)) : RyuPath(r);
    }

    void mkdir(bool parents = false, bool exist_ok = false) const {
        std::error_code ec;
        if (exists() && exist_ok) return;
        if (parents) {
            std::filesystem::create_directories(p, ec);
        } else {
            std::filesystem::create_directory(p, ec);
        }
    }

    std::string read_text() const {
        std::ifstream ifs(p, std::ios::binary);
        if (!ifs.is_open()) {
            throw std::runtime_error("runtime error: failed to read file: " + p.string());
        }
        std::ostringstream oss;
        oss << ifs.rdbuf();
        return oss.str();
    }

    void write_text(const std::string& data) const {
        std::ofstream ofs(p, std::ios::binary | std::ios::trunc);
        if (!ofs.is_open()) {
            throw std::runtime_error("runtime error: failed to write file: " + p.string());
        }
        ofs.write(data.data(), static_cast<std::streamsize>(data.size()));
    }

    RyuPath operator/(const std::string& rhs) const { return RyuPath(p / rhs); }
    RyuPath operator/(const RyuPath& rhs) const { return RyuPath(p / rhs.p); }
};

inline std::ostream& operator<<(std::ostream& os, const RyuPath& path) {
    return os << path.str();
}

inline std::string ryu_pathlib_Path(const std::string& path = ".") {
    return RyuPath(path).str();
}

} // namespace ryu_rt

namespace ryu::import_sys::modules::pathlib {

template <typename Sig, typename Kind>
inline const std::unordered_map<std::string, Sig>& exports() {
    static const std::unordered_map<std::string, Sig> table = {
        {"Path", {"ryu_rt::ryu_pathlib_Path", {Kind::String}, Kind::String}},
    };
    return table;
}

} // namespace ryu::import_sys::modules::pathlib

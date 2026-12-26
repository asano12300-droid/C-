#pragma once

#include "modules/json/json.hpp"
#include "modules/os/os.hpp"
#include "modules/datetime/datetime.hpp"
#include "modules/time/time.hpp"

#include <string>
#include <unordered_map>
#include <vector>

namespace ryu::import_sys {

enum class TypeKind {
    Void,
    Int,
    String,
    List,
    Module,
    Unknown,
};

struct BuiltinFuncSig {
    std::string cpp_symbol;
    std::vector<TypeKind> params;
    TypeKind ret;
};

inline bool is_builtin_module(const std::string& name) {
    return name == "json" || name == "os" || name == "datetime" || name == "time";
}

inline const std::unordered_map<std::string, BuiltinFuncSig>*
get_module_exports(const std::string& module_name) {
    if (module_name == "json")     return &modules::json::exports<BuiltinFuncSig, TypeKind>();
    if (module_name == "os")       return &modules::os::exports<BuiltinFuncSig, TypeKind>();
    if (module_name == "datetime") return &modules::datetime::exports<BuiltinFuncSig, TypeKind>();
    if (module_name == "time")     return &modules::time::exports<BuiltinFuncSig, TypeKind>();
    return nullptr;
}

inline std::string resolve_module_symbol(const std::string& module_name,
                                         const std::string& func_name) {
    if (const auto* exp = get_module_exports(module_name)) {
        auto it = exp->find(func_name);
        if (it != exp->end()) return it->second.cpp_symbol;
    }
    return "";
}

} // namespace ryu::import_sys

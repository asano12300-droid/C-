#include "codegen_cpp.hpp"
#include "embedded_assets.hpp"

#include <stdexcept>
#include <unordered_set>
#include <vector>

namespace ryu {

namespace {
std::vector<std::unordered_set<std::string>>& declared_scopes() {
    static std::vector<std::unordered_set<std::string>> scopes;
    return scopes;
}

bool is_declared(const std::string& name) {
    auto& scopes = declared_scopes();
    for (auto it = scopes.rbegin(); it != scopes.rend(); ++it) {
        if (it->count(name)) return true;
    }
    return false;
}

void mark_declared(const std::string& name) {
    auto& scopes = declared_scopes();
    if (scopes.empty()) scopes.push_back({});
    scopes.back().insert(name);
}
} // namespace

std::string CppCodeGen::generate(const Program& main_prog,
                               const TypeChecker* checker,
                               const std::vector<Program>* modules) {
    out_.str("");
    out_.clear();
    imported_aliases_.clear();
    if (checker) {
        imported_aliases_ = checker->imported_aliases();
    }

    out_ << "#include <iostream>\n"
         << "#include <stdexcept>\n"
         << "#include <string>\n\n"
         << ryu_embedded::os_hpp_src() << "\n"
         << ryu_embedded::json_hpp_src() << "\n"
         << ryu_embedded::datetime_hpp_src() << "\n"
         << ryu_embedded::time_hpp_src() << "\n"
         << ryu_embedded::sys_hpp_src() << "\n"
         << ryu_embedded::random_hpp_src() << "\n"
         << ryu_embedded::pathlib_hpp_src() << "\n"
         << ryu_embedded::typing_hpp_src() << "\n"
         << ryu_embedded::zoneinfo_hpp_src() << "\n"
         << ryu_embedded::re_hpp_src() << "\n"
         << ryu_embedded::http_hpp_src() << "\n"
         << ryu_embedded::import_hpp_src() << "\n"
         << ryu_embedded::runtime_hpp_src() << "\n";

    if (modules) {
        for (const auto& mod : *modules) {
            current_module_ = mod.module_name;
            for (const auto& fn : mod.functions) {
                declared_scopes().clear();
                declared_scopes().push_back({});
                out_ << "auto ryu_m_" << mod.module_name << "_" << fn.name << "(";
                for (size_t i = 0; i < fn.params.size(); ++i) {
                    if (i > 0) out_ << ", ";
                    out_ << "auto " << fn.params[i];
                    mark_declared(fn.params[i]);
                }
                out_ << ") {\n";
                if (fn.body) {
                    for (const auto& s : fn.body->statements) {
                        if (s) s->accept(*this);
                    }
                }
                out_ << "}\n\n";
            }
            declared_scopes().clear();
            declared_scopes().push_back({});
            out_ << "void ryu_init_" << mod.module_name << "() {\n";
            for (const auto& s : mod.top_level) {
                if (s) s->accept(*this);
            }
            out_ << "}\n\n";
        }
    }

    current_module_ = "__main__";
    for (const auto& cls : main_prog.classes) {
        out_ << "struct " << cls.name;
        if (!cls.base_name.empty()) {
            if (cls.base_name == "BaseHTTPRequestHandler") {
                out_ << ": public ryu_rt::BaseHTTPRequestHandler";
            } else {
                out_ << " : public " << cls.base_name;
            }
        }
        out_ << " {\n";
        for (const auto& m : cls.methods) {
            declared_scopes().clear();
            declared_scopes().push_back({});
            if (m.name == "__init__") {
                out_ << "    " << cls.name << "(";
                for (size_t i = 1; i < m.params.size(); ++i) {
                    if (i > 1) out_ << ", ";
                    out_ << "auto " << m.params[i];
                    mark_declared(m.params[i]);
                }
                out_ << ") {\n";
                if (m.body) {
                    for (const auto& s : m.body->statements) {
                        if (s) s->accept(*this);
                    }
                }
                out_ << "    }\n";
            } else {
                out_ << "    auto " << m.name << "(";
                for (size_t i = 1; i < m.params.size(); ++i) {
                    if (i > 1) out_ << ", ";
                    out_ << "auto " << m.params[i];
                    mark_declared(m.params[i]);
                }
                out_ << ") {\n";
                if (m.body) {
                    for (const auto& s : m.body->statements) {
                        if (s) s->accept(*this);
                    }
                }
                out_ << "    }\n";
            }
        }
        out_ << "};\n\n";
    }

    for (const auto& fn : main_prog.functions) {
        declared_scopes().clear();
        declared_scopes().push_back({});
        out_ << "auto ryu_fn_" << fn.name << "(";
        for (size_t i = 0; i < fn.params.size(); ++i) {
            if (i > 0) out_ << ", ";
            out_ << "auto " << fn.params[i];
            mark_declared(fn.params[i]);
        }
        out_ << ") {\n";
        if (fn.body) {
            for (const auto& s : fn.body->statements) {
                if (s) s->accept(*this);
            }
        }
        out_ << "}\n\n";
    }

    declared_scopes().clear();
    declared_scopes().push_back({});
    out_ << "int main(int argc, char** argv) {\n";
    out_ << "    ryu_rt::ryu_sys_init_argv(argc, argv);\n";
    if (modules) {
        for (const auto& mod : *modules) {
            out_ << "    ryu_init_" << mod.module_name << "();\n";
        }
    }
    for (const auto& s : main_prog.top_level) {
        if (s) s->accept(*this);
    }
    out_ << "    return 0;\n}\n";
    return out_.str();
}

std::string CppCodeGen::resolve_callee_cpp(const CallExpr& call) const {
    if (auto sym = ryu::import_sys::resolve_module_symbol(call.module_name, call.callee); !sym.empty()) {
        return sym;
    }

    // ドット付きモジュールを分割して検索 (例: "os.path", "expanduser" -> "os", "path.expanduser")
    if (auto dot = call.module_name.find('.'); dot != std::string::npos) {
        std::string root_mod = call.module_name.substr(0, dot);
        std::string sub_key  = call.module_name.substr(dot + 1) + "." + call.callee;
        if (auto sym = ryu::import_sys::resolve_module_symbol(root_mod, sub_key); !sym.empty()) {
            return sym;
        }
    }

    if (!call.module_name.empty()) {
        return "ryu_m_" + call.module_name + "_" + call.callee;
    }

    if (call.callee == "int")   return "ryu_rt::ryu_int";
    if (call.callee == "str")   return "ryu_rt::ryu_str";
    if (call.callee == "list")  return "ryu_rt::ryu_list";
    if (call.callee == "input") return "ryu_rt::ryu_input";
    if (call.callee == "len") {
        if (call.args.size() != 1) {
            throw std::runtime_error("len() は引数一つだけ取ります");
        }
        return "ryu_rt::ryu_len";
    }
    if (call.callee == "ryu_set_item") return "ryu_rt::ryu_set_item";

    if (auto it = imported_aliases_.find(call.callee); it != imported_aliases_.end()) {
        return it->second;
    }
    if (current_module_ != "__main__") {
        return "ryu_m_" + current_module_ + "_" + call.callee;
    }
    return "ryu_fn_" + call.callee;
}

void CppCodeGen::visit(const NumberExpr& node) { out_ << node.value << "LL"; }

void CppCodeGen::visit(const StringExpr& node) {
    out_ << "std::string(\"";
    for (unsigned char c : node.value) {
        switch (c) {
            case '\\': out_ << "\\\\"; break;
            case '"':  out_ << "\\\""; break;
            case '\n': out_ << "\\n";  break;
            case '\r': out_ << "\\r";  break;
            case '\t': out_ << "\\t";  break;
            default:   out_ << static_cast<char>(c); break;
        }
    }
    out_ << "\")";
}

void CppCodeGen::visit(const VarExpr& node) { out_ << node.name; }

void CppCodeGen::visit(const UnaryExpr& node) {
    out_ << "(" << to_string(node.op);
    if (node.operand) node.operand->accept(*this);
    out_ << ")";
}

void CppCodeGen::visit(const BinaryExpr& node) {
    out_ << "(";
    if (node.left) node.left->accept(*this);
    out_ << " " << to_string(node.op) << " ";
    if (node.right) node.right->accept(*this);
    out_ << ")";
}

void CppCodeGen::visit(const CallExpr& node) {
    // 1) datetime.now().strftime(fmt) -> ryu_rt::ryu_datetime_strftime(datetime.now(), fmt)
    if (node.receiver) {
        if (node.callee == "strftime") {
            out_ << "ryu_rt::ryu_datetime_strftime(";
            node.receiver->accept(*this);
            for (const auto& a : node.args) {
                out_ << ", ";
                if (a) a->accept(*this);
            }
            out_ << ")";
            return;
        }
        node.receiver->accept(*this);
        out_ << "." << node.callee << "(";
        for (size_t i = 0; i < node.args.size(); ++i) {
            if (i > 0) out_ << ", ";
            if (node.args[i]) node.args[i]->accept(*this);
        }
        out_ << ")";
        return;
    }

    // 2) now = datetime.now(); now.strftime(fmt) -> ryu_rt::ryu_datetime_strftime(now, fmt)
    if (!node.module_name.empty() && node.callee == "strftime" &&
        !ryu::import_sys::is_builtin_module(node.module_name) &&
        is_declared(node.module_name)) {
        out_ << "ryu_rt::ryu_datetime_strftime(" << node.module_name;
        for (const auto& a : node.args) {
            out_ << ", ";
            if (a) a->accept(*this);
        }
        out_ << ")";
        return;
    }

    out_ << resolve_callee_cpp(node) << "(";
    for (size_t i = 0; i < node.args.size(); ++i) {
        if (i > 0) out_ << ", ";
        if (node.args[i]) node.args[i]->accept(*this);
    }
    out_ << ")";
}

void CppCodeGen::visit(const IndexExpr& node) {
    out_ << "ryu_rt::ryu_list_at(";
    if (node.target) node.target->accept(*this);
    else out_ << "ryu_rt::RyuList{}";
    out_ << ", ";
    if (node.index) node.index->accept(*this);
    else out_ << "0LL";
    out_ << ")";
}

void CppCodeGen::visit(const MemberExpr& node) {
    if (auto* var = dynamic_cast<const VarExpr*>(node.object.get()); var && var->name == "self") {
        out_ << "this->" << node.member;
        return;
    }
    if (node.object) node.object->accept(*this);
    out_ << "." << node.member;
}

void CppCodeGen::visit(const BlockStmt& node) {
    declared_scopes().push_back({});
    out_ << "{\n";
    for (const auto& s : node.statements) {
        if (s) s->accept(*this);
    }
    out_ << "}\n";
    declared_scopes().pop_back();
}

void CppCodeGen::visit(const LetStmt& node) {
    mark_declared(node.name);
    out_ << "auto " << node.name << " = ";
    if (node.init) node.init->accept(*this);
    out_ << ";\n";
}

void CppCodeGen::visit(const AssignStmt& node) {
    if (!is_declared(node.name)) {
        mark_declared(node.name);
        out_ << "auto ";
    }
    out_ << node.name << " = ";
    if (node.value) node.value->accept(*this);
    out_ << ";\n";
}

void CppCodeGen::visit(const IfStmt& node) {
    out_ << "if (";
    if (node.condition) node.condition->accept(*this);
    out_ << ") ";
    if (node.then_branch) node.then_branch->accept(*this);
    if (node.else_branch) {
        out_ << "else ";
        node.else_branch->accept(*this);
    }
}

void CppCodeGen::visit(const ReturnStmt& node) {
    out_ << "return";
    if (node.value) {
        out_ << " ";
        node.value->accept(*this);
    }
    out_ << ";\n";
}

void CppCodeGen::visit(const PrintStmt& node) {
    out_ << "std::cout << (";
    if (node.expr) node.expr->accept(*this);
    out_ << ") << \"\\n\";\n";
}

void CppCodeGen::visit(const ExprStmt& node) {
    if (node.expr) node.expr->accept(*this);
    out_ << ";\n";
}

void CppCodeGen::visit(const WithStmt& node) {
    if (!is_declared(node.var_name)) {
        mark_declared(node.var_name);
        out_ << "auto ";
    }
    out_ << node.var_name << " = ryu_rt::open_file(";
    if (node.path) node.path->accept(*this);
    if (node.mode) {
        out_ << ", ";
        node.mode->accept(*this);
    } else {
        out_ << ", std::string(\"r\")";
    }
    if (node.encoding) {
        out_ << ", ";
        node.encoding->accept(*this);
    } else {
        out_ << ", std::string(\"utf-8\")";
    }
    out_ << ");\n";

    if (node.body) {
        for (const auto& s : node.body->statements) {
            if (s) s->accept(*this);
        }
    }
    out_ << node.var_name << ".close();\n";
}

void CppCodeGen::visit(const TryStmt& node) {
    // finally がある場合はラムダでまとめておき、成功・失敗の両方で実行する
    if (node.finally_body) {
        out_ << "{\n";
        out_ << "auto __ryu_finally = [&]() {\n";
        node.finally_body->accept(*this);
        out_ << "};\n";
    }

    out_ << "try {\n";
    if (node.try_body) node.try_body->accept(*this);
    out_ << "} ";

    if (node.exc_type == "ValueError") {
        out_ << "catch (const std::invalid_argument& __ryu_e) {\n";
    } else {
        out_ << "catch (const std::exception& __ryu_e) {\n";
    }

    declared_scopes().push_back({});
    if (!node.exc_var.empty()) {
        mark_declared(node.exc_var);
        out_ << "std::string " << node.exc_var << " = __ryu_e.what();\n";
    }
    if (node.except_body) {
        for (const auto& s : node.except_body->statements) {
            if (s) s->accept(*this);
        }
    }
    declared_scopes().pop_back();
    out_ << "}\n";

    if (node.finally_body) {
        out_ << "__ryu_finally();\n";
        out_ << "}\n";
    }
}

void CppCodeGen::visit(const ImportStmt&) {}
void CppCodeGen::visit(const FromImportStmt&) {}

} // namespace ryu

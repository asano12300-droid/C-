#pragma once

#include "ast.hpp"
#include "embedded_assets.hpp"

#include <stdexcept>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace ryu {

using TypeKind = ryu::import_sys::TypeKind;
using BuiltinFuncSig = ryu::import_sys::BuiltinFuncSig;

class TypeChecker final : public ExprVisitor, public StmtVisitor {
public:
    void register_user_module(const std::string& mod_name, const Program& prog) {
        auto& tbl = user_modules_[mod_name];
        for (const auto& fn : prog.functions) {
            tbl.functions.insert(fn.name);
        }
    }

    void check(const Program& prog) {
        current_module_ = prog.module_name;
        for (const auto& fn : prog.functions) {
            functions_[fn.name] = TypeKind::Unknown;
        }
        for (const auto& imp : prog.imports) {
            if (imp) imp->accept(*this);
        }
        for (const auto& fn : prog.functions) {
            scopes_.clear();
            scopes_.push_back({});
            for (const auto& p : fn.params) {
                scopes_.back()[p] = TypeKind::Unknown;
            }
            if (fn.body) fn.body->accept(*this);
        }
        scopes_.clear();
        scopes_.push_back({});
        for (const auto& s : prog.top_level) {
            if (s) s->accept(*this);
        }
    }

    const std::unordered_map<std::string, std::string>& imported_aliases() const {
        return imported_aliases_;
    }

    void visit(const NumberExpr&) override { last_type_ = TypeKind::Int; }
    void visit(const StringExpr&) override { last_type_ = TypeKind::String; }

    void visit(const VarExpr& n) override {
        if (imported_modules_.count(n.name)) {
            last_type_ = TypeKind::Module;
            return;
        }
        last_type_ = lookup_var(n.name);
    }

    void visit(const UnaryExpr& n) override {
        if (n.operand) n.operand->accept(*this);
        last_type_ = (n.op == UnaryOp::Not) ? TypeKind::Int : last_type_;
    }

    void visit(const BinaryExpr& n) override {
        if (n.left) n.left->accept(*this);
        TypeKind lt = last_type_;
        if (n.right) n.right->accept(*this);
        TypeKind rt = last_type_;

        if (n.op == BinaryOp::Add && (lt == TypeKind::String || rt == TypeKind::String)) {
            last_type_ = TypeKind::String;
        } else {
            last_type_ = TypeKind::Int;
        }
    }

    void visit(const TryStmt& n) override {
        if (n.try_body) n.try_body->accept(*this);

        if (n.except_body) {
            scopes_.push_back({});
            if (!n.exc_var.empty()) {
                scopes_.back()[n.exc_var] = TypeKind::String;
            }
            for (const auto& s : n.except_body->statements) {
                if (s) s->accept(*this);
            }
            scopes_.pop_back();
        }

        if (n.finally_body) {
            n.finally_body->accept(*this);
        }
    }
    
    void visit(const CallExpr& n) override {
        for (const auto& a : n.args) {
            if (a) a->accept(*this);
        }

        // 1) メソッド呼び出し (例: datetime.now().strftime("%Y-%m-%d"))
        if (n.receiver) {
            n.receiver->accept(*this);
            TypeKind recv_type = last_type_;
            if (recv_type == TypeKind::String && n.callee == "strftime") {
                if (n.args.size() != 1) {
                    throw std::runtime_error("type error: strftime() expects 1 argument");
                }
                last_type_ = TypeKind::String;
                return;
            }
            last_type_ = TypeKind::Unknown;
            return;
        }

        if (!n.module_name.empty()) {
            // 2) そのままモジュール検索 (例: module="os", callee="getcwd")
            if (const auto* exp = ryu::import_sys::get_module_exports(n.module_name)) {
                auto it = exp->find(n.callee);
                if (it == exp->end()) {
                    throw std::runtime_error(
                        "type error: unknown " + n.module_name + " function '" + n.callee + "'");
                }
                last_type_ = it->second.ret;
                return;
            }
            // 3) ドット付きモジュールを分割して検索 (例: module="os.path", callee="expanduser")
            auto dot = n.module_name.find('.');
            if (dot != std::string::npos) {
                std::string root_mod = n.module_name.substr(0, dot);
                std::string sub_key  = n.module_name.substr(dot + 1) + "." + n.callee;
                if (const auto* exp = ryu::import_sys::get_module_exports(root_mod)) {
                    auto it = exp->find(sub_key);
                    if (it == exp->end()) {
                        throw std::runtime_error(
                            "type error: unknown " + n.module_name + " function '" + n.callee + "'");
                    }
                    last_type_ = it->second.ret;
                    return;
                }
            }
            // 4) 組み込みモジュールなのに exports が見つからない場合
            if (ryu::import_sys::is_builtin_module(n.module_name)) {
                throw std::runtime_error(
                    "type error: builtin module '" + n.module_name + "' exports not found");
            }
            // 5) 変数に対するメソッド呼び出し (例: now = datetime.now(); now.strftime("%Y-%m-%d"))
            if (lookup_var(n.module_name) == TypeKind::String && n.callee == "strftime") {
                if (n.args.size() != 1) {
                    throw std::runtime_error("type error: strftime() expects 1 argument");
                }
                last_type_ = TypeKind::String;
                return;
            }
            auto mit = user_modules_.find(n.module_name);
            if (mit == user_modules_.end() || !mit->second.functions.count(n.callee)) {
                throw std::runtime_error(
                    "type error: module '" + n.module_name + "' has no function '" + n.callee + "'");
            }
            last_type_ = TypeKind::Unknown;
            return;
        }

        if (n.callee == "int")   { last_type_ = TypeKind::Int; return; }
        if (n.callee == "str")   { last_type_ = TypeKind::String; return; }
        if (n.callee == "list")  { last_type_ = TypeKind::List; return; }
        if (n.callee == "input") { last_type_ = TypeKind::String; return; }
        if (n.callee == "len")   { last_type_ = TypeKind::Int; return; }

        auto fit = functions_.find(n.callee);
        last_type_ = (fit != functions_.end()) ? fit->second : TypeKind::Unknown;
    }

    void visit(const IndexExpr& n) override {
        if (n.target) n.target->accept(*this);
        if (n.index) n.index->accept(*this);
        last_type_ = TypeKind::Unknown;
    }

    void visit(const MemberExpr& n) override {
        if (n.object) n.object->accept(*this);
        if (auto* var = dynamic_cast<VarExpr*>(n.object.get())) {
            if (const auto* exp = ryu::import_sys::get_module_exports(var->name)) {
                if (!exp->count(n.member)) {
                    throw std::runtime_error(
                        "type error: unknown member '" + n.member + "' on " + var->name);
                }
            }
        }
        last_type_ = TypeKind::Unknown;
    }

    void visit(const BlockStmt& n) override {
        scopes_.push_back({});
        for (const auto& s : n.statements) {
            if (s) s->accept(*this);
        }
        scopes_.pop_back();
    }

    void visit(const LetStmt& n) override {
        TypeKind t = TypeKind::Unknown;
        if (n.init) {
            n.init->accept(*this);
            t = last_type_;
        }
        if (scopes_.empty()) scopes_.push_back({});
        scopes_.back()[n.name] = t;
    }

    void visit(const AssignStmt& n) override {
        if (n.value) n.value->accept(*this);
        if (scopes_.empty()) scopes_.push_back({});
        scopes_.back()[n.name] = last_type_;
    }

    void visit(const IfStmt& n) override {
        if (n.condition) n.condition->accept(*this);
        if (n.then_branch) n.then_branch->accept(*this);
        if (n.else_branch) n.else_branch->accept(*this);
    }

    void visit(const ReturnStmt& n) override {
        if (n.value) n.value->accept(*this);
    }

    void visit(const PrintStmt& n) override {
        if (n.expr) n.expr->accept(*this);
    }

    void visit(const ExprStmt& n) override {
        if (n.expr) n.expr->accept(*this);
    }

    void visit(const WithStmt& n) override {
        if (n.path) n.path->accept(*this);
        if (n.mode) n.mode->accept(*this);
        if (n.encoding) n.encoding->accept(*this);
        if (scopes_.empty()) scopes_.push_back({});
        scopes_.back()[n.var_name] = TypeKind::Unknown;

        scopes_.push_back({});
        if (n.body) {
            for (const auto& s : n.body->statements) {
                if (s) s->accept(*this);
            }
        }
        scopes_.pop_back();
    }

    void visit(const ImportStmt& n) override {
        if (ryu::import_sys::is_builtin_module(n.module_name)) {
            imported_modules_.insert(n.module_name);
            return;
        }
        if (!user_modules_.count(n.module_name)) {
            throw std::runtime_error("type error: unknown module '" + n.module_name + "'");
        }
        imported_modules_.insert(n.module_name);
    }

    void visit(const FromImportStmt& n) override {
        if (const auto* exp = ryu::import_sys::get_module_exports(n.module_name)) {
            for (const auto& item : n.items) {
                auto it = exp->find(item);
                if (it == exp->end()) {
                    throw std::runtime_error(
                        "type error: cannot import name '" + item + "' from '" + n.module_name + "'");
                }
                check_alias_collision(item, it->second.cpp_symbol);
                imported_aliases_[item] = it->second.cpp_symbol;
            }
            return;
        }
        auto mit = user_modules_.find(n.module_name);
        if (mit == user_modules_.end()) {
            throw std::runtime_error("type error: unknown module '" + n.module_name + "'");
        }
        for (const auto& item : n.items) {
            if (!mit->second.functions.count(item)) {
                throw std::runtime_error(
                    "type error: cannot import name '" + item + "' from '" + n.module_name + "'");
            }
            std::string mangled = "ryu_m_" + n.module_name + "_" + item;
            check_alias_collision(item, mangled);
            imported_aliases_[item] = mangled;
        }
    }

private:
    struct ModuleSymbols {
        std::unordered_set<std::string> functions;
    };

    std::string current_module_ = "__main__";
    TypeKind last_type_ = TypeKind::Unknown;
    std::vector<std::unordered_map<std::string, TypeKind>> scopes_;
    std::unordered_map<std::string, TypeKind> functions_;
    std::unordered_map<std::string, ModuleSymbols> user_modules_;
    std::unordered_set<std::string> imported_modules_;
    std::unordered_map<std::string, std::string> imported_aliases_;

    TypeKind lookup_var(const std::string& name) const {
        for (auto it = scopes_.rbegin(); it != scopes_.rend(); ++it) {
            auto found = it->find(name);
            if (found != it->end()) return found->second;
        }
        return TypeKind::Unknown;
    }

    void check_alias_collision(const std::string& alias, const std::string& sym) {
        auto it = imported_aliases_.find(alias);
        if (it != imported_aliases_.end() && it->second != sym) {
            throw std::runtime_error("type error: imported symbol collision for '" + alias + "'");
        }
    }
};

} // namespace ryu

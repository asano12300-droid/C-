#pragma once

#include "ast.hpp"
#include "type_checker.hpp"

#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace ryu {

class CppCodeGen final : public ExprVisitor, public StmtVisitor {
public:
    std::string generate(const Program& main_prog,
                         const TypeChecker* checker = nullptr,
                         const std::vector<Program>* modules = nullptr);

    void visit(const NumberExpr& node) override;
    void visit(const StringExpr& node) override;
    void visit(const VarExpr& node) override;
    void visit(const UnaryExpr& node) override;
    void visit(const BinaryExpr& node) override;
    void visit(const CallExpr& node) override;
    void visit(const IndexExpr& node) override;
    void visit(const MemberExpr& node) override;

    void visit(const BlockStmt& node) override;
    void visit(const LetStmt& node) override;
    void visit(const AssignStmt& node) override;
    void visit(const IfStmt& node) override;
    void visit(const ReturnStmt& node) override;
    void visit(const PrintStmt& node) override;
    void visit(const ExprStmt& node) override;
    void visit(const WithStmt& node) override;
    void visit(const ImportStmt& node) override;
    void visit(const FromImportStmt& node) override;
    void visit(const TryStmt& node) override;

private:
    std::ostringstream out_;
    std::string current_module_ = "__main__";
    std::unordered_map<std::string, std::string> imported_aliases_;

    std::string resolve_callee_cpp(const CallExpr& call) const;
};

} // namespace ryu

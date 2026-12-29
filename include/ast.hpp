#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace ryu {

enum class UnaryOp {
    Neg,
    Not,
};

inline const char* to_string(UnaryOp op) {
    switch (op) {
        case UnaryOp::Neg: return "-";
        case UnaryOp::Not: return "!";
    }
    return "";
}

enum class BinaryOp {
    Add,
    Sub,
    Mul,
    Div,
    Mod,
    Eq,
    Ne,
    Lt,
    Le,
    Gt,
    Ge,
    And,
    Or,
};

inline const char* to_string(BinaryOp op) {
    switch (op) {
        case BinaryOp::Add: return "+";
        case BinaryOp::Sub: return "-";
        case BinaryOp::Mul: return "*";
        case BinaryOp::Div: return "/";
        case BinaryOp::Mod: return "%";
        case BinaryOp::Eq:  return "==";
        case BinaryOp::Ne:  return "!=";
        case BinaryOp::Lt:  return "<";
        case BinaryOp::Le:  return "<=";
        case BinaryOp::Gt:  return ">";
        case BinaryOp::Ge:  return ">=";
        case BinaryOp::And: return "&&";
        case BinaryOp::Or:  return "||";
    }
    return "";
}

struct NumberExpr;
struct StringExpr;
struct VarExpr;
struct UnaryExpr;
struct BinaryExpr;
struct CallExpr;
struct IndexExpr;
struct MemberExpr;

struct BlockStmt;
struct LetStmt;
struct AssignStmt;
struct IfStmt;
struct ReturnStmt;
struct PrintStmt;
struct ExprStmt;
struct ImportStmt;
struct FromImportStmt;
struct WithStmt;
struct TryStmt;

class ExprVisitor {
public:
    virtual ~ExprVisitor() = default;
    virtual void visit(const NumberExpr&) = 0;
    virtual void visit(const StringExpr&) = 0;
    virtual void visit(const VarExpr&) = 0;
    virtual void visit(const UnaryExpr&) = 0;
    virtual void visit(const BinaryExpr&) = 0;
    virtual void visit(const CallExpr&) = 0;
    virtual void visit(const IndexExpr&) = 0;
    virtual void visit(const MemberExpr&) = 0;
};

class StmtVisitor {
public:
    virtual ~StmtVisitor() = default;
    virtual void visit(const BlockStmt&) = 0;
    virtual void visit(const LetStmt&) = 0;
    virtual void visit(const AssignStmt&) = 0;
    virtual void visit(const IfStmt&) = 0;
    virtual void visit(const ReturnStmt&) = 0;
    virtual void visit(const PrintStmt&) = 0;
    virtual void visit(const ExprStmt&) = 0;
    virtual void visit(const ImportStmt&) = 0;
    virtual void visit(const FromImportStmt&) = 0;
    virtual void visit(const WithStmt&) = 0;
    virtual void visit(const TryStmt&) = 0;
};

struct Expr {
    virtual ~Expr() = default;
    virtual void accept(ExprVisitor& v) const = 0;
};

struct Stmt {
    virtual ~Stmt() = default;
    virtual void accept(StmtVisitor& v) const = 0;
};

using ExprPtr = std::unique_ptr<Expr>;
using StmtPtr = std::unique_ptr<Stmt>;

struct NumberExpr final : Expr {
    long long value = 0;
    explicit NumberExpr(long long v) : value(v) {}
    void accept(ExprVisitor& v) const override { v.visit(*this); }
};

struct StringExpr final : Expr {
    std::string value;
    explicit StringExpr(std::string v) : value(std::move(v)) {}
    void accept(ExprVisitor& v) const override { v.visit(*this); }
};

struct VarExpr final : Expr {
    std::string name;
    explicit VarExpr(std::string n) : name(std::move(n)) {}
    void accept(ExprVisitor& v) const override { v.visit(*this); }
};

struct UnaryExpr final : Expr {
    UnaryOp op;
    ExprPtr operand;
    UnaryExpr(UnaryOp o, ExprPtr opnd) : op(o), operand(std::move(opnd)) {}
    void accept(ExprVisitor& v) const override { v.visit(*this); }
};

struct BinaryExpr final : Expr {
    BinaryOp op;
    ExprPtr left;
    ExprPtr right;
    BinaryExpr(BinaryOp o, ExprPtr l, ExprPtr r)
        : op(o), left(std::move(l)), right(std::move(r)) {}
    void accept(ExprVisitor& v) const override { v.visit(*this); }
};

struct CallExpr final : Expr {
    std::string callee;
    std::vector<ExprPtr> args;
    std::string module_name;
    ExprPtr receiver;

    CallExpr(std::string c, std::vector<ExprPtr> a, std::string m = "", ExprPtr r = nullptr)
        : callee(std::move(c)), args(std::move(a)), module_name(std::move(m)), receiver(std::move(r)) {}
        
    void accept(ExprVisitor& v) const override { v.visit(*this); }
};

struct IndexExpr final : Expr {
    ExprPtr target;
    ExprPtr index;
    IndexExpr(ExprPtr t, ExprPtr i) : target(std::move(t)), index(std::move(i)) {}
    void accept(ExprVisitor& v) const override { v.visit(*this); }
};

struct MemberExpr final : Expr {
    ExprPtr object;
    std::string member;
    MemberExpr(ExprPtr obj, std::string m) : object(std::move(obj)), member(std::move(m)) {}
    void accept(ExprVisitor& v) const override { v.visit(*this); }
};

struct BlockStmt final : Stmt {
    std::vector<StmtPtr> statements;
    void accept(StmtVisitor& v) const override { v.visit(*this); }
};

struct LetStmt final : Stmt {
    std::string name;
    ExprPtr init;
    LetStmt(std::string n, ExprPtr i) : name(std::move(n)), init(std::move(i)) {}
    void accept(StmtVisitor& v) const override { v.visit(*this); }
};

struct AssignStmt final : Stmt {
    std::string name;
    ExprPtr value;
    AssignStmt(std::string n, ExprPtr v) : name(std::move(n)), value(std::move(v)) {}
    void accept(StmtVisitor& v) const override { v.visit(*this); }
};

struct IfStmt final : Stmt {
    ExprPtr condition;
    StmtPtr then_branch;
    StmtPtr else_branch;
    IfStmt(ExprPtr c, StmtPtr t, StmtPtr e = nullptr)
        : condition(std::move(c)), then_branch(std::move(t)), else_branch(std::move(e)) {}
    void accept(StmtVisitor& v) const override { v.visit(*this); }
};

struct ReturnStmt final : Stmt {
    ExprPtr value;
    explicit ReturnStmt(ExprPtr v = nullptr) : value(std::move(v)) {}
    void accept(StmtVisitor& v) const override { v.visit(*this); }
};

struct PrintStmt final : Stmt {
    ExprPtr expr;
    explicit PrintStmt(ExprPtr e) : expr(std::move(e)) {}
    void accept(StmtVisitor& v) const override { v.visit(*this); }
};

struct ExprStmt final : Stmt {
    ExprPtr expr;
    explicit ExprStmt(ExprPtr e) : expr(std::move(e)) {}
    void accept(StmtVisitor& v) const override { v.visit(*this); }
};

struct ImportStmt final : Stmt {
    std::string module_name;
    explicit ImportStmt(std::string m) : module_name(std::move(m)) {}
    void accept(StmtVisitor& v) const override { v.visit(*this); }
};

struct FromImportStmt final : Stmt {
    std::string module_name;
    std::vector<std::string> items;
    FromImportStmt(std::string m, std::vector<std::string> it)
        : module_name(std::move(m)), items(std::move(it)) {}
    void accept(StmtVisitor& v) const override { v.visit(*this); }
};

struct WithStmt final : Stmt {
    ExprPtr path;
    ExprPtr mode;
    ExprPtr encoding;
    std::string var_name;
    std::unique_ptr<BlockStmt> body;

    WithStmt(ExprPtr path, ExprPtr mode, ExprPtr encoding,
             std::string var_name, std::unique_ptr<BlockStmt> body)
        : path(std::move(path)),
          mode(std::move(mode)),
          encoding(std::move(encoding)),
          var_name(std::move(var_name)),
          body(std::move(body)) {}

    void accept(StmtVisitor& v) const override { v.visit(*this); }
};

struct TryStmt final : Stmt {
    std::unique_ptr<BlockStmt> try_body;
    std::string exc_type; // "ValueError", "Exception", "" (省略時)
    std::string exc_var; // 例: "e" (省略時は "")
    std::unique_ptr<BlockStmt> except_body;
    std::unique_ptr<BlockStmt> finally_body; // nullptr 可

    TryStmt(std::unique_ptr<BlockStmt> tb,
            std::string et,
            std::string ev,
            std::unique_ptr<BlockStmt> eb,
            std::unique_ptr<BlockStmt> fb = nullptr)
        : try_body(std::move(tb)),
          exc_type(std::move(et)),
          exc_var(std::move(ev)),
          except_body(std::move(eb)),
          finally_body(std::move(fb)) {}

    void accept(StmtVisitor& v) const override {v.visit(*this);}
};

struct FunctionDecl {
    std::string name;
    std::vector<std::string> params;
    std::unique_ptr<BlockStmt> body;
};

struct ClassDecl {
    std::string name;
    std::string base_name;
    std::vector<FunctionDecl> methods;
};

struct Program {
    std::string module_name;
    std::vector<StmtPtr> imports;
    std::vector<ClassDecl> classes;
    std::vector<FunctionDecl> functions;
    std::vector<StmtPtr> top_level;
};

} // namespace ryu

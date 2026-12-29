#pragma once

#include "ast.hpp"

#include <cctype>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace ryu {

enum class TokenKind {
    Eof,
    Newline,
    Indent,
    Dedent,
    Ident,
    Number,
    String,
    FString,

    KwTry,
    KwExcept,
    KwFinally,
    KwWith,
    KwAs,
    KwFn,
    KwIf,
    KwElse,
    KwReturn,
    KwPrint,
    KwImport,
    KwFrom,

    LParen,    // (
    RParen,    // )
    LBrace,    // {
    RBrace,    // }
    LBracket,  // [
    RBracket,  // ]
    Comma,     // ,
    Dot,       // .
    Colon,     // :
    Semicolon, // ;
    Assign,    // =

    Plus,      // +
    Minus,     // -
    Star,      // *
    Slash,     // /
    Percent,   // %
    Bang,      // !
    EqEq,      // ==
    NotEq,     // !=
    Lt,        // <
    LtEq,      // <=
    Gt,        // >
    GtEq,      // >=
    AndAnd,    // &&
    OrOr,      // ||
};

struct Token {
    TokenKind kind = TokenKind::Eof;
    std::string lexeme;
    int line = 1;
};

class Lexer {
public:
    explicit Lexer(std::string src) : src_(std::move(src)) {}

    std::vector<Token> tokenize() {
        std::vector<Token> tokens;
        indent_stack_ = {0};
        at_line_start_ = true;
        nesting_depth_ = 0;

        while (!is_at_end()) {
            // 行頭かつ括弧の外側ならインデント量を計算する
            if (at_line_start_ && nesting_depth_ == 0) {
                int spaces = 0;
                while (!is_at_end() && (peek() == ' ' || peek() == '\t')) {
                    if (advance() == '\t') spaces += 4;
                    else spaces += 1;
                }

                // 空行（改行のみ）はスキップ
                if (!is_at_end() && (peek() == '\r' || peek() == '\n')) {
                    if (peek() == '\r') advance();
                    if (!is_at_end() && peek() == '\n') advance();
                    continue;
                }

                // コメント行はスキップ
                if (!is_at_end() && peek() == '/' && peek_next() == '/') {
                    while (!is_at_end() && peek() != '\n') advance();
                    continue;
                }

                if (is_at_end()) break;

                int current_indent = indent_stack_.back();
                if (spaces > current_indent) {
                    indent_stack_.push_back(spaces);
                    tokens.push_back(Token{TokenKind::Indent, "<INDENT>", line_});
                } else if (spaces < current_indent) {
                    while (!indent_stack_.empty() && spaces < indent_stack_.back()) {
                        indent_stack_.pop_back();
                        tokens.push_back(Token{TokenKind::Dedent, "<DEDENT>", line_});
                    }
                    if (indent_stack_.empty() || indent_stack_.back() != spaces) {
                        throw std::runtime_error(
                            "lex error: inconsistent indentation at line " + std::to_string(line_));
                    }
                }
                at_line_start_ = false;
            }

            char c = peek();
            if (c == ' ' || c == '\t' || c == '\r') {
                advance();
                continue;
            }
            if (c == '\n') {
                int nl_line = line_;
                advance();
                if (nesting_depth_ == 0) {
                    if (!tokens.empty() &&
                        tokens.back().kind != TokenKind::Newline &&
                        tokens.back().kind != TokenKind::Indent &&
                        tokens.back().kind != TokenKind::Dedent) {
                        tokens.push_back(Token{TokenKind::Newline, "\\n", nl_line});
                    }
                    at_line_start_ = true;
                }
                continue;
            }
            if (c == '/' && peek_next() == '/') {
                while (!is_at_end() && peek() != '\n') advance();
                continue;
            }

            int start_line = line_;
            // f"..." (f'...' は非対応)
            if ((c == 'f' || c == 'F') && peek_next() == '"') {
                advance(); // 'f' / 'F' を消費
                tokens.push_back(Token{TokenKind::FString, read_string(), start_line});
            } else if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') {
                std::string ident = read_ident();
                tokens.push_back(Token{keyword_or_ident(ident), std::move(ident), start_line});
            } else if (std::isdigit(static_cast<unsigned char>(c))) {
                tokens.push_back(Token{TokenKind::Number, read_number(), start_line});
            } else if (c == '"') {
                // """...""" はプレフィックスなしでも FString（{name} を展開）として扱う
                bool is_triple = (peek_next() == '"' && pos_ + 2 < src_.size() && src_[pos_ + 2] == '"');
                TokenKind kind = is_triple ? TokenKind::FString : TokenKind::String;
                tokens.push_back(Token{kind, read_string(), start_line});
            } else if (c == '\'') {
                tokens.push_back(Token{TokenKind::String, read_string(), start_line});
            } else {
                Token tok = read_symbol(start_line);
                if (tok.kind == TokenKind::LParen || tok.kind == TokenKind::LBracket || tok.kind == TokenKind::LBrace) {
                    ++nesting_depth_;
                } else if (tok.kind == TokenKind::RParen || tok.kind == TokenKind::RBracket || tok.kind == TokenKind::RBrace) {
                    if (nesting_depth_ > 0) --nesting_depth_;
                }
                tokens.push_back(std::move(tok));
            }
        }

        // 末尾に改行がなければ論理改行を補う
        if (!tokens.empty() &&
            tokens.back().kind != TokenKind::Newline &&
            tokens.back().kind != TokenKind::Dedent &&
            tokens.back().kind != TokenKind::Indent) {
            tokens.push_back(Token{TokenKind::Newline, "\\n", line_});
        }

        // 残っているインデントをすべて閉じる
        while (indent_stack_.size() > 1) {
            indent_stack_.pop_back();
            tokens.push_back(Token{TokenKind::Dedent, "<DEDENT>", line_});
        }

        tokens.push_back(Token{TokenKind::Eof, "", line_});
        return tokens;
    }

private:
    std::string src_;
    size_t pos_ = 0;
    int line_ = 1;
    std::vector<int> indent_stack_ = {0};
    bool at_line_start_ = true;
    int nesting_depth_ = 0;

    bool is_at_end() const { return pos_ >= src_.size(); }
    char peek() const { return is_at_end() ? '\0' : src_[pos_]; }
    char peek_next() const { return (pos_ + 1 >= src_.size()) ? '\0' : src_[pos_ + 1]; }

    char advance() {
        char c = src_[pos_++];
        if (c == '\n') ++line_;
        return c;
    }

    std::string read_ident() {
        size_t start = pos_;
        while (!is_at_end() &&
               (std::isalnum(static_cast<unsigned char>(peek())) || peek() == '_')) {
            advance();
        }
        return src_.substr(start, pos_ - start);
    }

    std::string read_number() {
        size_t start = pos_;
        while (!is_at_end() && std::isdigit(static_cast<unsigned char>(peek()))) {
            advance();
        }
        return src_.substr(start, pos_ - start);
    }

    std::string read_string() {
        char quote = advance(); // '"' または '\''
        bool is_triple = false;
        if (peek() == quote && peek_next() == quote) {
            is_triple = true;
            advance();
            advance();
        }

        std::string out;
        while (!is_at_end()) {
            if (is_triple) {
                if (peek() == quote && peek_next() == quote &&
                    (pos_ + 2 < src_.size() && src_[pos_ + 2] == quote)) {
                    advance();
                    advance();
                    advance();
                    return out;
                }
            } else if (peek() == quote) {
                advance();
                return out;
            }

            char c = advance();
            if (c == '\\' && !is_at_end()) {
                char esc = advance();
                switch (esc) {
                    case 'n':  out.push_back('\n'); break;
                    case 'r':  out.push_back('\r'); break;
                    case 't':  out.push_back('\t'); break;
                    case '\\': out.push_back('\\'); break;
                    case '"':  out.push_back('"');  break;
                    case '\'': out.push_back('\''); break;
                    default:   out.push_back(esc);  break;
                }
            } else {
                out.push_back(c);
            }
        }
        throw std::runtime_error("lex error: unterminated string literal");
    }

    static TokenKind keyword_or_ident(const std::string& s) {
        if (s == "with")   return TokenKind::KwWith;
        if (s == "as")     return TokenKind::KwAs;
        if (s == "def")    return TokenKind::KwFn;
        if (s == "if")     return TokenKind::KwIf;
        if (s == "else")   return TokenKind::KwElse;
        if (s == "return") return TokenKind::KwReturn;
        if (s == "print")  return TokenKind::KwPrint;
        if (s == "import") return TokenKind::KwImport;
        if (s == "from")   return TokenKind::KwFrom;
        if (s == "try") return TokenKind::KwTry;
        if (s == "except") return TokenKind::KwExcept;
        if (s == "finally") return TokenKind::KwFinally;
        return TokenKind::Ident;
    }

    Token read_symbol(int line) {
        char first = advance();
        switch (first) {
            case '(': return Token{TokenKind::LParen, "(", line};
            case ')': return Token{TokenKind::RParen, ")", line};
            case '{': return Token{TokenKind::LBrace, "{", line};
            case '}': return Token{TokenKind::RBrace, "}", line};
            case '[': return Token{TokenKind::LBracket, "[", line};
            case ']': return Token{TokenKind::RBracket, "]", line};
            case ',': return Token{TokenKind::Comma, ",", line};
            case '.': return Token{TokenKind::Dot, ".", line};
            case ':': return Token{TokenKind::Colon, ":", line};
            case ';': return Token{TokenKind::Semicolon, ";", line};
            case '+': return Token{TokenKind::Plus, "+", line};
            case '-': return Token{TokenKind::Minus, "-", line};
            case '*': return Token{TokenKind::Star, "*", line};
            case '/': return Token{TokenKind::Slash, "/", line};
            case '%': return Token{TokenKind::Percent, "%", line};
            case '=':
                if (peek() == '=') {
                    char second = advance();
                    return Token{TokenKind::EqEq, std::string(1, first) + second, line};
                }
                return Token{TokenKind::Assign, "=", line};
            case '!':
                if (peek() == '=') {
                    char second = advance();
                    return Token{TokenKind::NotEq, std::string(1, first) + second, line};
                }
                return Token{TokenKind::Bang, "!", line};
            case '<':
                if (peek() == '=') {
                    char second = advance();
                    return Token{TokenKind::LtEq, std::string(1, first) + second, line};
                }
                return Token{TokenKind::Lt, "<", line};
            case '>':
                if (peek() == '=') {
                    char second = advance();
                    return Token{TokenKind::GtEq, std::string(1, first) + second, line};
                }
                return Token{TokenKind::Gt, ">", line};
            case '&':
                if (peek() == '&') {
                    char second = advance();
                    return Token{TokenKind::AndAnd, std::string(1, first) + second, line};
                }
                break;
            case '|':
                if (peek() == '|') {
                    char second = advance();
                    return Token{TokenKind::OrOr, std::string(1, first) + second, line};
                }
                break;
            default:
                break;
        }
        throw std::runtime_error(
            "lex error: unexpected character '" + std::string(1, first) +
            "' at line " + std::to_string(line));
    }
};

class Parser {
public:
    explicit Parser(std::vector<Token> tokens) : tokens_(std::move(tokens)) {}

    Program parse_program(std::string module_name = "__main__") {
        Program prog;
        prog.module_name = std::move(module_name);
        skip_newlines();
        while (!check(TokenKind::Eof)) {
            if (check(TokenKind::KwImport)) {
                prog.imports.push_back(parse_import());
            } else if (check(TokenKind::KwFrom)) {
                prog.imports.push_back(parse_from_import());
            } else if (check(TokenKind::KwFn)) {
                prog.functions.push_back(parse_function());
            } else {
                prog.top_level.push_back(parse_statement());
            }
            skip_newlines();
        }
        return prog;
    }

private:
    std::vector<Token> tokens_;
    size_t pos_ = 0;

    const Token& peek() const { return tokens_[pos_]; }
    const Token& peek_next() const {
        return (pos_ + 1 < tokens_.size()) ? tokens_[pos_ + 1] : tokens_.back();
    }
    bool check(TokenKind k) const { return peek().kind == k; }
    bool is_at_end() const { return check(TokenKind::Eof); }

    const Token& advance() {
        if (!is_at_end()) ++pos_;
        return tokens_[pos_ - 1];
    }

    bool match(TokenKind k) {
        if (check(k)) {
            advance();
            return true;
        }
        return false;
    }

    void skip_newlines() {
        while (match(TokenKind::Newline)) {}
    }

    void consume_stmt_end() {
        match(TokenKind::Semicolon);
        skip_newlines();
    }

    const Token& consume(TokenKind k, const std::string& msg) {
        if (!check(k)) {
            throw std::runtime_error(
                "parse error at line " + std::to_string(peek().line) + ": " + msg);
        }
        return advance();
    }

    static bool flatten_dotted_name(const Expr* expr, std::string& out) {
        if (auto* var = dynamic_cast<const VarExpr*>(expr)) {
            out = var->name;
            return true;
        }
        if (auto* member = dynamic_cast<const MemberExpr*>(expr)) {
            std::string prefix;
            if (!flatten_dotted_name(member->object.get(), prefix)) {
                return false;
            }
            out = prefix + "." + member->member;
            return true;
        }
        return false;
    }

    StmtPtr parse_import() {
        consume(TokenKind::KwImport, "expected 'import'");
        const Token& mod = consume(TokenKind::Ident, "expected module name");
        consume_stmt_end();
        return std::make_unique<ImportStmt>(mod.lexeme);
    }

    StmtPtr parse_from_import() {
        consume(TokenKind::KwFrom, "expected 'from'");
        const Token& mod = consume(TokenKind::Ident, "expected module name");
        consume(TokenKind::KwImport, "expected 'import'");
        std::vector<std::string> items;
        do {
            const Token& item = consume(TokenKind::Ident, "expected imported symbol");
            items.push_back(item.lexeme);
        } while (match(TokenKind::Comma));
        consume_stmt_end();
        return std::make_unique<FromImportStmt>(mod.lexeme, std::move(items));
    }

    StmtPtr parse_try_stmt() {
        consume(TokenKind::KwTry, "expected 'try'");
        consume(TokenKind::Colon, "expected ':' after 'try'");
        auto try_body = parse_block();

        skip_newlines();
        if (!check(TokenKind::KwExcept)) {
            throw std::runtime_error(
                "parse error at line " + std::to_string(peek().line) +
                ": 'try' requires an 'except' block");
        }
        consume(TokenKind::KwExcept, "expected 'except'");

        std::string exc_type;
        std::string exc_var;

        // except ValueError as e: / except ValueError: / except: に対応
        if (check(TokenKind::Ident)) {
            exc_type = advance().lexeme;
            if (match(TokenKind::KwAs)) {
                exc_var = consume(TokenKind::Ident, "expected variable name after 'as'").lexeme;
            }
        }
        consume(TokenKind::Colon, "expected ':' after 'except'");
        auto except_body = parse_block();

        std::unique_ptr<BlockStmt> finally_body = nullptr;
        skip_newlines();
        if (match(TokenKind::KwFinally)) {
            consume(TokenKind::Colon, "expected ':' after 'finally'");
            finally_body = parse_block();
        }

        return std::make_unique<TryStmt>(
            std::move(try_body),
            std::move(exc_type),
            std::move(exc_var),
            std::move(except_body),
            std::move(finally_body)
        );
    }
    FunctionDecl parse_function() {
        consume(TokenKind::KwFn, "expected 'fn'");
        const Token& name = consume(TokenKind::Ident, "expected function name");
        consume(TokenKind::LParen, "expected '('");

        FunctionDecl fn;
        fn.name = name.lexeme;
        if (!check(TokenKind::RParen)) {
            do {
                const Token& param = consume(TokenKind::Ident, "expected parameter name");
                fn.params.push_back(param.lexeme);
            } while (match(TokenKind::Comma));
        }
        consume(TokenKind::RParen, "expected ')'");
        match(TokenKind::Colon); // ':' あり / '{' のどちらでも許容
        fn.body = parse_block();
        return fn;
    }

    std::unique_ptr<BlockStmt> parse_block() {
        // パターン1: 従来の { ... } ブロック
        if (check(TokenKind::LBrace)) {
            consume(TokenKind::LBrace, "expected '{'");
            auto block = std::make_unique<BlockStmt>();
            skip_newlines();
            while (!check(TokenKind::RBrace) && !is_at_end()) {
                block->statements.push_back(parse_statement());
                skip_newlines();
            }
            consume(TokenKind::RBrace, "expected '}'");
            return block;
        }

        // パターン2: Python 風のインデントブロック (NEWLINE -> INDENT -> ... -> DEDENT)
        consume(TokenKind::Newline, "expected newline before indented block");
        skip_newlines();
        consume(TokenKind::Indent, "expected indented block");

        auto block = std::make_unique<BlockStmt>();
        skip_newlines();
        while (!check(TokenKind::Dedent) && !is_at_end()) {
            block->statements.push_back(parse_statement());
            skip_newlines();
        }
        consume(TokenKind::Dedent, "expected dedent after block");
        return block;
    }

    StmtPtr parse_with_stmt() {
        consume(TokenKind::KwWith, "expected 'with'");
        const Token& fn_tok = consume(TokenKind::Ident, "expected 'open' after 'with'");
        if (fn_tok.lexeme != "open") {
            throw std::runtime_error(
                "parse error at line " + std::to_string(fn_tok.line) +
                ": expected 'open' after 'with'");
        }
        consume(TokenKind::LParen, "expected '(' after 'open'");

        ExprPtr path = parse_expr();
        ExprPtr mode = nullptr;
        ExprPtr encoding = nullptr;

        while (match(TokenKind::Comma)) {
            if (check(TokenKind::Ident) && peek_next().kind == TokenKind::Assign) {
                std::string kw = advance().lexeme;
                advance(); // '='
                if (kw == "encoding") {
                    encoding = parse_expr();
                } else if (kw == "mode") {
                    mode = parse_expr();
                } else {
                    throw std::runtime_error(
                        "parse error: unknown keyword argument '" + kw + "' in open()");
                }
            } else {
                mode = parse_expr();
            }
        }

        consume(TokenKind::RParen, "expected ')' after open() arguments");
        consume(TokenKind::KwAs, "expected 'as' after open(...)");
        std::string var_name = consume(TokenKind::Ident, "expected variable name after 'as'").lexeme;
        consume(TokenKind::Colon, "expected ':' after 'with ... as " + var_name + "'");

        auto body = parse_block();

        return std::make_unique<WithStmt>(
            std::move(path),
            std::move(mode),
            std::move(encoding),
            std::move(var_name),
            std::move(body)
        );
    }

    StmtPtr parse_statement() {
        skip_newlines();
        if (check(TokenKind::LBrace)) return parse_block();
        if (check(TokenKind::KwWith)) return parse_with_stmt();
        if (check(TokenKind::KwImport)) return parse_import();
        if (check(TokenKind::KwFrom)) return parse_from_import();
        if (match(TokenKind::KwIf)) return parse_if();
        if (match(TokenKind::KwReturn)) return parse_return();
        if (match(TokenKind::KwPrint)) return parse_print();
        if (check(TokenKind::KwTry)) return parse_try_stmt();
        if (check(TokenKind::Ident) && peek_next().kind == TokenKind::Assign) {
            std::string name = advance().lexeme;
            advance();
            ExprPtr val = parse_expr();
            consume_stmt_end();
            return std::make_unique<AssignStmt>(std::move(name), std::move(val));
        }

        ExprPtr expr = parse_expr();
        consume_stmt_end();
        return std::make_unique<ExprStmt>(std::move(expr));
    }

    StmtPtr parse_if() {
        consume(TokenKind::LParen, "expected '(' after 'if'");
        ExprPtr cond = parse_expr();
        consume(TokenKind::RParen, "expected ')' after if condition");
        match(TokenKind::Colon);
        StmtPtr then_branch = check(TokenKind::Newline) || check(TokenKind::LBrace)
            ? static_cast<StmtPtr>(parse_block())
            : parse_statement();
        StmtPtr else_branch = nullptr;
        skip_newlines();
        if (match(TokenKind::KwElse)) {
            match(TokenKind::Colon);
            else_branch = check(TokenKind::Newline) || check(TokenKind::LBrace)
                ? static_cast<StmtPtr>(parse_block())
                : parse_statement();
        }
        return std::make_unique<IfStmt>(
            std::move(cond), std::move(then_branch), std::move(else_branch));
    }

    StmtPtr parse_return() {
        ExprPtr val = nullptr;
        if (!check(TokenKind::Semicolon) &&
            !check(TokenKind::Newline) &&
            !check(TokenKind::RBrace) &&
            !check(TokenKind::Dedent) &&
            !is_at_end()) {
            val = parse_expr();
        }
        consume_stmt_end();
        return std::make_unique<ReturnStmt>(std::move(val));
    }

    StmtPtr parse_print() {
        ExprPtr expr = parse_expr();
        consume_stmt_end();
        return std::make_unique<PrintStmt>(std::move(expr));
    }

    ExprPtr parse_fstring(const std::string& raw, int line) {
        std::vector<ExprPtr> parts;
        std::string literal;

        auto flush_literal = [&]() {
            if (!literal.empty()) {
                parts.push_back(std::make_unique<StringExpr>(std::move(literal)));
                literal.clear();
            }
        };

        for (size_t i = 0; i < raw.size(); ++i) {
            char c = raw[i];
            if (c == '{') {
                // "{{" はリテラルの '{' として扱う
                if (i + 1 < raw.size() && raw[i + 1] == '{') {
                    literal.push_back('{');
                    ++i;
                    continue;
                }
                flush_literal();
                size_t start = ++i;
                int brace_depth = 1;
                while (i < raw.size() && brace_depth > 0) {
                    if (raw[i] == '{') ++brace_depth;
                    else if (raw[i] == '}') --brace_depth;
                    if (brace_depth > 0) ++i;
                }
                if (brace_depth != 0) {
                    throw std::runtime_error(
                        "parse error at line " + std::to_string(line) +
                        ": unmatched '{' in f-string");
                }
                std::string expr_src = raw.substr(start, i - start);
                if (expr_src.empty()) {
                    throw std::runtime_error(
                        "parse error at line " + std::to_string(line) +
                        ": empty expression '{}' in f-string");
                }
                // {...} 内を再帰的に Lexer / Parser に通す
                Lexer sub_lexer(expr_src);
                auto sub_tokens = sub_lexer.tokenize();
                Parser sub_parser(std::move(sub_tokens));
                ExprPtr inner = sub_parser.parse_expr();

                // str(expr) でラップして文字列連結できるようにする
                std::vector<ExprPtr> args;
                args.push_back(std::move(inner));
                parts.push_back(std::make_unique<CallExpr>("str", std::move(args)));
            } else if (c == '}') {
                // "}}" はリテラルの '}' として扱う
                if (i + 1 < raw.size() && raw[i + 1] == '}') {
                    literal.push_back('}');
                    ++i;
                    continue;
                }
                throw std::runtime_error(
                    "parse error at line " + std::to_string(line) +
                    ": single '}' is not allowed in f-string");
            } else {
                literal.push_back(c);
            }
        }
        flush_literal();

        if (parts.empty()) {
            return std::make_unique<StringExpr>("");
        }
        ExprPtr result = std::move(parts[0]);
        for (size_t i = 1; i < parts.size(); ++i) {
            result = std::make_unique<BinaryExpr>(
                BinaryOp::Add, std::move(result), std::move(parts[i]));
        }
        return result;
    }

    ExprPtr parse_expr() { return parse_or(); }

    ExprPtr parse_or() {
        ExprPtr expr = parse_and();
        while (match(TokenKind::OrOr)) {
            expr = std::make_unique<BinaryExpr>(BinaryOp::Or, std::move(expr), parse_and());
        }
        return expr;
    }

    ExprPtr parse_and() {
        ExprPtr expr = parse_equality();
        while (match(TokenKind::AndAnd)) {
            expr = std::make_unique<BinaryExpr>(BinaryOp::And, std::move(expr), parse_equality());
        }
        return expr;
    }

    ExprPtr parse_equality() {
        ExprPtr expr = parse_comparison();
        while (true) {
            if (match(TokenKind::EqEq)) {
                expr = std::make_unique<BinaryExpr>(BinaryOp::Eq, std::move(expr), parse_comparison());
            } else if (match(TokenKind::NotEq)) {
                expr = std::make_unique<BinaryExpr>(BinaryOp::Ne, std::move(expr), parse_comparison());
            } else {
                break;
            }
        }
        return expr;
    }

    ExprPtr parse_comparison() {
        ExprPtr expr = parse_term();
        while (true) {
            if (match(TokenKind::Lt)) {
                expr = std::make_unique<BinaryExpr>(BinaryOp::Lt, std::move(expr), parse_term());
            } else if (match(TokenKind::LtEq)) {
                expr = std::make_unique<BinaryExpr>(BinaryOp::Le, std::move(expr), parse_term());
            } else if (match(TokenKind::Gt)) {
                expr = std::make_unique<BinaryExpr>(BinaryOp::Gt, std::move(expr), parse_term());
            } else if (match(TokenKind::GtEq)) {
                expr = std::make_unique<BinaryExpr>(BinaryOp::Ge, std::move(expr), parse_term());
            } else {
                break;
            }
        }
        return expr;
    }

    ExprPtr parse_term() {
        ExprPtr expr = parse_factor();
        while (true) {
            if (match(TokenKind::Plus)) {
                expr = std::make_unique<BinaryExpr>(BinaryOp::Add, std::move(expr), parse_factor());
            } else if (match(TokenKind::Minus)) {
                expr = std::make_unique<BinaryExpr>(BinaryOp::Sub, std::move(expr), parse_factor());
            } else {
                break;
            }
        }
        return expr;
    }

    ExprPtr parse_factor() {
        ExprPtr expr = parse_unary();
        while (true) {
            if (match(TokenKind::Star)) {
                expr = std::make_unique<BinaryExpr>(BinaryOp::Mul, std::move(expr), parse_unary());
            } else if (match(TokenKind::Slash)) {
                expr = std::make_unique<BinaryExpr>(BinaryOp::Div, std::move(expr), parse_unary());
            } else if (match(TokenKind::Percent)) {
                expr = std::make_unique<BinaryExpr>(BinaryOp::Mod, std::move(expr), parse_unary());
            } else {
                break;
            }
        }
        return expr;
    }

    ExprPtr parse_unary() {
        if (match(TokenKind::Minus)) {
            return std::make_unique<UnaryExpr>(UnaryOp::Neg, parse_unary());
        }
        if (match(TokenKind::Bang)) {
            return std::make_unique<UnaryExpr>(UnaryOp::Not, parse_unary());
        }
        return parse_postfix();
    }

    ExprPtr parse_postfix() {
        ExprPtr expr = parse_primary();
        while (true) {
            if (match(TokenKind::LParen)) {
                std::vector<ExprPtr> args;
                if (!check(TokenKind::RParen)) {
                    do {
                        args.push_back(parse_expr());
                    } while (match(TokenKind::Comma));
                }
                consume(TokenKind::RParen, "expected ')' after arguments");
                if (auto* member = dynamic_cast<MemberExpr*>(expr.get())) {
                    std::string mod_name;
                    if (flatten_dotted_name(member->object.get(), mod_name)) {
                        // 従来のモジュール関数呼び出し (例: os.path.exists(...), datetime.now())
                        expr = std::make_unique<CallExpr>(member->member, std::move(args), std::move(mod_name));
                    } else {
                        // メソッド呼び出し (例: datetime.now().strftime("%Y-%m-%d"))
                        expr = std::make_unique<CallExpr>(
                            member->member,
                            std::move(args),
                            "",
                            std::move(member->object)
                        );
                    }
                } else {
                    auto* var = dynamic_cast<VarExpr*>(expr.get());
                    if (!var) {
                        throw std::runtime_error("parse error: callee must be an identifier");
                    }
                    expr = std::make_unique<CallExpr>(var->name, std::move(args));
                }
            } else if (match(TokenKind::LBracket)) {
                ExprPtr index = parse_expr();
                consume(TokenKind::RBracket, "expected ']' after index");
                expr = std::make_unique<IndexExpr>(std::move(expr), std::move(index));
            } else if (match(TokenKind::Dot)) {
                const Token& member = consume(TokenKind::Ident, "expected member name after '.'");
                expr = std::make_unique<MemberExpr>(std::move(expr), member.lexeme);
            } else {
                break;
            }
        }
        return expr;
    }

    ExprPtr parse_primary() {
        if (check(TokenKind::Number)) {
            long long v = std::stoll(advance().lexeme, nullptr, 10);
            return std::make_unique<NumberExpr>(v);
        }
        if (check(TokenKind::String)) {
            return std::make_unique<StringExpr>(advance().lexeme);
        }
        if (check(TokenKind::FString)) {
            Token tok = advance();
            return parse_fstring(tok.lexeme, tok.line);
        }
        if (check(TokenKind::Ident)) {
            return std::make_unique<VarExpr>(advance().lexeme);
        }
        if (match(TokenKind::LParen)) {
            ExprPtr expr = parse_expr();
            consume(TokenKind::RParen, "expected ')'");
            return expr;
        }
        throw std::runtime_error(
            "parse error at line " + std::to_string(peek().line) +
            ": unexpected token '" + peek().lexeme + "'");
    }
};

class AstDumper final : public ExprVisitor, public StmtVisitor {
public:
    explicit AstDumper(std::ostream& os) : os_(os) {}

    void dump(const Program& prog) {
        for (const auto& imp : prog.imports) {
            if (imp) imp->accept(*this);
        }
        for (const auto& fn : prog.functions) {
            indent();
            os_ << "FnDecl " << fn.name << "\n";
            ++depth_;
            if (fn.body) fn.body->accept(*this);
            --depth_;
        }
        for (const auto& s : prog.top_level) {
            if (s) s->accept(*this);
        }
    }

    void visit(const NumberExpr& n) override { indent(); os_ << "Num " << n.value << "\n"; }
    void visit(const StringExpr& n) override { indent(); os_ << "Str \"" << n.value << "\"\n"; }
    void visit(const VarExpr& n) override { indent(); os_ << "Var " << n.name << "\n"; }

    void visit(const UnaryExpr& n) override {
        indent(); os_ << "Unary " << to_string(n.op) << "\n";
        ++depth_;
        if (n.operand) n.operand->accept(*this);
        --depth_;
    }

    void visit(const BinaryExpr& n) override {
        indent(); os_ << "Binary " << to_string(n.op) << "\n";
        ++depth_;
        if (n.left) n.left->accept(*this);
        if (n.right) n.right->accept(*this);
        --depth_;
    }

    void visit(const CallExpr& n) override {
        indent();
        if (n.receiver) {
            os_ << "MethodCall ." << n.callee << "\n";
            ++depth_;
            n.receiver->accept(*this);
            for (const auto& a : n.args) {
                if (a) a->accept(*this);
            }
            --depth_;
            return;
        }
        os_ << "Call " << (n.module_name.empty() ? "" : (n.module_name + ".")) << n.callee << "\n";
        ++depth_;
        for (const auto& a : n.args) {
            if (a) a->accept(*this);
        }
        --depth_;
    }

    void visit(const IndexExpr& n) override {
        indent(); os_ << "Index\n";
        ++depth_;
        if (n.target) n.target->accept(*this);
        if (n.index) n.index->accept(*this);
        --depth_;
    }

    void visit(const MemberExpr& n) override {
        indent(); os_ << "Member ." << n.member << "\n";
        ++depth_;
        if (n.object) n.object->accept(*this);
        --depth_;
    }

    void visit(const BlockStmt& n) override {
        indent(); os_ << "Block\n";
        ++depth_;
        for (const auto& s : n.statements) {
            if (s) s->accept(*this);
        }
        --depth_;
    }

    void visit(const LetStmt& n) override {
        indent(); os_ << "Let " << n.name << "\n";
        ++depth_;
        if (n.init) n.init->accept(*this);
        --depth_;
    }

    void visit(const AssignStmt& n) override {
        indent(); os_ << "Assign " << n.name << "\n";
        ++depth_;
        if (n.value) n.value->accept(*this);
        --depth_;
    }

    void visit(const IfStmt& n) override {
        indent(); os_ << "If\n";
        ++depth_;
        if (n.condition) n.condition->accept(*this);
        if (n.then_branch) n.then_branch->accept(*this);
        if (n.else_branch) n.else_branch->accept(*this);
        --depth_;
    }

    void visit(const ReturnStmt& n) override {
        indent(); os_ << "Return\n";
        ++depth_;
        if (n.value) n.value->accept(*this);
        --depth_;
    }

    void visit(const PrintStmt& n) override {
        indent(); os_ << "Print\n";
        ++depth_;
        if (n.expr) n.expr->accept(*this);
        --depth_;
    }

    void visit(const ExprStmt& n) override {
        indent(); os_ << "ExprStmt\n";
        ++depth_;
        if (n.expr) n.expr->accept(*this);
        --depth_;
    }

    void visit(const WithStmt& n) override {
        indent();
        os_ << "With";
        if (!n.var_name.empty()) {
            os_ << " as " << n.var_name;
        }
        os_ << "\n";
        ++depth_;
        if (n.path) n.path->accept(*this);
        if (n.mode) n.mode->accept(*this);
        if (n.encoding) n.encoding->accept(*this);
        if (n.body) n.body->accept(*this);
        --depth_;
    }

    void visit(const TryStmt& n) override {
        indent();
        os_ << "Try\n";
        ++depth_;
        if (n.try_body) n.try_body->accept(*this);
        --depth_;

        indent();
        os_ << "Except";
        if (!n.exc_type.empty()) os_ << " " << n.exc_type;
        if (!n.exc_var.empty()) os_ << " as " << n.exc_var;
        os_ << "\n";
        ++depth_;
        if (n.except_body) n.except_body->accept(*this);
        --depth_;

        if (n.finally_body) {
            indent();
            os_ << "Finally\n";
            ++depth_;
            n.finally_body->accept(*this);
            --depth_;
        }
    }
    
    void visit(const ImportStmt& n) override {
        indent(); os_ << "Import " << n.module_name << "\n";
    }

    void visit(const FromImportStmt& n) override {
        indent(); os_ << "FromImport " << n.module_name;
        for (size_t i = 0; i < n.items.size(); ++i) {
            os_ << (i == 0 ? " " : ", ") << n.items[i];
        }
        os_ << "\n";
    }

private:
    std::ostream& os_;
    int depth_ = 0;

    void indent() const {
        for (int i = 0; i < depth_; ++i) os_ << "  ";
    }
};

inline void dump_program(const Program& prog, std::ostream& os = std::cout) {
    AstDumper dumper(os);
    dumper.dump(prog);
}

} // namespace ryu

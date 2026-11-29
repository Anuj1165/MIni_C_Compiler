#pragma once
#include <vector>

#include "ast.hpp"
#include "lexer.hpp"

namespace minicc {

class Parser {
public:
    explicit Parser(std::vector<Token> tokens) : t_(std::move(tokens)) {}
    Program program();

private:
    std::vector<Token> t_;
    size_t i_ = 0;

    const Token& cur() const { return t_[i_]; }
    bool is(const char* text) const;
    bool accept(const char* text);
    Token expect(const char* text);
    Token ident();

    Func function();
    StmtP block();
    StmtP declaration();
    StmtP statement();

    ExprP expression();
    ExprP level(std::initializer_list<const char*> ops, ExprP (Parser::*sub)());
    ExprP logicOr();
    ExprP logicAnd();
    ExprP equality();
    ExprP relational();
    ExprP additive();
    ExprP multiplicative();
    ExprP unary();
    ExprP primary();
};

}  

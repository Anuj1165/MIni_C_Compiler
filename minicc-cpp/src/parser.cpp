#include "parser.hpp"

#include <cstring>

#include "common.hpp"

namespace minicc {

namespace {
std::string describe(const Token& t) {
    return t.kind == Tok::Eof ? "end of file" : "'" + t.text + "'";
}
ExprP mkE(Expr::Kind k, int line) { return std::make_unique<Expr>(k, line); }
StmtP mkS(Stmt::Kind k, int line) { return std::make_unique<Stmt>(k, line); }
}  

bool Parser::is(const char* text) const {
    const Token& t = cur();
    return (t.kind == Tok::Op || t.kind == Tok::Kw) && t.text == text;
}

bool Parser::accept(const char* text) {
    if (is(text)) { ++i_; return true; }
    return false;
}

Token Parser::expect(const char* text) {
    if (!is(text))
        throw CompileError(std::string("expected '") + text + "' but found " + describe(cur()),
                           cur().line, cur().col);
    return t_[i_++];
}

Token Parser::ident() {
    if (cur().kind != Tok::Id)
        throw CompileError("expected identifier but found " + describe(cur()), cur().line, cur().col);
    return t_[i_++];
}

Program Parser::program() {
    Program p;
    while (cur().kind != Tok::Eof) p.funcs.push_back(function());
    return p;
}

Func Parser::function() {
    Func f;
    const Token start = cur();
    if (accept("int")) f.retType = "int";
    else if (accept("void")) f.retType = "void";
    else
        throw CompileError("expected a function definition ('int' or 'void') but found " +
                               describe(start), start.line, start.col);
    Token name = ident();
    f.name = name.text;
    f.line = name.line;
    expect("(");
    if (is("void") && t_[i_ + 1].text == ")") {
        ++i_;
    } else if (!is(")")) {
        do {
            expect("int");
            f.params.push_back(ident().text);
        } while (accept(","));
    }
    expect(")");
    f.body = block();
    return f;
}

StmtP Parser::block() {
    Token open = expect("{");
    auto b = mkS(Stmt::Kind::Block, open.line);
    while (!is("}")) {
        if (cur().kind == Tok::Eof)
            throw CompileError("unexpected end of file, missing '}'", cur().line, cur().col);
        b->stmts.push_back(statement());
    }
    expect("}");
    return b;
}

StmtP Parser::declaration() {
    Token t = expect("int");
    auto s = mkS(Stmt::Kind::Decl, t.line);
    do {
        Token name = ident();
        ExprP init;
        if (accept("=")) init = expression();
        s->decls.push_back(Declarator{name.text, std::move(init), name.line});
    } while (accept(","));
    expect(";");
    return s;
}

StmtP Parser::statement() {
    const Token tok = cur();
    if (is("{")) return block();
    if (is("int")) return declaration();
    if (accept(";")) return mkS(Stmt::Kind::Block, tok.line);
    if (accept("if")) {
        auto s = mkS(Stmt::Kind::If, tok.line);
        expect("(");
        s->e1 = expression();
        expect(")");
        s->s1 = statement();
        if (accept("else")) s->s2 = statement();
        return s;
    }
    if (accept("while")) {
        auto s = mkS(Stmt::Kind::While, tok.line);
        expect("(");
        s->e1 = expression();
        expect(")");
        s->s1 = statement();
        return s;
    }
    if (accept("for")) {
        auto s = mkS(Stmt::Kind::For, tok.line);
        expect("(");
        if (is("int")) {
            s->s1 = declaration();
        } else if (!accept(";")) {
            auto init = mkS(Stmt::Kind::ExprStmt, tok.line);
            init->e1 = expression();
            expect(";");
            s->s1 = std::move(init);
        }
        if (!is(";")) s->e1 = expression();
        expect(";");
        if (!is(")")) s->e2 = expression();
        expect(")");
        s->s2 = statement();
        return s;
    }
    if (accept("return")) {
        auto s = mkS(Stmt::Kind::Return, tok.line);
        if (!is(";")) s->e1 = expression();
        expect(";");
        return s;
    }
    if (accept("break")) { expect(";"); return mkS(Stmt::Kind::Break, tok.line); }
    if (accept("continue")) { expect(";"); return mkS(Stmt::Kind::Continue, tok.line); }
    if (accept("print")) {
        auto s = mkS(Stmt::Kind::Print, tok.line);
        expect("(");
        s->e1 = expression();
        expect(")");
        expect(";");
        return s;
    }
    auto s = mkS(Stmt::Kind::ExprStmt, tok.line);
    s->e1 = expression();
    expect(";");
    return s;
}

ExprP Parser::expression() {
    ExprP left = logicOr();
    if (is("=")) {
        const Token eq = cur();
        if (left->kind != Expr::Kind::Var)
            throw CompileError("left side of '=' must be a variable", eq.line, eq.col);
        ++i_;
        auto a = mkE(Expr::Kind::Assign, left->line);
        a->name = left->name;
        a->lhs = expression();
        return a;
    }
    return left;
}

ExprP Parser::level(std::initializer_list<const char*> ops, ExprP (Parser::*sub)()) {
    ExprP left = (this->*sub)();
    for (;;) {
        const Token& t = cur();
        bool hit = false;
        if (t.kind == Tok::Op)
            for (const char* o : ops) if (t.text == o) { hit = true; break; }
        if (!hit) break;
        auto b = mkE(Expr::Kind::Binary, t.line);
        b->op = t.text;
        ++i_;
        b->lhs = std::move(left);
        b->rhs = (this->*sub)();
        left = std::move(b);
    }
    return left;
}

ExprP Parser::logicOr()        { return level({"||"}, &Parser::logicAnd); }
ExprP Parser::logicAnd()       { return level({"&&"}, &Parser::equality); }
ExprP Parser::equality()       { return level({"==", "!="}, &Parser::relational); }
ExprP Parser::relational()     { return level({"<", ">", "<=", ">="}, &Parser::additive); }
ExprP Parser::additive()       { return level({"+", "-"}, &Parser::multiplicative); }
ExprP Parser::multiplicative() { return level({"*", "/", "%"}, &Parser::unary); }

ExprP Parser::unary() {
    const Token t = cur();
    if (t.kind == Tok::Op && (t.text == "-" || t.text == "!" || t.text == "+")) {
        ++i_;
        auto u = mkE(Expr::Kind::Unary, t.line);
        u->op = t.text;
        u->lhs = unary();
        return u;
    }
    return primary();
}

ExprP Parser::primary() {
    const Token t = cur();
    if (t.kind == Tok::Num) {
        ++i_;
        auto e = mkE(Expr::Kind::Num, t.line);
        e->value = std::stoll(t.text);
        return e;
    }
    if (t.kind == Tok::Id) {
        ++i_;
        if (accept("(")) {
            auto c = mkE(Expr::Kind::Call, t.line);
            c->name = t.text;
            if (!is(")")) {
                do { c->args.push_back(expression()); } while (accept(","));
            }
            expect(")");
            return c;
        }
        auto v = mkE(Expr::Kind::Var, t.line);
        v->name = t.text;
        return v;
    }
    if (accept("(")) {
        ExprP e = expression();
        expect(")");
        return e;
    }
    throw CompileError("unexpected " + describe(t) + " in expression", t.line, t.col);
}

}  

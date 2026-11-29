#include "semantic.hpp"

#include <set>
#include <unordered_map>

#include "common.hpp"

namespace minicc {

namespace {

class Checker {
public:
    explicit Checker(const Program& p) : prog_(p) {}

    void run() {
        for (const Func& f : prog_.funcs) {
            if (sigs_.count(f.name))
                throw CompileError("function '" + f.name + "' is defined twice", f.line);
            sigs_[f.name] = &f;
        }
        auto it = sigs_.find("main");
        if (it == sigs_.end()) throw CompileError("program has no 'main' function");
        if (!it->second->params.empty())
            throw CompileError("'main' must take no parameters", it->second->line);
        if (it->second->retType != "int")
            throw CompileError("'main' must return int", it->second->line);
        for (const Func& f : prog_.funcs) checkFunc(f);
    }

private:
    const Program& prog_;
    std::unordered_map<std::string, const Func*> sigs_;
    const Func* func_ = nullptr;
    int loops_ = 0;
    std::vector<std::set<std::string>> scopes_;

    void checkFunc(const Func& f) {
        func_ = &f;
        loops_ = 0;
        scopes_.assign(1, {});
        for (const auto& p : f.params) {
            if (!scopes_[0].insert(p).second)
                throw CompileError("duplicate parameter '" + p + "' in '" + f.name + "'", f.line);
        }
        for (const auto& s : f.body->stmts) stmt(*s);   
    }

    bool declared(const std::string& n) const {
        for (const auto& s : scopes_) if (s.count(n)) return true;
        return false;
    }

    void stmt(const Stmt& s) {
        using K = Stmt::Kind;
        switch (s.kind) {
        case K::Block:
            scopes_.emplace_back();
            for (const auto& x : s.stmts) stmt(*x);
            scopes_.pop_back();
            break;
        case K::Decl:
            for (const auto& d : s.decls) {
                if (d.init) value(*d.init);
                if (scopes_.back().count(d.name))
                    throw CompileError("variable '" + d.name + "' is already declared in this scope", d.line);
                scopes_.back().insert(d.name);
            }
            break;
        case K::ExprStmt: expr(*s.e1); break;
        case K::If:
            value(*s.e1);
            stmt(*s.s1);
            if (s.s2) stmt(*s.s2);
            break;
        case K::While:
            value(*s.e1);
            ++loops_;
            stmt(*s.s1);
            --loops_;
            break;
        case K::For:
            scopes_.emplace_back();
            if (s.s1) stmt(*s.s1);
            if (s.e1) value(*s.e1);
            if (s.e2) value(*s.e2);
            ++loops_;
            stmt(*s.s2);
            --loops_;
            scopes_.pop_back();
            break;
        case K::Return:
            if (func_->retType == "void") {
                if (s.e1) throw CompileError("void function cannot return a value", s.line);
            } else {
                if (!s.e1) throw CompileError("int function must return a value", s.line);
                value(*s.e1);
            }
            break;
        case K::Break:
            if (loops_ == 0) throw CompileError("'break' outside of a loop", s.line);
            break;
        case K::Continue:
            if (loops_ == 0) throw CompileError("'continue' outside of a loop", s.line);
            break;
        case K::Print: value(*s.e1); break;
        }
    }

    void value(const Expr& e) {
        if (expr(e) == "void")
            throw CompileError("result of a void function used as a value", e.line);
    }

    std::string expr(const Expr& e) {
        using K = Expr::Kind;
        switch (e.kind) {
        case K::Num: return "int";
        case K::Var:
            if (!declared(e.name)) throw CompileError("undeclared variable '" + e.name + "'", e.line);
            return "int";
        case K::Assign:
            if (!declared(e.name)) throw CompileError("undeclared variable '" + e.name + "'", e.line);
            value(*e.lhs);
            return "int";
        case K::Unary: value(*e.lhs); return "int";
        case K::Binary: value(*e.lhs); value(*e.rhs); return "int";
        case K::Call: {
            auto it = sigs_.find(e.name);
            if (it == sigs_.end())
                throw CompileError("call to undefined function '" + e.name + "'", e.line);
            const Func& sig = *it->second;
            if (e.args.size() != sig.params.size())
                throw CompileError("'" + e.name + "' expects " + std::to_string(sig.params.size()) +
                                   " argument(s), got " + std::to_string(e.args.size()), e.line);
            for (const auto& a : e.args) value(*a);
            return sig.retType;
        }
        }
        return "int";
    }
};

} 

void checkProgram(const Program& prog) { Checker(prog).run(); }

} 


#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace minicc {

struct Expr;
struct Stmt;
using ExprP = std::unique_ptr<Expr>;
using StmtP = std::unique_ptr<Stmt>;

struct Expr {
    enum class Kind { Num, Var, Unary, Binary, Assign, Call } kind;
    int line = 0;
    int64_t value = 0;          
    std::string name;           
    std::string op;             
    ExprP lhs, rhs;           
    std::vector<ExprP> args;  
    Expr(Kind k, int ln) : kind(k), line(ln) {}
};

struct Declarator {
    std::string name;
    ExprP init;                 
    int line;
};

struct Stmt {
    enum class Kind { Block, Decl, ExprStmt, If, While, For, Return, Break, Continue, Print } kind;
    int line = 0;
    std::vector<StmtP> stmts;       
    std::vector<Declarator> decls;  
    ExprP e1, e2;                
    StmtP s1, s2;                  
    Stmt(Kind k, int ln) : kind(k), line(ln) {}
};

struct Func {
    std::string retType;           
    std::string name;
    std::vector<std::string> params;
    StmtP body;                    
    int line = 0;
};

struct Program {
    std::vector<Func> funcs;
};

}  

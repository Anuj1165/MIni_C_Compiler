
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace minicc {

enum class Op {
    Add, Sub, Mul, Div, Mod, Lt, Gt, Le, Ge, Eq, Ne, Shl, Shr,   
    Neg, Not, Copy, Label, Jmp, Jz, Jnz, Arg, Call, Ret, Print
};

inline bool isBinop(Op o) { return o <= Op::Shr; }
inline bool isCommutative(Op o) { return o == Op::Add || o == Op::Mul || o == Op::Eq || o == Op::Ne; }
std::string opName(Op o);  
int32_t wrap32(int64_t x);
bool evalBinop(Op op, int32_t a, int32_t b, int32_t& out);

struct Operand {
    enum class Kind { None, Const, Var } kind = Kind::None;
    int32_t value = 0;
    std::string name;

    static Operand none() { return {}; }
    static Operand cst(int32_t v) { Operand o; o.kind = Kind::Const; o.value = v; return o; }
    static Operand var(std::string n) { Operand o; o.kind = Kind::Var; o.name = std::move(n); return o; }

    bool isNone() const { return kind == Kind::None; }
    bool isConst() const { return kind == Kind::Const; }
    bool isVar() const { return kind == Kind::Var; }
    bool operator==(const Operand& o) const {
        return kind == o.kind && value == o.value && name == o.name;
    }
    bool operator!=(const Operand& o) const { return !(*this == o); }
    std::string str() const;
};

struct Instr {
    Op op = Op::Ret;
    std::string dest;     
    Operand a, b;
    std::string target;   
    int nargs = 0;       
    static Instr bin(Op op, std::string d, Operand a, Operand b);
    static Instr un(Op op, std::string d, Operand a);         
    static Instr copy(std::string d, Operand a);
    static Instr label(std::string l);
    static Instr jmp(std::string l);
    static Instr jz(Operand c, std::string l);
    static Instr jnz(Operand c, std::string l);
    static Instr arg(Operand a);
    static Instr call(std::string d, std::string fn, int n);
    static Instr ret(Operand a);
    static Instr print(Operand a);

    std::vector<std::string> uses() const;     
    std::string defined() const;              
    int replaceUses(const std::function<Operand(const std::string&)>& fn);

    bool operator==(const Instr& o) const {
        return op == o.op && dest == o.dest && a == o.a && b == o.b && target == o.target && nargs == o.nargs;
    }
    std::string str() const;
};

struct FuncIR {
    std::string name;
    std::vector<std::string> params;
    bool isVoid = false;
    std::vector<Instr> instrs;

    size_t staticSize() const;                 
};

struct ProgramIR {
    std::vector<FuncIR> funcs;
    FuncIR* find(const std::string& name);
    const FuncIR* find(const std::string& name) const;
};

std::string formatFunc(const FuncIR& f);
std::string formatProgram(const ProgramIR& p);

}  

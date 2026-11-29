#include "ir.hpp"

namespace minicc {

std::string opName(Op o) {
    switch (o) {
    case Op::Add: return "+";   case Op::Sub: return "-";   case Op::Mul: return "*";
    case Op::Div: return "/";   case Op::Mod: return "%";   case Op::Lt: return "<";
    case Op::Gt: return ">";    case Op::Le: return "<=";   case Op::Ge: return ">=";
    case Op::Eq: return "==";   case Op::Ne: return "!=";   case Op::Shl: return "<<";
    case Op::Shr: return ">>";  case Op::Neg: return "neg"; case Op::Not: return "not";
    case Op::Copy: return "copy";   case Op::Label: return "label"; case Op::Jmp: return "jmp";
    case Op::Jz: return "jz";       case Op::Jnz: return "jnz";     case Op::Arg: return "arg";
    case Op::Call: return "call";   case Op::Ret: return "ret";     case Op::Print: return "print";
    }
    return "?";
}

int32_t wrap32(int64_t x) { return static_cast<int32_t>(static_cast<uint32_t>(x)); }

bool evalBinop(Op op, int32_t a, int32_t b, int32_t& out) {
    const int64_t x = a, y = b;
    switch (op) {
    case Op::Add: out = wrap32(x + y); return true;
    case Op::Sub: out = wrap32(x - y); return true;
    case Op::Mul: out = wrap32(x * y); return true;
    case Op::Div: if (b == 0) return false; out = wrap32(x / y); return true;   // truncates toward 0
    case Op::Mod: if (b == 0) return false; out = wrap32(x % y); return true;
    case Op::Lt: out = a < b; return true;
    case Op::Gt: out = a > b; return true;
    case Op::Le: out = a <= b; return true;
    case Op::Ge: out = a >= b; return true;
    case Op::Eq: out = a == b; return true;
    case Op::Ne: out = a != b; return true;
    case Op::Shl: out = static_cast<int32_t>(static_cast<uint32_t>(a) << (b & 31)); return true;
    case Op::Shr: out = a >> (b & 31); return true;
    default: return false;
    }
}

std::string Operand::str() const {
    switch (kind) {
    case Kind::Const: return std::to_string(value);
    case Kind::Var: return name;
    default: return "";
    }
}

Instr Instr::bin(Op op, std::string d, Operand a, Operand b) {
    Instr i; i.op = op; i.dest = std::move(d); i.a = std::move(a); i.b = std::move(b); return i;
}
Instr Instr::un(Op op, std::string d, Operand a) {
    Instr i; i.op = op; i.dest = std::move(d); i.a = std::move(a); return i;
}
Instr Instr::copy(std::string d, Operand a) { return un(Op::Copy, std::move(d), std::move(a)); }
Instr Instr::label(std::string l) { Instr i; i.op = Op::Label; i.target = std::move(l); return i; }
Instr Instr::jmp(std::string l) { Instr i; i.op = Op::Jmp; i.target = std::move(l); return i; }
Instr Instr::jz(Operand c, std::string l) { Instr i; i.op = Op::Jz; i.a = std::move(c); i.target = std::move(l); return i; }
Instr Instr::jnz(Operand c, std::string l) { Instr i; i.op = Op::Jnz; i.a = std::move(c); i.target = std::move(l); return i; }
Instr Instr::arg(Operand a) { Instr i; i.op = Op::Arg; i.a = std::move(a); return i; }
Instr Instr::call(std::string d, std::string fn, int n) {
    Instr i; i.op = Op::Call; i.dest = std::move(d); i.target = std::move(fn); i.nargs = n; return i;
}
Instr Instr::ret(Operand a) { Instr i; i.op = Op::Ret; i.a = std::move(a); return i; }
Instr Instr::print(Operand a) { Instr i; i.op = Op::Print; i.a = std::move(a); return i; }

static bool readsA(Op o) {
    return o == Op::Neg || o == Op::Not || o == Op::Copy || o == Op::Jz || o == Op::Jnz ||
           o == Op::Arg || o == Op::Ret || o == Op::Print;
}

std::vector<std::string> Instr::uses() const {
    std::vector<std::string> r;
    if (isBinop(op)) {
        if (a.isVar()) r.push_back(a.name);
        if (b.isVar()) r.push_back(b.name);
    } else if (readsA(op)) {
        if (a.isVar()) r.push_back(a.name);
    }
    return r;
}

std::string Instr::defined() const {
    if (isBinop(op) || op == Op::Neg || op == Op::Not || op == Op::Copy || op == Op::Call) return dest;
    return "";
}

int Instr::replaceUses(const std::function<Operand(const std::string&)>& fn) {
    Operand* slots[2] = {nullptr, nullptr};
    if (isBinop(op)) { slots[0] = &a; slots[1] = &b; }
    else if (readsA(op)) { slots[0] = &a; }
    int n = 0;
    for (Operand* s : slots) {
        if (s && s->isVar()) {
            Operand nv = fn(s->name);
            if (nv != *s) { *s = nv; ++n; }
        }
    }
    return n;
}

std::string Instr::str() const {
    switch (op) {
    case Op::Label: return target + ":";
    case Op::Jmp: return "    jmp " + target;
    case Op::Jz: case Op::Jnz: return "    " + opName(op) + " " + a.str() + ", " + target;
    case Op::Neg: return "    " + dest + " = -" + a.str();
    case Op::Not: return "    " + dest + " = !" + a.str();
    case Op::Copy: return "    " + dest + " = " + a.str();
    case Op::Arg: return "    arg " + a.str();
    case Op::Call:
        return "    " + (dest.empty() ? "" : dest + " = ") + "call " + target + ", " + std::to_string(nargs);
    case Op::Ret: return a.isNone() ? "    ret" : "    ret " + a.str();
    case Op::Print: return "    print " + a.str();
    default: return "    " + dest + " = " + a.str() + " " + opName(op) + " " + b.str();
    }
}

size_t FuncIR::staticSize() const {
    size_t n = 0;
    for (const auto& i : instrs) if (i.op != Op::Label) ++n;
    return n;
}

FuncIR* ProgramIR::find(const std::string& name) {
    for (auto& f : funcs) if (f.name == name) return &f;
    return nullptr;
}
const FuncIR* ProgramIR::find(const std::string& name) const {
    for (const auto& f : funcs) if (f.name == name) return &f;
    return nullptr;
}

std::string formatFunc(const FuncIR& f) {
    std::string s = "func " + f.name + "(";
    for (size_t i = 0; i < f.params.size(); ++i) s += (i ? ", " : "") + f.params[i];
    s += std::string(")") + (f.isVoid ? " : void" : "") + ":";
    for (const auto& i : f.instrs) s += "\n" + i.str();
    return s;
}

std::string formatProgram(const ProgramIR& p) {
    std::string s;
    for (size_t i = 0; i < p.funcs.size(); ++i) s += (i ? "\n\n" : "") + formatFunc(p.funcs[i]);
    return s;
}

}  

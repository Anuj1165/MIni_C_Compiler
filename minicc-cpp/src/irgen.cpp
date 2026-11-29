#include "irgen.hpp"

#include <unordered_map>
#include <unordered_set>

namespace minicc {

namespace {

Op binopFromText(const std::string& s) {
    static const std::unordered_map<std::string, Op> m = {
        {"+", Op::Add}, {"-", Op::Sub}, {"*", Op::Mul}, {"/", Op::Div}, {"%", Op::Mod},
        {"<", Op::Lt},  {">", Op::Gt},  {"<=", Op::Le}, {">=", Op::Ge}, {"==", Op::Eq}, {"!=", Op::Ne}};
    return m.at(s);
}

class FuncGen {
public:
    FuncGen(const Func& f, const std::unordered_map<std::string, std::string>& sigs)
        : f_(f), sigs_(sigs) {}

    FuncIR generate() {
        scopes_.emplace_back();
        FuncIR out;
        out.name = f_.name;
        out.isVoid = f_.retType == "void";
        for (const auto& p : f_.params) out.params.push_back(declare(p));
        for (const auto& s : f_.body->stmts) stmt(*s);
        emit(Instr::ret(out.isVoid ? Operand::none() : Operand::cst(0)));
        out.instrs = std::move(instrs_);
        return out;
    }

private:
    const Func& f_;
    const std::unordered_map<std::string, std::string>& sigs_;
    std::vector<Instr> instrs_;
    int ntemp_ = 0, nlabel_ = 0;
    std::vector<std::unordered_map<std::string, std::string>> scopes_;
    std::unordered_set<std::string> used_;
    std::vector<std::pair<std::string, std::string>> loops_;   // (continue, break)

    void emit(Instr i) { instrs_.push_back(std::move(i)); }
    std::string temp() { return "$t" + std::to_string(ntemp_++); }
    std::string label() { return "L" + std::to_string(nlabel_++); }

    std::string declare(const std::string& name) {
        std::string unique = name;
        int k = 0;
        while (used_.count(unique)) unique = name + "." + std::to_string(++k);
        used_.insert(unique);
        scopes_.back()[name] = unique;
        return unique;
    }

    std::string lookup(const std::string& name) const {
        for (auto it = scopes_.rbegin(); it != scopes_.rend(); ++it) {
            auto f = it->find(name);
            if (f != it->end()) return f->second;
        }
        return name;  
    }
    void assign(const std::string& target, const Operand& value) {
        if (value.isVar() && value.name[0] == '$' && !instrs_.empty() &&
            instrs_.back().defined() == value.name) {
            instrs_.back().dest = target;
        } else {
            emit(Instr::copy(target, value));
        }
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
                Operand v = d.init ? expr(*d.init) : Operand::cst(0);
                assign(declare(d.name), v);
            }
            break;
        case K::ExprStmt: expr(*s.e1); break;
        case K::If: {
            Operand c = expr(*s.e1);
            std::string lEnd = label();
            if (s.s2) {
                std::string lElse = label();
                emit(Instr::jz(c, lElse));
                stmt(*s.s1);
                emit(Instr::jmp(lEnd));
                emit(Instr::label(lElse));
                stmt(*s.s2);
            } else {
                emit(Instr::jz(c, lEnd));
                stmt(*s.s1);
            }
            emit(Instr::label(lEnd));
            break;
        }
        case K::While: {
            std::string lCond = label(), lEnd = label();
            emit(Instr::label(lCond));
            emit(Instr::jz(expr(*s.e1), lEnd));
            loops_.push_back({lCond, lEnd});
            stmt(*s.s1);
            loops_.pop_back();
            emit(Instr::jmp(lCond));
            emit(Instr::label(lEnd));
            break;
        }
        case K::For: {
            scopes_.emplace_back();
            if (s.s1) stmt(*s.s1);
            std::string lCond = label(), lStep = label(), lEnd = label();
            emit(Instr::label(lCond));
            if (s.e1) emit(Instr::jz(expr(*s.e1), lEnd));
            loops_.push_back({lStep, lEnd});
            stmt(*s.s2);
            loops_.pop_back();
            emit(Instr::label(lStep));
            if (s.e2) expr(*s.e2);
            emit(Instr::jmp(lCond));
            emit(Instr::label(lEnd));
            scopes_.pop_back();
            break;
        }
        case K::Return:
            emit(Instr::ret(s.e1 ? expr(*s.e1) : Operand::none()));
            break;
        case K::Break: emit(Instr::jmp(loops_.back().second)); break;
        case K::Continue: emit(Instr::jmp(loops_.back().first)); break;
        case K::Print: emit(Instr::print(expr(*s.e1))); break;
        }
    }
    Operand expr(const Expr& e) {
        using K = Expr::Kind;
        switch (e.kind) {
        case K::Num: return Operand::cst(wrap32(e.value));
        case K::Var: return Operand::var(lookup(e.name));
        case K::Unary: {
            Operand v = expr(*e.lhs);
            if (e.op == "+") return v;
            std::string t = temp();
            emit(Instr::un(e.op == "-" ? Op::Neg : Op::Not, t, v));
            return Operand::var(t);
        }
        case K::Binary: {
            if (e.op == "&&" || e.op == "||") return shortCircuit(e);
            Operand a = expr(*e.lhs);
            Operand b = expr(*e.rhs);
            std::string t = temp();
            emit(Instr::bin(binopFromText(e.op), t, a, b));
            return Operand::var(t);
        }
        case K::Assign: {
            Operand v = expr(*e.lhs);
            std::string target = lookup(e.name);
            assign(target, v);
            return Operand::var(target);
        }
        case K::Call: {
            std::vector<Operand> args;
            for (const auto& a : e.args) args.push_back(expr(*a));
            for (const auto& a : args) emit(Instr::arg(a));
            bool isVoid = sigs_.at(e.name) == "void";
            std::string t = isVoid ? "" : temp();
            emit(Instr::call(t, e.name, static_cast<int>(args.size())));
            return isVoid ? Operand::none() : Operand::var(t);
        }
        }
        return Operand::none();
    }

    Operand shortCircuit(const Expr& e) {
        const bool isAnd = e.op == "&&";
        std::string t = temp(), lShort = label(), lEnd = label();
        Operand a = expr(*e.lhs);
        emit(isAnd ? Instr::jz(a, lShort) : Instr::jnz(a, lShort));
        Operand b = expr(*e.rhs);
        emit(Instr::bin(Op::Ne, t, b, Operand::cst(0)));
        emit(Instr::jmp(lEnd));
        emit(Instr::label(lShort));
        emit(Instr::copy(t, Operand::cst(isAnd ? 0 : 1)));
        emit(Instr::label(lEnd));
        return Operand::var(t);
    }
};

}  

ProgramIR generateIR(const Program& prog) {
    std::unordered_map<std::string, std::string> sigs;
    for (const auto& f : prog.funcs) sigs[f.name] = f.retType;
    ProgramIR out;
    for (const auto& f : prog.funcs) out.funcs.push_back(FuncGen(f, sigs).generate());
    return out;
}

}  

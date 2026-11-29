#include "vm.hpp"

#include <iostream>

#include "common.hpp"

namespace minicc {

VM::VM(const ProgramIR& prog, long long maxSteps, int maxDepth, bool echo)
    : maxSteps_(maxSteps), maxDepth_(maxDepth), echo_(echo) {
    for (size_t i = 0; i < prog.funcs.size(); ++i) index_[prog.funcs[i].name] = static_cast<int>(i);
    for (const FuncIR& f : prog.funcs) {
        RFunc rf;
        rf.name = f.name;
        rf.nparams = static_cast<int>(f.params.size());
        std::unordered_map<std::string, int> slots;
        auto slot = [&](const std::string& n) {
            auto it = slots.find(n);
            if (it != slots.end()) return it->second;
            int s = static_cast<int>(slots.size());
            slots[n] = s;
            return s;
        };
        for (const auto& p : f.params) slot(p);
        std::unordered_map<std::string, int> labels;   
        int pc = 0;
        for (const auto& ins : f.instrs) {
            if (ins.op == Op::Label) labels[ins.target] = pc; else ++pc;
        }
        auto setOperand = [&](const Operand& o, bool& isC, int32_t& v) {
            if (o.isConst()) { isC = true; v = o.value; }
            else if (o.isVar()) { isC = false; v = slot(o.name); }
        };
        for (const auto& ins : f.instrs) {
            if (ins.op == Op::Label) continue;
            RInstr r;
            r.op = ins.op;
            setOperand(ins.a, r.aConst, r.a);
            setOperand(ins.b, r.bConst, r.b);
            if (!ins.dest.empty()) r.dest = slot(ins.dest);
            if (ins.op == Op::Jmp || ins.op == Op::Jz || ins.op == Op::Jnz) r.target = labels.at(ins.target);
            if (ins.op == Op::Call) { r.target = index_.at(ins.target); r.nargs = ins.nargs; }
            rf.code.push_back(r);
        }
        rf.code.push_back(RInstr{});                     
        rf.nslots = static_cast<int>(slots.size());
        funcs_.push_back(std::move(rf));
    }
}

int32_t VM::run(const std::string& entry) {
    auto it = index_.find(entry);
    if (it == index_.end()) throw VMError("no function named '" + entry + "'");
    output.clear();
    steps = 0;

    struct Frame {
        const RFunc* fn;
        size_t pc;
        std::vector<int32_t> env;
        int retDest;
    };
    std::vector<Frame> stack;
    stack.reserve(static_cast<size_t>(maxDepth_) + 2);
    std::vector<int32_t> pending;
    stack.push_back({&funcs_[it->second], 0, std::vector<int32_t>(funcs_[it->second].nslots, 0), -1});
    long long count = 0;

    for (;;) {
        Frame& fr = stack.back();
        const RInstr& I = fr.fn->code[fr.pc++];
        if (++count > maxSteps_) {
            steps = count;
            throw VMError("step limit exceeded (" + std::to_string(maxSteps_) + ")");
        }
        int32_t* env = fr.env.data();
        auto A = [&] { return I.aConst ? I.a : env[I.a]; };
        auto B = [&] { return I.bConst ? I.b : env[I.b]; };

        switch (I.op) {
        case Op::Add: case Op::Sub: case Op::Mul: case Op::Div: case Op::Mod:
        case Op::Lt: case Op::Gt: case Op::Le: case Op::Ge: case Op::Eq: case Op::Ne:
        case Op::Shl: case Op::Shr: {
            int32_t out;
            if (!evalBinop(I.op, A(), B(), out)) {
                steps = count;
                throw VMError("division by zero");
            }
            env[I.dest] = out;
            break;
        }
        case Op::Neg: env[I.dest] = wrap32(-static_cast<int64_t>(A())); break;
        case Op::Not: env[I.dest] = A() == 0; break;
        case Op::Copy: env[I.dest] = A(); break;
        case Op::Jmp: fr.pc = static_cast<size_t>(I.target); break;
        case Op::Jz: if (A() == 0) fr.pc = static_cast<size_t>(I.target); break;
        case Op::Jnz: if (A() != 0) fr.pc = static_cast<size_t>(I.target); break;
        case Op::Arg: pending.push_back(A()); break;
        case Op::Call: {
            if (static_cast<int>(stack.size()) >= maxDepth_) {
                steps = count;
                throw VMError("stack overflow (recursion too deep)");
            }
            const RFunc& callee = funcs_[I.target];
            Frame nf{&callee, 0, std::vector<int32_t>(callee.nslots, 0), I.dest};
            for (int k = 0; k < callee.nparams && k < static_cast<int>(pending.size()); ++k)
                nf.env[k] = pending[k];
            pending.clear();
            stack.push_back(std::move(nf));
            break;
        }
        case Op::Ret: {
            const int32_t v = A();
            const int rd = fr.retDest;
            stack.pop_back();
            if (stack.empty()) { steps = count; return v; }
            if (rd >= 0) stack.back().env[rd] = v;
            break;
        }
        case Op::Print: {
            const int32_t v = A();
            output.push_back(v);
            if (echo_) std::cout << v << '\n';
            break;
        }
        case Op::Label: break;
        }
    }
}

}  

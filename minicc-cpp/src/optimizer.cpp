#include "optimizer.hpp"

#include <stdexcept>
#include <unordered_map>
#include <unordered_set>

namespace minicc {

const std::vector<std::string> kPassOrder = {"fold", "prop", "strength", "dce"};

std::string passTitle(const std::string& p) {
    if (p == "fold") return "constant folding";
    if (p == "prop") return "constant/copy propagation";
    if (p == "strength") return "strength reduction";
    if (p == "dce") return "dead code elimination";
    return p;
}
int constantFolding(FuncIR& f) {
    int n = 0;
    std::vector<Instr> out;
    out.reserve(f.instrs.size());
    for (auto& ins : f.instrs) {
        if (isBinop(ins.op) && ins.a.isConst() && ins.b.isConst()) {
            int32_t v;
            if (evalBinop(ins.op, ins.a.value, ins.b.value, v)) {
                out.push_back(Instr::copy(ins.dest, Operand::cst(v)));
                ++n;
            } else {
                out.push_back(ins);           
            }
        } else if (ins.op == Op::Neg && ins.a.isConst()) {
            out.push_back(Instr::copy(ins.dest, Operand::cst(wrap32(-static_cast<int64_t>(ins.a.value)))));
            ++n;
        } else if (ins.op == Op::Not && ins.a.isConst()) {
            out.push_back(Instr::copy(ins.dest, Operand::cst(ins.a.value == 0)));
            ++n;
        } else if ((ins.op == Op::Jz || ins.op == Op::Jnz) && ins.a.isConst()) {
            const bool taken = (ins.op == Op::Jz) ? ins.a.value == 0 : ins.a.value != 0;
            if (taken) out.push_back(Instr::jmp(ins.target));
            ++n;                              
        } else {
            out.push_back(std::move(ins));
        }
    }
    f.instrs = std::move(out);
    return n;
}

int propagate(FuncIR& f) {
    int n = 0;
    std::unordered_map<std::string, Operand> env;   
    for (auto& ins : f.instrs) {
        if (ins.op == Op::Label) { env.clear(); continue; }
        n += ins.replaceUses([&](const std::string& v) {
            auto it = env.find(v);
            return it == env.end() ? Operand::var(v) : it->second;
        });
        const std::string d = ins.defined();
        if (!d.empty()) {
            env.erase(d);                                     
            for (auto it = env.begin(); it != env.end();) {  
                if (it->second.isVar() && it->second.name == d) it = env.erase(it);
                else ++it;
            }
            if (ins.op == Op::Copy && !(ins.a.isVar() && ins.a.name == d)) env[d] = ins.a;
        }
    }
    return n;
}

static bool isPow2(int32_t k) { return k > 0 && (k & (k - 1)) == 0; }
static int log2i(int32_t k) { int r = 0; while (k > 1) { k >>= 1; ++r; } return r; }

int strengthReduction(FuncIR& f) {
    int n = 0;
    auto toCopy = [&](Instr& I, Operand v) { I.op = Op::Copy; I.a = std::move(v); I.b = Operand::none(); ++n; };
    auto toNeg = [&](Instr& I) { I.op = Op::Neg; I.b = Operand::none(); ++n; };

    for (auto& I : f.instrs) {
        if (!isBinop(I.op)) continue;
        if (isCommutative(I.op) && I.a.isConst() && !I.b.isConst()) {   
            std::swap(I.a, I.b);
            ++n;
        }
        const Operand a = I.a, b = I.b;
        if (a.isConst() && b.isConst()) continue;                        

        if (b.isConst()) {                                             
            const int32_t k = b.value;
            switch (I.op) {
            case Op::Add: case Op::Sub: case Op::Shl: case Op::Shr:
                if (k == 0) toCopy(I, a);
                break;
            case Op::Mul:
                if (k == 0) toCopy(I, Operand::cst(0));
                else if (k == 1) toCopy(I, a);
                else if (k == -1) toNeg(I);
                else if (k == 2) { I.op = Op::Add; I.b = a; ++n; }                 
                else if (isPow2(k)) { I.op = Op::Shl; I.b = Operand::cst(log2i(k)); ++n; } 
                break;
            case Op::Div:
                if (k == 1) toCopy(I, a);
                else if (k == -1) toNeg(I);
                break;
            case Op::Mod:
                if (k == 1 || k == -1) toCopy(I, Operand::cst(0));
                break;
            default: break;
            }
        } else if (a.isConst() && I.op == Op::Sub && a.value == 0) {     
            I.op = Op::Neg; I.a = b; I.b = Operand::none(); ++n;
        } else if (a.isVar() && b.isVar() && a.name == b.name) {         
            switch (I.op) {
            case Op::Sub: case Op::Ne: case Op::Lt: case Op::Gt: toCopy(I, Operand::cst(0)); break;
            case Op::Eq: case Op::Le: case Op::Ge: toCopy(I, Operand::cst(1)); break;
            default: break;
            }
        }
    }
    return n;
}
namespace {

using Block = std::vector<Instr>;

std::vector<Block> splitBlocks(const std::vector<Instr>& instrs) {
    std::vector<Block> blocks;
    Block cur;
    for (const auto& ins : instrs) {
        if (ins.op == Op::Label) {
            if (!cur.empty()) blocks.push_back(std::move(cur));
            cur = {ins};
        } else {
            cur.push_back(ins);
            if (ins.op == Op::Jmp || ins.op == Op::Jz || ins.op == Op::Jnz || ins.op == Op::Ret) {
                blocks.push_back(std::move(cur));
                cur.clear();
            }
        }
    }
    if (!cur.empty()) blocks.push_back(std::move(cur));
    return blocks;
}

std::vector<std::vector<int>> buildCfg(const std::vector<Block>& blocks) {
    std::unordered_map<std::string, int> labels;
    for (size_t i = 0; i < blocks.size(); ++i)
        if (blocks[i][0].op == Op::Label) labels[blocks[i][0].target] = static_cast<int>(i);
    std::vector<std::vector<int>> succ(blocks.size());
    for (size_t i = 0; i < blocks.size(); ++i) {
        const Instr& last = blocks[i].back();
        const bool hasNext = i + 1 < blocks.size();
        if (last.op == Op::Jmp) {
            succ[i] = {labels.at(last.target)};
        } else if (last.op == Op::Jz || last.op == Op::Jnz) {
            succ[i] = {labels.at(last.target)};
            if (hasNext) succ[i].push_back(static_cast<int>(i + 1));
        } else if (last.op != Op::Ret && hasNext) {
            succ[i] = {static_cast<int>(i + 1)};
        }
    }
    return succ;
}

bool isPure(const Instr& i) {
    if (i.op == Op::Copy || i.op == Op::Neg || i.op == Op::Not) return true;
    if (isBinop(i.op)) {
        if (i.op == Op::Div || i.op == Op::Mod) return i.b.isConst() && i.b.value != 0;  
        return true;
    }
    return false;
}

int removeUnreachable(FuncIR& f) {
    auto blocks = splitBlocks(f.instrs);
    if (blocks.empty()) return 0;
    auto succ = buildCfg(blocks);
    std::vector<bool> reach(blocks.size(), false);
    std::vector<int> work = {0};
    while (!work.empty()) {
        int i = work.back();
        work.pop_back();
        if (reach[i]) continue;
        reach[i] = true;
        for (int s : succ[i]) work.push_back(s);
    }
    int removed = 0;
    std::vector<Instr> out;
    for (size_t i = 0; i < blocks.size(); ++i) {
        if (reach[i]) for (auto& ins : blocks[i]) out.push_back(std::move(ins));
        else removed += static_cast<int>(blocks[i].size());
    }
    f.instrs = std::move(out);
    return removed;
}

int removeDeadStores(FuncIR& f) {
    auto blocks = splitBlocks(f.instrs);
    if (blocks.empty()) return 0;
    auto succ = buildCfg(blocks);
    using Set = std::unordered_set<std::string>;
    const size_t nb = blocks.size();
    std::vector<Set> use(nb), def(nb), liveIn(nb), liveOut(nb);
    for (size_t i = 0; i < nb; ++i) {
        for (const auto& ins : blocks[i]) {
            for (const auto& u : ins.uses()) if (!def[i].count(u)) use[i].insert(u);
            const std::string d = ins.defined();
            if (!d.empty()) def[i].insert(d);
        }
    }
    for (bool changed = true; changed;) {          
        changed = false;
        for (size_t k = nb; k-- > 0;) {
            Set out;
            for (int s : succ[k]) out.insert(liveIn[s].begin(), liveIn[s].end());
            Set in = use[k];
            for (const auto& v : out) if (!def[k].count(v)) in.insert(v);
            if (out != liveOut[k] || in != liveIn[k]) {
                liveOut[k] = std::move(out);
                liveIn[k] = std::move(in);
                changed = true;
            }
        }
    }
    int n = 0;
    std::vector<Instr> result;
    for (size_t i = 0; i < nb; ++i) {
        Set live = liveOut[i];
        std::vector<Instr> keep;
        for (size_t k = blocks[i].size(); k-- > 0;) {
            Instr& ins = blocks[i][k];
            std::string d = ins.defined();
            if (!d.empty() && !live.count(d)) {
                if (isPure(ins)) { ++n; continue; }                 
                if (ins.op == Op::Call) { ins.dest.clear(); d.clear(); ++n; }  
            }
            if (!d.empty()) live.erase(d);
            for (const auto& u : ins.uses()) live.insert(u);
            keep.push_back(std::move(ins));
        }
        for (size_t k = keep.size(); k-- > 0;) result.push_back(std::move(keep[k]));
    }
    f.instrs = std::move(result);
    return n;
}

int cleanupControlFlow(FuncIR& f) {
    int n = 0;
    const auto& ins = f.instrs;
    std::vector<Instr> out;
    for (size_t i = 0; i < ins.size(); ++i) {
        const Instr& x = ins[i];
        if (x.op == Op::Copy && x.a.isVar() && x.a.name == x.dest) { ++n; continue; }  
        if (x.op == Op::Jmp || x.op == Op::Jz || x.op == Op::Jnz) {
            bool toNext = false;                      
            for (size_t j = i + 1; j < ins.size() && ins[j].op == Op::Label; ++j)
                if (ins[j].target == x.target) { toNext = true; break; }
            if (toNext) { ++n; continue; }
        }
        out.push_back(x);
    }
    std::unordered_set<std::string> referenced;
    for (const auto& x : out)
        if (x.op == Op::Jmp || x.op == Op::Jz || x.op == Op::Jnz) referenced.insert(x.target);
    std::vector<Instr> final;
    for (auto& x : out) {
        if (x.op == Op::Label && !referenced.count(x.target)) { ++n; continue; }
        final.push_back(std::move(x));
    }
    f.instrs = std::move(final);
    return n;
}

}  // namespace

int deadCodeElimination(FuncIR& f) {
    return removeUnreachable(f) + removeDeadStores(f) + cleanupControlFlow(f);
}

OptReport optimizeProgram(ProgramIR& prog, const std::set<std::string>& enabledIn) {
    std::set<std::string> enabled = enabledIn;
    if (enabled.empty()) enabled.insert(kPassOrder.begin(), kPassOrder.end());
    for (const auto& p : enabled) {
        bool known = false;
        for (const auto& k : kPassOrder) known |= (k == p);
        if (!known) throw std::invalid_argument("unknown optimization pass: " + p);
    }
    OptReport rep;
    for (const auto& p : kPassOrder) if (enabled.count(p)) rep.rewrites[p] = 0;

    for (auto& f : prog.funcs) {
        rep.funcOrder.push_back(f.name);
        rep.sizeBefore[f.name] = f.staticSize();
        for (int round = 0; round < 50; ++round) {
            const std::vector<Instr> before = f.instrs;
            for (const auto& p : kPassOrder) {
                if (!enabled.count(p)) continue;
                int c = 0;
                if (p == "fold") c = constantFolding(f);
                else if (p == "prop") c = propagate(f);
                else if (p == "strength") c = strengthReduction(f);
                else c = deadCodeElimination(f);
                rep.rewrites[p] += c;
            }
            ++rep.rounds;
            if (f.instrs == before) break;
        }
        rep.sizeAfter[f.name] = f.staticSize();
    }
    return rep;
}

}  

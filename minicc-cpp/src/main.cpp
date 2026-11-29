
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>

#include "codegen_c.hpp"
#include "common.hpp"
#include "compiler.hpp"
#include "vm.hpp"

using namespace minicc;

static void usage() {
    std::cerr <<
        "usage: minicc FILE [options]\n"
        "  -O0 | -O1          no optimization / all passes (default -O1)\n"
        "  --passes a,b,...   subset of: fold,prop,strength,dce\n"
        "  --emit-ir          print IR before and after optimization\n"
        "  --emit-c FILE      write generated C99 code to FILE\n"
        "  --no-run           compile only\n"
        "  --stats            optimization report + dynamic instruction counts\n"
        "  --max-steps N      VM step limit (default 50000000)\n";
}

static void printReport(const CompileResult& res, long long maxSteps) {
    const OptReport& rep = res.report;
    std::cerr << "\n=== optimization report ===\n"
              << "rounds until fixpoint: " << rep.rounds << "\n";
    for (const auto& p : kPassOrder) {
        auto it = rep.rewrites.find(p);
        if (it != rep.rewrites.end())
            std::cerr << "  " << std::left << std::setw(28) << passTitle(p) << std::right
                      << std::setw(4) << it->second << " rewrites\n";
    }
    std::cerr << "\n  function            static instrs (before -> after)\n";
    size_t tb = 0, ta = 0;
    for (const auto& name : rep.funcOrder) {
        std::cerr << "  " << std::left << std::setw(18) << name << std::right << std::setw(6)
                  << rep.sizeBefore.at(name) << " -> " << rep.sizeAfter.at(name) << "\n";
        tb += rep.sizeBefore.at(name);
        ta += rep.sizeAfter.at(name);
    }
    std::cerr << "  " << std::left << std::setw(18) << "TOTAL" << std::right << std::setw(6) << tb
              << " -> " << ta << "\n";

    VM v0(res.unopt, maxSteps), v1(res.opt, maxSteps);
    const int32_t r0 = v0.run(), r1 = v1.run();
    const bool same = r0 == r1 && v0.output == v1.output;
    std::cerr << "\n  dynamic instructions executed: " << v0.steps << " -> " << v1.steps;
    if (v0.steps > 0)
        std::cerr << "  (" << std::fixed << std::setprecision(1)
                  << 100.0 * (1.0 - static_cast<double>(v1.steps) / static_cast<double>(v0.steps))
                  << "% fewer)";
    std::cerr << "\n  output identical to -O0: " << (same ? "yes" : "NO (BUG!)") << "\n";
}

int main(int argc, char** argv) {
    std::string file, emitC, passList;
    int opt = 1;
    bool emitIR = false, noRun = false, stats = false;
    long long maxSteps = 50'000'000;

    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        auto next = [&](const char* what) -> std::string {
            if (i + 1 >= argc) { std::cerr << "error: " << what << " needs an argument\n"; std::exit(1); }
            return argv[++i];
        };
        if (a == "-O0") opt = 0;
        else if (a == "-O1" || a == "-O") opt = 1;
        else if (a == "--passes") passList = next("--passes");
        else if (a == "--emit-ir") emitIR = true;
        else if (a == "--emit-c") emitC = next("--emit-c");
        else if (a == "--no-run") noRun = true;
        else if (a == "--stats") stats = true;
        else if (a == "--max-steps") maxSteps = std::atoll(next("--max-steps").c_str());
        else if (a == "-h" || a == "--help") { usage(); return 0; }
        else if (!a.empty() && a[0] == '-') { std::cerr << "error: unknown option " << a << "\n"; usage(); return 1; }
        else file = a;
    }
    if (file.empty()) { usage(); return 1; }

    std::ifstream in(file);
    if (!in) { std::cerr << "error: cannot open " << file << "\n"; return 1; }
    std::stringstream buf;
    buf << in.rdbuf();

    std::set<std::string> passes;
    if (!passList.empty()) {
        std::stringstream ss(passList);
        std::string item;
        while (std::getline(ss, item, ',')) if (!item.empty()) passes.insert(item);
    }

    CompileResult res;
    try {
        res = compileSource(buf.str(), opt > 0, passes);
    } catch (const CompileError& e) {
        std::cerr << file << ": error: " << e.what() << "\n";
        return 1;
    } catch (const std::invalid_argument& e) {
        std::cerr << "error: " << e.what() << "\n";
        return 1;
    }

    if (emitIR) {
        std::cout << "; ===== IR before optimization =====\n" << formatProgram(res.unopt) << "\n";
        if (res.optimized)
            std::cout << "\n; ===== IR after optimization =====\n" << formatProgram(res.opt) << "\n";
        std::cout << "\n";
    }
    if (!emitC.empty()) {
        std::ofstream out(emitC);
        out << generateC(res.opt);
        std::cerr << "wrote " << emitC << "\n";
    }
    try {
        if (!noRun) {
            VM vm(res.opt, maxSteps, 5000, true);
            std::cout.flush();
            const int32_t code = vm.run();
            std::cout.flush();
            std::cerr << "[main returned " << code << "]\n";
        }
        if (stats && res.optimized) printReport(res, maxSteps);
    } catch (const VMError& e) {
        std::cout.flush();
        std::cerr << "runtime error: " << e.what() << "\n";
        return 2;
    }
    return 0;
}

#include <algorithm>
#include <climits>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <random>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#include <sstream>

#include "codegen_c.hpp"
#include "common.hpp"
#include "compiler.hpp"
#include "vm.hpp"

#ifndef EXAMPLES_DIR
#define EXAMPLES_DIR "examples"
#endif

using namespace minicc;
namespace fs = std::filesystem;

static int g_checks = 0, g_failed = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_failed; \
    std::cerr << "    FAIL " << __FILE__ << ":" << __LINE__ << "  " << #cond << "\n"; } } while (0)

struct Registry {
    static std::vector<std::pair<std::string, std::function<void()>>>& list() {
        static std::vector<std::pair<std::string, std::function<void()>>> l;
        return l;
    }
};
struct Registrar { Registrar(const char* n, std::function<void()> f) { Registry::list().push_back({n, f}); } };
#define TEST(name) static void name(); static Registrar reg_##name(#name, name); static void name()

struct Outcome {
    std::vector<int32_t> out;
    int32_t ret = 0;
    std::string error;
    bool operator==(const Outcome& o) const { return out == o.out && ret == o.ret && error == o.error; }
};

static Outcome runSrc(const std::string& src, bool opt, const std::set<std::string>& passes = {}) {
    CompileResult r = compileSource(src, opt, passes);
    VM vm(r.opt);
    Outcome o;
    try { o.ret = vm.run(); } catch (const VMError& e) { o.error = e.what(); }
    o.out = vm.output;
    return o;
}

static std::vector<std::string> opsOf(const std::string& src, const std::string& fn = "main",
                                      const std::set<std::string>& passes = {}) {
    CompileResult r = compileSource(src, true, passes);
    std::vector<std::string> v;
    for (const auto& i : r.opt.find(fn)->instrs) v.push_back(opName(i.op));
    return v;
}
static int countOp(const std::vector<std::string>& v, const std::string& s) {
    return static_cast<int>(std::count(v.begin(), v.end(), s));
}
using Vec = std::vector<int32_t>;

static void expectOutput(const std::string& src, const Vec& expected) {
    for (bool opt : {false, true}) {
        Outcome o = runSrc(src, opt);
        CHECK(o.error.empty());
        CHECK(o.out == expected);
    }
}
static void expectCompileError(const std::string& src, const std::string& fragment) {
    try { compileSource(src); CHECK(false); }
    catch (const CompileError& e) {
        const bool ok = std::string(e.what()).find(fragment) != std::string::npos;
        if (!ok) std::cerr << "    got: " << e.what() << "  (wanted '" << fragment << "')\n";
        CHECK(ok);
    }
}
static std::string readFile(const fs::path& p) {
    std::ifstream in(p);
    std::stringstream ss; ss << in.rdbuf();
    return ss.str();
}
static std::vector<fs::path> examples() {
    std::vector<fs::path> v;
    for (const auto& e : fs::directory_iterator(EXAMPLES_DIR))
        if (e.path().extension() == ".mc" && e.path().stem() != "errors_demo") v.push_back(e.path());
    std::sort(v.begin(), v.end());
    return v;
}

TEST(precedence_and_division) {
    expectOutput("int main(){ print(1+2*3); print((1+2)*3); print(7/2); print(-7/2);"
                 " print(-7%3); print(7%-3); return 0; }", {7, 9, 3, -3, -1, 1});
}
TEST(int32_wraparound) {
    expectOutput("int main(){ print(2147483647 + 1); print(-2147483647 - 2);"
                 " print(65536 * 65536); print(-2147483648 / -1); return 0; }",
                 {INT32_MIN, INT32_MAX, 0, INT32_MIN});
}
TEST(recursion) {
    expectOutput("int f(int n){ if (n<2) return n; return f(n-1)+f(n-2); }"
                 "int main(){ print(f(15)); return 0; }", {610});
}
TEST(loops_break_continue) {
    expectOutput(R"(int main(){
        int s = 0;
        for (int i = 0; i < 10; i = i + 1) { if (i == 3) continue; if (i == 7) break; s = s + i; }
        print(s);
        int j = 0; while (1) { j = j + 1; if (j > 4) break; }
        print(j); return 0; })", {18, 5});
}
TEST(short_circuit) {
    expectOutput(R"(int side(){ print(99); return 1; }
        int main(){ print(0 && side()); print(1 || side()); print(1 && side());
                    print(0 || side()); return 0; })", {0, 1, 99, 1, 99, 1});
}
TEST(shadowing) {
    expectOutput(R"(int main(){ int x = 1; { int x = 2; print(x); } print(x);
        for (int x = 5; x < 6; x = x + 1) print(x); print(x); return 0; })", {2, 1, 5, 1});
}
TEST(void_and_assignment_expression) {
    expectOutput("void p(int a){ print(a); } int main(){ int a; int b; a = b = 4; p(a + b); return 0; }", {8});
}
TEST(main_return_value) {
    CHECK(runSrc("int main(){ return 42; }", true).ret == 42);
}
TEST(runtime_div_zero) {
    for (bool opt : {false, true})
        CHECK(runSrc("int f(int z){ return 1 / z; } int main(){ print(f(0)); return 0; }", opt).error ==
              "division by zero");
}
TEST(constant_div_by_zero_is_not_folded) {
    CHECK(runSrc("int main(){ int x = 1 / 0; print(5); return 0; }", true).error == "division by zero");
}
TEST(stack_overflow_is_reported) {
    CHECK(!runSrc("int f(int n){ return f(n+1); } int main(){ return f(0); }", true).error.empty());
}

TEST(compile_errors) {
    expectCompileError("int main(){ print(y); return 0; }", "undeclared variable 'y'");
    expectCompileError("int main(){ int x; int x; return 0; }", "already declared");
    expectCompileError("int main(){ return f(); }", "undefined function");
    expectCompileError("int f(int a){ return a; } int main(){ return f(1,2); }", "expects 1");
    expectCompileError("void v(){ } int main(){ int x = v(); return 0; }", "void function used as a value");
    expectCompileError("int main(){ break; return 0; }", "outside of a loop");
    expectCompileError("int main(){ return 0 }", "expected ';'");
    expectCompileError("int f(){ return 1; }", "no 'main'");
    expectCompileError("int main(){ int a = 3 @ 4; }", "unexpected character");
    expectCompileError("int main(){ 3 = 4; return 0; }", "must be a variable");
    expectCompileError("int main(){ /* never closed ", "unterminated");
    expectCompileError("void f(){ return 1; } int main(){ return 0; }", "cannot return a value");
    expectCompileError("int main(){ return 99999999999; }", "too large");
}

TEST(constant_folding) {
    CHECK((opsOf("int main(){ print(2+3*4); return 0; }", "main", {"fold", "prop", "dce"}) ==
           std::vector<std::string>{"print", "ret"}));
}
TEST(folds_constant_branches) {
    auto o = opsOf("int main(){ if (1) print(1); else print(2); return 0; }", "main", {"fold", "dce"});
    CHECK(countOp(o, "print") == 1);
    CHECK(countOp(o, "jz") == 0);
}
TEST(propagation_chain) {
    CHECK((opsOf("int main(){ int a = 4*8+2; int b = a; int c = b*2; print(c); return 0; }") ==
           std::vector<std::string>{"print", "ret"}));
}
TEST(copy_propagation) {
    auto o = opsOf("int f(int p){ int a = p; int b = a; return b + 1; } int main(){ return f(1); }", "f");
    CHECK(countOp(o, "copy") == 0);
    CHECK((o == std::vector<std::string>{"+", "ret"}));
}
TEST(propagation_respects_redefinition) {
    expectOutput("int main(){ int a = 1; int b = a; a = 2; print(b); print(a); return 0; }", {1, 2});
}
TEST(strength_reduction) {
    const std::string f = "int f(int a){ return a*8 + a*2 + a/1 + a*1 + a*0 + (a-a) + a*(-1); }";
    auto o = opsOf(f + " int main(){ return f(1); }", "f");
    CHECK(countOp(o, "<<") >= 1);
    CHECK(countOp(o, "*") == 0);
    CHECK(countOp(o, "/") == 0);
    for (int a : {0, 5, -7, 123456}) {
        std::string full = f + " int main(){ print(f(" + std::to_string(a) + ")); return 0; }";
        CHECK(runSrc(full, true) == runSrc(full, false));
    }
}
TEST(dce_unreachable_and_dead_store) {
    CHECK((opsOf("int main(){ int x = 5; x = 6; while (0) { print(1); } return 0; }") ==
           std::vector<std::string>{"ret"}));
}
TEST(dce_keeps_side_effects) {
    const std::string src = "int g(){ print(7); return 1; } int main(){ int u = g(); return 0; }";
    CHECK(runSrc(src, true).out == Vec{7});
    CHECK(countOp(opsOf(src), "call") == 1);
}
TEST(dce_keeps_dead_division_that_may_trap) {
    CHECK(runSrc("int f(int z){ int u = 1 / z; return 0; } int main(){ return f(0); }", true).error ==
          "division by zero");
}
TEST(liveness_across_loops) {
    expectOutput("int main(){ int s = 0; int i = 0; while (i < 5) { s = s + i; i = i + 1; } print(s); return 0; }",
                 {10});
}
TEST(unknown_pass_is_rejected) {
    try { compileSource("int main(){ return 0; }", true, {"bogus"}); CHECK(false); }
    catch (const std::invalid_argument&) { CHECK(true); }
}
TEST(each_pass_alone_preserves_behaviour) {
    for (const auto& p : examples()) {
        const std::string src = readFile(p);
        const Outcome base = runSrc(src, false);
        for (const char* pass : {"fold", "prop", "strength", "dce"}) {
            const bool ok = runSrc(src, true, {pass}) == base;
            if (!ok) std::cerr << "    " << p.filename() << " with " << pass << "\n";
            CHECK(ok);
        }
    }
}
TEST(optimizer_reduces_work) {
    const std::string src = readFile(fs::path(EXAMPLES_DIR) / "optdemo.mc");
    CompileResult r = compileSource(src, true);
    VM v0(r.unopt), v1(r.opt);
    v0.run(); v1.run();
    CHECK(v0.output == v1.output);
    CHECK(v1.steps < v0.steps);
    size_t before = 0, after = 0;
    for (const auto& f : r.unopt.funcs) before += f.staticSize();
    for (const auto& f : r.opt.funcs) after += f.staticSize();
    CHECK(after < before);
}

TEST(examples_same_output_with_and_without_opt) {
    CHECK(!examples().empty());
    for (const auto& p : examples()) {
        const std::string src = readFile(p);
        const bool ok = runSrc(src, false) == runSrc(src, true);
        if (!ok) std::cerr << "    mismatch in " << p.filename() << "\n";
        CHECK(ok);
    }
}

TEST(random_expressions_O0_vs_O1) {
    std::mt19937 rng(1234);
    auto rnd = [&](int n) { return static_cast<int>(rng() % static_cast<unsigned>(n)); };
    const char* binops[] = {"+", "-", "*", "/", "%", "<", ">", "<=", ">=", "==", "!=", "&&", "||"};
    std::function<std::string(int)> gen = [&](int depth) -> std::string {
        if (depth == 0 || rnd(4) == 0) {
            const char* leaves[] = {"a", "b", "c", "0", "1", "2", "4", "8", "16", "3", "7", "13"};
            return leaves[rnd(12)];
        }
        int r = rnd(20);
        if (r < 2) return "(-" + gen(depth - 1) + ")";
        if (r < 3) return "(!" + gen(depth - 1) + ")";
        return "(" + gen(depth - 1) + " " + binops[rnd(13)] + " " + gen(depth - 1) + ")";
    };
    for (int n = 0; n < 500; ++n) {
        std::string e1 = gen(4), e2 = gen(3);
        std::string src = "int f(int a, int b, int c) { int x = " + e1 + "; int y = x; if (" + e2 +
                          ") y = y + 1; return y * 2 + x; }"
                          "int main() { print(f(3, 5, 7)); print(f(0, 0, 0)); print(f(-4, 9, 1)); return 0; }";
        const bool ok = runSrc(src, false) == runSrc(src, true);
        if (!ok) std::cerr << "    mismatch for: " << src << "\n";
        CHECK(ok);
    }
}

TEST(c_backend_matches_vm) {
    if (std::system("gcc --version > /dev/null 2>&1") != 0) { std::cerr << "    (skipped: no gcc)\n"; return; }
    const fs::path dir = fs::temp_directory_path() / "minicc_test";
    fs::create_directories(dir);
    for (const auto& p : examples()) {
        CompileResult r = compileSource(readFile(p), true);
        VM vm(r.opt);
        vm.run();
        const fs::path c = dir / "p.c", exe = dir / "p", out = dir / "out.txt";
        std::ofstream(c) << generateC(r.opt);
        const std::string build = "gcc -std=c99 -O1 -o " + exe.string() + " " + c.string() + " 2> /dev/null";
        CHECK(std::system(build.c_str()) == 0);
        CHECK(std::system((exe.string() + " > " + out.string()).c_str()) == 0);
        std::ifstream in(out);
        Vec got;
        long long v;
        while (in >> v) got.push_back(static_cast<int32_t>(v));
        const bool ok = got == vm.output;
        if (!ok) std::cerr << "    C backend mismatch in " << p.filename() << "\n";
        CHECK(ok);
    }
    fs::remove_all(dir);
}

int main() {
    int failedTests = 0;
    for (const auto& [name, fn] : Registry::list()) {
        const int before = g_failed;
        try { fn(); }
        catch (const std::exception& e) { ++g_failed; std::cerr << "    EXCEPTION: " << e.what() << "\n"; }
        const bool ok = g_failed == before;
        std::cout << (ok ? "[ OK ] " : "[FAIL] ") << name << "\n";
        failedTests += ok ? 0 : 1;
    }
    std::cout << "\n" << Registry::list().size() << " tests, " << g_checks << " checks, "
              << g_failed << " failed\n";
    return g_failed == 0 ? 0 : 1;
}

<<<<<<< HEAD
# minicc (C++17) — Mini C-like compiler with 4 optimizations

A from-scratch compiler written in standard C++17 (no third-party libraries).
It compiles a small C-like language to a three-address-code IR, optimizes it, then
either **runs it on a built-in VM** or **emits C99** that you can build with `gcc`.

```
source ─► Lexer ─► Parser ─► Semantic check ─► IR generator ─► Optimizer ─┬─► VM
          tokens    AST      scopes / calls      3-address       4 passes  └─► C99 backend
```

## Build & run

```bash
make                 # -> build/minicc          (or: cmake -B build && cmake --build build)
make test            # builds and runs the test-suite
make demo            # optdemo.mc with IR before/after and a stats report

./build/minicc examples/fib.mc                         # compile + run
./build/minicc examples/optdemo.mc --emit-ir --stats
./build/minicc examples/primes.mc -O0                  # no optimization
./build/minicc examples/gcd.mc --passes fold,dce       # choose passes
./build/minicc examples/fib.mc --emit-c out.c --no-run && gcc out.c -o fib && ./fib
```

Options: `-O0 | -O1`, `--passes fold,prop,strength,dce`, `--emit-ir`, `--emit-c FILE`,
`--no-run`, `--stats`, `--max-steps N`. Exit codes: 0 ok, 1 compile error, 2 runtime error.

## The language

```c
int gcd(int a, int b) {
    while (b != 0) { int t = b; b = a % b; a = t; }
    return a;
}
void show(int x) { print(x); }
int main() {
    for (int i = 1; i <= 3; i = i + 1) show(gcd(48 * i, 18));
    return 0;
}
```

* 32-bit `int` with wrap-around arithmetic and C-style truncating `/` and `%`; `void` functions
* `if/else`, `while`, `for`, `break`, `continue`, `return`, blocks with lexical scope and shadowing
* `+ - * / %`, `< > <= >= == !=`, short-circuit `&& ||`, unary `- ! +`, assignment as an expression
* function calls (recursion, any definition order), `print(expr);`, `//` and `/* */` comments
* locals declared without an initializer are zero-initialized

## The four optimizations (`src/optimizer.cpp`)

| flag       | pass | what it does |
|------------|------|--------------|
| `fold`     | Constant folding | `2*3+1` → `7`; folds `jz/jnz` on constants into `jmp` or nothing. `x/0` is never folded (it must still trap). |
| `prop`     | Constant & copy propagation | forwards `x = 5` / `y = x` into later uses inside extended basic blocks; facts are killed on redefinition and cleared at labels. |
| `strength` | Strength reduction / algebraic simplification | `x*2`→`x+x`, `x*2^k`→`x<<k`, `x*1`, `x+0`, `x/1`→`x`, `x*0`→`0`, `x*-1`→`-x`, `x-x`→`0`, `0-x`→`-x`, `x==x`→`1` … |
| `dce`      | Dead code elimination | unreachable blocks (CFG reachability), dead stores (backward **liveness analysis** to a fixpoint), jumps to the next instruction, unused labels. Calls, prints and possibly-trapping divisions are kept. |

The passes feed each other (propagation exposes folding, folding exposes dead stores, …) so
they run in rounds until the IR stops changing. `--stats` prints rewrites per pass, static
instruction counts, and the number of instructions the VM actually executed before/after.

## IR

Operands are int constants or names (`$tN` = temporary, `x.1` = renamed shadowed variable).

```
func main():
    $t0 = 4 * 8        binary: + - * / % < > <= >= == != << >>
    a = $t0 + 2        neg / not / copy
L0:                    label
    jz $t4, L1         jz / jnz / jmp
    arg c              arg + call
    $t10 = call square, 1
    print sum          print / ret
```

## Layout

```
src/common.hpp      error types              src/optimizer.*   the 4 passes + driver
src/lexer.*         tokens                   src/vm.*          IR interpreter (+ step counter)
src/ast.hpp         AST                      src/codegen_c.*   C99 backend
src/parser.*        recursive descent        src/compiler.*    pipeline entry point
src/semantic.*      scopes, calls, void      src/main.cpp      command line
src/ir.*            IR + int32 semantics     tests/            unit, differential, fuzz, gcc tests
src/irgen.*         AST -> IR                examples/         sample programs
```

Use it as a library: `compileSource(src, optimize, passes)` returns the unoptimized and optimized
`ProgramIR`; run it with `VM(prog).run()`.

## Notes / limitations

* Propagation is local (per extended basic block), so a constant set before a loop is not
  propagated *into* the loop body. Global reaching-definitions would be the natural next step.
* No globals, arrays, pointers or `char`. Evaluation order of side-effecting operands
  (`f(x, x = 2)`) is unspecified, as in C.
* Tests include a 500-program random differential fuzzer (`-O0` vs `-O1`) and compile the generated
  C with `gcc` to cross-check the VM when a C compiler is available.
=======
# MIni_C_Compiler
MiniCC is a C++17 compiler for a C-like language featuring lexical analysis, recursive-descent parsing, semantic checking, Three-Address Code (TAC), and an IR-based virtual machine.Includes optimization passes like constant folding,propagation,strength reduction,dead-code elimination,alongside a C99 code-generation backend and differential testing.
>>>>>>> faa8dc31398ecd244ce52a801393cf0c1be9b9cd

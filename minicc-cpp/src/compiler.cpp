#include "compiler.hpp"

#include "irgen.hpp"
#include "lexer.hpp"
#include "parser.hpp"
#include "semantic.hpp"

namespace minicc {

Program parseSource(const std::string& src) {
    Program prog = Parser(tokenize(src)).program();
    checkProgram(prog);
    return prog;
}

CompileResult compileSource(const std::string& src, bool optimize, const std::set<std::string>& passes) {
    Program prog = parseSource(src);
    CompileResult r;
    r.unopt = generateIR(prog);
    r.opt = r.unopt;                                 
    if (optimize) {
        r.report = optimizeProgram(r.opt, passes);
        r.optimized = true;
    }
    return r;
}

}  

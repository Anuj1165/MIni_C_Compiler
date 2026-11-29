
#pragma once
#include <set>
#include <string>

#include "ast.hpp"
#include "ir.hpp"
#include "optimizer.hpp"

namespace minicc {

struct CompileResult {
    ProgramIR unopt;      
    ProgramIR opt;         
    bool optimized = false;
    OptReport report;
};

Program parseSource(const std::string& src);

CompileResult compileSource(const std::string& src, bool optimize = true,
                            const std::set<std::string>& passes = {});

}  

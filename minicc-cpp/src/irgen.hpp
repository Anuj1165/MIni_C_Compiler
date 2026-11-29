#pragma once
#include "ast.hpp"
#include "ir.hpp"

namespace minicc {
ProgramIR generateIR(const Program& prog);
}  

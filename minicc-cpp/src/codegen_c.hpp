#pragma once
#include <string>

#include "ir.hpp"

namespace minicc {
std::string generateC(const ProgramIR& prog);
}  
